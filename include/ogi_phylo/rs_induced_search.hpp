#pragma once
#include <ogi_phylo/rs_induced_grammar.hpp>
namespace ogi_phylo {
enum class rs_induced_search_stop : uint8_t {none,prefix_limit,objective_limit};
struct rs_induced_search_limits {
  rs_context_limits kernel{};
  uint64_t max_prefixes{100000},max_objectives{100000};
};
struct rs_induced_search_metrics {
  rs_compat_metrics compatibility{};
  uint64_t members{},classes{},nodes{},edges{},prefixes{},objectives{},objectives_completed{},pruned{},branches{};
  uint64_t identities{},classes_completed{},mask_lookups{},node_class_cells{},word_count{};
  uint64_t work{},compatibility_work{},context_work{},search_work{},copy_bytes{};
  uint64_t baseline_total{},candidate_total{},best_total{};
  rs_induced_search_stop stop{rs_induced_search_stop::none};
  bool attempted{},completed{},optimal{},censored{},candidate_available{},improved{},cancelled{},root_cut{};
};
// Exact F(S,E0)={CURRENT} union {splice(CURRENT,CUT,T): T in GRAMMAR}.
// CUT is an actual proper
// fixed binary clade, with members exactly GRAMMAR.members() in GLOBAL ranks.
// E0 is this one actual exterior, with labels free. All original observations
// must match exactly. F need not be a subset of the old whole language.
// Reached CHOICE alternatives use source order; PRODUCT children use canonical
// minimum-rank order. Partial-choice classwise minima are bounds, never witness
// endpoints. Ties retain the first completely scored NONIDENTITY endpoint,
// including neutral/worse ones useful for structural enrichment. Exact canonical
// topology equality excludes current identity. Pruning uses candidate_total
// only after a nonidentity candidate exists. best_total=min(baseline,candidate).
// OUT is the induced S-tree key (exactly GRAMMAR.members(), not the ambient or
// spliced whole tree). It is rebound to OUTPUT: canonical preorder
// (0,GLOBAL rank)/(1,0) pairs.
// OUTPUT/SCRATCH differ from each other and all grammar/source/current providers.
// Temporary owners retire before return. Positive finite WORK, max_classes,
// max_prefixes/max_objectives and tile_classes1..64 are required; DP is serial.
// OBJECTIVES increments before the first class of every admitted complete
// assignment, including failed prefixes; OBJECTIVES_COMPLETED counts full ones.
// PREFIXES counts admitted partial assignments. A prefix/objective cap returns
// true with censored and completed=false; candidate_available may be false.
// Exhaustion yields completed+optimal (possibly all identity/no candidate).
// Other failures, including WORK/cancellation, clear output and objective
// totals/flags, preserving actual paid prefixes. candidate_total uses all
// original weighted classes and the real exterior closure. It grants no UA,
// whole verified bound, adoption or J credit; the consumer charges OBJECTIVES
// and independently materializes/verifies the whole.
bool rs_induced_search_context(const rs_induced_grammar&,const rs_fold& current,
    uint64_t cut,memory_budget& output,memory_budget& scratch,rs_induced_search_limits,
    buffer<uint64_t>& out,rs_induced_search_metrics&,error&) noexcept;
// Full-universe counterpart: exact family {CURRENT} union GRAMMAR with its
// original reference-UA closure once. GRAMMAR.members must be the full ambient
// GLOBAL universe. OUT is a coherent whole-tree key. All contextual-search
// funding, nonidentity retention, censor/failure and no-whole-receipt laws hold;
// ROOT_CUT identifies this scope. A consumer still materializes/rescores TOTAL/UA.
bool rs_induced_search_whole(const rs_induced_grammar&,const rs_fold& current,
    memory_budget& output,memory_budget& scratch,rs_induced_search_limits,
    buffer<uint64_t>& out,rs_induced_search_metrics&,error&) noexcept;
}
