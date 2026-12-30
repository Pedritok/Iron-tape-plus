cmake_minimum_required(VERSION 3.22)
project(IronTape VERSION 2.0.0)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
include(FetchContent)
FetchContent_Declare(JUCE GIT_REPOSITORY https://github.com/juce-framework/JUCE.git GIT_TAG 8.0.4 GIT_SHALLOW TRUE)
FetchContent_MakeAvailable(JUCE)
juce_add_plugin(IronTape
    COMPANY_NAME "KAIBEATS"
    PLUGIN_MANUFACTURER_CODE Kaib
    PLUGIN_CODE Irt2
    FORMATS VST3
    PRODUCT_NAME "Iron Tape 2"
    COPY_PLUGIN_AFTER_BUILD FALSE)
target_sources(IronTape PRIVATE Source/Plugin.cpp)
target_compile_definitions(IronTape PUBLIC JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_VST3_CAN_REPLACE_VST2=0)
target_link_libraries(IronTape PRIVATE juce::juce_audio_utils juce::juce_dsp
    PUBLIC juce::juce_recommended_config_flags juce::juce_recommended_lto_flags)
