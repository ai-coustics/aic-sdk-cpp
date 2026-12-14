// Batch enhancement example (experimental API).
//
// A BatchEnhancer runs one enhancement model for several audio streams at once. Each stream
// submits one mono block at a time; BatchEnhancer::run processes everything submitted so far in
// a batch, and each stream then receives its enhanced block.
//
// To keep the flow easy to follow, this example drives all streams and the enhancer from a single
// thread. In a real application each stream usually lives on its own audio thread, and run is
// called from a dedicated processing thread, for example when the all-submitted callback fires.
//
// Pass "cuda" as the second argument to run the model on an NVIDIA GPU instead of the CPU.

#include "aic_experimental.hpp"

#include <atomic>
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
    case aic::ErrorCode::BackendUnsupported:
        std::cerr << "CUDA is not supported by this build of the SDK.\n";
        return true;
    case aic::ErrorCode::DeviceUnavailable:
        std::cerr << "No usable GPU: check the CUDA driver, cuBLAS and cuDNN.\n";
        return true;
    case aic::ErrorCode::DeviceOutOfMemory:
        std::cerr << "Not enough GPU memory: reduce the number of streams or the block length.\n";
        return true;
    default:
        return false;
    }
}

// Callbacks may run on any thread, possibly inside the SDK call that triggers them. They must be
// short, must not block and must not call SDK functions, so these only set or count a flag.
static void on_all_submitted(void* user_data)
{
    static_cast<std::atomic<bool>*>(user_data)->store(true);
}

static void on_block_done(void* user_data)
{
    static_cast<std::atomic<int>*>(user_data)->fetch_add(1);
}

