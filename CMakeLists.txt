cmake_minimum_required(VERSION 3.22)

# Build a universal (Apple Silicon + Intel) plugin that runs on macOS 12 or newer.
set(CMAKE_OSX_DEPLOYMENT_TARGET "12.0" CACHE STRING "Minimum macOS version")

project(FoundryBusComp VERSION 2.0.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# JUCE (the audio plugin framework) is downloaded automatically at configure time.
include(FetchContent)
FetchContent_Declare(
    JUCE
    GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
    GIT_TAG        9.0.7
    GIT_SHALLOW    TRUE)
FetchContent_MakeAvailable(JUCE)

# AU is only built on macOS. VST3 and a Standalone app are built everywhere.
if(APPLE)
    set(FBC_FORMATS AU VST3 Standalone)
else()
    set(FBC_FORMATS VST3 Standalone)
endif()

juce_add_plugin(FoundryBusComp
    COMPANY_NAME                "Foundry Audio"
    BUNDLE_ID                   "com.foundryaudio.buscomp"
    PRODUCT_NAME                "Foundry Bus Comp"
    PLUGIN_MANUFACTURER_CODE    Fndy
    PLUGIN_CODE                 Fbc1
    FORMATS                     ${FBC_FORMATS}
    IS_SYNTH                    FALSE
    NEEDS_MIDI_INPUT            FALSE
    NEEDS_MIDI_OUTPUT           FALSE
    IS_MIDI_EFFECT              FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    AU_MAIN_TYPE                kAudioUnitType_Effect
    VST3_CATEGORIES             Fx Dynamics
    COPY_PLUGIN_AFTER_BUILD     FALSE)

target_sources(FoundryBusComp PRIVATE
    Source/PluginProcessor.cpp
    Source/PluginEditor.cpp
    Source/PanelLookAndFeel.cpp)

target_compile_definitions(FoundryBusComp PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0)

target_link_libraries(FoundryBusComp
    PRIVATE
        juce::juce_audio_utils
        juce::juce_dsp
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags)

option(FBC_BUILD_TESTS "Build the engine and plug-in tests" OFF)

if(FBC_BUILD_TESTS)
    enable_testing()

    add_executable(engine_tests tests/engine_tests.cpp)
    target_include_directories(engine_tests PRIVATE Source)
    add_test(NAME engine COMMAND engine_tests "${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures")

    juce_add_console_app(processor_tests)
    target_sources(processor_tests PRIVATE tests/processor_tests.cpp)
    # The plug-in's shared code already contains the JUCE modules; borrow its headers and settings.
    target_include_directories(processor_tests PRIVATE Source $<TARGET_PROPERTY:FoundryBusComp,INCLUDE_DIRECTORIES>)
    target_compile_definitions(processor_tests PRIVATE
        $<TARGET_PROPERTY:FoundryBusComp,COMPILE_DEFINITIONS>)
    target_link_libraries(processor_tests PRIVATE FoundryBusComp)
    add_test(NAME processor COMMAND processor_tests)
endif()
