#pragma once

#include <string>

namespace predictionrouting {

inline int parse_int_arg(char** begin, char** end, const std::string& name, int default_value) {
    for (char** it = begin; it != end; ++it) {
        if (std::string(*it) == name && it + 1 != end) {
            return std::stoi(*(it + 1));
        }
    }
    return default_value;
}

inline std::string parse_string_arg(char** begin, char** end, const std::string& name, const std::string& default_value) {
    for (char** it = begin; it != end; ++it) {
        if (std::string(*it) == name && it + 1 != end) {
            return *(it + 1);
        }
    }
    return default_value;
}

inline bool has_flag(char** begin, char** end, const std::string& name) {
    for (char** it = begin; it != end; ++it) {
        if (std::string(*it) == name) {
            return true;
        }
    }
    return false;
}

}  // namespace predictionrouting