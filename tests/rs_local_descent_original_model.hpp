#pragma once
#include "rs_local_descent_original_fixture.hpp"
namespace descent358 {
struct canonical_pairs {old::moves legal{};unsigned order[256]{};uint64_t ids[old::max_nodes]{};};
inline canonical_pairs canonical(const tree& t){canonical_pairs out{};for(auto& id:out.ids)id=none;
  const auto members=old::members(t,t.part);uint64_t next{};
  for(unsigned leaf=0;leaf<t.leaves;++leaf)if(members&(uint64_t{1}<<leaf))out.ids[leaf]=next++;
  const auto visit=[&](auto&& self,int id)->void{const auto& n=t.nodes[unsigned(id)];if(n.leaf>=0)return;
    self(self,n.left);self(self,n.right);out.ids[unsigned(id)]=next++;};visit(visit,t.part);
  CHECK358(next==11);out.legal=old::enumerate(t);for(unsigned i=0;i<out.legal.count;++i)out.order[i]=i;
  for(unsigned i=0;i<out.legal.count;++i)for(unsigned j=i+1;j<out.legal.count;++j){const auto a=out.legal.rows[out.order[i]],b=out.legal.rows[out.order[j]];
    if(out.ids[b.cut]<out.ids[a.cut]||(out.ids[b.cut]==out.ids[a.cut]&&out.ids[b.target]<out.ids[a.target])){const auto tmp=out.order[i];out.order[i]=out.order[j];out.order[j]=tmp;}}
  return out;
}
struct random {uint64_t state{},draws{};
  uint64_t ordinal(uint64_t bound){CHECK358(bound);if(bound==1)return 0;const auto threshold=(uint64_t{}-bound)%bound;
    for(;;){state+=0x9e3779b97f4a7c15ULL;auto x=state;x=(x^(x>>30))*0xbf58476d1ce4e5b9ULL;x=(x^(x>>27))*0x94d049bb133111ebULL;x^=x>>31;++draws;if(x>=threshold)return x%bound;}}
};
struct model_start {tree endpoint{};objective value{};uint64_t duplicate{none},initial{},attempted{},next{},draws{},perturbations{},sweeps{},moves{},steps{},donor{none};bool start_duplicate{},endpoint_duplicate{},completed{},plateau{};};
struct model_limits {unsigned starts{4},sweeps{3},perturbations{1};};
struct model {
  model_start starts[16]{};tree donors[16]{},best{};objective seed{},optimum{};
  key keys[2048]{};uint64_t start_key[16]{},key_count{},donor_count{},best_donor{none},rng{},draws{},moves{},sweeps{},steps{},plateaus{},start_duplicates{},endpoint_duplicates{},materializations{};bool complete{true};
};
inline model predict(const tree& original,const data& d,uint64_t seed,model_limits limits){
  CHECK358(limits.starts&&limits.starts<=16&&limits.sweeps&&limits.sweeps<=64&&limits.perturbations<=64);
  model out{};out.best=original;out.seed=out.optimum=score(original,d);random rng{seed};
  const auto remember=[&](const tree& t)->uint64_t{const auto value=topology_key(t);for(uint64_t i=0;i<out.key_count;++i)if(equal(out.keys[i],value))return i;
    CHECK358(out.key_count<2048);out.keys[out.key_count]=value;return out.key_count++;};
  for(unsigned start=0;start<limits.starts;++start){auto& row=out.starts[start];tree current=original;row.initial=rng.state;const auto before=rng.draws;
    if(start)for(unsigned p=0;p<limits.perturbations;++p){const auto pairs=canonical(current);if(!pairs.legal.count)break;const auto chosen=pairs.legal.rows[pairs.order[rng.ordinal(pairs.legal.count)]];
      int bridge{};current=ordered_graft(current,old::residual(current,chosen.cut,bridge),chosen.cut,chosen.target);++row.perturbations;}
    row.attempted=rng.state;row.draws=rng.draws-before;out.start_key[start]=remember(current);
    for(unsigned previous=0;previous<start;++previous)if(out.start_key[previous]==out.start_key[start]){row.duplicate=previous;break;}
    if(row.duplicate!=none){const auto& prior=out.starts[row.duplicate];row.start_duplicate=row.endpoint_duplicate=true;row.endpoint=prior.endpoint;row.value=prior.value;
      row.completed=prior.completed;row.plateau=prior.plateau;row.donor=prior.donor;++out.start_duplicates;++out.endpoint_duplicates;}
    else{
      for(unsigned sweep=0;sweep<limits.sweeps;++sweep){const auto pairs=canonical(current);auto best=score(current,d);tree next=current;
        for(unsigned n=0;n<pairs.legal.count;++n){const auto pair=pairs.legal.rows[pairs.order[n]];int bridge{};const auto trial=ordered_graft(current,old::residual(current,pair.cut,bridge),pair.cut,pair.target);const auto value=score(trial,d);
          if(value.total<best.total){best=value;next=trial;}}
        ++row.sweeps;row.moves+=pairs.legal.count;++out.sweeps;out.moves+=pairs.legal.count;
        if(best.total==score(current,d).total){row.completed=row.plateau=true;++out.plateaus;break;}
        current=next;++row.steps;++out.steps;remember(current);
      }
      row.endpoint=current;row.value=score(current,d);const auto endpoint=topology_key(current);
      if(equal(endpoint,topology_key(original)))row.endpoint_duplicate=true;
      else for(uint64_t donor=0;donor<out.donor_count;++donor)if(equal(endpoint,topology_key(out.donors[donor]))){row.endpoint_duplicate=true;row.donor=donor;break;}
      if(row.endpoint_duplicate)++out.endpoint_duplicates;
      else{CHECK358(out.donor_count<16);row.donor=out.donor_count;out.donors[out.donor_count++]=current;++out.materializations;}
    }
    row.next=rng.state;if(!row.completed)out.complete=false;
    if(row.value.total<out.optimum.total){out.optimum=row.value;out.best=row.endpoint;out.best_donor=row.donor;}
  }
  out.rng=rng.state;out.draws=rng.draws;return out;
}
} // namespace descent358
