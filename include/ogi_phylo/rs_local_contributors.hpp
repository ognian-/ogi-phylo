#pragma once
#include <ogi_phylo/rs_conditional_chart.hpp>
#include <ogi_phylo/rs_locus_trajectory.hpp>
#include <ogi_phylo/rs_locus_round.hpp>
#include <ogi_phylo/rs_checkpoint.hpp>

namespace ogi_phylo {
// Every role is distinct and survives the owner. Existing caller/workspace
// limits apply; this interface creates no larger default memory allowance.
struct rs_local_domain_budgets {
  memory_budget* controller{};memory_budget* domain{};memory_budget* observations{};
  memory_budget* context{};memory_budget* local_owner{};memory_budget* scratch{};
  memory_budget* primary{};memory_budget* alternate{};
};
struct rs_local_domain_allowances {
  uint64_t work_limit{},work_spent{},persistence_limit{},persistence_spent{};
};
struct rs_local_domain_metrics {
  rs_local_spr_outcome outcome{rs_local_spr_outcome::unavailable};
  rs_locus_trajectory_stop stop{rs_locus_trajectory_stop::none};error stop_error{};
  rs_local_domain_allowances allowances{};
  uint64_t revision{},leaves{},sites{},classes{},ports{},partitions{},contexts{};
  uint64_t logical_local_entries{},legacy_donors{},carrier_handles{},whole_backings{};
  uint64_t loci{},moves{},starts{},adoptions{},next_rng{},score{},ua{};
  uint64_t changed_parts{},new_contexts{},no_change{},outside_projections{},retired_ports{},retired_contexts{};
  uint64_t work{},copy_bytes{},domain_current_bytes{},domain_peak_bytes{},controller_current_bytes{};
  bool ready{},completed{},retained{},published{},cancelled{};
};
struct rs_local_locus_metrics {
  rs_locus_selection_metrics selection{};
  rs_local_spr_search_metrics search{};
  uint64_t initial_rng{},next_rng{},moves{},starts{},new_contexts{},changed_parts{},member_count{},score{},ua{};
  bool committed{},adopted{},outside_changed{},no_change{},detail_available{};
};
struct rs_local_domain_persistence_metrics {
  rs_local_domain_metrics domain{};
  rs_checkpoint_metrics carrier{};
  uint64_t work{},bytes{},identity_work{},value_work{},epoch_work{},rebuild_work{},copy_bytes{};
  bool attempted{},completed{},published{},restored{},cancelled{},temporary_created{},temporary_cleaned{};
};
// One additive structural language and completed-boundary acquisition epoch.
// Local entries are contextual/structural, never whole receipts. Only the
// current fully verified carrier can be returned as an owned whole witness.
// Imported raw BANK-primary alternatives outside the conditional PLAN are not
// retained. Old BANK/selected-whole APIs and formats remain unchanged.
class rs_local_domain {
  struct state;state* data_{};memory_budget* memory_{};
  friend struct rs_local_domain_access;
 public:
  rs_local_domain() noexcept=default;
  ~rs_local_domain();
  rs_local_domain(const rs_local_domain&)=delete;
  rs_local_domain& operator=(const rs_local_domain&)=delete;
  bool initialize(const rs_conditional_chart_builder& legacy,const rs_fold& carrier,
      uint64_t primary_cut,const uint64_t* protected_cuts,size_t protected_count,
      uint64_t seed,rs_locus_trajectory_limits,rs_local_domain_allowances,
      rs_local_domain_budgets,const load_options&,rs_local_domain_metrics&,error&) noexcept;
  // A bounded completed-locus prefix. Each committed boundary passes distinct
  // fresh round/final whole gates before publication. A failed later attempt
  // leaves that prior committed frontier usable and charges its actual work.
  // Valid no-growth/outside-language rows
  // still consume their ordinal, exact member exclusion and committed RNG.
  // Native WORK/P persist across calls and fresh-process restoration.
  rs_local_spr_outcome advance(uint64_t max_loci,rs_local_domain_metrics&,error&,ogi::stop_token={}) noexcept;
  bool inspect(rs_local_domain_metrics&,error&) const noexcept;
  bool inspect_locus(uint64_t,rs_local_locus_metrics&,error&) const noexcept;
  bool inspect_locus_member(uint64_t locus,uint64_t ordinal,uint64_t&,error&) const noexcept;
  bool inspect_changed_member(uint64_t locus,uint64_t part,uint64_t ordinal,uint64_t&,error&) const noexcept;
  bool changed_member_count(uint64_t locus,uint64_t part,uint64_t&,error&) const noexcept;
  const rs_fold* carrier_view(error&) const noexcept;
  const rs_conditional_chart_builder* language_view(error&) const noexcept;
  bool finish(rs_fold&,rs_local_domain_metrics&,error&) const noexcept;
  // Public persistence performs fresh source and fresh reload checks on the
  // current carrier; no local contribution may substitute a whole receipt.
  bool checkpoint(const char*,rs_checkpoint_budgets,memory_budget& io,
      rs_chart_persistence_limits,rs_local_domain_persistence_metrics&,error&) noexcept;
  bool restore(const char*,rs_local_domain_budgets,const load_options&,
      rs_checkpoint_budgets,memory_budget& io,rs_chart_persistence_limits,
      uint64_t& extra_persistence_work,rs_local_domain_persistence_metrics&,error&) noexcept;
  void reset() noexcept;
};
} // namespace ogi_phylo
