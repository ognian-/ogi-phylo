#pragma once
#include "rs_local_contributor_internal.hpp"

namespace ogi_phylo::rs_local_contributor_detail {
enum class endpoint_stage_phase : uint8_t {endpoint_binding,projection,merge};
// All callbacks and their context are borrowed only for this synchronous call.
// LIMITS is read afresh before each fixed phase; ABSORB receives actual work
// even when that phase fails. Reservations and outer accounting stay caller
// policy. No callback, source pin, splice or query-owned view escapes.
struct endpoint_stage_control {
  void* context{};
  rs_context_limits (*limits)(void*) noexcept{};
  bool (*absorb)(void*,uint64_t work,bool cancelled) noexcept{};
  void (*phase)(void*,endpoint_stage_phase,bool completed) noexcept{};
};
struct endpoint_stage_selection {
  uint64_t root{none};
  buffer<rs_conditional_chart_choice>* word{};
  memory_budget* owner{};
};
struct endpoint_stage_metrics {
  uint64_t work{},splice_work{};
  uint64_t new_contexts{},retired_ports{},retired_contexts{};
  metrics projection{},merge{};
  endpoint_stage_phase phase{endpoint_stage_phase::endpoint_binding};
  bool phase_completed{},completed{},cancelled{};
};
// Ordered enrichment after exact optional-ancestor reification. CHANGED uses the
// INPUT model's port ordinals. Counts describe additions above the normalized
// input and retired active definitions; retirement does not discard displays.
bool merge_endpoint_values(const values&,const values&,values&,memory_budget&,rs_context_limits,
    metrics&,buffer<uint64_t>&,bool&,uint64_t& new_contexts,uint64_t& retired_ports,
    uint64_t& retired_contexts,error&,endpoint_stage_selection selection={}) noexcept;
// Transport one fixed reached selector tree, without enumerating its grammar.
// ROOT names the old input port; NONE means the whole fixed outside. Exact
// concrete subtree membership binds target references, even where the input
// omitted an inactive optional definition. Each choice matches one complete
// target product row. OUT is increasing by target port and changes on success.
bool rebind_selected_word(const values&,uint64_t root,ogi::span<const rs_conditional_chart_choice>,
    const values&,buffer<rs_conditional_chart_choice>&,memory_budget& word_owner,
    memory_budget& query,rs_context_limits,metrics&,error&) noexcept;
// Stage one complete endpoint contribution into fresh OUT under OUT.memory.
// MODEL/CARRIER/ENDPOINT remain immutable; QUERY owns the lexical splice and
// projection scratch. OUT, CHANGED_PORTS and optional selected WORD remain
// private/destructible on failure. The caller alone publishes/switches models.
// This structural operation computes no numerical objective or J credit.
bool stage_endpoint(const values& model,const rs_fold& carrier,uint64_t cut,const endpoint&,
    values& out,memory_budget& query,buffer<uint64_t>& changed_ports,bool& outside_changed,
    endpoint_stage_control,endpoint_stage_metrics&,error&,
    endpoint_stage_selection selection={}) noexcept;
}
