#pragma once

/**
 * Experimental APIs of the ai-coustics SDK.
 *
 * Everything in this header lives in the aic::experimental namespace and wraps the C SDK's
 * aic_experimental.h. These APIs may change or be removed.
 */

#include "aic.hpp"
#include "aic_experimental.h"

#include <cassert>
#include <cstddef>
#include <cstdint>
#include <string>

namespace aic
{
namespace experimental
{

/**
 * Completion callback used by the batch enhancer APIs.
 *
 * The callback receives the `user_data` pointer that was passed together with it.
 *
 * Requirements, as for the C SDK:
 * - It must return normally. Exceptions must not escape the callback.
 * - It must be safe to call from any thread, including audio threads, so it should be short and
 *   must not block.
 * - It must not call any SDK functions.
 * - Any data accessed through `user_data` must remain valid until the callback finishes. Access
 *   from other threads must be synchronized as needed.
 */
typedef void (*Callback)(void* user_data);

/**
 * Configurable parameters for handover detection.
 */
enum class HandoverDetectorParameter : int
{
    /**
     * Controls the probability threshold for handover detection.
     *
     * A handover detector model predicts a probability of a handover event for each audio frame.
     *
     * The handover detector compares the model's prediction to this threshold to determine
     * whether a handover event has happened. The threshold has to be crossed for a minimum
     * duration given by the model in order for the detector to report a handover event.
     *
     * **Range:** 0.0 to 1.0.
     *
     * **Default:** model-specific
     */
    Threshold = AIC_HANDOVER_DETECTOR_PARAMETER_THRESHOLD,
};

// ---------------------------
// Batch enhancer stream context wrapper
// ---------------------------

/**
 * Move-only control handle for a BatchEnhancerStream.
 *
 * All contexts created from one stream share its parameters. Control and query methods are
 * thread-safe and real-time safe. A context may outlive its stream.
 */
class BatchEnhancerStreamContext
{
  private:
    ::AicBatchEnhancerStreamContext* context_;

  public:
    /**
     * Releases this context handle without destroying the backing stream.
     *
     * @note Real-time safe, unless the stream was already destroyed: then releasing the last
     *       context frees memory.
     * @warning Do not use this handle concurrently with destruction or move assignment.
     *          Calls using other context handles may continue.
     */
    ~BatchEnhancerStreamContext()
    {
        if (context_)
        {
            aic_batch_enhancer_stream_context_destroy(context_);
        }
    }

    // Move constructor: transfers ownership of the stream context handle
    BatchEnhancerStreamContext(BatchEnhancerStreamContext&& other) noexcept
        : context_(other.context_)
    {
        other.context_ = nullptr;
    }

    // Move assignment: replaces the currently owned handle with the source handle and clears the
    // source
    BatchEnhancerStreamContext& operator=(BatchEnhancerStreamContext&& other) noexcept
    {
        if (this != &other)
        {
            if (context_)
            {
                aic_batch_enhancer_stream_context_destroy(context_);
            }
            context_       = other.context_;
            other.context_ = nullptr;
        }
        return *this;
    }

    // Deleted copy constructor: copying is disabled because this wrapper has unique ownership of
    // the handle
    BatchEnhancerStreamContext(const BatchEnhancerStreamContext&) = delete;

    // Deleted copy assignment: copying is disabled for the same reason as the copy constructor
    BatchEnhancerStreamContext& operator=(const BatchEnhancerStreamContext&) = delete;

    /**
     * Requests a reset of internal processing state and buffers before the next submission.
     *
     * The reset applies at the next submission, after the submitted block, if any, has been
     * received.
     *
     * Reset does not cancel a submitted block. Receive or await its result and discard it when
     * interrupting or seeking the stream. Discard queued output before resuming.
     *
     * For a clean stream boundary, stop submitting audio, wait for in-flight processing to
     * finish, reset, discard any queued output, and then resume processing. The stream stays
     * initialized and retains its configured settings.
     *
     * @return ErrorCode::Success if the reset was requested, or an error code on failure.
     *
     * @note Thread-safe and real-time safe.
     */
    ErrorCode reset() const
    {
        ::AicErrorCode rc = aic_batch_enhancer_stream_context_reset(context_);
        return static_cast<ErrorCode>(static_cast<int>(rc));
    }

    /**
     * Modifies an enhancement parameter of the stream.
     *
     * All parameters can be changed during audio processing. The change applies from the next
     * submission on. Already submitted blocks use the previous value.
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
        ::AicErrorCode rc = aic_batch_enhancer_stream_context_set_parameter(
            context_, static_cast<::AicEnhancerParameter>(static_cast<int>(parameter)), value);
        return static_cast<ErrorCode>(static_cast<int>(rc));
    }

    /**
     * Retrieves the current value of a parameter of the stream.
     *
     * @param parameter Parameter to query.
     * @return Current parameter value.
     *
     * @note Thread-safe and real-time safe.
     */
    float get_parameter(EnhancerParameter parameter) const
    {
        float          value = 0.0f;
        ::AicErrorCode rc    = aic_batch_enhancer_stream_context_get_parameter(
            context_, static_cast<::AicEnhancerParameter>(static_cast<int>(parameter)), &value);
        assert(rc == AIC_ERROR_CODE_SUCCESS);
        (void) rc;
        return value;
    }

