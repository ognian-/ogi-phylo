#include "weighted_refresh_fixture.hpp"
#include <ogi_phylo/larch3.hpp>
#include <ogi_phylo/save_native.hpp>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
using namespace ogi_phylo;namespace fc=final_context_test;
namespace {
constexpr uint64_t mib=uint64_t{1}<<20;using domain=tree_sampling_domain;using chunk=larch3::resident_merger_auto_chunk_report;using state=larch3::automatic_run_state;using status=larch3::resident_merger_optimize_status_report;
int failures{};void check(bool v,int line){if(!v){fprintf(stderr,"weight domain guard at %d\n",line);++failures;}}
#define CHECK(v) check(bool(v),__LINE__)
#define REQUIRE(v) do{if(!(v)){check(false,__LINE__);return;}}while(false)
template<class T>struct saved{uint8_t bytes[sizeof(T)]{};explicit saved(const T& v){memcpy(bytes,&v,sizeof v);}bool matches(const T& v)const{return !memcmp(bytes,&v,sizeof v);}};
struct ledger{uint64_t current,peak,allocations,copies,scratch,scratch_peak;};
ledger observe(const memory_budget& m){return {m.current(),m.peak(),m.allocation_count(),m.tracked_copy_bytes(),m.scratch_current(),m.scratch_peak()};}
bool same(ledger a,ledger b){return !memcmp(&a,&b,sizeof a);}
larch3::workspace_options options(){larch3::workspace_options o{};o.storage=storage_backend::cdra;o.workers=1;o.aggregate_bytes=512*mib;o.max_nodes=128;o.max_edges=512;
  o.merge_bytes=32*mib;o.output_bytes=o.controller_bytes=16*mib;o.working_bytes=o.score_bytes=o.seed_bytes=8*mib;o.max_search_nodes=64;o.max_search_leaves=8;o.tile_sites=2;return o;}
larch3::automatic_run_options operation(){larch3::automatic_run_options p{};p.total_iterations=3;p.rounds.max_iterations=1;p.rounds.patience=10;p.rounds.sample_seed=1979;
  p.rounds.selection.switch_after=100;p.rounds.selection.min_leaves=2;p.rounds.selection.max_leaves=8;p.rounds.selection.selection_seed=1979;p.rounds.selection.radius=2;p.rounds.selection.pair_cap=8;
  p.rounds.radii.max_stages=1;p.rounds.radii.scoring.query_bytes=0;p.rounds.radii.scoring.delta_ceiling=-1;p.rounds.source_bytes=p.rounds.initial_tree_bytes=16*mib;p.rounds.sampling_domain=domain::minimum_edge_weight;return p;}
fc::model model(float weight){fc::model m{};m.nodes=6;m.name[3]='c';m.name[4]='a';m.name[5]='b';fc::add(m,0,1,0,-0.0f);fc::add(m,1,2,0,0);fc::add(m,1,3,1,0);fc::add(m,2,4,0,0);fc::add(m,2,5,1,weight);return m;}
fc::model refresh_model(){const auto source=weighted_refresh_test::initial();fc::model m{};m.nodes=source.tree.count;
  for(uint64_t n=0;n<m.nodes;++n){m.name[n]=source.names[n];for(unsigned p=0;p<3;++p)m.state[n][p]=uint8_t(source.tree.nodes[n].bases[p]);}
  // The mature CT topology has a strict R2 winner. A mandatory UA weight
  // keeps the original sampled objective -.5 as positive-weight moves accrue.
  for(uint64_t n=0;n<m.nodes;++n)for(uint64_t c=0;c<source.tree.nodes[n].degree;++c)fc::add(m,n,source.tree.nodes[n].children[c],c,n?0.0f:-.5f);return m;}
bool open(larch3::workspace& w,const char* path,larch3::merger_handle& h,error& e){larch3::object_handle g{};larch3::resident_merger_begin_report r{};return w.load("base",path,g,e)&&w.begin_merger("builder",g,h,r,e)&&w.drop_graph(g,e);}
void released(const chunk& r){const auto& n=r.work.rounds;const auto& b=n.last.last;CHECK(!n.initial_source.current_bytes&&!n.last.refresh_source.current_bytes&&!b.common.controller.current_bytes&&!b.parallel.working.current_bytes&&!b.parallel.scoring.current_bytes);
  for(unsigned i=0;i<4;++i)CHECK(!n.initial_trees[i].current_bytes&&!b.common.extracted[i].current_bytes&&!b.common.working[i].current_bytes&&!b.common.assigned[i].current_bytes&&!b.query[i].current_bytes);}
bool same_owner(const status& a,const status& b){return a.current_revision==b.current_revision&&a.status.nodes==b.status.nodes&&a.status.edges==b.status.edges&&a.status.phase==b.status.phase;}
void observation(const chunk& r,double expected){CHECK(r.admitted&&r.completed&&r.after.objective_observed&&r.after.observed_sampled_edge_weight==expected&&r.after.best_sampled_edge_weight==expected&&!r.after.best_observed_objective);
  const auto& n=r.work.rounds;CHECK(n.objective_observed&&n.observed_sampled_edge_weight==expected&&n.best_sampled_edge_weight==expected&&!n.observed_pre_iteration_objective&&!n.best_observed_objective&&
    !n.initial.preparation.attempted&&n.initial.weight_preparation.prepared&&n.initial.weight_preparation.minimum_weight==expected&&n.initial.rows[0].sampling.selected_edge_weight==expected);released(r);}
void early_constraints(const char* path){memory_budget main{64*mib};error e{};{larch3::workspace w{main,options()};larch3::merger_handle h{};REQUIRE(open(w,path,h,e));auto p=operation();chunk r{};
  REQUIRE(w.begin_merger_automatic(h,12,p,r,e));observation(r,-.5);status before{},after{};REQUIRE(w.inspect_merger_automatic(h,before,e));const saved cursor{before.state};
  for(unsigned variant=0;variant<3;++variant){auto bad=p;if(variant==1)bad.drift.enabled=true;if(variant==2)bad.rounds.sampling_policy=minimum_sampling_policy(255);state fresh{};const saved unchanged{fresh};const auto memory=observe(main);
    CHECK(!w.collect_merger_auto_chunk(h,12,variant==0?5:1,bad,fresh,r,e)&&e.code==(variant==0?errc::resource_limit:errc::invalid_graph)&&
      (variant!=0||strstr(e.message,"automatic chunk needs count/chunk1..4"))&&!r.admitted&&!r.work.rounds.initial.snapshot.attempted&&!r.work.public_add_attempts&&unchanged.matches(fresh)&&same(memory,observe(main)));
    REQUIRE(w.inspect_merger_automatic(h,after,e));CHECK(cursor.matches(after.state)&&same_owner(before,after));released(r);}
  auto bad=p;bad.drift.enabled=true;const auto memory=observe(main);CHECK(!w.begin_merger_automatic(h,12,bad,r,e)&&!r.admitted&&!r.work.rounds.initial.snapshot.attempted&&same(memory,observe(main)));
  REQUIRE(w.inspect_merger_automatic(h,after,e));CHECK(cursor.matches(after.state)&&same_owner(before,after));
  auto legacy=p.rounds;legacy.patience=4;legacy.sampling_domain=domain::minimum_records;larch3::resident_merger_auto_rounds_report old{};REQUIRE(w.collect_merger_auto_rounds(h,12,2,legacy,old,e));
  CHECK(old.completed&&old.count==2&&old.initial.preparation.prepared&&!old.initial.weight_preparation.attempted&&old.baseline_added==2&&!old.observed_sampled_edge_weight&&!old.best_sampled_edge_weight);
 }CHECK(!main.current());}
void progress_and_revision(const char* path,const char* lower){memory_budget main{64*mib},scratch{8*mib};error e{};
 {larch3::workspace w{main,options()};larch3::merger_handle h{};REQUIRE(open(w,path,h,e));larch3::object_handle prior{};larch3::resident_merger_prepared_publish_report pub{};
  REQUIRE(w.publish_merger_prepared("prior",h,prior,pub,e));const auto* kept=w.graph_view(prior,e);REQUIRE(kept);fitch_test::frozen frozen{*kept};auto p=operation();state cursor{};chunk r{};
  REQUIRE(w.collect_merger_auto_chunk(h,12,1,p,cursor,r,e));observation(r,-.5);CHECK(cursor.progress.next_iteration==1&&cursor.progress.public_add_attempts==1);status before{},after{};REQUIRE(w.inspect_merger_automatic(h,before,e));
  const double invalid[]{__builtin_nan(""),__builtin_inf(),-__builtin_inf()};for(auto value:invalid)for(unsigned field=0;field<2;++field){auto bad=cursor;
    if(field)bad.progress.best_sampled_edge_weight=value;else bad.progress.observed_sampled_edge_weight=value;const saved unchanged{bad};const auto memory=observe(main);
    CHECK(!w.collect_merger_auto_chunk(h,12,1,p,bad,r,e)&&e.code==errc::invalid_graph&&!r.admitted&&!r.work.rounds.initial.snapshot.attempted&&unchanged.matches(bad)&&same(memory,observe(main)));
    REQUIRE(w.inspect_merger_automatic(h,after,e));CHECK(same_owner(before,after)&&frozen.unchanged(*kept));released(r);}
  auto bad=cursor;bad.operation.rounds.sampling_domain=domain::minimum_records;const saved unchanged{bad};CHECK(!w.collect_merger_auto_chunk(h,12,1,p,bad,r,e)&&!r.admitted&&unchanged.matches(bad));
  r.operation=p;REQUIRE(w.collect_merger_auto_chunk(h,12,1,r.operation,cursor,r,e));observation(r,-.5);CHECK(r.first_iteration==1&&cursor.progress.next_iteration==2&&cursor.progress.public_add_attempts==2&&cursor.progress.idle_iterations==1);
  const auto revision=cursor.progress.mutation_revision;larch3::object_handle duplicate{};larch3::resident_merger_add_report added{};REQUIRE(w.load("lower",lower,duplicate,e)&&w.add_merger(h,duplicate,added,e)&&w.drop_graph(duplicate,e));
  REQUIRE(w.inspect_merger_automatic(h,before,e));CHECK(before.current_revision>revision);const saved stale{cursor};const auto memory=observe(main);
  CHECK(!w.collect_merger_auto_chunk(h,12,1,p,cursor,r,e)&&!r.admitted&&stale.matches(cursor)&&same(memory,observe(main))&&frozen.unchanged(*kept));
  cursor={};REQUIRE(w.collect_merger_auto_chunk(h,12,1,p,cursor,r,e));observation(r,-1);REQUIRE(w.inspect_merger_automatic(h,after,e));CHECK(cursor.progress.next_iteration==1&&cursor.progress.mutation_revision==after.current_revision);
  larch3::resident_merger_retire_report retired{};REQUIRE(w.retire_merger(h,retired,e));CHECK(frozen.unchanged(*kept)&&validate_semantics(*kept,{.memory=&scratch},e)&&validate_semantics_dense(*kept,{.memory=&scratch},e));REQUIRE(w.drop_graph(prior,e));
 }CHECK(!main.current()&&!scratch.current());}
void admission(const char* path,bool enough,bool counted){auto o=options();o.aggregate_bytes=184*mib-uint64_t(!enough);memory_budget main{64*mib};error e{};
 {larch3::workspace w{main,o};larch3::merger_handle h{};REQUIRE(open(w,path,h,e));auto p=operation();p.rounds.sampling_policy=counted?minimum_sampling_policy::full_minimum_trees:minimum_sampling_policy::local_edges;
  const auto memory=observe(main);const auto held=w.reserved_bytes();state cursor{};chunk r{};CHECK(w.collect_merger_auto_chunk(h,12,1,p,cursor,r,e)==enough&&r.work.reserved_bytes==184*mib&&w.reserved_bytes()==held&&!w.object_count());
  if(!enough)CHECK(!r.admitted&&!cursor.progress.initialized&&!r.work.rounds.initial.snapshot.attempted&&e.code==errc::resource_limit&&same(memory,observe(main)));
  else{observation(r,-.5);CHECK(cursor.progress.next_iteration==1&&cursor.progress.public_add_attempts==1&&main.current()==memory.current&&r.work.rounds.initial.weight_preparation.minimum_trees==uint64_t(counted));
    const saved before{cursor};const saved report{r};auto& alias=*reinterpret_cast<error*>(&cursor);CHECK(!w.collect_merger_auto_chunk(h,12,1,p,cursor,r,alias)&&before.matches(cursor)&&report.matches(r));}
 }CHECK(!main.current());}
void failures_and_retry(const char* path,bool prefix){memory_budget main{64*mib};error e{};{larch3::workspace w{main,options()};larch3::merger_handle h{};REQUIRE(open(w,path,h,e));auto p=operation();
  if(prefix){p.rounds.selection.pair_cap=64;p.rounds.radii.max_stages=2;p.rounds.radii.refresh_whole=true;p.rounds.radii.refresh_seed=1979;p.rounds.radii.refresh_source_bytes=1;p.rounds.radii.scoring.delta_ceiling=0;p.rounds.radii.scoring.all_scored=true;}else p.rounds.source_bytes=1;
  const auto current=main.current(),held=w.reserved_bytes();chunk r{};CHECK(!w.begin_merger_automatic(h,12,p,r,e)&&r.admitted&&!r.completed&&e.code==errc::resource_limit);status s{};REQUIRE(w.inspect_merger_automatic(h,s,e));
  CHECK(s.initialized&&s.ready&&s.usable&&!s.stale&&s.state.progress.terminal&&s.state.progress.failed&&!s.state.progress.next_iteration&&s.state.progress.attempted_iterations==1&&!s.state.progress.completed_iterations&&
    s.state.progress.public_add_attempts==r.work.public_add_attempts&&main.current()==current&&w.reserved_bytes()==held);
  if(prefix)CHECK(r.work.rounds.baseline_added==1&&r.work.rounds.alternatives_added==1&&r.work.public_add_attempts==2&&r.work.rounds.initial.rows[0].sampling.selected_edge_weight==-.5&&
    r.work.rounds.last.last_refresh.snapshot.attempted&&!r.work.rounds.last.last_refresh.snapshot.complete);
  else CHECK(!r.work.public_add_attempts&&r.work.rounds.initial.snapshot.attempted&&!r.work.rounds.initial.snapshot.complete);released(r);
  p=operation();if(prefix)p.rounds.selection.pair_cap=64;REQUIRE(w.begin_merger_automatic(h,12,p,r,e));observation(r,-.5);REQUIRE(w.inspect_merger_automatic(h,s,e));CHECK(!s.state.progress.failed&&!s.state.progress.terminal&&s.state.progress.next_iteration==1);
 }CHECK(!main.current());}
void cancellation(const char* path){auto o=options();ogi::stop_source stop{};o.cancellation=stop.get_token();memory_budget main{64*mib};error e{};
 {larch3::workspace w{main,o};larch3::merger_handle h{};REQUIRE(open(w,path,h,e));auto p=operation();chunk r{};REQUIRE(w.begin_merger_automatic(h,12,p,r,e));status before{},after{};REQUIRE(w.inspect_merger_automatic(h,before,e));const saved prior{before.state};const auto memory=observe(main);REQUIRE(stop.request_stop());
  CHECK(!w.step_merger_automatic(h,1,r,e)&&!r.admitted&&r.cancelled&&!r.work.rounds.initial.snapshot.attempted&&!r.work.public_add_attempts&&same(memory,observe(main)));
  REQUIRE(w.inspect_merger_automatic(h,after,e));CHECK(prior.matches(after.state)&&same_owner(before,after));released(r);
 }CHECK(!main.current());}
} // namespace
int main(){char directory[]="/tmp/ogi-weight-domain-guards-XXXXXX";if(!mkdtemp(directory))return 1;char paths[3][512]{};
  for(unsigned i=0;i<3;++i){snprintf(paths[i],sizeof paths[i],"%s/source%u.pb",directory,i);memory_budget source{16*mib},writer{8*mib};graph g{};error e{};if(!fc::emit(i==2?refresh_model():model(i?-1.0f:-.5f),g,{.memory=&source},e)||!save_native(g,paths[i],writer,e))return 1;}
  early_constraints(paths[0]);progress_and_revision(paths[0],paths[1]);admission(paths[0],false,false);admission(paths[0],true,false);admission(paths[0],true,true);failures_and_retry(paths[0],false);failures_and_retry(paths[2],true);cancellation(paths[0]);
  for(const auto* path:paths)CHECK(!unlink(path));CHECK(!rmdir(directory));if(!failures)puts("weight domain guards pass: COUNT1..4 bounds/drift-off prework, finite negative original/best progress, tamper/revision/reset, exact held budgets, source-free snapshots, failed-prefix restart and cancellation");return failures?1:0;}
