cmake_minimum_required(VERSION 3.22)
project(ResonanzDeEsser VERSION 1.0.0)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")

include(FetchContent)
FetchContent_Declare(JUCE GIT_REPOSITORY https://github.com/juce-framework/JUCE.git GIT_TAG 8.0.4 GIT_SHALLOW TRUE)
FetchContent_MakeAvailable(JUCE)

juce_add_plugin(ResonanzDeEsser
    COMPANY_NAME "Resonanz Audio"
    PLUGIN_MANUFACTURER_CODE Rsnz
    PLUGIN_CODE RzDs
    FORMATS VST3
    PRODUCT_NAME "Resonanz DeEsser"
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT FALSE
    NEEDS_MIDI_OUTPUT FALSE
    VST3_CATEGORIES "Fx|Dynamics"
    COPY_PLUGIN_AFTER_BUILD FALSE)

juce_generate_juce_header(ResonanzDeEsser)

target_sources(ResonanzDeEsser PRIVATE
    Source/PluginProcessor.cpp
    Source/PluginEditor.cpp)

target_include_directories(ResonanzDeEsser PRIVATE Source)

target_compile_definitions(ResonanzDeEsser PUBLIC
    JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_DISPLAY_SPLASH_SCREEN=0)

target_link_libraries(ResonanzDeEsser PRIVATE
    juce::juce_audio_utils juce::juce_dsp
    PUBLIC juce::juce_recommended_config_flags juce::juce_recommended_lto_flags juce::juce_recommended_warning_flags)

if(MSVC)
  target_compile_options(ResonanzDeEsser PRIVATE /fp:precise /O2)
endif()
