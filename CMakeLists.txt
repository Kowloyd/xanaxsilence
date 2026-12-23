cmake_minimum_required(VERSION 3.22)
# Windows: link the C++ runtime statically, so users need no Visual C++ redistributable.
cmake_policy(SET CMP0091 NEW)
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
project(XahaxSilence VERSION 1.0.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
  set(CMAKE_BUILD_TYPE Release CACHE STRING "" FORCE)
endif()

option(XAHAX_BUILD_TESTS "Build the DSP and plugin tests" ON)
option(XAHAX_COPY_AFTER_BUILD "Install the plugin into the user's plugin folder after building" OFF)
set(XAHAX_JUCE_PATH "" CACHE PATH "Local JUCE 8 checkout (downloaded automatically when empty)")

if(APPLE)
  enable_language(OBJC OBJCXX)
endif()

if(XAHAX_JUCE_PATH)
  add_subdirectory(${XAHAX_JUCE_PATH} ${CMAKE_BINARY_DIR}/JUCE EXCLUDE_FROM_ALL)
else()
  include(FetchContent)
  FetchContent_Declare(JUCE GIT_REPOSITORY https://github.com/juce-framework/JUCE.git GIT_TAG 8.0.4 GIT_SHALLOW ON)
  FetchContent_MakeAvailable(JUCE)
endif()

set(XAHAX_FORMATS VST3 Standalone)
if(APPLE)
  list(APPEND XAHAX_FORMATS AU)
endif()

juce_add_plugin(XahaxSilence
  PRODUCT_NAME "XAHAX SILENCE"
  COMPANY_NAME "XAHAX"
  BUNDLE_ID com.xahax.silence
  PLUGIN_MANUFACTURER_CODE Xahx
  PLUGIN_CODE Xsil
  FORMATS ${XAHAX_FORMATS}
  VST3_CATEGORIES Fx Spatial Modulation
  AU_MAIN_TYPE kAudioUnitType_Effect
  NEEDS_MIDI_INPUT FALSE
  IS_SYNTH FALSE
  MICROPHONE_PERMISSION_ENABLED TRUE
  MICROPHONE_PERMISSION_TEXT "XAHAX SILENCE processes the selected audio input."
  COPY_PLUGIN_AFTER_BUILD ${XAHAX_COPY_AFTER_BUILD})

juce_add_binary_data(XahaxAssets SOURCES
  Resources/surface.png Resources/SilenceSans-Medium.ttf Resources/SilenceSans-Bold.ttf)
set_target_properties(XahaxAssets PROPERTIES POSITION_INDEPENDENT_CODE ON)

target_sources(XahaxSilence PRIVATE
  Source/Plugin/PluginProcessor.cpp
  Source/Presets/PresetManager.cpp
  Source/GUI/Theme.cpp
  Source/GUI/Editor.cpp)

target_compile_definitions(XahaxSilence PUBLIC
  JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_VST3_CAN_REPLACE_VST2=0 JUCE_DISPLAY_SPLASH_SCREEN=0)

# Optional Linux libraries: the plugin still builds when their headers are missing.
if(UNIX AND NOT APPLE)
  include(CheckIncludeFile)
  check_include_file(alsa/asoundlib.h XAHAX_HAVE_ALSA)
  foreach(pair "Xrandr.h:JUCE_USE_XRANDR" "Xinerama.h:JUCE_USE_XINERAMA")
    string(REPLACE ":" ";" parts ${pair})
    list(GET parts 0 header)
    list(GET parts 1 flag)
    if(NOT EXISTS /usr/include/X11/extensions/${header})
      target_compile_definitions(XahaxSilence PUBLIC ${flag}=0)
    endif()
  endforeach()
  if(NOT EXISTS /usr/include/X11/Xcursor/Xcursor.h)
    target_compile_definitions(XahaxSilence PUBLIC JUCE_USE_XCURSOR=0)
  endif()
  if(NOT XAHAX_HAVE_ALSA)
    message(WARNING "ALSA headers not found: the Standalone app will have no audio device support (install libasound2-dev).")
    target_compile_definitions(XahaxSilence PUBLIC JUCE_ALSA=0)
  endif()
endif()

target_link_libraries(XahaxSilence
  PRIVATE XahaxAssets juce::juce_audio_utils juce::juce_audio_processors juce::juce_gui_basics
  PUBLIC juce::juce_recommended_config_flags juce::juce_recommended_warning_flags)
if(NOT MSVC)
  target_compile_options(XahaxSilence PRIVATE $<$<CONFIG:Release>:-O3>)
endif()

if(XAHAX_BUILD_TESTS)
  enable_testing()
  add_executable(DspTests Tests/DspTests.cpp)
  if(NOT MSVC)
    target_compile_options(DspTests PRIVATE -O3)
  endif()
  add_test(NAME DspTests COMMAND DspTests)

  add_executable(StressTest Tests/StressTest.cpp)
  if(NOT MSVC)
    target_compile_options(StressTest PRIVATE -O3)
  endif()
  add_test(NAME StressTest COMMAND StressTest 2)

  juce_add_console_app(PluginTests PRODUCT_NAME "PluginTests")
  target_sources(PluginTests PRIVATE Tests/PluginTests.cpp)
  target_link_libraries(PluginTests PRIVATE XahaxSilence XahaxAssets
    juce::juce_audio_utils juce::juce_audio_processors juce::juce_gui_basics)
  add_test(NAME PluginTests COMMAND PluginTests)

  # Loads the finished VST3 binary the way a DAW does.
  juce_add_console_app(HostTest PRODUCT_NAME "HostTest")
  target_sources(HostTest PRIVATE Tests/HostTest.cpp)
  target_compile_definitions(HostTest PRIVATE JUCE_PLUGINHOST_VST3=1 JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0)
  target_link_libraries(HostTest PRIVATE juce::juce_audio_processors juce::juce_recommended_config_flags)
  add_dependencies(HostTest XahaxSilence_VST3)
  get_target_property(XAHAX_VST3 XahaxSilence_VST3 JUCE_PLUGIN_ARTEFACT_FILE)
  add_test(NAME HostTest COMMAND HostTest ${XAHAX_VST3})
endif()
