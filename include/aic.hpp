#pragma once

#include "aic.h"

#include <cassert>
#include <cstddef>
#include <cstdint>
#include <string>
#include <utility>

namespace aic
{

/**
 * Error codes returned by SDK functions.
 */
enum class ErrorCode : int
{
    /// Operation completed successfully
    Success = AIC_ERROR_CODE_SUCCESS,
    /// Required pointer argument was NULL. Check all pointer parameters.
    NullPointer = AIC_ERROR_CODE_NULL_POINTER,
    /// Parameter value is outside the acceptable range. Check documentation for valid values.
    ParameterOutOfRange = AIC_ERROR_CODE_PARAMETER_OUT_OF_RANGE,
    /// Object must be initialized before calling this operation. Call Enhancer::initialize,
    /// Vad::initialize, Collector::initialize, or the `initialize` method of an experimental
    /// object first.
    NotInitialized = AIC_ERROR_CODE_NOT_INITIALIZED,
    /// Audio configuration (sample_rate, block_size) is not supported by the model.
    AudioConfigUnsupported = AIC_ERROR_CODE_AUDIO_CONFIG_UNSUPPORTED,
    /// Audio block configuration differs from the one provided during initialization.
    AudioConfigMismatch = AIC_ERROR_CODE_AUDIO_CONFIG_MISMATCH,
    /// Processing is not allowed because the SDK key was not authorized, usage reporting failed or
    /// the session was terminated. Check if you have an internet connection.
    ProcessingNotAllowed = AIC_ERROR_CODE_PROCESSING_NOT_ALLOWED,
    /// An internal SDK error occurred. This is a bug. Consider reporting the error to the
    /// ai-coustics team.
    InternalError = AIC_ERROR_CODE_INTERNAL_ERROR,
    /// The operation is not valid. Check the documentation for valid usage.
    InvalidOperation = AIC_ERROR_CODE_INVALID_OPERATION,
    /// The operation is not ready to complete yet. Only returned by the experimental API.
    NotReady = AIC_ERROR_CODE_NOT_READY,
    /// The batch enhancer already has `max_streams` streams. Only returned by the experimental
    /// API.
    TooManyStreams = AIC_ERROR_CODE_TOO_MANY_STREAMS,
    /// The requested processing backend is not available in this build of the SDK. Only returned
    /// by the experimental API.
    BackendUnsupported = AIC_ERROR_CODE_BACKEND_UNSUPPORTED,
    /// The GPU is unavailable: no GPU is visible, no usable driver, or cuBLAS or cuDNN is missing
    /// or too old. Only returned by the experimental API.
    DeviceUnavailable = AIC_ERROR_CODE_DEVICE_UNAVAILABLE,
    /// The GPU ran out of memory. Only returned by the experimental API.
    DeviceOutOfMemory = AIC_ERROR_CODE_DEVICE_OUT_OF_MEMORY,
    /// License key format is invalid or corrupted. Verify the key was copied correctly.
    LicenseFormatInvalid = AIC_ERROR_CODE_LICENSE_FORMAT_INVALID,
    /// License version is not compatible with the SDK version. Update SDK or contact support.
    LicenseVersionUnsupported = AIC_ERROR_CODE_LICENSE_VERSION_UNSUPPORTED,
    /// License key has expired. Renew your license to continue.
    LicenseExpired = AIC_ERROR_CODE_LICENSE_EXPIRED,
    /// In-place token update is only supported when both the original and new keys are JWTs.
    TokenUpdateUnsupported = AIC_ERROR_CODE_TOKEN_UPDATE_UNSUPPORTED,
    /// The model file is invalid or corrupted. Verify the file is correct.
    ModelInvalid = AIC_ERROR_CODE_MODEL_INVALID,
    /// The model file version is not compatible with this SDK version.
    ModelVersionUnsupported = AIC_ERROR_CODE_MODEL_VERSION_UNSUPPORTED,
    /// The file path is invalid.
    FilePathInvalid = AIC_ERROR_CODE_FILE_PATH_INVALID,
    /// The model file cannot be opened due to a filesystem error. Verify that the file exists.
    FileSystemError = AIC_ERROR_CODE_FILE_SYSTEM_ERROR,
    /// The model data is not aligned to 64 bytes.
    ModelDataUnaligned = AIC_ERROR_CODE_MODEL_DATA_UNALIGNED,
    /// The model type is not supported by the requested API (e.g. passing a VAD model to an
    /// Enhancer, an enhancement model to a Vad, or a non-analysis model to an analyzer pair).
    ModelTypeUnsupported = AIC_ERROR_CODE_MODEL_TYPE_UNSUPPORTED,
};

/**
 * Result wrapper for returning a value and an ErrorCode without exceptions.
 *
 * @tparam T Value type stored in the result.
 */
template <typename T> struct Result
{
    /// The returned value (may be default-constructed on failure).
    T value;
    /// Error status for the operation.
    ErrorCode error;

    // Constructor: copies the value and stores the error code
    Result(const T& v, ErrorCode e) : value(v), error(e) {}
    // Constructor: moves the value and stores the error code
    Result(T&& v, ErrorCode e) : value(std::move(v)), error(e) {}

    /// Returns true when error == ErrorCode::Success.
    bool ok() const
    {
        return error == ErrorCode::Success;
    }
    /// Returns the contained value by move (useful for move-only types).
    T take()
    {
        return std::move(value);
    }
};

/**
 * OpenTelemetry configuration for an enhancer or VAD session.
 *
 * Pass a pointer to this struct as the `otel_config` argument of `Enhancer::create` or
 * `Vad::create` to enable telemetry and optionally associate it with a specific session ID.
 * Pass `nullptr` to use the environment variable `AIC_SDK_OTEL_ENABLE` instead.
 */
struct OtelConfig
{
    /// Whether to enable OpenTelemetry telemetry (overrides AIC_SDK_OTEL_ENABLE).
    bool enable = false;
    /// Optional session ID. nullptr = auto-generate.
    const char* session_id = nullptr;
    /// Export interval in milliseconds. 0 = default (60 000 ms).
    uint32_t export_interval_ms = 0;

