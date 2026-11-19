#pragma once

#include <ogi_phylo/spr.hpp>
#include "working_fitch_sparse_internal.hpp"

namespace ogi_phylo::working_fitch_detail {

// Ordinary TOTAL optimizer. Limits are caller-owned remaining traversal
// allowance, never replenished by a source change or an index promotion.
// The owner admits original concrete A/C/G/T leaf observations before using
// this ordinary index. Internal optimum masks remain1..15; this interface does
// not silently project ambiguous original observations to chosen labels.
// Synchronous, nonmutating eligibility on this exact CURRENT tree. No borrow
// escapes search_source. False return is an actual error, not an excluded pair.
// A mutable caller WORK meter requires serial invocation or disjoint lanes.
struct source_search_domain {
  void* context{};
  bool (*admit)(void*,uint64_t source,uint64_t destination,bool& eligible,error&) noexcept{};
};
struct source_search_limits {
  uint64_t radius{2},max_pairs{__UINT64_MAX__},strict_upper{};
  // Explicit domain extension: canonical B is a proper source ancestor,
  // d(src,B)<=radius, and its incoming edge is split. Excludes the real root,
  // UA and the removed binary parent. Lateral d<=radius+1 is unchanged.
  bool include_ancestors{};
  // Default eligibility is TOTAL<strict_upper. A bounded pulse instead admits
  // TOTAL<=strict_upper; it must not reuse a strict no-gain source proof.
  bool allow_equal{};
  // Equal-current-score representatives use a deterministic seeded rank of
  // (source,destination), then ID. Strict improvements retain TOTAL/ID order.
  uint64_t selection_seed{};
  // Explicit deterministic endpoint-generation policy; ordinary pulses keep
  // their seeded equal-ceiling representatives unless this is requested.
  bool equal_ties_by_id{};
  // With a domain, max_pairs counts admitted pairs; excluded traversal still
  // invokes/charges the caller's predicate. Bulk region credits are disabled.
  source_search_domain domain{};
  // Optional exact current proper ancestor of src. Stop lateral ascent here
  // and exclude its incoming edge from ancestor destinations. All descendants
  // keep ordinary radius/pair bounds; no exterior destination is enumerated.
  uint64_t inside_root{spr_no_id};
};
struct source_search_result {
  uint64_t src{spr_no_id},dst{spr_no_id},lca{spr_no_id},total{};
  uint64_t forest_total{},pairs_considered{},pairs_invalid{},pairs_exact{},pairs_pruned{};
  // Logical pairs include collectively proved regions. These expose actual
  // skipped legal destination scoring separately from invalid bridge roots.
  uint64_t regions_pruned{},pairs_region_skipped{};
  // Actual key probes after the existing D-subset-S shortcut, SEARCH only.
  uint64_t site_response_hits{},site_response_misses{};
  uint64_t domain_checks{},pairs_filtered{};
  // FOUND is one exact TOTAL, not UA or a committed/current witness. A partial
  // source may retain it; every acceptance requires fresh current revalidation.
  // In allow_equal mode an equal-ceiling result is one seeded representative
  // of this visited source domain/prefix, never a uniform global neutral draw.
  bool found{},forest_ready{},source_pruned{},completed{},cancelled{},limit_reached{};
};

// Borrow only until the synchronous publication helper returns. No ordering of
// row_to_node is promised after promotion; traverse TREE for parent-first work.
// node_to_row stores row+1, or0 for an absent/inactive stable node ID. Cell.site
// is an index in sites, not an original genomic position. Hidden support cells
// whose output mask equals the reference are not an output mutation.
struct sparse_publication_view {
  const working_tree* tree{};
  const graph* source{};
  const void* owner{};
  uint64_t epoch{},total{},ua_score{};
  ogi::span<const uint64_t> row_to_node{},node_to_row{};
  ogi::span<const int32_t> sites{};
  const sparse_support* support{};
};

} // namespace ogi_phylo::working_fitch_detail
