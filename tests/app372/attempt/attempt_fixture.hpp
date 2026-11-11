#pragma once
// Producer-blind ORIGINAL: public APIs and completed independent transport only.
#include "app372/bootstrap/bootstrap_fixture.hpp"
#include "app372/archive/archive_wire.hpp"
#include "attempt_fault.hpp"
namespace attempt372 {
using namespace ogi_phylo;
namespace old=app372_bootstrap;
constexpr uint64_t work=4000000000ULL,mib=uint64_t{1}<<20;
inline const char* phase="setup";
[[noreturn]] inline void fail(const char* expression,int line){fprintf(stderr,"App372 ORIGINAL attempt:%d %s phase=%s\n",line,expression,phase);abort();}
#define A372(x) do{if(!(x))::attempt372::fail(#x,__LINE__);}while(false)
inline uint64_t add(uint64_t a,uint64_t b){A372(b<=__UINT64_MAX__-a);return a+b;}

// References A; literal weights preserve class/site distinction. The active
// column has four informative terminals; every other local terminal is missing.
struct masks {
 bool mixed{};unsigned primary{};
 unsigned columns()const{return mixed?4u:3u;}
 uint64_t weight(unsigned p)const{constexpr uint64_t w[]{2,3,5,7};A372(p<columns());return w[p];}
 uint64_t sites()const{return mixed?17u:10u;}
 unsigned column(uint64_t site)const{for(unsigned p=0;p<columns();++p){if(site<weight(p))return p;site-=weight(p);}fail("literal site",__LINE__);}
 uint8_t at(unsigned leaf,unsigned p)const{
  A372(p<columns());if(p==0)return 1;if(p==1)return 2;if(p==2)return 15;
  if(leaf>=primary)return 1;constexpr uint8_t informative[]{1,2,1,2};return leaf<4?informative[leaf]:15;
 }
};
inline void graph_for(graph& g,memory_budget& memory,const old::tree& tree,const masks& d){
 constexpr char identity[]="App372/ORIGINAL-attempt/A-C-missing-informative/v1";
 uint64_t strings=d.sites()+sizeof(identity)-1,alleles{};
 for(unsigned leaf=0;leaf<tree.leaves;++leaf){strings=add(strings,old::name(leaf).size());for(unsigned p=0;p<d.columns();++p)alleles=add(alleles,uint64_t(old::population(d.at(leaf,p)))*d.weight(p));}
 const load_options options{.memory=&memory};error e{};
 A372(g.initialize({.nodes=tree.nodes.size()+1,.edges=tree.nodes.size(),.mutations=uint64_t(tree.leaves)*d.sites(),.alleles=alleles,.strings=strings,.samples=tree.leaves},options,e));
 for(uint64_t s=0;s<d.sites();++s)g.strings[s]='A';g.reference_sequence={0,d.sites()};uint64_t at=d.sites();g.reference_id={at,sizeof(identity)-1};
 for(unsigned i=0;i<sizeof(identity)-1;++i)g.strings[at++]=uint8_t(identity[i]);
 for(unsigned leaf=0;leaf<tree.leaves;++leaf){const auto name=old::name(leaf);g.samples[leaf]={at,name.size()};for(auto c:name)g.strings[at++]=uint8_t(c);auto& n=g.nodes[leaf+1];n.samples_begin=leaf;n.sample_count=1;n.compat_sample_present=true;n.compat_sample=g.samples[leaf];}
 uint64_t edge{},mutation{},allele{};
 const auto emit=[&](uint64_t parent,int child,unsigned side){auto& link=g.edges[edge];link={.source_id=int64_t(3727000+edge),.parent=parent,.child=uint64_t(child)+1,.clade=side,.mutation_begin=mutation};++edge;
  const auto leaf=tree.nodes[size_t(child)].leaf;if(leaf<0)return;
  for(uint64_t s=0;s<d.sites();++s){const auto mask=d.at(unsigned(leaf),d.column(s));g.mutations[mutation++]={.position=int32_t(s+1),.parent=0,.reference=0,.has_reference=true,.alleles_begin=allele,.allele_count=old::population(mask)};
   for(unsigned state=0;state<4;++state)if(mask&(1u<<state))g.alleles[allele++]=int32_t(state);++link.mutation_count;}
 };
 emit(0,tree.root,0);for(size_t n=tree.leaves;n<tree.nodes.size();++n){emit(n+1,tree.nodes[n].left,0);emit(n+1,tree.nodes[n].right,1);}
 A372(at==strings&&edge==tree.nodes.size()&&mutation==uint64_t(tree.leaves)*d.sites()&&allele==alleles&&finalize_graph(g,options,e));
}
inline void observations(const rs_fold& f,const masks& d){
 A372(f.observations().leaf_count()==d.primary+2&&f.observations().site_count()==d.sites()&&f.observations().class_count()==d.columns());error e{};uint64_t offset{};
 for(unsigned p=0;p<d.columns();++p){const auto id=f.observations().site_class(offset+1);const auto* c=f.observations().class_info(id);A372(c&&c->reference==0&&c->weight==d.weight(p));
  for(uint64_t s=0;s<d.weight(p);++s){A372(f.observations().site_class(offset+s+1)==id);for(unsigned leaf=0;leaf<d.primary+2;++leaf){uint8_t mask{};A372(f.mask(leaf,offset+s+1,mask,e)&&mask==d.at(leaf,p));}}offset+=d.weight(p);}
}
inline void initialize(rs_fold& f,memory_budget& backing,const old::tree& tree,const masks& d){memory_budget raw{64*mib};{graph g{};graph_for(g,raw,tree,d);error e{};rs_fold_metrics m{};A372(f.initialize(g,{.memory=&backing},rs_normalization::input_order_left_comb,{work},m,e)&&m.prepared);}A372(!raw.current());observations(f,d);}
inline rs_locus_trajectory_limits legacy_policy(){
 rs_locus_trajectory_limits p{};p.domain=rs_locus_search_domain::whole_locus;p.endpoint_storage=rs_locus_endpoint_storage::owned_local;p.max_loci=4;p.whole={13,100,2};
 p.search.starts=2;p.search.max_sweeps=3;p.search.perturbations=1;p.search.max_keys=128;p.search.max_donors=8;
 p.search.local.kernel=old::calls();p.search.local.max_nodes=199;p.search.local.max_moves=39601;p.search.local.max_trials=12672320;p.search.local.cut_batch=1;return p;
}
struct fixture {
 old::roles roles{};memory_budget backing{128*mib},input_domain{64*mib},input_query{64*mib};
 old::tree literal; masks input;rs_fold carrier{};rs_conditional_chart_builder builder{};rs_local_domain owner{};rs_local_domain_metrics initial{};
 explicit fixture(bool mixed=false,unsigned primary=16,uint64_t cap=work):literal{old::make_tree(primary,2)},input{mixed,primary}{
  initialize(carrier,backing,literal,input);const auto cut=old::cut(carrier,old::members(literal,literal.primary));const rs_conditional_port_spec plan[]{{cut,rs_conditional_port_role::mandatory}};error e{};rs_conditional_chart_update_metrics cm{};
  A372(builder.initialize(carrier,nullptr,0,plan,1,{13,100},input_domain,input_query,old::family(),cm,e)&&cm.update.completed);
  const bool initialized=owner.initialize(builder,carrier,cut,nullptr,0,19,legacy_policy(),{cap,113,work,227},roles.budgets(),roles.output(),initial,e);
  if(!initialized||!initial.ready||!initial.retained)fprintf(stderr,"App372 ORIGINAL native initialization returned=%u error=%u offset=%llu message=%s ready=%u retained=%u published=%u outcome=%u stop=%u work=%llu W=%llu/%llu P=%llu/%llu attempt_present=%u attempt_phase=%u\n",unsigned(initialized),unsigned(e.code),(unsigned long long)e.offset,e.message?e.message:"",unsigned(initial.ready),unsigned(initial.retained),unsigned(initial.published),unsigned(initial.outcome),unsigned(initial.stop),(unsigned long long)initial.work,(unsigned long long)initial.allowances.work_spent,(unsigned long long)initial.allowances.work_limit,(unsigned long long)initial.allowances.persistence_spent,(unsigned long long)initial.allowances.persistence_limit,unsigned(initial.attempt.present),unsigned(initial.attempt.phase));
  A372(initialized&&initial.ready&&initial.retained);
 }
 ~fixture(){owner.reset();builder.reset();old::retire(carrier);A372(roles.empty()&&!backing.current()&&!input_domain.current()&&!input_query.current());}
};
inline rs_local_domain_metrics inspect(const rs_local_domain& d){rs_local_domain_metrics m{};error e{};A372(d.inspect(m,e));return m;}
inline void same_attempt(const rs_local_attempt_metrics& a,const rs_local_attempt_metrics& b){
#define AE(f) A372(a.f==b.f)
 AE(phase);AE(search_outcome);AE(search_stop);AE(source_error);AE(search_error);AE(failure_code);AE(locus_ordinal);AE(input_revision);AE(work_before_spent);AE(work_after_spent);
 AE(source_work);AE(context_work);AE(preparation_work);AE(search_work);AE(member_count);AE(local_nodes);AE(classes);AE(active_classes);AE(invariant_classes);
 AE(starts_attempted);AE(starts_finished);AE(start_duplicates);AE(sweeps_attempted);AE(sweeps_completed);AE(moves_scored);AE(local_endpoints);AE(selected_endpoints);
 AE(present);AE(phase_completed);AE(selected);AE(context_entered);AE(context_complete);AE(preparation_entered);AE(preparation_complete);AE(profile_complete);AE(search_entered);AE(search_returned);AE(search_retained);AE(committed);AE(cancelled);
#undef AE
}
inline void empty(const rs_local_attempt_metrics& a){same_attempt(a,rs_local_attempt_metrics{});}
inline void canonical(const rs_local_domain_metrics& a,const rs_local_domain_metrics& b,bool same_work=true){
#define CE(f) A372(a.f==b.f)
 CE(revision);CE(leaves);CE(sites);CE(classes);CE(ports);CE(partitions);CE(contexts);CE(logical_local_entries);CE(legacy_donors);CE(carrier_handles);CE(whole_backings);
 CE(loci);CE(moves);CE(starts);CE(adoptions);CE(next_rng);CE(score);CE(ua);CE(changed_parts);CE(new_contexts);CE(no_change);CE(outside_projections);CE(retired_ports);CE(retired_contexts);CE(ready);CE(retained);
 CE(allowances.work_limit);CE(allowances.persistence_limit);CE(allowances.persistence_spent);if(same_work)CE(allowances.work_spent);
#undef CE
}
inline void closed(const rs_local_domain_metrics& before,const rs_local_domain_metrics& report,const rs_local_domain_metrics& after,bool first=true){
 canonical(report,after);same_attempt(report.attempt,after.attempt);const auto& a=report.attempt;A372(a.present);
 A372(after.allowances.work_spent>=before.allowances.work_spent&&after.allowances.work_spent<=after.allowances.work_limit);
 A372(report.work==after.allowances.work_spent-before.allowances.work_spent&&a.work_after_spent==after.allowances.work_spent&&a.work_before_spent<=a.work_after_spent);
 if(first)A372(a.work_before_spent==before.allowances.work_spent);else A372(a.work_before_spent>=before.allowances.work_spent);
 const auto window=a.work_after_spent-a.work_before_spent;A372(a.source_work<=window&&a.context_work<=window&&a.preparation_work<=window&&a.search_work<=window);
 A372(!a.context_complete||a.context_entered);A372(!a.preparation_complete||a.preparation_entered);A372(!a.profile_complete||a.preparation_entered);A372(!a.search_returned||a.search_entered);A372(!a.search_retained||a.search_returned);
 if(a.profile_complete)A372(a.active_classes+a.invariant_classes==a.classes);
 A372(after.allowances.persistence_spent==before.allowances.persistence_spent);
}
inline void committed(const rs_local_domain_metrics& before,const rs_local_domain_metrics& report,const rs_local_locus_metrics& row,const masks& d){
 const auto& a=report.attempt;A372(a.present&&a.committed&&a.phase==rs_local_attempt_phase::committed&&a.phase_completed&&a.failure_code==errc::none);
 A372(a.selected&&a.context_entered&&a.context_complete&&a.preparation_entered&&a.preparation_complete&&a.profile_complete&&a.search_entered&&a.search_returned&&a.search_retained);
 A372(row.committed&&a.locus_ordinal==before.loci&&a.input_revision==before.revision&&a.member_count==row.member_count&&a.member_count==row.selection.part_leaves&&a.local_nodes==2*a.member_count-1);
 A372(a.classes==d.columns()&&a.active_classes==(d.mixed?1u:0u)&&a.invariant_classes==3);
 const auto& s=row.search;A372(a.search_outcome==s.outcome&&a.search_stop==s.stop&&a.search_error==s.stop_error.code&&a.search_retained==s.retained&&a.search_work==s.work);
 A372(a.starts_attempted==s.starts_attempted&&a.starts_finished==s.starts_finished&&a.start_duplicates==s.start_duplicates&&a.sweeps_attempted==s.sweeps_attempted&&a.sweeps_completed==s.sweeps_completed&&a.moves_scored==s.moves_scored&&a.local_endpoints==s.local_endpoints&&a.selected_endpoints==s.selected_endpoints);
 A372(a.classes==s.patterns.classes&&a.active_classes==s.patterns.active_classes&&a.invariant_classes==s.patterns.invariant_classes);
}
inline void path(char (&p)[1024],const char* directory,const char* leaf){const int n=snprintf(p,sizeof p,"%s/%s",directory,leaf);A372(n>0&&size_t(n)<sizeof p&&access(p,F_OK)!=0);}
inline rs_chart_persistence_limits persistence(){rs_chart_persistence_limits p{};p.work.max_work=work;p.max_bytes=8*mib;p.max_record_bytes=4*mib;return p;}
struct io_roles {memory_budget writer{16*mib},raw{16*mib},fold{16*mib},io{16*mib};rs_checkpoint_budgets budgets(memory_budget& scratch){return {&writer,&raw,&fold,&scratch};}bool empty()const{return !writer.current()&&!raw.current()&&!fold.current()&&!io.current();}};
}
