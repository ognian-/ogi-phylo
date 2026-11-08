#pragma once
// C332 independent consumer: public declarations and predecessor input scaffold.
// No current producer implementation, layout, hook or runtime result was read.
#include "rs_spr_batch_fixture.hpp"
#include <ogi_phylo/rs_spr_descent_session.hpp>
#include <ogi_phylo/sampling.hpp>
#include <ogi/new.hpp>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

namespace u332 { namespace spr_detail {
using namespace ogi_phylo;
namespace scaffold=rs_spr_batch_test;
namespace input=rs_context_test;
constexpr uint64_t none=__UINT64_MAX__,mib=uint64_t{1}<<20,bytes=32*mib,work=1000000000;
[[noreturn]] inline void bad(const char* expression,int line){fprintf(stderr,"C332 SPR:%d %s\n",line,expression);abort();}
#define U332_SPR_CHECK(x) do {if(!(x))::u332::spr_detail::bad(#x,__LINE__);} while(false)
inline input::domain datum(){
 input::domain d{};d.sites=8;d.identity="C332-owned-four-leaf-eight-position";
 // Six distinct weighted classes favour ac|bd; the last ambiguity admits
 // A/C at a and fixes C at c. Reference is the b/d state in each column.
 constexpr uint8_t rows[8][4]{{2,1,2,1},{2,1,2,1},{1,2,1,2},{4,1,4,1},
     {1,4,1,4},{8,1,8,1},{8,1,8,1},{3,1,2,1}};
 constexpr uint8_t refs[8]{0,0,1,0,2,0,0,0};
 for(unsigned s=0;s<8;++s){d.reference[s]=refs[s];for(unsigned l=0;l<4;++l)d.masks[l][s]=rows[s][l];}
 return d;
}
using tree=scaffold::numeric;
struct value {uint64_t total{},ua{};};
// Exhaust all 4^(internal nodes) endpoint assignments independently of any
// producer DP, class packing, incoming rows or compressed observations.
inline value mathematical_score(const tree& t,const input::domain& d){
 value answer{};U332_SPR_CHECK(t.leaves==4&&t.count==7);
 for(unsigned s=0;s<d.sites;++s){uint64_t minimum=none;uint8_t endpoints{};
  for(unsigned assignment=0;assignment<64;++assignment){uint8_t state[7]{};
   for(unsigned n=4;n<7;++n)state[n]=uint8_t((assignment>>(2*(n-4)))&3);
   uint64_t changes{};
   for(unsigned n=0;n<7;++n){const auto& node=t.nodes[n];U332_SPR_CHECK(node.live);
    if(node.parent<0)continue;const auto parent=state[unsigned(node.parent)];
    changes+=n<4?uint64_t(!(d.masks[n][s]&(1u<<parent))):uint64_t(state[n]!=parent);
   }
   const auto endpoint=uint8_t(1u<<state[unsigned(t.root)]);
   if(changes<minimum){minimum=changes;endpoints=endpoint;}else if(changes==minimum)endpoints|=endpoint;
  }
  const auto closure=uint64_t(!(endpoints&(1u<<d.reference[s])));answer.total+=minimum+closure;answer.ua+=closure;
 }
 return answer;
}
struct optimum {tree winner{};value seed{},score{};uint64_t cuts{},moves{},cut{none},target{none},rank{};};
inline void mark(tree& t,int id,bool live){t.nodes[unsigned(id)].live=live;if(t.nodes[unsigned(id)].leaf<0){mark(t,t.nodes[unsigned(id)].left,live);mark(t,t.nodes[unsigned(id)].right,live);}}
// Explicit prune, parent suppression and edge subdivision. Ascending cut and
// target IDs plus strict improvement preserve the earliest mathematical rank.
inline optimum neighborhood(const tree& source,const input::domain& d){
 optimum out{};out.winner=source;out.seed=out.score=mathematical_score(source,d);uint64_t rank{};
 for(unsigned cut=0;cut<source.count;++cut){if(int(cut)==source.root)continue;++out.cuts;
  tree residual=source;const auto parent=source.nodes[cut].parent;U332_SPR_CHECK(parent>=0);
  const auto& p=source.nodes[unsigned(parent)];const auto bridge=p.left==int(cut)?p.right:p.left;const auto grand=p.parent;
  mark(residual,int(cut),false);residual.nodes[unsigned(parent)].live=false;residual.nodes[unsigned(bridge)].parent=grand;
  if(grand<0)residual.root=bridge;else{auto& g=residual.nodes[unsigned(grand)];(g.left==parent?g.left:g.right)=bridge;}
  for(unsigned target=0;target<source.count;++target){if(!residual.nodes[target].live||int(target)==bridge)continue;++rank;++out.moves;
   tree moved=residual;mark(moved,int(cut),true);const auto above=residual.nodes[target].parent;
   moved.nodes[unsigned(parent)]={above,int(cut),int(target),-1,true};moved.nodes[cut].parent=parent;moved.nodes[target].parent=parent;
   if(above<0)moved.root=parent;else{auto& a=moved.nodes[unsigned(above)];(a.left==int(target)?a.left:a.right)=parent;}
   const auto actual=mathematical_score(moved,d);if(actual.total<out.score.total){out.winner=moved;out.score=actual;out.cut=cut;out.target=target;out.rank=rank;}
  }
 }
 return out;
}
inline void retire(rs_fold& f){f.~rs_fold();::new(static_cast<void*>(&f))rs_fold{};U332_SPR_CHECK(!f.usable());}
inline load_options output(memory_budget& m){return {.memory=&m,.force_hash_collisions=true};}
inline void build(rs_fold& f,memory_budget& m,const char* shape="((a,b),(c,d))"){
 memory_budget raw{bytes};graph g{};error e{};rs_fold_metrics fm{};
 U332_SPR_CHECK(input::fixture(g,output(raw),e,shape,datum())&&f.initialize(g,output(m),rs_normalization::input_order_left_comb,{},fm,e));
}
inline rs_spr_limits limits(uint64_t tile=5){rs_spr_limits l{};l.reuse_inside=true;l.cut_batch=1;l.tile_classes=tile;l.work.max_work=work;return l;}
struct pool {
 memory_budget memory{128*mib};sampling_executor executor{};sampling_executor_plan plan{};unsigned workers{};
 explicit pool(unsigned n):workers(n){if(n>1){sampling_batch_options o{};o.memory=&memory;o.workers=n;o.aggregate_owned_bytes=512*mib;error e{};
  U332_SPR_CHECK(sampling_executor::requirements(n,o,plan,e)&&executor.initialize(n,o,e)&&memory.current()==plan.owned_bytes);}}
 ~pool(){
  // Observe the actual provider while it still exists, after the executor's
  // complete destruction. A fresh empty member keeps ordinary member cleanup
  // valid; no copied metrics are used as evidence of provider drainage.
  executor.~sampling_executor();U332_SPR_CHECK(!memory.current());
  ::new(static_cast<void*>(&executor))sampling_executor{};
 }
};
inline void checked_execution(const rs_spr_execution_metrics& x,uint64_t charged,unsigned workers,uint64_t scratch=128*mib){
 U332_SPR_CHECK(x.attempted&&x.completed&&x.workers_requested==workers&&x.workers_used<=workers&&x.lanes_peak<=workers&&x.scratch_peak_bytes<=scratch);
 U332_SPR_CHECK(x.succeeded+x.failed==x.submitted&&x.planning_work+x.kernel_work+x.reduction_work<=charged);
 if(x.submitted)U332_SPR_CHECK(x.prepared&&x.joined&&x.drained&&x.joins&&x.drains&&x.peak_active_jobs&&x.peak_active_jobs<=x.submitted);
 if(workers==1)U332_SPR_CHECK(!x.submitted&&!x.parallel_tiles&&!x.planning_work&&!x.reduction_work);
}
inline void witness(const rs_fold& f,const tree& expected,value wanted){
 U332_SPR_CHECK(f.usable()&&f.node_count()==7&&f.observations().leaf_count()==4&&f.observations().site_count()==8&&f.observations().class_count()==6);
 scaffold::same_topology(f,expected);const auto independently=mathematical_score(expected,datum());U332_SPR_CHECK(independently.total==wanted.total&&independently.ua==wanted.ua);
 error e{};const auto d=datum();for(unsigned l=0;l<4;++l)for(unsigned s=0;s<8;++s){uint8_t got{};U332_SPR_CHECK(f.mask(l,s+1,got,e)&&got==d.masks[l][s]);}
 U332_SPR_CHECK(f.observations().site_class(1)==f.observations().site_class(2));
 const auto* c=f.observations().class_info(f.observations().site_class(1));U332_SPR_CHECK(c&&c->weight==2&&c->reference==0);
 const auto identity=f.observations().reference_identity();U332_SPR_CHECK(identity.size==strlen(d.identity)&&!memcmp(identity.data,d.identity,identity.size));
 memory_budget q{bytes};rs_score_metrics score{};U332_SPR_CHECK(f.score({},score,e,&q)&&score.completed&&score.score==wanted.total&&score.ua_score==wanted.ua&&!q.current());
}
struct totals {uint64_t work{},kernel{},planning{},reduction{},jobs{},parallel{},tails{},serial_tiles{};};
inline totals sweep(const optimum& truth,unsigned workers,uint64_t tile,bool serial=false,uint64_t scratch=128*mib){
 memory_budget source_mem{bytes},query{bytes},owned{bytes};totals all{};
 {rs_fold source{};build(source,source_mem);pool runtime(workers);rs_spr_session s{};rs_spr_session_metrics m{};error e{};
  U332_SPR_CHECK(s.begin(source,query,limits(tile),m,e)&&m.sweep.seed_verified&&m.sweep.seed_score==15&&m.sweep.seed_ua_score==0);
  retire(source);U332_SPR_CHECK(source_mem.current());
  while(m.phase==rs_spr_session_phase::paused){const auto old=m;rs_spr_execution_metrics x{};
   U332_SPR_CHECK(serial?s.advance(1,m,e):s.advance_parallel(1,runtime.executor,{workers,scratch},m,x,e));
   U332_SPR_CHECK(m.sweep.work>=old.sweep.work&&m.sweep.work<=work&&m.completed_batches-old.completed_batches<=1);
   if(!serial){checked_execution(x,m.sweep.work-old.sweep.work,workers,scratch);all.kernel+=x.kernel_work;all.planning+=x.planning_work;all.reduction+=x.reduction_work;all.jobs+=x.submitted;all.parallel+=x.parallel_tiles;all.tails+=x.serial_tail_tiles;all.serial_tiles+=x.serial_tiles;
    if(scratch==1){U332_SPR_CHECK(!x.submitted&&!x.parallel_tiles);if(x.serial_tiles||x.serial_tail_tiles||x.kernel_work)U332_SPR_CHECK(x.serial_fallback);}}
   if(m.phase==rs_spr_session_phase::paused)U332_SPR_CHECK(!m.neighborhood_complete&&!m.retained&&m.sweep.seed_score==15&&m.sweep.seed_ua_score==0);
   U332_SPR_CHECK(runtime.memory.current()==runtime.plan.owned_bytes);
  }
  U332_SPR_CHECK(m.phase==rs_spr_session_phase::scanned&&m.neighborhood_complete&&m.sweep.cuts_completed==truth.cuts&&m.sweep.moves_scored==truth.moves&&m.sweep.target_class_cells==6*truth.moves);
  all.work=m.sweep.work;
  rs_fold result{},alias{};U332_SPR_CHECK(s.finish(result,output(owned),m,e)&&m.phase==rs_spr_session_phase::finished&&m.retained_score==truth.score.total&&m.retained_ua_score==truth.score.ua&&!m.retained_is_seed&&m.sweep.selected_cut==truth.cut&&m.sweep.selected_target==truth.target);
  U332_SPR_CHECK(alias.share_from(result,e));s.reset();U332_SPR_CHECK(!query.current());retire(result);witness(alias,truth.winner,truth.score);retire(alias);
 }U332_SPR_CHECK(!source_mem.current()&&!query.current()&&!owned.current());return all;
}
inline totals descent(const optimum& truth,unsigned workers,uint64_t tile){
 memory_budget source_mem{bytes},primary{bytes},alternate{bytes},query{bytes};totals all{};
 {rs_fold source{};build(source,source_mem);pool runtime(workers);rs_spr_descent_session s{};rs_spr_descent_limits l{};l.sweep=limits(tile);l.max_sweeps=4;rs_spr_descent_session_metrics m{};error e{};
  U332_SPR_CHECK(s.begin(source,output(primary),alternate,query,l,m,e));retire(source);uint64_t promotion{};
  while(m.phase==rs_spr_descent_session_phase::paused){const auto old=m;rs_spr_execution_metrics x{};U332_SPR_CHECK(s.advance_parallel(1,runtime.executor,{workers,128*mib},m,x,e));
   checked_execution(x,m.descent.work-old.descent.work,workers);all.kernel+=x.kernel_work;all.planning+=x.planning_work;all.reduction+=x.reduction_work;all.jobs+=x.submitted;all.parallel+=x.parallel_tiles;all.tails+=x.serial_tail_tiles;all.serial_tiles+=x.serial_tiles;
   U332_SPR_CHECK(m.descent.work<=work&&m.descent.work==m.descent.controller_work+m.descent.sweep_work&&m.descent.controller_work==1+m.descent.sweeps_attempted);
   U332_SPR_CHECK(m.descent.retained&&m.descent.seed_verified&&m.descent.seed_score==15&&m.descent.seed_ua_score==0&&m.descent.improvements<=1);
   if(m.descent.improvements!=promotion){promotion=m.descent.improvements;U332_SPR_CHECK(promotion==1&&m.descent.last_sweep.completed&&m.descent.last_sweep.verified&&m.descent.last_sweep.selected_cut==truth.cut&&m.descent.last_sweep.selected_target==truth.target);}
   U332_SPR_CHECK(m.descent.score==(promotion?8u:15u)&&m.descent.ua_score==0&&runtime.memory.current()==runtime.plan.owned_bytes);
  }
  U332_SPR_CHECK(m.phase==rs_spr_descent_session_phase::complete&&m.descent.completed&&m.descent.plateau&&promotion==1&&m.descent.sweeps_completed==2&&m.descent.moves_scored==38&&m.descent.cuts_completed==12&&m.descent.score==8&&m.descent.ua_score==0&&m.descent.last_sweep.selected_cut==none);
  all.work=m.descent.work;rs_fold result{};U332_SPR_CHECK(s.finish(result,m,e)&&m.phase==rs_spr_descent_session_phase::finished);s.reset();U332_SPR_CHECK(!query.current());witness(result,truth.winner,truth.score);retire(result);
 }U332_SPR_CHECK(!source_mem.current()&&!primary.current()&&!alternate.current()&&!query.current());return all;
}
inline void durable(const optimum& truth,unsigned from,unsigned to){
 char path[]="/tmp/ogi-c332-spr-XXXXXX";const auto fd=mkstemp(path);U332_SPR_CHECK(fd>=0&&!close(fd)&&!unlink(path));
 memory_budget source_mem{bytes},query{bytes},io{bytes};rs_spr_session_metrics prefix{};
 {rs_fold source{};build(source,source_mem);pool runtime(from);rs_spr_session s{};error e{};U332_SPR_CHECK(s.begin(source,query,limits(),prefix,e));rs_spr_execution_metrics x{};
  U332_SPR_CHECK(s.advance_parallel(1,runtime.executor,{from,128*mib},prefix,x,e)&&prefix.phase==rs_spr_session_phase::paused&&prefix.completed_batches==1);
  rs_spr_persistence_metrics saved{};U332_SPR_CHECK(s.checkpoint(path,io,{},saved,e)&&saved.completed&&saved.published&&!io.current());s.reset();retire(source);
 }U332_SPR_CHECK(!source_mem.current()&&!query.current());
 memory_budget fresh_mem{bytes},restored_query{bytes},owned{bytes};
 {rs_fold fresh{};build(fresh,fresh_mem);rs_spr_session s{};rs_spr_persistence_metrics restored{};error e{};
  U332_SPR_CHECK(s.restore(fresh,path,restored_query,io,{},restored,e)&&restored.restored&&restored.integrity_checked&&restored.carrier_matched&&!io.current());
  U332_SPR_CHECK(restored.session.completed_batches==prefix.completed_batches&&restored.session.sweep.work==prefix.sweep.work&&restored.session.next_source==prefix.next_source&&restored.search_limits.work.max_work==work);
  retire(fresh);pool runtime(to);auto m=restored.session;while(m.phase==rs_spr_session_phase::paused){rs_spr_execution_metrics x{};const auto before=m.sweep.work;U332_SPR_CHECK(s.advance_parallel(1,runtime.executor,{to,128*mib},m,x,e));checked_execution(x,m.sweep.work-before,to);}
  rs_fold result{};U332_SPR_CHECK(s.finish(result,output(owned),m,e)&&m.retained_score==8&&m.retained_ua_score==0);s.reset();U332_SPR_CHECK(!restored_query.current());witness(result,truth.winner,truth.score);retire(result);
 }U332_SPR_CHECK(!fresh_mem.current()&&!restored_query.current()&&!owned.current()&&!io.current()&&!unlink(path));
}
inline void descent_durable(const optimum& truth,unsigned from,unsigned to){
 char path[]="/tmp/ogi-c332-descent-XXXXXX";const auto fd=mkstemp(path);U332_SPR_CHECK(fd>=0&&!close(fd)&&!unlink(path));
 memory_budget source_mem{bytes},primary{bytes},alternate{bytes},query{bytes},io{bytes};rs_spr_descent_session_metrics prefix{};
 rs_spr_descent_limits l{};l.sweep=limits();l.max_sweeps=4;
 {rs_fold source{};build(source,source_mem);pool runtime(from);rs_spr_descent_session s{};error e{};
  U332_SPR_CHECK(s.begin(source,output(primary),alternate,query,l,prefix,e));retire(source);rs_spr_execution_metrics x{};
  U332_SPR_CHECK(s.advance_parallel(1,runtime.executor,{from,128*mib},prefix,x,e)&&prefix.phase==rs_spr_descent_session_phase::paused&&prefix.completed_batches==1&&prefix.descent.improvements==0);
  rs_spr_descent_persistence_metrics saved{};U332_SPR_CHECK(s.checkpoint(path,io,{},saved,e)&&saved.storage.completed&&saved.storage.published&&!io.current());s.reset();
 }U332_SPR_CHECK(!source_mem.current()&&!primary.current()&&!alternate.current()&&!query.current());
 memory_budget basis_mem{bytes},rp{bytes},ra{bytes},rq{bytes};
 {rs_fold basis{};build(basis,basis_mem,"((a,c),(b,d))");rs_spr_descent_session s{};rs_spr_descent_persistence_metrics restored{};error e{};
  U332_SPR_CHECK(s.restore(basis,path,output(rp),ra,rq,io,{},restored,e)&&restored.storage.restored&&restored.storage.integrity_checked&&!io.current());
  U332_SPR_CHECK(restored.session.completed_batches==prefix.completed_batches&&restored.session.descent.work==prefix.descent.work&&restored.session.descent.score==15&&restored.session.descent.retained_budget==2&&restored.search_limits.sweep.work.max_work==work);
  retire(basis);pool runtime(to);auto m=restored.session;while(m.phase==rs_spr_descent_session_phase::paused){const auto before=m.descent.work;rs_spr_execution_metrics x{};U332_SPR_CHECK(s.advance_parallel(1,runtime.executor,{to,128*mib},m,x,e));checked_execution(x,m.descent.work-before,to);}
  U332_SPR_CHECK(m.phase==rs_spr_descent_session_phase::complete&&m.descent.improvements==1&&m.descent.sweeps_completed==2&&m.descent.score==8&&m.descent.ua_score==0);
  rs_fold result{};U332_SPR_CHECK(s.finish(result,m,e));s.reset();U332_SPR_CHECK(!rq.current());witness(result,truth.winner,truth.score);retire(result);
 }U332_SPR_CHECK(!basis_mem.current()&&!rp.current()&&!ra.current()&&!rq.current()&&!io.current()&&!unlink(path));
}
} // namespace spr_detail
inline bool spr_lifecycle_cases(){
 using namespace spr_detail;const auto seed=scaffold::authored_tree("((a,b),(c,d))");const auto truth=neighborhood(seed,datum());
 U332_SPR_CHECK(truth.seed.total==15&&truth.seed.ua==0&&truth.score.total==8&&truth.score.ua==0&&truth.cut==0&&truth.target==2&&truth.rank==1&&truth.cuts==6&&truth.moves==20);
 const auto plateau=neighborhood(truth.winner,datum());U332_SPR_CHECK(plateau.score.total==8&&plateau.cut==none&&plateau.moves==18);
 const auto serial=sweep(truth,1,5,true),one=sweep(truth,1,5);U332_SPR_CHECK(serial.work==one.work);
 const auto four=sweep(truth,4,5),four_again=sweep(truth,4,5),changed=sweep(truth,4,4);
 U332_SPR_CHECK(four.parallel&&four.jobs&&four.serial_tiles&&changed.parallel&&four.work==four_again.work&&four.kernel==four_again.kernel&&four.planning==four_again.planning&&four.reduction==four_again.reduction);
 const auto low=sweep(truth,4,5,false,1);U332_SPR_CHECK(!low.jobs&&!low.parallel&&low.work==serial.work);
 const auto d1=descent(truth,1,5),d4=descent(truth,4,5),d4again=descent(truth,4,5);U332_SPR_CHECK(d1.work&&d4.parallel&&d4.jobs&&d4.work==d4again.work&&d4.kernel==d4again.kernel);
 durable(truth,1,4);durable(truth,4,1);descent_durable(truth,1,4);descent_durable(truth,4,1);puts("C332 SPR sweep+descent independent15/0->8/0; cuts6 seedmoves20 plateaumoves18 descentmoves38 rank1; workers1/4; odd/final; durable and retired owners: PASS");return true;
}
} // namespace u332
