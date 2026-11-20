#pragma once
#include <ogi_phylo/native_context_witness.hpp>
namespace ogi_phylo {
inline constexpr size_t native_context_family_capacity=8;
struct native_context_family_part {uint64_t carrier{};const graph* local_family{};};
struct native_context_compose_limits {
  uint64_t max_nodes{1000000},max_edges{4000000},max_work{1000000000};
};
enum class native_context_compose_stop : uint8_t {none,work_limit,memory_limit,cancelled,invalid,unsupported};
struct native_context_family_part_report {
  uint64_t carrier{},local_nodes{},local_edges{},local_roots{},local_leaves{},removed_nodes{},work{};
  bool matched{};
};
struct native_context_compose_report {
  native_context_compose_stop stop{native_context_compose_stop::none};
  native_context_family_part_report parts[native_context_family_capacity]{};
  uint64_t requested{},matched{},source_nodes{},source_edges{},scaffold_nodes{},scaffold_edges{};
  uint64_t local_nodes{},local_edges{},output_nodes{},output_edges{},output_mutations{},output_alleles{};
  // COPY_BYTES is UINT64_MAX when either provider counter was/is saturated.
  uint64_t work{},preflight_work{},emission_work{},copy_bytes{},validation_ns{},finalization_ns{},total_ns{};
  uint64_t query_entry_bytes{},query_exit_bytes{},query_peak_bytes{},output_current_bytes{},output_peak_bytes{};
  bool attempted{},preflight_complete{},emitted{},validated{},completed{},cancelled{};
  bool whole_score_available{},source_bound_available{};
};
// One ordinary WHOLE fixed-scaffold grammar; no scoring/Fitch or implicit
// selection. Every local UA-root alternative is spliced into its original
// incoming carrier group. Full local alternatives/shared descendants and the
// unchanged unary/n-ary exterior are retained. Internal labels become reference
// states; terminal names/absolute observations and the whole reference are
// copied from the immutable prepared original witness. Local synthetic UA is
// discarded. Arbitrary supplied families need not contain the old subtree.
//
// Each local family is finalized ordinary reference-UA with exactly ONE
// nonempty child group; any number of complete root alternatives is retained.
// Its internal edges keep local weights; each root edge keeps its local weight
// and takes the original incoming carrier group. No weighted-score claim.
// Given proper unary carriers retain their specified incoming attachment;
// matching never substitutes a deeper same-leafset LCA.
// 1..8 pieces: proper inner carriers with at least two and fewer than all whole
// leaves, exact local named-leaf/genome/reference equality, pairwise DISJOINT.
// Duplicate/ancestor/overlapping requests refuse the ENTIRE call, never select
// a subset. All matching, overlap and aggregate shape/cap checks precede output
// mutation. Semantic graph validation/finalization are separately timed and
// bounded by finite graph/provider caps, outside this cumulative WORK counter.
//
// SHARED/whole/all families remain immutable and alive through this call. QUERY
// differs from all input/preparation/output providers; output/provider are fresh
// and distinct from all input/preparation providers. Output owns all bytes and
// genomes after success, surviving retirement of every input/preparation. Finite
// positive limits/provider caps required; graph caps bound each input and output.
// WORK covers the whole actual prefix,
// never refills per piece, including failed/cancelled prefixes. Configuration
// refusal preserves report/output; admitted failure has COMPLETED false, leaves
// any partial output safely destructible and grants no family authority.
// COMPLETED means validated grammar construction only. No whole TOTAL/UA,
// baseline inclusion, original-Source membership, lower bound or optimum claim.
bool compose_native_context_families(const native_context_witness& shared,
    const native_context_family_part* parts,size_t count,graph& output,const load_options&,
    memory_budget& query,native_context_compose_limits,native_context_compose_report&,
    error&,ogi::stop_token={}) noexcept;
} // namespace ogi_phylo