int main(int argc, char** argv)
{
    if (argc < 2 || argv[1] == nullptr)
    {
        std::cerr << "Usage: " << argv[0] << " <path/to/model.aicmodel> [cpu|cuda]\n";
        return 1;
    }

    auto model_path = std::string(argv[1]);
    auto use_cuda   = argc > 2 && argv[2] != nullptr && std::string(argv[2]) == "cuda";
    std::cout << "Using model: " << model_path << "\n";
    std::cout << "Backend: " << (use_cuda ? "CUDA" : "CPU") << "\n";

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

    auto sample_rate = model.get_optimal_sample_rate();
    auto block_size  = model.get_optimal_block_size(sample_rate);
    std::cout << "Optimal sample rate: " << sample_rate << " Hz\n";
    std::cout << "Optimal block size: " << block_size << "\n";

    // The enhancer pre-allocates memory for a fixed number of streams, each submitting blocks of
    // up to the given duration. The duration is rounded up to whole model hops.
    const size_t num_streams         = 2;
    const float  max_block_length_ms = 1000.0f * block_size / sample_rate;

    // Data used by callbacks must stay alive until they have been called. Destroying a stream
    // or the enhancer calls pending callbacks, so this is declared before them and outlives them,
    // also when returning early on an error.
    std::atomic<bool> all_submitted(false);
    std::atomic<int>  completed(0);

    auto enhancer_result =
        use_cuda
            ? aicx::BatchEnhancer::create_cuda(model, num_streams, max_block_length_ms, license_key)
            : aicx::BatchEnhancer::create_cpu(model, num_streams, max_block_length_ms, license_key);
    if (!enhancer_result.ok())
    {
        if (enhancer_result.error == aic::ErrorCode::ModelTypeUnsupported)
        {
            std::cerr << "Model is not an enhancement or bypass model\n";
        }
        else if (!print_error(enhancer_result.error))
        {
            std::cerr << "Batch enhancer creation failed with error: "
                      << static_cast<int>(enhancer_result.error) << "\n";
        }
        return 1;
    }
    auto enhancer = enhancer_result.take();
    std::cout << "Maximum block length per stream: "
              << enhancer.get_max_audio_duration_ms_per_stream() << " ms\n";

    // Each stream has its own audio configuration, parameters and processing state.
    std::vector<aicx::BatchEnhancerStream>        streams;
    std::vector<aicx::BatchEnhancerStreamContext> contexts;
    for (size_t i = 0; i < num_streams; ++i)
    {
        auto stream_result = enhancer.create_stream();
        if (!stream_result.ok())
        {
            std::cerr << "Stream creation failed with error: "
                      << static_cast<int>(stream_result.error) << "\n";
            return 1;
        }
        streams.push_back(stream_result.take());

        auto err = streams.back().initialize(sample_rate, block_size, false);
        if (err != aic::ErrorCode::Success)
        {
            std::cerr << "Stream initialization failed with error: " << static_cast<int>(err)
                      << "\n";
            return 1;
        }

        auto context_result = streams.back().create_context();
        if (!context_result.ok())
        {
            std::cerr << "Stream context creation failed with error: "
                      << static_cast<int>(context_result.error) << "\n";
            return 1;
        }
        contexts.push_back(context_result.take());
    }

    // The enhancement level is set per stream.
    contexts[0].set_parameter(aic::EnhancerParameter::EnhancementLevel, 1.0f);
    contexts[1].set_parameter(aic::EnhancerParameter::EnhancementLevel, 0.5f);
    for (size_t i = 0; i < num_streams; ++i)
    {
        std::cout << "Stream " << i << " enhancement level: "
                  << contexts[i].get_parameter(aic::EnhancerParameter::EnhancementLevel)
                  << ", audio delay: " << contexts[i].get_audio_delay() << " samples\n";
    }

    // All audio APIs are mono: one buffer per stream.
    std::vector<std::vector<float>> audio(num_streams, std::vector<float>(block_size, 0.0f));

    const int num_blocks = 10;
    for (int block = 0; block < num_blocks; ++block)
    {
        // Ask to be notified once every stream has a block queued. The callback is consumed when
        // called, so it is registered again for each round. All callbacks of the previous round
        // have been called, so the flags can be reset.
        all_submitted.store(false);
        completed.store(0);
        auto err = enhancer.register_all_submitted_callback(on_all_submitted, &all_submitted);
        if (err != aic::ErrorCode::Success)
        {
            std::cerr << "Callback registration failed with error: " << static_cast<int>(err)
                      << "\n";
            return 1;
        }

        // Each stream submits one block. The block is copied, so the buffer can be reused right
        // away. The completion callback is called exactly once for every accepted block.
        for (size_t i = 0; i < num_streams; ++i)
        {
            err = streams[i].submit(audio[i].data(), audio[i].size(), on_block_done, &completed);
            if (err != aic::ErrorCode::Success)
            {
                if (!print_error(err))
                {
                    std::cerr << "Submission failed with error: " << static_cast<int>(err) << "\n";
                }
                return 1;
            }
        }

        if (!all_submitted.load())
        {
            std::cerr << "Expected the all-submitted callback after every stream submitted\n";
            return 1;
        }

        // Runs the model on everything submitted so far, as one batch.
        err = enhancer.run();
        if (err != aic::ErrorCode::Success)
        {
            if (!print_error(err))
            {
                std::cerr << "Batch processing failed with error: " << static_cast<int>(err)
                          << "\n";
            }
            return 1;
        }

        // Each stream collects its enhanced block, which makes room for its next submission.
        // ErrorCode::NotReady would mean that the block has not been processed yet.
        for (size_t i = 0; i < num_streams; ++i)
        {
            err = streams[i].receive(audio[i].data(), audio[i].size());
            if (err != aic::ErrorCode::Success)
            {
                if (!print_error(err))
                {
                    std::cerr << "Receiving failed with error: " << static_cast<int>(err) << "\n";
                }
                return 1;
            }
        }

        // run processed every block on this thread and called each block's completion callback.
        if (completed.load() != static_cast<int>(num_streams))
        {
            std::cerr << "Expected one completion callback per stream\n";
            return 1;
        }
    }
    std::cout << "Processed " << num_blocks << " blocks for each of " << num_streams
              << " streams\n";

    // Requests a reset of the stream's processing state before its next submission.
    if (contexts[0].reset() == aic::ErrorCode::Success)
    {
        std::cout << "Stream reset succeeded\n";
    }

    std::cout << "Batch enhancement example completed\n";
    return 0;
}
