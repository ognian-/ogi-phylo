#pragma once

#include <larch3/base.hpp>
#include <ogi/coro/stop_token.hpp>
#include <ogi/sha256.hpp>

namespace matsen {

// Original columns in coordinate order. Sparse rows are in increasing named
// leaf rank order, with absent observations equal to the column reference.
// The engine inserts one additional observation for the fixed reference UA.
struct topology_bound_deviation { uint64_t leaf{}; uint8_t mask{}; };
struct topology_bound_column {
  const topology_bound_deviation* deviations{};
  size_t size{};
  uint8_t reference_mask{};
};
struct topology_bound_input {
  const topology_bound_column* columns{};
  size_t sites{};
  uint64_t leaves{};
};

enum class topology_bound_phase : uint8_t { intake, witness, floor, pairs, grouping, conflicts, cover, complete };
enum class topology_bound_stop : uint8_t { none, work_limit, memory_limit, cancelled, optimum, deadline };

struct topology_bound_meter {
  uint64_t limit{}, used{};
  ogi::stop_token cancellation{};
  topology_bound_stop stop{};
  uint64_t deadline_ns{}, next_clock_check{};

  bool take(uint64_t amount=1) noexcept {
    if(stop!=topology_bound_stop::none)return false;
    if(cancellation.stop_requested()){stop=topology_bound_stop::cancelled;return false;}
    if(deadline_ns&&(!amount||used>=next_clock_check||amount>=4096)){
      const auto now=clock_ns();
      if(!now||now>=deadline_ns){stop=topology_bound_stop::deadline;return false;}
      next_clock_check=used<=__UINT64_MAX__-4096?used+4096:__UINT64_MAX__;
    }
    if(used>limit||amount>limit-used){stop=topology_bound_stop::work_limit;return false;}
    used+=amount;
    return true;
  }
};

struct topology_bound_pair { uint64_t left{}, right{}; };
struct topology_bound_group { uint64_t representative_site{}, weight{}; };
struct topology_bound_certificate {
  buffer<topology_bound_pair> pairs;
  buffer<topology_bound_group> groups;
  explicit topology_bound_certificate(memory_budget& memory) noexcept : pairs{memory},groups{memory} {}
};

struct topology_bound_report {
  topology_bound_phase phase{topology_bound_phase::intake};
  topology_bound_stop stop{};
  uint64_t leaves{}, sites{}, active_sites{}, ambiguous_cells{}, state_words{}, state_set_bytes{};
  uint64_t distinct_floor{}, pair_count{}, pair_tests{}, cover_floor{};
  uint64_t partition_count{}, conflict_pairs{}, conflict_tests{}, conflict_edges{};
  uint64_t graph_bytes{}, cover_peak_estimate{}, cover_branches{}, compatible_weight_upper{};
  uint64_t work_limit{}, work{}, bytes_limit{}, peak_bytes{};
  uint64_t lower_bound{}, upper_bound{}, actual_ua{};
  ogi::sha256_digest observations_sha256{}, reference_sha256{};
  bool lower_available{}, upper_available{}, globally_optimal{}, identity_available{};
  bool pairs_complete{}, grouping_complete{}, conflicts_complete{}, cover_complete{}, cover_upper_available{};
};

// A caller may prefill a checked upper bound and the observation identity.
// Typed callers establish witness authority independently. On a resource
// stop, true reports the strongest fully justified floor available so far.
// False denotes invalid input or a contradiction and grants no certificate.
// The meter and acquired storage are shared with any preceding intake.
bool prove_topology_bound(topology_bound_input, memory_budget&, topology_bound_meter&,
                         topology_bound_certificate&, topology_bound_report&, error&) noexcept;

} // namespace matsen
