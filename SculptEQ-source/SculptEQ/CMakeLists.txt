cmake_minimum_required(VERSION 3.22)
project(SculptEQ VERSION 1.0.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# JUCE: use ./JUCE if you have cloned it next to this file, otherwise fetch it.
if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/JUCE/CMakeLists.txt")
    add_subdirectory(JUCE)
else()
    include(FetchContent)
    FetchContent_Declare(juce
        GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
        GIT_TAG 8.0.8
        GIT_SHALLOW ON)
    FetchContent_MakeAvailable(juce)
endif()

set(SCULPT_FORMATS VST3 Standalone)
if(APPLE)
    list(APPEND SCULPT_FORMATS AU)
endif()

juce_add_plugin(SculptEQ
    COMPANY_NAME "Sculpt Audio"
    PLUGIN_MANUFACTURER_CODE Scpt
    PLUGIN_CODE Sceq
    FORMATS ${SCULPT_FORMATS}
    PRODUCT_NAME "SculptEQ"
    DESCRIPTION "Linear-phase spline equalizer"
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT FALSE
    NEEDS_MIDI_OUTPUT FALSE
    VST3_CATEGORIES Fx EQ
    COPY_PLUGIN_AFTER_BUILD FALSE)

target_sources(SculptEQ PRIVATE
    Source/PluginProcessor.cpp
    Source/PluginEditor.cpp
    Source/UI/CurveGraph.cpp)

target_include_directories(SculptEQ PRIVATE Source)

target_compile_definitions(SculptEQ PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_DISPLAY_SPLASH_SCREEN=0
    JUCE_REPORT_APP_USAGE=0)

target_link_libraries(SculptEQ
    PRIVATE
        juce::juce_audio_utils
        juce::juce_dsp
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags)
