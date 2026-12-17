#pragma once

#include <larch3/topology_bound.hpp>
#include <ogi/io/byte_sink.hpp>

namespace matsen::larch3::alternatives {

enum class selection { incumbent, ranked, random, all, aligned };
struct options {
  selection mode{selection::ranked};
  bool refine{};
  uint64_t slack{2}, positions{4}, sources{4096}, seed{788039};
};
bool parse_mode(const char*, options&) noexcept;
struct report {
  uint64_t literal{}, start{}, best{}, source{}, scanned{}, unique{}, eligible{}, moves{};
  uint64_t hits{}, misses{}, sites{}, improving{}, novel{}, position{UINT64_MAX};
  bool available{}, truncated{}, refined{};
};

// The witness is priced separately. Alternatives use complete
// physical derivations, with optional resolution of each nonbinary fan.
bool propose(const char* grammar, const char* witness, const char* output, const options&, bool strict,
             report&, memory_budget&, topology_bound_meter&, error&) noexcept;
int cli(int argc, char** argv, ogi::io::byte_sink, ogi::io::byte_sink) noexcept;

} // namespace matsen::larch3::alternatives
