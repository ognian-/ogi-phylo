#pragma once
#include <ogi_phylo/sampling.hpp>

namespace ogi_phylo {
struct diverse_sampling_options {
  memory_budget* memory{}; // Private controller, distinct from SOURCE/outputs.
  load_options graphs{};  // memory is null or the controller; actual UA inherited.
  uint64_t seed{1979}, start{}, pool_size{20}, requested_trees{1}, keep_target{};
  uint64_t working_bytes{uint64_t{128}<<20}, score_bytes{uint64_t{128}<<20};
  uint64_t aggregate_owned_bytes{uint64_t{4}<<30};
  fitch_options algorithm{};
  ogi::stop_token cancellation{};
};
struct diverse_sampling_job {
  graph* output{};
  load_options options{}; // Fresh output, distinct private persistent budget.
  uint64_t logical_id{}, pool_index{}, fitch_score{}, total_rf{};
  uint64_t minimum_rf_to_selected{}, sum_rf_to_selected{};
  bool complete{};
  sampling_metrics sampling{};
  fitch_metrics reassignment{};
  fitch_validation_metrics validation{};
};
struct diverse_budget_metrics {
  uint64_t limit_bytes{}, current_bytes{}, peak_bytes{}, scratch_peak_bytes{}, allocations{}, tracked_copy_bytes{};
};
struct diverse_sampling_report {
  bool attempted{}, completed{}, cancelled{};
  uint64_t requested_trees{}, pool_size{}, effective_keep{}, sampled{}, unique_topologies{}, duplicates{};
  uint64_t retained{}, selected{}, completed_outputs{}, shortfall{}, cutoff_score{};
  uint64_t fitch_evaluations{}, fitch_completed{}, regenerations{}, topology_comparisons{}, pair_evaluations{};
  uint64_t clade_records{}, aggregate_reserved_bytes{}, total_ns{};
  mutation_record_report preparation{};
  diverse_budget_metrics controller{}, working{}, score{};
  errc problem{errc::none}; uint64_t problem_offset{};
};

// Exactly pool_size LOCAL stored-record-optimal draws, never retry-until-unique.
// Unique nonempty primary leaf names define taxa. Topology is the sorted
// MULTISET of internal non-real-root descendant clades (unary repeats retained).
// Pair RF is its nonnegative multiset symmetric difference, distinct from the
// all-non-UA occurrence-pair RF objective. Earliest logical ID represents each
// duplicate. Fresh Fitch ranks unique candidates; KEEP0 means max(2K,20), with
// all cutoff ties included. Pick first by total RF, then max minimum to selected,
// sum to selected and earliest ID. No NxN distance matrix is retained.
// Native K=requested_trees is caller-planned, without a four-output cap.
// capacity>=K; every first-K destination is fresh with a distinct budget.
// Cheap options/span/role errors preserve report/jobs. Accepted work resets
// scalar outcomes; failure may retain completed/destroy-only caller outputs.
// All transient owners retire on return. Successful shortfall selects fewer
// than K unique trees; remaining outputs stay fresh. Selected IDs regenerate
// through sampler/Fitch/verification. Outputs retain SOURCE leaf genomes,
// weights/taxa/payload and actual UA, with fresh Fitch-assigned ancestral
// genomes/mutations. SOURCE and its budget stay immutable/live through the call;
// no source/query/plan borrow survives in completed outputs. Reports/jobs must
// not overlap inputs, each other, or borrowed owner payloads.
bool extract_diverse_trees(const graph&,const diverse_sampling_options&,
                          diverse_sampling_job*,size_t capacity,diverse_sampling_report&,error&) noexcept;
} // namespace ogi_phylo
