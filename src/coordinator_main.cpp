#include "predictionrouting/cli.hpp"
#include "predictionrouting/coordinator.hpp"

#include <exception>
#include <iostream>

using namespace predictionrouting;

int main(int argc, char** argv) {
    try {
        SimulationConfig config;
        config.coordinator_port = parse_int_arg(argv, argv + argc, "--port", config.coordinator_port);
        config.task_count = parse_int_arg(argv, argv + argc, "--tasks", config.task_count);
        Coordinator coordinator(config);
        coordinator.run();
        return 0;
    } catch (const std::exception& ex) {
        std::cerr << "Fatal error: " << ex.what() << std::endl;
        return 1;
    }
}