    /**
     * Constructs an OtelConfig with the specified parameters.
     *
     * @param enable Whether to enable telemetry, overriding AIC_SDK_OTEL_ENABLE.
     * @param session_id Optional session ID. nullptr = auto-generate.
     * @param export_interval_ms Export interval in milliseconds. 0 = default (60 000 ms).
     */
    OtelConfig(bool enable = false, const char* session_id = nullptr,
               uint32_t export_interval_ms = 0)
        : enable(enable)
        , session_id(session_id)
        , export_interval_ms(export_interval_ms)
    {}
};

/**
 * The result of analyzing a signal with an Analyzer.
 *
 * Every score ranges from 0.0 to 1.0. For all measures except `speaker_loudness`,
 * a lower value indicates less problematic audio.
 */
struct AnalysisResult
{
    /// Headline audio score. Predicts likelihood of failure of downstream models including
    /// speech-to-text, voice activity detection, turn-taking or speech-to-speech models.
    float risk_score;
    /// Measure of speaker distance and reverberance.
    float speaker_reverb;
    /// Measure of speaker loudness.
    float speaker_loudness;
    /// Measure of interfering speech from sources other than the main speaker.
    float interfering_speech;
    /// Measure of ambient or environmental noise.
    float noise;
    /// Measure of artifacts introduced by lossy speech codecs (low bitrate, narrowband codecs).
    float codec_degradation;
    /// Measure of audio dropouts or discontinuities (packet loss, frame erasure, jitter, CPU
    /// overload).
    float packet_loss;
};

/**
 * Configurable parameters for audio processing.
 */
enum class EnhancerParameter : int
{
    /**
     * Controls whether audio processing is bypassed while preserving algorithmic delay.
     *
     * When enabled, the input audio passes through unmodified, but the output is still
     * delayed by the same amount as during normal processing. This ensures seamless
     * transitions when toggling enhancement on/off without audible clicks or timing shifts.
     *
     * **Range:** 0.0 to 1.0
     * - **0.0:** Enhancement active (normal processing)
     * - **1.0:** Bypass enabled (latency-compensated passthrough)
     *
     * **Default:** 0.0
     */
    Bypass = AIC_ENHANCER_PARAMETER_BYPASS,
    /**
     * A tunable parameter to optimize for specific STT engines, deployment environments,
     * and user experience requirements.
     *
     * The exact behavior depends on the active model:
     * - **Quail Models:** Controls how aggressively the model suppresses noise. When used
     *   with Quail Voice Focus, it also suppresses background and competing speech.
     * - **Rook Models:** Controls the mixback and therefore the intensity of the
     *   enhancement.
     *
     * **Range:** 0.0 to 1.0
     */
    EnhancementLevel = AIC_ENHANCER_PARAMETER_ENHANCEMENT_LEVEL,
};

/**
 * Configurable parameters for Voice Activity Detection.
 */
enum class VadParameter : int
{
    /**
     * Controls for how long the VAD continues to detect speech after the audio signal
     * no longer contains speech.
     *
     * This affects the stability of speech detected -> not detected transitions.
     *
     * The VAD reports speech detected if the audio signal contained speech in at least 50%
     * of the blocks processed in the last `speech_hold_duration * 2` seconds.
     *
     * For example, if `speech_hold_duration` is set to 0.5 seconds and the VAD stops detecting
     * speech in the audio signal, the VAD will continue to report speech for 0.5 seconds assuming
     * the VAD does not detect speech again during that period. If a few blocks of speech are
     * detected during that period, those blocks will be included in the 50% calculation, which
     * will extend the speech detection period until the 50% threshold is no longer met.
     *
     * NOTE: The VAD returns a value per processed audio block, so this duration is rounded
     * to the closest model window length. For example, if the model has a processing window
     * length of 10 ms, the VAD will round up/down to the closest multiple of 10 ms.
     * Because of this, this parameter may return a different value than the one it was last set to.
     *
     * **Range:** 0.0 to 300x model window length (value in seconds)
     *
     * **Default:** model-specific
     */
    SpeechHoldDuration = AIC_VAD_PARAMETER_SPEECH_HOLD_DURATION,
    /**
     * Controls the sensitivity of the VAD.
     *
     * For standalone Vad models, this is a speech probability threshold: values above the
     * threshold trigger speech detection. Range: 0.0 to 1.0.
     *
     * For EnergyVadContext, this controls the energy threshold of the enhanced signal,
     * calculated as 10 ^ (-sensitivity). Higher values require less energy and detect speech
     * more aggressively. Energy above the threshold triggers speech detection.
     *
     * **Range**: 1.0 to 15.0.
     *
     * **Default:** model-specific
     */
    Sensitivity = AIC_VAD_PARAMETER_SENSITIVITY,
    /**
     * Controls for how long speech needs to be present in the audio signal before
     * the VAD considers it speech.
     *
     * This affects the stability of speech not detected -> detected transitions.
     *
     * NOTE: The VAD returns a value per processed audio block, so this duration is rounded
     * to the closest model window length. For example, if the model has a processing window
     * length of 10 ms, the VAD will round up/down to the closest multiple of 10 ms.
     * Because of this, this parameter may return a different value than the one it was last set to.
     *
     * **Range:** 0.0 to 1.0 (value in seconds)
     *
     * **Default:** model-specific
     */
    MinimumSpeechDuration = AIC_VAD_PARAMETER_MINIMUM_SPEECH_DURATION,
};

// Experimental classes that need access to Model internals, declared in aic_experimental.hpp.
namespace experimental
{
class BatchEnhancer;
class HandoverDetector;
} // namespace experimental

// ---------------------------
// Model wrapper
// ---------------------------

class Model
{
  private:
    ::AicModel* model_;

  public:
    /**
     * Releases the owned model handle.
     *
     * @warning Do not use this object from another thread during destruction or move assignment.
     */
    ~Model()
    {
        if (model_)
        {
            aic_model_destroy(model_);
        }
    }

    // Move constructor: the handle from the source Model gets moved into the new Model
    Model(Model&& other) noexcept : model_(other.model_)
    {
        other.model_ = nullptr;
    }

    // Move assignment: replaces the currently owned handle with the source handle and clears the
    // source
    Model& operator=(Model&& other) noexcept
    {
        if (this != &other)
        {
            if (model_)
            {
                aic_model_destroy(model_);
            }
            model_       = other.model_;
            other.model_ = nullptr;
        }
        return *this;
    }

    // Deleted copy constructor: copying is disabled because this wrapper has unique ownership of
    // the handle
    Model(const Model&) = delete;

    // Deleted copy assignment: copying is disabled for the same reason as the copy constructor
    Model& operator=(const Model&) = delete;

    /**
     * Creates a new model instance from a model file.
     *
     * A single model instance can be used to create multiple enhancers, VADs or analyzers,
     * according to the model type.
     *
     * The model data is memory-mapped from the file, not copied.
     *
     * @param file_path UTF-8 path to the model file.
     * @return Result containing the Model and an ErrorCode.
     *
     * @note Enhancer, Vad and Analyzer instances retain a shared reference to the model data.
     *       It is safe to destroy the Model after creating the desired objects.
     *       The shared model data is released after all of them are destroyed.
     * @warning The file must not be modified or deleted while the Model, or any object created
     *          from it, is alive.
     */
    static Result<Model> create_from_file(const std::string& file_path);

    /**
     * Creates a new model instance from a memory buffer.
     *
     * The buffer is referenced, not copied. It must remain valid and unchanged until the Model
     * and every Enhancer, Vad or Analyzer created from it have all been destroyed.
     * Destroying these objects does not free the caller-owned buffer.
     *
     * @param buffer Pointer to model bytes (must be non-null and 64-byte aligned).
     * @param buffer_len Size of the model buffer in bytes.
     * @return Result containing the Model and an ErrorCode.
     *
     * @note Enhancer, Vad and Analyzer instances retain a shared reference to the model data.
     *       It is safe to destroy the Model after creating the desired objects.
     */
    static Result<Model> create_from_buffer(const uint8_t* buffer, size_t buffer_len);

    /**
     * Returns an owned copy of the model identifier.
     *
     * The returned string is UTF-8 encoded and null-terminated.
     *
     * @return Model identifier string (UTF-8).
     *
     * @note The returned string remains valid independently of the Model.
     * @warning May allocate memory; not guaranteed real-time safe.
     * @warning Not safe against concurrent model destruction.
     */
    std::string get_id() const
    {
        const char* id = aic_model_get_id(model_);
        return id ? std::string(id) : std::string();
    }

    /**
     * Retrieves the optimal sample rate of the model.
     *
     * Each model is optimized for a specific sample rate, which determines the frequency
     * range of the enhanced audio output. While you can process audio at any sample rate,
     * understanding the model's native rate helps predict the enhancement quality.
     *
     * **How sample rate affects enhancement:**
     *
     * - Models trained at lower sample rates (e.g., 8 kHz) can only enhance frequencies
     *   up to their Nyquist limit (4 kHz for 8 kHz models)
     * - When processing higher sample rate input (e.g., 48 kHz) with a lower-rate model,
     *   only the lower frequency components will be enhanced
     *
     * **Enhancement blending:**
     *
     * When enhancement strength is set below 1.0, the enhanced signal is blended with
     * the original, maintaining the full frequency spectrum of your input while adding
     * the model's noise reduction capabilities to the lower frequencies.
     *
     * **Sample rate and optimal block size relationship:**
     *
     * When using different sample rates than the model's native rate, the optimal block size
     * (returned by Model::get_optimal_block_size) will change. The enhancer's audio delay
     * remains constant regardless of sample rate as long as you use the optimal block size
     * for that rate.
     *
     * **Recommendation:**
     *
     * For maximum enhancement quality across the full frequency spectrum, match your
     * input sample rate to the model's native rate when possible.
     *
     * @return Optimal sample rate in Hz.
     *
     * @note Thread-safe and real-time safe.
     */
    uint32_t get_optimal_sample_rate() const
    {
        uint32_t       sample_rate = 0;
        ::AicErrorCode rc          = aic_model_get_optimal_sample_rate(model_, &sample_rate);
        assert(rc == AIC_ERROR_CODE_SUCCESS);
        (void) rc;
        return sample_rate;
    }

    /**
     * Retrieves the optimal block size for the model at a given sample rate.
     *
     * Using the optimal block size minimizes latency by avoiding internal buffering.
     *
     * **When you use a different block size than the optimal value, the enhancer will
     * introduce additional buffering latency on top of its base processing delay.**
     *
     * The optimal block size varies based on the sample rate. Each model operates on a
     * fixed time window length, so the required number of samples changes with sample rate.
     * For example, a model designed for 10 ms processing windows requires 480 samples at
     * 48 kHz, but only 160 samples at 16 kHz to capture the same duration of audio.
     *
     * Call this function with your intended sample rate before calling Enhancer::initialize
     * or Vad::initialize to determine the best block size for minimal latency.
     *
     * @param sample_rate Sample rate in Hz for which to calculate the optimal block size.
     * @return Optimal block size.
     *
     * @note Thread-safe and real-time safe.
     */
    size_t get_optimal_block_size(uint32_t sample_rate) const
    {
        size_t         block_size = 0;
        ::AicErrorCode rc = aic_model_get_optimal_block_size(model_, sample_rate, &block_size);
        assert(rc == AIC_ERROR_CODE_SUCCESS);
        (void) rc;
        return block_size;
    }