    /**
     * Returns the delay applied to the audio in samples for the current audio configuration.
     *
     * This value includes algorithmic processing delay and internal audio buffering. The audio
     * received by BatchEnhancerStream::receive is this many samples behind its input. It does not
     * include execution time or time spent waiting for the application to call
     * BatchEnhancer::run or BatchEnhancerStream::receive.
     *
     * @return Audio delay in samples.
     *
     * @note Before initialization, returns the base processing delay using the stream's optimal
     *       block size at its native sample rate. After initialization, returns the delay for
     *       the configured sample rate and block size.
     * @note After initialization, the delay value is expressed in samples at the configured
     *       sample rate. To convert to milliseconds: delay_ms = (delay_samples * 1000) /
     *       sample_rate.
     * @note Using a block size different from the model's optimal value increases delay.
     * @note Thread-safe and real-time safe.
     */
    size_t get_audio_delay() const
    {
        size_t         delay = 0;
        ::AicErrorCode rc    = aic_batch_enhancer_stream_context_get_audio_delay(context_, &delay);
        assert(rc == AIC_ERROR_CODE_SUCCESS);
        (void) rc;
        return delay;
    }

  private:
    // Friend declaration: allows BatchEnhancerStream to construct contexts from raw handles
    friend class BatchEnhancerStream;

    // Constructor: creates an empty context wrapper for internal use when creation fails
    BatchEnhancerStreamContext() : context_(nullptr) {}
    // Constructor: wraps an existing SDK stream context handle; this instance becomes responsible
    // for destroying it
    explicit BatchEnhancerStreamContext(::AicBatchEnhancerStreamContext* context)
        : context_(context)
    {
    }
};

// ---------------------------
// Batch enhancer stream wrapper
// ---------------------------

/**
 * One audio stream of a BatchEnhancer, used to submit and receive blocks of audio.
 *
 * Create a stream with BatchEnhancer::create_stream and configure it with initialize. Each
 * stream has its own audio configuration and parameters. Submit one mono block at a time with
 * submit; once BatchEnhancer::run has processed it, collect the enhanced block with receive. The
 * next block can only be submitted after the previous one has been received.
 *
 * A stream counts toward the enhancer's `max_streams` until it is destroyed. Streams may be
 * destroyed before or after their enhancer. Once the enhancer has been destroyed or its session
 * terminated, submissions are rejected with ErrorCode::ProcessingNotAllowed.
 */
class BatchEnhancerStream
{
  private:
    ::AicBatchEnhancerStream* stream_;

  public:
    /**
     * Releases the owned stream handle.
     *
     * If a block was submitted but not yet received, it is discarded and its completion callback
     * is called here, or on the thread running BatchEnhancer::run if it is already processing
     * the block.
     *
     * @warning Not real-time safe. Do not use this object from another thread during destruction
     *          or move assignment.
     */
    ~BatchEnhancerStream()
    {
        if (stream_)
        {
            aic_batch_enhancer_stream_destroy(stream_);
        }
    }

    // Move constructor: the handle from the source stream gets moved into the new stream
    BatchEnhancerStream(BatchEnhancerStream&& other) noexcept : stream_(other.stream_)
    {
        other.stream_ = nullptr;
    }

    // Move assignment: replaces the currently owned handle with the source handle and clears the
    // source
    BatchEnhancerStream& operator=(BatchEnhancerStream&& other) noexcept
    {
        if (this != &other)
        {
            if (stream_)
            {
                aic_batch_enhancer_stream_destroy(stream_);
            }
            stream_       = other.stream_;
            other.stream_ = nullptr;
        }
        return *this;
    }

    // Deleted copy constructor: copying is disabled because this wrapper has unique ownership of
    // the handle
    BatchEnhancerStream(const BatchEnhancerStream&) = delete;

    // Deleted copy assignment: copying is disabled for the same reason as the copy constructor
    BatchEnhancerStream& operator=(const BatchEnhancerStream&) = delete;

    /**
     * Configures the stream for a specific audio format.
     *
     * This function must be called before submitting any audio. For the lowest delay use the
     * sample rate and block size returned by Model::get_optimal_sample_rate and
     * Model::get_optimal_block_size.
     *
     * If a block was submitted but not yet received, it is discarded and its completion callback
     * is called either here or on the thread running BatchEnhancer::run if it is already
     * processing the block.
     *
     * If initialization fails, the stream is left uninitialized. A successful initialization must
     * be completed before submitting another block. Successful reinitialization clears buffered
     * audio and processing history. The configured stream parameters are retained.
     *
     * @param sample_rate Audio sample rate in Hz (8000 - 192000).
     * @param block_size Number of samples per submitted block (the maximum, if
     *                   variable_block_size is true).
     * @param variable_block_size If true, permits shorter blocks at the cost of added delay;
     *                            blocks larger than block_size are always rejected.
     * @return ErrorCode::Success if configuration is accepted, or
     *         ErrorCode::AudioConfigUnsupported if the configuration is unsupported, including
     *         blocks longer than BatchEnhancer::get_max_audio_duration_ms_per_stream.
     *
     * @warning Allocates memory; not real-time safe. Do not use the stream object from another
     *          thread during initialization. Its context APIs may be called concurrently.
     */
    ErrorCode initialize(uint32_t sample_rate, size_t block_size, bool variable_block_size)
    {
        ::AicErrorCode rc = aic_batch_enhancer_stream_initialize(stream_, sample_rate, block_size,
                                                                 variable_block_size);
        return static_cast<ErrorCode>(static_cast<int>(rc));
    }

