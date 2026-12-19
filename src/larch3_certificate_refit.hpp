#pragma once
#include <larch3/base.hpp>
#ifdef LARCH3_RESEARCH_CONTROLS
#include <ogi/io/byte_sink.hpp>
#endif

namespace matsen::larch3 {
struct certificate_options;
struct certificate_result;
// Full admission with optional dual shape search or transfer from a
// second checked campaign checkpoint. Zero rounds means merge and price.
bool frontier_refit(const certificate_options&, unsigned rounds, certificate_result&, error&,
                    const char* donor = nullptr) noexcept;
#ifdef LARCH3_RESEARCH_CONTROLS
int certificate_refit_cli(int argc, char** argv, ogi::io::byte_sink, ogi::io::byte_sink) noexcept;
#endif
} // namespace matsen::larch3
