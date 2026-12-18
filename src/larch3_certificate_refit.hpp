#pragma once
#include <larch3/base.hpp>
#include <ogi/io/byte_sink.hpp>

namespace matsen::larch3 {
struct certificate_options;
struct certificate_result;
// Full admission, four incidence sweeps per round. Replay the new receipt
// before publishing the standard campaign checkpoint.
bool frontier_refit(const certificate_options&, unsigned rounds, certificate_result&, error&) noexcept;
int certificate_refit_cli(int argc, char** argv, ogi::io::byte_sink, ogi::io::byte_sink) noexcept;
} // namespace matsen::larch3
