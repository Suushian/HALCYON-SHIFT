cmake_minimum_required(VERSION 3.22)
if(POLICY CMP0135)
  cmake_policy(SET CMP0135 NEW)
endif()
project(HalcyonShift VERSION 0.1.0 LANGUAGES CXX)

add_library(halcyon_output_stage STATIC src/OutputStage.cpp)
target_include_directories(halcyon_output_stage PUBLIC src)
target_compile_features(halcyon_output_stage PUBLIC cxx_std_17)

include(CTest)
if(BUILD_TESTING)
  add_executable(output_stage_tests tests/OutputStageTests.cpp)
  target_link_libraries(output_stage_tests PRIVATE halcyon_output_stage)
  add_test(NAME output_stage COMMAND output_stage_tests)
  add_executable(stereo_width_tests tests/StereoWidthTests.cpp)
  target_include_directories(stereo_width_tests PRIVATE src)
  target_compile_features(stereo_width_tests PRIVATE cxx_std_17)
  add_test(NAME stereo_width COMMAND stereo_width_tests)
endif()

# Experimental Rubber Band adapter and optional offline comparison tools.
option(HALCYON_BUILD_PLUGIN "Build the experimental VST3" OFF)
option(HALCYON_BUILD_DSP_PROTOTYPES "Build offline pitch-engine comparison" OFF)
if(HALCYON_BUILD_DSP_PROTOTYPES OR HALCYON_BUILD_PLUGIN)
  include(FetchContent)
  FetchContent_Declare(signalsmith_stretch
    URL https://codeload.github.com/Signalsmith-Audio/signalsmith-stretch/tar.gz/a670068d9aeb64913331d5cc29337b19a457a7df
    URL_HASH SHA256=948b8382bb13f316d13536cdfe06111789a538e8fee7f7a531ee2aec94de1747
    SOURCE_SUBDIR _halcyon_headers_only)
  FetchContent_Declare(signalsmith_linear
    URL https://codeload.github.com/Signalsmith-Audio/linear/tar.gz/7bb1c8f36794d6980080ce817c91f8da8fe56a66
    URL_HASH SHA256=07dfbe843844f6f15b732e6f7e53c9fcfc9f224b2581e4fc572b7ef922037034
    SOURCE_SUBDIR _halcyon_headers_only)
  FetchContent_Declare(rubberband
    URL https://codeload.github.com/breakfastquay/rubberband/tar.gz/1d95888bec3ae0a17c0c4af791810d5a63f6bc35
    URL_HASH SHA256=0d6fe8fcc54d8e0b7da1a67ebdb0129dd62f983ecbfb66650c65f977d46fe20f
    SOURCE_SUBDIR _halcyon_headers_only)
  FetchContent_MakeAvailable(rubberband)
  # Patch a build-local copy, never a user-supplied FetchContent source tree.
  set(halcyon_rubberband_source_dir "${CMAKE_CURRENT_BINARY_DIR}/halcyon-rubberband-1d95888")
  if(NOT EXISTS "${halcyon_rubberband_source_dir}/single/RubberBandSingle.cpp")
    file(MAKE_DIRECTORY "${halcyon_rubberband_source_dir}")
    file(COPY "${rubberband_SOURCE_DIR}/" DESTINATION "${halcyon_rubberband_source_dir}")
  endif()
  include(cmake/PatchRubberBand.cmake)
  if(HALCYON_BUILD_DSP_PROTOTYPES)
    FetchContent_MakeAvailable(signalsmith_stretch signalsmith_linear)
  endif()
  add_library(rubberband_prototype STATIC ${halcyon_rubberband_source_dir}/single/RubberBandSingle.cpp)
  target_include_directories(rubberband_prototype PUBLIC ${halcyon_rubberband_source_dir})
  target_compile_features(rubberband_prototype PUBLIC cxx_std_17)
  if(WIN32)
    target_compile_definitions(rubberband_prototype PUBLIC NOMINMAX)
  endif()
  add_library(halcyon_realtime_pitch STATIC src/dsp/RealtimePitch.cpp src/dsp/PitchVariants.cpp)
  target_include_directories(halcyon_realtime_pitch PUBLIC src)
  target_link_libraries(halcyon_realtime_pitch PUBLIC rubberband_prototype)
  target_compile_features(halcyon_realtime_pitch PUBLIC cxx_std_17)
  if(HALCYON_BUILD_DSP_PROTOTYPES)
  foreach(tool IN ITEMS pitch_probe pitch_render)
    if(tool STREQUAL "pitch_probe")
      set(source prototypes/PitchProbe.cpp)
    else()
      set(source prototypes/PitchRender.cpp)
    endif()
    add_executable(${tool} ${source})
    target_include_directories(${tool} PRIVATE ${signalsmith_stretch_SOURCE_DIR}/include ${signalsmith_linear_SOURCE_DIR}/include)
    target_link_libraries(${tool} PRIVATE rubberband_prototype)
    target_compile_features(${tool} PRIVATE cxx_std_17)
  endforeach()
  if(BUILD_TESTING)
    add_executable(realtime_pitch_tests tests/RealtimePitchTests.cpp)
    target_link_libraries(realtime_pitch_tests PRIVATE halcyon_realtime_pitch)
    if(CMAKE_SYSTEM_NAME STREQUAL "Linux" AND CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
      target_compile_definitions(realtime_pitch_tests PRIVATE HALCYON_WRAP_HEAP=1)
      target_link_options(realtime_pitch_tests PRIVATE -Wl,--wrap=malloc -Wl,--wrap=calloc -Wl,--wrap=realloc)
    endif()
    add_test(NAME realtime_pitch COMMAND realtime_pitch_tests)
    add_executable(pitch_variants_tests tests/PitchVariantsTests.cpp)
    target_link_libraries(pitch_variants_tests PRIVATE halcyon_realtime_pitch)
    if(CMAKE_SYSTEM_NAME STREQUAL "Linux" AND CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
      target_compile_definitions(pitch_variants_tests PRIVATE HALCYON_WRAP_HEAP=1)
      target_link_options(pitch_variants_tests PRIVATE -Wl,--wrap=malloc -Wl,--wrap=calloc -Wl,--wrap=realloc)
    endif()
    add_test(NAME pitch_variants COMMAND pitch_variants_tests)
    add_executable(tail_tests tests/TailTests.cpp)
    target_link_libraries(tail_tests PRIVATE halcyon_realtime_pitch)
    add_test(NAME pitch_tail COMMAND tail_tests)
    add_test(NAME pitch_probe_smoke COMMAND pitch_probe --smoke)
    find_package(Python3 COMPONENTS Interpreter QUIET)
    if(Python3_Interpreter_FOUND)
      add_test(NAME pitch_render_smoke COMMAND ${Python3_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/tests/test_pitch_render.py $<TARGET_FILE:pitch_render>)
    endif()
  endif()
  endif()
endif()

# Optional development-only VST3 shell. The default build remains dependency-free.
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
  target_sources(HalcyonShift PRIVATE plugin/PluginProcessor.cpp plugin/PluginProcessor.h plugin/PluginEditor.cpp plugin/PluginEditor.h)
  target_compile_features(HalcyonShift PRIVATE cxx_std_17)
  target_compile_definitions(HalcyonShift PUBLIC JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_VST3_CAN_REPLACE_VST2=0)
  target_link_libraries(HalcyonShift PRIVATE halcyon_realtime_pitch juce::juce_audio_utils juce::juce_recommended_config_flags juce::juce_recommended_warning_flags)
  if(BUILD_TESTING)
    juce_add_console_app(plugin_tests PRODUCT_NAME "Halcyon Plugin Tests")
    target_sources(plugin_tests PRIVATE tests/PluginTests.cpp)
    target_include_directories(plugin_tests PRIVATE plugin src)
    target_compile_features(plugin_tests PRIVATE cxx_std_17)
    target_link_libraries(plugin_tests PRIVATE HalcyonShift juce::juce_audio_utils)
    add_test(NAME plugin_shell COMMAND plugin_tests)
    juce_add_console_app(plugin_stress_tests PRODUCT_NAME "Halcyon Plugin Stress Tests")
    target_sources(plugin_stress_tests PRIVATE tests/PluginStressTests.cpp)
    target_include_directories(plugin_stress_tests PRIVATE plugin src)
    target_compile_features(plugin_stress_tests PRIVATE cxx_std_17)
    target_link_libraries(plugin_stress_tests PRIVATE HalcyonShift juce::juce_audio_utils)
    add_test(NAME plugin_stress COMMAND plugin_stress_tests)
  endif()
endif()
