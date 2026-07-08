#pragma once

#include <atomic>
#include <cstdint>
#include <mutex>
#include <string>

namespace predictionrouting::net {

class Socket {
public:
    Socket() = default;
    explicit Socket(std::intptr_t handle);
    ~Socket();

    Socket(const Socket&) = delete;
    Socket& operator=(const Socket&) = delete;

    Socket(Socket&& other) noexcept;
    Socket& operator=(Socket&& other) noexcept;

    bool valid() const;
    void close();

    bool send_line(const std::string& line);
    bool recv_line(std::string& line);

    std::intptr_t native_handle() const;

private:
    std::intptr_t handle_ = -1;
    mutable std::mutex send_mutex_;
};

class TcpServer {
public:
    explicit TcpServer(int port);
    ~TcpServer();

    TcpServer(const TcpServer&) = delete;
    TcpServer& operator=(const TcpServer&) = delete;

    bool start();
    Socket accept_client();
    void stop();
    bool running() const;

private:
    int port_ = 0;
    std::intptr_t listen_handle_ = -1;
    std::atomic<bool> running_{false};
};

Socket connect_to(const std::string& host, int port);
void initialize_networking();
void shutdown_networking();

}  // namespace predictionrouting::net
