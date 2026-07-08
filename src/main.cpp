#include "predictionrouting/coordinator.hpp"
#include "predictionrouting/edge_node.hpp"

#include <chrono>
#include <iostream>
#include <thread>
#include <vector>

using namespace predictionrouting;

namespace {

int parse_int_arg(char** begin, char** end, const std::string& name, int default_value) {
    for (char** it = begin; it != end; ++it) {
        if (std::string(*it) == name && it + 1 != end) {
            return std::stoi(*(it + 1));
        }
    }
    return default_value;
}

bool has_flag(char** begin, char** end, const std::string& name) {
    for (char** it = begin; it != end; ++it) {
        if (std::string(*it) == name) {
            return true;
        }
    }
    return false;
}

}  // namespace

int main(int argc, char** argv) {
    try {
        SimulationConfig config;
        config.coordinator_port = parse_int_arg(argv, argv + argc, "--port", config.coordinator_port);
        config.node_count = parse_int_arg(argv, argv + argc, "--nodes", config.node_count);
        config.task_count = parse_int_arg(argv, argv + argc, "--tasks", config.task_count);
        config.fail_node_id = parse_int_arg(argv, argv + argc, "--fail-node", config.fail_node_id);
        config.fail_after_tasks = parse_int_arg(argv, argv + argc, "--fail-after", config.fail_after_tasks);
        config.enable_failure = !has_flag(argv, argv + argc, "--no-failure");

        log_line("MAIN", "starting simulation with " + std::to_string(config.node_count) + " nodes and " + std::to_string(config.task_count) + " tasks");

        Coordinator coordinator(config);
        std::thread coordinator_thread([&coordinator] { coordinator.run(); });

        std::this_thread::sleep_for(std::chrono::milliseconds(250));

        std::vector<std::thread> nodes;
        nodes.reserve(static_cast<std::size_t>(config.node_count));
        for (int node_id = 0; node_id < config.node_count; ++node_id) {
            nodes.emplace_back([node_id, config] {
                EdgeNode node(node_id, config);
                node.run();
            });
        }

        for (auto& node_thread : nodes) {
            if (node_thread.joinable()) {
                node_thread.join();
            }
        }

        if (coordinator_thread.joinable()) {
            coordinator_thread.join();
        }

        log_line("MAIN", "simulation finished successfully");
        return 0;
    } catch (const std::exception& ex) {
        std::cerr << "Fatal error: " << ex.what() << std::endl;
        return 1;
    }
}
