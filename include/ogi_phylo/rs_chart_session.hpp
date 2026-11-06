// Resident coherent chart search with bounded stepping and explicit ownership.
#pragma once
#include <ogi_phylo/rs_part_family.hpp>
#include <ogi_phylo/rs_chart_execution.hpp>
namespace ogi_phylo {
namespace rs_chart_execution_detail {struct context;}
namespace rs_chart_builder_detail {struct version;}
class rs_chart_builder;
enum class rs_chart_session_phase : uint8_t { unavailable,paused,complete,stopped,finished };
struct rs_chart_session_limits {
  rs_part_family_limits family{};
  uint64_t max_prefixes{100000},max_extra_witnesses{64};
};
struct rs_chart_session_metrics {
  rs_chart_session_phase phase{rs_chart_session_phase::unavailable};
  rs_chart_optimize_metrics search{};
  uint64_t work{},admission_work{}; // work = admission_work + search.work.
  uint64_t advances{},prefixes_completed{},next_depth{},next_ordinal{};
  uint64_t retained_budget{}; // 1 PRIMARY, 2 ALTERNATE; 0 unavailable.
};
struct rs_chart_persistence_limits {
  rs_limits work{100000000};
  uint64_t max_bytes{uint64_t{1}<<30},max_record_bytes{uint64_t{64}<<20};
  ogi::stop_token cancellation{};
};
struct rs_chart_persistence_metrics {
  rs_chart_session_metrics session{};
  rs_chart_session_limits search_limits{}; // Frozen values, cancellation empty.
  rs_chart_band band{};
  uint64_t work{},io_work{},identity_work{},structure_work{},rebuild_work{},verification_work{};
  uint64_t bytes{},mapped_bytes{},copy_bytes{},io_peak_bytes{},domain_peak_bytes{},query_peak_bytes{};
  uint64_t saved_domain_limit_bytes{},saved_query_limit_bytes{},primary_limit_bytes{},alternate_limit_bytes{};
  bool attempted{},completed{},published{},restored{},cancelled{},integrity_checked{},snapshot_matched{};
  bool temporary_created{},temporary_cleaned{};
};
// Serial coherent nested-chart DFS. DOMAIN/QUERY/PRIMARY/ALTERNATE and pinned
// backing budgets outlive the controller; output/observation owners also outlive
// returned aliases. No call-local options, token, diagnostics, executor, trace or
// row view survives a call. Old chart/SPR/bank APIs retain their contracts.
class rs_chart_session {
  friend class rs_chart_builder;
  struct state; state* state_{}; memory_budget* memory_{};
  bool begin_impl(const rs_fold&,const rs_fold* const*,size_t,rs_chart_band,
      const load_options&,memory_budget&,memory_budget&,memory_budget&,rs_chart_session_limits,
      rs_chart_session_metrics&,error&,rs_chart_execution_detail::context*,rs_chart_builder_detail::version* =nullptr,
      uint64_t* projection_work=nullptr,uint64_t* projection_copy_bytes=nullptr) noexcept;
  bool advance_impl(uint64_t,rs_chart_session_metrics&,error&,ogi::stop_token,
      rs_chart_execution_detail::context*) noexcept;
 public:
  rs_chart_session() noexcept;
  ~rs_chart_session();
  rs_chart_session(const rs_chart_session&)=delete;
  rs_chart_session& operator=(const rs_chart_session&)=delete;
  // ordered_sources/count are DONORS, excluding the separate carrier. The
  // exact identity vector is carrier0 followed by those N ordered donors.
  // Copies ordered source pins, selects the band and freshly verifies owned
  // identity before any bound authority. ROOT-bound closure is complete here.
  // PRIMARY.memory is required; all four budgets and backing owners are distinct.
  // Only scalar output configuration and explicit persistent budget refs persist.
  bool begin(const rs_fold& carrier,const rs_fold* const* ordered_sources,size_t count,
      rs_chart_band,const load_options& primary,memory_budget& alternate,
      memory_budget& domain,memory_budget& query,rs_chart_session_limits,
      rs_chart_session_metrics&,error&) noexcept;
  // Only independent pattern columns overlap. Executor and lane storage are
  // synchronous call borrows: join and deferred-frame drain precede return.
  // For max_lanes1 the executor is unused and may be default/unprepared.
  // Otherwise the caller prepares it with capacity >= max_lanes.
  bool begin_parallel(const rs_fold& carrier,const rs_fold* const* ordered_sources,size_t count,
      rs_chart_band,const load_options& primary,memory_budget& alternate,memory_budget& domain,memory_budget& query,
      rs_chart_session_limits,sampling_executor&,rs_chart_execution_limits,
      rs_chart_session_metrics&,rs_chart_execution_metrics&,error&) noexcept;
  // At most N COMPLETED nonroot prefix transactions, including any complete
  // exact-leaf emission/fresh whole verification before publication. The final
  // transaction also performs exhausted-frame unwind/completion before yielding.
  // Search WORK/prefix/witness ceilings never refuel; no mid-DP continuation.
  // 0 and inspect are pure; positive complete observes; stopped/finished reject.
  bool advance(uint64_t max_prefixes,rs_chart_session_metrics&,error&,ogi::stop_token={}) noexcept;
  bool advance_parallel(uint64_t max_prefixes,sampling_executor&,rs_chart_execution_limits,
      rs_chart_session_metrics&,rs_chart_execution_metrics&,error&,ogi::stop_token={}) noexcept;
  bool inspect(rs_chart_session_metrics&,error&) const noexcept;
  // Consumes the controller into an empty fold. Early/hard stops are honestly
  // incomplete; only ROOT-bound/exhausted DFS certifies this finite family.
  // Last verified incumbent is shared, never a provisional exact-row gain.
  bool finish(rs_fold&,rs_chart_session_metrics&,error&,ogi::stop_token={}) noexcept;
  // Save paused state, including a verified open root before any prefix. The
  // separate archive needs a matching ordered bank snapshot on restore.
  bool checkpoint(const char*,memory_budget& io,rs_chart_persistence_limits,
      rs_chart_persistence_metrics&,error&) const noexcept;
  // Exact original carrier/source identity and order, not handle generation.
  // Rebuild chart under persistence WORK, restore DFS without prefix replay,
  // reconstruct and freshly score incumbent, retire mapping, then publish.
  bool restore(const rs_fold& carrier,const rs_fold* const* ordered_sources,size_t count,
      const char*,const load_options& primary,memory_budget& alternate,
      memory_budget& domain,memory_budget& query,memory_budget& io,
      rs_chart_persistence_limits,rs_chart_persistence_metrics&,error&) noexcept;
  void reset() noexcept;
};
} // namespace ogi_phylo
