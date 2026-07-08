#include "predictionrouting/common.hpp"
#include "predictionrouting/inference.hpp"

#include <cctype>
#include <cmath>
#include <cstdlib>
#include <sstream>
#include <stdexcept>
#include <utility>

#ifdef _WIN32
#define NOMINMAX
#include <windows.h>
#else
#include <dlfcn.h>
#endif

namespace predictionrouting {
namespace {

class LinearInferenceEngine final : public InferenceEngine {
public:
    std::string infer(const std::string& payload, int node_id) override {
        double length_feature = static_cast<double>(payload.size());
        double digit_feature = 0.0;
        double alpha_feature = 0.0;
        for (unsigned char ch : payload) {
            if (std::isdigit(ch) != 0) {
                digit_feature += 1.0;
            }
            if (std::isalpha(ch) != 0) {
                alpha_feature += 1.0;
            }
        }

        const double raw_score = (0.08 * length_feature) + (0.19 * digit_feature) + (0.03 * alpha_feature) + (0.11 * static_cast<double>(node_id));
        const double probability = 1.0 / (1.0 + std::exp(-raw_score));

        std::ostringstream out;
        out << "score=" << probability << ", node=" << node_id << ", len=" << payload.size() << ", payload=" << payload;
        return out.str();
    }
};

std::shared_ptr<InferenceEngine> make_default_engine() {
    return std::make_shared<LinearInferenceEngine>();
}

}  // namespace

std::shared_ptr<InferenceEngine> create_default_inference_engine() {
    return make_default_engine();
}

std::shared_ptr<InferenceEngine> load_inference_engine_from_plugin(const std::string& library_path) {
    if (library_path.empty()) {
        return {};
    }

#ifdef _WIN32
    HMODULE module = LoadLibraryA(library_path.c_str());
    if (module == nullptr) {
        return {};
    }

    using create_fn = InferenceEngine* (*)();
    using destroy_fn = void (*)(InferenceEngine*);

    auto create = reinterpret_cast<create_fn>(GetProcAddress(module, "predictionrouting_create_inference_engine"));
    auto destroy = reinterpret_cast<destroy_fn>(GetProcAddress(module, "predictionrouting_destroy_inference_engine"));
    if (create == nullptr || destroy == nullptr) {
        FreeLibrary(module);
        return {};
    }

    InferenceEngine* raw_engine = create();
    if (raw_engine == nullptr) {
        FreeLibrary(module);
        return {};
    }

    return std::shared_ptr<InferenceEngine>(raw_engine, [module, destroy](InferenceEngine* engine) {
        destroy(engine);
        FreeLibrary(module);
    });
#else
    void* module = dlopen(library_path.c_str(), RTLD_NOW);
    if (module == nullptr) {
        return {};
    }

    using create_fn = InferenceEngine* (*)();
    using destroy_fn = void (*)(InferenceEngine*);

    auto create = reinterpret_cast<create_fn>(dlsym(module, "predictionrouting_create_inference_engine"));
    auto destroy = reinterpret_cast<destroy_fn>(dlsym(module, "predictionrouting_destroy_inference_engine"));
    if (create == nullptr || destroy == nullptr) {
        dlclose(module);
        return {};
    }

    InferenceEngine* raw_engine = create();
    if (raw_engine == nullptr) {
        dlclose(module);
        return {};
    }

    return std::shared_ptr<InferenceEngine>(raw_engine, [module, destroy](InferenceEngine* engine) {
        destroy(engine);
        dlclose(module);
    });
#endif
}

std::shared_ptr<InferenceEngine> create_active_inference_engine() {
    if (const char* plugin_path = std::getenv("PREDICTION_ROUTING_MODEL_PLUGIN"); plugin_path != nullptr) {
        if (auto plugin_engine = load_inference_engine_from_plugin(plugin_path); plugin_engine) {
            log_line("NODE", "loaded inference plugin from " + std::string(plugin_path));
            return plugin_engine;
        }
        log_line("NODE", "could not load inference plugin, falling back to built-in model");
    }
    return make_default_engine();
}

}  // namespace predictionrouting