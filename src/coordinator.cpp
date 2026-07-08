#include "predictionrouting/coordinator.hpp"

#include <chrono>
#include <stdexcept>

namespace predictionrouting {
namespace {

constexpr auto heartbeat_timeout = std::chrono::seconds(3);

}  // namespace

Coordinator::Coordinator(SimulationConfig config)
    : config_(config), server_(config.coordinator_port) {}

void Coordinator::run() {
    net::initialize_networking();

    if (!server_.start()) {
        net::shutdown_networking();
        throw std::runtime_error("Failed to start coordinator server on port " + std::to_string(config_.coordinator_port));
    }

    running_.store(true, std::memory_order_release);
    enqueue_initial_tasks();
    start_accept_loop();
    start_monitor_loop();

    {
        std::unique_lock<std::mutex> lock(state_mutex_);
        completion_cv_.wait(lock, [&] { return completion_signaled_; });
    }

    {
        std::lock_guard<std::mutex> lock(state_mutex_);
        stop_all_nodes_locked("all tasks completed");
    }

    server_.stop();

    if (accept_thread_.joinable()) {
        accept_thread_.join();
    }
    if (monitor_thread_.joinable()) {
        monitor_thread_.join();
    }
    for (auto& thread : connection_threads_) {
        if (thread.joinable()) {
            thread.join();
        }
    }

    net::shutdown_networking();

    log_line("COORDINATOR", "completed " + std::to_string(completed_results_) + " tasks");
}

void Coordinator::start_accept_loop() {
    accept_thread_ = std::thread(&Coordinator::accept_connections, this);
}

void Coordinator::start_monitor_loop() {
    monitor_thread_ = std::thread([this] {
        while (running_.load(std::memory_order_acquire)) {
            {
                std::lock_guard<std::mutex> lock(state_mutex_);
                const auto now = std::chrono::steady_clock::now();
                for (auto& [node_id, state] : nodes_) {
                    if (!state.connected) {
                        continue;
                    }
                    if (now - state.last_heartbeat > heartbeat_timeout) {
                        disconnect_node_locked(node_id, "heartbeat timeout", true);
                    }
                }
                dispatch_pending_locked();
            }
            std::this_thread::sleep_for(std::chrono::milliseconds(250));
        }
    });
}

void Coordinator::accept_connections() {
    while (running_.load(std::memory_order_acquire) && server_.running()) {
        net::Socket socket = server_.accept_client();
        if (!socket.valid()) {
            if (!running_.load(std::memory_order_acquire)) {
                break;
            }
            std::this_thread::sleep_for(std::chrono::milliseconds(25));
            continue;
        }

        auto connection = std::make_shared<net::Socket>(std::move(socket));
        std::lock_guard<std::mutex> lock(state_mutex_);
        connection_threads_.emplace_back(&Coordinator::handle_connection, this, connection);
    }
}

void Coordinator::handle_connection(std::shared_ptr<net::Socket> socket) {
    int node_id = -1;
    std::string line;

    if (!socket->recv_line(line)) {
        return;
    }

    const auto hello = parse_protocol_message(line);
    if (!hello.has_value() || hello->type != MessageType::Hello || hello->fields.size() < 2) {
        return;
    }

    node_id = std::stoi(hello->fields[1]);
    {
        std::lock_guard<std::mutex> lock(state_mutex_);
        register_node(node_id, socket);
    }

    while (running_.load(std::memory_order_acquire) && socket->recv_line(line)) {
        const auto message = parse_protocol_message(line);
        if (!message.has_value()) {
            continue;
        }

        if (message->type == MessageType::Ready && message->fields.size() >= 2) {
            mark_ready(std::stoi(message->fields[1]));
        } else if (message->type == MessageType::Heartbeat && message->fields.size() >= 2) {
            const int current_node = std::stoi(message->fields[1]);
            std::lock_guard<std::mutex> lock(state_mutex_);
            auto it = nodes_.find(current_node);
            if (it != nodes_.end()) {
                it->second.last_heartbeat = std::chrono::steady_clock::now();
            }
        } else if (message->type == MessageType::Result && message->fields.size() >= 4) {
            mark_result(std::stoi(message->fields[1]), std::stoi(message->fields[2]), message->fields[3]);
        } else if (message->type == MessageType::Bye && message->fields.size() >= 2) {
            const int current_node = std::stoi(message->fields[1]);
            std::lock_guard<std::mutex> lock(state_mutex_);
            disconnect_node_locked(current_node, "node requested shutdown", true);
            break;
        }
    }

    if (node_id >= 0) {
        std::lock_guard<std::mutex> lock(state_mutex_);
        disconnect_node_locked(node_id, "connection closed", true);
    }
}

void Coordinator::register_node(int node_id, const std::shared_ptr<net::Socket>& socket) {
    auto& state = nodes_[node_id];
    state.node_id = node_id;
    state.connected = true;
    state.busy = false;
    state.last_heartbeat = std::chrono::steady_clock::now();
    state.socket = socket;
    state.inflight_task.reset();

    log_line("COORDINATOR", "node " + std::to_string(node_id) + " connected");
}

void Coordinator::mark_ready(int node_id) {
    auto it = nodes_.find(node_id);
    if (it == nodes_.end()) {
        return;
    }

    it->second.connected = true;
    it->second.busy = false;
    it->second.last_heartbeat = std::chrono::steady_clock::now();
    ready_nodes_.push_back(node_id);
    dispatch_pending_locked();
}

void Coordinator::mark_result(int node_id, int task_id, const std::string& output) {
    auto it = nodes_.find(node_id);
    if (it == nodes_.end()) {
        return;
    }

    if (it->second.inflight_task && it->second.inflight_task->id == task_id) {
        it->second.inflight_task.reset();
    }
    it->second.busy = false;
    it->second.last_heartbeat = std::chrono::steady_clock::now();

    results_.push_back(TaskResult{task_id, node_id, output, true, {}});
    ++completed_results_;

    log_line("COORDINATOR", "task " + std::to_string(task_id) + " completed by node " + std::to_string(node_id) + " => " + output);
    report_completion_if_done_locked();
    dispatch_pending_locked();
}

void Coordinator::disconnect_node_locked(int node_id, const std::string& reason, bool requeue_task) {
    auto it = nodes_.find(node_id);
    if (it == nodes_.end() || !it->second.connected) {
        return;
    }

    log_line("COORDINATOR", "node " + std::to_string(node_id) + " disconnected: " + reason);

    if (requeue_task && it->second.inflight_task.has_value()) {
        requeue_task_locked(*it->second.inflight_task);
    }

    if (it->second.socket) {
        it->second.socket->close();
    }
    it->second.socket.reset();
    it->second.inflight_task.reset();
    it->second.connected = false;
    it->second.busy = false;
}

void Coordinator::dispatch_pending_locked() {
    while (!pending_tasks_.empty() && !ready_nodes_.empty()) {
        const int node_id = ready_nodes_.front();
        ready_nodes_.pop_front();

        auto node_it = nodes_.find(node_id);
        if (node_it == nodes_.end() || !node_it->second.connected || node_it->second.busy || !node_it->second.socket) {
            continue;
        }

        Task task = pending_tasks_.front();
        pending_tasks_.pop_front();

        const std::string message = "TASK|" + std::to_string(task.id) + "|" + std::to_string(task.attempt) + "|" + task.payload;
        if (!node_it->second.socket->send_line(message)) {
            requeue_task_locked(task);
            disconnect_node_locked(node_id, "failed to send task", true);
            continue;
        }

        node_it->second.busy = true;
        node_it->second.inflight_task = task;
        node_it->second.last_heartbeat = std::chrono::steady_clock::now();

        log_line("COORDINATOR", "dispatched task " + std::to_string(task.id) + " to node " + std::to_string(node_id));
    }
}

void Coordinator::stop_all_nodes_locked(const std::string& reason) {
    if (shutdown_sent_) {
        return;
    }

    shutdown_sent_ = true;
    for (auto& [node_id, state] : nodes_) {
        if (state.socket && state.socket->valid()) {
            state.socket->send_line("SHUTDOWN|" + reason);
            state.socket->close();
        }
        state.connected = false;
        state.busy = false;
        state.socket.reset();
        state.inflight_task.reset();
    }
}

void Coordinator::enqueue_initial_tasks() {
    std::lock_guard<std::mutex> lock(state_mutex_);
    for (int task_id = 0; task_id < config_.task_count; ++task_id) {
        Task task;
        task.id = task_id;
        task.payload = "edge_sample_" + std::to_string(task_id % 5) + "_node" + std::to_string(task_id % 3);
        pending_tasks_.push_back(task);
    }
    dispatch_pending_locked();
}

void Coordinator::report_completion_if_done_locked() {
    if (!completion_signaled_ && completed_results_ >= config_.task_count) {
        completion_signaled_ = true;
        running_.store(false, std::memory_order_release);
        completion_cv_.notify_all();
    }
}

void Coordinator::requeue_task_locked(Task task) {
    task = make_retry_task(task);
    pending_tasks_.push_front(task);
    state_cv_.notify_all();
}

}  // namespace predictionrouting
