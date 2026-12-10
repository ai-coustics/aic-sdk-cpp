#include "aic_experimental.hpp"

#include "internal.hpp"

namespace aic
{
namespace experimental
{

using internal::to_c_otel_config;
using internal::to_error_code;

Result<BatchEnhancer> BatchEnhancer::create(CreateFunction create_function, const Model& model,
                                            size_t             max_streams,
                                            float              max_audio_duration_ms_per_stream,
                                            const std::string& license_key,
                                            const OtelConfig*  otel_config)
{
    internal::set_sdk_wrapper_id();

    ::AicOtelConfig        c_otel{};
    const ::AicOtelConfig* c_otel_ptr = to_c_otel_config(otel_config, c_otel);

    ::AicBatchEnhancer* raw_enhancer = nullptr;
    ::AicErrorCode      rc =
        create_function(&raw_enhancer, model.model_, max_streams, max_audio_duration_ms_per_stream,
                        license_key.c_str(), c_otel_ptr);

    if (rc == AIC_ERROR_CODE_SUCCESS)
    {
        return Result<BatchEnhancer>(BatchEnhancer(raw_enhancer), ErrorCode::Success);
    }

    return Result<BatchEnhancer>(BatchEnhancer(), to_error_code(rc));
}

Result<BatchEnhancer> BatchEnhancer::create_cpu(const Model& model, size_t max_streams,
                                                float              max_audio_duration_ms_per_stream,
                                                const std::string& license_key,
                                                const OtelConfig*  otel_config)
{
    return create(aic_batch_enhancer_create_cpu, model, max_streams,
                  max_audio_duration_ms_per_stream, license_key, otel_config);
}

Result<BatchEnhancer> BatchEnhancer::create_cuda(const Model& model, size_t max_streams,
                                                 float max_audio_duration_ms_per_stream,
                                                 const std::string& license_key,
                                                 const OtelConfig*  otel_config)
{
    return create(aic_batch_enhancer_create_cuda, model, max_streams,
                  max_audio_duration_ms_per_stream, license_key, otel_config);
}

Result<BatchEnhancerStream> BatchEnhancer::create_stream() const
{
    ::AicBatchEnhancerStream* raw_stream = nullptr;
    ::AicErrorCode            rc         = aic_batch_enhancer_stream_create(&raw_stream, enhancer_);

    if (rc == AIC_ERROR_CODE_SUCCESS)
    {
        return Result<BatchEnhancerStream>(BatchEnhancerStream(raw_stream), ErrorCode::Success);
    }

    return Result<BatchEnhancerStream>(BatchEnhancerStream(), to_error_code(rc));
}

Result<BatchEnhancerStreamContext> BatchEnhancerStream::create_context() const
{
    ::AicBatchEnhancerStreamContext* raw_context = nullptr;
    ::AicErrorCode rc = aic_batch_enhancer_stream_context_create(&raw_context, stream_);

    if (rc == AIC_ERROR_CODE_SUCCESS)
    {
        return Result<BatchEnhancerStreamContext>(BatchEnhancerStreamContext(raw_context),
                                                  ErrorCode::Success);
    }

    return Result<BatchEnhancerStreamContext>(BatchEnhancerStreamContext(), to_error_code(rc));
}

Result<HandoverDetector> HandoverDetector::create(const Model&       model,
                                                  const std::string& license_key,
                                                  const OtelConfig*  otel_config)
{
    internal::set_sdk_wrapper_id();

    ::AicOtelConfig        c_otel{};
    const ::AicOtelConfig* c_otel_ptr = to_c_otel_config(otel_config, c_otel);

    ::AicHandoverDetector* raw_detector = nullptr;
    ::AicErrorCode         rc =
        aic_handover_detector_create(&raw_detector, model.model_, license_key.c_str(), c_otel_ptr);

    if (rc == AIC_ERROR_CODE_SUCCESS)
    {
        return Result<HandoverDetector>(HandoverDetector(raw_detector), ErrorCode::Success);
    }

    return Result<HandoverDetector>(HandoverDetector(), to_error_code(rc));
}

Result<HandoverDetectorContext> HandoverDetector::create_context() const
{
    ::AicHandoverDetectorContext* raw_context = nullptr;
    ::AicErrorCode rc = aic_handover_detector_context_create(&raw_context, detector_);

    if (rc == AIC_ERROR_CODE_SUCCESS)
    {
        return Result<HandoverDetectorContext>(HandoverDetectorContext(raw_context),
                                               ErrorCode::Success);
    }

    return Result<HandoverDetectorContext>(HandoverDetectorContext(), to_error_code(rc));
}

} // namespace experimental
} // namespace aic
