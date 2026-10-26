#include "weighted_radii_fixture.hpp"
#include "../src/larch3_grammar.hpp"
#include "../src/larch3_automatic_response.hpp"
#include "../src/larch3_resume_response.hpp"
#include <ogi_phylo/larch3.hpp>
#include <ogi_phylo/save_native.hpp>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
using namespace ogi_phylo;
namespace fc=final_context_test;namespace wr=weighted_radii_test;namespace gd=larch3::grammar_detail;
namespace {
constexpr uint64_t mib=uint64_t{1}<<20;
using chunk=larch3::resident_merger_auto_chunk_report;using state=larch3::automatic_run_state;using status=larch3::resident_merger_optimize_status_report;
int failures{};void check(bool v,int line){if(!v){fprintf(stderr,"weighted K50 guard at %d\n",line);++failures;}}
#define CHECK(v) check(bool(v),__LINE__)
#define REQUIRE(v) do{if(!(v)){check(false,__LINE__);return;}}while(false)
template<class T>struct saved{unsigned char bytes[sizeof(T)]{};explicit saved(const T& v){memcpy(bytes,&v,sizeof v);}bool matches(const T& v)const{return !memcmp(bytes,&v,sizeof v);}};
struct ledger{uint64_t current,peak,allocations,copies,scratch,scratch_peak;};
ledger observe(const memory_budget& m){return {m.current(),m.peak(),m.allocation_count(),m.tracked_copy_bytes(),m.scratch_current(),m.scratch_peak()};}
bool same(ledger a,ledger b){return a.current==b.current&&a.peak==b.peak&&a.allocations==b.allocations&&a.copies==b.copies&&a.scratch==b.scratch&&a.scratch_peak==b.scratch_peak;}
byte_view text(const char* s){return {reinterpret_cast<const uint8_t*>(s),strlen(s)};}
larch3::workspace_options options(){larch3::workspace_options o{};o.workers=4;o.storage=storage_backend::cdra;o.aggregate_bytes=768*mib;o.max_nodes=128;o.max_edges=512;
  o.merge_bytes=32*mib;o.controller_bytes=o.output_bytes=16*mib;o.working_bytes=o.seed_bytes=o.score_bytes=8*mib;o.max_search_nodes=64;o.max_search_leaves=8;o.tile_sites=2;return o;}
fc::model constant(){fc::model m{};m.nodes=6;for(unsigned n=1;n<6;++n)m.state[n][0]=1;m.name[3]='c';m.name[4]='a';m.name[5]='b';
  fc::add(m,0,1,0,-0.0f);fc::add(m,1,2,0,2);fc::add(m,1,3,1,3);fc::add(m,2,4,0,4);fc::add(m,2,5,1,5);return m;}
fc::model star(){fc::model m{};m.nodes=10;fc::add(m,0,1,0,-0.0f);for(unsigned i=0;i<8;++i){m.name[2+i]=uint8_t('a'+i);m.state[2+i][0]=uint8_t(i/2);fc::add(m,1,2+i,i,float(i+2));}return m;}
bool open(larch3::workspace& w,const char* path,larch3::merger_handle& h,error& e){larch3::object_handle g{};larch3::resident_merger_begin_report r{};
  return w.load("source",path,g,e)&&w.begin_merger("builder",g,h,r,e)&&w.drop_graph(g,e);}
larch3::automatic_run_options run(){larch3::automatic_run_options p{};p.total_iterations=6;auto& n=p.rounds;n.sample_seed=1979;n.max_iterations=1;n.patience=0;
  n.source_bytes=n.initial_tree_bytes=16*mib;n.explicit_scan_lanes=n.explicit_scoring=true;n.selection.switch_after=__UINT64_MAX__;n.selection.min_leaves=2;n.selection.max_leaves=8;
  n.selection.selection_seed=1979;n.selection.radius=2;n.selection.pair_cap=64;n.radii.max_stages=1;auto& s=n.radii.scoring;s.scan_lanes=1;s.evaluation_lanes=4;
  s.evaluation_work_bytes=4*mib;s.evaluation_output_bytes=16*mib;s.parsimony_coefficient=3;s.novelty_coefficient=1;s.delta_ceiling=-1;s.max_moves=50;s.query_bytes=16*mib;return p;}
void unchanged(const status& a,const status& b){const saved cursor{a.state};CHECK(cursor.matches(b.state)&&a.current_revision==b.current_revision&&a.status.phase==b.status.phase&&
  a.status.nodes==b.status.nodes&&a.status.edges==b.status.edges&&!memcmp(&a.status.merger,&b.status.merger,sizeof a.status.merger));}
void retired(const chunk& r){const auto& n=r.work.rounds;const auto& d=n.last.last;const auto& c=d.common;CHECK(!n.initial_source.current_bytes&&!n.initial_trees[0].current_bytes&&
  !c.controller.current_bytes&&!c.working[0].current_bytes&&!c.assigned[0].current_bytes&&!c.extracted[0].current_bytes&&!d.query[0].current_bytes&&
  !d.evaluation_waves.working.current_bytes&&!d.evaluation_waves.assigned.current_bytes&&!d.parallel.working.current_bytes&&!d.parallel.scoring.current_bytes);}
void cheap(larch3::workspace& w,memory_budget& main,larch3::merger_handle h,size_t count,const larch3::automatic_run_options& p,errc code){error e{};status before{},after{};
  REQUIRE(w.inspect_merger_automatic(h,before,e));const auto memory=observe(main);const auto held=w.reserved_bytes(),objects=w.object_count();state fresh{};chunk r{};
  CHECK(!w.collect_merger_auto_chunk(h,12,count,p,fresh,r,e)&&e.code==code&&!r.admitted&&!fresh.progress.initialized&&!r.work.public_add_attempts&&
    !r.work.rounds.initial.snapshot.attempted&&same(memory,observe(main))&&w.reserved_bytes()==held&&w.object_count()==objects);
  REQUIRE(w.inspect_merger_automatic(h,after,e));unchanged(before,after);retired(r);}
void limits_and_binding(const char* path){memory_budget main{64*mib},parse{16*mib};error e{};
  {larch3::workspace w{main,options()};larch3::merger_handle h{};REQUIRE(open(w,path,h,e));chunk initial{};REQUIRE(w.begin_merger_automatic(h,12,run(),initial,e));retired(initial);
    CHECK(initial.operation.rounds.radii.scoring.max_moves==50&&initial.after.next_iteration==1&&!initial.after.failed);
    for(unsigned i=0;i<6;++i){auto p=run();size_t count=1;if(i==0)p.rounds.radii.scoring.max_moves=51;if(i==1)count=5;if(i==2)p.rounds.radii.scoring.evaluation_lanes=5;
      if(i==3)count=2;if(i==4){p.rounds.move_policy=larch3::automatic_move_policy::all_profitable;p.rounds.radii.scoring.parsimony_coefficient=1;p.rounds.radii.scoring.novelty_coefficient=0;}
      if(i==5){p.drift.enabled=true;p.drift.objective_source_bytes=16*mib;p.drift.max_attempts=1;p.drift.walk={2,64,1,2718,0,0};p.drift.fanout={2,64,5};}
      cheap(w,main,h,count,p,i==4?errc::invalid_graph:errc::resource_limit);}
    status before{},after{};REQUIRE(w.inspect_merger_automatic(h,before,e));auto bad=before.state;bad.operation.rounds.radii.scoring.max_moves=49;const saved old{bad};const auto memory=observe(main);chunk denied{};
    CHECK(!w.collect_merger_auto_chunk(h,12,1,before.state.operation,bad,denied,e)&&!denied.admitted&&e.code==errc::invalid_graph&&old.matches(bad)&&same(memory,observe(main)));
    REQUIRE(w.inspect_merger_automatic(h,after,e));unchanged(before,after);
    larch3::command_frontend f{parse};CHECK(gd::optimize_numeric_rule(9).minimum==1&&gd::optimize_numeric_rule(9).maximum==50);
    CHECK(f.begin(text("merger_optimize(builder,1979,12,1,sampling(minimum,16777216,16777216),rounds(1,1,1,64,50));"),e)&&f.refine(4,e)==larch3::parse_status::ready);
  }CHECK(!main.current()&&!parse.current());}
void copied_bounds(const chunk& r){const auto reject=[&](const chunk& bad){FILE* file=tmpfile();if(!file){CHECK(false);return;}
    CHECK(!larch3::write_merger_optimize_chunk_response(file,"copied",true,bad)&&ftell(file)==0);fclose(file);file=tmpfile();if(!file){CHECK(false);return;}
    CHECK(!larch3::write_merger_optimize_response(file,"copied",bad.work.rounds)&&ftell(file)==0);fclose(file);};
  FILE* file=tmpfile();REQUIRE(file);CHECK(larch3::write_merger_optimize_chunk_response(file,"copied",true,r));fclose(file);
  for(unsigned i=0;i<6;++i){auto bad=r;auto& s=bad.operation.rounds.radii.scoring;if(i==0)s.max_moves=0;if(i==1)s.max_moves=51;
    if(i==2)bad.work.rounds.last.last.selected_count[0]=51;if(i==3)bad.work.rounds.last.last.selected_count[3]=51;
    if(i==4)s.max_moves=5;if(i==5)s.max_moves=__UINT64_MAX__;
    if(i==2||i==3){bad.operation.rounds.explicit_scoring=bad.operation.rounds.explicit_scan_lanes=false;s.evaluation_lanes=1;}
    bad.work.rounds.operation=bad.operation.rounds;reject(bad);}
  status copied{};copied.handle={7,reinterpret_cast<const larch3::workspace*>(&r)};copied.initialized=copied.state.progress.initialized=true;
  copied.state.count=1;copied.state.operation=run();for(unsigned i=0;i<2;++i){auto bad=copied;bad.state.operation.rounds.radii.scoring.max_moves=i?51:0;
    file=tmpfile();REQUIRE(file);CHECK(!larch3::write_merger_optimize_status_response(file,"copied",bad)&&ftell(file)==0);fclose(file);}}
void fifth_add_failure(const char* path){auto o=options();o.max_nodes=14;memory_budget main{64*mib},scratch{16*mib};error e{};
  {larch3::workspace w{main,o};larch3::merger_handle h{};REQUIRE(open(w,path,h,e));larch3::object_handle prior{};larch3::resident_merger_prepared_publish_report published{};
    REQUIRE(w.publish_merger_prepared("prior",h,prior,published,e));const auto* old=w.graph_view(prior,e);REQUIRE(old);fitch_test::frozen frozen{*old};const auto current=main.current(),reserved=w.reserved_bytes();chunk r{};
    CHECK(!w.begin_merger_automatic(h,12,run(),r,e)&&r.admitted&&!r.completed&&e.code==errc::resource_limit&&r.after.failed&&r.after.terminal&&!r.after.next_iteration&&
      !r.after.completed_iterations&&r.after.attempted_iterations==1&&!r.after.objective_observed&&r.after.public_add_attempts==6&&
      main.current()==current&&w.reserved_bytes()==reserved&&frozen.unchanged(*old));
    const auto& d=r.work.rounds.last.last;const auto& c=d.common;const auto& q=d.evaluation_waves;
    CHECK(d.evaluation_complete&&d.evaluated[0]==6&&d.negative[0]==6&&d.selected_count[0]==6&&d.queries==6&&d.evaluation_batches_attempted==2&&
      d.evaluation_batches_verified==2&&d.evaluation_batches_completed==2&&q.generated==6&&q.queries==6&&q.evaluated==6&&q.attempted==2&&q.verified==2&&q.completed==2&&
      q.submitted==6&&q.succeeded==6&&!q.failed&&!q.cancelled&&q.last_count==2&&q.working.owners==4&&q.assigned.owners==4);
    constexpr uint64_t index[]{16,23,32,39,48,55},src[]{4,5,6,7,8,9},dst[]{5,4,7,6,9,8};
    for(unsigned i=0;i<6;++i){const auto& x=d.selected[0][i];CHECK(x.move.candidate_index==index[i]&&x.move.src==src[i]&&x.move.dst==dst[i]&&x.move.score==5&&!x.move.ua_score&&
      x.parsimony_delta==-1&&x.novel_partitions==2&&x.cost==-1);}
    CHECK(c.baseline_added==1&&c.alternatives_added==4&&c.replay_batches_attempted==5&&c.replay_batches_verified==5&&c.replay_batches_completed==4&&
      c.merge.graphs_added==6&&c.merge.add_calls==7&&c.merge.add_failures==1&&c.status.phase==larch3::merger_phase::failed&&c.last.rank==4&&c.last.eligible==1&&!c.last.added&&
      c.last.jobs[0].selected.candidate_index==48&&c.last.jobs[0].assignment.verified&&c.last.jobs[0].assignment.add_attempted&&!c.last.jobs[0].assignment.added&&
      c.last.jobs[0].assignment.problem==errc::resource_limit&&c.last.jobs[0].rolled_back&&!c.last.jobs[1].eligible);
    for(unsigned i=0;i<2;++i)CHECK(q.last[i].replay.assignment.verified&&!q.last[i].replay.assignment.add_attempted&&q.last[i].term.complete&&q.last[i].term.cost==-1);
    retired(r);copied_bounds(r);status s{};REQUIRE(w.inspect_merger_automatic(h,s,e));CHECK(s.initialized&&!s.stale&&!s.usable&&s.state.operation.rounds.radii.scoring.max_moves==50&&s.current_revision==s.state.progress.mutation_revision);
    cheap(w,main,h,1,run(),errc::invalid_graph);larch3::object_handle denied{};larch3::resident_merger_publish_report no_publication{};
    CHECK(!w.publish_merger("poisoned",h,denied,no_publication,e)&&!denied.owner);larch3::resident_merger_retire_report retired_owner{};
    REQUIRE(w.retire_merger(h,retired_owner,e));CHECK(!retired_owner.released.current_bytes&&frozen.unchanged(*old)&&wr::science(*old,star(),scratch,e,'h'));
  }CHECK(!main.current()&&!scratch.current());}
} // namespace
int main(){CHECK(larch3::weighted_move_capacity==50);char directory[]="/tmp/ogi-k50-guards-XXXXXX";if(!mkdtemp(directory))return 1;char paths[2][512]{};
  for(unsigned i=0;i<2;++i){snprintf(paths[i],sizeof paths[i],"%s/source%u.pb",directory,i);memory_budget memory{32*mib},writer{8*mib};graph g{};error e{};
    if(!fc::emit(i?star():constant(),g,{.memory=&memory},e)||!save_native(g,paths[i],writer,e))return 1;}
  limits_and_binding(paths[0]);fifth_add_failure(paths[1]);for(auto path:paths)CHECK(!unlink(path));CHECK(!rmdir(directory));if(!failures)puts("weighted K50 guards pass");return failures?1:0;}
