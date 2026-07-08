#include "predictionrouting/protocol.hpp"

#include <cstdlib>
#include <iostream>

using namespace predictionrouting;

namespace {

int failures = 0;

void expect(bool condition, const char* message) {
    if (!condition) {
        std::cerr << "FAILED: " << message << std::endl;
        ++failures;
    }
}

void test_parse_protocol_message() {
    auto parsed = parse_protocol_message("  TASK|42|3|edge_sample_1  ");
    expect(parsed.has_value(), "TASK message should parse");
    expect(parsed->type == MessageType::Task, "TASK message type");
    expect(parsed->fields.size() == 4, "TASK field count");
    expect(parsed->fields[1] == "42", "TASK id field");
    expect(parsed->fields[3] == "edge_sample_1", "TASK payload field");

    auto heartbeat = parse_protocol_message("HEARTBEAT|7");
    expect(heartbeat.has_value(), "HEARTBEAT message should parse");
    expect(heartbeat->type == MessageType::Heartbeat, "HEARTBEAT type");

    auto empty = parse_protocol_message("   ");
    expect(!empty.has_value(), "blank message should be ignored");
}

void test_retry_logic() {
    Task original;
    original.id = 17;
    original.attempt = 0;
    original.payload = "sample_payload";
    Task retry = make_retry_task(original);
    expect(retry.id == original.id, "retry keeps task id");
    expect(retry.payload == original.payload, "retry keeps payload");
    expect(retry.attempt == original.attempt + 1, "retry increments attempt");

    Task retry_again = make_retry_task(retry);
    expect(retry_again.attempt == 2, "second retry increments again");
}

}  // namespace

int main() {
    test_parse_protocol_message();
    test_retry_logic();
    if (failures != 0) {
        std::cerr << failures << " test(s) failed" << std::endl;
        return EXIT_FAILURE;
    }
    std::cout << "All protocol tests passed" << std::endl;
    return EXIT_SUCCESS;
}