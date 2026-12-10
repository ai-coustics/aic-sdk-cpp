cmake_minimum_required(VERSION 3.14)
project(MyProject LANGUAGES C CXX)

# Export compile commands for vscode, vim, zed etc.
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

# Require C++11 for the example app
set(CMAKE_CXX_STANDARD 11)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# All ai-coustics CMake configuration settings
set(AIC_SDK_ALLOW_DOWNLOAD ON CACHE BOOL "Allow download ai-coustics C SDK")
set(AIC_SDK_USE_STATIC ON CACHE BOOL "Use static linking for AIC SDK")
set(AIC_SDK_ROOT "" CACHE PATH "Path to local ai-coustics C SDK (always skips download if set)")

# Path to local C++ wrapper
set(AIC_SDK_CPP_PATH "../" CACHE PATH "Path to local aic-sdk-cpp directory")

if(AIC_SDK_CPP_PATH AND EXISTS "${AIC_SDK_CPP_PATH}")
    # Use the local C++ wrapper
    add_subdirectory("${AIC_SDK_CPP_PATH}" aic_sdk)
else()
    include(FetchContent)
    # Download the C++ wrapper
    FetchContent_Declare(
        aic_sdk
        GIT_REPOSITORY https://github.com/ai-coustics/aic-sdk-cpp.git
        GIT_TAG        0.27.0
        GIT_SHALLOW    TRUE
    )
    FetchContent_MakeAvailable(aic_sdk)
endif()

# One executable per example. Enhancement, VAD and analysis are separate objects with separate
# models, so each gets its own self-contained example. The batch enhancer and handover detector
# examples use the experimental API.
add_executable(aic-sdk-enhancement enhancement.cpp)
add_executable(aic-sdk-vad vad.cpp)
add_executable(aic-sdk-analyzer analyzer.cpp)
add_executable(aic-sdk-batch-enhancer batch_enhancer.cpp)
add_executable(aic-sdk-handover-detector handover_detector.cpp)

foreach(example aic-sdk-enhancement aic-sdk-vad aic-sdk-analyzer aic-sdk-batch-enhancer
                aic-sdk-handover-detector)
    # Link against the SDK
    target_link_libraries(${example} PRIVATE aic-sdk)

    if(APPLE)
        target_link_libraries(${example} PRIVATE "-framework Security" "-framework CoreFoundation")
    endif()

    if(WIN32)
        target_link_libraries(${example} PRIVATE crypt32)
    endif()
endforeach()
