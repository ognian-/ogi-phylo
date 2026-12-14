#pragma once

#include "topology_certify_block_partition.hpp"
#include "topology_certify_complement.hpp"
#include "topology_certify_continuation.hpp"
#include "topology_certify_refinement.hpp"
#include "topology_certify_reprice.hpp"
#include "topology_certify_shells.hpp"
#include "topology_certify_structure.hpp"
#include "topology_certify_surplus.hpp"
#include "topology_certify_weighted.hpp"

#include <ogi/owned_object_array.hpp>

namespace matsen::larch3 {

struct certification_plan;

bool offer_certification_source_cuts(const graph&, const buffer<uint64_t>& names,
                                     certification_plan&, memory_budget&, topology_bound_meter&, error&) noexcept;

struct topology_certify_combined {
  topology_structure_bank structure;
  topology_certify_detail::topology_surplus_result surplus;
  topology_weighted_certificate weighted;
  topology_weighted_report weighted_report{};
  ogi::owned_object_array<topology_certify_detail::topology_reprice_result> cutoffs;
  buffer<topology_certify_detail::topology_cutoff_continuation> continuations;
  topology_certify_detail::topology_refinement_report refinement{};
  topology_certify_detail::topology_complement_report complement_components{};
  buffer<topology_certify_detail::topology_complement_component> complement_component_rows;
  topology_repartition_report partition{};
  uint64_t refinement_target{};
  size_t refinement_attempt{};
  bool refinement_legacy{}, enabled{}, structure_sealed{}, surplus_sealed{}, weighted_sealed{}, refinement_sealed{};
  bool complement_components_sealed{};
  // An independent partition. Never mix these sites with the legacy
  // complement, even if one of the two projections has a higher floor.
  buffer<uint64_t> shell_sites;
  buffer<topology_certify_detail::topology_shell_group> shell_groups;
  topology_certify_detail::topology_shell_report shell{};
  uint64_t shell_radius{};

  explicit topology_certify_combined(memory_budget& m) noexcept
      : structure{m}, surplus{m}, weighted{m}, continuations{m}, complement_component_rows{m},
        shell_sites{m}, shell_groups{m} {}
};

bool build_certification_structure(topology_bound_input, const certification_plan&,
                                   const buffer<topology_projected_block>&,
                                   memory_budget&, topology_bound_meter&, topology_certify_combined&, error&) noexcept;
bool solve_certification_surplus(memory_budget&, topology_bound_meter&, topology_certify_combined&, error&) noexcept;
bool build_certification_weights(topology_bound_input, const certification_plan&,
                                 memory_budget&, topology_bound_meter&, topology_certify_combined&, error&) noexcept;
bool price_certification_cutoff(topology_bound_input, const certification_plan&, uint64_t target,
                                memory_budget&, topology_bound_meter&, topology_certify_combined&, error&) noexcept;
bool continue_certification_cutoff(topology_bound_input, const certification_plan&, size_t attempt,
                                   uint64_t checked_lower, memory_budget&, topology_bound_meter&,
                                   topology_certify_combined&, error&) noexcept;
bool refine_certification_cutoff(topology_bound_input, const topology_mixed_certificate*, uint64_t target, size_t attempt,
                                 memory_budget&, topology_bound_meter&, topology_certify_combined&, error&) noexcept;

} // namespace matsen::larch3
