cmake_minimum_required(VERSION 3.22)
# Each build carries its own version, so Logic validates every new build instead of reusing an old result.
if(NOT DEFINED PRISM_BUILD)
  set(PRISM_BUILD 0)
endif()
project(PRISM VERSION 1.0.${PRISM_BUILD} LANGUAGES C CXX)
if(APPLE)
  enable_language(OBJCXX)
endif()
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

if(DEFINED JUCE_DIR_LOCAL)
  add_subdirectory(${JUCE_DIR_LOCAL} ${CMAKE_BINARY_DIR}/juce)
else()
  include(FetchContent)
  FetchContent_Declare(JUCE GIT_REPOSITORY https://github.com/juce-framework/JUCE.git GIT_TAG 8.0.10 GIT_SHALLOW ON)
  FetchContent_MakeAvailable(JUCE)
endif()

if(APPLE)
  set(PRISM_FORMATS AU)
else()
  set(PRISM_FORMATS Standalone)      # test builds only
endif()

juce_add_plugin(PRISM
  COMPANY_NAME "inter_mission"
  BUNDLE_ID "com.intermission.prism"
  PLUGIN_MANUFACTURER_CODE Intm
  PLUGIN_CODE Prsm
  IS_SYNTH TRUE
  NEEDS_MIDI_INPUT TRUE
  NEEDS_MIDI_OUTPUT FALSE
  IS_MIDI_EFFECT FALSE
  EDITOR_WANTS_KEYBOARD_FOCUS FALSE
  COPY_PLUGIN_AFTER_BUILD FALSE
  AU_MAIN_TYPE kAudioUnitType_MusicDevice
  AU_SANDBOX_SAFE TRUE
  FORMATS ${PRISM_FORMATS}
  PRODUCT_NAME "PRISM")

juce_add_binary_data(PrismData SOURCES Resources/fonts/PrismText.ttf Resources/fonts/PrismBold.ttf Resources/fonts/PrismDisplay.ttf)

target_sources(PRISM PRIVATE Source/PluginProcessor.cpp Source/PluginEditor.cpp Source/dsp/Engine.cpp)
set_source_files_properties(Source/dsp/Engine.cpp Source/PluginEditor.cpp PROPERTIES COMPILE_OPTIONS "-O3;-ffast-math")
target_include_directories(PRISM PRIVATE Source)
target_compile_definitions(PRISM PUBLIC JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_DISPLAY_SPLASH_SCREEN=0 JUCE_REPORT_APP_USAGE=0)
target_link_libraries(PRISM PRIVATE juce::juce_audio_utils PrismData PUBLIC juce::juce_recommended_config_flags)

include(CTest)
if(BUILD_TESTING)
  add_executable(engine_test tests/engine_test.cpp Source/dsp/Engine.cpp)
  target_compile_options(engine_test PRIVATE -O3 -ffast-math)
  add_test(NAME engine COMMAND engine_test check ${CMAKE_BINARY_DIR} 200)
  set_tests_properties(engine PROPERTIES TIMEOUT 900)
  add_executable(plugin_test tests/plugin_test.cpp)
  target_include_directories(plugin_test PRIVATE Source ${CMAKE_BINARY_DIR}/PrismData_artefacts)
  target_link_libraries(plugin_test PRIVATE PRISM PrismData juce::juce_audio_utils)
  add_test(NAME plugin COMMAND plugin_test ${CMAKE_BINARY_DIR})
  set_tests_properties(plugin PROPERTIES TIMEOUT 900)
endif()
