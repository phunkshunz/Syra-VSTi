cmake_minimum_required(VERSION 3.22)

# Fungerar pa gamla Mac-datorer (t.ex. MacBook Pro Late 2013 med Big Sur)
set(CMAKE_OSX_DEPLOYMENT_TARGET "10.13" CACHE STRING "Minsta macOS-version")
if(APPLE)
    set(CMAKE_OSX_ARCHITECTURES "arm64;x86_64" CACHE STRING "Universal Binary")
endif()

project(SYRA VERSION 1.1.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

option(SYRA_TOOLS "Bygg aven WAV-renderarna (syra_render, syra_presets)" OFF)

include(FetchContent)
FetchContent_Declare(
    JUCE
    GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
    GIT_TAG        8.0.4
    GIT_SHALLOW    TRUE
)
FetchContent_MakeAvailable(JUCE)

set(SYRA_FORMATS VST3)
if(APPLE)
    list(APPEND SYRA_FORMATS AU)
endif()
if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
    list(APPEND SYRA_FORMATS LV2)
endif()

juce_add_plugin(Syra
    COMPANY_NAME                "Phunkshunz AUDIO"
    COMPANY_WEBSITE             "https://phunkshunz.github.io/maskinhallen"
    BUNDLE_ID                   "com.phunkshunz.syra"
    PLUGIN_MANUFACTURER_CODE    Phnk
    PLUGIN_CODE                 Syra
    PRODUCT_NAME                "SYRA"
    DESCRIPTION                 "MASKINHALLEN - acid machine (special edition)"
    LV2URI                      "https://phunkshunz.github.io/lv2/Syra"
    FORMATS                     ${SYRA_FORMATS}
    IS_SYNTH                    TRUE
    NEEDS_MIDI_INPUT            TRUE
    NEEDS_MIDI_OUTPUT           FALSE
    IS_MIDI_EFFECT              FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    COPY_PLUGIN_AFTER_BUILD     FALSE
    VST3_CATEGORIES             Instrument Synth
    AU_MAIN_TYPE                kAudioUnitType_MusicDevice
)

target_sources(Syra PRIVATE
    Source/PluginProcessor.cpp
    Source/PluginEditor.cpp
)

target_compile_definitions(Syra PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_DISPLAY_SPLASH_SCREEN=0
)

target_compile_options(Syra PRIVATE
    $<$<CXX_COMPILER_ID:MSVC>:/utf-8>
)

target_link_libraries(Syra
    PRIVATE
        juce::juce_audio_utils
        juce::juce_dsp
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags
)

# Ljudmotorn utan JUCE: WAV-renderare for att lyssna/testa utan DAW
if(SYRA_TOOLS)
    add_executable(syra_render tools/render_demos.cpp)
    add_executable(syra_presets tools/render_presets.cpp)
endif()
