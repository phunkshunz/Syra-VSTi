cmake_minimum_required(VERSION 3.22)

# Fungerar pa gamla Mac-datorer (t.ex. MacBook Pro Late 2013 med Big Sur)
set(CMAKE_OSX_DEPLOYMENT_TARGET "10.13" CACHE STRING "Minsta macOS-version")
if(APPLE)
    set(CMAKE_OSX_ARCHITECTURES "arm64;x86_64" CACHE STRING "Universal Binary")
endif()

project(SYRA VERSION 2.0.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

option(SYRA_TOOLS "Bygg aven WAV-renderarna (syra_render, syra_presets, syra_akta)" OFF)
option(SYRA_CLAP "Bygg aven CLAP (via clap-juce-extensions)" ON)
include(FetchContent)

# JUCE hämtas vid bygget (eller från JUCE_DIR om den finns lokalt)
if(DEFINED JUCE_DIR AND EXISTS "${JUCE_DIR}/CMakeLists.txt")
    add_subdirectory(${JUCE_DIR} juce)
else()
    include(FetchContent)
    FetchContent_Declare(
        JUCE
        GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
        GIT_TAG        8.0.4
        GIT_SHALLOW    TRUE
    )
    FetchContent_MakeAvailable(JUCE)
endif()

set(SYRA_FORMATS VST3)
if(APPLE)
    list(APPEND SYRA_FORMATS AU)
endif()
# SYRA 3: fristående app på Mac och Windows
if(APPLE OR WIN32)
    list(APPEND SYRA_FORMATS Standalone)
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
    NEEDS_MIDI_OUTPUT           TRUE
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

# SYRA 3: CLAP (Bitwig m.fl.). clap-juce-extensions hämtas vid bygget.
if(SYRA_CLAP)
    FetchContent_Declare(
        clap-juce-extensions
        GIT_REPOSITORY https://github.com/free-audio/clap-juce-extensions.git
        GIT_TAG        main
        GIT_SHALLOW    TRUE
    )
    FetchContent_GetProperties(clap-juce-extensions)
    if(NOT clap-juce-extensions_POPULATED)
        FetchContent_Populate(clap-juce-extensions)
        add_subdirectory(${clap-juce-extensions_SOURCE_DIR} ${clap-juce-extensions_BINARY_DIR} EXCLUDE_FROM_ALL)
    endif()
    clap_juce_extensions_plugin(TARGET Syra
        CLAP_ID "com.phunkshunz.syra"
        CLAP_FEATURES instrument synthesizer mono)
    # rattsidor (remote controls) i CLAP
    target_link_libraries(Syra PRIVATE clap_juce_extensions)
    target_compile_definitions(Syra PUBLIC SYRA_HAS_CLAP=1)
endif()

# Ljudmotorn utan JUCE: WAV-renderare for att lyssna/testa utan DAW
if(SYRA_TOOLS)
    add_executable(syra_render tools/render_demos.cpp)
    add_executable(syra_presets tools/render_presets.cpp)
    add_executable(syra_akta tools/render_akta.cpp)
endif()

# Panelbild för utveckling: cmake -B build -DSYRA_SNAPSHOT=ON
option(SYRA_SNAPSHOT "Bygg panelbild-verktyget" OFF)
if(SYRA_SNAPSHOT)
    juce_add_console_app(SyraSnapshot PRODUCT_NAME "SyraSnapshot")
    target_include_directories(SyraSnapshot PRIVATE Source)
    target_sources(SyraSnapshot PRIVATE Source/PluginProcessor.cpp Source/PluginEditor.cpp tests/gui_snapshot.cpp)
    target_compile_definitions(SyraSnapshot PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_DISPLAY_SPLASH_SCREEN=0 JUCE_MODAL_LOOPS_PERMITTED=1
        JucePlugin_Name="SYRA" SYRA_TEST_UNLOCKED=1 JUCE_ALSA=0 JUCE_JACK=0 JUCE_USE_XRANDR=0 JUCE_USE_XINERAMA=0 JUCE_USE_XCURSOR=0 JUCE_USE_XRENDER=0 JUCE_USE_XSHM=0)
    target_link_libraries(SyraSnapshot PRIVATE juce::juce_audio_utils juce::juce_dsp PUBLIC juce::juce_recommended_config_flags)
    juce_add_console_app(SyraPluginTest PRODUCT_NAME "SyraPluginTest")
    target_include_directories(SyraPluginTest PRIVATE Source)
    target_sources(SyraPluginTest PRIVATE Source/PluginProcessor.cpp Source/PluginEditor.cpp tests/plugin_test.cpp)
    get_target_property(_defs SyraSnapshot COMPILE_DEFINITIONS)
    target_compile_definitions(SyraPluginTest PRIVATE ${_defs})
    target_link_libraries(SyraPluginTest PRIVATE juce::juce_audio_utils juce::juce_dsp PUBLIC juce::juce_recommended_config_flags)
endif()
