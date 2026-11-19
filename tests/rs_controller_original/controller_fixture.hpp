#pragma once
#include "domain_fixture.hpp"
#include <ogi_phylo/rs_local_session.hpp>
namespace controller_original {
namespace b=app386;namespace m=app385_oracle;using namespace ogi_phylo;
inline const char* phase="controller Original setup";
[[noreturn]] inline void fail(const char* x,int n){::fprintf(stderr,"Controller Original:%d %s phase=%s\n",n,x,phase);::abort();}
#define ACONT(x) do{if(!(x))::controller_original::fail(#x,__LINE__);}while(false)
inline bool good(bool ok,const error& e,const char* at){return b::admitted(ok,e,at);}
inline b::literal coupled(unsigned changed=0){
 b::literal out{true};out.whole={};out.input={};out.whole.leaves=out.whole.count=out.input.leaves=10;out.input.patterns=3;
 out.input.weights[0]=2;out.input.weights[1]=1;out.input.weights[2]=6;out.input.reference[0]=1;out.input.reference[1]=0;out.input.reference[2]=3;
 for(unsigned l=0;l<10;++l){out.whole.nodes[l].leaf=int(l);out.input.masks[l][0]=2;out.input.masks[l][1]=1;out.input.masks[l][2]=4;}
 int parts[2]{};for(unsigned p=0;p<2;++p){const auto a=int(1+4*p);for(unsigned q=0;q<4;++q)out.input.masks[a+int(q)][0]=out.input.masks[a+int(q)][1]=uint8_t(q<2?1:2);
  parts[p]=(changed&(1u<<p))?b::join(out.whole,a+2,b::join(out.whole,a+3,b::join(out.whole,a,a+1))):b::join(out.whole,a,b::join(out.whole,a+1,b::join(out.whole,a+2,a+3)));
 }
 const auto outside=b::join(out.whole,0,9);out.whole.root=b::join(out.whole,b::join(out.whole,parts[0],parts[1]),outside);
 out.part_roots[0]=parts[0];out.part_roots[1]=parts[1];out.part_roots[2]=parts[0];out.primary_root=parts[0];for(auto& p:out.protected_roots)p=outside;
 const auto score=m::whole(out.whole,out.input);ACONT(score.ua==6&&score.total==(changed==3?13:changed?15:14));return out;
}
inline b::literal fair(){
 b::literal out{true};out.whole={};out.input={};out.whole.leaves=out.whole.count=out.input.leaves=20;out.input.patterns=2;
 out.input.weights[0]=3;out.input.weights[1]=5;out.input.reference[0]=0;out.input.reference[1]=3;
 for(unsigned l=0;l<20;++l){out.whole.nodes[l].leaf=int(l);out.input.masks[l][0]=1;out.input.masks[l][1]=8;}
 const auto build=[&](auto&& self,int first,int last)->int{if(first==last)return first;const auto middle=(first+last)/2;const auto left=self(self,first,middle),right=self(self,middle+1,last);return b::join(out.whole,left,right);};const int at=build(build,1,19);out.whole.root=b::join(out.whole,at,0);
 out.part_roots[0]=at;out.part_roots[1]=20;out.part_roots[2]=20;out.primary_root=at;for(auto& p:out.protected_roots)p=20;
 ACONT(m::whole(out.whole,out.input).total==0);return out;
}
inline uint64_t fair_mask(unsigned ordinal){ACONT(ordinal<18);const auto source=fair();return b::members(source.whole,int(20+ordinal));}
struct setup {
 b::literal source;bool is_fair{};memory_budget carrier_memory{64*b::mib},chart_memory{64*b::mib},scratch{64*b::mib};rs_fold carrier{};b::donor_owner donors[2]{};rs_conditional_chart_builder chart{};b::roles memory{};rs_local_domain owner{};
 explicit setup(bool many=false):source{many?fair():coupled()},is_fair{many}{
  b::build(carrier,carrier_memory,source);rs_conditional_port_spec plan[18]{};size_t count{};const rs_fold* pointers[2]{};
  if(many){count=18;for(unsigned p=0;p<18;++p)plan[p]={b::cut(carrier,fair_mask(p)),rs_conditional_port_role::mandatory};}
  else{count=2;for(unsigned p=0;p<2;++p){plan[p]={b::cut(carrier,b::members(source.whole,source.part_roots[p])),rs_conditional_port_role::mandatory};const auto literal=coupled(1u<<p);b::build(donors[p].value,donors[p].memory,literal);pointers[p]=&donors[p].value;}}
  error e{};rs_conditional_chart_update_metrics cm{};rs_part_family_limits family{};family.kernel=b::calls();ACONT(good(chart.initialize(carrier,many?nullptr:pointers,many?0:2,plan,count,{2,100},chart_memory,scratch,family,cm,e),e,"Original chart"));
  const uint64_t protection=b::cut(carrier,b::members(source.whole,source.protected_roots[0]));rs_local_domain_metrics dm{};
  ACONT(good(owner.initialize(chart,carrier,b::cut(carrier,b::members(source.whole,source.primary_root)),&protection,1,947,domain_original::policy(),b::allowances(),memory.budgets(),memory.output(),dm,e),e,"Original controller owner"));
 }
 void retire_sources(){chart.reset();b::old::retire(carrier);for(auto& donor:donors)b::old::retire(donor.value);}
 ~setup(){owner.reset();retire_sources();ACONT(memory.empty()&&!carrier_memory.current()&&!chart_memory.current()&&!scratch.current());for(const auto& donor:donors)ACONT(!donor.memory.current());}
};
inline rs_local_session_limits limits(bool tiers=false){
 rs_local_session_limits out{};out.repartition.family=rs_local_repartition_family::current_tree;out.kernel=b::calls();out.local.kernel=b::calls();out.ordinary.kernel=b::calls();out.ordinary.ordinary.max_node_site_work=1000000;out.ordinary.ordinary.numeric_source_removal=true;out.ordinary.ordinary.numeric_source_work=b::work;
 out.ordinary.radius=100;out.ordinary.pair_cap=1000;out.ordinary.neutral=2;out.ordinary.improving=2;out.ordinary.cumulative.max_rounds=128;out.ordinary.cumulative.max_retained=128;
 out.repartition.kernel=b::calls();out.repartition.enrichment.kernel=b::calls();out.seam.search.kernel=b::calls();out.tuples.kernel=b::calls();out.tuples.pool={4096,16,100000};out.family.family.kernel=b::calls();
 out.starts=1;out.perturbation_depth=0;out.max_enrichment_passes=1;out.max_part_rounds=1;out.max_quanta=8;out.spr_cuts=64;out.max_trials=100000;out.seed=947;
 out.repartition_enabled=tiers;out.seams_enabled=tiers;out.joint_search=tiers;return out;
}
inline rs_local_session_metrics session(const rs_local_domain& owner){rs_local_session_metrics x{};error e{};ACONT(owner.inspect_session(x,e));return x;}
inline rs_local_trial_accounting trials(const rs_local_domain& owner){rs_local_trial_accounting x{};error e{};ACONT(owner.inspect_trials(x,e));return x;}
inline void no_refill(const rs_local_domain_metrics& a,const rs_local_domain_metrics& z){ACONT(a.allowances.work_limit==z.allowances.work_limit&&a.allowances.persistence_limit==z.allowances.persistence_limit&&z.allowances.work_spent>=a.allowances.work_spent&&z.allowances.persistence_spent>=a.allowances.persistence_spent&&z.allowances.work_spent<=z.allowances.work_limit&&z.allowances.persistence_spent<=z.allowances.persistence_limit);}
inline void fixed_kernel(const rs_context_limits& a,const rs_context_limits& z){ACONT(a.work.max_work==z.work.max_work&&a.max_classes==z.max_classes&&a.tile_classes==z.tile_classes&&!a.cancellation.stop_possible()&&!z.cancellation.stop_possible());}
inline void fixed_prepared(const rs_local_prepared_limits& a,const rs_local_prepared_limits& z){fixed_kernel(a.kernel,z.kernel);ACONT(a.max_neighborhoods==z.max_neighborhoods&&a.max_spr_escapes==z.max_spr_escapes&&a.retain==z.retain&&a.spr_policy==z.spr_policy);}
inline void fixed(const rs_local_session_limits& a,const rs_local_session_limits& z){
 fixed_kernel(a.kernel,z.kernel);fixed_prepared(a.local,z.local);fixed_kernel(a.ordinary.kernel,z.ordinary.kernel);fixed_kernel(a.repartition.kernel,z.repartition.kernel);fixed_prepared(a.repartition.enrichment,z.repartition.enrichment);fixed_kernel(a.seam.search.kernel,z.seam.search.kernel);fixed_kernel(a.tuples.kernel,z.tuples.kernel);fixed_kernel(a.family.family.kernel,z.family.family.kernel);
 ACONT(a.max_trials==z.max_trials&&a.starts==z.starts&&a.perturbation_depth==z.perturbation_depth&&a.max_enrichment_passes==z.max_enrichment_passes&&a.max_part_rounds==z.max_part_rounds&&a.max_quanta==z.max_quanta&&a.spr_cuts==z.spr_cuts&&a.seed==z.seed&&a.repartition_enabled==z.repartition_enabled&&a.seams_enabled==z.seams_enabled&&a.joint_search==z.joint_search);
 ACONT(a.ordinary.proposal_policy==z.ordinary.proposal_policy&&a.ordinary.radius==z.ordinary.radius&&a.ordinary.pair_cap==z.ordinary.pair_cap&&a.ordinary.neutral==z.ordinary.neutral&&a.ordinary.improving==z.ordinary.improving&&a.ordinary.cumulative.max_rounds==z.ordinary.cumulative.max_rounds&&a.ordinary.cumulative.max_objectives==z.ordinary.cumulative.max_objectives&&a.ordinary.cumulative.max_cells==z.ordinary.cumulative.max_cells&&a.ordinary.cumulative.max_retained==z.ordinary.cumulative.max_retained);
 const auto& f=a.ordinary.ordinary;const auto& g=z.ordinary.ordinary;ACONT(f.tile_sites==g.tile_sites&&f.max_active_sites==g.max_active_sites&&f.max_node_site_work==g.max_node_site_work&&f.genome_access==g.genome_access&&f.emission==g.emission&&f.max_journal_entries==g.max_journal_entries&&f.support_cache_rows==g.support_cache_rows&&f.trial_scoring==g.trial_scoring&&f.source_removal_reuse==g.source_removal_reuse&&f.direct_sparse_build==g.direct_sparse_build&&f.numeric_source_removal==g.numeric_source_removal&&f.numeric_source_records==g.numeric_source_records&&f.numeric_source_bytes==g.numeric_source_bytes&&f.numeric_source_work==g.numeric_source_work);
 ACONT(a.repartition.minimum_child_residual==z.repartition.minimum_child_residual&&a.repartition.max_enrichment_rounds==z.repartition.max_enrichment_rounds&&a.repartition.starts==z.repartition.starts&&a.repartition.perturbation_depth==z.repartition.perturbation_depth&&a.repartition.max_quanta==z.repartition.max_quanta&&a.repartition.spr_cuts==z.repartition.spr_cuts&&a.repartition.max_trials==z.repartition.max_trials);
 ACONT(a.seam.rooted_spr==z.seam.rooted_spr&&a.seam.search.max_atoms==z.seam.search.max_atoms&&a.seam.search.max_neighborhoods==z.seam.search.max_neighborhoods&&a.seam.search.max_candidates==z.seam.search.max_candidates&&a.seam.search.retain==z.seam.search.retain);
 ACONT(a.tuples.optimal_pools==z.tuples.optimal_pools&&a.tuples.pool_per_port==z.tuples.pool_per_port&&a.tuples.max_sweeps==z.tuples.max_sweeps&&a.tuples.max_candidates==z.tuples.max_candidates&&a.tuples.pool.max_words_per_port==z.tuples.pool.max_words_per_port&&a.tuples.pool.retain_per_port==z.tuples.pool.retain_per_port&&a.tuples.pool.max_displays==z.tuples.pool.max_displays&&a.family.max_prefixes==z.family.max_prefixes&&a.family.max_extra_witnesses==z.family.max_extra_witnesses&&a.family.family.max_sources==z.family.family.max_sources&&a.family.family.max_options==z.family.family.max_options&&a.family.family.max_derivations==z.family.family.max_derivations);
}
inline void same_cursor(const rs_local_session_metrics& a,const rs_local_session_metrics& z){fixed(a.operation,z.operation);ACONT(a.phase==z.phase&&a.stop==z.stop&&a.revision==z.revision&&a.next_part==z.next_part&&a.next_start==z.next_start&&a.parts==z.parts&&a.steps==z.steps&&a.work_limit==z.work_limit&&a.work==z.work&&a.trial_limit==z.trial_limit&&a.trials==z.trials&&a.enrichment_passes==z.enrichment_passes&&a.part_rounds==z.part_rounds&&a.attempts==z.attempts&&a.parts_visited==z.parts_visited&&a.retired_parts==z.retired_parts&&a.active==z.active&&a.completed==z.completed);}
inline b::objective verify_value(const rs_fold& f,const b::literal& source){b::verify_observations(f,source);const auto tree=b::snapshot(f);for(const auto at:source.part_roots)b::find(tree,b::members(source.whole,at));for(const auto at:source.protected_roots){const auto actual=b::find(tree,b::members(source.whole,at));ACONT(b::equal(b::canonical(tree,actual),b::canonical(source.whole,at)));}if(source.input.leaves==10){const uint64_t outside=1|(uint64_t{1}<<9);ACONT(b::equal(b::canonical(tree,b::find(tree,outside)),b::canonical(source.whole,b::find(source.whole,outside))));}return m::whole(tree,source.input);}
inline b::language_values language(rs_local_domain& owner,const b::literal& source){
 error e{};const auto* chart=owner.language_view(e);const auto* carrier=owner.carrier_view(e);ACONT(chart&&carrier);const auto catalog=b::capture(*chart);const auto shell=b::snapshot(*carrier);b::language_values out{};for(auto& r:out.root_rows)for(auto& cost:r.cost)cost=b::none;
 for(const auto& word:b::words(catalog)){++out.words;const auto tree=b::emit(catalog,shell,word);const auto key=b::canonical(tree,tree.root);const auto truth=m::whole(tree,source.input);bool duplicate{};for(const auto& old:out.keys)duplicate=duplicate||b::equal(old,key);if(!duplicate){out.keys.push_back(key);out.scores.push_back(truth);if(truth.total<out.minimum)out.minimum=truth.total;}for(unsigned p=0;p<source.input.patterns;++p){const auto row=m::inside(tree,source.input,p,tree.root);for(unsigned s=0;s<4;++s)if(row.cost[s]<out.root_rows[p].cost[s])out.root_rows[p].cost[s]=row.cost[s];}
  memory_budget output{64*b::mib},scratch{64*b::mib};{rs_fold display{};rs_conditional_chart_query_metrics q{};const auto rows=b::public_rows(word);ACONT(chart->display(rows.data(),rows.size(),display,{.memory=&output},scratch,b::calls(),q,e)&&q.completed&&q.verified);const auto actual=verify_value(display,source);const auto actual_tree=b::snapshot(display);ACONT(b::equal(key,b::canonical(actual_tree,actual_tree.root))&&actual.total==truth.total&&actual.ua==truth.ua&&q.total==truth.total&&q.ua==truth.ua);}ACONT(!output.current()&&!scratch.current());
 }for(unsigned p=0;p<source.input.patterns;++p){const auto closed=m::detail::close_ua(out.root_rows[p],source.input.reference[p]);out.relaxed=b::add(out.relaxed,b::mul(closed,source.input.weights[p]));}for(const auto& score:out.scores)ACONT(out.relaxed<=score.total);return out;
}
inline void bound(rs_local_domain& owner,uint64_t expected){error e{};const auto* chart=owner.language_view(e);ACONT(chart);memory_budget scratch{64*b::mib};rs_conditional_chart_query_metrics q{};ACONT(chart->bound_prefix(nullptr,0,scratch,b::calls(),q,e)&&q.completed&&q.prefix.present&&q.prefix.bound_exact&&q.prefix.lower_bound==expected);ACONT(!scratch.current());}
inline void verify_carrier(rs_local_domain& owner,const b::literal& source,uint64_t total){error e{};const auto* carrier=owner.carrier_view(e);ACONT(carrier);const auto actual=verify_value(*carrier,source);ACONT(actual.total==total&&actual.ua==6);}
} // namespace controller_original