  private:
    // Friend declarations: allow Enhancer, Vad, AnalyzerPair and the experimental classes to
    // access the raw model handle for creation.
    friend class Enhancer;
    friend class Vad;
    friend struct AnalyzerPair;
    friend class experimental::BatchEnhancer;
    friend class experimental::HandoverDetector;

    // Creates an empty Model wrapper for internal use when creation fails.
    Model() : model_(nullptr) {}
    // Wraps an existing SDK model handle; this instance becomes responsible for destroying it.
    explicit Model(::AicModel* model) : model_(model) {}
};

// ---------------------------
// Configuration
// ---------------------------

/**
 * Audio configuration for an Enhancer, Vad, Collector or one of the experimental objects.
 *
 * All audio APIs are mono. To handle multi-channel audio, downmix to mono before processing,
 * or create one Enhancer / Vad / Collector per channel.
 */
struct AudioConfig
{
    uint32_t sample_rate;
    size_t   block_size;
    bool     variable_block_size;

    /**
     * Constructs an AudioConfig with the specified parameters.
     *
     * @param sample_rate Audio sample rate in Hz.
     * @param block_size Number of samples per process call (the maximum, if variable_block_size
     *                   is true).
     * @param variable_block_size True to permit shorter calls at the cost of added delay,
     *                            false for a fixed block size.
     */
    AudioConfig(uint32_t sample_rate, size_t block_size, bool variable_block_size = false)
        : sample_rate(sample_rate)
        , block_size(block_size)
        , variable_block_size(variable_block_size)
    {}
};

// ---------------------------
// Enhancer context wrapper
// ---------------------------

class EnhancerContext
{
  private:
    ::AicEnhancerContext* context_;

  public:
    /**
     * Releases this context handle without destroying the backing enhancer.
     *
     * @note Real-time safe, unless the enhancer was already destroyed: then releasing the last
     *       context frees memory.
     * @warning Do not use this handle concurrently with destruction or move assignment.
     *          Calls using other context handles may continue.
     */
    ~EnhancerContext()
    {
        if (context_)
        {
            aic_enhancer_context_destroy(context_);
        }
    }

    // Move constructor: the handle from the source EnhancerContext gets moved into the new
    // EnhancerContext
    EnhancerContext(EnhancerContext&& other) noexcept : context_(other.context_)
    {
        other.context_ = nullptr;
    }

    // Move assignment: replaces the currently owned handle with the source handle and clears the
    // source
    EnhancerContext& operator=(EnhancerContext&& other) noexcept
    {
        if (this != &other)
        {
            if (context_)
            {
                aic_enhancer_context_destroy(context_);
            }
            context_       = other.context_;
            other.context_ = nullptr;
        }
        return *this;
    }

    // Deleted copy constructor: copying is disabled because this wrapper has unique ownership of
    // the handle
    EnhancerContext(const EnhancerContext&) = delete;

    // Deleted copy assignment: copying is disabled for the same reason as the copy constructor
    EnhancerContext& operator=(const EnhancerContext&) = delete;

    /**
     * Requests a reset of internal processing state and buffers before the next processing call.
     * Any associated energy VAD is also reset when the request is handled.
     *
     * Reset does not wait for or cancel an in-flight Enhancer::process call. That call may still
     * produce audio and predictions from before the reset. Discard its results when interrupting
     * or seeking the stream.
     *
     * For a clean stream boundary, stop submitting audio, wait for in-flight processing to
     * finish, reset, discard any queued output, and then resume processing. The enhancer stays
     * initialized and retains its configured settings.
     *
     * @return ErrorCode::Success if the reset was requested, or an error code on failure.
     *
     * @note Thread-safe and real-time safe.
     */
    ErrorCode reset() const
    {
        ::AicErrorCode rc = aic_enhancer_context_reset(context_);
        return static_cast<ErrorCode>(static_cast<int>(rc));
    }

    /**
     * Modifies an enhancement parameter.
     *
     * All parameters can be changed during audio processing.
     * This function can be called from any thread.
     *
     * @param parameter Parameter to modify.
     * @param value New parameter value. See EnhancerParameter for ranges.
     * @return ErrorCode::Success on success, or ErrorCode::ParameterOutOfRange for a value
     *         outside the valid range.
     *
     * @note Thread-safe and real-time safe.
     */
    ErrorCode set_parameter(EnhancerParameter parameter, float value) const
    {
        ::AicErrorCode rc = aic_enhancer_context_set_parameter(
            context_, static_cast<::AicEnhancerParameter>(static_cast<int>(parameter)), value);
        return static_cast<ErrorCode>(static_cast<int>(rc));
    }

    /**
     * Retrieves the current value of a parameter.
     *
     * This function can be called from any thread.
     *
     * @param parameter Parameter to query.
     * @return Current parameter value.
     *
     * @note Thread-safe and real-time safe.
     */
    float get_parameter(EnhancerParameter parameter) const
    {
        float          value = 0.0f;
        ::AicErrorCode rc    = aic_enhancer_context_get_parameter(
            context_, static_cast<::AicEnhancerParameter>(static_cast<int>(parameter)), &value);
        assert(rc == AIC_ERROR_CODE_SUCCESS);
        (void) rc;
        return value;
    }

    /**
     * Returns the delay applied to the audio in samples for the current audio configuration.
     *
     * This value includes algorithmic processing delay and internal audio buffering.
     * The processed audio leaves Enhancer::process this many samples behind its input.
     * It does not include execution time or application scheduling delays.
     * Use this value to synchronize enhanced audio with other streams or to implement
     * delay compensation in your application.
     *
     * @return Audio delay in samples.
     *
     * @note Before initialization, returns the base processing delay using the
     *       enhancer's optimal block size at its native sample rate. After initialization,
     *       returns the delay for the configured sample rate and block size.
     * @note The delay value is expressed in samples at the configured sample rate.
     *       To convert to milliseconds: delay_ms = (delay_samples * 1000) / sample_rate.
     * @note Using a block size different from the model's optimal value increases delay.
     * @note Thread-safe and real-time safe.
     */
    size_t get_audio_delay() const
    {
        size_t         delay = 0;
        ::AicErrorCode rc    = aic_enhancer_context_get_audio_delay(context_, &delay);
        assert(rc == AIC_ERROR_CODE_SUCCESS);
        (void) rc;
        return delay;
    }

    /**
     * Replaces the bearer token on a running enhancer.
     *
     * Use this when your license key is a JWT and needs to be refreshed before it expires.
     * Audio processing continues uninterrupted; the context handle stays valid and the new
     * token is used for all subsequent authentication.
     *
     * In-place updates are only supported when both the original key and the new token are
     * JWTs. If either side is not a JWT, returns ErrorCode::TokenUpdateUnsupported and the
     * existing token stays in use.
     *
     * On any error, the active token and telemetry session remain unchanged, with no backoff
     * or interruption to processing. An unparseable token returns ErrorCode::LicenseFormatInvalid.
     *
     * Success applies the token immediately after local format validation; it does not mean
     * the backend has accepted it. If the backend rejects it (for example, expired or revoked),
     * the SDK retries with backoff without restoring the old token. Audio processing is
     * eventually disabled if no accepted token arrives in time. Supplying a known-good token
     * during that window recovers the session.
     *
     * @param token New JWT token string.
     * @return ErrorCode::Success on success, or an error code on failure.
     *
     * @note Thread-safe. Safe to call concurrently with audio processing.
     * @warning Not real-time safe; locks a mutex and allocates memory.
     */
    ErrorCode update_bearer_token(const std::string& token) const
    {
        ::AicErrorCode rc = aic_enhancer_context_update_bearer_token(context_, token.c_str());
        return static_cast<ErrorCode>(static_cast<int>(rc));
    }

  private:
    // Friend declaration: allows Enhancer to construct EnhancerContext instances from raw handles
    friend class Enhancer;

    // Constructor: creates an empty context wrapper for internal use when creation fails
    EnhancerContext() : context_(nullptr) {}

