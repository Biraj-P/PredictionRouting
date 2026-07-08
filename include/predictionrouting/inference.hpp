#pragma once

#include <memory>
#include <string>

namespace predictionrouting {

class InferenceEngine {
public:
    virtual ~InferenceEngine() = default;
    virtual std::string infer(const std::string& payload, int node_id) = 0;
};

std::shared_ptr<InferenceEngine> create_default_inference_engine();
std::shared_ptr<InferenceEngine> load_inference_engine_from_plugin(const std::string& library_path);
std::shared_ptr<InferenceEngine> create_active_inference_engine();

}  // namespace predictionrouting