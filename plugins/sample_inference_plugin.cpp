#include "predictionrouting/inference.hpp"

#include <cmath>
#include <cctype>
#include <memory>
#include <sstream>
#include <string>

#if defined(_WIN32)
#define PR_EXPORT extern "C" __declspec(dllexport)
#else
#define PR_EXPORT extern "C" __attribute__((visibility("default")))
#endif

namespace {

class SamplePluginInferenceEngine final : public predictionrouting::InferenceEngine {
public:
    std::string infer(const std::string& payload, int node_id) override {
        double uppercase = 0.0;
        double lowercase = 0.0;
        double punctuation = 0.0;
        for (unsigned char ch : payload) {
            if (std::isupper(ch) != 0) {
                uppercase += 1.0;
            } else if (std::islower(ch) != 0) {
                lowercase += 1.0;
            } else if (std::ispunct(ch) != 0) {
                punctuation += 1.0;
            }
        }

        const double raw = (0.17 * uppercase) + (0.09 * lowercase) + (0.21 * punctuation) + (0.05 * static_cast<double>(node_id));
        const double score = 1.0 / (1.0 + std::exp(-raw));

        std::ostringstream out;
        out << "plugin_score=" << score << ", node=" << node_id << ", payload=" << payload;
        return out.str();
    }
};

}  // namespace

PR_EXPORT predictionrouting::InferenceEngine* predictionrouting_create_inference_engine() {
    return new SamplePluginInferenceEngine();
}

PR_EXPORT void predictionrouting_destroy_inference_engine(predictionrouting::InferenceEngine* engine) {
    delete engine;
}