    // Constructor: wraps an existing SDK enhancer context handle; this instance becomes
    // responsible for destroying it
    explicit EnhancerContext(::AicEnhancerContext* context) : context_(context) {}
};

/**
 * Move-only control handle for an enhancer's energy-based VAD.
 *
 * All contexts from one enhancer share state and parameters. A context may safely outlive
 * its enhancer. Control and query methods are thread-safe and real-time safe. Destruction is
 * real-time safe unless the enhancer was already destroyed, and must not overlap calls on the
 * same handle.
 */
class EnergyVadContext
{
  private:
    ::AicEnergyVadContext* context_;

  public:
    /**
     * Releases this context handle without destroying the backing enhancer or disabling
     * its energy VAD.
     *
     * @note Real-time safe, unless the enhancer was already destroyed: then releasing the last
     *       context frees memory.
     *
     * @warning Do not use this handle concurrently with destruction or move assignment.
     *          Calls using other context handles may continue.
     */
    ~EnergyVadContext()
    {
        if (context_)
        {
            aic_energy_vad_context_destroy(context_);
        }
    }

    // Move constructor: transfers ownership of the energy VAD context handle
    EnergyVadContext(EnergyVadContext&& other) noexcept : context_(other.context_)
    {
        other.context_ = nullptr;
    }

    // Move assignment: replaces the currently owned handle with the source handle and clears the
    // source
    EnergyVadContext& operator=(EnergyVadContext&& other) noexcept
    {
        if (this != &other)
        {
            if (context_)
            {
                aic_energy_vad_context_destroy(context_);
            }
            context_       = other.context_;
            other.context_ = nullptr;
        }
        return *this;
    }

    // Deleted copy constructor: copying is disabled because this wrapper has unique ownership of
    // the handle
    EnergyVadContext(const EnergyVadContext&) = delete;

    // Deleted copy assignment: copying is disabled for the same reason as the copy constructor
    EnergyVadContext& operator=(const EnergyVadContext&) = delete;

    /**
     * Clears the published speech detection value immediately and requests a detector reset
     * before the next energy VAD hop is processed.
     *
     * Reset does not wait for or cancel in-flight processing. The backing enhancer may still
     * publish predictions from pre-reset audio after reset returns. Ignore results from that
     * processing call when interrupting or seeking the stream.
     *
     * For a clean stream boundary, stop submitting audio, wait for in-flight processing to
     * finish, reset the backing enhancer with EnhancerContext::reset (which also resets this
     * VAD), and then resume. Resetting only this energy VAD retains its parameters and does not
     * reset the backing enhancer's model or audio buffers.
     *
     * @return ErrorCode::Success if the reset was requested, or an error code on failure.
     * @note Thread-safe and real-time safe.
     */
    ErrorCode reset() const
    {
        ::AicErrorCode rc = aic_energy_vad_context_reset(context_);
        return static_cast<ErrorCode>(static_cast<int>(rc));
    }

    /**
     * Returns the energy VAD's prediction, false before processing or after reset.
     *
     * Predictions update automatically during Enhancer::process, using the enhanced signal
     * before output mixing. They stop updating if the enhancer stops processing or is destroyed.
     * The prediction lags input by get_prediction_delay() samples; speech hold and minimum
     * speech duration additionally affect decision timing.
     *
     * @note Thread-safe and real-time safe.
     */
    bool is_speech_detected() const
    {
        bool           value = false;
        ::AicErrorCode rc    = aic_energy_vad_context_is_speech_detected(context_, &value);
        assert(rc == AIC_ERROR_CODE_SUCCESS);
        (void) rc;
        return value;
    }

    /**
     * Returns prediction latency in samples, equal to EnhancerContext::get_audio_delay.
     *
     * Energy detection adds no extra enhancement pass or audio delay. Speech hold and minimum
     * speech duration are not included in this value.
     * Before initialization, returns the base delay at the model's native sample rate and
     * optimal block size. After initialization, uses the configured sample rate and includes
     * input buffering for non-optimal or variable block sizes. This includes input reblocking,
     * STFT and enhancement model processing delay. To convert to milliseconds:
     * delay_ms = (delay_samples * 1000) / sample_rate.
     *
     * @return Prediction delay in samples.
     *
     * @note Thread-safe and real-time safe.
     */
    size_t get_prediction_delay() const
    {
        size_t         delay = 0;
        ::AicErrorCode rc    = aic_energy_vad_context_get_prediction_delay(context_, &delay);
        assert(rc == AIC_ERROR_CODE_SUCCESS);
        (void) rc;
        return delay;
    }

    /**
     * Modifies an energy VAD parameter.
     *
     * All parameters can be changed during audio processing.
     * This function can be called from any thread.
     *
     * @param parameter Parameter to modify.
     * @param value New parameter value. See VadParameter for ranges.
     *              Sensitivity ranges from 1.0 to 15.0.
     * @return ErrorCode::Success on success, or ErrorCode::ParameterOutOfRange for a value
     *         outside the valid range.
     *
     * @note Thread-safe and real-time safe.
     */
    ErrorCode set_parameter(VadParameter parameter, float value) const
    {
        ::AicErrorCode rc = aic_energy_vad_context_set_parameter(
            context_, static_cast<::AicVadParameter>(static_cast<int>(parameter)), value);
        return static_cast<ErrorCode>(static_cast<int>(rc));
    }

    /**
     * Retrieves the current value of a parameter.
     *
     * This function can be called from any thread.
     *
     * @param parameter Parameter to query.
     * @return Current parameter value. Sensitivity uses the energy-based range, 1.0 to 15.0.
     *
     * @note Thread-safe and real-time safe.
     */
    float get_parameter(VadParameter parameter) const
    {
        float          value = 0.0f;
        ::AicErrorCode rc    = aic_energy_vad_context_get_parameter(
            context_, static_cast<::AicVadParameter>(static_cast<int>(parameter)), &value);
        assert(rc == AIC_ERROR_CODE_SUCCESS);
        (void) rc;
        return value;
    }

  private:
    // Friend declaration: allows Enhancer to construct EnergyVadContext instances from raw handles
    friend class Enhancer;

    // Constructor: creates an empty VAD context wrapper for internal use when creation fails
    EnergyVadContext() : context_(nullptr) {}
    // Constructor: wraps an existing SDK VAD context handle; this instance becomes responsible for
    // destroying it
    explicit EnergyVadContext(::AicEnergyVadContext* context) : context_(context) {}
};

// ---------------------------
// Enhancer wrapper
// ---------------------------

class Enhancer
{
  private:
    ::AicEnhancer* enhancer_;

  public:
    /**
     * Releases the owned enhancer handle.
     *
     * @warning Do not use this object from another thread during destruction or move assignment.
     */
    ~Enhancer()
    {
        if (enhancer_)
        {
            aic_enhancer_destroy(enhancer_);
        }
    }

    // Move constructor: the handle from the source Enhancer gets moved into the new Enhancer
    Enhancer(Enhancer&& other) noexcept : enhancer_(other.enhancer_)
    {
        other.enhancer_ = nullptr;
    }

    // Move assignment: replaces the currently owned handle with the source handle and clears the
    // source
    Enhancer& operator=(Enhancer&& other) noexcept
    {
        if (this != &other)
        {
            if (enhancer_)
            {
                aic_enhancer_destroy(enhancer_);
            }
            enhancer_       = other.enhancer_;
            other.enhancer_ = nullptr;
        }
        return *this;
    }

    // Deleted copy constructor: copying is disabled because this wrapper has unique ownership of
    // the handle
    Enhancer(const Enhancer&) = delete;

    // Deleted copy assignment: copying is disabled for the same reason as the copy constructor
    Enhancer& operator=(const Enhancer&) = delete;

    /**
     * Creates a new audio enhancer instance from an enhancement or bypass model.
     *
     * Multiple enhancers can be created to process different audio streams simultaneously
     * or to switch between different enhancement models at runtime.
     *
     * @param model Enhancement or bypass model instance to process.
     * @param license_key SDK license key. Accepts both regular license keys and JWT tokens.
     * @param otel_config Optional OpenTelemetry configuration. Pass nullptr to use the
     *                    `AIC_SDK_OTEL_ENABLE` environment variable instead.
     * @return Result containing the Enhancer and an ErrorCode. Returns
     *         ErrorCode::ModelTypeUnsupported if the model is not an enhancement or bypass model.
     *
     * License errors include ErrorCode::LicenseFormatInvalid,
     * ErrorCode::LicenseVersionUnsupported and ErrorCode::LicenseExpired.
     *
     * @note Reusing a Model creates independent instances sharing its underlying data.
     *       The Model handle may be destroyed first, but its backing buffer/file must remain
     *       valid and unchanged for the lifetime of the Enhancer.
     * @warning Allocates memory. Avoid calling from real-time audio threads.
     */
    static Result<Enhancer> create(const Model&       model,
                                   const std::string& license_key,
                                   const OtelConfig*  otel_config = nullptr);

