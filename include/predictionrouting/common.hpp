#pragma once

#include <algorithm>
#include <chrono>
#include <cctype>
#include <cstdint>
#include <deque>
#include <iomanip>
#include <iostream>
#include <mutex>
#include <sstream>
#include <stdexcept>
#include <string>
#include <thread>
#include <vector>

namespace predictionrouting {

struct SimulationConfig {
    int coordinator_port = 5050;
    int node_count = 4;
    int task_count = 24;
    int fail_node_id = 1;
    int fail_after_tasks = 3;
    bool enable_failure = true;
};

struct Task {
    int id = 0;
    int attempt = 0;
    std::string payload;
};

struct TaskResult {
    int task_id = 0;
    int node_id = 0;
    std::string value;
    bool success = true;
    std::string error;
};

inline std::vector<std::string> split(const std::string& input, char delimiter) {
    std::vector<std::string> tokens;
    std::string current;
    std::istringstream stream(input);
    while (std::getline(stream, current, delimiter)) {
        tokens.push_back(current);
    }
    return tokens;
}

inline std::string join(const std::vector<std::string>& parts, char delimiter) {
    std::ostringstream out;
    for (std::size_t i = 0; i < parts.size(); ++i) {
        if (i > 0) {
            out << delimiter;
        }
        out << parts[i];
    }
    return out.str();
}

inline std::string trim(const std::string& value) {
    const auto begin = std::find_if_not(value.begin(), value.end(), [](unsigned char ch) {
        return std::isspace(ch) != 0;
    });
    const auto end = std::find_if_not(value.rbegin(), value.rend(), [](unsigned char ch) {
        return std::isspace(ch) != 0;
    }).base();
    if (begin >= end) {
        return {};
    }
    return std::string(begin, end);
}

inline std::string fake_prediction(const std::string& payload, int node_id) {
    std::size_t hash = std::hash<std::string>{}(payload + "#" + std::to_string(node_id));
    std::ostringstream out;
    out << "score=" << std::fixed << std::setprecision(4) << (static_cast<double>(hash % 10000) / 10000.0)
        << ", node=" << node_id << ", payload=" << payload;
    return out.str();
}

inline std::string now_stamp() {
    using clock = std::chrono::system_clock;
    const auto now = clock::now();
    const auto time = clock::to_time_t(now);
    std::tm tm{};
#ifdef _WIN32
    localtime_s(&tm, &time);
#else
    localtime_r(&time, &tm);
#endif
    std::ostringstream out;
    out << std::put_time(&tm, "%H:%M:%S");
    return out.str();
}

inline void log_line(const std::string& component, const std::string& message) {
    static std::mutex log_mutex;
    std::lock_guard<std::mutex> lock(log_mutex);
    std::cout << "[" << now_stamp() << "] " << component << " | " << message << std::endl;
}

}  // namespace predictionrouting
