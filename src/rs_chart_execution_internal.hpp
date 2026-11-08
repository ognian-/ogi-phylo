#pragma once
#include <ogi_phylo/rs_chart_execution.hpp>
#include <ogi/owned_object_array.hpp>
#include "rs_envelope_internal.hpp"

namespace ogi_phylo::rs_chart_execution_detail {
enum class lane_status : uint8_t {pending,running,succeeded,failed};
// Caller-owned and preallocated before submission. Only this lane's kernel
// writes its buffers/counters; no allocator or shared budget runs on a worker.
struct lane {
  buffer<rs_envelope_detail::message> plane;
  buffer<rs_envelope_detail::cost_row> inside;
  const rs_fold* carrier{};const rs_tree* observed{};
  const rs_envelope_detail::query* grammar{};
  uint64_t first{},count{},stride{},limit{},work{},cells{};
  error problem{};lane_status status{lane_status::pending};
  explicit lane(memory_budget& owner) noexcept:plane{owner,true},inside{owner,true}{}
  void run() noexcept;
  static bool serial(const rs_fold&,const rs_tree&,const rs_envelope_detail::query&,
      uint64_t first,uint64_t count,uint64_t stride,buffer<rs_envelope_detail::message>&,
      buffer<rs_envelope_detail::cost_row>&,rs_envelope_detail::meter&,uint64_t&) noexcept;
};
struct job {
  lane* input{};uint64_t* active{};uint64_t* peak{};
  void run() noexcept;
};
// A stack borrow for one begin/advance call. Nothing here is kept by a chart
// controller or archive. Existing source/domain/grammar views survive join.
struct context {
  sampling_executor& executor;rs_chart_execution_limits limits;
  rs_chart_execution_metrics& report;memory_budget& query;
  // Stable callback context: query and this error slot outlive every bank.
  // The owner stores its provider facade by value, never a caller error borrow.
  error allocation_error{};
  ogi::owned_object_array<lane> lanes;
  uint64_t nodes{},width{},owned_bytes{};
  buffer<job> jobs;uint64_t active{},peak{};
  context(sampling_executor& e,rs_chart_execution_limits l,rs_chart_execution_metrics& r,memory_budget& q) noexcept
    :executor{e},limits{l},report{r},query{q},jobs{q,true}{report.workers_requested=l.max_lanes;}
  ~context();
  context(const context&)=delete;context& operator=(const context&)=delete;
  context(context&&)=delete;context& operator=(context&&)=delete;
  static void* acquire(void*,size_t) noexcept;
  static void release(void*,void*) noexcept;
  void retire() noexcept;
};
bool pass(context&,const rs_fold&,const rs_tree&,const rs_envelope_detail::query&,
    uint64_t root,uint64_t classes,uint64_t width,buffer<rs_envelope_detail::message>& serial_plane,
    buffer<rs_envelope_detail::cost_row>& serial_inside,rs_envelope_detail::meter&,
    uint64_t& total,uint64_t& tiles,uint64_t& classes_completed,uint64_t& node_class_cells) noexcept;
} // namespace ogi_phylo::rs_chart_execution_detail
