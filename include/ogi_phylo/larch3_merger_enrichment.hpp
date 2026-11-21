#pragma once
#include <ogi_phylo/larch3_workspace.hpp>
#include <ogi_phylo/native_enrichment_admission.hpp>

namespace ogi_phylo::larch3 {
struct resident_ordinary_best_report {
  uint64_t baselines_seen{},endpoints_seen{},replacements{},total{},actual_ua{},stage{},sample_id{};
  uint64_t checkpoint_limit_bytes{},reserved_bytes{},clone_ns{};
  native_dag_chart_budget checkpoints[2]{},query{};
  error problem{};bool available{},from_endpoint{},from_incumbent{},incumbent_verified{},failed{};
};
// Producer work and post-producer admission have separate finite policies.
// Ordinary merge prefixes remain retained on producer/snapshot failure, as in
// the existing producer API. PUBLISHED alone grants the paired named outputs.
// Admission's last-round diagnostics are candidate-scoped; they are current
// output steering only when retained_next_steering_ready is explicitly true.
struct resident_merger_enrichment_report {
  automatic_round_options producer_policy{};
  native_enrichment_admission_policy policy{};
  resident_merger_auto_rounds_report producer{};
  resident_ordinary_best_report keeper{};
  native_enrichment_admission_report admission{};
  native_enrichment_checkpoint_session_report checkpoint_session{};
  uint64_t checkpoint_calls_before{},checkpoint_work_before{},checkpoint_generation_before{};
  bool checkpoint_session_created{},checkpoint_session_supplied{},checkpoint_session_observed{};
  native_dag_chart_budget snapshot{},family{},best{};
  uint64_t start{},count{},merger_generation{},snapshot_limit_bytes{},original_reference_id_bytes{},reserved_bytes{},private_reserved_bytes{},total_ns{};
  uint32_t family_slot{__UINT32_MAX__},best_slot{__UINT32_MAX__};
  uint32_t incumbent_slot{__UINT32_MAX__};uint64_t incumbent_generation{};
  uint64_t family_generation{},best_generation{};
  bool attempted{},producer_completed{},snapshot_available{},handoff_attempted{},published{},completed{},incumbent_supplied{},reference_identity_preserved{};
};
} // namespace ogi_phylo::larch3
