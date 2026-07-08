#pragma once

#include "predictionrouting/common.hpp"
#include "predictionrouting/protocol.hpp"
#include "predictionrouting/tcp.hpp"

#include <atomic>
#include <chrono>
#include <condition_variable>
#include <deque>
#include <memory>
#include <mutex>
#include <optional>
#include <thread>
#include <unordered_map>
#include <vector>

namespace predictionrouting {

class Coordinator {
public:
    explicit Coordinator(SimulationConfig config);

    void run();

private:
    struct NodeState {
        int node_id = -1;
        bool connected = false;
        bool busy = false;
        std::chrono::steady_clock::time_point last_heartbeat;
        std::shared_ptr<net::Socket> socket;
        std::optional<Task> inflight_task;
    };

    void start_accept_loop();
    void start_monitor_loop();
    void accept_connections();
    void handle_connection(std::shared_ptr<net::Socket> socket);

    void register_node(int node_id, const std::shared_ptr<net::Socket>& socket);
    void mark_ready(int node_id);
    void mark_result(int node_id, int task_id, const std::string& output);
    void disconnect_node_locked(int node_id, const std::string& reason, bool requeue_task);
    void dispatch_pending_locked();
    void stop_all_nodes_locked(const std::string& reason);
    void enqueue_initial_tasks();
    void report_completion_if_done_locked();
    void requeue_task_locked(Task task);

    SimulationConfig config_;
    net::TcpServer server_;
    std::atomic<bool> running_{false};

    std::mutex state_mutex_;
    std::condition_variable completion_cv_;
    std::condition_variable state_cv_;
    std::deque<Task> pending_tasks_;
    std::deque<int> ready_nodes_;
    std::unordered_map<int, NodeState> nodes_;
    std::vector<TaskResult> results_;
    std::vector<std::thread> connection_threads_;
    std::thread accept_thread_;
    std::thread monitor_thread_;

    int completed_results_ = 0;
    bool completion_signaled_ = false;
    bool shutdown_sent_ = false;
};

}  // namespace predictionrouting
