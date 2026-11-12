#pragma once
#include "rs_local_contributor_domain_internal.hpp"
#include "rs_local_contributor_search.hpp"

namespace ogi_phylo::rs_local_contributor_detail {
struct refinement_call_budget {
  uint64_t entry_spent{},operation_limit{},max_classes{},tile_classes{};
  bool acquisition_attempt{};
};
struct contribution_stage {
  values model;rs_conditional_chart_builder language;
  buffer<uint64_t> changed_keys;
  buffer<rs_conditional_chart_choice> words[16];
  rs_score_metrics winner{},round{},final{};
  uint64_t new_contexts{},retired_ports{},retired_contexts{},whole_backings{},target{},capture_root{none};
  bool changed{},outside_changed{},adopted{};
  explicit contribution_stage(rs_local_domain_budgets b) noexcept
    :model{*b.domain},changed_keys{*b.scratch,true}{
    for(auto& word:words)word=buffer<rs_conditional_chart_choice>{*b.controller,true};
  }
};
bool merge_with_selection(const values&,const values&,values&,memory_budget&,rs_context_limits,
    metrics&,buffer<uint64_t>&,bool&,uint64_t root,buffer<rs_conditional_chart_choice>&,memory_budget& word_owner,error&) noexcept;
bool identity_word(const values&,uint64_t,buffer<rs_conditional_chart_choice>&,
    memory_budget& word_owner,memory_budget&,rs_context_limits,metrics&,error&,
    const rs_conditional_chart_choice* root_choice=nullptr) noexcept;
} // namespace ogi_phylo::rs_local_contributor_detail
