# aic-sdk-cpp - C++ Bindings for ai-coustics SDK

C++ wrapper for the ai-coustics SDK.

For comprehensive documentation, visit [docs.ai-coustics.com](https://docs.ai-coustics.com).

> [!NOTE]
> This SDK requires a license key. Generate your key at [developers.ai-coustics.com](https://developers.ai-coustics.com).

## Installation

### CMake Integration

```cmake
include(FetchContent)

set(AIC_SDK_ALLOW_DOWNLOAD ON CACHE BOOL "Allow C SDK download at configure time")

FetchContent_Declare(
    aic_sdk
    GIT_REPOSITORY https://github.com/ai-coustics/aic-sdk-cpp.git
    GIT_TAG        0.27.0
    GIT_SHALLOW    TRUE
)
FetchContent_MakeAvailable(aic_sdk)

target_link_libraries(my_app PRIVATE aic-sdk)
```

The wrapper downloads the matching ai-coustics C SDK at configure time. Set `AIC_SDK_ROOT` to a
preinstalled C SDK (with `include/` and `lib/`) to skip the download, and `AIC_SDK_USE_STATIC=OFF`
to link the dynamic library instead of the static one.

## Quick Start

All audio APIs are mono. Every buffer you hand to the SDK holds a single channel, so downmix
multichannel audio before passing it in, or create one instance per channel.

Every model runs at every supported sample rate (8000 - 192000 Hz) and at any block size, so you can
initialize for the format your host delivers. `Model::get_optimal_sample_rate` and
`Model::get_optimal_block_size` report the model's native configuration, which avoids internal
resampling and extra buffering and therefore gives the lowest delay.

```cpp
#include "aic.hpp"

#include <cstdlib>
#include <vector>

int main() {
    // Get your license key from the environment variable
    const char* license_key = std::getenv("AIC_SDK_LICENSE");

    // Load a model (download models at https://artifacts.ai-coustics.io/)
    const auto model = aic::Model::create_from_file("path/to/model.aicmodel").take();

    // Create enhancer with license key
    auto enhancer = aic::Enhancer::create(model, license_key).take();

    // Get optimal configuration
    auto sample_rate = model.get_optimal_sample_rate();
    auto block_size = model.get_optimal_block_size(sample_rate);

    // Initialize enhancer with optimal settings
    enhancer.initialize(sample_rate, block_size, false);

    // Process audio (Mono only)
    std::vector<float> audio(block_size, 0.0f);
    enhancer.process(audio.data(), audio.size());

    // Cleanup happens in the destructors
    return 0;
}
```

## Usage

### Error Handling

Operations that create an object return a `Result<T>`, holding the value and an `ErrorCode`.
Everything else returns an `ErrorCode` directly. Simple getters, such as
`EnhancerContext::get_parameter`, cannot fail for a valid handle and return the value itself.
The snippets below leave the checks out to stay readable, production code should not.

Most codes report a programming mistake you fix once: `ErrorCode::NullPointer`,
`ErrorCode::NotInitialized`, or `ErrorCode::AudioConfigMismatch` when a block is longer than the
configured `block_size`. The codes worth real handling are the license and authorization ones.

Licensing and model type are checked when you create an object:

```cpp
auto result = aic::Enhancer::create(model, license_key);

switch (result.error) {
    case aic::ErrorCode::Success:
        break;
    case aic::ErrorCode::LicenseFormatInvalid:
        std::cerr << "License key is malformed\n";
        break;
    case aic::ErrorCode::LicenseExpired:
        std::cerr << "License key has expired\n";
        break;
    case aic::ErrorCode::LicenseVersionUnsupported:
        std::cerr << "License key is not compatible with this SDK version\n";
        break;
    case aic::ErrorCode::ModelTypeUnsupported:
        std::cerr << "Model is not an enhancement or bypass model\n";
        break;
    default:
        std::cerr << "Error: " << static_cast<int>(result.error) << "\n";
        break;
}

auto enhancer = result.take();
```

`Result<T>::ok()` is shorthand for `error == ErrorCode::Success`, and `take()` moves the value out,
which is how you get these move-only wrappers out of the result:

```cpp
auto result = aic::Model::create_from_file("path/to/model.aicmodel");
if (!result.ok()) {
    // Handle error using result.error
    return 1;
}
const auto model = result.take();
```

`Enhancer::process`, `Vad::process`, and `Analyzer::analyze_buffered` return
`ErrorCode::ProcessingNotAllowed` when the SDK key was not authorized or usage reporting failed,
usually a missing internet connection. This can appear mid-stream and not only at startup, so handle
it where you process audio, not just during setup.

#### Common Error Codes

| Error Code | Description |
|------------|-------------|
| `LicenseFormatInvalid` | License key format is invalid or corrupted |
| `LicenseExpired` | License key has expired |
| `LicenseVersionUnsupported` | License version not compatible with SDK |
| `ModelInvalid` | Model file is invalid or corrupted |
| `ModelVersionUnsupported` | Model version not compatible with SDK |
| `FilePathInvalid` | Path to model file is invalid |
| `ModelTypeUnsupported` | Model type not supported by the requested API (e.g. a VAD model passed to an `Enhancer`) |
| `AudioConfigUnsupported` | Audio configuration not supported by model |
| `AudioConfigMismatch` | Block size differs from the one given at initialization |
| `NotInitialized` | `initialize` has not been called yet |
| `ParameterOutOfRange` | Parameter value outside acceptable range |
| `ProcessingNotAllowed` | SDK key was not authorized, usage reporting failed or the session was terminated |
| `TokenUpdateUnsupported` | In-place token update requires both original and new key to be JWTs |
| `InvalidOperation` | The operation is not valid, check the documentation for valid usage |
| `InternalError` | An internal SDK error occurred. This is a bug, consider reporting it |

The [experimental APIs](#experimental-apis) can also return `NotReady`, `TooManyStreams`,
`BackendUnsupported`, `DeviceUnavailable` and `DeviceOutOfMemory`.

### SDK Information

```cpp
// Get SDK version
std::cout << "SDK version: " << aic::get_sdk_version() << "\n";

// Get compatible model version
std::cout << "Compatible model version: " << aic::get_compatible_model_version() << "\n";
```

### Loading Models

Download models and find available IDs at [artifacts.ai-coustics.io](https://artifacts.ai-coustics.io/).

#### From File

```cpp
auto result = aic::Model::create_from_file("path/to/model.aicmodel");
if (!result.ok()) {
    // Handle error
}
const auto model = result.take();
```

A single `Model` can be reused to create multiple enhancers, VADs, or analyzers, according to the
model type. Each of them keeps the underlying model data alive, so the `Model` may be destroyed
first, in any order.

#### From Memory Buffer

```cpp
// Buffer must be 64-byte aligned and outlive the Model and everything created from it
auto result = aic::Model::create_from_buffer(buffer_ptr, buffer_len);
if (!result.ok()) {
    // Handle error
}
const auto model = result.take();
```

### Model Information

```cpp
// Get model ID
std::cout << "Model ID: " << model.get_id() << "\n";

// Get optimal sample rate for the model
uint32_t optimal_rate = model.get_optimal_sample_rate();
std::cout << "Optimal sample rate: " << optimal_rate << " Hz\n";

// Get optimal block size for a specific sample rate
size_t optimal_block_size = model.get_optimal_block_size(48000);
std::cout << "Optimal block size at 48kHz: " << optimal_block_size << "\n";
```

### Configuring the Enhancer

Initialize the enhancer for the format you will feed it, either the model's optimal configuration
(see [Model Information](#model-information)) for the lowest delay, or whatever your host delivers:

```cpp
// Create enhancer with license key
auto enhancer = aic::Enhancer::create(model, license_key).take();

// Parameters: sample_rate, block_size, variable_block_size
enhancer.initialize(sample_rate, block_size, false);

// Any supported configuration works, for example 480 samples at 48 kHz
enhancer.initialize(48000, 480, false);
```

`variable_block_size` describes how your host delivers audio. Leave it `false` when every call
passes exactly `block_size` samples, which is the common case and the lowest-delay one. Pass `true`
when the block length varies between calls: shorter calls are then accepted, at the cost of extra
buffering and therefore more delay. Calls larger than `block_size` are always rejected with
`ErrorCode::AudioConfigMismatch`.

The same flag exists on `Vad::initialize` and `Collector::initialize` and means the same thing
there.

`aic::AudioConfig` bundles the three values if you would rather pass them around as one object:

```cpp
aic::AudioConfig config(sample_rate, block_size);  // variable_block_size defaults to false
enhancer.initialize(config.sample_rate, config.block_size, config.variable_block_size);
```

You can create multiple independent enhancers from the same enhancement model. Each enhancer
shares the underlying model data internally.

### Processing Audio

```cpp
// Mono audio block
std::vector<float> audio(block_size, 0.0f);

// Process audio in-place
enhancer.process(audio.data(), audio.size());
```

For multichannel input, downmix to mono first:

```cpp
std::vector<float> mono(block_size);
for (size_t i = 0; i < block_size; ++i) {
    mono[i] = 0.5f * (left[i] + right[i]);
}

enhancer.process(mono.data(), mono.size());
```

Or create one `Enhancer` per channel and call `process` once per channel with that channel's
buffer.

### Enhancer Context

The enhancer context provides thread-safe access to enhancer control APIs:

```cpp
// Create enhancer context for thread-safe control
auto context = enhancer.create_context().take();

// Get the delay applied to the audio in samples
size_t delay = context.get_audio_delay();
std::cout << "Audio delay: " << delay << " samples\n";

// Request a reset of the enhancer state, applied before the next process call
context.reset();

// Set enhancement parameters
context.set_parameter(aic::EnhancerParameter::EnhancementLevel, 0.8f);
context.set_parameter(aic::EnhancerParameter::Bypass, 0.0f);

// Get parameter values
float level = context.get_parameter(aic::EnhancerParameter::EnhancementLevel);
std::cout << "Enhancement level: " << level << "\n";
```

The context may outlive the enhancer, and destroying it does not destroy the enhancer.

`reset` does not wait for or cancel a `process` call running on another thread, which may still
produce audio from before the reset. For a clean stream boundary, stop processing, reset, discard
any queued output, and then resume.

### Voice Activity Detection (VAD)

Standalone voice activity detection uses `aic::Vad` and a dedicated VAD model.
Energy-based detection is also available from an `Enhancer` (see below).
Enhancement models are rejected by `Vad::create` with `ErrorCode::ModelTypeUnsupported`.

#### Creating and Initializing a VAD

```cpp
// Load a dedicated VAD model
const auto vad_model = aic::Model::create_from_file("path/to/vad_model.aicmodel").take();

// Create the VAD with your license key
auto vad = aic::Vad::create(vad_model, license_key).take();

// Get optimal configuration for this model
auto sample_rate = vad_model.get_optimal_sample_rate();
auto block_size = vad_model.get_optimal_block_size(sample_rate);

// Initialize before processing any audio
// Parameters: sample_rate, block_size, variable_block_size
vad.initialize(sample_rate, block_size, false);
```

You can create multiple independent VAD instances from the same VAD model. Each VAD shares the
underlying model data internally.

#### VAD Context

The VAD context provides thread-safe access to the VAD's control and query APIs. Create it once
and keep it for as long as you need to read predictions or change parameters:

```cpp
auto vad_context = vad.create_context().take();

// Configure VAD parameters (all can be changed while audio is running)
vad_context.set_parameter(aic::VadParameter::Sensitivity, 0.8f);
vad_context.set_parameter(aic::VadParameter::SpeechHoldDuration, 0.05f);
vad_context.set_parameter(aic::VadParameter::MinimumSpeechDuration, 0.0f);

// Get parameter values
float sensitivity = vad_context.get_parameter(aic::VadParameter::Sensitivity);
std::cout << "VAD sensitivity: " << sensitivity << "\n";

// How far behind its input the prediction is, in samples.
// This delay is not applied to the audio, the VAD never modifies the buffer.
size_t prediction_delay = vad_context.get_prediction_delay();
std::cout << "VAD prediction delay: " << prediction_delay << " samples\n";
```

For standalone `Vad`, `Sensitivity` is a probability threshold between 0.0 and 1.0: the VAD model outputs a speech
probability per block, and a value above the threshold triggers a speech detected decision.

#### Running the VAD

Drive the VAD one mono block at a time, then read the prediction. Unlike `Enhancer::process`, the
input is read-only and is not modified:

```cpp
std::vector<float> audio(block_size, 0.0f);

// Per audio block: process, then query
vad.process(audio.data(), audio.size());

if (vad_context.is_speech_detected()) {
    std::cout << "Speech detected!\n";
}

// The model's direct output, without the SDK's post-processing
// (speech hold duration, sensitivity thresholding, ...)
float raw_probability = vad_context.get_raw_vad_probability();
```

Reset clears the published prediction immediately and requests a reset of the internal buffers
before the next `Vad::process` call. Call it when the audio stream is interrupted or when seeking,
to prevent mispredictions from the previous content. The VAD stays initialized:

```cpp
vad_context.reset();
```

The `Vad`, its context and the model can be destroyed in any order. The context may outlive the
VAD, it just stops receiving new data.

### Combining Enhancement and Standalone VAD

Enhancement and VAD are independent objects, each with its own model. Run them side by side and
**feed the VAD the original input audio, not the enhancer's output.**

Create a `Vad` from a VAD model and an `Enhancer` from an enhancement model as shown above, each
with its own context. Initialize both for the same sample rate and block size, the format your host
delivers. The two models may report different optimal configurations, which does not prevent running
them on a common one.

In your audio callback, pass the same block to both. `Vad::process` does not modify its input, so
calling it first is all it takes to keep the VAD on the unprocessed signal:

```cpp
vad.process(audio.data(), audio.size());        // reads the original input
enhancer.process(audio.data(), audio.size());  // enhances it in-place

bool is_speech_detected = vad_context.is_speech_detected();
```

Because both objects read the same input, their delays are independent:

```cpp
size_t prediction_delay = vad_context.get_prediction_delay();
size_t audio_delay = proc_context.get_audio_delay();

// The enhanced audio lags the input by audio_delay.
// The VAD prediction lags the same input by prediction_delay.
```

Avoid chaining the two, meaning feeding the enhancer's output into the VAD. Enhancement is
designed to change the signal, so the VAD would be detecting speech in audio that no longer
matches what its model expects, and the prediction would then lag the original input by
`audio_delay + prediction_delay`.

### Energy-Based Voice Activity Detection

An `Enhancer` can detect speech using the energy of its enhanced
signal before output mixing. No separate VAD model or processing call is needed.

```cpp
auto result = enhancer.create_energy_vad_context();
if (!result.ok()) {
    return;
}
auto energy_vad = result.take();
energy_vad.set_parameter(aic::VadParameter::Sensitivity, 8.0f);
energy_vad.set_parameter(aic::VadParameter::SpeechHoldDuration, 0.2f);
energy_vad.set_parameter(aic::VadParameter::MinimumSpeechDuration, 0.1f);

// Call for each mono block after initializing the enhancer.
enhancer.process(audio.data(), audio.size());
bool speech = energy_vad.is_speech_detected();
size_t prediction_delay = energy_vad.get_prediction_delay();
```

Energy VAD sensitivity ranges from **1.0 to 15.0**. Its energy threshold is `10 ^ (-sensitivity)`,
so higher values detect lower-energy speech. The prediction delay equals the enhancer's audio
delay; speech hold and minimum speech duration additionally affect decision timing.

Creating a context keeps enhancement inference active during bypass and at zero enhancement
level for the enhancer's remaining lifetime, even after all energy VAD contexts are destroyed.
Contexts from the same enhancer share state and parameters. Their control and query methods
are thread-safe and real-time safe, and so are creating and destroying a context. Do not call
`Enhancer::process` concurrently while creating an energy VAD context.

`energy_vad.reset()` clears the speech decision immediately and retains parameters without
resetting the enhancer. Resetting the enhancer also resets energy VAD. A context can safely outlive the
enhancer, but its prediction stops updating. Token refresh and session termination use the
backing enhancer's APIs.

### Working with the Analyzer

Analysis needs a dedicated analysis model (such as Tyto). Other model types are rejected by
`AnalyzerPair::create` with `ErrorCode::ModelTypeUnsupported`.

Instantiate an analyzer pair:

```cpp
// Create an analyzer pair with your license key
auto pair = aic::AnalyzerPair::create(analysis_model, license_key).take();
auto collector = std::move(pair.collector);  // belongs in the audio thread
auto analyzer = std::move(pair.analyzer);    // run on a separate thread

// Initialize the collector, similar to the enhancer initialization
collector.initialize(sample_rate, block_size, false);
```

You can create multiple independent analyzer pairs from the same analysis model. Each analyzer
shares the underlying model data internally.

Buffer the audio with `Collector::buffer`, from your audio callback. Unlike `Enhancer::process`,
the input is read-only and is not modified:

```cpp
// Mono audio block
std::vector<float> audio(block_size, 0.0f);

// Buffer audio for later analysis
collector.buffer(audio.data(), audio.size());
```

The analysis itself does not happen on its own. Nothing runs until you call
`Analyzer::analyze_buffered`, and you have to call it from a thread of your own, never from the
audio thread: analysis models are far too expensive for a real-time callback. That is the whole
reason the collector and the analyzer are separate objects. `Collector::buffer` may keep running on
the paired collector while an analysis is in progress.

The analysis model consumes a fixed length of audio, so if the collector has buffered less than
that, the tail of the input is analyzed as silence:

```cpp
auto result = analyzer.analyze_buffered();
if (result.ok()) {
    const aic::AnalysisResult& scores = result.value;
    std::cout << "Risk score: " << scores.risk_score << "\n";
    std::cout << "Noise: " << scores.noise << "\n";
}
```

Reset clears the buffered audio and the internal state of both the analyzer and its collector. Call
it when the audio stream is interrupted or when seeking. The collector stays initialized:

```cpp
analyzer.reset();
```

The `Collector` and `Analyzer` are independent and can be destroyed in any order.

### JWT Token Refresh

When your license key is a JWT, `update_bearer_token` swaps in a renewed token while audio
processing continues uninterrupted. It is available on `EnhancerContext`, `VadContext` and
`Analyzer`, and on the experimental `BatchEnhancer` and `HandoverDetectorContext`:

```cpp
auto err = context.update_bearer_token(new_jwt_string);
if (err != aic::ErrorCode::Success) {
    std::cerr << "Token update failed: " << static_cast<int>(err) << "\n";
}
```

Both the original key and the new token must be JWTs. If either is not, the call returns
`ErrorCode::TokenUpdateUnsupported` and the existing token stays in use. On any error the call is a
no-op, so processing is never interrupted by a failed refresh.

### Session Termination

Telemetry sessions are closed automatically when an `Enhancer`, `Vad`, `Analyzer` or one of the
experimental `BatchEnhancer` and `HandoverDetector` is destroyed.
Call `terminate_session` to close one on demand during a lifecycle event, for example when the
object's destruction may be delayed:

```cpp
enhancer.terminate_session();
vad.terminate_session();
analyzer.terminate_session();
```

After termination the object is no longer allowed to process audio, and processing cannot be
restarted. Create a new object to process audio again.

### OpenTelemetry

Pass an `OtelConfig` to `Enhancer::create` or `Vad::create` to enable telemetry for a specific
session:

```cpp
aic::OtelConfig otel;
otel.enable = true;
otel.session_id = "my-session-id";  // nullptr = auto-generate
otel.export_interval_ms = 5000;     // 0 = default (60 000 ms)

auto enhancer = aic::Enhancer::create(model, license_key, &otel).take();
```

`OtelConfig` also has a constructor, so it can be brace-initialized instead:
`aic::OtelConfig otel{true, "my-session-id", 5000};`

Alternatively, pass `nullptr` (the default) and set `AIC_SDK_OTEL_ENABLE=1` in the environment to
enable telemetry globally.

## Experimental APIs

> [!WARNING]
> The experimental APIs may change or be removed.

The experimental APIs are declared in a separate header and live in the `aic::experimental`
namespace:

```cpp
#include "aic_experimental.hpp"
```

### Batch Enhancement

`aic::experimental::BatchEnhancer` runs one enhancement model for many audio streams at once. Each
`BatchEnhancerStream` submits one mono block at a time, `BatchEnhancer::run` processes everything
submitted so far as one batch, and each stream then receives its enhanced block. This is more
efficient than running one `Enhancer` per stream.

`BatchEnhancer::create_cpu` runs the model on the CPU. `BatchEnhancer::create_cuda` runs it on an
NVIDIA GPU and is available in the glibc Linux packages of the SDK only; elsewhere it returns
`ErrorCode::BackendUnsupported`. The CUDA driver, cuBLAS and cuDNN are loaded at runtime and need
CUDA 13.0 or newer (driver R580+). `ErrorCode::DeviceUnavailable` means that no usable GPU, driver
or library was found.

```cpp
namespace aicx = aic::experimental;

// Data used by callbacks (see below) is declared first, so that it outlives the enhancer and the
// stream, whose destructors call pending callbacks.
std::atomic<bool> done(false);

// Room for up to 8 streams, each submitting blocks of up to 10 ms.
auto enhancer = aicx::BatchEnhancer::create_cpu(model, 8, 10.0f, license_key).take();

// Each stream has its own audio configuration, parameters and processing state.
auto stream = enhancer.create_stream().take();
stream.initialize(sample_rate, block_size, false);
auto stream_context = stream.create_context().take();
stream_context.set_parameter(aic::EnhancerParameter::EnhancementLevel, 0.8f);
```

The enhancer pre-allocates memory for the given number of streams and block length. The block
length is rounded up to whole model hops; `get_max_audio_duration_ms_per_stream` reports the
effective limit. Creating more streams than allowed returns `ErrorCode::TooManyStreams`.

Submitting copies the block and returns right away. The completion callback is called exactly once
for every accepted block, usually on the thread running `BatchEnhancer::run`, but possibly on any
thread, including inside `submit`. Callbacks are plain function pointers with a `void*` user data
argument. They must be short, must not block, must not throw and must not call SDK functions. The
user data must stay valid until the callback has been called. Destroying a stream or the enhancer
calls its pending callbacks, so the user data must outlive both, also on error paths:

```cpp
static void on_block_done(void* user_data)
{
    static_cast<std::atomic<bool>*>(user_data)->store(true);
}

// Audio thread: submit a block. The next block can be submitted once this one was received.
stream.submit(audio.data(), audio.size(), on_block_done, &done);

// Processing thread: run the model on everything submitted so far.
enhancer.run();

// Audio thread: collect the enhanced block. ErrorCode::NotReady means "try again later".
stream.receive(audio.data(), audio.size());
```

`run` is not meant for audio threads; call it from a dedicated processing thread at a cadence of
your choice. Running more often with smaller batches reduces latency, running less often with larger
batches increases throughput. `BatchEnhancer::register_all_submitted_callback` registers a
one-shot callback that signals when every initialized stream has a block queued, a good moment to
call `run`. Blocks shorter than the model's input, which a stream with a variable block size can
submit, are ready right away without `run` and do not count as queued.

Streams can be destroyed before or after their enhancer. Once the enhancer has been destroyed or
its session terminated, queued blocks are completed with `ErrorCode::ProcessingNotAllowed` and
received as the delayed dry signal, and further submissions are rejected.

### Handover Detection

`aic::experimental::HandoverDetector` predicts conversational turn handovers from streaming audio.
It works like the standalone `Vad`: it needs a dedicated handover model, its own initialization and
its own process call, and it never modifies the audio. Read its predictions through a context:

```cpp
namespace aicx = aic::experimental;

const auto handover_model = aic::Model::create_from_file("path/to/handover-model.aicmodel").take();
auto detector = aicx::HandoverDetector::create(handover_model, license_key).take();

auto sample_rate = handover_model.get_optimal_sample_rate();
auto block_size = handover_model.get_optimal_block_size(sample_rate);
detector.initialize(sample_rate, block_size, false);

auto context = detector.create_context().take();
context.set_parameter(aicx::HandoverDetectorParameter::Threshold, 0.8f);

// For each mono block:
detector.process(audio.data(), audio.size());
if (context.is_handover_detected()) {
    // The other party may take the turn now.
}
float probability = context.get_raw_handover_probability();
```

`is_handover_detected` consumes the detection: it reports `true` once for any number of handovers
detected since the last read, and `false` afterwards until a new handover is detected. Contexts
created from the same detector compete for the same detection. `get_raw_handover_probability`
returns the model's last raw prediction, without thresholding or duration checks.

## Examples

See the [`example/enhancement.cpp`](example/enhancement.cpp), [`example/vad.cpp`](example/vad.cpp)
and [`example/analyzer.cpp`](example/analyzer.cpp) files for complete working examples. Enhancement,
VAD and analysis are separate objects with separate models, so each has its own self-contained
example. [`example/batch_enhancer.cpp`](example/batch_enhancer.cpp) and
[`example/handover_detector.cpp`](example/handover_detector.cpp) show the experimental APIs.

Set your license key in an environment variable:

```bash
export AIC_SDK_LICENSE="your_license_key_here"
```

Build all examples:

```sh
cmake -B build ./example
cmake --build build -j
```

Run the enhancement example with an enhancement or bypass model:

```sh
./build/aic-sdk-enhancement path/to/model.aicmodel
```

Run the VAD example with a dedicated VAD model:

```sh
./build/aic-sdk-vad path/to/vad-model.aicmodel
```

Run the analyzer example with a dedicated analysis model:

```sh
./build/aic-sdk-analyzer path/to/analysis-model.aicmodel
```

Run the experimental batch enhancer example with an enhancement or bypass model. Add `cuda` to run
the model on an NVIDIA GPU:

```sh
./build/aic-sdk-batch-enhancer path/to/model.aicmodel
./build/aic-sdk-batch-enhancer path/to/model.aicmodel cuda
```

Run the experimental handover detector example with a dedicated handover model:

```sh
./build/aic-sdk-handover-detector path/to/handover-model.aicmodel
```

**Note:** Each example rejects the other examples' model types with
`ErrorCode::ModelTypeUnsupported`. The standalone VAD example requires a dedicated VAD model,
analysis requires a dedicated analysis model, and handover detection a dedicated handover model.
Energy VAD uses an enhancement model through an `Enhancer`.

## Compatibility

The wrapper is fully C++11 compatible. On Linux, you will need at least GLIBC 2.27 (Ubuntu 18.04).

## Documentation

- **Full Documentation**: [docs.ai-coustics.com](https://docs.ai-coustics.com)
- **C++ API Reference**: See the header files [`aic.hpp`](include/aic.hpp) and
  [`aic_experimental.hpp`](include/aic_experimental.hpp) for detailed API documentation
- **Available Models**: [artifacts.ai-coustics.io](https://artifacts.ai-coustics.io)

## License

This C++ wrapper is distributed under the Apache 2.0 license. The core SDK library is distributed under the proprietary AIC-SDK license.
