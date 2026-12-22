#pragma once

#include "topology_family_priced.hpp"
#include "topology_family_regions.hpp"

namespace matsen::larch3::family_commands {

// A separate cache keeps the A14 comparison and its audit trail intact.
struct witness_panel {
  byte_sink baselines{}, scores{}, moments{}, exteriors{};
  size_t branches{}, tests{}, equal{}, separated{}, retained{}, cancellations{}, charts{};
};

struct event_cover {
  size_t box{}, terminals{}, junctions{}, exteriors{}, forced{}, sites{}, events{}, target{};
  uint64_t base{};
  natural prior{}, estimate{}, upper{};
};

struct spectrum_bound {
  size_t box{}, arm{}, paid{}, threshold{};
  natural prior{}, low{}, high{}, upper{};
};

struct spectrum_anchor {
  size_t box{}, arm{}, site{}, color{}, a{}, b{}, limit{};
  __uint128_t owner{}, first{}, second{};
  natural mass{};
  size_t stage{};
};

struct interface_panel {
  priced_extension& e;
  witness_panel witnesses{};
  run& job{e.job};
  buffer<event_cover> covers{job.memory};
  buffer<spectrum_bound> bounds{job.memory};
  buffer<spectrum_anchor> anchors{job.memory};
  regional_cache cache{job, e.input};
  buffer<uint64_t> masks{job.memory};
  buffer<size_t> common{job.memory};
  byte_sink ledger{}, prices{}, pairs{};
  natural prior{}, upper{}, split{};
  size_t boxes{}, focused{}, tests{}, equal{}, separated{};
  bool add(symbolic_masks hierarchy, const uint64_t* cut) noexcept;
  bool analyze(size_t box, bool focus, const question_set&, const symbolic_result&, const profile_report&,
               natural bound) noexcept;
  bool analyze_impl(size_t box, bool focus, const question_set&, const symbolic_result&,
                    const profile_report&, natural bound) noexcept;
  bool report(byte_sink) noexcept;
};

}  // namespace matsen::larch3::family_commands
