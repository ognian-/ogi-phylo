#pragma once
#include <ogi_phylo/rs_local_spr.hpp>
#include <ogi_phylo/sampling.hpp>
#include <ogi/owned_object_array.hpp>
#include "rs_context_internal.hpp"

namespace ogi_phylo::rs_local_spr_execution_detail {
struct cut_plan {
  const rs_fold& source;
  const rs_context& context;
  const rs_context_detail::fixed_tree& tree;
  ogi::span<const uint64_t> path;
  ogi::span<const uint8_t> patched;
  ogi::span<const uint64_t> targets;
  uint64_t cut{},first{},columns{};
  // An indexed empty map is distinct from the contiguous full-class control.
  ogi::span<const uint64_t> global_classes{};
  bool indexed{};
};
struct numeric_buffers {
  buffer<rs_context_detail::message>& compact;
  buffer<rs_context_detail::cost_row>& raw;
  buffer<rs_context_detail::cost_row>& frozen;
  buffer<rs_context_detail::cost_row>& prune;
  uint64_t stride{},offset{};
};
bool close_context(const rs_context_detail::cost_row&,const rs_context_row&,
    uint64_t&,rs_context_detail::meter&) noexcept;
bool freeze(const cut_plan&,uint64_t,uint64_t,numeric_buffers,
    rs_context_detail::meter&,rs_local_spr_score_metrics&) noexcept;
bool tile(const cut_plan&,uint64_t,uint64_t,numeric_buffers,
    rs_context_detail::meter&,rs_local_spr_score_metrics&) noexcept;
bool target_cost(const cut_plan&,uint64_t,uint64_t,numeric_buffers,
    uint64_t&,rs_context_detail::meter&,rs_local_spr_score_metrics&) noexcept;

enum class lane_status : uint8_t {pending,running,succeeded,failed};
struct lane {
  buffer<rs_context_detail::message> compact;
  buffer<rs_context_detail::cost_row> raw,frozen,prune;
  buffer<uint64_t> totals;
  const cut_plan* plan{};
  uint64_t offset{},count{},stride{},limit{};
  rs_local_spr_score_metrics report{};error problem{};
  lane_status status{lane_status::pending};
  explicit lane(memory_budget& q) noexcept
    :compact{q,true},raw{q,true},frozen{q,true},prune{q,true},totals{q,true}{}
  void run() noexcept;
};
struct job {
  lane* input{};uint64_t* active{};uint64_t* peak{};
  void run() noexcept;
};
// One existing executor per outer call, reused across a trajectory's loci.
// Workers borrow immutable inputs; only the coordinator owns provider contexts.
struct pool {
  memory_budget& controller;sampling_executor executor;
  uint32_t requested{},capacity{};
  uint64_t owned_bytes{},stack_bytes{};
  bool attempted{},prepared{},fallback{};
  explicit pool(memory_budget& budget) noexcept:controller{budget}{}
  pool(const pool&)=delete;pool& operator=(const pool&)=delete;
  bool ensure(uint32_t,uint64_t,error&) noexcept;
};
struct context {
  pool& runtime;memory_budget& scratch;rs_spr_execution_metrics& report;
  error allocation_error{};
  ogi::owned_object_array<lane> lanes;buffer<job> jobs;
  uint64_t nodes{},width{},active{},peak{};
  context(pool& p,memory_budget& q,rs_spr_execution_metrics& r) noexcept
    :runtime{p},scratch{q},report{r},jobs{q,true}{}
  context(const context&)=delete;context& operator=(const context&)=delete;
  void retire() noexcept;
  bool prepare(uint64_t,uint64_t,error&) noexcept;
};
// One compiled numerical leaf serves both serial calls and private lanes.
bool execute_tile(context*,const cut_plan&,numeric_buffers,buffer<uint64_t>&,
    rs_context_detail::meter&,rs_local_spr_score_metrics&) noexcept;
} // namespace ogi_phylo::rs_local_spr_execution_detail