    /**
     * Configures the enhancer for a specific audio format.
     *
     * This function must be called before processing any audio.
     * For the lowest delay use the sample rate and block size returned by
     * Model::get_optimal_sample_rate and Model::get_optimal_block_size.
     *
     * If initialization fails, the enhancer is left uninitialized. A successful initialization
     * must be completed before processing audio again. Successful reinitialization clears
     * buffered audio and processing history, including energy VAD predictions. The configured
     * enhancement settings are retained.
     *
     * @param sample_rate Audio sample rate in Hz (8000 - 192000).
     * @param block_size Number of samples per process call (the maximum, if variable_block_size
     *                   is true).
     * @param variable_block_size If true, permits shorter calls at the cost of added delay;
     *                            calls larger than block_size are always rejected.
     * @return ErrorCode::Success if configuration is accepted, or
     *         ErrorCode::AudioConfigUnsupported if the configuration is unsupported.
     *
     * @note The enhancer is mono only. Downmix multi-channel audio before processing, or create
     *       one enhancer per channel.
     * @warning Allocates memory; not real-time safe. Do not use the enhancer object from
     *          another thread during initialization.
     */
    ErrorCode initialize(uint32_t sample_rate, size_t block_size, bool variable_block_size)
    {
        ::AicErrorCode rc =
            aic_enhancer_initialize(enhancer_, sample_rate, block_size, variable_block_size);
        return static_cast<ErrorCode>(static_cast<int>(rc));
    }

    /**
     * Enhances speech in the provided mono audio block in-place.
     *
     * @param audio Non-null pointer to a mono audio block of audio_len samples.
     * @param audio_len Number of samples in the block. Must match the block size from
     *                  initialization, or be less than or equal to it if variable_block_size
     *                  was enabled.
     * @return ErrorCode::Success on success; ErrorCode::NotInitialized if initialize was not
     *         called, ErrorCode::AudioConfigMismatch for a block size mismatch, or
     *         ErrorCode::NullPointer for a null audio pointer.
     *         ErrorCode::ProcessingNotAllowed indicates authorization or usage-reporting failure.
     *
     * @warning Real-time safe, but do not use the enhancer object from another thread during
     *          this call. Its context APIs may be called concurrently.
     */
    ErrorCode process(float* audio, size_t audio_len)
    {
        ::AicErrorCode rc = aic_enhancer_process(enhancer_, audio, audio_len);
        return static_cast<ErrorCode>(static_cast<int>(rc));
    }

    /**
     * Terminates the telemetry session associated with this enhancer.
     *
     * Once the request has been handled, the enhancer is no longer allowed to process audio.
     *
     * A telemetry session is stopped automatically when the Enhancer is destroyed. Use this
     * function in lifecycle management events where destruction may be delayed, for example when
     * this SDK is wrapped by a language with automatic memory management.
     *
     * Blocks until the telemetry session is terminated unless another session is still alive.
     * In that case, returns early and termination happens asynchronously. The wait depends on
     * all active SDK telemetry sessions, including those of other object types.
     *
     * After termination, processing cannot be restarted. Create a new Enhancer to process audio
     * again.
     *
     * @return ErrorCode::Success if termination was requested successfully, or an error code on
     *         failure.
     *
     * @warning Not real-time safe; may block until the session is terminated. Not thread-safe;
     *          ensure no other threads are using the enhancer while this call is active.
     */
    ErrorCode terminate_session()
    {
        ::AicErrorCode rc = aic_enhancer_terminate_session(enhancer_);
        return static_cast<ErrorCode>(static_cast<int>(rc));
    }

    /**
     * Creates an enhancer context handle for thread-safe control APIs.
     *
     * The returned context can be used to reset the enhancer, adjust parameters,
     * and query the audio delay from any thread.
     *
     * @return Result containing the EnhancerContext and an ErrorCode.
     *
     * @note Real-time safe. Do not call this while Enhancer::process or another method that is
     *       not thread-safe uses the enhancer. Existing contexts may be used concurrently.
     */
    Result<EnhancerContext> create_context() const;

    /**
     * Creates a context for the energy VAD driven by this enhancer's enhanced signal.
     *
     * No separate model or process call is needed. All contexts share the same VAD.
     * Creating a context keeps enhancement inference active even when bypassed or when the
     * enhancement level is zero, for the enhancer's lifetime, including after contexts are
     * destroyed. A context can safely outlive the enhancer, but stops receiving new data.
     *
     * @return Result containing the EnergyVadContext and an ErrorCode.
     *
     * @note Real-time safe. Do not call this while Enhancer::process or another method that is
     *       not thread-safe uses the enhancer. Existing contexts may be used concurrently.
     */
    Result<EnergyVadContext> create_energy_vad_context() const;

  private:
    // Constructor: creates an empty Enhancer wrapper for internal use when creation fails
    Enhancer() : enhancer_(nullptr) {}
    // Constructor: wraps an existing SDK enhancer handle; this instance becomes responsible for
    // destroying it
    explicit Enhancer(::AicEnhancer* enhancer) : enhancer_(enhancer) {}
};

// ---------------------------
// VAD context wrapper
// ---------------------------

class VadContext
{
  private:
    ::AicVadContext* context_;

  public:
    /**
     * Releases this context handle without destroying the backing VAD.
     *
     * @note Real-time safe, unless the VAD was already destroyed: then releasing the last
     *       context frees memory.
     * @warning Do not use this handle concurrently with destruction or move assignment.
     *          Calls using other context handles may continue.
     */
    ~VadContext()
    {
        if (context_)
        {
            aic_vad_context_destroy(context_);
        }
    }

    // Move constructor: the handle from the source VadContext gets moved into the new VadContext
    VadContext(VadContext&& other) noexcept : context_(other.context_)
    {
        other.context_ = nullptr;
    }

    // Move assignment: replaces the currently owned handle with the source handle and clears the
    // source
    VadContext& operator=(VadContext&& other) noexcept
    {
        if (this != &other)
        {
            if (context_)
            {
                aic_vad_context_destroy(context_);
            }
            context_       = other.context_;
            other.context_ = nullptr;
        }
        return *this;
    }

    // Deleted copy constructor: copying is disabled because this wrapper has unique ownership of
    // the handle
    VadContext(const VadContext&) = delete;

    // Deleted copy assignment: copying is disabled for the same reason as the copy constructor
    VadContext& operator=(const VadContext&) = delete;

    /**
     * Clears published predictions immediately and requests a stream, model, and VAD reset
     * before the next processing call.
     *
     * Reset does not wait for or cancel an in-flight Vad::process call. That call may publish
     * pre-reset predictions after reset returns. Ignore those predictions until a subsequent
     * processing call has handled the reset and completed.
     *
     * For a clean stream boundary when interrupting or seeking, stop submitting audio, wait for
     * in-flight processing to finish, reset, and then resume processing. The VAD stays
     * initialized and retains its configured settings.
     *
     * @return ErrorCode::Success if the reset was requested, or an error code on failure.
     *
     * @note Thread-safe and real-time safe.
     */
    ErrorCode reset() const
    {
        ::AicErrorCode rc = aic_vad_context_reset(context_);
        return static_cast<ErrorCode>(static_cast<int>(rc));
    }

    /**
     * Returns the VAD's prediction.
     *
     * The prediction is initially false. It gets updated as audio is processed through the VAD.
     * Resetting the VAD erases the last prediction and sets the value back to false.
     *
     * **Important:**
     * - The latency of the VAD prediction is equal to the backing Vad's processing latency,
     *   reported by VadContext::get_prediction_delay. The prediction lags its input by that many
     *   samples; the audio itself is not delayed, Vad::process leaves the buffer untouched.
     * - If the backing Vad stops being processed, the VAD will not update its speech detection
     *   prediction.
     *
     * @return True if speech is detected, false otherwise.
     *
     * @note Thread-safe and real-time safe.
     */
    bool is_speech_detected() const
    {
        bool           value = false;
        ::AicErrorCode rc    = aic_vad_context_is_speech_detected(context_, &value);
        assert(rc == AIC_ERROR_CODE_SUCCESS);
        (void) rc;
        return value;
    }

