#include "aic.hpp"

#include "internal.hpp"

namespace aic
{

using internal::to_c_otel_config;

Result<Model> Model::create_from_file(const std::string& file_path)
{
    ::AicModel*    raw_model = nullptr;
    ::AicErrorCode rc        = aic_model_create_from_file(&raw_model, file_path.c_str());

    if (rc == AIC_ERROR_CODE_SUCCESS)
    {
        return Result<Model>(Model(raw_model), ErrorCode::Success);
    }

    return Result<Model>(Model(), static_cast<ErrorCode>(static_cast<int>(rc)));
}

Result<Model> Model::create_from_buffer(const uint8_t* buffer, size_t buffer_len)
{
    ::AicModel*    raw_model = nullptr;
    ::AicErrorCode rc        = aic_model_create_from_buffer(&raw_model, buffer, buffer_len);

    if (rc == AIC_ERROR_CODE_SUCCESS)
    {
        return Result<Model>(Model(raw_model), ErrorCode::Success);
    }

    return Result<Model>(Model(), static_cast<ErrorCode>(static_cast<int>(rc)));
}

Result<Enhancer> Enhancer::create(const Model&       model,
                                  const std::string& license_key,
                                  const OtelConfig*  otel_config)
{
    internal::set_sdk_wrapper_id();

    ::AicOtelConfig        c_otel{};
    const ::AicOtelConfig* c_otel_ptr = to_c_otel_config(otel_config, c_otel);

    ::AicEnhancer* raw_enhancer = nullptr;
    ::AicErrorCode rc =
        aic_enhancer_create(&raw_enhancer, model.model_, license_key.c_str(), c_otel_ptr);

    if (rc == AIC_ERROR_CODE_SUCCESS)
    {
        return Result<Enhancer>(Enhancer(raw_enhancer), ErrorCode::Success);
    }

    return Result<Enhancer>(Enhancer(), static_cast<ErrorCode>(static_cast<int>(rc)));
}

Result<EnhancerContext> Enhancer::create_context() const
{
    ::AicEnhancerContext* raw_context = nullptr;
    ::AicErrorCode        rc          = aic_enhancer_context_create(&raw_context, enhancer_);

    if (rc == AIC_ERROR_CODE_SUCCESS)
    {
        return Result<EnhancerContext>(EnhancerContext(raw_context), ErrorCode::Success);
    }

    return Result<EnhancerContext>(EnhancerContext(), static_cast<ErrorCode>(static_cast<int>(rc)));
}

Result<EnergyVadContext> Enhancer::create_energy_vad_context() const
{
    ::AicEnergyVadContext* raw_context = nullptr;
    ::AicErrorCode rc = aic_energy_vad_context_create(&raw_context, enhancer_);

    if (rc == AIC_ERROR_CODE_SUCCESS)
    {
        return Result<EnergyVadContext>(EnergyVadContext(raw_context), ErrorCode::Success);
    }

    return Result<EnergyVadContext>(EnergyVadContext(),
                                    static_cast<ErrorCode>(static_cast<int>(rc)));
}

Result<Vad> Vad::create(const Model& model, const std::string& license_key,
                        const OtelConfig* otel_config)
{
    internal::set_sdk_wrapper_id();

    ::AicOtelConfig        c_otel{};
    const ::AicOtelConfig* c_otel_ptr = to_c_otel_config(otel_config, c_otel);

    ::AicVad*      raw_vad = nullptr;
    ::AicErrorCode rc = aic_vad_create(&raw_vad, model.model_, license_key.c_str(), c_otel_ptr);

    if (rc == AIC_ERROR_CODE_SUCCESS)
    {
        return Result<Vad>(Vad(raw_vad), ErrorCode::Success);
    }

    return Result<Vad>(Vad(), static_cast<ErrorCode>(static_cast<int>(rc)));
}

Result<VadContext> Vad::create_context() const
{
    ::AicVadContext* raw_context = nullptr;
    ::AicErrorCode   rc          = aic_vad_context_create(&raw_context, vad_);

    if (rc == AIC_ERROR_CODE_SUCCESS)
    {
        return Result<VadContext>(VadContext(raw_context), ErrorCode::Success);
    }

    return Result<VadContext>(VadContext(), static_cast<ErrorCode>(static_cast<int>(rc)));
}

Result<AnalyzerPair> AnalyzerPair::create(const Model& model, const std::string& license_key)
{
    internal::set_sdk_wrapper_id();

    ::AicCollector* raw_collector = nullptr;
    ::AicAnalyzer*  raw_analyzer  = nullptr;
    ::AicErrorCode  rc            = aic_analyzer_pair_create(&raw_collector, &raw_analyzer,
                                                             model.model_, license_key.c_str());

    if (rc == AIC_ERROR_CODE_SUCCESS)
    {
        return Result<AnalyzerPair>(AnalyzerPair{Collector(raw_collector), Analyzer(raw_analyzer)},
                                    ErrorCode::Success);
    }

    return Result<AnalyzerPair>(AnalyzerPair{Collector(), Analyzer()},
                                static_cast<ErrorCode>(static_cast<int>(rc)));
}

} // namespace aic
