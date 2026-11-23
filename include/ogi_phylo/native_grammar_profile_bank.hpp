#pragma once
#include <ogi_phylo/native_grammar_patch.hpp>
#include <ogi_phylo/native_grammar_outside.hpp>

namespace ogi_phylo {
enum class native_grammar_profile_bank_stop : uint8_t {
 none,work_limit,product_limit,state_limit,memory_limit,cancelled,unsupported,invalid,stale
};
struct native_grammar_profile_bank_limits {
 uint64_t max_nodes{1000000},max_edges{4000000},max_patterns{1000000};
 uint64_t max_work{1000000000},max_products{1000000},max_states{1000000};
 uint64_t max_choices{4000000};
};
struct native_grammar_profile_bank_report {
 native_grammar_profile_bank_stop stop{native_grammar_profile_bank_stop::none};
 uint64_t patterns{},original_columns{},nodes{},edges{},pending_root{__UINT64_MAX__},pending_rows{};
 uint64_t attempts{},adoptions{},discards{},work{},products{},states{},active_states{},choices{},deduplicated{};
 uint64_t imported_nodes{},imported_rows{},reused_nodes{},composed_nodes{},composition_rows{};
 uint64_t cached_families{},family_hits{},family_profile_rows{};
 uint64_t preparation_work{},composition_work{},witness_work{},copy_bytes{};
 uint64_t trial_nonce{},trial_revision{},trial_rows{},trial_attempts{},trial_discards{};
 uint64_t trial_work{},trial_states{},trial_products{},trial_choices{},trial_composed_nodes{};
 uint64_t owner_current_bytes{},owner_peak_bytes{},scratch_current_bytes{},scratch_peak_bytes{},total_ns{};
 bool attempted{},initialized{},pending{},complete{},cancelled{},trial{},trial_complete{};
};
struct native_grammar_profile_bank_row {
 uint64_t ordinal{},state_id{},baseline{},child_choices{};
};
struct native_grammar_profile_bank_trial_row {uint64_t ordinal{},baseline{};};
struct native_grammar_profile_bank_witness_report {
 native_grammar_profile_bank_stop stop{native_grammar_profile_bank_stop::none};
 uint64_t edges{},work{},copy_bytes{};bool completed{},cancelled{};
};

// A finite cache for one immutable Base chart and one fixed actual edit port.
// Whole Base frontiers are imported lazily. Actual appended nodes are composed
// from complete actual child families using the existing binary Fitch kernel.
// A checked materialized candidate may carry up to three binary connector
// plans in child-before-parent order: one donor join, two legacy connectors,
// or three four-block connectors.
// Full-mask/minimum-aggregate-baseline dedup retains one exact derivation. Reused
// canonical nodes keep their COMPLETE cached frontier, including extra choices.
// Opt-in checked donor-root FAMILY_UNION recomposes both full enlarged actual
// child families, including their Cartesian extras. It stages a separate root
// frontier while preserving every historical row/derivation. Discard restores
// the old frontier; acceptance invalidates family caches containing that root.
// Unrelated caches and immutable Base remain unchanged. No extraction, terminal
// observation plane, cold chart or synthetic future IDs.
//
// Base/observations/chart remain immutable/alive through reset. Current is Base
// or the last accepted candidate; only the checked patch-preparation owner's
// single-port literal-prefix outputs are admitted. Nodes depending on the edited
// parent cannot be imported from Base. This leaves cached regional families
// unchanged across cumulative port additions. Owner/scratch differ from graph
// and Base-chart providers and each other. Numeric limits are positive finite,
// captured once and cumulative, including discarded prefixes. State/choice
// admission counters never refill when discarded storage is reclaimed.
// MAX_CHOICES also bounds cached family/member/profile-index slots and
// staged containing-root cache-invalidation slots. Cached-family/state
// counters remain lifetime admissions after invalidation. Commit writes are
// prepaid; discard does not refund those choices/work. Exhausting either state
// or choice storage reports STATE_LIMIT. COPY_BYTES includes
// explicit descriptor/profile/choice payloads and provider growth copies.
//
// prepare_pending may return true/incomplete at a numerical cap; only COMPLETE
// certifies the entire pending root profile function. No resumable refill or
// root-score authority is implied. Allocation/cancellation/invalid/stale errors
// return false. A partial root row still describes a real attained derivation.
// Acceptance allocates nothing and must follow successful structural adoption;
// retire previous only after both owners and any repair chart adopt candidate.
// Preparation, current and candidate remain live immutable borrows throughout
// pending pricing/copying. The preparation may adopt immediately before bank
// acceptance; other receipt revocation makes pending accessors refuse. Cleanup
// via discard_pending remains available even after receipt revocation.
//
// A checked preparation trial can be priced before a Source graph is built.
// Its up to three typed binary joins use this same full original basis and
// COMPLETE reused canonical frontiers. A reused ENLARGED root instead composes
// complete old/requested family unions, full-mask/minimum-baseline deduplicated
// before the binary Cartesian product. Supported represented donor self-joins
// may be priced as demand seeds using their full reused root frontier.
// Trial masks/minimum baselines are numeric
// functions only: no trial record enters an actual Source-node frontier or
// grants an actual edge, witness or acceptance ID. Lifetime work/product/state/
// choice caps include trials and never refill on discard. There is no promotion.
// Each retained numeric binary candidate, including a cheaper replacement,
// charges one state and two operand-choice slots. Trial counters include actual
// Base imports and stable family-cache preparation performed during that call.
// prepare_trial uses the same true/incomplete numerical-cap convention; only
// TRIAL_COMPLETE certifies the entire numeric root function. Caps remain terminal.
// Trial access binds the exact preparation owner/current/revision/nonce. Build
// or any lease revocation makes access refuse; discard_trial still cleans up.
// Copy a complete function before build, explicitly discard the bank trial,
// then independently prepare_pending and compare the complete actual function.
class native_grammar_profile_bank {
 struct state;state* state_{};memory_budget* memory_{};
 public:
 native_grammar_profile_bank() noexcept=default;
 ~native_grammar_profile_bank();
 native_grammar_profile_bank(const native_grammar_profile_bank&)=delete;
 native_grammar_profile_bank& operator=(const native_grammar_profile_bank&)=delete;
 bool initialize(const graph& base,const graph& observations,const dag_fitch_chart&,
  native_grammar_port,memory_budget& owner,memory_budget& scratch,native_grammar_profile_bank_limits,
  native_grammar_profile_bank_report&,error&,ogi::stop_token={}) noexcept;
 bool prepare_trial(const graph& current,const native_grammar_patch_preparation&,
  memory_budget& scratch,native_grammar_profile_bank_report&,error&,
  ogi::stop_token={},uint64_t max_call_work=__UINT64_MAX__) noexcept;
 void discard_trial() noexcept;
 bool inspect_trial_row(uint64_t ordinal,native_grammar_profile_bank_trial_row&,error&) const noexcept;
 // Pure bounded numeric copies; failure preserves cells/copied. No Source IDs.
 bool copy_trial_profile(uint64_t row,uint64_t first_pattern,dag_fitch_chart_profile_cell*,
  size_t capacity,size_t& copied,error&) const noexcept;
 bool prepare_pending(const graph& current,const graph& candidate,
  const native_grammar_patch_preparation&,memory_budget& scratch,
  native_grammar_profile_bank_report&,error&,ogi::stop_token={},uint64_t max_call_work=__UINT64_MAX__) noexcept;
 bool accept_pending(const graph& candidate,error&) noexcept;
 void discard_pending() noexcept;
 bool inspect(native_grammar_profile_bank_report&,error&) const noexcept;
 bool inspect_pending_row(uint64_t ordinal,native_grammar_profile_bank_row&,error&) const noexcept;
 // Pure bounded copies; failure preserves cells/copied, first==end is valid.
 // Masks/B cover the exact full original Base basis, excluding any UA closure.
 bool copy_pending_profile(uint64_t row,uint64_t first_pattern,dag_fitch_chart_profile_cell*,
  size_t capacity,size_t& copied,error&) const noexcept;
 // Fresh independently owned regional actual-candidate Source edge IDs. No
 // registered parent->root attachment is included. Traverses compact cached
 // choices and historical Base states only for the selected row. Output is
 // unchanged on failure; returned IDs can outlive bank/Base if the matching
 // owned candidate is retained. Providers are distinct and positive finite.
 // Work shares captured MAX_WORK; MAX_CALL_WORK only narrows this call.
 bool copy_pending_edges(uint64_t row,memory_budget& output_owner,memory_budget& scratch,
  buffer<uint64_t>& output,native_grammar_profile_bank_witness_report&,error&,
  ogi::stop_token={},uint64_t max_call_work=__UINT64_MAX__) noexcept;
 void reset() noexcept;
};
} // namespace ogi_phylo
