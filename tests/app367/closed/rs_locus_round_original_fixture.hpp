#pragma once
#include "rs_local_descent_original_model.hpp"
namespace round359 {
namespace base=descent358;namespace old=local357;
using base::tree;using base::data;using base::objective;using base::key;using base::none;using base::score;using base::topology_key;using base::equal;using base::ordered_graft;
inline constexpr uint64_t mib=base::mib;
constexpr uint64_t a_part=63,a_anchor=127,b_part=uint64_t{15}<<10,b_anchor=uint64_t{127}<<7,primary=uint64_t{3}<<22;
inline int node_for(const tree& t,uint64_t members){int found=-1;for(unsigned id=0;id<t.count;++id)if(old::members(t,int(id))==members){CHECK358(found<0);found=int(id);}CHECK358(found>=0);return found;}
inline tree select(tree t,bool second){t.part=node_for(t,second?b_part:a_part);t.anchor=node_for(t,second?b_anchor:a_anchor);return t;}
inline tree literal(bool second=false){return select(base::literal(),second);}
inline tree outside_donor(){auto t=literal();const int a=t.nodes[25].parent,b=t.nodes[26].parent;
 CHECK358(a>=0&&b>=0&&a!=b&&t.nodes[unsigned(a)].right==25&&t.nodes[unsigned(b)].left==26);
 t.nodes[unsigned(a)].right=26;t.nodes[unsigned(b)].left=25;t.nodes[25].parent=b;t.nodes[26].parent=a;
 CHECK358(base::same_ordered(t,node_for(t,a_anchor),base::literal(),node_for(base::literal(),a_anchor)));
 CHECK358(base::same_ordered(t,node_for(t,b_anchor),base::literal(),node_for(base::literal(),b_anchor)));
 CHECK358(base::same_ordered(t,node_for(t,primary),base::literal(),node_for(base::literal(),primary)));return t;}
inline tree marked_survivor(){auto t=literal();
 // Optional pure-A02 survives a strict move while its ordered local ID shifts.
 t.nodes[32]={34,1,4,-1,true};t.nodes[33]={34,0,2,-1,true};t.nodes[34]={36,32,33,-1,true};
 t.nodes[35]={36,3,5,-1,true};t.nodes[36]={37,34,35,-1,true};
 t.nodes[0].parent=t.nodes[2].parent=33;t.nodes[1].parent=t.nodes[4].parent=32;t.nodes[3].parent=t.nodes[5].parent=35;return t;}
struct boundary {base::costs outside{},incoming{};};
inline boundary outside_boundary(const tree& t,const data& d,unsigned pattern){int path[old::max_nodes]{};unsigned n{};
 for(int at=t.part;at>=0;at=t.nodes[unsigned(at)].parent){CHECK358(n<old::max_nodes);path[n++]=at;}
 CHECK358(n>1&&path[n-1]==t.root);base::costs current{};for(unsigned s=0;s<4;++s)current.state[s]=uint64_t(s!=d.reference(pattern));
 for(unsigned at=n-1;at>0;--at){const int parent=path[at],child=path[at-1];const auto& p=t.nodes[unsigned(parent)];
  const int sibling=p.left==child?p.right:p.left;CHECK358(p.left==child||p.right==child);const auto inside=base::states(t,d,pattern,sibling);boundary out{};
  for(unsigned s=0;s<4;++s){uint64_t message=none;for(unsigned x=0;x<4;++x){const auto value=inside.state[x]+uint64_t(x!=s);if(value<message)message=value;}out.outside.state[s]=current.state[s]+message;}
  for(unsigned s=0;s<4;++s){uint64_t value=none;for(unsigned x=0;x<4;++x){const auto candidate=out.outside.state[x]+uint64_t(x!=s);if(candidate<value)value=candidate;}out.incoming.state[s]=value;}
  if(child==t.part)return out;current=out.incoming;}
 CHECK358(false);return {};}
struct canonical_pairs {old::moves legal{};unsigned order[256]{};uint64_t ids[old::max_nodes]{};};
inline canonical_pairs canonical(const tree& t){canonical_pairs out{};for(auto& id:out.ids)id=none;
  const auto members=old::members(t,t.part);uint64_t next{};
  for(unsigned leaf=0;leaf<t.leaves;++leaf)if(members&(uint64_t{1}<<leaf))out.ids[leaf]=next++;
  const auto visit=[&](auto&& self,int id)->void{const auto& n=t.nodes[unsigned(id)];if(n.leaf>=0)return;
    self(self,n.left);self(self,n.right);out.ids[unsigned(id)]=next++;};visit(visit,t.part);
  uint64_t leaves{};for(unsigned leaf=0;leaf<t.leaves;++leaf)leaves+=bool(members&(uint64_t{1}<<leaf));
  CHECK358(next==2*leaves-1);out.legal=old::enumerate(t);for(unsigned i=0;i<out.legal.count;++i)out.order[i]=i;
  for(unsigned i=0;i<out.legal.count;++i)for(unsigned j=i+1;j<out.legal.count;++j){const auto a=out.legal.rows[out.order[i]],b=out.legal.rows[out.order[j]];
    if(out.ids[b.cut]<out.ids[a.cut]||(out.ids[b.cut]==out.ids[a.cut]&&out.ids[b.target]<out.ids[a.target])){const auto tmp=out.order[i];out.order[i]=out.order[j];out.order[j]=tmp;}}
  return out;
}
using base::random;using base::model_start;using base::model_limits;using base::model;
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
inline void literal_controls(){const auto first=literal();const data d{};const auto a=::round359::predict(first,d,19,{1,3,1});
 CHECK358(a.complete&&a.starts[0].steps==2&&a.optimum.total<a.seed.total&&a.donor_count==1);
 const auto old_b=select(first,true),new_b=select(a.best,true);unsigned changed{};
 for(unsigned p=0;p<base::patterns;++p){const auto old_row=outside_boundary(old_b,d,p),fresh=outside_boundary(new_b,d,p);
  const auto check_old=base::outside(old_b,d,p),check_new=base::outside(new_b,d,p);
  for(unsigned state=0;state<4;++state){CHECK358(check_old.state[state]==old_row.incoming.state[state]&&check_new.state[state]==fresh.incoming.state[state]);
   changed+=old_row.outside.state[state]!=fresh.outside.state[state];}}
 CHECK358(changed&&score(new_b,d).total==a.optimum.total);
 const auto b=::round359::predict(new_b,d,a.rng,{3,3,1});CHECK358(b.complete&&b.optimum.total<a.optimum.total&&b.starts[0].steps>=1);
 // Every marked mandatory anchor survives both strict adoptions; the optional
 // mixed01 clade is absent from the independent A winner.
 const uint64_t marked_sets[]{a_anchor,a_part,b_anchor};for(auto members:marked_sets){CHECK358(node_for(a.best,members)>=0&&node_for(b.best,members)>=0);}
 bool optional_present{};for(unsigned id=0;id<a.best.count;++id)optional_present=optional_present||old::members(a.best,int(id))==3;
 CHECK358(!optional_present);auto flat=d;flat.flat=true;const auto tied=::round359::predict(first,flat,73,{3,3,1});
 CHECK358(tied.complete&&tied.optimum.total==tied.seed.total&&tied.best_donor==none&&tied.donor_count>0);
 const auto marked=marked_survivor();const auto moved=::round359::predict(marked,d,19,{1,3,1});CHECK358(moved.complete&&moved.optimum.total<moved.seed.total);
 const auto old_id=node_for(marked,5),new_id=node_for(moved.best,5);CHECK358(canonical(marked).ids[unsigned(old_id)]!=canonical(moved.best).ids[unsigned(new_id)]);
}
} // namespace round359
