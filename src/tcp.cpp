#include "predictionrouting/tcp.hpp"

#include <array>
#include <cstring>
#include <stdexcept>

#ifdef _WIN32
#ifndef _WIN32_WINNT
#define _WIN32_WINNT 0x0601
#endif
#define NOMINMAX
#include <winsock2.h>
#include <ws2tcpip.h>
#pragma comment(lib, "Ws2_32.lib")
using socket_t = SOCKET;
static constexpr socket_t invalid_socket_value = INVALID_SOCKET;
static int last_socket_error() { return WSAGetLastError(); }
#else
#include <arpa/inet.h>
#include <errno.h>
#include <netdb.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <unistd.h>
using socket_t = int;
static constexpr socket_t invalid_socket_value = -1;
static int last_socket_error() { return errno; }
#endif

namespace predictionrouting::net {
namespace {

socket_t as_socket(std::intptr_t handle) {
    return static_cast<socket_t>(handle);
}

std::intptr_t as_handle(socket_t handle) {
    return static_cast<std::intptr_t>(handle);
}

void close_socket(socket_t handle) {
#ifdef _WIN32
    closesocket(handle);
#else
    ::close(handle);
#endif
}

bool set_reuse_address(socket_t handle) {
    int opt = 1;
    return ::setsockopt(handle, SOL_SOCKET, SO_REUSEADDR, reinterpret_cast<const char*>(&opt), sizeof(opt)) == 0;
}

}  // namespace

Socket::Socket(std::intptr_t handle) : handle_(handle) {}

Socket::~Socket() {
    close();
}

Socket::Socket(Socket&& other) noexcept : handle_(other.handle_) {
    other.handle_ = -1;
}

Socket& Socket::operator=(Socket&& other) noexcept {
    if (this != &other) {
        close();
        handle_ = other.handle_;
        other.handle_ = -1;
    }
    return *this;
}

bool Socket::valid() const {
    return handle_ != -1 && as_socket(handle_) != invalid_socket_value;
}

void Socket::close() {
    if (valid()) {
        close_socket(as_socket(handle_));
        handle_ = -1;
    }
}

bool Socket::send_line(const std::string& line) {
    if (!valid()) {
        return false;
    }

    std::lock_guard<std::mutex> lock(send_mutex_);
    std::string message = line;
    message.push_back('\n');
    const char* data = message.c_str();
    std::size_t remaining = message.size();

    while (remaining > 0) {
        const int sent = ::send(as_socket(handle_), data, static_cast<int>(remaining), 0);
        if (sent <= 0) {
            return false;
        }
        remaining -= static_cast<std::size_t>(sent);
        data += sent;
    }
    return true;
}

bool Socket::recv_line(std::string& line) {
    line.clear();
    if (!valid()) {
        return false;
    }

    char ch = 0;
    while (true) {
        const int received = ::recv(as_socket(handle_), &ch, 1, 0);
        if (received <= 0) {
            return false;
        }
        if (ch == '\n') {
            return true;
        }
        if (ch != '\r') {
            line.push_back(ch);
        }
    }
}

std::intptr_t Socket::native_handle() const {
    return handle_;
}

TcpServer::TcpServer(int port) : port_(port) {}

TcpServer::~TcpServer() {
    stop();
}

bool TcpServer::start() {
    if (running()) {
        return true;
    }

    const socket_t handle = ::socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    if (handle == invalid_socket_value) {
        return false;
    }

    if (!set_reuse_address(handle)) {
        close_socket(handle);
        return false;
    }

    sockaddr_in address{};
    address.sin_family = AF_INET;
    address.sin_addr.s_addr = htonl(INADDR_ANY);
    address.sin_port = htons(static_cast<uint16_t>(port_));

    if (::bind(handle, reinterpret_cast<sockaddr*>(&address), sizeof(address)) != 0) {
        close_socket(handle);
        return false;
    }

    if (::listen(handle, 16) != 0) {
        close_socket(handle);
        return false;
    }

    listen_handle_ = as_handle(handle);
    running_.store(true, std::memory_order_release);
    return true;
}

Socket TcpServer::accept_client() {
    if (!running()) {
        return {};
    }

    sockaddr_in client_address{};
#ifdef _WIN32
    int client_length = sizeof(client_address);
#else
    socklen_t client_length = sizeof(client_address);
#endif
    const socket_t accepted = ::accept(as_socket(listen_handle_), reinterpret_cast<sockaddr*>(&client_address), &client_length);
    if (accepted == invalid_socket_value) {
        return {};
    }

    return Socket(as_handle(accepted));
}

void TcpServer::stop() {
    if (running_.exchange(false, std::memory_order_acq_rel) && listen_handle_ != -1) {
        close_socket(as_socket(listen_handle_));
        listen_handle_ = -1;
    }
}

bool TcpServer::running() const {
    return running_.load(std::memory_order_acquire);
}

Socket connect_to(const std::string& host, int port) {
    std::string resolved_host = host;
    if (resolved_host == "localhost") {
        resolved_host = "127.0.0.1";
    }

    socket_t connected = ::socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    if (connected == invalid_socket_value) {
        return {};
    }

    sockaddr_in address{};
    address.sin_family = AF_INET;
    address.sin_port = htons(static_cast<uint16_t>(port));

#ifdef _WIN32
    if (::InetPtonA(AF_INET, resolved_host.c_str(), &address.sin_addr) != 1) {
        close_socket(connected);
        return {};
    }
#else
    if (::inet_pton(AF_INET, resolved_host.c_str(), &address.sin_addr) != 1) {
        close_socket(connected);
        return {};
    }
#endif

    if (::connect(connected, reinterpret_cast<sockaddr*>(&address), sizeof(address)) != 0) {
        close_socket(connected);
        return {};
    }
    return Socket(as_handle(connected));
}

void initialize_networking() {
#ifdef _WIN32
    WSADATA data{};
    const int status = WSAStartup(MAKEWORD(2, 2), &data);
    if (status != 0) {
        throw std::runtime_error("WSAStartup failed: " + std::to_string(status));
    }
#endif
}

void shutdown_networking() {
#ifdef _WIN32
    WSACleanup();
#endif
}

}  // namespace predictionrouting::net
