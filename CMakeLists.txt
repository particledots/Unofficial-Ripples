cmake_minimum_required(VERSION 3.22)
project(KawanamiPlugin VERSION 0.8.0)   # raise this with every build that changes the plug-in's inputs/outputs, so Logic re-reads it

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
if(APPLE)
  # The GitHub workflow passes -DCMAKE_OSX_ARCHITECTURES="arm64;x86_64" for a universal build.
  set(CMAKE_OSX_DEPLOYMENT_TARGET "11.0" CACHE STRING "")
endif()

option(RIPPLES_BUILD_PLUGIN "Build the AU/VST3 plugin" ON)
option(RIPPLES_BUILD_CHECK  "Build RipplesCheck, the host-less test of the plugin layer and panel" OFF)
set(RIPPLES_JUCE_DIR "" CACHE PATH "Use a local JUCE folder instead of downloading it (optional)")

if(RIPPLES_JUCE_DIR)
  add_subdirectory(${RIPPLES_JUCE_DIR} JUCE)
else()
  include(FetchContent)
  FetchContent_Declare(JUCE
    GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
    GIT_TAG 8.0.6
    GIT_SHALLOW TRUE)
  FetchContent_MakeAvailable(JUCE)
endif()

# The panel's fonts (built into the plugin so it looks and measures the same on every Mac and in the check).
juce_add_binary_data(RipplesFonts
  HEADER_NAME AnmFontData.h
  NAMESPACE   AnmFontData
  SOURCES
    fonts/SpaceGrotesk-Regular.ttf
    fonts/SpaceGrotesk-Medium.ttf
    fonts/Marcellus-Regular.ttf)

set(PANEL_SOURCES src/PluginProcessor.cpp src/PluginEditor.cpp src/Controls.cpp)
set(PANEL_DEFS JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_MODAL_LOOPS_PERMITTED=0 JUCE_ALSA=0 JUCE_JACK=0)
set(PANEL_LIBS RipplesFonts juce::juce_audio_utils juce::juce_recommended_config_flags juce::juce_recommended_warning_flags)

# --- Test of the filter model (no JUCE):  cmake --build build --target ripples_test && build/ripples_test ---
add_executable(ripples_test EXCLUDE_FROM_ALL tests/ripples_test.cpp)
target_include_directories(ripples_test PRIVATE src)

if(RIPPLES_BUILD_PLUGIN)
set(FORMATS VST3 Standalone)
if(APPLE)
  list(APPEND FORMATS AU)
endif()

# The codes below (PLUGIN_MANUFACTURER_CODE, PLUGIN_CODE) and the target name must never change: Logic finds saved
# projects' plugins by them. Only the name shown (PRODUCT_NAME) changed, from "Unofficial Ripples" to "Kawanami".
juce_add_plugin(UnofficialRipples
  COMPANY_NAME "particledots"
  PLUGIN_MANUFACTURER_CODE Ptdt
  PLUGIN_CODE URpa
  FORMATS ${FORMATS}
  PRODUCT_NAME "Kawanami"
  PLUGIN_NAME "Kawanami"
  IS_SYNTH FALSE
  NEEDS_MIDI_INPUT FALSE
  NEEDS_MIDI_OUTPUT FALSE
  AU_MAIN_TYPE kAudioUnitType_Effect
  COPY_PLUGIN_AFTER_BUILD TRUE)

target_sources(UnofficialRipples PRIVATE ${PANEL_SOURCES} src/Style.h src/Controls.h src/PluginEditor.h)
target_include_directories(UnofficialRipples PRIVATE src)
target_compile_definitions(UnofficialRipples PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_VST3_CAN_REPLACE_VST2=0)
target_link_libraries(UnofficialRipples PRIVATE ${PANEL_LIBS})

endif()

# --- Picture of the panel (used by the build):  cmake --build build --target ripples_snapshot ---
juce_add_console_app(ripples_snapshot PRODUCT_NAME "ripples_snapshot")
set_target_properties(ripples_snapshot PROPERTIES EXCLUDE_FROM_ALL TRUE)
target_sources(ripples_snapshot PRIVATE tools/snapshot.cpp ${PANEL_SOURCES})
target_include_directories(ripples_snapshot PRIVATE src)
target_compile_definitions(ripples_snapshot PRIVATE ${PANEL_DEFS})
target_link_libraries(ripples_snapshot PRIVATE ${PANEL_LIBS})

# --- Whole-plug-in check (sidechain FM reaches the filter):  cmake --build build --target ripples_proc_test ---
juce_add_console_app(ripples_proc_test PRODUCT_NAME "ripples_proc_test")
set_target_properties(ripples_proc_test PROPERTIES EXCLUDE_FROM_ALL TRUE)
target_sources(ripples_proc_test PRIVATE tools/proc_test.cpp ${PANEL_SOURCES})
target_include_directories(ripples_proc_test PRIVATE src)
target_compile_definitions(ripples_proc_test PRIVATE ${PANEL_DEFS})
target_link_libraries(ripples_proc_test PRIVATE ${PANEL_LIBS})

# --- RipplesCheck: the plugin layer and the panel without a host (control list, saved projects, panel fit, title pixels,
#     drawing cost, pictures). Not part of the plugin; the build workflow runs it on every push. ---
if(RIPPLES_BUILD_CHECK)
juce_add_console_app(RipplesCheck PRODUCT_NAME "RipplesCheck")
set_target_properties(RipplesCheck PROPERTIES EXCLUDE_FROM_ALL TRUE)
target_sources(RipplesCheck PRIVATE check/Check.cpp ${PANEL_SOURCES})
target_include_directories(RipplesCheck PRIVATE src)
target_compile_definitions(RipplesCheck PRIVATE ${PANEL_DEFS}
  RIPPLES_GOLDEN_DIR="${CMAKE_CURRENT_SOURCE_DIR}/check/golden")
target_link_libraries(RipplesCheck PRIVATE ${PANEL_LIBS})
endif()
