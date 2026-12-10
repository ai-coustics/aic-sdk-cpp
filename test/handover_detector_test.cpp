// Integration coverage for the experimental HandoverDetector: detection and its consumption,
// shared contexts, parameters, read-only processing, reset and reinitialization, and lifetimes.
//
// A threshold of 0 makes every model frame exceed it, so a block longer than the model's minimum
// detection duration (16 frames for handover-1.0) deterministically produces one detection.
//
// Usage:
//   aic-sdk-handover-detector-test <handover-model> <enhancement-model>

#include "aic_experimental.hpp"

#include <cmath>
#include <cstdlib>
#include <iostream>
#include <limits>
#include <stdexcept>
#include <string>
#include <type_traits>
#include <vector>

namespace aicx = aic::experimental;

static_assert(!std::is_copy_constructible<aicx::HandoverDetector>::value, "Unique ownership");
static_assert(!std::is_copy_assignable<aicx::HandoverDetector>::value, "Unique ownership");
static_assert(std::is_nothrow_move_constructible<aicx::HandoverDetector>::value, "Movable handle");
static_assert(std::is_nothrow_move_assignable<aicx::HandoverDetector>::value, "Movable handle");
static_assert(!std::is_copy_constructible<aicx::HandoverDetectorContext>::value,
              "Unique ownership");
static_assert(!std::is_copy_assignable<aicx::HandoverDetectorContext>::value, "Unique ownership");
static_assert(std::is_nothrow_move_constructible<aicx::HandoverDetectorContext>::value,
              "Movable handle");
static_assert(std::is_nothrow_move_assignable<aicx::HandoverDetectorContext>::value,
              "Movable handle");

namespace
{

const auto kThreshold = aicx::HandoverDetectorParameter::Threshold;

void require(bool condition, const std::string& message)
{
    if (!condition)
        throw std::runtime_error(message);
}

void check(aic::ErrorCode code, const std::string& what)
{
    if (code != aic::ErrorCode::Success)
        throw std::runtime_error(what + ": SDK error " + std::to_string(static_cast<int>(code)));
}

void expect(aic::ErrorCode actual, aic::ErrorCode expected, const std::string& what)
{
    if (actual != expected)
        throw std::runtime_error(what + ": expected error " +
                                 std::to_string(static_cast<int>(expected)) + ", got " +
                                 std::to_string(static_cast<int>(actual)));
}

template <typename T> T take(aic::Result<T>&& result, const std::string& what)
{
    check(result.error, what);
    return result.take();
}

} // namespace

