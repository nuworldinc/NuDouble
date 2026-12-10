cmake_minimum_required(VERSION 3.22)
project(NuDouble VERSION 1.0.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# JUCE location (same pattern as NuLevel/NuReel/NuVerb): beside the
# project, else the shared dev-tree checkout. Override: -DJUCE_DIR=...
set(_NUDOUBLE_DEFAULT_JUCE "${CMAKE_CURRENT_SOURCE_DIR}/../JUCE")
if(NOT EXISTS "${_NUDOUBLE_DEFAULT_JUCE}/CMakeLists.txt")
    set(_NUDOUBLE_DEFAULT_JUCE "/home/hatch/workspace/pro-tools-plugin-src/JUCE")
endif()
set(JUCE_DIR "${_NUDOUBLE_DEFAULT_JUCE}" CACHE PATH "Path to JUCE")
add_subdirectory(${JUCE_DIR} JUCE)

set(NUDOUBLE_FORMATS VST3 Standalone)
if(APPLE)
    list(APPEND NUDOUBLE_FORMATS AU)
endif()

set(NUDOUBLE_VST3_MANIFEST_ARG "")
if(NOT CMAKE_HOST_SYSTEM_NAME STREQUAL CMAKE_SYSTEM_NAME)
    set(NUDOUBLE_VST3_MANIFEST_ARG VST3_AUTO_MANIFEST FALSE)
endif()

juce_add_plugin(NuDouble
    ${NUDOUBLE_VST3_MANIFEST_ARG}
    VERSION 1.0.0
    COMPANY_NAME "NuWorld Inc"
    COMPANY_WEBSITE ""
    PLUGIN_MANUFACTURER_CODE NuWo
    PLUGIN_CODE NuDb
    FORMATS ${NUDOUBLE_FORMATS}
    PRODUCT_NAME "NuDouble"
    DESCRIPTION "Vocal doubler: one take made to feel like a believable double"
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT FALSE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    COPY_PLUGIN_AFTER_BUILD FALSE
    VST3_CATEGORIES "Fx")

juce_generate_juce_header(NuDouble)

# Face artwork EXTRACTED FROM THE APPROVED STILL by
# Assets/extract_assets.py (knobs, screws, face and panel textures —
# live and bypassed variants) and embedded, following the NuLevel
# approach.
juce_add_binary_data(NuDoubleAssets SOURCES
    Assets/face_bg.png
    Assets/face_bg_grey.png
    Assets/knob.png
    Assets/knob_grey.png
    Assets/panel_tex.png
    Assets/panel_tex_grey.png
    Assets/screw.png
    Assets/screw_grey.png)

target_sources(NuDouble PRIVATE
    Source/PluginProcessor.cpp
    Source/PluginEditor.cpp)

target_include_directories(NuDouble PRIVATE Source)

if(WIN32 AND CMAKE_CXX_COMPILER_ID STREQUAL "GNU")
    target_compile_options(NuDouble PRIVATE -include cstring)
endif()

target_compile_definitions(NuDouble PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_DISPLAY_SPLASH_SCREEN=0)

target_link_libraries(NuDouble PRIVATE
    NuDoubleAssets
    juce::juce_audio_utils
    juce::juce_dsp
    juce::juce_recommended_config_flags
    juce::juce_recommended_lto_flags
    juce::juce_recommended_warning_flags)

# Duke's bench harness.
juce_add_console_app(NuDoubleTest PRODUCT_NAME "NuDoubleTest")
juce_generate_juce_header(NuDoubleTest)
target_sources(NuDoubleTest PRIVATE Tests/TestMain.cpp Source/PluginProcessor.cpp Source/PluginEditor.cpp)
target_include_directories(NuDoubleTest PRIVATE Source)
target_compile_definitions(NuDoubleTest PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0)
target_link_libraries(NuDoubleTest PRIVATE
    NuDoubleAssets
    juce::juce_audio_utils
    juce::juce_audio_formats
    juce::juce_dsp
    juce::juce_recommended_config_flags)

# Editor snapshot tool for the face pass.
juce_add_console_app(NuDoubleShot PRODUCT_NAME "NuDoubleShot")
juce_generate_juce_header(NuDoubleShot)
target_sources(NuDoubleShot PRIVATE Tests/EditorShot.cpp Source/PluginProcessor.cpp Source/PluginEditor.cpp)
target_include_directories(NuDoubleShot PRIVATE Source)
target_compile_definitions(NuDoubleShot PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0)
target_link_libraries(NuDoubleShot PRIVATE
    NuDoubleAssets
    juce::juce_audio_utils
    juce::juce_audio_formats
    juce::juce_dsp
    juce::juce_recommended_config_flags)

# Offline WAV renderer: raw vs doubled A/B (level-matched).
juce_add_console_app(NuDoubleRender PRODUCT_NAME "NuDoubleRender")
juce_generate_juce_header(NuDoubleRender)
target_sources(NuDoubleRender PRIVATE Tests/RenderMain.cpp Source/PluginProcessor.cpp Source/PluginEditor.cpp)
target_include_directories(NuDoubleRender PRIVATE Source)
target_compile_definitions(NuDoubleRender PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0)
target_link_libraries(NuDoubleRender PRIVATE
    NuDoubleAssets
    juce::juce_audio_utils
    juce::juce_audio_formats
    juce::juce_dsp
    juce::juce_recommended_config_flags)