    /**
     * Submits one mono audio block for later batch processing.
     *
     * The block is copied and queued for BatchEnhancer::run, so the buffer can be reused as soon
     * as this function returns. It does not wait for processing to complete. Once processing is
     * complete, collect the result with receive. No further block can be submitted until the
     * previous one has been received or discarded.
     *
     * If this returns ErrorCode::Success, `callback` is called exactly once for the block:
     * - once BatchEnhancer::run has processed it,
     * - on termination or destruction of the batch enhancer,
     * - on model failure (this is a bug, consider reporting it to the ai-coustics team),
     * - when the block is discarded by initialize or by destroying the stream.
     *
     * It is usually called on the thread running BatchEnhancer::run, but can be called on any
     * thread, including inside this call, for example when the block is smaller than the
     * model's required input size and is ready immediately. Set up any data the callback needs
     * before submitting. If this returns an error, the block is not submitted and `callback` is
     * neither retained nor called.
     *
     * @param audio Non-null pointer to a mono audio block of audio_len samples.
     * @param audio_len Number of samples in the block. Must match the block size from
     *                  initialization, or be less than or equal to it if variable_block_size
     *                  was enabled.
     * @param callback Non-null completion callback. See Callback for its requirements.
     * @param user_data Passed to `callback`. May be nullptr.
     * @return ErrorCode::Success if the block was submitted; ErrorCode::NotInitialized if
     *         initialize was not called, ErrorCode::InvalidOperation if the previous block has not
     *         been received yet, ErrorCode::AudioConfigMismatch for a block size mismatch,
     *         ErrorCode::ProcessingNotAllowed if the enhancer was terminated or destroyed, or
     *         ErrorCode::NullPointer for a null audio pointer or callback.
     *
     * @warning Real-time safe, but do not use the stream object from another thread during this
     *          call. Its context APIs may be called concurrently.
     */
    ErrorCode submit(const float* audio, size_t audio_len, Callback callback, void* user_data)
    {
        ::AicErrorCode rc =
            aic_batch_enhancer_stream_submit(stream_, audio, audio_len, callback, user_data);
        return static_cast<ErrorCode>(static_cast<int>(rc));
    }

    /**
     * Writes the processed, previously submitted block to `audio`.
     *
     * ErrorCode::NotReady means that the block is still being processed. The buffer is left
     * unchanged and the call should be retried later, for example after the block's completion
     * callback has been called.
     *
     * If processing was not allowed, the enhancer was terminated before processing the block, or
     * the model failed, the block is received as the delayed dry signal and
     * ErrorCode::ProcessingNotAllowed or ErrorCode::InternalError is returned. Do not retry
     * receiving that block after either of these results. Once a block is received, the next one
     * can be submitted.
     *
     * Other errors leave the buffer unchanged and preserve any submitted block.
     *
     * @param audio Non-null pointer to a buffer of audio_len samples that receives the block.
     * @param audio_len Number of samples. Must equal the length of the submitted block.
     * @return ErrorCode::Success if the processed block was received; ErrorCode::NotReady if it
     *         is not ready yet, ErrorCode::InvalidOperation if no submitted block is awaiting
     *         receipt, ErrorCode::AudioConfigMismatch if audio_len differs from the submitted
     *         block, or ErrorCode::ProcessingNotAllowed / ErrorCode::InternalError as described
     *         above.
     *
     * @warning Real-time safe, but do not use the stream object from another thread during this
     *          call. Its context APIs may be called concurrently.
     */
    ErrorCode receive(float* audio, size_t audio_len)
    {
        ::AicErrorCode rc = aic_batch_enhancer_stream_receive(stream_, audio, audio_len);
        return static_cast<ErrorCode>(static_cast<int>(rc));
    }

    /**
     * Creates a stream context handle for thread-safe control APIs.
     *
     * The returned context can be used to reset the stream, adjust parameters, and query the
     * audio delay from any thread.
     *
     * @return Result containing the BatchEnhancerStreamContext and an ErrorCode.
     *
     * @note Real-time safe. Do not call this while submit or another method that is not
     *       thread-safe uses the stream. Existing contexts may be used concurrently.
     */
    Result<BatchEnhancerStreamContext> create_context() const;

  private:
    // Friend declaration: allows BatchEnhancer to construct streams from raw handles
    friend class BatchEnhancer;

    // Constructor: creates an empty stream wrapper for internal use when creation fails
    BatchEnhancerStream() : stream_(nullptr) {}
    // Constructor: wraps an existing SDK stream handle; this instance becomes responsible for
    // destroying it
    explicit BatchEnhancerStream(::AicBatchEnhancerStream* stream) : stream_(stream) {}
};

// ---------------------------
// Batch enhancer wrapper
// ---------------------------

/**
 * Enhances audio from multiple streams by batching it through a shared enhancement model.
 *
 * The enhancer aggregates the audio submitted by its streams (see BatchEnhancerStream), builds
 * a batch from it, and runs it through the model in BatchEnhancer::run. This is more efficient
 * than running an Enhancer for each stream separately. The compute scales with the size of the
 * batch, and an empty batch does not run the model at all.
 *
 * The application decides when to call run. Running more often with smaller batches reduces
 * latency, running less often with larger batches increases throughput.
 * register_all_submitted_callback signals when every active stream has audio queued.
 */
class BatchEnhancer
{
  private:
    ::AicBatchEnhancer* enhancer_;

  public:
    /**
     * Releases the owned batch enhancer handle.
     *
     * Streams created from this enhancer must be destroyed separately. They are no longer allowed
     * to process audio: further submissions are rejected, and blocks still queued are completed
     * with ErrorCode::ProcessingNotAllowed and can be received as delayed dry audio. Any
     * registered all-submitted callback is also called.
     *
     * @warning Not real-time safe; deallocates memory and may wait for telemetry shutdown. No
     *          other call may use the enhancer concurrently, including run, or afterwards.
     */
    ~BatchEnhancer()
    {
        if (enhancer_)
        {
            aic_batch_enhancer_destroy(enhancer_);
        }
    }

