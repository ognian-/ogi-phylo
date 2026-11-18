#pragma once
#include <ogi_phylo/rs_local_contributors.hpp>
#include <ogi_phylo/rs_induced_search.hpp>

namespace ogi_phylo {
enum class rs_local_induced_optimize_family : uint8_t {frozen_exterior_image};
enum class rs_local_induced_optimize_stop : uint8_t {
  none,complete,no_endpoint,prefix_limit,objective_limit,work_limit,trial_limit,
  resource_limit,cancelled,unsupported,invalid
};
struct rs_local_induced_optimize_limits {
  // One TOTAL operation WORK cap, shared by restriction, contextual search,
  // transport, compilation and every fresh whole verification.
  rs_context_limits kernel{.tile_classes=64};
  uint64_t max_nodes{1000000},max_edges{4000000},max_prefixes{100000},max_objectives{100000};
};
struct rs_local_induced_optimize_metrics {
  rs_local_domain_metrics domain{};
  rs_local_induced_optimize_family family{rs_local_induced_optimize_family::frozen_exterior_image};
  rs_induced_metrics restriction{};
  rs_induced_search_metrics search{};
  rs_score_metrics source{},candidate{},round{},final{};
  rs_context_limits effective{};
  uint64_t input_generation{},input_revision{},result_revision{},part{},part_key{__UINT64_MAX__},
           cut{__UINT64_MAX__},members{},before_total{},before_ua{},score{},ua{};
  uint64_t work_limit{},objective_limit{},work{},copy_bytes{},actual_objectives{},
           restriction_work{},search_work{},materialize_work{},staging_work{},rebase_work{},
           compile_work{},identity_work{},verification_work{},inventory_work{},control_work{};
  uint64_t new_contexts{},retired_ports{},retired_contexts{};
  rs_local_induced_optimize_stop stop{rs_local_induced_optimize_stop::none};
  bool attempted{},finished{},completed{},published{},adopted{},retained{},candidate_verified{},
       search_censored{},cancelled{},stale{},session_stale{};
};
// optimize_induced_part binds one current PLAN port by its exact GLOBAL member
// set to an actual proper fixed binary carrier cut. The searched family is
// {current identity} union F(S,E0), where F substitutes R_S(L_input_revision)
// into ONE actual current whole exterior E0, with labels free. It may enlarge
// the old language; no selected/exterior marginal product is formed. Search
// completion concerns this family only, never the old whole-grammar optimum.
// The best completed NONIDENTITY endpoint may enrich the accumulated grammar
// even when neutral/worse. All old alternatives survive. Fresh whole TOTAL/UA
// verification binds its original observations; only strict TOTAL reduction
// adopts a carrier. Publication and adoption are separate report flags.
// true/FINISHED denotes a closed successful operation; COMPLETED additionally
// requires uncensored search. Prefix/objective censoring may still publish a
// coherently verified endpoint. Other failures roll back grammar/carrier and
// retain actual W/J/copy prefixes. No RNG, USED or acquisition-history refill.
// Existing session W/J ceilings remain binding and paid counters synchronize.
// An external published revision leaves its old session revision untouched,
// fencing subsequent advancement as stale; no implicit discard/begin occurs.
// Accounting: delta owner allowances.work_spent == WORK, the sum of all ten
// *_work fields. Actual OBJECTIVES == search.objectives is added once to
// acquisition_trials and hence joint_trials. It counts admitted complete-
// assignment attempts, including a later failed numeric prefix. Whole source,
// candidate, round and final verification gates cost W only, not extra J.
// Refinement candidate/seed counters, P, RNG, USED and acquisition rows stay.
// COPY_BYTES is the summed actual delta of the eight distinct held providers
// after temporary retirement, including failure prefixes. Domain copy_bytes
// and an initialized session copy_bytes accumulate this same delta once.
// Bad PORT ordinal, stale basis or zero/nonfinite limits are pre-admission:
// attempted=false and W/J/copy deltas0. Exact proper-cut/member binding is
// metered after admission; unsupported leaf/whole/inactive scopes pay literal
// W prefixes. Preexisting session overages refuse before changing counters.
} // namespace ogi_phylo
