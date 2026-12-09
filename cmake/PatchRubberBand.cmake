# Rubber Band 4.0.0's LiveShifter::reset() measures resampler latency using
# temporary vectors. Reuse buffers allocated on construction so that reset can
# be requested from an audio thread. This is a local change to GPL-2.0-or-later
# third-party code. The hash-pinned dependency is patched idempotently and a
# mismatch is a hard configure error, rather than silently building unpatched.
function(halcyon_replace_once file_path original replacement sentinel)
  file(READ "${file_path}" contents)
  string(FIND "${contents}" "${sentinel}" already)
  if(NOT already EQUAL -1)
    # A marker alone does not prove the intended edit is present.
    string(FIND "${contents}" "${replacement}" patched_position)
    if(patched_position EQUAL -1)
      message(FATAL_ERROR "Rubber Band patch marker has unexpected context: ${file_path}")
    endif()
    return()
  endif()
  string(FIND "${contents}" "${original}" position)
  if(position EQUAL -1)
    message(FATAL_ERROR "Rubber Band patch context changed: ${file_path}")
  endif()
  # Refuse ambiguous matches instead of changing every matching occurrence.
  string(LENGTH "${original}" original_length)
  math(EXPR after_first "${position} + ${original_length}")
  string(SUBSTRING "${contents}" ${after_first} -1 rest)
  string(FIND "${rest}" "${original}" duplicate)
  if(NOT duplicate EQUAL -1)
    message(FATAL_ERROR "Rubber Band patch context is ambiguous: ${file_path}")
  endif()
  string(REPLACE "${original}" "${replacement}" updated "${contents}")
  file(WRITE "${file_path}" "${updated}")
endfunction()

set(rb_header "${halcyon_rubberband_source_dir}/src/finer/R3LiveShifter.h")
set(rb_source "${halcyon_rubberband_source_dir}/src/finer/R3LiveShifter.cpp")
halcyon_replace_once("${rb_header}"
  "#include <atomic>"
  "#include <atomic>\n#include <vector> // HALCYON_RESET_SCRATCH"
  "HALCYON_RESET_SCRATCH")
halcyon_replace_once("${rb_header}"
  "    std::pair<int, int> m_initialResamplerDelays;"
  "    std::pair<int, int> m_initialResamplerDelays;\n    std::vector<float> m_delayInScratch, m_delayOutScratch; // HALCYON_DELAY_BUFFERS"
  "HALCYON_DELAY_BUFFERS")
halcyon_replace_once("${rb_source}"
  "    m_initialResamplerDelays(32, 32),"
  "    m_initialResamplerDelays(32, 32),\n    m_delayInScratch(size_t(512) * size_t(m_parameters.channels), 0.f), // HALCYON_SCRATCH_INIT\n    m_delayOutScratch(size_t(512) * size_t(m_parameters.channels), 0.f),"
  "HALCYON_SCRATCH_INIT")
halcyon_replace_once("${rb_source}"
  "    std::vector<float> inbuf(bs * m_parameters.channels, 0.f);\n    auto outbuf = inbuf;"
  "    auto &inbuf = m_delayInScratch; // HALCYON_REUSE_SCRATCH\n    auto &outbuf = m_delayOutScratch;\n    std::fill(inbuf.begin(), inbuf.end(), 0.f);\n    std::fill(outbuf.begin(), outbuf.end(), 0.f);"
  "HALCYON_REUSE_SCRATCH")

# BQResampler::reset originally leaves the two ratio-transition histories
# intact. The next resample copies the old fade state into the active state,
# replaying pre-reset audio. Clear sizes while retaining capacity and use
# assign below instead of a temporary allocation when reinitialising.
set(rb_resampler "${halcyon_rubberband_source_dir}/src/common/BQResampler.cpp")
halcyon_replace_once("${rb_resampler}"
  "    m_initialised = false;\n    m_fade_count = 0;\n}"
  "    m_initialised = false;\n    m_fade_count = 0;\n    m_state_a.buffer.clear(); // HALCYON_RESET_RESAMPLER_HISTORY\n    m_state_b.buffer.clear();\n}"
  "HALCYON_RESET_RESAMPLER_HISTORY")
halcyon_replace_once("${rb_resampler}"
  "    } else {\n        target_state.buffer = floatbuf(buffer_length, 0.0);\n    }\n}"
  "    } else {\n        target_state.buffer.assign(buffer_length, 0.0f); // HALCYON_REUSE_RESAMPLER_BUFFER\n    }\n}"
  "HALCYON_REUSE_RESAMPLER_BUFFER")

# Experimental output-buffer headroom: rapid pitch changes after resets can
# leave the resampler two samples short. Keep a small synthesis reserve and
# include its resampled length in the engine's reported start delay. This
# changes upstream DSP behaviour and requires further listening/host testing.
halcyon_replace_once("${rb_source}"
  "    int total = outDelay;\n    int bs = getBlockSize();"
  "    int total = outDelay + int(ceil(16 * getOutRatio())); // HALCYON_BUFFER_HEADROOM_DELAY\n    int bs = getBlockSize();"
  "HALCYON_BUFFER_HEADROOM_DELAY")
halcyon_replace_once("${rb_source}"
  "    int requiredInOutbuf = int(ceil(incount / outRatio));"
  "    int requiredInOutbuf = int(ceil(incount / outRatio)) + 16; // HALCYON_OUTPUT_RESERVE"
  "HALCYON_OUTPUT_RESERVE")

# The often-changing resampler can approximate a ratio using up to
# rational_max denominator (or ceil(rational_max / ratio) above unity).
# At 44.1 kHz the upstream 2 * sample-rate reservation is only 88200,
# below FastestTolerable's 96000, so pitch automation can allocate inside
# the audio callback. The adapter clamps pitch to +/-13 semitones, where
# the maximum ratio is below 2.12: an eight-phase margin covers rounding.
# Other uses outside that bounded ratio are NOT covered by this guarantee.
halcyon_replace_once("${rb_resampler}"
  "    int phase_reserve = 2 * int(round(m_initial_rate));"
  "    int phase_reserve = 2 * int(round(m_initial_rate));\n    if (m_dynamism == RatioOftenChanging) { // HALCYON_BOUNDED_PHASE_RESERVE\n        phase_reserve = max(phase_reserve, m_qparams.rational_max + 8);\n    }"
  "HALCYON_BOUNDED_PHASE_RESERVE")
