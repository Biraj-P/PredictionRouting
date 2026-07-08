#include "predictionrouting/edge_node.hpp"

#include <chrono>
#include <thread>

namespace predictionrouting {
namespace {

std::vector<std::string> parse_fields(const std::string& line) {
    return split(line, '|');
}

struct NetworkingGuard {
    NetworkingGuard() {
        net::initialize_networking();
    }

    ~NetworkingGuard() {
        net::shutdown_networking();
    }
};

}  // namespace

EdgeNode::EdgeNode(int node_id, SimulationConfig config, std::string host)
    : node_id_(node_id), config_(config), host_(std::move(host)) {}

void EdgeNode::run() {
    NetworkingGuard networking_guard;
    running_.store(true, std::memory_order_release);

    net::Socket socket;
    for (int attempt = 0; attempt < 50 && !socket.valid(); ++attempt) {
        socket = net::connect_to(host_, config_.coordinator_port);
        if (!socket.valid()) {
            std::this_thread::sleep_for(std::chrono::milliseconds(100));
        }
    }

    if (!socket.valid()) {
        log_line("NODE " + std::to_string(node_id_), "failed to connect to coordinator");
        return;
    }

    log_line("NODE " + std::to_string(node_id_), "connected to coordinator");

    if (!socket.send_line("HELLO|" + std::to_string(node_id_) + "|1")) {
        return;
    }

    if (!send_ready(socket)) {
        return;
    }

    std::thread heartbeat_thread([this, &socket] { start_heartbeat_loop(socket); });

    std::string line;
    while (running_.load(std::memory_order_acquire) && socket.recv_line(line)) {
        const auto fields = parse_fields(trim(line));
        if (fields.empty()) {
            continue;
        }

        const std::string& kind = fields[0];
        if (kind == "TASK" && fields.size() >= 4) {
            const int task_id = std::stoi(fields[1]);
            const int attempt = std::stoi(fields[2]);
            const std::string payload = fields[3];

            if (config_.enable_failure && node_id_ == config_.fail_node_id && processed_tasks_.load(std::memory_order_acquire) >= config_.fail_after_tasks) {
                log_line("NODE " + std::to_string(node_id_), "simulating failure while owning task " + std::to_string(task_id));
                socket.close();
                break;
            }

            std::this_thread::sleep_for(std::chrono::milliseconds(100 + (node_id_ * 15) + (attempt * 10)));
            const std::string output = fake_prediction(payload, node_id_);
            ++processed_tasks_;

            if (!socket.send_line("RESULT|" + std::to_string(node_id_) + "|" + std::to_string(task_id) + "|" + output)) {
                break;
            }
            if (!send_ready(socket)) {
                break;
            }

            log_line("NODE " + std::to_string(node_id_), "processed task " + std::to_string(task_id) + " => " + output);
        } else if (kind == "SHUTDOWN") {
            log_line("NODE " + std::to_string(node_id_), "shutdown requested by coordinator");
            break;
        }
    }

    running_.store(false, std::memory_order_release);
    if (heartbeat_thread.joinable()) {
        heartbeat_thread.join();
    }
    socket.close();

    log_line("NODE " + std::to_string(node_id_), "stopped");
}

void EdgeNode::start_heartbeat_loop(net::Socket& socket) {
    while (running_.load(std::memory_order_acquire)) {
        std::this_thread::sleep_for(std::chrono::milliseconds(500));
        if (!running_.load(std::memory_order_acquire)) {
            break;
        }
        if (!socket.send_line("HEARTBEAT|" + std::to_string(node_id_))) {
            running_.store(false, std::memory_order_release);
            break;
        }
    }
}

bool EdgeNode::send_ready(net::Socket& socket) {
    return socket.send_line("READY|" + std::to_string(node_id_));
}

}  // namespace predictionrouting
