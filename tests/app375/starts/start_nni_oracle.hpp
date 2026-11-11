#pragma once
#include "start_fixture.hpp"
// Public scientific oracle: all legal canonical topologies and all minimum-
// TOTAL strict NNI choices. It does not select a tie using host node numbers.
namespace start375_nni {
namespace t=start375;
struct result {bool matched{};unsigned states{},reachable_states{},matching_states{};};
inline result path(const t::tree& basis,const t::data& data,unsigned protection,
    const t::key& generated,const t::key& actual,uint64_t neighborhoods,
    uint64_t accepted,uint64_t total,uint64_t ua){
 result out{};const auto legal=t::legal_keys(basis,protection);
 A375(legal.count&&legal.count<=15&&neighborhoods<=64&&accepted<15);
 out.states=legal.count;t::tree trees[15]{};t::math::objective scores[15]{};
 bool successor[15][15]{},improves[15]{};int start=-1,target=-1;
 for(unsigned i=0;i<legal.count;++i){trees[i]=t::replace_part(basis,legal.values[i]);scores[i]=t::math::score(trees[i],data);if(t::math::equal(legal.values[i],generated))start=int(i);if(t::math::equal(legal.values[i],actual))target=int(i);}
 A375(start>=0&&target>=0);
 for(unsigned i=0;i<legal.count;++i){const auto neighbors=t::math::enumerate(trees[i],data,t::protection(basis,protection));auto minimum=scores[i].total;for(unsigned n=0;n<neighbors.count;++n)if(neighbors.rows[n].value.total<minimum)minimum=neighbors.rows[n].value.total;if(minimum==scores[i].total)continue;improves[i]=true;
   for(unsigned n=0;n<neighbors.count;++n)if(neighbors.rows[n].value.total==minimum){const auto changed=t::math::interchange(trees[i],neighbors.rows[n].operation);const auto key=t::canonical_key(changed,changed.part);bool found{};for(unsigned j=0;j<legal.count;++j)if(t::math::equal(legal.values[j],key)){A375(scores[j].total==minimum&&scores[j].ua==neighbors.rows[n].value.ua);successor[i][j]=found=true;}A375(found);}
 }
 // State + exact accepted-step count is sufficient: every accepted transition
 // strictly lowers TOTAL, so cycles and an unbounded hidden history are absent.
 bool frontier[15][15]{};frontier[unsigned(start)][0]=true;
 for(uint64_t completed=0;completed<neighborhoods;++completed){bool next[15][15]{};
   for(unsigned i=0;i<legal.count;++i)for(unsigned a=0;a<15;++a)if(frontier[i][a]){
     if(improves[i]){A375(a+1<15);for(unsigned j=0;j<legal.count;++j)if(successor[i][j])next[j][a+1]=true;}
     else if(completed+1==neighborhoods)next[i][a]=true;
     // No-eligible/plateau completes this one neighborhood and terminates an
     // NNI-only call. It cannot supply extra completed-neighborhood credit.
   }
   for(unsigned i=0;i<15;++i)for(unsigned a=0;a<15;++a)frontier[i][a]=next[i][a];
 }
 for(unsigned i=0;i<legal.count;++i){bool reached{};for(unsigned a=0;a<15;++a)reached=reached||frontier[i][a];out.reachable_states+=reached;if(frontier[i][unsigned(accepted)]&&scores[i].total==total&&scores[i].ua==ua){++out.matching_states;if(i==unsigned(target))out.matched=true;}}
 return out;
}
} // namespace start375_nni
