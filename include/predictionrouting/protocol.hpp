#pragma once

#include "predictionrouting/common.hpp"

#include <optional>

namespace predictionrouting {

enum class MessageType {
    Unknown,
    Hello,
    Ready,
    Heartbeat,
    Task,
    Result,
    Shutdown,
    Bye,
};

struct ProtocolMessage {
    MessageType type = MessageType::Unknown;
    std::vector<std::string> fields;
};

inline MessageType parse_message_type(const std::string& token) {
    if (token == "HELLO") return MessageType::Hello;
    if (token == "READY") return MessageType::Ready;
    if (token == "HEARTBEAT") return MessageType::Heartbeat;
    if (token == "TASK") return MessageType::Task;
    if (token == "RESULT") return MessageType::Result;
    if (token == "SHUTDOWN") return MessageType::Shutdown;
    if (token == "BYE") return MessageType::Bye;
    return MessageType::Unknown;
}

inline std::optional<ProtocolMessage> parse_protocol_message(const std::string& line) {
    const std::string cleaned = trim(line);
    if (cleaned.empty()) {
        return std::nullopt;
    }

    ProtocolMessage message;
    message.fields = split(cleaned, '|');
    if (message.fields.empty()) {
        return std::nullopt;
    }
    message.type = parse_message_type(message.fields.front());
    return message;
}

inline Task make_retry_task(Task task) {
    ++task.attempt;
    return task;
}

}  // namespace predictionrouting