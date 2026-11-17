#pragma once
#include <ogi_phylo/rs_local_optimal_pool.hpp>
#include "rs_local_contributor_internal.hpp"

namespace ogi_phylo::rs_local_contributor_detail {
struct optimal_pool_port {
  // A synthetic whole-universe grammar envelope has one empty sentinel here;
  // it is not a real-part pool. The bank retains exact MODEL port indexing.
  range members{},envelope{};
  uint64_t inside_total{},words_enumerated{},domain_words{};
  bool domain_words_available{},optimal{},diversity_capped{};
};
struct optimal_pool_member {range word{},key{},rows{};};
// Every member is one complete coherent subtree across all classes. ROWS are
// raw root-state inside costs, without incoming/outside/UA edges. ENVELOPES
// are componentwise minima of retained members only: lower-bound data for the
// retained-pool domain only, never a full-grammar bound, independently realizable
// display or family objective. Full-grammar envelopes remain a separate tier.
struct optimal_display_pools {
  memory_budget& memory;
  buffer<optimal_pool_port> ports;
  buffer<optimal_pool_member> members;
  buffer<rs_conditional_chart_choice> words;
  buffer<uint64_t> keys;
  buffer<rs_context_detail::cost_row> rows,envelopes;
  explicit optimal_display_pools(memory_budget& m) noexcept
    :memory{m},ports{m,true},members{m,true},words{m,true},keys{m,true},rows{m,true},envelopes{m,true}{}
};
// All value coordinates borrow this frozen MODEL/CARRIER. Scratch and output
// are bounded by the existing caller providers. Actual completed evaluations
// remain observable after a failed prefix and must enter the owner's J ledger.
bool build_optimal_display_pools(const values&,const rs_fold&,optimal_display_pools&,
    memory_budget& scratch,rs_context_limits,rs_local_optimal_pool_limits,
    rs_local_optimal_pool_metrics&,error&) noexcept;
// Replace the complete subtree selection, clearing latent inactive digits.
// Other current selectors retain their exact choices. MEMBER is a global pool
// member index; the caller canonicalizes the resulting whole reached word.
bool apply_optimal_pool_member(const values&,const optimal_display_pools&,uint64_t port,
    uint64_t member,buffer<uint64_t>& selectors,rs_context_limits,metrics&,error&) noexcept;
} // namespace ogi_phylo::rs_local_contributor_detail
