cmake_minimum_required(VERSION 3.22)
project(DukuVST VERSION 1.0.0 LANGUAGES C CXX)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>") # no extra runtime install needed

include(FetchContent)
FetchContent_Declare(JUCE GIT_REPOSITORY https://github.com/juce-framework/JUCE.git GIT_TAG 8.0.4 GIT_SHALLOW TRUE)
FetchContent_MakeAvailable(JUCE)

set(ROOT "${CMAKE_CURRENT_SOURCE_DIR}/..")
file(GLOB DUKU_ASSETS "${ROOT}/Sound_Library/*.wav" "${ROOT}/Factory_Presets/*.dukupreset")
juce_add_binary_data(DukuData HEADER_NAME BinaryData.h NAMESPACE DukuData SOURCES ${DUKU_ASSETS})

juce_add_plugin(DukuVST
    PRODUCT_NAME "DUKU VST"
    COMPANY_NAME "DUKU"
    PLUGIN_MANUFACTURER_CODE Duku
    PLUGIN_CODE Dkv1
    FORMATS VST3 Standalone
    IS_SYNTH TRUE
    NEEDS_MIDI_INPUT TRUE
    VST3_CATEGORIES Instrument Synth)

target_sources(DukuVST PRIVATE "${ROOT}/Source_Code/plugin/PluginProcessor.cpp" "${ROOT}/Source_Code/plugin/PluginEditor.cpp")
target_compile_definitions(DukuVST PUBLIC JUCE_VST3_CAN_REPLACE_VST2=0 JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_DISPLAY_SPLASH_SCREEN=0)
target_link_libraries(DukuVST PRIVATE DukuData juce::juce_audio_utils
    PUBLIC juce::juce_recommended_config_flags juce::juce_recommended_warning_flags)
