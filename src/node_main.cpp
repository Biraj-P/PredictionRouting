#include "predictionrouting/cli.hpp"
#include "predictionrouting/edge_node.hpp"

#include <exception>
#include <iostream>

using namespace predictionrouting;

int main(int argc, char** argv) {
    try {
        SimulationConfig config;
        config.coordinator_port = parse_int_arg(argv, argv + argc, "--port", config.coordinator_port);
        config.fail_node_id = parse_int_arg(argv, argv + argc, "--fail-node", config.fail_node_id);
        config.fail_after_tasks = parse_int_arg(argv, argv + argc, "--fail-after", config.fail_after_tasks);
        config.enable_failure = !has_flag(argv, argv + argc, "--no-failure");

        const int node_id = parse_int_arg(argv, argv + argc, "--id", 0);
        const std::string host = parse_string_arg(argv, argv + argc, "--host", "127.0.0.1");

        EdgeNode node(node_id, config, host);
        node.run();
        return 0;
    } catch (const std::exception& ex) {
        std::cerr << "Fatal error: " << ex.what() << std::endl;
        return 1;
    }
}