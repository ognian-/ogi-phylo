#include "weighted_refresh_fixture.hpp"
#include <ogi_phylo/larch3.hpp>
#include <ogi_phylo/save_native.hpp>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
using namespace ogi_phylo;
namespace fc=final_context_test;
namespace {
constexpr uint64_t mib=uint64_t{1}<<20;
using chunk=larch3::resident_merger_auto_chunk_report;
using state=larch3::automatic_run_state;
using status=larch3::resident_merger_optimize_status_report;
int failures{};
void check(bool v,int line){if(!v){fprintf(stderr,"weight batch guard at %d\n",line);++failures;}}
#define CHECK(v) check(bool(v),__LINE__)
#define REQUIRE(v) do{if(!(v)){check(false,__LINE__);return;}}while(false)
template<class T>struct saved{uint8_t bytes[sizeof(T)]{};explicit saved(const T& v){memcpy(bytes,&v,sizeof v);}bool matches(const T& v)const{return !memcmp(bytes,&v,sizeof v);}};
struct ledger{uint64_t current,peak,allocations,copies,scratch,scratch_peak;};
ledger observe(const memory_budget& m){return {m.current(),m.peak(),m.allocation_count(),m.tracked_copy_bytes(),m.scratch_current(),m.scratch_peak()};}
bool same(ledger a,ledger b){return a.current==b.current&&a.peak==b.peak&&a.allocations==b.allocations&&a.copies==b.copies&&a.scratch==b.scratch&&a.scratch_peak==b.scratch_peak;}
bool same_owner(const status& a,const status& b){return a.current_revision==b.current_revision&&a.status.nodes==b.status.nodes&&a.status.edges==b.status.edges&&a.status.phase==b.status.phase;}
larch3::workspace_options options(){larch3::workspace_options o{};o.storage=storage_backend::cdra;o.workers=4;o.aggregate_bytes=512*mib;
 o.max_nodes=128;o.max_edges=512;o.merge_bytes=32*mib;o.output_bytes=o.controller_bytes=16*mib;o.working_bytes=o.score_bytes=o.seed_bytes=8*mib;
 o.max_search_nodes=64;o.max_search_leaves=8;o.tile_sites=2;return o;}
larch3::automatic_run_options operation(){larch3::automatic_run_options p{};p.total_iterations=3;p.rounds.max_iterations=1;p.rounds.patience=10;
 auto& n=p.rounds;n.sample_seed=1979;n.source_bytes=n.initial_tree_bytes=16*mib;n.sampling_domain=tree_sampling_domain::minimum_edge_weight;
 n.selection.switch_after=100;n.selection.min_leaves=2;n.selection.max_leaves=8;n.selection.selection_seed=1979;n.selection.radius=2;n.selection.pair_cap=64;
 n.radii.max_stages=1;n.radii.scoring.query_bytes=0;n.radii.scoring.delta_ceiling=-1;return p;}
bool open(larch3::workspace& w,const char* path,larch3::merger_handle& h,error& e){larch3::object_handle input{};larch3::resident_merger_begin_report r{};
 return w.load("base",path,input,e)&&w.begin_merger("builder",input,h,r,e)&&w.drop_graph(input,e);}
void released(const chunk& r){const auto& n=r.work.rounds;const auto& b=n.last.last;
 CHECK(!n.initial_source.current_bytes&&!n.last.refresh_source.current_bytes&&!b.common.controller.current_bytes&&!b.parallel.working.current_bytes&&!b.parallel.scoring.current_bytes&&
   !b.generation.scoring.current_bytes&&!b.verification.scoring.current_bytes&&!r.work.objective.source.current_bytes&&!r.work.objective.controller.current_bytes);
 for(unsigned i=0;i<4;++i)CHECK(!n.initial_trees[i].current_bytes&&!b.common.extracted[i].current_bytes&&!b.common.working[i].current_bytes&&
   !b.common.assigned[i].current_bytes&&!b.common.phase.jobs[i].scoring_budget.current_bytes&&!b.query[i].current_bytes);}
void observed(const chunk& r,uint64_t count,uint64_t first){const auto& n=r.work.rounds;const auto& initial=n.initial;const auto& t=n.iterations[0];
 CHECK(r.admitted&&r.completed&&r.count==count&&n.completed&&n.count==count&&n.completed_iterations==1&&r.after.objective_observed&&
   __builtin_isfinite(r.after.observed_sampled_edge_weight)&&__builtin_isfinite(r.after.best_sampled_edge_weight)&&
   r.after.observed_sampled_edge_weight==-.5&&r.after.best_sampled_edge_weight==-.5&&!r.after.best_observed_objective);
 CHECK(initial.complete&&initial.count==count&&!initial.preparation.attempted&&initial.weight_preparation.prepared&&
   initial.weight_preparation.minimum_weight==-.5&&initial.weight_preparation.dp_nodes==initial.snapshot.nodes&&initial.weight_preparation.dp_edges==initial.snapshot.edges&&
   initial.sampling.submitted==count&&initial.sampling.succeeded==count&&initial.assignment.submitted==count&&initial.assignment.succeeded==count);
 CHECK(t.objective_observed&&t.observed_sampled_edge_weight==-.5&&t.best_sampled_edge_weight==-.5&&t.observed_weight_sample_id==first&&
   !t.observed_pre_iteration_objective&&!t.best_observed_objective&&n.objective_observed&&n.observed_sampled_edge_weight==-.5&&n.best_sampled_edge_weight==-.5);
 for(uint64_t i=0;i<count;++i)CHECK(initial.rows[i].active&&initial.rows[i].id==first+i&&__builtin_isfinite(initial.rows[i].sampling.selected_edge_weight)&&initial.rows[i].sampling.selected_edge_weight==-.5);
 for(uint64_t i=count;i<4;++i)CHECK(!initial.rows[i].active&&!n.initial_trees[i].allocations);released(r);}
struct preparation{uint64_t source_peak,source_current,payload,count_payload;};
void boundary(const char* path,uint64_t count,bool enough,preparation& result){auto o=options();
 // MAIN64 + MERGE32 + CTRL16 + one SOURCE16 + COUNT*(TREE16+EXTRACT16+WORK8+ASSIGNED16).
 const auto expected=(128+56*count)*mib;o.aggregate_bytes=expected-uint64_t(!enough);memory_budget main{64*mib};error e{};
 {larch3::workspace w{main,o};larch3::merger_handle h{};REQUIRE(open(w,path,h,e));auto p=operation();p.rounds.sampling_policy=minimum_sampling_policy::full_minimum_trees;
  const auto before=observe(main);const auto held=w.reserved_bytes();state cursor{};const saved unchanged{cursor};chunk r{};
  CHECK(w.collect_merger_auto_chunk(h,12,count,p,cursor,r,e)==enough&&r.work.reserved_bytes==expected&&r.work.rounds.reserved_bytes==expected&&w.reserved_bytes()==held&&!w.object_count());
  if(!enough)CHECK(e.code==errc::resource_limit&&!strcmp(e.message,"automatic MAX phase LIMITs exceed aggregate capacity")&&!r.admitted&&
    unchanged.matches(cursor)&&!r.work.rounds.initial.snapshot.attempted&&!r.work.public_add_attempts&&same(before,observe(main)));
  else{observed(r,count,12);const auto& n=r.work.rounds;const auto& prep=n.initial.weight_preparation;
    CHECK(cursor.count==count&&cursor.progress.next_iteration==1&&cursor.progress.public_add_attempts==count&&n.baseline_added==count&&!n.alternatives_added&&
      prep.minimum_trees==1&&prep.count_payload_bytes&&prep.payload_bytes&&n.initial_source.limit_bytes==16*mib&&main.current()==before.current);
    result={n.initial_source.peak_bytes,n.initial.sampling_source_current_bytes,prep.payload_bytes,prep.count_payload_bytes};}
  released(r);
 }CHECK(!main.current());}
void resume_constraints(const char* path){memory_budget main{64*mib};error e{};
 {larch3::workspace w{main,options()};larch3::merger_handle h{};REQUIRE(open(w,path,h,e));auto p=operation();state cursor{};chunk r{};
  REQUIRE(w.collect_merger_auto_chunk(h,12,4,p,cursor,r,e));observed(r,4,12);const saved original{cursor};status before{},after{};REQUIRE(w.inspect_merger_automatic(h,before,e));
  const uint64_t changes[]{2,5};for(auto changed:changes){const auto memory=observe(main);CHECK(!w.collect_merger_auto_chunk(h,12,changed,p,cursor,r,e)&&e.code==errc::invalid_graph&&
    !strcmp(e.message,"automatic run binding or fixed configuration changed; reset state to begin anew")&&!r.admitted&&!r.work.rounds.initial.snapshot.attempted&&
    !r.work.public_add_attempts&&original.matches(cursor)&&same(memory,observe(main)));REQUIRE(w.inspect_merger_automatic(h,after,e));CHECK(same_owner(before,after));released(r);}
  const double invalid[]{__builtin_nan(""),__builtin_inf(),-__builtin_inf()};
  for(auto value:invalid)for(unsigned field=0;field<2;++field){auto bad=cursor;if(field)bad.progress.best_sampled_edge_weight=value;else bad.progress.observed_sampled_edge_weight=value;
    const saved unchanged{bad};const auto memory=observe(main);CHECK(!w.collect_merger_auto_chunk(h,12,4,p,bad,r,e)&&e.code==errc::invalid_graph&&
      !strcmp(e.message,"automatic run edge-weight observations must be finite")&&!r.admitted&&!r.work.rounds.initial.snapshot.attempted&&unchanged.matches(bad)&&same(memory,observe(main)));
    REQUIRE(w.inspect_merger_automatic(h,after,e));CHECK(same_owner(before,after));released(r);}
  auto drift=p;drift.drift.enabled=true;state fresh{};const saved unchanged{fresh};const auto memory=observe(main);
  CHECK(!w.collect_merger_auto_chunk(h,12,4,drift,fresh,r,e)&&e.code==errc::invalid_graph&&!strcmp(e.message,"edge-weight automatic sampling requires disabled drift")&&
    !r.admitted&&!r.work.rounds.initial.snapshot.attempted&&!r.work.public_add_attempts&&unchanged.matches(fresh)&&original.matches(cursor)&&same(memory,observe(main)));
  REQUIRE(w.inspect_merger_automatic(h,after,e));CHECK(same_owner(before,after));released(r);
  REQUIRE(w.collect_merger_auto_chunk(h,12,4,p,cursor,r,e));observed(r,4,16);CHECK(cursor.progress.next_iteration==2&&cursor.progress.public_add_attempts==8&&cursor.progress.idle_iterations==1);
 }CHECK(!main.current());}
void failure_prefix_and_retirement(const char* path){memory_budget main{64*mib},scratch{16*mib};error e{};
 {larch3::workspace w{main,options()};larch3::merger_handle h{};REQUIRE(open(w,path,h,e));larch3::object_handle prior{};larch3::resident_merger_prepared_publish_report pub{};
  REQUIRE(w.publish_merger_prepared("prior",h,prior,pub,e));const auto* kept=w.graph_view(prior,e);REQUIRE(kept);fitch_test::frozen frozen{*kept};
  auto p=operation();p.rounds.radii.max_stages=2;p.rounds.radii.refresh_whole=true;p.rounds.radii.refresh_seed=1979;p.rounds.radii.refresh_source_bytes=1;
  p.rounds.radii.scoring.delta_ceiling=0;p.rounds.radii.scoring.all_scored=true;state cursor{};chunk r{};const auto current=main.current(),held=w.reserved_bytes();
  CHECK(!w.collect_merger_auto_chunk(h,12,2,p,cursor,r,e)&&e.code==errc::resource_limit&&r.admitted&&!r.completed&&cursor.progress.terminal&&cursor.progress.failed&&
    !cursor.progress.next_iteration&&cursor.progress.attempted_iterations==1&&!cursor.progress.completed_iterations&&!cursor.progress.objective_observed);
  const auto& n=r.work.rounds;CHECK(n.initial.complete&&n.initial.count==2&&n.initial.weight_preparation.prepared&&n.baseline_added==2&&n.alternatives_added==2&&
    r.work.public_add_attempts==4&&cursor.progress.public_add_attempts==4&&n.last.stages[0].negative&&n.last.last_refresh.snapshot.attempted&&
    !n.last.last_refresh.snapshot.complete&&!n.iterations[0].objective_observed&&n.initial.rows[0].sampling.selected_edge_weight==-.5&&
    n.initial.rows[1].sampling.selected_edge_weight==-.5&&main.current()==current&&w.reserved_bytes()==held&&frozen.unchanged(*kept));released(r);
  const saved terminal{cursor};const auto memory=observe(main);CHECK(!w.collect_merger_auto_chunk(h,12,2,p,cursor,r,e)&&e.code==errc::invalid_graph&&!r.admitted&&
    terminal.matches(cursor)&&same(memory,observe(main))&&frozen.unchanged(*kept));released(r);
  cursor={};p=operation();REQUIRE(w.collect_merger_auto_chunk(h,12,2,p,cursor,r,e));observed(r,2,12);CHECK(cursor.progress.next_iteration==1&&!cursor.progress.failed&&frozen.unchanged(*kept));
  larch3::resident_merger_retire_report retired{};REQUIRE(w.retire_merger(h,retired,e));CHECK(frozen.unchanged(*kept));
  larch3::merger_handle fresh{};REQUIRE(open(w,path,fresh,e));CHECK(fresh.owner==h.owner&&fresh.generation!=h.generation);const saved old_binding{cursor};const auto after_retire=observe(main);
  CHECK(!w.collect_merger_auto_chunk(fresh,12,2,p,cursor,r,e)&&e.code==errc::invalid_graph&&!r.admitted&&old_binding.matches(cursor)&&same(after_retire,observe(main))&&frozen.unchanged(*kept));
  cursor={};REQUIRE(w.collect_merger_auto_chunk(fresh,12,2,p,cursor,r,e));observed(r,2,12);
  // Dense validation materializes genomes and records source copy bytes; run
  // both validators after every frozen-metrics check.
  CHECK(frozen.unchanged(*kept)&&validate_semantics(*kept,{.memory=&scratch},e)&&validate_semantics_dense(*kept,{.memory=&scratch},e));REQUIRE(w.drop_graph(prior,e));
 }CHECK(!main.current()&&!scratch.current());}
fc::model simple(){fc::model m{};m.nodes=6;m.name[3]='c';m.name[4]='a';m.name[5]='b';fc::add(m,0,1,0,-.5f);fc::add(m,1,2,0,0);fc::add(m,1,3,1,0);fc::add(m,2,4,0,0);fc::add(m,2,5,1,0);return m;}
fc::model improving(){const auto source=weighted_refresh_test::initial();fc::model m{};m.nodes=source.tree.count;
 for(uint64_t n=0;n<m.nodes;++n){m.name[n]=source.names[n];for(unsigned p=0;p<3;++p)m.state[n][p]=uint8_t(source.tree.nodes[n].bases[p]);}
 // A real strict R2 winner reaches refresh after its durable imports. All
 // original stored edge weights are zero except the mandatory UA weight.
 for(uint64_t n=0;n<m.nodes;++n)for(uint64_t c=0;c<source.tree.nodes[n].degree;++c)fc::add(m,n,source.tree.nodes[n].children[c],c,n?0.0f:-.5f);return m;}
} // namespace
int main(){char directory[]="/tmp/ogi-weight-batch-guards-XXXXXX";if(!mkdtemp(directory))return 1;char paths[2][512]{};
 for(unsigned i=0;i<2;++i){snprintf(paths[i],sizeof paths[i],"%s/source%u.pb",directory,i);memory_budget source{16*mib},writer{8*mib};graph g{};error e{};
  if(!fc::emit(i?improving():simple(),g,{.memory=&source},e)||!save_native(g,paths[i],writer,e))return 1;}
 preparation two{},four{},unused{};boundary(paths[0],2,false,unused);boundary(paths[0],2,true,two);boundary(paths[0],4,false,unused);boundary(paths[0],4,true,four);
 CHECK(two.source_peak&&two.source_peak==four.source_peak&&two.source_current==four.source_current&&two.payload==four.payload&&two.count_payload==four.count_payload);
 resume_constraints(paths[0]);failure_prefix_and_retirement(paths[1]);for(const auto* path:paths)CHECK(!unlink(path));CHECK(!rmdir(directory));
 if(!failures)puts("weight batch guards pass: COUNT2/4 exact/-1 reservations, one SOURCE/weightDP/count owner, finite all-row first-tie observations, changedCOUNT/finite-state/drift cheap rejection, real strict-winner durable failure prefix, reset/retirement and source-free prior");return failures?1:0;}
