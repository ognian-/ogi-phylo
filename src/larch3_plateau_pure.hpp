#pragma once

#include "larch3_plateau_pairs.hpp"

namespace ogi_phylo::plateau_detail {

enum class pure_status : uint8_t { incomplete, flat, offer, refused };

struct pure_report {
  pure_status status{pure_status::incomplete};
  const char* stop{"not_started"};
  uint64_t total{}, actual_ua{}, named_observations{}, original_columns{}, polytomies{};
  uint64_t independent_lower{}, open_originals{}, traced_originals{}, groups{};
  buffer<int32_t> chosen_originals;
  uint64_t tree_events{}, tip_cells{}, child_terms{}, state_sets{}, root_terms{}, traceback{};
  uint64_t work{}, work_limit{}, elapsed_ns{}, verification_work{};
  bool verification_attempted{}, verification_complete{};
  uint64_t candidate_total{}, candidate_actual_ua{};
};

// Original-column lower bound and laminar pure refinements of a checked TREE.
// Only an offer receipt admits the independently assigned and verified graph.
// The report's chosen coordinates are one-based and borrow the scratch budget.
bool produce_pure(const graph& witness, memory_budget& scratch, memory_budget& staging,
    const load_options& output_options, fitch_options, meter& search, meter& publication,
    graph& verified, pure_report&) noexcept;

} // namespace ogi_phylo::plateau_detail