int main(int argc, char** argv)
{
    try
    {
        require(argc == 3, "Usage: handover-detector-test <handover-model> <enhancement-model>");
        const char* license_env = std::getenv("AIC_SDK_LICENSE");
        require(license_env && *license_env, "Set AIC_SDK_LICENSE to run this test");
        const std::string license(license_env);

        {
            auto enhancement_model =
                take(aic::Model::create_from_file(argv[2]), "Enhancement model");
            expect(aicx::HandoverDetector::create(enhancement_model, license).error,
                   aic::ErrorCode::ModelTypeUnsupported, "Enhancement model");
        }

        const uint32_t sample_rate = 16000;
        const size_t   block_size  = 240 * 20; // Longer than the minimum detection duration.

        // Return live contexts after the model and the detector have been destroyed.
        std::vector<aicx::HandoverDetectorContext> survivors;
        {
            auto model    = take(aic::Model::create_from_file(argv[1]), "Handover model");
            auto detector = take(aicx::HandoverDetector::create(model, license), "Detector");
            auto context  = take(detector.create_context(), "Context");
            auto other    = take(detector.create_context(), "Other context");

            // The detector keeps the model data alive.
            {
                auto destroyed = std::move(model);
            }

            std::vector<float> audio(block_size, 0.1f);
            const auto         original = audio;
            expect(detector.process(audio.data(), audio.size()), aic::ErrorCode::NotInitialized,
                   "Process before initialize");

            // Parameters are shared by all contexts and validated.
            const float default_threshold = context.get_parameter(kThreshold);
            require(default_threshold > 0.0f && default_threshold <= 1.0f,
                    "Default threshold must be a probability");
            for (float invalid : {-0.1f, 1.1f, std::numeric_limits<float>::quiet_NaN(),
                                  std::numeric_limits<float>::infinity()})
            {
                expect(context.set_parameter(kThreshold, invalid),
                       aic::ErrorCode::ParameterOutOfRange, "Threshold out of range");
            }
            require(context.get_parameter(kThreshold) == default_threshold,
                    "Rejected values must not change the threshold");
            check(context.set_parameter(kThreshold, 0.0f), "set_parameter");
            require(other.get_parameter(kThreshold) == 0.0f, "Contexts must share parameters");
            require(context.update_bearer_token("not a token") != aic::ErrorCode::Success,
                    "An invalid token must be rejected");

            check(detector.initialize(sample_rate, block_size, true), "initialize");
            require(context.get_prediction_delay() > 0, "Detector must report a prediction delay");
            require(!context.is_handover_detected(), "Initial detection must be false");
            require(context.get_raw_handover_probability() == 0.0f,
                    "Initial probability must be 0");

            // Detection is consumed by the first reader, also across contexts.
            check(detector.process(audio.data(), audio.size()), "process");
            require(audio == original, "Processing must not modify the audio");
            require(context.is_handover_detected(), "Threshold 0 must detect a handover");
            require(!context.is_handover_detected(), "Reading must consume the detection");
            require(!other.is_handover_detected(), "Contexts compete for the same detection");
            const float probability = context.get_raw_handover_probability();
            require(std::isfinite(probability), "Raw probability must be finite");

            // Failed calls and calls completing no model frame publish nothing new.
            expect(detector.process(audio.data(), audio.size() + 1),
                   aic::ErrorCode::AudioConfigMismatch, "Process of a too long block");
            check(detector.process(audio.data(), 1), "Process of one sample");
            require(!context.is_handover_detected(), "No new detection without a full frame");
            require(context.get_raw_handover_probability() == probability,
                    "Probability must be unchanged without a full frame");

            // Reset clears predictions immediately and keeps parameters.
            check(context.reset(), "reset");
            require(context.get_raw_handover_probability() == 0.0f,
                    "Reset must clear the probability");
            require(other.get_parameter(kThreshold) == 0.0f, "Reset must retain parameters");
            check(detector.process(audio.data(), audio.size()), "process");
            require(context.is_handover_detected(), "Detection after reset");
            check(detector.process(audio.data(), audio.size()), "process");
            require(!context.is_handover_detected(), "A sustained run must not fire twice");

            // Reinitialization clears predictions and keeps parameters.
            check(detector.process(audio.data(), audio.size()), "process");
            check(detector.initialize(48000, 720, false), "Reinitialize");
            require(!context.is_handover_detected(), "Reinitialization must clear detections");
            require(context.get_raw_handover_probability() == 0.0f,
                    "Reinitialization must clear the probability");
            require(context.get_parameter(kThreshold) == 0.0f,
                    "Reinitialization must retain parameters");

            check(detector.terminate_session(), "terminate_session");

            auto moved = std::move(detector);
            survivors.push_back(std::move(context));
            survivors.push_back(std::move(other));
        }

        check(survivors[0].set_parameter(kThreshold, 0.5f), "set_parameter after destruction");
        require(survivors[1].get_parameter(kThreshold) == 0.5f,
                "Surviving contexts must keep sharing parameters");
        check(survivors[0].reset(), "reset after destruction");
        require(!survivors[1].is_handover_detected() &&
                    survivors[1].get_raw_handover_probability() == 0.0f,
                "Surviving contexts must remain usable");

        std::cout << "Handover detector integration checks passed\n";
        return 0;
    }
    catch (const std::exception& error)
    {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
