# Rubber Band 4.0.0's LiveShifter::reset() measures resampler latency using
# temporary vectors. Reuse buffers allocated on construction so that reset can
# be requested from an audio thread. This is a local change to GPL-2.0-or-later
# third-party code. The hash-pinned dependency is patched idempotently and a
# mismatch is a hard configure error, rather than silently building unpatched.
function(halcyon_replace_once file_path original replacement sentinel)
  file(READ "${file_path}" contents)
  string(FIND "${contents}" "${sentinel}" already)
  if(NOT already EQUAL -1)
    return()
  endif()
  string(FIND "${contents}" "${original}" position)
  if(position EQUAL -1)
    message(FATAL_ERROR "Rubber Band patch context changed: ${file_path}")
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
