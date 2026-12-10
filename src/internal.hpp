// Helpers shared by the wrapper's source files. Not part of the public API.

#pragma once

#include "aic.hpp"

extern "C" void aic_set_sdk_wrapper_id(uint32_t id);

namespace aic
{
namespace internal
{

// Identifies this wrapper to the SDK. Called before creating any object that reports telemetry.
inline void set_sdk_wrapper_id()
{
    aic_set_sdk_wrapper_id(1);
}

// Converts a C error code to the wrapper's ErrorCode.
inline ErrorCode to_error_code(::AicErrorCode rc)
{
    return static_cast<ErrorCode>(static_cast<int>(rc));
}

// Converts the wrapper's OtelConfig to the C struct. Returns nullptr when no config was provided,
// which lets the SDK fall back to the runtime environment.
inline const ::AicOtelConfig* to_c_otel_config(const OtelConfig* otel_config,
                                               ::AicOtelConfig&  storage)
{
    if (!otel_config)
    {
        return nullptr;
    }

    storage.enable             = otel_config->enable;
    storage.session_id         = otel_config->session_id;
    storage.export_interval_ms = otel_config->export_interval_ms;
    return &storage;
}

} // namespace internal
} // namespace aic
