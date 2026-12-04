#pragma once

#include <ogi/io/byte_sink.hpp>

namespace matsen::larch3 {

struct plateau_options {
  const char* source{};
  const char* out{};
  unsigned cpus[4]{};
  bool explicit_cpu_list{};
  ogi::uint64_t memory_mib{16384};
  ogi::uint64_t seed{799403361};
  ogi::uint64_t spr_seconds{900};
  ogi::uint64_t seconds{2400};
  bool disable_affinity{};
  ogi::uint64_t threads{}; // Zero uses the available CPU count.
};

// Argument validation. The output path must be valid UTF-8 for the JSON receipt.
// CPU availability and filesystem checks happen at invocation.
const char* plateau_options_error(const plateau_options&) noexcept;

// 0 confirms a flat completed enrichment menu and a checked exact publication.
// 3 preserves a checked bounded witness, 2 reports an invalid or failed run.
// The invocation owns its workspace and requires a new output directory.
int optimize_plateau(const plateau_options&,ogi::io::byte_sink progress,ogi::io::byte_sink diagnostics) noexcept;
int optimize_plateau(const plateau_options&) noexcept;

} // namespace matsen::larch3
