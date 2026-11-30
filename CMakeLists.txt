cmake_minimum_required(VERSION 3.22)

project(BassSaucener VERSION 0.1.0)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

option(SAUCENER_BUILD_TESTS "Build the standalone DSP tests" OFF)

include(FetchContent)
FetchContent_Declare(
    JUCE
    GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
    GIT_TAG        8.0.6
    GIT_SHALLOW    TRUE)
FetchContent_MakeAvailable(JUCE)

juce_add_plugin(BassSaucener
    COMPANY_NAME "PixelWorks Industries"   # change to your name
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT FALSE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    PLUGIN_MANUFACTURER_CODE Pxwk
    PLUGIN_CODE Bsau
    FORMATS VST3 Standalone
    PRODUCT_NAME "Bass Saucener"
    VST3_CATEGORIES Fx Distortion
    COPY_PLUGIN_AFTER_BUILD FALSE)

target_sources(BassSaucener PRIVATE
    Source/PluginProcessor.cpp
    Source/PluginProcessor.h
    Source/PluginEditor.cpp
    Source/PluginEditor.h
    Source/SaucenerDSP.h)

target_compile_definitions(BassSaucener PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0)

target_link_libraries(BassSaucener
    PRIVATE
        juce::juce_audio_utils
        juce::juce_dsp
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags)

if(SAUCENER_BUILD_TESTS)
    enable_testing()
    add_executable(dsp_tests tests/test_dsp.cpp)
    add_test(NAME dsp_tests COMMAND dsp_tests)
endif()