    /**
     * Returns the raw prediction of the VAD, without any processing.
     *
     * The prediction is initially 0.0. It gets updated as audio is processed through the VAD.
     * Resetting the VAD erases the last prediction and sets the value back to 0.0.
     *
     * In contrast to is_speech_detected(), this returns the model's direct prediction without
     * going through the SDK's VAD post-processing, such as speech hold duration and sensitivity
     * thresholding.
     *
     * This value may be used to build other abstractions on top of this data.
     *
     * **Important:**
     * - The latency of the VAD prediction is equal to the backing Vad's processing latency,
     *   reported by VadContext::get_prediction_delay. The prediction lags its input by that many
     *   samples; the audio itself is not delayed, Vad::process leaves the buffer untouched.
     * - If the backing Vad stops being processed, the VAD will not update its prediction.
     *
     * @return Raw VAD probability.
     *
     * @note Thread-safe and real-time safe.
     */
    float get_raw_vad_probability() const
    {
        float          value = 0.0f;
        ::AicErrorCode rc    = aic_vad_context_get_raw_vad_probability(context_, &value);
        assert(rc == AIC_ERROR_CODE_SUCCESS);
        (void) rc;
        return value;
    }

    /**
     * Returns the total VAD prediction delay in samples for the current audio configuration.
     *
     * This includes input reblocking, STFT and model processing delay. Use this value to line up
     * VAD decisions with the input timeline.
     *
     * This delay is **not** applied to the audio: Vad::process leaves its input buffer untouched.
     * The value only describes how far behind its input the published prediction is. When
     * enhancement and VAD run side by side on the same input block, this delay is independent of
     * EnhancerContext::get_audio_delay.
     *
     * @return Prediction delay in samples.
     *
     * @note Before initialization, returns the base processing delay using the VAD's optimal
     *       block size at its native sample rate. After initialization, returns the end-to-end
     *       prediction delay at the initialized sample rate, including input buffering latency
     *       for the configured block size.
     * @note The delay value is expressed in samples at the configured sample rate.
     *       To convert to milliseconds: delay_ms = (delay_samples * 1000) / sample_rate.
     * @note Using a block size different from the model's optimal value, or enabling variable
     *       block sizes, can add input-buffering latency before a new prediction is published.
     * @note Thread-safe and real-time safe.
     */
    size_t get_prediction_delay() const
    {
        size_t         delay = 0;
        ::AicErrorCode rc    = aic_vad_context_get_prediction_delay(context_, &delay);
        assert(rc == AIC_ERROR_CODE_SUCCESS);
        (void) rc;
        return delay;
    }

    /**
     * Modifies a VAD parameter.
     *
     * All parameters can be changed during audio processing.
     * This function can be called from any thread.
     *
     * @param parameter Parameter to modify.
     * @param value New parameter value. See VadParameter for ranges.
     * @return ErrorCode::Success on success, or ErrorCode::ParameterOutOfRange for a value
     *         outside the valid range.
     *
     * @note Thread-safe and real-time safe.
     */
    ErrorCode set_parameter(VadParameter parameter, float value) const
    {
        ::AicErrorCode rc = aic_vad_context_set_parameter(
            context_, static_cast<::AicVadParameter>(static_cast<int>(parameter)), value);
        return static_cast<ErrorCode>(static_cast<int>(rc));
    }

    /**
     * Retrieves the current value of a parameter.
     *
     * This function can be called from any thread.
     *
     * @param parameter Parameter to query.
     * @return Current parameter value.
     *
     * @note Thread-safe and real-time safe.
     */
    float get_parameter(VadParameter parameter) const
    {
        float          value = 0.0f;
        ::AicErrorCode rc    = aic_vad_context_get_parameter(
            context_, static_cast<::AicVadParameter>(static_cast<int>(parameter)), &value);
        assert(rc == AIC_ERROR_CODE_SUCCESS);
        (void) rc;
        return value;
    }

    /**
     * Replaces the bearer token on a running VAD.
     *
     * Use this when your license key is a JWT and needs to be refreshed before it expires.
     * Audio processing continues uninterrupted; the context handle stays valid and the new
     * token is used for all subsequent authentication.
     *
     * In-place updates are only supported when both the original key and the new token are
     * JWTs. If either side is not a JWT, returns ErrorCode::TokenUpdateUnsupported and the
     * existing token stays in use.
     *
     * On any error, the active token and telemetry session remain unchanged, with no backoff
     * or interruption to processing. An unparseable token returns ErrorCode::LicenseFormatInvalid.
     *
     * Success applies the token immediately after local format validation; it does not mean
     * the backend has accepted it. If the backend rejects it (for example, expired or revoked),
     * the SDK retries with backoff without restoring the old token. Audio processing is
     * eventually disabled if no accepted token arrives in time. Supplying a known-good token
     * during that window recovers the session.
     *
     * @param token New JWT token string.
     * @return ErrorCode::Success on success, or an error code on failure.
     *
     * @note Thread-safe. Safe to call concurrently with Vad::process.
     * @warning Not real-time safe; locks a mutex and allocates memory.
     */
    ErrorCode update_bearer_token(const std::string& token) const
    {
        ::AicErrorCode rc = aic_vad_context_update_bearer_token(context_, token.c_str());
        return static_cast<ErrorCode>(static_cast<int>(rc));
    }

  private:
    // Friend declaration: allows Vad to construct VadContext instances from raw handles
    friend class Vad;

    // Constructor: creates an empty VAD context wrapper for internal use when creation fails
    VadContext() : context_(nullptr) {}
    // Constructor: wraps an existing SDK VAD context handle; this instance becomes responsible for
    // destroying it
    explicit VadContext(::AicVadContext* context) : context_(context) {}
};

// ---------------------------
// VAD wrapper
// ---------------------------

/**
 * Voice activity detector running a dedicated VAD model.
 *
 * The Vad is a standalone object with its own lifecycle: create it from a VAD model, initialize
 * it for your audio format, and feed it every mono audio block with Vad::process. Read its
 * predictions through a VadContext.
 *
 * When enhancement and VAD run together, feed the Vad the original input audio rather than the
 * output of Enhancer::process. Vad::process does not modify its input, so calling it on the same
 * buffer before Enhancer::process keeps the VAD on the unprocessed signal.
 */
class Vad
{
  private:
    ::AicVad* vad_;

  public:
    /**
     * Releases the owned VAD handle.
     *
     * @warning Do not use this object from another thread during destruction or move assignment.
     */
    ~Vad()
    {
        if (vad_)
        {
            aic_vad_destroy(vad_);
        }
    }

    // Move constructor: the handle from the source Vad gets moved into the new Vad
    Vad(Vad&& other) noexcept : vad_(other.vad_)
    {
        other.vad_ = nullptr;
    }

    // Move assignment: replaces the currently owned handle with the source handle and clears the
    // source
    Vad& operator=(Vad&& other) noexcept
    {
        if (this != &other)
        {
            if (vad_)
            {
                aic_vad_destroy(vad_);
            }
            vad_       = other.vad_;
            other.vad_ = nullptr;
        }
        return *this;
    }

    // Deleted copy constructor: copying is disabled because this wrapper has unique ownership of
    // the handle
    Vad(const Vad&) = delete;

    // Deleted copy assignment: copying is disabled for the same reason as the copy constructor
    Vad& operator=(const Vad&) = delete;

    /**
     * Creates a new voice activity detector instance from a dedicated VAD model.
     *
     * Multiple Vad instances can be created to process different audio streams simultaneously.
     *
     * @param model VAD model instance to process.
     * @param license_key SDK license key. Accepts both regular license keys and JWT tokens.
     * @param otel_config Optional OpenTelemetry configuration. Pass nullptr to use the
     *                    `AIC_SDK_OTEL_ENABLE` environment variable instead.
     * @return Result containing the Vad and an ErrorCode. Returns
     *         ErrorCode::ModelTypeUnsupported if the model is not a VAD model.
     *
     * License errors include ErrorCode::LicenseFormatInvalid,
     * ErrorCode::LicenseVersionUnsupported and ErrorCode::LicenseExpired.
     *
     * @note Reusing a Model creates independent instances sharing its underlying data.
     *       The Model handle may be destroyed first, but its backing buffer/file must remain
     *       valid and unchanged for the lifetime of the Vad.
     * @warning Allocates memory. Avoid calling from real-time audio threads.
     */
    static Result<Vad> create(const Model&       model,
                              const std::string& license_key,
                              const OtelConfig*  otel_config = nullptr);

