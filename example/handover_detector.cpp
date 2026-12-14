// Handover detection example (experimental API).
//
// A HandoverDetector predicts conversational turn handovers from streaming audio. Like the Vad, it
// is a standalone object with its own lifecycle: it needs a dedicated handover model, its own
// initialization, and its own process call. It never modifies the audio it reads.

#include "aic_experimental.hpp"

#include <cstdlib>
#include <iostream>
#include <string>
#include <vector>

namespace aicx = aic::experimental;

// Reports the errors that need real handling: a bad license, or an authorization failure that can
// appear mid-stream. Returns true when the error was recognized and printed.
static bool print_error(aic::ErrorCode error)
{
    switch (error)
    {
    case aic::ErrorCode::LicenseFormatInvalid:
        std::cerr << "Invalid license key: check AIC_SDK_LICENSE.\n";
        return true;
    case aic::ErrorCode::LicenseVersionUnsupported:
        std::cerr << "Unsupported license version: update the SDK or license key.\n";
        return true;
    case aic::ErrorCode::LicenseExpired:
        std::cerr << "License expired: renew AIC_SDK_LICENSE.\n";
        return true;
    case aic::ErrorCode::ProcessingNotAllowed:
        std::cerr << "Processing not allowed: check AIC_SDK_LICENSE/network.\n";
        return true;
    default:
        return false;
    }
}

int main(int argc, char** argv)
{
    if (argc < 2 || argv[1] == nullptr)
    {
        std::cerr << "Usage: " << argv[0] << " <path/to/handover-model.aicmodel>\n";
        return 1;
    }

    auto model_path = std::string(argv[1]);
    std::cout << "Using handover model: " << model_path << "\n";

    std::cout << "Library version: " << aic::get_sdk_version() << "\n";
    std::cout << "Compatible model version: " << aic::get_compatible_model_version() << "\n";

    auto license_env = std::getenv("AIC_SDK_LICENSE");
    if (!license_env || std::string(license_env).empty())
    {
        std::cerr << "Error: AIC_SDK_LICENSE environment variable not set\n";
        std::cerr << "Please set it with: export AIC_SDK_LICENSE=your_license_key\n";
        return 1;
    }
    auto license_key = std::string(license_env);

    auto model_result = aic::Model::create_from_file(model_path);
    if (!model_result.ok())
    {
        std::cerr << "Model creation failed with error: " << static_cast<int>(model_result.error)
                  << "\n";
        return 1;
    }
    const auto model = model_result.take();

    // Only handover models are accepted. Other model types are rejected with
    // ErrorCode::ModelTypeUnsupported.
    auto detector_result = aicx::HandoverDetector::create(model, license_key);
    if (!detector_result.ok())
    {
        if (detector_result.error == aic::ErrorCode::ModelTypeUnsupported)
        {
            std::cerr << "Model is not a handover model\n";
        }
        else if (!print_error(detector_result.error))
        {
            std::cerr << "Handover detector creation failed with error: "
                      << static_cast<int>(detector_result.error) << "\n";
        }
        return 1;
    }
    auto detector = detector_result.take();

    // The model's own configuration gives the most frequent prediction updates.
    auto sample_rate = model.get_optimal_sample_rate();
    auto block_size  = model.get_optimal_block_size(sample_rate);
    std::cout << "Optimal sample rate: " << sample_rate << " Hz\n";
    std::cout << "Optimal block size: " << block_size << "\n";

    auto err = detector.initialize(sample_rate, block_size, false);
    if (err != aic::ErrorCode::Success)
    {
        std::cerr << "Handover detector initialization failed with error: " << static_cast<int>(err)
                  << "\n";
        return 1;
    }

    // The context carries the thread-safe control and query APIs and can be used while audio is
    // running.
    auto context_result = detector.create_context();
    if (!context_result.ok())
    {
        std::cerr << "Handover detector context creation failed with error: "
                  << static_cast<int>(context_result.error) << "\n";
        return 1;
    }
    auto context = context_result.take();

    // The threshold is applied to the model's handover probability. It has to be exceeded for a
    // model-specific minimum duration before a handover is reported.
    std::cout << "Default threshold: "
              << context.get_parameter(aicx::HandoverDetectorParameter::Threshold) << "\n";
    if (context.set_parameter(aicx::HandoverDetectorParameter::Threshold, 0.6f) ==
        aic::ErrorCode::Success)
    {
        std::cout << "Threshold: "
                  << context.get_parameter(aicx::HandoverDetectorParameter::Threshold) << "\n";
    }

    // How far behind its input the published prediction is. This delay is not applied to the
    // audio, the detector never modifies the buffer.
    std::cout << "Prediction delay: " << context.get_prediction_delay() << " samples\n";

    // All audio APIs are mono.
    auto audio = std::vector<float>(block_size, 0.0f);

    err = detector.process(audio.data(), audio.size());
    if (err != aic::ErrorCode::Success)
    {
        if (!print_error(err))
        {
            std::cerr << "Handover detection failed with error: " << static_cast<int>(err) << "\n";
        }
        return 1;
    }
    std::cout << "Handover detection succeeded\n";

    // Reading a detection consumes it: a second read returns false until a new handover is
    // detected.
    std::cout << "Handover detected: " << (context.is_handover_detected() ? "yes" : "no") << "\n";

    // The model's direct output, without thresholding or duration checks.
    std::cout << "Raw handover probability: " << context.get_raw_handover_probability() << "\n";

    // Clears the published prediction immediately and requests a reset of the detector state
    // before the next process call. The detector stays initialized.
    if (context.reset() == aic::ErrorCode::Success)
    {
        std::cout << "Handover detector reset succeeded\n";
    }

    std::cout << "Handover detection example completed\n";
    return 0;
}
