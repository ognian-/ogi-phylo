#pragma once
#include <ogi_phylo/native_context_witness.hpp>
#include <ogi_phylo/rs_tree.hpp>

namespace ogi_phylo::native_context_detail {
struct context_work {
  uint64_t limit;uint64_t& spent;error& problem;ogi::stop_token stop;
  bool limited{};
  bool account(uint64_t amount) noexcept;
  bool take(uint64_t amount=1) noexcept;
};
text_ref context_name(const graph&,uint64_t) noexcept;
bool compare_context_text(const graph&,text_ref,const graph&,text_ref,int&,context_work&) noexcept;
bool prepare_context_observations(const graph&,memory_budget& owner,memory_budget& scratch,
    native_context_witness_limits,rs_tree&,buffer<uint64_t>& logical,buffer<uint64_t>& sorted,
    native_context_witness_report&,error&,ogi::stop_token) noexcept;
struct witness_data {
  const graph& whole;memory_budget& owner;
  rs_tree observations{};
  buffer<uint64_t> logical,sorted,parent,depth,counts;
  native_context_witness_report report{};uint64_t max_nodes{};bool ready{};
  witness_data(const graph&,memory_budget&) noexcept;
  bool initialize(memory_budget&,native_context_witness_limits,error&,ogi::stop_token) noexcept;
  bool find_leaf(const graph&,uint64_t,uint64_t&,context_work&) const noexcept;
  bool match_clade(const graph&,memory_budget&,uint64_t,uint64_t&,uint64_t&,error&,ogi::stop_token) const noexcept;
  bool match_clade(const graph&,uint64_t,memory_budget&,uint64_t,uint64_t&,uint64_t&,error&,ogi::stop_token) const noexcept;
};
} // namespace ogi_phylo::native_context_detail
