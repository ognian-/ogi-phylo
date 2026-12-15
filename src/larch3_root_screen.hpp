#pragma once

#include "larch3_root.hpp"

namespace matsen::larch3::root_detail {

struct reuse_stats {
  uint64_t reused_nodes{}, reused_rows{}, reused_roots{}, invalidated{}, cache_bytes{}, cache_work{};
};

// One immutable preceding chart. No graph pointers or transient workspace
// survive an observation. Indices below are private to this snapshot.
struct screen_bank {
  struct top { uint64_t node{}, lower{}; };
  buffer<partition> nodes;
  buffer<row_span> slots;
  buffer<alternative> choices;
  buffer<response> rows;
  buffer<plateau_detail::mask_entry> masks;
  buffer<uint64_t> children, forced;
  buffer<top> roots;
  buffer<uint8_t> reference, allow;
  uint64_t leaves{}, threshold{};

  explicit screen_bank(memory_budget& m) noexcept
    : nodes{m}, slots{m}, choices{m}, rows{m}, masks{m}, children{m}, forced{m},
      roots{m}, reference{m}, allow{m} {}
};

// A hit implies equality by induction, including observation masks and
// every ordered production. Rebinding never depends on a digest alone.
struct screen_reuse {
  problem& p;
  const screen_bank& old;
  screen_bank& next;
  memory_budget& memory;
  reuse_stats& stats;
  buffer<uint64_t> before{p.memory,true}, after{p.memory,true};
  buffer<uint64_t> old_mark{p.memory,true}, new_mark{p.memory,true};
  buffer<uint64_t> old_top{p.memory,true};
  buffer<uint8_t> clean{p.memory,true};
  bool bind() noexcept;
  bool capture(const buffer<uint64_t>& bounds, uint64_t reserve) noexcept;
  bool restore(uint64_t v, bool& hit) noexcept;
};

struct screen_stats {
  uint64_t work{}, patterns{}, roots{}, live_roots{}, marks{}, reachable{}, survivors{};
  uint64_t inside{}, outside{}, threshold{};
};

// Only the current grammar's global optional prices are invariant.
// keep is indexed by the original mark. root_bounds follows p.roots.
// A false return invalidates both outputs. The threshold must be a
// known upper bound on the unmarked minimum, e.g. p.source.total.
bool screen(problem&, uint64_t threshold, buffer<uint8_t>& keep,
            buffer<uint64_t>& root_bounds, screen_stats&, screen_reuse* = nullptr) noexcept;
bool screened_chart(problem&, const buffer<uint8_t>& keep, screen_reuse* = nullptr) noexcept;
void screen_fields(ogi::io::json_writer&, const screen_stats&) noexcept;

} // namespace matsen::larch3::root_detail
