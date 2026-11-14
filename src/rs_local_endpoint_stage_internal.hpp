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
  metrics projection{},merge{};
  endpoint_stage_phase phase{endpoint_stage_phase::endpoint_binding};
  bool phase_completed{},completed{},cancelled{};
};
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