    // Move constructor: the handle from the source enhancer gets moved into the new enhancer
    BatchEnhancer(BatchEnhancer&& other) noexcept : enhancer_(other.enhancer_)
    {
        other.enhancer_ = nullptr;
    }

    // Move assignment: replaces the currently owned handle with the source handle and clears the
    // source
    BatchEnhancer& operator=(BatchEnhancer&& other) noexcept
    {
        if (this != &other)
        {
            if (enhancer_)
            {
                aic_batch_enhancer_destroy(enhancer_);
            }
            enhancer_       = other.enhancer_;
            other.enhancer_ = nullptr;
        }
        return *this;
    }

    // Deleted copy constructor: copying is disabled because this wrapper has unique ownership of
    // the handle
    BatchEnhancer(const BatchEnhancer&) = delete;

    // Deleted copy assignment: copying is disabled for the same reason as the copy constructor
    BatchEnhancer& operator=(const BatchEnhancer&) = delete;

    /**
     * Creates a batch enhancer that runs the model single-threaded on the CPU.
     *
     * Multiple batch enhancers can be created to batch process audio on different threads or
     * cores, or to switch between different enhancement models at runtime. The enhancer splits
     * the batch into smaller batches of blocks with the same size, so keeping the block size
     * similar across streams is more efficient.
     *
     * The enhancer pre-allocates enough memory for `max_streams` streams submitting blocks of up
     * to `max_audio_duration_ms_per_stream` each. The duration is rounded up to whole model hops;
     * get_max_audio_duration_ms_per_stream reports the effective limit.
     *
     * @param model Enhancement or bypass model instance to process.
     * @param max_streams Maximum number of streams that can be batched with this enhancer.
     *                    Must be positive.
     * @param max_audio_duration_ms_per_stream Maximum length of a stream's audio block in
     *                                         milliseconds. Must be positive and finite.
     * @param license_key SDK license key. Accepts both regular license keys and JWT tokens.
     * @param otel_config Currently ignored: the batch enhancer does not report OpenTelemetry
     *                    data yet.
     * @return Result containing the BatchEnhancer and an ErrorCode. Returns
     *         ErrorCode::ParameterOutOfRange for an invalid `max_streams` or
     *         `max_audio_duration_ms_per_stream`, and ErrorCode::ModelTypeUnsupported if the
     *         model is not an enhancement or bypass model.
     *
     * License errors include ErrorCode::LicenseFormatInvalid,
     * ErrorCode::LicenseVersionUnsupported and ErrorCode::LicenseExpired.
     *
     * @note Reusing a Model creates independent instances sharing its underlying data.
     *       The Model handle may be destroyed first, but its backing buffer/file must remain
     *       valid and unchanged for the lifetime of the BatchEnhancer and its streams.
     * @warning Allocates memory. Avoid calling from real-time audio threads.
     */
    static Result<BatchEnhancer> create_cpu(const Model& model, size_t max_streams,
                                            float              max_audio_duration_ms_per_stream,
                                            const std::string& license_key,
                                            const OtelConfig*  otel_config = nullptr);

    /**
     * Creates a batch enhancer that runs the model using CUDA kernels on an NVIDIA GPU.
     *
     * CUDA is available in the glibc Linux packages of the SDK only. Elsewhere this returns
     * ErrorCode::BackendUnsupported. The CUDA driver, cuBLAS and cuDNN are loaded by name at
     * runtime, so they must be on the library search path or already loaded into the process.
     * CUDA 13.0 or newer (driver R580+) is required. Device memory is allocated and initialized
     * in this call.
     *
     * The enhancer uses the GPU with CUDA ordinal 0. Device selection can be controlled with the
     * `CUDA_VISIBLE_DEVICES` and `CUDA_DEVICE_ORDER` environment variables, set before the
     * process is launched.
     *
     * The enhancer builds a single batch by padding shorter blocks with silence to match the
     * longest block, so keeping the block size similar across streams avoids wasting compute and
     * memory bandwidth. Otherwise, the parameters behave as for create_cpu.
     *
     * @param model Enhancement or bypass model instance to process.
     * @param max_streams Maximum number of streams that can be batched with this enhancer.
     *                    Must be positive.
     * @param max_audio_duration_ms_per_stream Maximum length of a stream's audio block in
     *                                         milliseconds. Must be positive and finite.
     * @param license_key SDK license key. Accepts both regular license keys and JWT tokens.
     * @param otel_config Currently ignored: the batch enhancer does not report OpenTelemetry
     *                    data yet.
     * @return Result containing the BatchEnhancer and an ErrorCode. In addition to the errors of
     *         create_cpu, returns ErrorCode::BackendUnsupported if this build of the SDK has no
     *         CUDA support, ErrorCode::DeviceUnavailable if no usable GPU, driver, cuBLAS or
     *         cuDNN could be found, and ErrorCode::DeviceOutOfMemory if there is not enough GPU
     *         memory. Reduce the number of streams or the maximum audio duration in that case.
     *
     * @note Reusing a Model creates independent instances sharing its underlying data.
     *       The Model handle may be destroyed first, but its backing buffer/file must remain
     *       valid and unchanged for the lifetime of the BatchEnhancer and its streams.
     * @warning Allocates memory. Avoid calling from real-time audio threads.
     */
    static Result<BatchEnhancer> create_cuda(const Model& model, size_t max_streams,
                                             float              max_audio_duration_ms_per_stream,
                                             const std::string& license_key,
                                             const OtelConfig*  otel_config = nullptr);

