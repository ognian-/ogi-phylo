#pragma once

#include <stdint.h>
#include <stdio.h>

namespace ogi_phylo::larch3 {

struct plateau_options {
  const char* source{};
  const char* out{};
  unsigned cpus[4]{};
  bool explicit_cpu_list{};
  uint64_t memory_mib{16384};
  uint64_t seed{799403361};
  uint64_t spr_seconds{900};
  uint64_t seconds{2400};
};

// Argument validation. CPU availability and filesystem checks happen at invocation.
const char* plateau_options_error(const plateau_options&) noexcept;

// 0 confirms a flat completed enrichment menu and a checked exact publication.
// 3 preserves a checked bounded witness, 2 reports an invalid or failed run.
// The invocation owns its workspace and requires a new output directory.
int optimize_plateau(const plateau_options&,FILE* progress=stdout,FILE* diagnostics=stderr) noexcept;

} // namespace ogi_phylo::larch3
