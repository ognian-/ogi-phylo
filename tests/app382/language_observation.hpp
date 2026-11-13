#pragma once
// Bounded App382 observation addendum. Existing literal/PLAN/math are held.
#include "integration_support.hpp"
namespace app382_language_observation {
namespace t=app382;namespace i=app382_integration;using namespace ogi_phylo;using namespace ogi_phylo::larch3;
inline void same(const rs_conditional_chart_metrics& a,const rs_conditional_chart_metrics& b){
 const uint64_t x[]{a.owner.version,a.owner.donors,a.owner.ports,a.owner.partitions,a.owner.options,a.owner.compiled_nodes,a.owner.compiled_partitions,a.owner.compiled_slots,a.owner.compiled_alternatives,a.owner.domain_current_bytes,a.owner.domain_peak_bytes,uint64_t(a.owner.ready),a.mandatory_ports,a.optional_ports,a.active_words,uint64_t(a.active_words_available)};
 const uint64_t y[]{b.owner.version,b.owner.donors,b.owner.ports,b.owner.partitions,b.owner.options,b.owner.compiled_nodes,b.owner.compiled_partitions,b.owner.compiled_slots,b.owner.compiled_alternatives,b.owner.domain_current_bytes,b.owner.domain_peak_bytes,uint64_t(b.owner.ready),b.mandatory_ports,b.optional_ports,b.active_words,uint64_t(b.active_words_available)};
 for(unsigned n=0;n<sizeof(x)/sizeof(x[0]);++n)A382(x[n]==y[n]);
}
inline void same(const rs_conditional_port_metrics& a,const rs_conditional_port_metrics& b){
 const uint64_t x[]{a.ordinal,a.carrier_preorder,a.carrier_cut,a.parent,a.depth,a.leaves,uint64_t(a.role),a.partitions,a.local_selectors,a.active_words,a.family_revision,a.compiled_revision,uint64_t(a.active_words_available)};
 const uint64_t y[]{b.ordinal,b.carrier_preorder,b.carrier_cut,b.parent,b.depth,b.leaves,uint64_t(b.role),b.partitions,b.local_selectors,b.active_words,b.family_revision,b.compiled_revision,uint64_t(b.active_words_available)};
 for(unsigned n=0;n<sizeof(x)/sizeof(x[0]);++n)A382(x[n]==y[n]);
}
inline void same_query(const rs_local_query_summary& a,const rs_local_query_summary& b){
 const auto& p=a.last;const auto& q=b.last;
 const uint64_t x[]{a.attempts,a.finished,a.failures,a.adoptions,a.work,p.ordinal,p.input_revision,p.result_revision,p.loci,p.before_work,p.after_work,p.work,p.before_total,p.before_ua,p.after_total,p.after_ua,p.candidate_total,p.candidate_ua,p.rank,uint64_t(p.outcome),uint64_t(p.stop),uint64_t(p.verified),uint64_t(p.rank_available),uint64_t(p.search_completed),uint64_t(p.optimal),uint64_t(p.adopted),uint64_t(p.cancelled)};
 const uint64_t y[]{b.attempts,b.finished,b.failures,b.adoptions,b.work,q.ordinal,q.input_revision,q.result_revision,q.loci,q.before_work,q.after_work,q.work,q.before_total,q.before_ua,q.after_total,q.after_ua,q.candidate_total,q.candidate_ua,q.rank,uint64_t(q.outcome),uint64_t(q.stop),uint64_t(q.verified),uint64_t(q.rank_available),uint64_t(q.search_completed),uint64_t(q.optimal),uint64_t(q.adopted),uint64_t(q.cancelled)};
 for(unsigned n=0;n<sizeof(x)/sizeof(x[0]);++n)A382(x[n]==y[n]);
}
struct observed {rs_conditional_chart_metrics language{};rs_conditional_port_metrics port{};};
inline void failure_preserves(workspace& w,rs_local_domain_handle h){error e{};rs_conditional_chart_metrics language{{11,13,17,19,23,29,31,37,41,43,47,true},53,59,61,true};const auto original=language;A382(!w.inspect_rs_local_domain_language(h,language,e));app382_language_observation::same(original,language);rs_conditional_port_metrics port{67,71,73,79,83,89,rs_conditional_port_role::optional,97,101,103,107,109,true};const auto saved=port;A382(!w.inspect_rs_local_domain_language_port(h,0,port,e));app382_language_observation::same(saved,port);}
inline void unavailable_port(workspace& w,rs_local_domain_handle h,uint64_t ordinal){error e{};rs_conditional_port_metrics port{67,71,73,79,83,89,rs_conditional_port_role::optional,97,101,103,107,109,true};const auto before=port;A382(!w.inspect_rs_local_domain_language_port(h,ordinal,port,e));app382_language_observation::same(before,port);}
inline uint64_t preorder(const rs_fold& f,uint64_t wanted){uint64_t next{},answer=t::none;const auto walk=[&](auto&& self,uint64_t id)->void{if(id==wanted)answer=next;++next;const auto* node=f.node(id);A382(node);if(node->logical_leaf==t::none){A382(node->partition_count==1);const auto* partition=f.partition(node->partitions_begin);A382(partition&&partition->slot_count==2);for(unsigned side=0;side<2;++side){const auto* slot=f.slot(partition->slots_begin+side);A382(slot&&slot->alternative_count==1);self(self,f.alternative(slot->alternatives_begin));}}};walk(walk,f.root());A382(answer!=t::none&&next==f.node_count());return answer;}
inline observed inspect(workspace& w,rs_local_domain_handle h,memory_budget& main,const t::literal& original,uint64_t minimum_words=1,const rs_local_domain_handle* stale=nullptr,const rs_fold* current=nullptr){
 // Only an empty foreign workspace is needed for the foreign-owner guard.
 memory_budget foreign_memory{16*t::mib};workspace foreign{foreign_memory,t::options()};error e{};
 resident_rs_local_domain_report before{},after{};A382(w.inspect_rs_local_domain(h,before,e));rs_local_trial_accounting trials_before{},trials_after{};A382(w.inspect_rs_local_domain_trials(h,trials_before,e));rs_local_query_summary query_before{},query_after{};A382(w.inspect_rs_local_query(h,query_before,e));
 const auto allocations=main.allocation_count(),copies=main.tracked_copy_bytes(),bytes=main.current(),peak=main.peak();observed out{};A382(w.inspect_rs_local_domain_language(h,out.language,e)&&w.inspect_rs_local_domain_language_port(h,0,out.port,e));
 A382(out.language.owner.ready&&out.language.owner.ports==1&&out.language.mandatory_ports==1&&!out.language.optional_ports&&out.language.active_words_available&&out.language.active_words>=minimum_words);
 A382(out.port.ordinal==0&&out.port.role==rs_conditional_port_role::mandatory&&out.port.leaves==original.part.count&&out.port.parent==t::none&&out.port.depth==1&&out.port.partitions&&out.port.local_selectors&&out.port.active_words_available&&out.port.active_words==out.language.active_words);
 A382(out.port.carrier_cut!=t::none&&out.port.carrier_cut<2*before.domain.leaves-1&&out.port.carrier_preorder>0&&out.port.carrier_preorder<2*before.domain.leaves-1);
 for(unsigned n=0;n<64;++n){rs_conditional_chart_metrics language{};rs_conditional_port_metrics port{};A382(w.inspect_rs_local_domain_language(h,language,e)&&w.inspect_rs_local_domain_language_port(h,0,port,e));app382_language_observation::same(out.language,language);app382_language_observation::same(out.port,port);}
 app382_language_observation::failure_preserves(w,{});auto alien=h;alien.owner=&foreign;app382_language_observation::failure_preserves(w,alien);app382_language_observation::failure_preserves(foreign,h);if(stale)app382_language_observation::failure_preserves(w,*stale);app382_language_observation::unavailable_port(w,h,1);app382_language_observation::unavailable_port(w,h,t::none);
 if(current){const auto cut=t::cut(*current,original.part);A382(cut==out.port.carrier_cut&&app382_language_observation::preorder(*current,cut)==out.port.carrier_preorder);}
 A382(w.inspect_rs_local_domain(h,after,e)&&w.inspect_rs_local_domain_trials(h,trials_after,e)&&w.inspect_rs_local_query(h,query_after,e));i::same(before.domain,after.domain);i::same(trials_before,trials_after);app382_language_observation::same_query(query_before,query_after);
 for(unsigned n=0;n<8;++n){const auto& a=before.budgets[n];const auto& b=after.budgets[n];A382(a.limit_bytes==b.limit_bytes&&a.current_bytes==b.current_bytes&&a.peak_bytes==b.peak_bytes&&a.scratch_peak_bytes==b.scratch_peak_bytes&&a.allocations==b.allocations&&a.tracked_copy_bytes==b.tracked_copy_bytes);}A382(main.allocation_count()==allocations&&main.tracked_copy_bytes()==copies&&main.current()==bytes&&main.peak()==peak);
 return out;
}
inline void same_shape(const observed& a,const observed& b){A382(a.language.owner.ports==b.language.owner.ports&&a.language.mandatory_ports==b.language.mandatory_ports&&a.language.optional_ports==b.language.optional_ports&&a.language.active_words_available==b.language.active_words_available&&a.language.active_words==b.language.active_words&&a.port.parent==b.port.parent&&a.port.depth==b.port.depth&&a.port.leaves==b.port.leaves&&a.port.role==b.port.role&&a.port.partitions==b.port.partitions&&a.port.local_selectors==b.port.local_selectors&&a.port.active_words_available==b.port.active_words_available&&a.port.active_words==b.port.active_words);}
} // namespace app382_language_observation