    /**
     * Runs the model on the audio all streams have submitted so far, and makes the results
     * available to them. Returns immediately if no stream has submitted audio.
     *
     * The application can call this at a cadence of its choice, also with incomplete batches.
     * This is a trade-off between latency and throughput. Do not call it from a callback
     * registered with register_all_submitted_callback.
     *
     * @return ErrorCode::Success if all selected work was processed,
     *         ErrorCode::DeviceOutOfMemory if the GPU ran out of memory, or
     *         ErrorCode::InternalError if the model failed in this or an earlier call.
     *
     * @warning Not meant to be called from audio threads; use a dedicated processing thread.
     *          Not real-time safe on CUDA, where it performs system calls and may allocate.
     *          Calls to run must not overlap. Other thread-safe methods may be called
     *          concurrently.
     */
    ErrorCode run()
    {
        ::AicErrorCode rc = aic_batch_enhancer_run(enhancer_);
        return static_cast<ErrorCode>(static_cast<int>(rc));
    }

    /**
     * Returns the maximum duration of an audio block that a stream of this enhancer can submit.
     *
     * This may be greater than the `max_audio_duration_ms_per_stream` passed at creation,
     * because the requested duration is rounded up to whole model hops.
     *
     * @return Maximum block duration in milliseconds.
     *
     * @note Thread-safe and real-time safe.
     */
    float get_max_audio_duration_ms_per_stream() const
    {
        float          duration_ms = 0.0f;
        ::AicErrorCode rc =
            aic_batch_enhancer_get_max_audio_duration_ms_per_stream(enhancer_, &duration_ms);
        assert(rc == AIC_ERROR_CODE_SUCCESS);
        (void) rc;
        return duration_ms;
    }

    /**
     * Replaces the bearer token on a running batch enhancer.
     *
     * Use this when your license key is a JWT and needs to be refreshed before it expires.
     * Audio processing continues uninterrupted and the new token is used for all subsequent
     * authentication.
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
     * @note Thread-safe. Safe to call concurrently with run.
     * @warning Not real-time safe.
     */
    ErrorCode update_bearer_token(const std::string& token) const
    {
        ::AicErrorCode rc = aic_batch_enhancer_update_bearer_token(enhancer_, token.c_str());
        return static_cast<ErrorCode>(static_cast<int>(rc));
    }

    /**
     * Terminates the telemetry session associated with this batch enhancer.
     *
     * Once the request has been handled, the enhancer is no longer allowed to process audio and
     * submissions by its streams are rejected. Queued blocks are completed with
     * ErrorCode::ProcessingNotAllowed and can be received as delayed dry audio. Their completion
     * callbacks are called here, or for blocks already being processed, on the thread running
     * run when that work finishes. A submission overlapping termination may call its callback on
     * the submitting thread. Any registered all-submitted callback is also called.
     *
     * An in-flight run discards its results if it observes termination before making them
     * available. Otherwise, its results can still become available. Results already available
     * before termination remain available. This function does not wait for an in-flight run.
     *
     * A telemetry session is stopped automatically when the BatchEnhancer is destroyed. Use this
     * function in lifecycle management events where destruction may be delayed, for example when
     * this SDK is wrapped by a language with automatic memory management.
     *
     * Blocks until the telemetry session is terminated unless another session is still alive.
     * In that case, returns early and termination happens asynchronously. The wait depends on
     * all active SDK telemetry sessions, including those of other object types.
     *
     * Processing cannot be restarted. Create a new BatchEnhancer to process audio again.
     *
     * @return ErrorCode::Success if termination was requested successfully, or an error code on
     *         failure.
     *
     * @note Thread-safe.
     * @warning Not real-time safe; may block until the session is terminated.
     */
    ErrorCode terminate_session()
    {
        ::AicErrorCode rc = aic_batch_enhancer_terminate_session(enhancer_);
        return static_cast<ErrorCode>(static_cast<int>(rc));
    }

    /**
     * Registers a callback that is called once every active (initialized) stream has audio
     * queued. This is a hint that the application can call run.
     *
     * If this returns ErrorCode::Success, `callback` is called exactly once:
     * - in this call, if all active streams already have work queued,
     * - in the BatchEnhancerStream::submit call that completes the set, on its thread,
     * - when queued work becomes complete because a stream left the active set by being
     *   destroyed or reinitialized, on that call's thread,
     * - when the next registration replaces it, on that call's thread,
     * - on termination or destruction of the enhancer,
     * - when the model fails (this is a bug, consider reporting it to the ai-coustics team).
     *
     * The last three do not mean that every active stream has work queued. Otherwise, it is not
     * called. Once called, the callback is consumed: register a new one to be notified of the
     * next set.
     *
     * An initialized stream that stops submitting, such as a paused one, stops the callback from
     * being called until it submits again. Streams that pause for long should be destroyed.
     *
     * The callback may run before this call returns, so set up any data it needs before
     * registering. It may be called from an audio thread, so it should be short and must not
     * block.
     *
     * @param callback Non-null callback. See Callback for its requirements. It must not call
     *                 run.
     * @param user_data Passed to `callback`. May be nullptr.
     * @return ErrorCode::Success if `callback` is registered or was already called,
     *         ErrorCode::ProcessingNotAllowed if the enhancer was terminated, or
     *         ErrorCode::NullPointer for a null callback.
     *
     * @note Thread-safe.
     * @warning Not real-time safe; allocates memory.
     */
    ErrorCode register_all_submitted_callback(Callback callback, void* user_data)
    {
        ::AicErrorCode rc =
            aic_batch_enhancer_register_all_submitted_callback(enhancer_, callback, user_data);
        return static_cast<ErrorCode>(static_cast<int>(rc));
    }

