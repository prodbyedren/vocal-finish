cmake_minimum_required(VERSION 3.22)
project(VocalFinishNative VERSION 0.1.0 LANGUAGES C CXX)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
include(CTest)
add_executable(VocalFinishSmoke smoke.cpp)
add_test(NAME vocal-dsp-smoke COMMAND VocalFinishSmoke)

option(VF_SMOKE_ONLY "Build only the platform-independent DSP smoke test" OFF)
if(VF_SMOKE_ONLY)
    return()
endif()
include(FetchContent)
FetchContent_Declare(JUCE GIT_REPOSITORY https://github.com/juce-framework/JUCE.git GIT_TAG 8.0.11 GIT_SHALLOW TRUE)
FetchContent_MakeAvailable(JUCE)

juce_add_plugin(VocalFinish
    COMPANY_NAME "Edren Audio"
    BUNDLE_ID com.edrenaudio.vocalfinish
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT FALSE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    COPY_PLUGIN_AFTER_BUILD FALSE
    PLUGIN_MANUFACTURER_CODE Edrn
    PLUGIN_CODE VocF
    FORMATS VST3
    PRODUCT_NAME "Vocal Finish"
)
juce_generate_juce_header(VocalFinish)
target_sources(VocalFinish PRIVATE Plugin.cpp VocalDSP.h)
target_compile_definitions(VocalFinish PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_VST3_CAN_REPLACE_VST2=0)
target_link_libraries(VocalFinish PRIVATE juce::juce_audio_utils juce::juce_recommended_config_flags)
