cmake_minimum_required(VERSION 3.16)
project(HalcyonShift VERSION 0.1.0 LANGUAGES CXX)

add_library(halcyon_output_stage STATIC src/OutputStage.cpp)
target_include_directories(halcyon_output_stage PUBLIC src)
target_compile_features(halcyon_output_stage PUBLIC cxx_std_17)

include(CTest)
if(BUILD_TESTING)
  add_executable(output_stage_tests tests/OutputStageTests.cpp)
  target_link_libraries(output_stage_tests PRIVATE halcyon_output_stage)
  add_test(NAME output_stage COMMAND output_stage_tests)
endif()

# Optional development-only VST3 shell. The default build remains dependency-free.
option(HALCYON_BUILD_PLUGIN "Build the experimental VST3 shell" OFF)
if(HALCYON_BUILD_PLUGIN)
  include(FetchContent)
  FetchContent_Declare(JUCE
    URL https://codeload.github.com/juce-framework/JUCE/tar.gz/29396c22c93392d6738e021b83196283d6e4d850
    URL_HASH SHA256=97cc01e0fe15278f6edadc895a3cf0aac2fd98bcd023823384d5ca7025beb91c)
  FetchContent_MakeAvailable(JUCE)
  juce_add_plugin(HalcyonShift
    COMPANY_NAME "Halcyon Shift"
    PLUGIN_MANUFACTURER_CODE Hcyn
    PLUGIN_CODE Hshf
    PRODUCT_NAME "Halcyon Shift Development"
    FORMATS VST3
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT FALSE
    NEEDS_MIDI_OUTPUT FALSE
    COPY_PLUGIN_AFTER_BUILD FALSE)
  target_sources(HalcyonShift PRIVATE plugin/PluginProcessor.cpp plugin/PluginProcessor.h)
  target_compile_features(HalcyonShift PRIVATE cxx_std_17)
  target_compile_definitions(HalcyonShift PUBLIC JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_VST3_CAN_REPLACE_VST2=0)
  target_link_libraries(HalcyonShift PRIVATE juce::juce_audio_utils juce::juce_recommended_config_flags juce::juce_recommended_warning_flags)
  if(BUILD_TESTING)
    juce_add_console_app(plugin_tests PRODUCT_NAME "Halcyon Plugin Tests")
    target_sources(plugin_tests PRIVATE tests/PluginTests.cpp)
    target_include_directories(plugin_tests PRIVATE plugin)
    target_compile_features(plugin_tests PRIVATE cxx_std_17)
    target_link_libraries(plugin_tests PRIVATE HalcyonShift juce::juce_audio_utils)
    add_test(NAME plugin_shell COMMAND plugin_tests)
  endif()
endif()
