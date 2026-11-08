#pragma once
#include <ogi/owned_object_array.hpp>
#include "rs_spr_internal.hpp"

namespace ogi_phylo::rs_spr_execution_detail {
enum class lane_status : uint8_t {pending,running,succeeded,failed};
// Presence is separate: a legitimate full-bit u64 subtotal is not a sentinel.
struct target_total {uint64_t value{};bool present{};};
// One synchronous immutable cut/tile lease. Shared frozen rows keep their
// original stride; lane-local numerical rows use their own private stride.
struct cut_plan {
  const rs_fold& source;
  const rs_context_detail::fixed_tree& whole;
  const buffer<uint64_t>& source_index;
  const buffer<uint64_t>& patch_index;
  const buffer<uint64_t>& path;
  const rs_context_detail::fixed_tree& residual;
  ogi::span<const rs_context_detail::message> frozen;
  ogi::span<const uint64_t> frozen_words,outside_words;
  ogi::span<const ogi::uint16_t> frozen_small,outside_small;
  uint64_t cut{},parent{},sibling{},bridge{},first{},width{};
};
struct lane {
  buffer<rs_context_detail::message> patched,incoming;
  buffer<rs_context_detail::cost_row> raw;
  buffer<target_total> totals;
  const cut_plan* plan{};
  uint64_t offset{},count{},stride{},limit{};
  rs_spr_metrics report{};
  error problem{};
  lane_status status{lane_status::pending};
  explicit lane(memory_budget& q) noexcept:patched{q,true},incoming{q,true},raw{q,true},totals{q,true}{}
  void run() noexcept;
};
struct job {
  lane* input{};uint64_t* active{};uint64_t* peak{};
  void run() noexcept;
};
struct context {
  sampling_executor& executor;
  rs_spr_execution_limits limits;
  rs_spr_execution_metrics& report;
  memory_budget& query;
  // Stable allocation diagnostics/provider context, retained through cleanup.
  error allocation_error{};
  ogi::owned_object_array<lane> lanes;
  uint64_t nodes{},width{},owned_bytes{},active{},peak{};
  buffer<job> jobs;
  context(sampling_executor& e,rs_spr_execution_limits l,rs_spr_execution_metrics& r,memory_budget& q) noexcept
    :executor{e},limits{l},report{r},query{q},jobs{q,true}{report.workers_requested=l.max_lanes;}
  ~context();
  context(const context&)=delete;
  context& operator=(const context&)=delete;
  context(context&&)=delete;
  context& operator=(context&&)=delete;
  static void* acquire(void*,size_t) noexcept;
  static void release(void*,void*) noexcept;
  void retire() noexcept;
};
}
