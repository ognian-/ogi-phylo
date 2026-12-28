#pragma once

#include "topology_certify_block_partition.hpp"
#include "larch3_discovery.hpp"
#include "topology_certify_complement.hpp"
#include "topology_certify_continuation.hpp"
#include "topology_certify_dicut.hpp"
#include "topology_certify_refinement.hpp"
#include "topology_certify_reprice.hpp"
#include "topology_certify_shells.hpp"
#include "topology_certify_structure.hpp"
#include "topology_certify_surplus.hpp"
#include "topology_certify_weighted.hpp"

#include <ogi/owned_object_array.hpp>

namespace matsen::larch3 {

struct certification_plan;

// Optional, synchronous nomination of cuts in a frozen Source. The producer
// records suggestions separately from receipt authority. Every priced cut is
// still a bitset over the usual named ranks with the fixed UA bit clear.
struct topology_grammar_pricing {
  enum class origin : uint8_t { proposal, touched, alternative, source };
  struct nomination { origin kind{}; uint64_t node{}, tips{}; };
  const uint64_t* touched{};
  size_t touched_count{};
  uint64_t cut{};
  const uint64_t* cut_mask{};
  size_t cut_words{};
  ogi::sha256_digest source{};
  bool pinned{}, truncated{};
  uint64_t nomination_work{}, probe_work{}, pricing_work{};
  buffer<nomination> offered;
  buffer<uint64_t> masks;
  topology_certify_detail::topology_reprice_result probe;
  topology_certify_detail::topology_obligation_priority* obligations{};

  explicit topology_grammar_pricing(memory_budget& m) noexcept
      : offered{m, true}, masks{m, true}, probe{m} {}
};

bool offer_certification_source_cuts(const graph&, const buffer<uint64_t>& names,
                                     certification_plan&, memory_budget&, topology_bound_meter&, error&) noexcept;

bool offer_grammar_cuts(const graph&, const buffer<uint64_t>& names, topology_bound_input,
                        certification_plan&, topology_grammar_pricing&,
                        memory_budget&, topology_bound_meter&, error&) noexcept;
bool probe_grammar_cuts(topology_bound_input, uint64_t target, topology_grammar_pricing&,
                        memory_budget&, topology_bound_meter&, error&) noexcept;

struct topology_certify_combined {
  topology_grammar_pricing* grammar{}; // Borrowed for this call and its diagnostics only.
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
  bool complement_components_sealed{}, prefer_literal{};
  // An independent partition. Never mix these sites with the legacy
  // complement, even if one of the two projections has a higher floor.
  buffer<uint64_t> shell_sites;
  buffer<topology_certify_detail::topology_shell_group> shell_groups;
  dicut_certificate directed;
  dicut_search_report directed_search{};
  topology_certify_detail::topology_shell_report shell{};
  uint64_t shell_radius{};
  // Internal joint producer option. No effect on receipt format or replay.
  bool witness_only{};
  lower_method method{lower_method::ordinary};
  lower_feedback feedback{};

  explicit topology_certify_combined(memory_budget& m) noexcept
      : structure{m}, surplus{m}, weighted{m}, continuations{m}, complement_component_rows{m},
        shell_sites{m}, shell_groups{m}, directed{m} {}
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
