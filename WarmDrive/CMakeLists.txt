cmake_minimum_required(VERSION 3.22)
project(WarmDrive VERSION 1.0.0 LANGUAGES C CXX)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded")

include(FetchContent)
FetchContent_Declare(JUCE
    GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
    GIT_TAG 8.0.4)
FetchContent_MakeAvailable(JUCE)

juce_add_plugin(WarmDrive
    PRODUCT_NAME "Warm Drive"
    COMPANY_NAME "MyAudio"
    PLUGIN_MANUFACTURER_CODE Myau
    PLUGIN_CODE Wdrv
    FORMATS VST3 Standalone)

target_sources(WarmDrive PRIVATE Plugin.cpp)
target_compile_definitions(WarmDrive PUBLIC
    JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_VST3_CAN_REPLACE_VST2=0)
target_link_libraries(WarmDrive
    PRIVATE juce::juce_audio_utils
    PUBLIC juce::juce_recommended_config_flags)
