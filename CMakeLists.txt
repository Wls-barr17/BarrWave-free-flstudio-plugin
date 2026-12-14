cmake_minimum_required(VERSION 3.22)

project(BarrWave VERSION 1.1.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# Build a fully static runtime on Windows so the .vst3 works on any PC
# without installing the Visual C++ redistributable.
if (MSVC)
    set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
endif()

# ---------------------------------------------------------------------------
# JUCE: use a local copy if you pass -DJUCE_DIR=path, otherwise download it.
# ---------------------------------------------------------------------------
set(JUCE_DIR "" CACHE PATH "Path to an existing JUCE checkout (optional)")

if (JUCE_DIR)
    add_subdirectory(${JUCE_DIR} ${CMAKE_BINARY_DIR}/JUCE)
else()
    include(FetchContent)
    FetchContent_Declare(
        JUCE
        GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
        GIT_TAG        8.0.4
        GIT_SHALLOW    TRUE)
    FetchContent_MakeAvailable(JUCE)
endif()

# ---------------------------------------------------------------------------
# The plugin
# ---------------------------------------------------------------------------
juce_add_plugin(BarrWave
    COMPANY_NAME             "BarrWave"
    PRODUCT_NAME             "BarrWave"
    BUNDLE_ID                "org.barrwave.synth"
    IS_SYNTH                 TRUE
    NEEDS_MIDI_INPUT         TRUE
    NEEDS_MIDI_OUTPUT        FALSE
    IS_MIDI_EFFECT           FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    PLUGIN_MANUFACTURER_CODE Barr
    PLUGIN_CODE              Brw1
    FORMATS                  VST3 Standalone
    VST3_CATEGORIES          Instrument Synth
    COPY_PLUGIN_AFTER_BUILD  FALSE)

target_sources(BarrWave PRIVATE
    Source/PluginProcessor.cpp
    Source/PluginEditor.cpp)

target_include_directories(BarrWave PRIVATE Source)

target_compile_definitions(BarrWave PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_DISPLAY_SPLASH_SCREEN=0
    JUCE_USE_FLAC=1)

target_link_libraries(BarrWave
    PRIVATE
        juce::juce_audio_utils
        juce::juce_audio_formats
        juce::juce_dsp
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags)

# ---------------------------------------------------------------------------
# Optional: a small command-line test host that loads the built VST3,
# plays some notes and writes a WAV file. Turn on with -DBARRWAVE_TESTS=ON
# ---------------------------------------------------------------------------
option(BARRWAVE_TESTS "Build the render test tool" OFF)

if (BARRWAVE_TESTS)
    juce_add_console_app(RenderTest PRODUCT_NAME "RenderTest")
    target_sources(RenderTest PRIVATE tests/RenderTest.cpp)
    target_compile_definitions(RenderTest PRIVATE
        JUCE_PLUGINHOST_VST3=1
        JUCE_WEB_BROWSER=0
        JUCE_USE_CURL=0)
    target_link_libraries(RenderTest PRIVATE
        juce::juce_audio_processors
        juce::juce_audio_formats
        juce::juce_recommended_config_flags)

    # Draws the plugin window to a PNG
    juce_add_console_app(UiSnapshot PRODUCT_NAME "UiSnapshot")
    target_sources(UiSnapshot PRIVATE tests/UiSnapshot.cpp)
    target_link_libraries(UiSnapshot PRIVATE BarrWave juce::juce_audio_utils juce::juce_dsp)

    # Renders the demo video's sound and frames
    juce_add_console_app(DemoVideo PRODUCT_NAME "DemoVideo")
    target_sources(DemoVideo PRIVATE tools/DemoVideo.cpp)
    target_link_libraries(DemoVideo PRIVATE BarrWave juce::juce_audio_utils juce::juce_dsp)
endif()
