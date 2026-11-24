#pragma once
#include <ogi_phylo/native_grammar_literal.hpp>
#include <ogi_phylo/leaf_set.hpp>
#include <ogi/fallible_sort_u64.hpp>

namespace ogi_phylo::native_literal_detail {
inline constexpr uint64_t none=native_grammar_literal_none;
inline bool finite(uint64_t n) noexcept {return n&&n!=none;}
inline uint64_t smaller(uint64_t a,uint64_t b) noexcept {return a<b?a:b;}
inline void accumulate(uint64_t& into,uint64_t value) noexcept {
  if(into==none||value==none||!checked_add(into,value,into))into=none;
}
struct group {uint64_t parent{},clade{},begin{},count{};leaf_set_handle leaves{};};
struct shape {
  const graph* source{};
  buffer<leaf_set_handle> leaves;
  buffer<uint64_t> offsets,sorted;
  buffer<group> groups;
  buffer<uint8_t> reached;
  explicit shape(memory_budget& memory) noexcept:
    leaves{memory},offsets{memory},sorted{memory},groups{memory},reached{memory}{}
};
struct facts {
  memory_budget& owner;
  const graph* current{};
  memory_budget* current_memory{};
  uint64_t source_nodes{},source_edges{},source_root{};
  native_grammar_literal_limits limits{};
  native_grammar_literal_preparation_report metrics{};
  storage_pool pool;
  leaf_set_store sets;
  buffer<uint64_t> names,owners;
  buffer<leaf_set_handle> blocks;
  shape actual;
  explicit facts(memory_budget& memory) noexcept:
    owner{memory},names{memory},owners{memory},blocks{memory},actual{memory}{}
};
struct work {
  facts& f;error& problem;ogi::stop_token stop;
  native_grammar_literal_refusal* refusal{};
  uint64_t before{},limit{};bool cancelled{};native_grammar_patch_stop reason{};
  work(facts& value,error& e,ogi::stop_token token,uint64_t call,
       native_grammar_literal_refusal* why=nullptr) noexcept:
    f{value},problem{e},stop{token},refusal{why},before{value.metrics.work},
    limit{smaller(call,value.limits.max_work-value.metrics.work)}{}
  bool take(uint64_t n=1) noexcept {
    if(stop.stop_requested()){
      cancelled=f.metrics.cancelled=true;reason=native_grammar_patch_stop::cancelled;
      return fail(problem,errc::resource_limit,f.metrics.work,"literal operation cancelled");
    }
    const auto used=f.metrics.work-before;
    if(used>limit||n>limit-used){reason=native_grammar_patch_stop::work_limit;if(refusal)*refusal=native_grammar_literal_refusal::capacity;
      return fail(problem,errc::resource_limit,f.metrics.work,"literal WORK allowance exhausted");}
    f.metrics.work+=n;return true;
  }
  bool invalid(uint64_t at,const char* text) noexcept {
    reason=native_grammar_patch_stop::invalid;if(refusal)*refusal=native_grammar_literal_refusal::incompatible_region;
    return fail(problem,errc::invalid_graph,at,text);
  }
  bool unsupported(uint64_t at,const char* text,native_grammar_literal_refusal why) noexcept {
    reason=native_grammar_patch_stop::unsupported;if(refusal)*refusal=why;return fail(problem,errc::unsupported,at,text);
  }
  bool capacity(uint64_t at,const char* text,native_grammar_patch_stop why=native_grammar_patch_stop::output_limit) noexcept {
    reason=why;if(refusal)*refusal=native_grammar_literal_refusal::capacity;
    return fail(problem,errc::resource_limit,at,text);
  }
};
inline int base(uint8_t c) noexcept {
  switch(c){case 'A':case 'a':return 0;case 'C':case 'c':return 1;
    case 'G':case 'g':return 2;case 'T':case 't':return 3;default:return -1;}
}
inline uint64_t copy_delta(memory_budget& a,uint64_t before_a,memory_budget& b,uint64_t before_b) noexcept {
  const auto ac=a.tracked_copy_bytes(),bc=b.tracked_copy_bytes();uint64_t sum{};
  if(ac==none||bc==none||ac<before_a||bc<before_b||!checked_add(ac-before_a,bc-before_b,sum))return none;
  return sum;
}
bool frame(const graph&,facts&,work&) noexcept;
bool input_ready(const graph&,uint64_t,uint64_t,bool,memory_budget&,work&) noexcept;
bool initialize_names(facts&,work&) noexcept;
bool build_shape(const graph&,uint64_t,shape&,memory_budget&,work&) noexcept;
bool same_partition(const shape&,uint64_t,const shape&,uint64_t,work&) noexcept;
bool same_genome(const graph&,uint64_t,const graph&,uint64_t,bool&,work&) noexcept;
bool canonical_unique(const graph&,const shape&,memory_budget&,work&) noexcept;
bool ancestors(const graph&,uint64_t,buffer<uint8_t>&,memory_budget&,work&) noexcept;
bool checked_port(const graph&,facts&,native_grammar_literal_port,uint64_t&,work&) noexcept;
bool edge_present(const graph&,uint64_t,uint64_t,uint64_t,bool&,work&) noexcept;
struct match_row {uint64_t target{},first{},count{};};
struct membership {
  const shape& source;const shape& target;
  buffer<match_row> rows;
  buffer<uint64_t> first,count,choices,target_order;
  buffer<uint8_t> targets;
  membership(const shape& s,const shape& t,memory_budget& m) noexcept:
    source{s},target{t},rows{m},first{m},count{m},choices{m},target_order{m},targets{m}{}
  bool initialize(work&) noexcept;
  bool find(uint64_t,uint64_t,uint64_t&,work&) const noexcept;
  bool witness(uint64_t,uint64_t,buffer<uint64_t>&,memory_budget&,work&) const noexcept;
};
} // namespace ogi_phylo::native_literal_detail
namespace ogi_phylo {
struct native_grammar_literal_preparation::state {
  native_literal_detail::facts value;
  explicit state(memory_budget& memory) noexcept:value{memory}{}
};
}
