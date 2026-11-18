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
// The same ancestor patch without reloading immutable local inside rows.
bool patch(const cut_plan&,uint64_t,uint64_t,numeric_buffers,
    rs_context_detail::meter&,rs_local_spr_score_metrics&) noexcept;
bool target_cost(const cut_plan&,uint64_t,uint64_t,numeric_buffers,
    uint64_t&,rs_context_detail::meter&,rs_local_spr_score_metrics&) noexcept;
struct batch_cut {
  uint64_t cut{},target_first{};
  ogi::span<const uint64_t> path,targets;
  ogi::span<const uint8_t> patched;
};
// One to eight cut rows; every span is immutable and coordinator-owned until
// all lanes join, disjoint from lane numeric buffers and mutable subtotals.
struct batch_plan {
  const rs_fold& source;const rs_context& context;
  const rs_context_detail::fixed_tree& tree;
  ogi::span<const batch_cut> cuts;
  uint64_t first{},columns{},target_count{};
  ogi::span<const uint64_t> global_classes{};bool indexed{};
  ogi::span<const uint64_t> enter{},leave{};
  // Exact unit-edge response minimum + ALL minimizing states. The scalar
  // offset is retained; consumers expand all four conditional costs. Raw
  // capacity alone is not ready: current-cut preparation must finish first.
  ogi::span<rs_context_detail::message> outside{};
};
bool prepare_outside(const batch_plan&,const cut_plan&,uint64_t,uint64_t,numeric_buffers,
    rs_context_detail::meter&,rs_local_spr_score_metrics&) noexcept;
bool target_prepared(const batch_plan&,const cut_plan&,uint64_t,uint64_t,numeric_buffers,
    uint64_t&,rs_context_detail::meter&,rs_local_spr_score_metrics&) noexcept;
// Reusable outside-response planes for one to eight cuts. Stable view copies
// borrow them until scalar return or every job joins. Keep their owners out of
// the legacy lane/job/context records.
struct batch_scratch {
  memory_budget& memory;error allocation_error{};
  buffer<rs_context_detail::message> serial;
  ogi::owned_object_array<buffer<rs_context_detail::message>> outside;
  ogi::owned_object_array<batch_plan> views;
  uint64_t nodes{},width{},metadata_capacity_bytes{};
  explicit batch_scratch(memory_budget& q) noexcept:memory{q},serial{q,true}{}
  batch_scratch(const batch_scratch&)=delete;
  batch_scratch& operator=(const batch_scratch&)=delete;
  void retire_lanes() noexcept;
};
// initialize starts/zeros exactly target_count scalar subtotal lifetimes in
// prepared raw slots; otherwise that prefix is already initialized. Every
// subtotal store is metered and counted in batch.copy_bytes. No provider is
// touched here. target_rows counts a target's complete lease contribution;
// it is not a full original-class candidate completion.
bool numeric_batch(const batch_plan&,uint64_t offset,uint64_t columns,numeric_buffers,
    ogi::span<uint64_t> totals,bool initialize,rs_context_detail::meter&,rs_local_spr_score_metrics&) noexcept;
bool observe_batch(rs_local_spr_batch_metrics&,const rs_local_spr_batch_metrics&,error&) noexcept;

enum class lane_status : uint8_t {pending,running,succeeded,failed};
struct lane {
  buffer<rs_context_detail::message> compact;
  buffer<rs_context_detail::cost_row> raw,frozen,prune;
  buffer<uint64_t> totals;
  const cut_plan* plan{};
  const batch_plan* batch{};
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
  // Batch jobs/subtotals reserve raw trivial slots. Coordinator/lane meters
  // start their live prefixes; legacy banks retain their sized-buffer route.
  uint64_t nodes{},width{},target_capacity{},jobs_live{},active{},peak{};
  context(pool& p,memory_budget& q,rs_spr_execution_metrics& r) noexcept
    :runtime{p},scratch{q},report{r},jobs{q,true}{}
  context(const context&)=delete;context& operator=(const context&)=delete;
  // Coordinator-only, after every submitted job joined. These do not drain
  // an executor or race input reuse; retirement first disarms borrowed views.
  void retire() noexcept;
  bool prepare(uint64_t,uint64_t,error&,uint64_t targets=0) noexcept;
};
// One compiled numerical leaf serves both serial calls and private lanes.
bool execute_tile(context*,const cut_plan&,numeric_buffers,buffer<uint64_t>&,
    rs_context_detail::meter&,rs_local_spr_score_metrics&,uint64_t* completed_targets=nullptr) noexcept;
bool execute_batch(context*,const batch_plan&,numeric_buffers,buffer<uint64_t>&,
    batch_scratch&,rs_context_detail::meter&,rs_local_spr_score_metrics&,uint64_t* completed_targets=nullptr) noexcept;
// Optional call-borrowed coordinator-only observations. The caller passes a
// counter ONLY on its final active-class tile; workers never see this pointer.
// A target counts after its actual last global subtotal/reduction store even
// if a later target/stop fails. Null preserves legacy metrics/WORK/selection.
} // namespace ogi_phylo::rs_local_spr_execution_detail
