// Integration coverage for the experimental BatchEnhancer.
//
// The batch enhancer must produce exactly the same output as one Enhancer per stream. This is
// checked for streams with different sample rates and block sizes, including a variable block
// size, a non-default parameter and a mid-stream reset, both when one thread drives everything and
// when every stream and the enhancer run on their own threads. The remaining checks cover the
// error paths, callbacks and lifetimes of the C++ wrapper.
//
// Usage:
//   aic-sdk-batch-enhancer-test <enhancement-model> <vad-model> <input.wav>

#include "aic_experimental.hpp"
#include "wav_io.hpp"

#include <atomic>
#include <cmath>
#include <condition_variable>
#include <cstdlib>
#include <iostream>
#include <limits>
#include <mutex>
#include <stdexcept>
#include <string>
#include <thread>
#include <type_traits>
#include <vector>

namespace aicx = aic::experimental;

static_assert(!std::is_copy_constructible<aicx::BatchEnhancer>::value, "Unique ownership");
static_assert(!std::is_copy_assignable<aicx::BatchEnhancer>::value, "Unique ownership");
static_assert(std::is_nothrow_move_constructible<aicx::BatchEnhancer>::value, "Movable handle");
static_assert(std::is_nothrow_move_assignable<aicx::BatchEnhancer>::value, "Movable handle");
static_assert(!std::is_copy_constructible<aicx::BatchEnhancerStream>::value, "Unique ownership");
static_assert(!std::is_copy_assignable<aicx::BatchEnhancerStream>::value, "Unique ownership");
static_assert(std::is_nothrow_move_constructible<aicx::BatchEnhancerStream>::value,
              "Movable handle");
static_assert(std::is_nothrow_move_assignable<aicx::BatchEnhancerStream>::value, "Movable handle");
static_assert(!std::is_copy_constructible<aicx::BatchEnhancerStreamContext>::value,
              "Unique ownership");
static_assert(!std::is_copy_assignable<aicx::BatchEnhancerStreamContext>::value,
              "Unique ownership");
static_assert(std::is_nothrow_move_constructible<aicx::BatchEnhancerStreamContext>::value,
              "Movable handle");
static_assert(std::is_nothrow_move_assignable<aicx::BatchEnhancerStreamContext>::value,
              "Movable handle");