    /**
     * Creates a stream for this enhancer, which can be used to submit and receive audio blocks.
     *
     * The stream counts toward the enhancer's `max_streams` until it is destroyed.
     *
     * @return Result containing the BatchEnhancerStream and an ErrorCode. Returns
     *         ErrorCode::TooManyStreams if the enhancer already has `max_streams` streams.
     *
     * @note Thread-safe.
     * @warning Allocates memory. Avoid calling from real-time audio threads.
     */
    Result<BatchEnhancerStream> create_stream() const;

  private:
    // Constructor: creates an empty wrapper for internal use when creation fails
    BatchEnhancer() : enhancer_(nullptr) {}
    // Constructor: wraps an existing SDK batch enhancer handle; this instance becomes responsible
    // for destroying it
    explicit BatchEnhancer(::AicBatchEnhancer* enhancer) : enhancer_(enhancer) {}

    // Shared implementation of create_cpu and create_cuda.
    typedef ::AicErrorCode (*CreateFunction)(::AicBatchEnhancer**, const ::AicModel*, size_t, float,
                                             const char*, const ::AicOtelConfig*);
    static Result<BatchEnhancer> create(CreateFunction create_function, const Model& model,
                                        size_t max_streams, float max_audio_duration_ms_per_stream,
                                        const std::string& license_key,
                                        const OtelConfig*  otel_config);
};

// ---------------------------
// Handover detector context wrapper
// ---------------------------

/**
 * Move-only control handle for a HandoverDetector.
 *
 * All contexts created from one detector share its parameters and predictions. Control and query
 * methods are thread-safe and real-time safe, except update_bearer_token. A context may outlive
 * its detector, but stops receiving new predictions.
 */
class HandoverDetectorContext
{
  private:
    ::AicHandoverDetectorContext* context_;

  public:
    /**
     * Releases this context handle without destroying the backing handover detector.
     *
     * @note Real-time safe, unless the detector was already destroyed: then releasing the last
     *       context frees memory.
     * @warning Do not use this handle concurrently with destruction or move assignment.
     *          Calls using other context handles may continue.
     */
    ~HandoverDetectorContext()
    {
        if (context_)
        {
            aic_handover_detector_context_destroy(context_);
        }
    }

    // Move constructor: transfers ownership of the handover detector context handle
    HandoverDetectorContext(HandoverDetectorContext&& other) noexcept : context_(other.context_)
    {
        other.context_ = nullptr;
    }

    // Move assignment: replaces the currently owned handle with the source handle and clears the
    // source
    HandoverDetectorContext& operator=(HandoverDetectorContext&& other) noexcept
    {
        if (this != &other)
        {
            if (context_)
            {
                aic_handover_detector_context_destroy(context_);
            }
            context_       = other.context_;
            other.context_ = nullptr;
        }
        return *this;
    }

    // Deleted copy constructor: copying is disabled because this wrapper has unique ownership of
    // the handle
    HandoverDetectorContext(const HandoverDetectorContext&) = delete;

    // Deleted copy assignment: copying is disabled for the same reason as the copy constructor
    HandoverDetectorContext& operator=(const HandoverDetectorContext&) = delete;

    /**
     * Clears published predictions immediately and requests a stream, model, and detector reset
     * before the next processing call.
     *
     * Reset does not wait for or cancel an in-flight HandoverDetector::process call. That call
     * may publish pre-reset predictions after reset returns. Ignore those predictions until a
     * subsequent processing call has handled the reset and completed.
     *
     * For a clean stream boundary when interrupting or seeking, stop submitting audio, wait for
     * in-flight processing to finish, reset, and then resume processing. The detector stays
     * initialized and retains its configured settings.
     *
     * @return ErrorCode::Success if the reset was requested, or an error code on failure.
     *
     * @note Thread-safe and real-time safe.
     */
    ErrorCode reset() const
    {
        ::AicErrorCode rc = aic_handover_detector_context_reset(context_);
        return static_cast<ErrorCode>(static_cast<int>(rc));
    }

    /**
     * Reports whether a handover event was detected, and consumes the detection.
     *
     * Returns true if at least one handover event was detected by a successful
     * HandoverDetector::process call since the last read or reset. Multiple detections before a
     * read are combined into one result, without an event count or timestamp.
     *
     * Reading a detection clears it: after reading true, a subsequent read returns false unless
     * a new event has been detected. Concurrent readers compete to consume the same pending
     * detection; it is not broadcast to every reader. Resetting or reinitializing the detector
     * clears pending detections.
     *
     * If the backing detector stops being processed or is destroyed, the context stops receiving
     * new predictions. Any pending detection remains available until read or reset.
     *
     * The processing delay is reported by get_prediction_delay. The model's minimum detection
     * duration adds a further wait before detection.
     *
     * @return True if a handover detection was pending, false otherwise.
     *
     * @note Thread-safe and real-time safe.
     */
    bool is_handover_detected() const
    {
        bool           value = false;
        ::AicErrorCode rc    = aic_handover_detector_context_is_handover_detected(context_, &value);
        assert(rc == AIC_ERROR_CODE_SUCCESS);
        (void) rc;
        return value;
    }

