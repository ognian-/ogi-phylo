#pragma once

#include "topology_certify_weighted.hpp"
#include <ogi/string_view.hpp>

namespace matsen {

struct topology_structure_bank;

struct topology_weight_term_proposal {
  topology_weight_kind kind{};
  topology_projected_block members{};
  uint64_t blocks[2]{}, floors[2]{}, thresholds[2]{}, value{};
};
struct topology_weight_pick_proposal {
  size_t slate{};
  topology_weight_selection pick{};
};
struct topology_weight_dual_proposal {
  size_t site{};
  topology_weight_fraction price{};
};

struct topology_weighted_plan {
  buffer<topology_weight_term_proposal> terms;
  buffer<topology_weight_pick_proposal> picks;
  buffer<topology_weight_dual_proposal> dual;
  buffer<topology_weight_congruence> equations;
  uint64_t modulus{};
  explicit topology_weighted_plan(memory_budget& m) noexcept
      : terms{m}, picks{m}, dual{m}, equations{m} {}
};

bool read_topology_weighted_plan_line(ogi::string_view directive, ogi::string_view rest, size_t sites,
                                     topology_weighted_plan&, topology_bound_meter&, error&) noexcept;
bool replay_topology_weighted_plan(topology_bound_input, const topology_structure_bank&, const topology_weighted_plan&,
                                   memory_budget&, topology_bound_meter&, topology_weighted_certificate&,
                                   topology_weighted_report&, error&) noexcept;
// Recompute one typed term without discovering other rows or selecting a slate.
bool replay_topology_weighted_term(topology_bound_input, const topology_structure_bank&,
                                   const topology_weight_term_proposal&, topology_weighted_bank&,
                                   memory_budget&, topology_bound_meter&, error&) noexcept;
bool extend_topology_weighted_components(const topology_structure_bank&, topology_weighted_bank&,
                                        memory_budget&, topology_bound_meter&, topology_weighted_report&,
                                        error&) noexcept;

} // namespace matsen
