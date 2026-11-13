#pragma once
#include "rs_local_contributor_search.hpp"
#include "rs_local_endpoint_context_internal.hpp"
#include <ogi_phylo/rs_local_refinement.hpp>
#include <ogi_phylo/rs_local_prepared_refinement.hpp>
namespace ogi_phylo::rs_local_refinement_detail {
struct prepared_search;
enum class spr_scan_result : uint8_t {improving_cut,exhausted,yielded,interrupted,invalid};
// Reservation only: actual captures/exports debit their executed prefixes.
inline constexpr uint64_t terminal_capture_work=32,terminal_export_work=64;
bool observe_spr_metrics(rs_local_prepared_spr_metrics&,const rs_local_prepared_spr_metrics&,error&) noexcept;
struct prepared_search_metrics {
  rs_local_refinement_record start[8]{};
  // WORK and numerical-cell counters describe this call. Search/start/trial
  // counters are cumulative so a later failure cannot hide completed work.
  uint64_t work{},node_class_cells{},edge_class_cells{},tiles{};
  uint64_t starts_started{},starts_completed{},active_start{},retained{};
  uint64_t candidates_scored{},seed_evaluations{},accepted_nni{},accepted_spr{};
  uint64_t spr_improving_prefixes{};
  // Actual component deltas for this call; the domain accumulates them once.
  rs_local_prepared_spr_metrics spr{};
  bool next_spr{},completed{},cancelled{},ready{};
};
struct access {
  struct kernel;
  static bool initialize(rs_local_spr&,const rs_context&,const uint64_t*,size_t,
      const rs_local_contributor_detail::endpoint&,memory_budget&,memory_budget&,rs_local_spr_limits,
      rs_local_spr_preparation_metrics&,error&) noexcept;
  static bool search(rs_local_spr&,const rs_local_endpoint_detail::context_profile&,
      rs_local_refinement_limits,rs_local_contributor_detail::collection&,
      rs_local_refinement_metrics&,rs_local_refinement_record&,error&) noexcept;
  static bool generate(rs_local_spr&,rs_local_refinement_seed,const buffer<uint64_t>& basis_key,
      buffer<uint64_t>& generated_key,memory_budget&,rs_context_limits,
      rs_local_refinement_record&,uint64_t& work,bool& cancelled,error&) noexcept;
  static bool begin_prepared(rs_local_spr&,const rs_local_endpoint_detail::context_profile&,
      const rs_local_prepared_start*,size_t,rs_local_prepared_limits,memory_budget&,
      const rs_local_contributor_detail::terminal_bank*,bool capture_terminals,
      prepared_search*&,prepared_search_metrics&,error&) noexcept;
  static bool prepared_terminal(const prepared_search&) noexcept;
  static bool advance_prepared(prepared_search&,rs_local_prepared_quantum,uint64_t remaining_joint_trials,
      rs_context_limits,prepared_search_metrics&,error&) noexcept;
  static bool export_prepared(prepared_search&,rs_local_contributor_detail::collection&,
      rs_context_limits,prepared_search_metrics&,error&) noexcept;
  static bool export_terminals(prepared_search&,rs_local_contributor_detail::terminal_bank&,
      rs_context_limits,prepared_search_metrics&,error&) noexcept;
  static uint64_t prepared_retirement_work(const prepared_search&) noexcept;
  static void retire_prepared_terminals(prepared_search&) noexcept;
  static void destroy_prepared(prepared_search*&) noexcept;
};
}
