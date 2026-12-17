#pragma once

#include <larch3/topology_bound.hpp>
#include <ogi/io/byte_sink.hpp>

namespace matsen::larch3::tbr {

struct report {
  uint64_t literal{}, start{}, best{}, cuts{}, expanded{}, pairs{}, evaluated{}, skipped{}, pruned{};
  uint64_t sites{}, messages{}, positions{}, refinements{}, cut{UINT64_MAX}, first{UINT64_MAX},
      second{UINT64_MAX};
  bool available{}, both{};
};

// Cut and insertion IDs are edge ordinals after binary refinement. UINT64_MAX leaves that
// endpoint in place. Zero width includes every potentially improving pair.
bool propose(const char* witness, const char* output, uint64_t width, bool strict, report&, memory_budget&,
             topology_bound_meter&, error&) noexcept;
int cli(int argc, char** argv, ogi::io::byte_sink, ogi::io::byte_sink) noexcept;

} // namespace matsen::larch3::tbr
