#pragma once
// ORIGINAL App372 archive client. Only public headers and the completed closed
// App357 literal transport/score fixture were inspected. No selected producer
// source, diff, handoff, output, log, executable or runtime supplied an oracle.
#include "app367/closed/rs_local_spr_original_fixture.hpp"
#include <ogi_phylo/rs_local_spr_session.hpp>
#include <ogi_phylo/rs_checkpoint.hpp>
#include <sys/stat.h>
#include <unistd.h>

namespace archive372 {
using namespace ogi_phylo;
namespace old=local357;
constexpr uint64_t mib=uint64_t{1}<<20,none=__UINT64_MAX__,work=1000000000;
inline const char* phase="archive setup";
[[noreturn]] inline void fail(const char* expression,int line){
  fprintf(stderr,"App372 independent archive:%d %s phase=%s\n",line,expression,phase);abort();
}
#define ARCH372(x) do{if(!(x))::archive372::fail(#x,__LINE__);}while(false)

inline old::tree literal(){
  old::tree t{};t.leaves=t.count=10;
  for(unsigned i=0;i<t.leaves;++i)t.nodes[i].leaf=int(i);
  int local=old::join(t,0,1);for(unsigned leaf=2;leaf<6;++leaf)local=old::join(t,local,int(leaf));
  t.part=local;
  const auto left=old::join(t,6,7),right=old::join(t,8,9);
  t.root=old::join(t,t.part,old::join(t,left,right));return t;
}
inline rs_local_spr_search_limits search(unsigned batch){
  ARCH372(batch>=1&&batch<=8);rs_local_spr_search_limits x{};
  x.local.kernel.work.max_work=work;x.local.kernel.max_classes=64;x.local.kernel.tile_classes=2;
  x.local.max_nodes=127;x.local.max_moves=100000;x.local.max_trials=100000;
  x.local.workers=1;x.local.cut_batch=batch;
  x.starts=3;x.max_sweeps=3;x.perturbations=1;x.max_keys=128;x.max_donors=8;return x;
}
inline rs_spr_persistence_limits persistence(){
  rs_spr_persistence_limits x{};x.work.max_work=work;x.max_bytes=8*mib;x.max_record_bytes=4*mib;return x;
}
inline void path(char (&out)[1024],const char* directory,const char* leaf){
  const int n=snprintf(out,sizeof out,"%s/%s",directory,leaf);ARCH372(n>0&&size_t(n)<sizeof out);
}
inline void erase(const char* p){if(access(p,F_OK)==0)ARCH372(unlink(p)==0);}
inline bool exists(const char* p){return access(p,F_OK)==0;}

struct roles {
  memory_budget observations,context,owner,scratch,control,output;
  explicit roles(uint64_t bytes=64*mib):observations{bytes},context{bytes},owner{bytes},scratch{bytes},control{bytes},output{bytes}{}
  explicit roles(const uint64_t (&caps)[6]):observations{caps[0]},context{caps[1]},owner{caps[2]},scratch{caps[3]},control{caps[4]},output{caps[5]}{}
  rs_local_spr_session_budgets budgets(){return {&observations,&context,&owner,&scratch,&control};}
  load_options options(){return {.memory=&output,.storage=storage_backend::chain,.max_nodes=100000,.max_edges=200000};}
  bool empty()const{return !observations.current()&&!context.current()&&!owner.current()&&!scratch.current()&&!control.current()&&!output.current();}
};
struct prepared {
  memory_budget observations{64*mib},context_memory{32*mib},query{16*mib},owner{32*mib},scratch{16*mib};
  old::tree tree{literal()};old::data input{};
  rs_fold source{};rs_context context{};rs_local_spr local{};
  rs_local_spr_preparation_metrics preparation{};
  explicit prepared(unsigned batch){
    old::initialize(source,observations,tree,input);uint64_t ids[old::max_nodes]{};
    old::coordinates(source,source.root(),tree,tree.root,ids);
    rs_context_metrics c{};error e{};auto policy=search(batch);
    ARCH372(context.initialize(source,ids[unsigned(tree.part)],context_memory,query,policy.local.kernel,c,e));
    ARCH372(local.initialize(context,owner,scratch,policy.local,preparation,e)&&preparation.prepared&&preparation.nodes==11);
  }
};
inline void verify(const rs_fold& f,const old::data& input,uint64_t total,uint64_t ua){
  const auto t=old::read_tree(f);const auto direct=old::score(t,input);
  ARCH372(direct.total==total&&direct.ua==ua);old::check_observations(f,t,input);
  memory_budget query{16*mib};rs_score_metrics scored{};error e{};
  ARCH372(f.score({work},scored,e,&query)&&scored.completed&&scored.score==direct.total&&scored.ua_score==direct.ua);
  ARCH372(!query.current());
}
inline void same_progress(const rs_local_spr_session_metrics& a,const rs_local_spr_session_metrics& b){
  ARCH372(a.phase==b.phase&&a.advances==b.advances&&a.setup_work==b.setup_work&&a.clone_work==b.clone_work);
  ARCH372(a.limits.local.cut_batch==b.limits.local.cut_batch&&a.limits.starts==b.limits.starts&&a.limits.max_sweeps==b.limits.max_sweeps);
  const auto& x=a.search;const auto& y=b.search;
  ARCH372(x.outcome==y.outcome&&x.stop==y.stop&&x.work==y.work&&x.next_rng_state==y.next_rng_state&&x.attempted_rng_state==y.attempted_rng_state&&x.rng_draws==y.rng_draws);
  ARCH372(x.starts_attempted==y.starts_attempted&&x.starts_finished==y.starts_finished&&x.moves_scored==y.moves_scored&&x.strict_steps==y.strict_steps);
  ARCH372(x.score==y.score&&x.ua_score==y.ua_score&&x.retained==y.retained&&x.completed==y.completed&&x.cancelled==y.cancelled);
  ARCH372(x.batch.requested==y.batch.requested&&x.batch.batches_started==y.batch.batches_started&&x.batch.batches_completed==y.batch.batches_completed&&x.batch.freezes==y.batch.freezes);
}
inline void finish(rs_local_spr_session& session,rs_local_spr_session_metrics& last,const old::data& input){
  error e{};ARCH372(session.advance(none,last,e));
  ARCH372(last.phase==rs_local_spr_session_phase::complete||last.phase==rs_local_spr_session_phase::stopped);
  rs_local_spr_collection points{};ARCH372(session.finish(points,last,e)&&points.usable()&&last.search.retained);
  const auto* best=points.best_view(e);ARCH372(best);verify(*best,input,last.search.score,last.search.ua_score);
  for(uint64_t i=0;i<points.donor_count();++i){const auto* donor=points.donor_at(i,e);ARCH372(donor);const auto t=old::read_tree(*donor);const auto direct=old::score(t,input);verify(*donor,input,direct.total,direct.ua);}
}
} // namespace archive372
