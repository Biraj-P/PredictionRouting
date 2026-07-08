#pragma once

#include "predictionrouting/common.hpp"
#include "predictionrouting/inference.hpp"
#include "predictionrouting/protocol.hpp"
#include "predictionrouting/tcp.hpp"

#include <atomic>
#include <string>

namespace predictionrouting {

class EdgeNode {
public:
    EdgeNode(int node_id, SimulationConfig config, std::string host = "127.0.0.1");

    void run();

private:
    void start_heartbeat_loop(net::Socket& socket);
    bool send_ready(net::Socket& socket);

    int node_id_ = 0;
    SimulationConfig config_;
    std::string host_;
    std::atomic<bool> running_{false};
    std::atomic<int> processed_tasks_{0};
};

}  // namespace predictionrouting