namespace
{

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

void count_call(void* user_data)
{
    static_cast<std::atomic<int>*>(user_data)->fetch_add(1);
}

// Number of blocks each stream processes in the comparison tests.
const size_t kBlocks = 50;
// Stream 1 is reset before this block, on both the batch and the reference side.
const size_t kResetBlock = kBlocks / 2;
// Stream 2 runs with this enhancement level instead of the default.
const float kStream2Level = 0.7f;

struct StreamConfig
{
    uint32_t sample_rate;
    size_t   block_size;
    bool     variable_block_size;
};

// Stream formats with different sample rates and block sizes, all at most 32 ms long.
const StreamConfig kConfigs[] = {
    {16000, 240, false},
    {48000, 1000, false},
    {44100, 1000, true},
};
const size_t kNumStreams = sizeof(kConfigs) / sizeof(kConfigs[0]);
const float  kMaxBlockMs = 32.0f;

// Block `index` of stream `stream_index`. The fixture's samples are reused at every sample rate;
// only the output's equality to the reference matters, not what the signal sounds like.
std::vector<float> make_block(const std::vector<float>& signal, size_t stream_index, size_t index)
{
    const StreamConfig& config = kConfigs[stream_index];
    const size_t        length =
        config.variable_block_size ? (index * 97) % config.block_size + 1 : config.block_size;
    std::vector<float> block(length);
    for (size_t i = 0; i < length; ++i)
    {
        block[i] = signal[(stream_index * 7919 + index * config.block_size + i) % signal.size()];
    }
    return block;
}

// The output of an ordinary Enhancer for the given stream.
std::vector<std::vector<float>> reference(const aic::Model& model, const std::string& license,
                                          const std::vector<float>& signal, size_t stream_index)
{
    const StreamConfig& config   = kConfigs[stream_index];
    auto                enhancer = take(aic::Enhancer::create(model, license), "Enhancer");
    check(enhancer.initialize(config.sample_rate, config.block_size, config.variable_block_size),
          "Enhancer initialize");
    auto context = take(enhancer.create_context(), "Enhancer context");
    if (stream_index == 2)
        check(context.set_parameter(aic::EnhancerParameter::EnhancementLevel, kStream2Level),
              "Enhancer set_parameter");

    std::vector<std::vector<float>> output;
    for (size_t index = 0; index < kBlocks; ++index)
    {
        if (stream_index == 1 && index == kResetBlock)
            check(context.reset(), "Enhancer reset");
        auto block = make_block(signal, stream_index, index);
        check(enhancer.process(block.data(), block.size()), "Enhancer process");
        output.push_back(block);
    }
    return output;
}

// Creates and configures one stream per entry of kConfigs.
void create_streams(const aicx::BatchEnhancer&                     enhancer,
                    std::vector<aicx::BatchEnhancerStream>&        streams,
                    std::vector<aicx::BatchEnhancerStreamContext>& contexts)
{
    for (size_t s = 0; s < kNumStreams; ++s)
    {
        streams.push_back(take(enhancer.create_stream(), "create_stream"));
        const StreamConfig& config = kConfigs[s];
        check(streams.back().initialize(config.sample_rate, config.block_size,
                                        config.variable_block_size),
              "Stream initialize");
        contexts.push_back(take(streams.back().create_context(), "Stream context"));
    }
    check(contexts[2].set_parameter(aic::EnhancerParameter::EnhancementLevel, kStream2Level),
          "Stream set_parameter");
    require(contexts[2].get_parameter(aic::EnhancerParameter::EnhancementLevel) == kStream2Level,
            "Stream parameter must round-trip");
    require(contexts[0].get_parameter(aic::EnhancerParameter::EnhancementLevel) != kStream2Level,
            "Stream parameters must be independent");
}

void compare(const aic::Model& model, const std::string& license, const std::vector<float>& signal,
             const std::vector<std::vector<std::vector<float>>>& outputs, const char* variant)
{
    for (size_t s = 0; s < kNumStreams; ++s)
    {
        require(outputs[s] == reference(model, license, signal, s),
                std::string(variant) + ": stream " + std::to_string(s) +
                    " differs from the Enhancer output");
    }
    std::cout << variant << ": batch output matches the Enhancer output\n";
}

// One thread submits a block for every stream, runs the batch and receives the results.
void single_threaded_matches_enhancers(const aic::Model& model, const std::string& license,
                                       const std::vector<float>& signal)
{
    // Callback state is declared before the SDK objects, whose destructors call pending callbacks,
    // so that it stays alive when a failed check throws.
    std::atomic<int> completed(0);

    auto enhancer = take(aicx::BatchEnhancer::create_cpu(model, kNumStreams, kMaxBlockMs, license),
                         "create_cpu");
    std::vector<aicx::BatchEnhancerStream>        streams;
    std::vector<aicx::BatchEnhancerStreamContext> contexts;
    create_streams(enhancer, streams, contexts);

    std::vector<std::vector<std::vector<float>>> outputs(kNumStreams);
    for (size_t index = 0; index < kBlocks; ++index)
    {
        // Blocks shorter than the model's input, which the variable-size stream submits, are
        // ready immediately and need no run. All callbacks of the previous round were called.
        completed.store(0);
        std::vector<std::vector<float>> blocks;
        for (size_t s = 0; s < kNumStreams; ++s)
        {
            if (s == 1 && index == kResetBlock)
                check(contexts[s].reset(), "Stream reset");
            blocks.push_back(make_block(signal, s, index));
            check(streams[s].submit(blocks[s].data(), blocks[s].size(), count_call, &completed),
                  "submit");
        }
        check(enhancer.run(), "run");
        require(completed.load() == static_cast<int>(kNumStreams),
                "Every block's callback must be called once by run");
        for (size_t s = 0; s < kNumStreams; ++s)
        {
            check(streams[s].receive(blocks[s].data(), blocks[s].size()), "receive");
            outputs[s].push_back(blocks[s]);
        }
    }

    compare(model, license, signal, outputs, "Single-threaded");
}

// The enhancer runs on its own thread, and every stream submits from its own thread and polls for
// the result.
// Wakes a waiting thread from an SDK callback. Each instance must outlive every callback that was
// registered with it.
struct Signal
{
    std::mutex              mutex;
    std::condition_variable condition;
    int                     calls = 0;
};

void notify(void* user_data)
{
    auto* signal = static_cast<Signal*>(user_data);
    {
        std::lock_guard<std::mutex> lock(signal->mutex);
        ++signal->calls;
    }
    signal->condition.notify_all();
}

void multi_threaded_matches_enhancers(const aic::Model& model, const std::string& license,
                                      const std::vector<float>& signal)
{
    // Declared before the enhancer, which calls a pending all-submitted callback when destroyed.
    Signal              all_submitted;
    bool                stopping = false;
    std::vector<Signal> block_done(kNumStreams);

    auto enhancer = take(aicx::BatchEnhancer::create_cpu(model, kNumStreams, kMaxBlockMs, license),
                         "create_cpu");
    std::vector<aicx::BatchEnhancerStream>        streams;
    std::vector<aicx::BatchEnhancerStreamContext> contexts;
    create_streams(enhancer, streams, contexts);

    // The runner sleeps until every active stream has queued a block, then processes the batch.
    std::atomic<bool> run_failed(false);
    std::thread       runner(
        [&]()
        {
            for (;;)
            {
                std::unique_lock<std::mutex> lock(all_submitted.mutex);
                all_submitted.calls = 0;
                lock.unlock();
                // The callback may already run inside this call. Without it, the runner falls
                // back to running in a loop, so that the workers don't wait forever.
                const bool registered = enhancer.register_all_submitted_callback(
                                            notify, &all_submitted) == aic::ErrorCode::Success;
                if (!registered)
                    run_failed.store(true);
                lock.lock();
                all_submitted.condition.wait(
                    lock, [&]() { return !registered || all_submitted.calls > 0 || stopping; });
                if (stopping)
                    return;
                lock.unlock();
                if (enhancer.run() != aic::ErrorCode::Success)
                    run_failed.store(true);
            }
        });

    std::vector<std::vector<std::vector<float>>> outputs(kNumStreams);
    std::vector<std::string>                     errors(kNumStreams);
    std::vector<std::thread>                     workers;
    for (size_t s = 0; s < kNumStreams; ++s)
    {
        workers.emplace_back(
            [&, s]()
            {
                // A finished stream that stays active would keep the all-submitted callback from
                // being called, so the stream is destroyed when this thread ends.
                aicx::BatchEnhancerStream stream = std::move(streams[s]);
                Signal&                   done   = block_done[s];
                try
                {
                    for (size_t index = 0; index < kBlocks; ++index)
                    {
                        if (s == 1 && index == kResetBlock)
                            check(contexts[s].reset(), "Stream reset");
                        auto block = make_block(signal, s, index);
                        {
                            std::lock_guard<std::mutex> lock(done.mutex);
                            done.calls = 0;
                        }
                        check(stream.submit(block.data(), block.size(), notify, &done), "submit");
                        {
                            std::unique_lock<std::mutex> lock(done.mutex);
                            done.condition.wait(lock, [&]() { return done.calls > 0; });
                        }
                        check(stream.receive(block.data(), block.size()),
                              "Receive after the block callback");
                        {
                            std::lock_guard<std::mutex> lock(done.mutex);
                            require(done.calls == 1, "Callback must be called exactly once");
                        }
                        outputs[s].push_back(block);
                    }
                }
                catch (const std::exception& error)
                {
                    errors[s] = error.what();
                }
            });
    }
    for (auto& worker : workers)
        worker.join();
    {
        std::lock_guard<std::mutex> lock(all_submitted.mutex);
        stopping = true;
    }
    all_submitted.condition.notify_all();
    runner.join();

    for (size_t s = 0; s < kNumStreams; ++s)
        require(errors[s].empty(), "Stream " + std::to_string(s) + " thread: " + errors[s]);
    require(!run_failed.load(), "run or register_all_submitted_callback failed on the runner");

    compare(model, license, signal, outputs, "Multi-threaded");
}

void creation_errors(const aic::Model& model, const aic::Model& vad_model,
                     const std::string& license)
{
    expect(aicx::BatchEnhancer::create_cpu(model, 0, kMaxBlockMs, license).error,
           aic::ErrorCode::ParameterOutOfRange, "Zero streams");
    for (float duration : {0.0f, -1.0f, std::numeric_limits<float>::quiet_NaN(),
                           std::numeric_limits<float>::infinity()})
    {
        expect(aicx::BatchEnhancer::create_cpu(model, 1, duration, license).error,
               aic::ErrorCode::ParameterOutOfRange, "Invalid duration");
    }
    expect(aicx::BatchEnhancer::create_cpu(vad_model, 1, kMaxBlockMs, license).error,
           aic::ErrorCode::ModelTypeUnsupported, "VAD model");

    // Only the glibc Linux packages have CUDA support. Whether it works depends on the machine.
    auto cuda = aicx::BatchEnhancer::create_cuda(model, 1, kMaxBlockMs, license).error;
#if defined(__linux__) && defined(__GLIBC__)
    require(cuda != aic::ErrorCode::BackendUnsupported, "CUDA must be supported on glibc Linux");
#else
    expect(cuda, aic::ErrorCode::BackendUnsupported, "CUDA outside glibc Linux");
#endif
    std::cout << "CUDA batch enhancer: error code " << static_cast<int>(cuda) << "\n";
}

void limits_and_misuse(const aic::Model& model, const std::string& license)
{
    const uint32_t sample_rate = model.get_optimal_sample_rate();
    const size_t   block_size  = model.get_optimal_block_size(sample_rate);
    const float    hop_ms      = 1000.0f * block_size / sample_rate;

    // Callback state is declared before the SDK objects, whose destructors call pending callbacks,
    // so that it stays alive when a failed check throws.
    std::atomic<int> completed(0);
    std::atomic<int> replaced(0);
    std::atomic<int> replacement(0);
    std::atomic<int> both_submitted(0);
    std::atomic<int> all_submitted(0);

    // The requested duration is rounded up to whole model hops.
    const float requested = 1.5f * hop_ms;
    auto        enhancer =
        take(aicx::BatchEnhancer::create_cpu(model, 2, requested, license), "create_cpu");
    const float effective = enhancer.get_max_audio_duration_ms_per_stream();
    require(effective >= requested && effective < requested + hop_ms,
            "Maximum duration must be rounded up to whole hops, got " + std::to_string(effective));
    require(enhancer.update_bearer_token("not a token") != aic::ErrorCode::Success,
            "An invalid token must be rejected");

    auto first  = take(enhancer.create_stream(), "First stream");
    auto second = take(enhancer.create_stream(), "Second stream");
    expect(enhancer.create_stream().error, aic::ErrorCode::TooManyStreams, "Third stream");

    std::vector<float> audio(block_size, 0.1f);
    expect(first.submit(audio.data(), audio.size(), count_call, &completed),
           aic::ErrorCode::NotInitialized, "Submit before initialize");

    const size_t too_long = static_cast<size_t>(std::ceil(effective * sample_rate / 1000.0f)) + 1;
    expect(first.initialize(sample_rate, too_long, false), aic::ErrorCode::AudioConfigUnsupported,
           "Block longer than the maximum duration");
    check(first.initialize(sample_rate, block_size, false), "Stream initialize");
    auto context = take(first.create_context(), "Stream context");
    require(context.get_audio_delay() > 0, "Stream must report an audio delay");
    expect(context.set_parameter(aic::EnhancerParameter::EnhancementLevel, 2.0f),
           aic::ErrorCode::ParameterOutOfRange, "Enhancement level out of range");

    expect(first.receive(audio.data(), audio.size()), aic::ErrorCode::InvalidOperation,
           "Receive without a submitted block");
    expect(first.submit(audio.data(), audio.size(), nullptr, nullptr), aic::ErrorCode::NullPointer,
           "Submit without callback");
    expect(first.submit(audio.data(), audio.size() + 1, count_call, &completed),
           aic::ErrorCode::AudioConfigMismatch, "Submit of a too long block");
    require(completed.load() == 0, "Rejected submissions must not call the callback");

    check(first.submit(audio.data(), audio.size(), count_call, &completed), "submit");
    expect(first.submit(audio.data(), audio.size(), count_call, &completed),
           aic::ErrorCode::InvalidOperation, "Second submit before receive");
    expect(first.receive(audio.data(), audio.size()), aic::ErrorCode::NotReady,
           "Receive before run");
    check(enhancer.run(), "run");
    require(completed.load() == 1, "Only the accepted block's callback must be called");
    expect(first.receive(audio.data(), audio.size() - 1), aic::ErrorCode::AudioConfigMismatch,
           "Receive with the wrong length");
    check(first.receive(audio.data(), audio.size()), "receive");

    // A pending all-submitted callback is called when it is replaced.
    check(second.initialize(sample_rate, block_size, false), "Second stream initialize");
    check(enhancer.register_all_submitted_callback(count_call, &replaced), "First registration");
    require(replaced.load() == 0, "No stream has submitted yet");
    check(enhancer.register_all_submitted_callback(count_call, &replacement),
          "Second registration");
    require(replaced.load() == 1, "A replaced callback must be called");
    expect(enhancer.register_all_submitted_callback(nullptr, nullptr), aic::ErrorCode::NullPointer,
           "Null all-submitted callback");
    require(replacement.load() == 0, "A rejected registration must not replace the callback");

    // The all-submitted callback is called by the submission that completes the set.
    check(enhancer.register_all_submitted_callback(count_call, &both_submitted), "Registration");
    require(replacement.load() == 1, "A replaced callback must be called");
    check(first.submit(audio.data(), audio.size(), count_call, &completed), "First submit");
    require(both_submitted.load() == 0, "All-submitted callback must wait for the last stream");
    check(second.submit(audio.data(), audio.size(), count_call, &completed), "Second submit");
    require(both_submitted.load() == 1, "All-submitted callback must be called once");
    check(enhancer.run(), "run");
    check(first.receive(audio.data(), audio.size()), "First receive");
    check(second.receive(audio.data(), audio.size()), "Second receive");
    require(completed.load() == 3, "Every accepted block's callback must be called once");

    // Termination completes queued blocks with the dry signal and rejects further submissions.
    check(enhancer.register_all_submitted_callback(count_call, &all_submitted), "Registration");
    check(first.submit(audio.data(), audio.size(), count_call, &completed), "submit");
    check(enhancer.terminate_session(), "terminate_session");
    require(completed.load() == 4, "Termination must complete the queued block");
    require(all_submitted.load() == 1, "Termination must call the all-submitted callback");
    expect(first.receive(audio.data(), audio.size()), aic::ErrorCode::ProcessingNotAllowed,
           "Receive after termination");
    expect(first.submit(audio.data(), audio.size(), count_call, &completed),
           aic::ErrorCode::ProcessingNotAllowed, "Submit after termination");
    expect(enhancer.register_all_submitted_callback(count_call, &all_submitted),
           aic::ErrorCode::ProcessingNotAllowed, "Registration after termination");
    std::cout << "Limits, misuse and termination checks passed\n";
}

void lifetimes(const aic::Model& model, const std::string& license)
{
    const uint32_t     sample_rate = model.get_optimal_sample_rate();
    const size_t       block_size  = model.get_optimal_block_size(sample_rate);
    std::vector<float> audio(block_size, 0.1f);
    std::atomic<int>   completed(0);

    // Streams may outlive their enhancer. Destroying the enhancer completes the queued block,
    // which is then received as the dry signal.
    auto survivor = [&]()
    {
        auto enhancer =
            take(aicx::BatchEnhancer::create_cpu(model, 1, kMaxBlockMs, license), "create_cpu");
        auto stream = take(enhancer.create_stream(), "create_stream");
        check(stream.initialize(sample_rate, block_size, false), "Stream initialize");
        check(stream.submit(audio.data(), audio.size(), count_call, &completed), "submit");

        // Moving the enhancer transfers ownership; the moved-to object is destroyed on return.
        auto moved = std::move(enhancer);
        require(moved.get_max_audio_duration_ms_per_stream() >= kMaxBlockMs,
                "Move must preserve the handle");
        return stream;
    }();
    require(completed.load() == 1, "Destroying the enhancer must complete the queued block");
    expect(survivor.receive(audio.data(), audio.size()), aic::ErrorCode::ProcessingNotAllowed,
           "Receive after the enhancer was destroyed");
    expect(survivor.submit(audio.data(), audio.size(), count_call, &completed),
           aic::ErrorCode::ProcessingNotAllowed, "Submit after the enhancer was destroyed");

    // Stream contexts may outlive their stream.
    auto context = take(survivor.create_context(), "Stream context");
    {
        auto destroyed = std::move(survivor);
    }
    check(context.set_parameter(aic::EnhancerParameter::EnhancementLevel, 0.25f),
          "set_parameter after the stream was destroyed");
    require(context.get_parameter(aic::EnhancerParameter::EnhancementLevel) == 0.25f,
            "Context must remain usable after the stream was destroyed");
    check(context.reset(), "reset after the stream was destroyed");

    // Destroying a stream discards its submitted block and calls its callback.
    auto enhancer =
        take(aicx::BatchEnhancer::create_cpu(model, 1, kMaxBlockMs, license), "create_cpu");
    {
        auto stream = take(enhancer.create_stream(), "create_stream");
        check(stream.initialize(sample_rate, block_size, false), "Stream initialize");
        check(stream.submit(audio.data(), audio.size(), count_call, &completed), "submit");
    }
    require(completed.load() == 2, "Destroying the stream must discard its block");
    // The destroyed stream no longer counts toward max_streams.
    take(enhancer.create_stream(), "Stream after destroying the previous one");
    std::cout << "Lifetime checks passed\n";
}

} // namespace

int main(int argc, char** argv)
{
    try
    {
        require(argc == 4,
                "Usage: batch-enhancer-test <enhancement-model> <vad-model> <input.wav>");
        const char* license_env = std::getenv("AIC_SDK_LICENSE");
        require(license_env && *license_env, "Set AIC_SDK_LICENSE to run this test");
        const std::string license(license_env);

        auto            model     = take(aic::Model::create_from_file(argv[1]), "Model");
        auto            vad_model = take(aic::Model::create_from_file(argv[2]), "VAD model");
        aic_test::Audio input;
        require(aic_test::load_mono_wav(argv[3], input), "Could not load audio fixture");

        creation_errors(model, vad_model, license);
        limits_and_misuse(model, license);
        lifetimes(model, license);
        single_threaded_matches_enhancers(model, license, input.samples);
        multi_threaded_matches_enhancers(model, license, input.samples);

        std::cout << "Batch enhancer integration checks passed\n";
        return 0;
    }
    catch (const std::exception& error)
    {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
