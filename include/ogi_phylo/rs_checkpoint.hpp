#pragma once
#include <ogi_phylo/rs_fold.hpp>
#include <ogi_phylo/save_native.hpp>

namespace ogi_phylo {
struct rs_checkpoint_budgets {
  memory_budget* writer{};memory_budget* reload_graph{};memory_budget* reload_fold{};memory_budget* query{};
};
struct rs_checkpoint_limits {
  rs_limits work{};
  uint64_t max_output_bytes{uint64_t{1}<<30},max_record_bytes{uint64_t{64}<<20};
  uint64_t max_nodes{100000000},max_edges{400000000};
  storage_backend storage{storage_backend::chain};ogi::stop_token cancellation{};
};
struct rs_checkpoint_metrics {
  // Construction/reload traversal only. Native encodes the resolved binary
  // topology, not an original normalization request or a grammar.
  rs_normalization normalization{rs_normalization::lexical_left_comb},reload_normalization{rs_normalization::lexical_left_comb};
  rs_status status{rs_status::unavailable};
  uint64_t nodes{},edges{},logical_leaves{},sites{},classes{},sparse_entries{},name_bytes{};
  uint64_t work{},plan_work{},write_work{},reload_work{},comparison_work{},topology_work{},verification_work{};
  uint64_t mapped_bytes{},reload_nodes{},reload_edges{};
  native_save_metrics wire{};rs_compat_metrics compatibility{};
  rs_score_metrics source_score{},reload_score{};
  bool attempted{},completed{},verified{},published{},cancelled{};
  // A private BANK receipt may replace only the source DP. source_score stays
  // unavailable/zero in that case; reload_score always describes an actual
  // fresh pass. Receipt work is a subset of comparison_work, not extra WORK.
  // Reused objective values are withdrawn on failure like fresh score values.
  uint64_t reused_source_total{},reused_source_ua{},source_receipt_work{};
  bool source_score_reused{};
};
// Verified process-persistent fixed-tree checkpoint; no fsync/crash-durability
// or grammar-resume claim. Plain native PB encodes one reference UA, canonical
// reference states and all full logical names/original terminal masks. Stored
// ancestral labels/weights/annotations are not an optimized-label witness.
// Writer walks sparse payload entries; existing reload/class construction may
// scan leaf/site columns. Its loader/finalization pass is separately bounded by
// bytes/records/nodes/edges and observes stop only around that existing call.
// Source and all four DISTINCT private budgets outlive this synchronous call.
// Only a verified owned temporary is linked to the exclusive final path;
// failures remove only this call's temporary and publish no scientific totals.
} // namespace ogi_phylo