    /**
     * Configures the VAD for a specific audio format.
     *
     * This function must be called before processing any audio.
     * For the most frequent prediction updates use the sample rate and block size returned by
     * Model::get_optimal_sample_rate and Model::get_optimal_block_size.
     *
     * If initialization fails, the VAD is left uninitialized. A successful initialization must
     * be completed before processing audio again. Successful reinitialization clears the audio
     * buffers, model state, and published predictions. The configured VAD parameters are
     * retained.
     *
     * @param sample_rate Audio sample rate in Hz (8000 - 192000).
     * @param block_size Number of samples per process call (the maximum, if variable_block_size
     *                   is true).
     * @param variable_block_size If true, permits shorter calls at the cost of extra buffering
     *                            before new predictions are published; calls larger than
     *                            block_size are always rejected.
     * @return ErrorCode::Success if configuration is accepted, or
     *         ErrorCode::AudioConfigUnsupported if the configuration is unsupported.
     *
     * @warning Allocates memory; not real-time safe. Do not use the VAD object from
     *          another thread during initialization.
     */
    ErrorCode initialize(uint32_t sample_rate, size_t block_size, bool variable_block_size)
    {
        ::AicErrorCode rc = aic_vad_initialize(vad_, sample_rate, block_size, variable_block_size);
        return static_cast<ErrorCode>(static_cast<int>(rc));
    }

    /**
     * Processes the provided mono audio block and updates the VAD prediction.
     *
     * The input audio is read-only and is not modified. When also enhancing, pass original
     * input here before Enhancer::process. Enhanced output differs from the signal the VAD
     * model expects and adds the enhancer's audio delay to the VAD's prediction delay.
     *
     * @param audio Non-null pointer to a mono audio block of audio_len samples.
     * @param audio_len Number of samples in the block. Must match the block size from
     *                  initialization, or be less than or equal to it if variable_block_size
     *                  was enabled.
     * @return ErrorCode::Success on success; ErrorCode::NotInitialized if initialize was not
     *         called, ErrorCode::AudioConfigMismatch for a block size mismatch, or
     *         ErrorCode::NullPointer for a null audio pointer.
     *         ErrorCode::ProcessingNotAllowed indicates authorization or usage-reporting failure.
     *
     * @warning Real-time safe, but do not use the VAD object from another thread during
     *          this call. Its context APIs may be called concurrently.
     */
    ErrorCode process(const float* audio, size_t audio_len)
    {
        ::AicErrorCode rc = aic_vad_process(vad_, audio, audio_len);
        return static_cast<ErrorCode>(static_cast<int>(rc));
    }

    /**
     * Terminates the telemetry session associated with this VAD.
     *
     * Once the request has been handled, the VAD is no longer allowed to process audio.
     *
     * A telemetry session is stopped automatically when the Vad is destroyed. Use this function
     * in lifecycle management events where destruction may be delayed, for example when this SDK
     * is wrapped by a language with automatic memory management.
     *
     * Blocks until the telemetry session is terminated unless another session is still alive.
     * In that case, returns early and termination happens asynchronously. The wait depends on
     * all active SDK telemetry sessions, including those of other object types.
     *
     * After termination, processing cannot be restarted. Create a new Vad to process audio
     * again.
     *
     * @return ErrorCode::Success if termination was requested successfully, or an error code on
     *         failure.
     *
     * @warning Not real-time safe; may block until the session is terminated. Not thread-safe;
     *          ensure no other threads are using the VAD while this call is active.
     */
    ErrorCode terminate_session()
    {
        ::AicErrorCode rc = aic_vad_terminate_session(vad_);
        return static_cast<ErrorCode>(static_cast<int>(rc));
    }

    /**
     * Creates a VAD context handle for thread-safe control APIs.
     *
     * The voice activity detection works automatically as Vad::process processes audio.
     * All contexts created from this Vad share the same VAD state and parameters.
     *
     * **Important:** If the backing Vad is destroyed, the context will stop producing new data.
     * It is safe to destroy the Vad without destroying the context.
     *
     * @return Result containing the VadContext and an ErrorCode.
     *
     * @note Real-time safe. Do not call this while Vad::process or another method that is not
     *       thread-safe uses the VAD. Existing contexts may be used concurrently.
     */
    Result<VadContext> create_context() const;

  private:
    // Constructor: creates an empty Vad wrapper for internal use when creation fails
    Vad() : vad_(nullptr) {}
    // Constructor: wraps an existing SDK VAD handle; this instance becomes responsible for
    // destroying it
    explicit Vad(::AicVad* vad) : vad_(vad) {}
};

// ---------------------------
// Collector wrapper
// ---------------------------

/**
 * Buffers audio in the real-time thread for later, non-real-time analysis.
 *
 * A Collector is created together with an Analyzer via AnalyzerPair::create. Place the
 * Collector in your audio thread and feed it mono audio with Collector::buffer, mirroring the
 * Enhancer::process call. The Analyzer then reads the buffered audio from another thread.
 *
 * The Collector retains a span of audio determined by the analysis model; as new samples are
 * buffered, the oldest audio is discarded.
 */
class Collector
{
  private:
    ::AicCollector* collector_;

  public:
    /**
     * Releases the owned collector handle.
     *
     * @warning Do not use this object from another thread during destruction or move assignment.
     */
    ~Collector()
    {
        if (collector_)
        {
            aic_collector_destroy(collector_);
        }
    }

    // Move constructor: the handle from the source Collector gets moved into the new Collector
    Collector(Collector&& other) noexcept : collector_(other.collector_)
    {
        other.collector_ = nullptr;
    }

    // Move assignment: replaces the currently owned handle with the source handle and clears the
    // source
    Collector& operator=(Collector&& other) noexcept
    {
        if (this != &other)
        {
            if (collector_)
            {
                aic_collector_destroy(collector_);
            }
            collector_       = other.collector_;
            other.collector_ = nullptr;
        }
        return *this;
    }

    // Deleted copy constructor: copying is disabled because this wrapper has unique ownership of
    // the handle
    Collector(const Collector&) = delete;

    // Deleted copy assignment: copying is disabled for the same reason as the copy constructor
    Collector& operator=(const Collector&) = delete;

    /**
     * Configures the collector for a specific audio format.
     *
     * Must be called before buffering any audio. Using the sample rate and block size returned by
     * Model::get_optimal_sample_rate and Model::get_optimal_block_size avoids internal resampling
     * and rebuffering.
     *
     * If initialization fails, the collector is left uninitialized. A successful initialization
     * must be completed before buffering audio again. Successful reinitialization clears
     * buffered audio and collected history.
     *
     * @param sample_rate Audio sample rate in Hz (8000 - 192000).
     * @param block_size Number of samples per buffer call (the maximum, if variable_block_size
     *                   is true).
     * @param variable_block_size If true, permits shorter calls at the cost of added delay;
     *                            calls larger than block_size are always rejected.
     * @return ErrorCode::Success if configuration is accepted, or
     *         ErrorCode::AudioConfigUnsupported if the configuration is unsupported.
     *
     * @warning Allocates memory; not real-time safe. Do not use the collector object from
     *          another thread during initialization.
     */
    ErrorCode initialize(uint32_t sample_rate, size_t block_size, bool variable_block_size)
    {
        ::AicErrorCode rc =
            aic_collector_initialize(collector_, sample_rate, block_size, variable_block_size);
        return static_cast<ErrorCode>(static_cast<int>(rc));
    }

    /**
     * Buffers a mono audio block for later offline use.
     *
     * The input audio is read-only and is not modified.
     *
     * @param audio Non-null pointer to a mono audio block of audio_len samples.
     * @param audio_len Number of samples in the block. Must match the block size from
     *                  initialization, or be less than or equal to it if variable_block_size
     *                  was enabled.
     * @return ErrorCode::Success on success; ErrorCode::NotInitialized if initialize was not
     *         called, ErrorCode::AudioConfigMismatch for a block size mismatch, or
     *         ErrorCode::NullPointer for a null audio pointer.
     *
     * @warning Real-time safe, but do not use the collector object from another thread during
     *          this call.
     */
    ErrorCode buffer(const float* audio, size_t audio_len)
    {
        ::AicErrorCode rc = aic_collector_buffer(collector_, audio, audio_len);
        return static_cast<ErrorCode>(static_cast<int>(rc));
    }

  private:
    // Friend declaration: allows AnalyzerPair to construct Collector instances from raw handles
    friend struct AnalyzerPair;