    /**
     * Returns the last completed model frame's raw handover probability.
     *
     * In contrast to is_handover_detected, this value is the model's direct prediction, without
     * thresholding or duration checks. It is not averaged or clamped. A low value can accompany
     * a true detection result if an earlier frame detected a handover.
     *
     * The prediction is initially 0.0 and is updated as audio is processed through
     * HandoverDetector::process. Calls completing no model frames leave it unchanged. Resetting or
     * reinitializing the detector clears it. If the backing detector stops being processed or is
     * destroyed, the last prediction remains available until reset.
     *
     * The processing delay is reported by get_prediction_delay. The minimum detection duration
     * does not affect the raw probability.
     *
     * @return Raw handover probability.
     *
     * @note Thread-safe and real-time safe.
     */
    float get_raw_handover_probability() const
    {
        float          value = 0.0f;
        ::AicErrorCode rc =
            aic_handover_detector_context_get_raw_handover_probability(context_, &value);
        assert(rc == AIC_ERROR_CODE_SUCCESS);
        (void) rc;
        return value;
    }

    /**
     * Returns the handover prediction delay in samples for the current audio configuration.
     *
     * This includes input reblocking, STFT, and model lookahead. The model's minimum detection
     * duration additionally affects decision timing and is not included in this value.
     *
     * This delay is **not** applied to the audio: HandoverDetector::process leaves its input
     * buffer untouched. The value only describes how far behind its input the published
     * prediction is.
     *
     * @return Prediction delay in samples.
     *
     * @note Before initialization, returns the base processing delay using the model's optimal
     *       block size at its native sample rate. After initialization, returns the prediction
     *       delay at the initialized sample rate, including input buffering latency for the
     *       configured block size.
     * @note After initialization, the delay value is expressed in samples at the configured
     *       sample rate. To convert to milliseconds: delay_ms = (delay_samples * 1000) /
     *       sample_rate.
     * @note Using a block size different from the model's optimal value, or enabling variable
     *       block sizes, can add input-buffering latency before a new prediction is published.
     * @note Thread-safe and real-time safe.
     */
    size_t get_prediction_delay() const
    {
        size_t         delay = 0;
        ::AicErrorCode rc    = aic_handover_detector_context_get_prediction_delay(context_, &delay);
        assert(rc == AIC_ERROR_CODE_SUCCESS);
        (void) rc;
        return delay;
    }

    /**
     * Modifies a handover detector parameter.
     *
     * All parameters can be changed during audio processing.
     *
     * @param parameter Parameter to modify.
     * @param value New parameter value. See HandoverDetectorParameter for ranges.
     * @return ErrorCode::Success on success, or ErrorCode::ParameterOutOfRange for a value
     *         outside the valid range.
     *
     * @note Thread-safe and real-time safe.
     */
    ErrorCode set_parameter(HandoverDetectorParameter parameter, float value) const
    {
        ::AicErrorCode rc = aic_handover_detector_context_set_parameter(
            context_, static_cast<::AicHandoverDetectorParameter>(static_cast<int>(parameter)),
            value);
        return static_cast<ErrorCode>(static_cast<int>(rc));
    }

    /**
     * Retrieves the current value of a parameter.
     *
     * @param parameter Parameter to query.
     * @return Current parameter value.
     *
     * @note Thread-safe and real-time safe.
     */
    float get_parameter(HandoverDetectorParameter parameter) const
    {
        float          value = 0.0f;
        ::AicErrorCode rc    = aic_handover_detector_context_get_parameter(
            context_, static_cast<::AicHandoverDetectorParameter>(static_cast<int>(parameter)),
            &value);
        assert(rc == AIC_ERROR_CODE_SUCCESS);
        (void) rc;
        return value;
    }

    /**
     * Replaces the bearer token on a running handover detector.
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
     * @note Thread-safe. Safe to call concurrently with HandoverDetector::process.
     * @warning Not real-time safe; locks a mutex and allocates memory.
     */
    ErrorCode update_bearer_token(const std::string& token) const
    {
        ::AicErrorCode rc =
            aic_handover_detector_context_update_bearer_token(context_, token.c_str());
        return static_cast<ErrorCode>(static_cast<int>(rc));
    }

  private:
    // Friend declaration: allows HandoverDetector to construct contexts from raw handles
    friend class HandoverDetector;

    // Constructor: creates an empty context wrapper for internal use when creation fails
    HandoverDetectorContext() : context_(nullptr) {}
    // Constructor: wraps an existing SDK handover detector context handle; this instance becomes
    // responsible for destroying it
    explicit HandoverDetectorContext(::AicHandoverDetectorContext* context) : context_(context) {}
};

// ---------------------------
// Handover detector wrapper
// ---------------------------

/**
 * Predicts conversational turn handovers from streaming audio, using a dedicated handover model.
 *
 * Create it from a handover model, initialize it for your audio format, and feed it every mono
 * audio block with process. Read its predictions through a HandoverDetectorContext.
 */
class HandoverDetector
{
  private:
    ::AicHandoverDetector* detector_;

  public:
    /**
     * Releases the owned handover detector handle.
     *
     * @warning Not real-time safe; deallocates memory and may wait for telemetry shutdown. Do not
     *          use this object from another thread during destruction or move assignment.
     */
    ~HandoverDetector()
    {
        if (detector_)
        {
            aic_handover_detector_destroy(detector_);
        }
    }

