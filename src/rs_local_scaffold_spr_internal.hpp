#pragma once
#include "rs_local_scaffold_response_internal.hpp"

namespace ogi_phylo::rs_local_scaffold_detail {
struct spr_pair {uint64_t cut{none},target{none};};
// Invocation-owned topology only. Exact atom groups are rebound on CURRENT
// topology; indices and Euler intervals never retain authority across moves.
struct spr_geometry {
  memory_budget& memory;
  buffer<uint64_t> order,enter,leave,protected_ancestor,atom_leaf,leaf_count;
  explicit spr_geometry(memory_budget& m) noexcept
    :memory{m},order{m,true},enter{m,true},leave{m,true},protected_ancestor{m,true},atom_leaf{m,true},leaf_count{m,true}{}
  bool initialize(ogi::span<const node>,uint64_t atoms,ogi::span<const uint64_t> groups,
      uint64_t group_count,uint64_t group_words,rs_context_detail::meter&) noexcept;
  bool legal(uint64_t cut,uint64_t target) const noexcept;
  bool matches(ogi::span<const node> tree) const noexcept {return tree_.data==tree.data&&tree_.size()==tree.size();}
 private:
  ogi::span<const node> tree_{};
};
// Capture exact source-bound tagged clades once as owned atom bit sets. OUT
// is fresh; returned groups use ceil(atoms/64) words, in tagged-node order.
bool capture_spr_groups(ogi::span<const node>,ogi::span<const uint8_t> protected_nodes,
    uint64_t atoms,buffer<uint64_t>& out,uint64_t& group_count,
    memory_budget& owner,memory_budget& scratch,rs_context_detail::meter&) noexcept;
// Both none is identity canonicalization. Otherwise prune/suppress/regraft
// exactly one legal rooted pair, then canonicalize by minimum real global atom
// rank and BFS-reindex root zero. Atom IDs remain local and are never ranks.
// OUT uses SCRATCH and must not alias the borrowed input tree.
bool spr_candidate(ogi::span<const node>,spr_pair,ogi::span<const uint64_t> atom_minimum,
    buffer<node>& out,memory_budget& scratch,rs_context_detail::meter&) noexcept;
struct spr_cut_metrics {uint64_t completed_pairs{},completed_objectives{};};
struct spr_pair_sink {
  void* context{};
  bool (*completed)(void*,uint64_t,uint64_t,score,rs_context_detail::meter&) noexcept{};
};
// One complete cut: O(A*C) numerical work and O(A) mutable class-local rows,
// plus caller-owned SCRATCH target aggregates. Atom response rows are atom-major
// C. Targets are distinct legal current node indices, in caller scan order.
// Identity is optional (only the first cut of a neighborhood needs it). Every
// complete objective is counted even if a later target/store/cancellation fails.
bool evaluate_spr_cut(const rs_fold&,const rs_context&,const rs_local_endpoint_detail::context_profile&,
    ogi::span<const node>,const spr_geometry&,ogi::span<const atom_response>,uint64_t classes,
    uint64_t cut,ogi::span<const uint64_t> targets,bool include_identity,
    buffer<score>& totals,score& identity,spr_cut_metrics&,memory_budget& scratch,
    rs_context_detail::meter&,const spr_pair_sink* observations=nullptr) noexcept;
}