    // Constructor: creates an empty collector wrapper for internal use when creation fails
    Collector() : collector_(nullptr) {}
    // Constructor: wraps an existing SDK collector handle; this instance becomes responsible for
    // destroying it
    explicit Collector(::AicCollector* collector) : collector_(collector) {}
};

// ---------------------------
// Analyzer wrapper
// ---------------------------

/**
 * Runs the analysis model over audio buffered by its paired Collector.
 *
 * Analysis models are computationally expensive and must not run in the audio thread. Run the
 * Analyzer on a separate thread; it reads the audio buffered by the Collector safely across
 * threads. The Collector and Analyzer are independent and can be destroyed in any order.
 */
class Analyzer
{
  private:
    ::AicAnalyzer* analyzer_;

  public:
    /**
     * Releases the owned analyzer handle.
     *
     * @warning Do not use this object from another thread during destruction or move assignment.
     */
    ~Analyzer()
    {
        if (analyzer_)
        {
            aic_analyzer_destroy(analyzer_);
        }
    }

    // Move constructor: the handle from the source Analyzer gets moved into the new Analyzer
    Analyzer(Analyzer&& other) noexcept : analyzer_(other.analyzer_)
    {
        other.analyzer_ = nullptr;
    }

    // Move assignment: replaces the currently owned handle with the source handle and clears the
    // source
    Analyzer& operator=(Analyzer&& other) noexcept
    {
        if (this != &other)
        {
            if (analyzer_)
            {
                aic_analyzer_destroy(analyzer_);
            }
            analyzer_       = other.analyzer_;
            other.analyzer_ = nullptr;
        }
        return *this;
    }

    // Deleted copy constructor: copying is disabled because this wrapper has unique ownership of
    // the handle
    Analyzer(const Analyzer&) = delete;

    // Deleted copy assignment: copying is disabled for the same reason as the copy constructor
    Analyzer& operator=(const Analyzer&) = delete;

    /**
     * Clears all internal state and buffers of both the analyzer and its collector.
     *
     * Call this when the audio stream is interrupted or when seeking to prevent mispredictions
     * from previous audio content. The collector stays initialized to the configured settings.
     *
     * @return ErrorCode::Success on success, or an error code on failure.
     *
     * @note Thread-safe and real-time safe.
     */
    ErrorCode reset() const
    {
        ::AicErrorCode rc = aic_analyzer_reset(analyzer_);
        return static_cast<ErrorCode>(static_cast<int>(rc));
    }

    /**
     * Analyzes the buffered signal.
     *
     * Runs a forward pass of the analysis model over a fixed length of audio determined by the
     * model. If called before the collector has buffered that much audio, the tail of the input
     * is padded with silence.
     *
     * @return Result containing the AnalysisResult scores and an ErrorCode.
     *         ErrorCode::ProcessingNotAllowed indicates authorization or usage-reporting failure.
     *
     * @warning Not real-time safe and not thread-safe; do not call from real-time audio threads
     *          or use this analyzer from any other thread during this call.
     *          Collector::buffer may run concurrently on the paired collector.
     */
    Result<AnalysisResult> analyze_buffered()
    {
        ::AicAnalysisResult raw{};
        ::AicErrorCode      rc = aic_analyzer_analyze_buffered(analyzer_, &raw);

        if (rc == AIC_ERROR_CODE_SUCCESS)
        {
            AnalysisResult out{raw.risk_score,         raw.speaker_reverb, raw.speaker_loudness,
                               raw.interfering_speech, raw.noise,          raw.codec_degradation,
                               raw.packet_loss};
            return Result<AnalysisResult>(out, ErrorCode::Success);
        }

        return Result<AnalysisResult>(AnalysisResult{},
                                      static_cast<ErrorCode>(static_cast<int>(rc)));
    }

    /**
     * Terminates the telemetry session associated with this analyzer.
     *
     * Once the request has been handled, the analyzer is no longer allowed to analyze buffered
     * audio.
     *
     * A telemetry session is stopped automatically when the Analyzer is destroyed. Use this
     * function in lifecycle management events where destruction may be delayed, for example when
     * this SDK is wrapped by a language with automatic memory management.
     *
     * Blocks until the telemetry session is terminated unless another session is still alive.
     * In that case, returns early and termination happens asynchronously. The wait depends on
     * all active SDK telemetry sessions, including those of other object types.
     *
     * After termination, analysis cannot be restarted. Create a new AnalyzerPair to analyze
     * audio again.
     *
     * @return ErrorCode::Success if termination was requested successfully, or an error code on
     *         failure.
     *
     * @warning Not real-time safe; may block until the session is terminated. Not thread-safe;
     *          ensure no other threads are using the analyzer while this call is active.
     */
    ErrorCode terminate_session()
    {
        ::AicErrorCode rc = aic_analyzer_terminate_session(analyzer_);
        return static_cast<ErrorCode>(static_cast<int>(rc));
    }

    /**
     * Replaces the bearer token on a running analyzer.
     *
     * Use this when your license key is a JWT and needs to be refreshed before it expires. The
     * analyzer handle stays valid and buffered audio remains available.
     *
     * In-place updates are only supported when both the original key and the new token are JWTs.
     * If either side is not a JWT, returns ErrorCode::TokenUpdateUnsupported and the existing
     * token stays in use.
     *
     * On any error, the active token and telemetry session remain unchanged, with no backoff
     * or interruption to processing. An unparseable token returns ErrorCode::LicenseFormatInvalid.
     *
     * Success applies the token immediately after local format validation; it does not mean
     * the backend has accepted it. If the backend rejects it (for example, expired or revoked),
     * the SDK retries with backoff without restoring the old token. Analysis calls may be
     * rejected if no accepted token arrives in time. Supplying a known-good token during that
     * window recovers the session.
     *
     * @param token New JWT token string.
     * @return ErrorCode::Success on success, or an error code on failure.
     *
     * @note Safe to call concurrently with collector buffering. Do not call concurrently with
     *       analyze_buffered on the same analyzer.
     * @warning Not real-time safe; locks a mutex and allocates memory.
     */
    ErrorCode update_bearer_token(const std::string& token) const
    {
        ::AicErrorCode rc = aic_analyzer_update_bearer_token(analyzer_, token.c_str());
        return static_cast<ErrorCode>(static_cast<int>(rc));
    }

  private:
    // Friend declaration: allows AnalyzerPair to construct Analyzer instances from raw handles
    friend struct AnalyzerPair;

    // Constructor: creates an empty analyzer wrapper for internal use when creation fails
    Analyzer() : analyzer_(nullptr) {}
    // Constructor: wraps an existing SDK analyzer handle; this instance becomes responsible for
    // destroying it
    explicit Analyzer(::AicAnalyzer* analyzer) : analyzer_(analyzer) {}
};

// ---------------------------
// Collector / Analyzer pair
// ---------------------------

/**
 * A Collector and its paired Analyzer, created together for non-real-time audio analysis.
 *
 * Create one with AnalyzerPair::create, then move the members out as needed: the `collector`
 * belongs in the audio thread and the `analyzer` runs elsewhere. The two are independent and
 * may be destroyed in any order.
 */
struct AnalyzerPair
{
    Collector collector;
    Analyzer  analyzer;

    /**
     * Creates a Collector and Analyzer pair for the given analysis model.
     *
     * @param model Analysis model instance (e.g. Tyto).
     * @param license_key SDK license key. Accepts both regular license keys and JWT tokens.
     * @return Result containing the AnalyzerPair and an ErrorCode. Returns
     *         ErrorCode::ModelTypeUnsupported if the model is not an analysis model.
     *
     * License errors include ErrorCode::LicenseFormatInvalid,
     * ErrorCode::LicenseVersionUnsupported and ErrorCode::LicenseExpired.
     *
     * @note Reusing a Model creates independent pairs. The Analyzer shares the model data;
     *       the Collector holds no reference to the Model. The Model handle may be destroyed
     *       first, but its backing buffer/file must outlive the pair and remain unchanged.
     * @warning Allocates memory. Avoid calling from real-time audio threads.
     */
    static Result<AnalyzerPair> create(const Model& model, const std::string& license_key);
};

// ---------------------------
// SDK info helpers
// ---------------------------

/**
 * Returns the version of the SDK.
 *
 * @return SDK version string (e.g., "1.2.3").
 *
 * @note Thread-safe. Returns an owned copy of the C SDK version string.
 * @warning May allocate memory; not guaranteed real-time safe.
 */
inline std::string get_sdk_version()
{
    const char* v = ::aic_get_sdk_version();
    return v ? std::string(v) : std::string();
}

/**
 * Returns the model version compatible with the SDK.
 *
 * @return Model version compatible with this SDK build.
 *
 * @note Thread-safe and real-time safe.
 */
inline uint32_t get_compatible_model_version()
{
    return ::aic_get_compatible_model_version();
}

} // namespace aic
