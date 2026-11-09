#pragma once
#include "rs_locus_round_original_fixture.hpp"
#include <ogi_phylo/rs_local_spr_search.hpp>

// App360 SOURCE-BLIND original. Geometry and four-state Sankoff helpers are
// the completed C327 literals. Admissibility below is independently obtained by
// materializing EVERY raw SPR and reconstructing its complete logical clades.
namespace protected360 {
namespace b=descent358;namespace old=local357;namespace r=round359;
using b::tree;using b::data;using b::objective;using b::none;using b::mib;
inline const char* phase="setup";
[[noreturn]] inline void failed(const char* text,int line){fprintf(stderr,"protected360:%d %s phase=%s\n",line,text,phase);abort();}
#define REQUIRE360(x) do{if(!(x))::protected360::failed(#x,__LINE__);}while(false)
struct binding {uint64_t sets[64]{};unsigned count{};
 void add(uint64_t s){REQUIRE360(s&&count<64);sets[count++]=s;}
};
struct clades {uint64_t sets[old::max_nodes]{};unsigned count{};};
inline clades complete_clades(const tree& t){clades out{};
 const auto walk=[&](auto&& self,int id)->uint64_t{const auto& n=t.nodes[unsigned(id)];REQUIRE360(n.live);
  const uint64_t set=n.leaf>=0?uint64_t{1}<<unsigned(n.leaf):self(self,n.left)|self(self,n.right);
  REQUIRE360(out.count<old::max_nodes);out.sets[out.count++]=set;return set;};
 REQUIRE360(walk(walk,t.root)==(uint64_t{1}<<t.leaves)-1&&out.count==t.count);return out;}
inline unsigned occurrences(const clades& all,uint64_t s){unsigned n{};for(unsigned i=0;i<all.count;++i)n+=all.sets[i]==s;return n;}
inline bool preserves(const tree& candidate,const binding& marks){const auto all=complete_clades(candidate);
 for(unsigned i=0;i<marks.count;++i)if(occurrences(all,marks.sets[i])!=1)return false;return true;}
inline tree apply(const tree& t,old::move p){int bridge{};return b::ordered_graft(t,old::residual(t,p.cut,bridge),p.cut,p.target);}
inline unsigned unique(const binding& marks){unsigned count{};for(unsigned i=0;i<marks.count;++i){bool seen{};for(unsigned j=0;j<i;++j)seen=seen||marks.sets[j]==marks.sets[i];count+=!seen;}return count;}
inline unsigned relevant(const tree& t,const binding& marks){unsigned count{};const auto part=old::members(t,t.part);
 for(unsigned i=0;i<marks.count;++i){bool seen{};for(unsigned j=0;j<i;++j)seen=seen||marks.sets[j]==marks.sets[i];const auto s=marks.sets[i];count+=!seen&&s!=part&&(s&part)==s&&(s&(s-1));}return count;}
// This is a separate proof of the frozen ancestry law, never the eligibility
// oracle: expected production membership always comes from complete_clades.
inline bool law(const tree& t,old::move p,const binding& marks){
 const auto ancestor=[&](unsigned child)->uint64_t{uint64_t nearest{};const auto set=old::members(t,int(child));
  for(unsigned i=0;i<marks.count;++i){const auto a=marks.sets[i];if(a==set||(a&set)!=set)continue;
   if(!nearest||(a&nearest)==a)nearest=a;}return nearest;};
 const auto a=ancestor(p.cut),z=ancestor(p.target),c=old::members(t,int(p.cut)),q=old::members(t,int(p.target));
 return (!a||(q&a)==q)&&(!z||(c&z)==c);}
struct domain {old::move rows[256]{};unsigned count{},raw{},excluded{},fresh_roots{},fresh_grafts{},whole_cuts{},protected_targets{};};
inline domain enumerate(const tree& t,const binding& marks,bool canonical=true){REQUIRE360(preserves(t,marks));domain out{};const auto all=r::canonical(t);out.raw=all.legal.count;
 for(unsigned n=0;n<all.legal.count;++n){const auto p=all.legal.rows[canonical?all.order[n]:n];const auto trial=apply(t,p);const bool admissible=preserves(trial,marks);
  REQUIRE360(law(t,p,marks)==admissible);if(!admissible){++out.excluded;continue;}
  out.rows[out.count++]=p;for(unsigned k=0;k<marks.count;++k){const auto s=marks.sets[k];out.whole_cuts+=old::members(t,int(p.cut))==s;out.protected_targets+=old::members(t,int(p.target))==s;
   const int prior=r::node_for(t,s),fresh=r::node_for(trial,s);out.fresh_roots+=r::canonical(t).ids[unsigned(prior)]!=r::canonical(trial).ids[unsigned(fresh)];out.fresh_grafts+=fresh==t.nodes[p.cut].parent&&prior!=fresh;}}
 REQUIRE360(out.count+out.excluded==out.raw);return out;}
using b::random;using b::model_limits;using b::model;
inline model predict(const tree& original,const data& d,const binding& marks,uint64_t seed,model_limits limits){
 REQUIRE360(limits.starts&&limits.starts<=16&&limits.sweeps&&limits.sweeps<=64&&limits.perturbations<=64&&preserves(original,marks));
 model out{};out.best=original;out.seed=out.optimum=b::score(original,d);random rng{seed};
 const auto remember=[&](const tree& t)->uint64_t{const auto key=b::topology_key(t);for(uint64_t i=0;i<out.key_count;++i)if(b::equal(out.keys[i],key))return i;
  REQUIRE360(out.key_count<2048);out.keys[out.key_count]=key;return out.key_count++;};
 for(unsigned start=0;start<limits.starts;++start){auto& row=out.starts[start];tree current=original;row.initial=rng.state;const auto before=rng.draws;
  if(start)for(unsigned p=0;p<limits.perturbations;++p){const auto eligible=enumerate(current,marks);if(!eligible.count)break;
   current=apply(current,eligible.rows[rng.ordinal(eligible.count)]);++row.perturbations;REQUIRE360(preserves(current,marks));}
  row.attempted=rng.state;row.draws=rng.draws-before;out.start_key[start]=remember(current);
  for(unsigned previous=0;previous<start;++previous)if(out.start_key[previous]==out.start_key[start]){row.duplicate=previous;break;}
  if(row.duplicate!=none){const auto& prior=out.starts[row.duplicate];row.start_duplicate=row.endpoint_duplicate=true;row.endpoint=prior.endpoint;row.value=prior.value;
   row.completed=prior.completed;row.plateau=prior.plateau;row.donor=prior.donor;++out.start_duplicates;++out.endpoint_duplicates;}
  else{for(unsigned sweep=0;sweep<limits.sweeps;++sweep){const auto eligible=enumerate(current,marks);auto best=b::score(current,d);tree next=current;
    for(unsigned n=0;n<eligible.count;++n){const auto trial=apply(current,eligible.rows[n]);const auto value=b::score(trial,d);if(value.total<best.total){best=value;next=trial;}}
    ++row.sweeps;row.moves+=eligible.count;++out.sweeps;out.moves+=eligible.count;
    if(best.total==b::score(current,d).total){row.completed=true;row.plateau=eligible.count!=0;out.plateaus+=row.plateau;break;}
    current=next;REQUIRE360(preserves(current,marks));++row.steps;++out.steps;remember(current);}
   row.endpoint=current;row.value=b::score(current,d);const auto endpoint=b::topology_key(current);
   if(b::equal(endpoint,b::topology_key(original)))row.endpoint_duplicate=true;
   else for(uint64_t donor=0;donor<out.donor_count;++donor)if(b::equal(endpoint,b::topology_key(out.donors[donor]))){row.endpoint_duplicate=true;row.donor=donor;break;}
   if(row.endpoint_duplicate)++out.endpoint_duplicates;else{REQUIRE360(out.donor_count<16);row.donor=out.donor_count;out.donors[out.donor_count++]=current;++out.materializations;}}
  row.next=rng.state;if(!row.completed)out.complete=false;if(row.value.total<out.optimum.total){out.optimum=row.value;out.best=row.endpoint;out.best_donor=row.donor;}}
 out.rng=rng.state;out.draws=rng.draws;return out;}
inline binding mixed(){binding out{};out.add(3);return out;}
inline binding quartet(){binding out{};out.add(15);return out;}
inline binding complete(const tree& t){binding out{};const auto local=old::members(t,t.part);for(unsigned i=0;i<t.count;++i){const auto s=old::members(t,int(i));if((s&local)==s)out.add(s);}return out;}
inline binding rich(const tree& t){binding out{};const uint64_t sets[]{3,12,48,15,63,127,uint64_t{1}<<7,old::members(t,t.root),3};for(auto s:sets)out.add(s);return out;}
inline void protection(const ogi_phylo::rs_local_spr_protection_metrics& p){REQUIRE360(p.enabled&&p.bound&&p.work==p.binding_work+p.index_work+p.count_work&&p.excluded_pairs<=p.pair_tests);
 if(!p.counts_complete)REQUIRE360(!p.current_raw_moves&&!p.current_eligible_moves&&!p.raw_empty&&!p.no_eligible);
 else REQUIRE360(p.raw_empty==!p.current_raw_moves&&p.no_eligible==!p.current_eligible_moves&&p.current_eligible_moves<=p.current_raw_moves);}
} // namespace protected360
