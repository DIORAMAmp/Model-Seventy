cmake_minimum_required(VERSION 3.22)
# Plugin version "X.YY": the plugin's version number (shown at the bottom left of the panel and in
# the host's plugin info) and the name of the release zips. From v1.00 the plugin name and ID no
# longer change with it: each new version installs over the previous one, and projects keep working.
# (Not called ModelSeventy_VERSION: project(ModelSeventy ...) defines that variable itself.)
set(M70_ITERATION "1.00")
string(REPLACE "." ";" _vparts "${M70_ITERATION}")
list(GET _vparts 0 _vmaj)
list(GET _vparts 1 _vmin)
project(ModelSeventy VERSION ${_vmaj}.${_vmin}.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
if(APPLE)
  set(CMAKE_OSX_ARCHITECTURES "arm64;x86_64" CACHE STRING "" FORCE)
  set(CMAKE_OSX_DEPLOYMENT_TARGET "10.13" CACHE STRING "" FORCE)
endif()

# JUCE: use ./JUCE if present, otherwise fetch it
if(EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/JUCE/CMakeLists.txt)
  add_subdirectory(JUCE)
else()
  include(FetchContent)
  FetchContent_Declare(JUCE GIT_REPOSITORY https://github.com/juce-framework/JUCE.git GIT_TAG 8.0.4 GIT_SHALLOW TRUE)
  FetchContent_MakeAvailable(JUCE)
endif()

set(M70_SOURCES Source/PluginProcessor.cpp Source/PluginEditor.cpp)

# GUI artwork (gui/): panel with everything off (no knobs), everything on, the third position of
# the Midrange / Ultra Lo 1 switches, the knob strip (101 frames) and the font (TeX Gyre Heros Cn Bold)
juce_add_binary_data(M70Art HEADER_NAME M70Art.h NAMESPACE M70Art SOURCES
  gui/Model_Seventy_everything_off.png
  gui/Model_Seventy_everything_on.png
  gui/Model_Seventy_third_state.png
  gui/knob_strip.png
  gui/TeXGyreHerosCn_Bold.otf
  gui/TeXGyreHeros_Regular.otf)

# Display name in the host and bundle/file name: "Model Seventy" / "Model Seventy.vst3".
set(M70_NAME "Model Seventy")
set(M70_FILE "Model Seventy")
# Fixed 4-character plugin code. v0.05 / v0.06 had their own (M005, M006); the code is now frozen at
# v0.06's, so projects made with v0.06 open with v1.00 and every later version.

juce_add_plugin(ModelSeventy
  PLUGIN_NAME "${M70_NAME}"
  COMPANY_NAME "DIORAMAmp"
  PLUGIN_MANUFACTURER_CODE Dora
  PLUGIN_CODE M006
  FORMATS VST3
  PRODUCT_NAME "${M70_FILE}"
  VST3_CATEGORIES Fx Distortion
  IS_SYNTH FALSE NEEDS_MIDI_INPUT TRUE NEEDS_MIDI_OUTPUT FALSE IS_MIDI_EFFECT FALSE
  COPY_PLUGIN_AFTER_BUILD FALSE)
target_sources(ModelSeventy PRIVATE ${M70_SOURCES})
target_compile_definitions(ModelSeventy PUBLIC M70_VERSION_STRING="${M70_ITERATION}" JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_VST3_CAN_REPLACE_VST2=0)
target_link_libraries(ModelSeventy PRIVATE M70Art juce::juce_audio_processors juce::juce_dsp
  PUBLIC juce::juce_recommended_config_flags juce::juce_recommended_lto_flags juce::juce_recommended_warning_flags)
# AVX2 + FMA build (from v0.04): needs an Intel processor from 2013 (Haswell) or later, or an AMD
# Ryzen; any Windows 11 PC qualifies. About 12-15 % less CPU on the tube circuits (measured
# with GCC; check the DSP tests' CPU line for MSVC). Fused multiply-adds change results at
# rounding level only (about -185 dB). Turn off with -DM70_AVX2=OFF for older processors.
# (macOS: unchanged. The arm64 slice fuses multiply-adds anyway; the Intel slice stays baseline.)
option(M70_AVX2 "Build for AVX2 / FMA processors" ON)
set(M70_SIMD_FLAGS "")
if(M70_AVX2 AND NOT APPLE)
  if(MSVC)
    set(M70_SIMD_FLAGS /arch:AVX2 /fp:contract)
  elseif(CMAKE_SYSTEM_PROCESSOR MATCHES "x86_64|AMD64|amd64")
    set(M70_SIMD_FLAGS -mavx2 -mfma)
  endif()
endif()
if(MSVC)
  target_compile_options(ModelSeventy PRIVATE /O2 ${M70_SIMD_FLAGS})
else()
  target_compile_options(ModelSeventy PRIVATE -O3 ${M70_SIMD_FLAGS})
endif()

# offline DSP checks (no JUCE)
option(M70_BUILD_TESTS "Build DSP tests" ON)
if(M70_BUILD_TESTS)
  add_executable(m70_tests tests/tests.cpp)
  target_compile_options(m70_tests PRIVATE $<$<NOT:$<CXX_COMPILER_ID:MSVC>>:-O3> ${M70_SIMD_FLAGS})
endif()

# VST3 hosting smoke test (loads the built plugin) + preset/MIDI and editor-snapshot tools; off by default
option(M70_BUILD_HOST_TEST "Build VST3 host smoke test" OFF)
if(M70_BUILD_HOST_TEST)
  juce_add_console_app(m70_host PRODUCT_NAME "m70_host")
  target_sources(m70_host PRIVATE tests/host.cpp)
  target_compile_definitions(m70_host PRIVATE JUCE_PLUGINHOST_VST3=1 JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0)
  target_link_libraries(m70_host PRIVATE juce::juce_audio_processors juce::juce_recommended_config_flags)
  foreach(t snapshot presets)
    juce_add_console_app(m70_${t} PRODUCT_NAME "m70_${t}")
    target_sources(m70_${t} PRIVATE tests/${t}.cpp Source/PluginProcessor.cpp Source/PluginEditor.cpp)
    target_compile_definitions(m70_${t} PRIVATE M70_VERSION_STRING="${M70_ITERATION}" JucePlugin_Name="${M70_NAME}" JUCE_MODAL_LOOPS_PERMITTED=1 JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0)
    target_link_libraries(m70_${t} PRIVATE M70Art juce::juce_audio_processors juce::juce_dsp juce::juce_recommended_config_flags)
  endforeach()
endif()
