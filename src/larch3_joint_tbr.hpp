#pragma once

#include <larch3/topology_bound.hpp>
#include <ogi/io/byte_sink.hpp>

namespace matsen::larch3::tbr {

// A bank belongs to one construction epoch. Child identities, never
// physical node indices or hashes alone, identify internal messages.
inline constexpr uint64_t bank_mib = 64;
struct block {
  uint64_t plane[4]{};
};
struct component {
  size_t a{}, b{};
  uint64_t loss{};
  bool live{};
};
struct bank {
  memory_budget memory{bank_mib << 20};
  buffer<block> fitch{memory}, possible{memory};
  buffer<component> keys{memory};
  buffer<size_t> table{memory}, row{memory};
  buffer<uint64_t> observations{memory};
  size_t capacity{}, free{};
};

struct report {
  uint64_t literal{}, start{}, best{}, cuts{}, expanded{}, pairs{}, evaluated{}, skipped{}, pruned{};
  uint64_t sites{}, messages{}, positions{}, refinements{}, cut{UINT64_MAX}, first{UINT64_MAX},
      second{UINT64_MAX};
  bool available{}, both{};
  uint64_t reused{}, hits{}, probes{};
};

// Cut and insertion IDs are edge ordinals after binary refinement. UINT64_MAX
// leaves that endpoint in place. Zero width includes every potentially
// improving pair.
bool propose(const char* witness, const char* output, uint64_t width, bool strict, report&, memory_budget&,
             topology_bound_meter&, error&, bool smaller = false, bank* reuse = nullptr) noexcept;
int cli(int argc, char** argv, ogi::io::byte_sink, ogi::io::byte_sink) noexcept;

} // namespace matsen::larch3::tbr