    // Move constructor: the handle from the source detector gets moved into the new detector
    HandoverDetector(HandoverDetector&& other) noexcept : detector_(other.detector_)
    {
        other.detector_ = nullptr;
    }

    // Move assignment: replaces the currently owned handle with the source handle and clears the
    // source
    HandoverDetector& operator=(HandoverDetector&& other) noexcept
    {
        if (this != &other)
        {
            if (detector_)
            {
                aic_handover_detector_destroy(detector_);
            }
            detector_       = other.detector_;
            other.detector_ = nullptr;
        }
        return *this;
    }

    // Deleted copy constructor: copying is disabled because this wrapper has unique ownership of
    // the handle
    HandoverDetector(const HandoverDetector&) = delete;

    // Deleted copy assignment: copying is disabled for the same reason as the copy constructor
    HandoverDetector& operator=(const HandoverDetector&) = delete;

    /**
     * Creates a new handover detector instance from a handover model.
     *
     * Multiple handover detectors can be created to process different audio streams
     * simultaneously.
     *
     * @param model Handover model instance to process.
     * @param license_key SDK license key. Accepts both regular license keys and JWT tokens.
     * @param otel_config Optional OpenTelemetry configuration. Pass nullptr to use the
     *                    `AIC_SDK_OTEL_ENABLE` environment variable instead.
     * @return Result containing the HandoverDetector and an ErrorCode. Returns
     *         ErrorCode::ModelTypeUnsupported if the model is not a handover model.
     *
     * License errors include ErrorCode::LicenseFormatInvalid,
     * ErrorCode::LicenseVersionUnsupported and ErrorCode::LicenseExpired.
     *
     * @note Reusing a Model creates independent instances sharing its underlying data.
     *       The Model handle may be destroyed first, but its backing buffer/file must remain
     *       valid and unchanged for the lifetime of the HandoverDetector.
     * @warning Allocates memory. Avoid calling from real-time audio threads.
     */
    static Result<HandoverDetector> create(const Model& model, const std::string& license_key,
                                           const OtelConfig* otel_config = nullptr);

    /**
     * Configures the handover detector for a specific audio format.
     *
     * This function must be called before processing any audio. For the most frequent
     * prediction updates use the sample rate and block size returned by
     * Model::get_optimal_sample_rate and Model::get_optimal_block_size.
     *
     * If initialization fails, the detector is left uninitialized. A successful initialization
     * must be completed before processing audio again. Successful reinitialization clears the
     * audio buffers, model state, and published predictions. The configured detection threshold
     * is retained.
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
     * @warning Allocates memory; not real-time safe. Do not use the detector object from
     *          another thread during initialization.
     */
    ErrorCode initialize(uint32_t sample_rate, size_t block_size, bool variable_block_size)
    {
        ::AicErrorCode rc = aic_handover_detector_initialize(detector_, sample_rate, block_size,
                                                             variable_block_size);
        return static_cast<ErrorCode>(static_cast<int>(rc));
    }

    /**
     * Processes the provided mono audio block and updates the handover prediction.
     *
     * The input audio is read-only and is not modified. Read the results through a
     * HandoverDetectorContext.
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
     * @warning Real-time safe, but do not use the detector object from another thread during
     *          this call. Its context APIs may be called concurrently.
     */
    ErrorCode process(const float* audio, size_t audio_len)
    {
        ::AicErrorCode rc = aic_handover_detector_process(detector_, audio, audio_len);
        return static_cast<ErrorCode>(static_cast<int>(rc));
    }

    /**
     * Terminates the telemetry session associated with this handover detector.
     *
     * Once the request has been handled, the detector is no longer allowed to process audio.
     *
     * A telemetry session is stopped automatically when the HandoverDetector is destroyed. Use
     * this function in lifecycle management events where destruction may be delayed, for example
     * when this SDK is wrapped by a language with automatic memory management.
     *
     * Blocks until the telemetry session is terminated unless another session is still alive.
     * In that case, returns early and termination happens asynchronously. The wait depends on
     * all active SDK telemetry sessions, including those of other object types.
     *
     * After termination, processing cannot be restarted. Create a new HandoverDetector to
     * process audio again.
     *
     * @return ErrorCode::Success if termination was requested successfully, or an error code on
     *         failure.
     *
     * @warning Not real-time safe; may block until the session is terminated. Not thread-safe;
     *          ensure no other threads are using the detector while this call is active.
     */
    ErrorCode terminate_session()
    {
        ::AicErrorCode rc = aic_handover_detector_terminate_session(detector_);
        return static_cast<ErrorCode>(static_cast<int>(rc));
    }

    /**
     * Creates a handover detector context handle for thread-safe control APIs.
     *
     * Handover detection works automatically as process processes audio. All contexts created
     * from this detector share its parameters and predictions.
     *
     * **Important:** If the backing detector is destroyed, the context will stop producing new
     * data. It is safe to destroy the detector without destroying the context.
     *
     * @return Result containing the HandoverDetectorContext and an ErrorCode.
     *
     * @note Real-time safe. Do not call this while process or another method that is not
     *       thread-safe uses the detector. Existing contexts may be used concurrently.
     */
    Result<HandoverDetectorContext> create_context() const;

  private:
    // Constructor: creates an empty wrapper for internal use when creation fails
    HandoverDetector() : detector_(nullptr) {}
    // Constructor: wraps an existing SDK handover detector handle; this instance becomes
    // responsible for destroying it
    explicit HandoverDetector(::AicHandoverDetector* detector) : detector_(detector) {}
};

} // namespace experimental
} // namespace aic
