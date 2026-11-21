#pragma once
#include <ogi_phylo/dag_fitch_chart.hpp>
#include <ogi_phylo/native_context_witness.hpp>
#include <ogi_phylo/fitch.hpp>
namespace ogi_phylo {
inline constexpr size_t native_context_joint_capacity=8;
enum class native_context_joint_stage : uint8_t {none,baseline,scaffold,active,profiles,chart,expansion,verification,publication,complete};
struct native_context_joint_policy {
  dag_fitch_chart_limits chart{};fitch_options assignment{.max_node_site_work=600000000000ULL};
  uint64_t max_active_nodes{32768},max_terminals{16384};
  uint64_t preparation_work{20000000000ULL},profile_work{2000000000ULL},expansion_work{600000000000ULL};
  uint64_t role_bytes{uint64_t{128}<<20},retained_bytes{uint64_t{256}<<20},aggregate_bytes{uint64_t{8}<<30};
};
struct native_context_joint_report {
  native_context_joint_stage stage{native_context_joint_stage::none};error deferred_error{};
  dag_fitch_chart_metrics chart{};dag_fitch_chart_witness_metrics materialization{};
  fitch_metrics baseline_assignment{},winner_assignment{};
  fitch_validation_metrics baseline_verification{},winner_verification{};
  uint64_t requested{},carriers[native_context_joint_capacity]{},source_nodes{},source_edges{},witness_nodes{},witness_edges{};
  uint64_t active_nodes{},terminals{},fixed_roots{},hidden_nodes{},original_classes{},active_classes{},active_columns{};
  // ACTIVE_BASELINE_COST is the weighted whole-W identity cost on the union
  // active columns; INACTIVE_COST=checked U minus that cost. FIXED_OFFSET adds
  // active fixed-terminal minima once. Reduced value excludes this offset;
  // chart root values and LIFTED_FAMILY_VALUE already include it.
  uint64_t active_baseline_cost{},inactive_cost{},fixed_offset{},baseline_total{},baseline_ua{},best_total{},best_ua{},lifted_family_value{},reduced_family_value{};
  // EXPANSION_WORK includes independently metered profile materialization,
  // whole generation/verification cells and map proof. Kernel chart.work stays
  // separate; profile emission never refills or consumes its captured allowance.
  // PRIVATE_PEAK_BYTES is a conservative sum of role peaks, not an observed
  // simultaneous peak. Saturated copy/peak sums are UINT64_MAX.
  uint64_t preparation_work{},profile_work{},expansion_work{},validation_ns{},reserved_bytes{},private_peak_bytes{},private_copy_bytes{},total_ns{};
  // Prepared calls keep score/UA but zero fresh baseline WORK/NS/counters.
  // The invocation/session receipt owns that actual cost once.
  bool baseline_check_reused{},shared_preparation_reused{};
  bool attempted{},baseline_verified{},scaffold_verified{},profiles_ready{},family_value_available{},family_value_exact{};
  bool reduced_family_value_available{},exact_nonwinner{},strict_winner{},expanded{},whole_verified{},published{},completed{},cancelled{},baseline_kept{};
  bool output_family_member_verified{},baseline_family_membership_available{},family_bound_available{};
};
// Conservative simultaneous LIMIT reservation:16 private roles, two retained
// whole checkpoints, and final output. Caller separately holds FAMILY/WITNESS.
// Positive finite caps; BYTES preserved on refusal. Preparation, profile
// construction, captured chart and expansion have independent limits. Reports grant no additional allowance.
bool native_context_joint_reservation(const native_context_joint_policy&,uint64_t output_limit,
    uint64_t& bytes,error&) noexcept;
// Exact affordable whole-FAMILY chart. ORIGINAL_W is an ordinary TREE; FAMILY
// is an ordinary whole DAG with identical original named leaf observations and
// reference; current admission is concrete singleton, singly named leaves.
// Given original-W carriers1..8 must be proper inner and pairwise
// disjoint; duplicate/ancestor/overlap rejects the entire request. Outside the
// specified incoming carrier groups, the literal fixed scaffold (including
// unary/n-ary paths) must match W. No payload-ID or deepest-LCA substitution.
// Every alternative inside each port remains available. Shape/ref/observation
// contradictions are hard failures, never useful checkpoint success.
//
// Maximal fixed off-port subtrees become PRIVATE typed min/mask responses;
// incoming unit edges/connectors/ordinary UA remain exact. No synthetic graph,
// taxon observation or contracted export is created. One offset accounts for
// inactive columns plus weighted active fixed-subtree minima; constants and
// carrier scores are never added twice. Inactive means every selected carrier
// is internally invariant at that ORIGINAL whole-W class, even when reference
// or exterior differs. Original column weights are retained exactly. Baseline
// costs are leaf-based optima, never stored input mutation-count sums.
// Bounds/value belong only to FAMILY.
//
// W is freshly assigned and independently verified before later bounded work.
// Resource caps/nonwinners preserve that owned baseline (earlier ties win).
// EXACT_NONWINNER requires completed exact FAMILY value>=checked baseline.
// A completed strict family winner is expanded through REAL FAMILY edges,
// freshly whole-assigned and independently verified at the lifted TOTAL.
// Actual UA is newly measured; offset/compact closure never supplies UA.
// Output is a fresh owned whole TREE. Baseline FAMILY membership is unproved
// unless explicitly established; its retention grants no FAMILY upper bound.
// True+PUBLISHED/WHOLE_VERIFIED grants output authority even when COMPLETED is
// false after a bounded refusal. Exact value and materialized whole receipts
// remain separate. False grants no output authority; partial output destroy-only.
// All graphs/providers are immutable and alive through the joined call; output
// and its provider are fresh/distinct. Private preparation retires before return.
// Policy.chart/call cancellation tokens must agree when both are nonempty.
// A conflict is a configuration refusal before report/output mutation.
bool run_native_context_joint_chart(const graph& family,const graph& original_w,
    const uint64_t* carriers,size_t count,graph& output,const load_options&,
    native_context_joint_policy,native_context_joint_report&,error&,ogi::stop_token={}) noexcept;
} // namespace ogi_phylo
