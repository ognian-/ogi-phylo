#include "collect_all_fixture.hpp"
#include "fitch_fixture.hpp"
#include "../src/larch3_resume_response.hpp"
#include <ogi_phylo/larch3.hpp>
#include <ogi_phylo/save_native.hpp>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
using namespace ogi_phylo;
namespace ac=all_collect_test;namespace fc=final_context_test;
namespace {
constexpr uint64_t mib=uint64_t{1}<<20;
using operation=larch3::automatic_run_options;using chunk=larch3::resident_merger_auto_chunk_report;using status=larch3::resident_merger_optimize_status_report;
using random_chunk=larch3::resident_merger_random_chunk_report;using random_status=larch3::resident_merger_random_status_report;
int failures{};void check(bool v,int line){if(!v){fprintf(stderr,"counted owned-begin guard at %d\n",line);++failures;}}
#define CHECK(v) check(bool(v),__LINE__)
#define REQUIRE(v) do{if(!(v)){check(false,__LINE__);return;}}while(false)
template<class T>struct saved{unsigned char bytes[sizeof(T)]{};explicit saved(const T& v){memcpy(bytes,&v,sizeof v);}bool matches(const T& v)const{return !memcmp(bytes,&v,sizeof v);}};
struct ledger{uint64_t current,peak,allocations,copies,scratch,scratch_peak;};
ledger observe(const memory_budget& m){return {m.current(),m.peak(),m.allocation_count(),m.tracked_copy_bytes(),m.scratch_current(),m.scratch_peak()};}
bool same(ledger a,ledger b){return a.current==b.current&&a.peak==b.peak&&a.allocations==b.allocations&&a.copies==b.copies&&a.scratch==b.scratch&&a.scratch_peak==b.scratch_peak;}
larch3::workspace_options options(bool poison=false){larch3::workspace_options o{};o.storage=storage_backend::cdra;o.workers=4;o.aggregate_bytes=768*mib;o.max_nodes=poison?14:128;o.max_edges=512;
  o.merge_bytes=32*mib;o.controller_bytes=o.output_bytes=16*mib;o.working_bytes=o.seed_bytes=o.score_bytes=8*mib;o.max_search_nodes=64;o.max_search_leaves=8;o.tile_sites=2;return o;}
operation normal(){operation p{};p.total_iterations=6;auto& n=p.rounds;n.sample_seed=1979;n.max_iterations=4;n.patience=0;n.source_bytes=n.initial_tree_bytes=16*mib;
  n.explicit_scan_lanes=true;n.move_policy=larch3::automatic_move_policy::all_profitable;n.selection.switch_after=__UINT64_MAX__;n.selection.min_leaves=2;n.selection.max_leaves=8;
  n.selection.selection_seed=1979;n.selection.radius=2;n.selection.pair_cap=64;n.radii.max_stages=1;auto& s=n.radii.scoring;s.scan_lanes=1;s.parsimony_coefficient=1;s.novelty_coefficient=0;s.delta_ceiling=-1;s.max_moves=0;
  s.query_bytes=__UINT64_MAX__;s.evaluation_lanes=4;s.evaluation_work_bytes=8*mib;s.evaluation_output_bytes=16*mib;return p;}
larch3::random_run_options random_options(){larch3::random_run_options p{};p.total_iterations=6;p.rounds.max_iterations=1;p.rounds.sample_seed=p.rounds.move_seed=1979;
  p.rounds.source_bytes=p.rounds.tree_bytes=16*mib;p.rounds.max_alternatives=p.rounds.total_attempts=1;return p;}
fc::model constant(){fc::model m{};m.nodes=6;for(unsigned n=1;n<6;++n)m.state[n][0]=1;m.name[3]='c';m.name[4]='a';m.name[5]='b';
  fc::add(m,0,1,0,-0.0f);fc::add(m,1,2,0,2);fc::add(m,1,3,1,3);fc::add(m,2,4,0,4);fc::add(m,2,5,1,5);return m;}
ac::projection seed(){ac::projection p{};for(auto a:ac::base)p.add(a);p.finish();return p;}
bool open(larch3::workspace& w,const char* path,larch3::merger_handle& h,error& e){larch3::object_handle source{};larch3::resident_merger_begin_report r{};
  return w.load("source",path,source,e)&&w.begin_merger("builder",source,h,r,e)&&w.drop_graph(source,e);}
bool same_owner(const status& a,const status& b){return a.current_revision==b.current_revision&&a.status.phase==b.status.phase&&a.status.nodes==b.status.nodes&&a.status.edges==b.status.edges&&
  a.status.problem==b.status.problem&&a.status.problem_offset==b.status.problem_offset&&!memcmp(&a.status.merger,&b.status.merger,sizeof a.status.merger);}
void retired(const chunk& r){const auto& n=r.work.rounds;const auto& d=n.last.last;CHECK(!n.initial_source.current_bytes&&!n.last.refresh_source.current_bytes&&!d.common.controller.current_bytes&&
  !d.evaluation_waves.working.current_bytes&&!d.evaluation_waves.assigned.current_bytes&&!d.parallel.working.current_bytes&&!d.parallel.scoring.current_bytes);
  for(unsigned i=0;i<4;++i)CHECK(!n.initial_trees[i].current_bytes&&!d.common.working[i].current_bytes&&!d.common.assigned[i].current_bytes&&!d.common.extracted[i].current_bytes&&!d.query[i].current_bytes);}
void cheap_preserves(const char* path,bool random_prior){memory_budget main{64*mib};error e{};
  {larch3::workspace w{main,options()};larch3::merger_handle h{};REQUIRE(open(w,path,h,e));chunk prior{};random_chunk random{};
    REQUIRE(random_prior?w.begin_merger_random(h,12,random_options(),random,e):w.begin_merger_automatic(h,12,normal(),prior,e));
    status before{},after{};random_status rb{},ra{};REQUIRE(w.inspect_merger_automatic(h,before,e)&&w.inspect_merger_random(h,rb,e));
    CHECK(before.initialized==!random_prior&&rb.initialized==random_prior);const saved owned{before.state};const saved other{rb.state};
    for(unsigned i=0;i<4;++i){auto p=normal();uint64_t start=12;size_t count=3;if(i==0)count=0;if(i==1)count=5;if(i==2){start=__UINT64_MAX__;count=2;}if(i==3){start=0;count=4;p.total_iterations=__UINT64_MAX__;}
      const auto memory=observe(main);const auto held=w.reserved_bytes();chunk r{};
      CHECK(!w.begin_merger_automatic(h,start,count,p,r,e)&&!r.admitted&&e.code==(i<2?errc::resource_limit:errc::overflow)&&
        !r.work.rounds.initial.snapshot.attempted&&!r.work.public_add_attempts&&same(memory,observe(main))&&w.reserved_bytes()==held&&!w.object_count());retired(r);
      REQUIRE(w.inspect_merger_automatic(h,after,e)&&w.inspect_merger_random(h,ra,e));CHECK(owned.matches(after.state)&&other.matches(ra.state)&&same_owner(before,after));
    }
  }CHECK(!main.current());}
bool read(FILE* f,char* out,size_t cap){if(fflush(f)||fseek(f,0,SEEK_SET))return false;const auto n=fread(out,1,cap-1,f);out[n]=0;return !ferror(f)&&n<cap-1;}
void copied(const chunk& r,const status& s){char bytes[65536]{};FILE* f=tmpfile();REQUIRE(f);
  CHECK(larch3::write_merger_optimize_chunk_response(f,"copied",false,r)&&read(f,bytes,sizeof bytes)&&strstr(bytes,"first_iteration=1")&&strstr(bytes,"chunk_max_iterations=2")&&strstr(bytes,"baseline_added=4"));fclose(f);
  f=tmpfile();REQUIRE(f);CHECK(larch3::write_merger_optimize_status_response(f,"copied",s)&&read(f,bytes,sizeof bytes)&&strstr(bytes,"count=2")&&strstr(bytes,"next_iteration=3"));fclose(f);
  for(unsigned i=0;i<2;++i){auto bad=r;bad.count=i?5:0;f=tmpfile();REQUIRE(f);CHECK(!larch3::write_merger_optimize_chunk_response(f,"copied",false,bad)&&ftell(f)==0);fclose(f);
    auto bs=s;bs.state.count=i?5:0;f=tmpfile();REQUIRE(f);CHECK(!larch3::write_merger_optimize_status_response(f,"copied",bs)&&ftell(f)==0);fclose(f);}}
void alias_step_stale(const char* path){memory_budget main{64*mib},scratch{16*mib};error e{};
  {larch3::workspace w{main,options()};larch3::merger_handle h{};REQUIRE(open(w,path,h,e));larch3::object_handle prior{};larch3::resident_merger_prepared_publish_report published{};
    REQUIRE(w.publish_merger_prepared("prior",h,prior,published,e));const auto* original=w.graph_view(prior,e);REQUIRE(original);fitch_test::frozen frozen{*original};
    auto p=normal();p.rounds.explicit_scan_lanes=false;p.rounds.radii.scoring.scan_lanes=3;chunk r{};REQUIRE(w.begin_merger_automatic(h,12,3,p,r,e));
    CHECK(r.count==3&&r.admitted&&r.completed&&r.operation.rounds.max_iterations==1&&r.operation.rounds.radii.scoring.scan_lanes==4&&
      r.after.next_iteration==1&&r.after.public_add_attempts==3&&r.work.rounds.baseline_added==3&&!r.work.rounds.alternatives_added);retired(r);
    r.operation.rounds.max_iterations=__UINT64_MAX__;r.operation.rounds.explicit_scan_lanes=true;r.operation.rounds.radii.scoring.scan_lanes=1;
    REQUIRE(w.begin_merger_automatic(h,30,2,r.operation,r,e));status s{};random_status other{};REQUIRE(w.inspect_merger_automatic(h,s,e)&&w.inspect_merger_random(h,other,e));
    CHECK(r.count==2&&r.start==30&&!r.before.initialized&&!r.resumed_previous&&r.after.next_iteration==1&&r.after.public_add_attempts==2&&
      r.operation.total_iterations==6&&r.operation.rounds.max_iterations==1&&r.operation.rounds.explicit_scan_lanes&&r.operation.rounds.radii.scoring.scan_lanes==1&&
      s.initialized&&!s.stale&&s.ready&&s.usable&&s.state.count==2&&s.state.start==30&&!other.initialized);retired(r);
    auto bad=s.state;bad.count=1;const saved unchanged{bad};const auto memory=observe(main);chunk rejected{};
    CHECK(!w.collect_merger_auto_chunk(h,30,2,s.state.operation,bad,rejected,e)&&!rejected.admitted&&e.code==errc::invalid_graph&&unchanged.matches(bad)&&same(memory,observe(main)));
    REQUIRE(w.step_merger_automatic(h,2,r,e)&&w.inspect_merger_automatic(h,s,e));
    CHECK(r.count==2&&r.first_iteration==1&&r.before.next_iteration==1&&r.after.next_iteration==3&&r.after.public_add_attempts==6&&r.after.idle_iterations==2&&!r.after.terminal&&
      r.work.rounds.completed_iterations==2&&r.work.rounds.baseline_added==4&&!r.work.rounds.alternatives_added&&r.work.rounds.public_add_attempts==4&&
      r.work.rounds.iterations[0].iteration==1&&r.work.rounds.iterations[0].start==32&&r.work.rounds.iterations[1].iteration==2&&r.work.rounds.iterations[1].start==34&&
      s.state.count==2&&s.state.progress.next_iteration==3&&!s.stale&&frozen.unchanged(*original));retired(r);copied(r,s);
    larch3::resident_merger_add_report added{};REQUIRE(w.add_merger(h,prior,added,e)&&w.inspect_merger_automatic(h,s,e));CHECK(s.stale&&s.ready&&s.usable&&s.state.count==2);
    const saved cursor{s.state};const auto before=observe(main);CHECK(!w.step_merger_automatic(h,1,rejected,e)&&!rejected.admitted&&e.code==errc::invalid_graph&&same(before,observe(main))&&!rejected.work.rounds.initial.snapshot.attempted);
    status after{};REQUIRE(w.inspect_merger_automatic(h,after,e));CHECK(cursor.matches(after.state)&&same_owner(s,after));
    larch3::object_handle output{};larch3::resident_merger_retire_report owner{};REQUIRE(w.publish_merger_prepared("owned",h,output,published,e)&&w.retire_merger(h,owner,e));const auto* g=w.graph_view(output,e);REQUIRE(g);
    CHECK(!owner.released.current_bytes&&frozen.unchanged(*original)&&fc::science(*g,constant(),scratch,e));
  }CHECK(!main.current()&&!scratch.current());}
void admitted_replacement(const char* path){memory_budget main{64*mib};error e{};
  {larch3::workspace w{main,options(true)};larch3::merger_handle h{};REQUIRE(open(w,path,h,e));larch3::object_handle prior{};larch3::resident_merger_prepared_publish_report published{};
    REQUIRE(w.publish_merger_prepared("prior",h,prior,published,e));const auto* original=w.graph_view(prior,e);REQUIRE(original);fitch_test::frozen frozen{*original};
    auto rp=random_options();rp.rounds.source_bytes=1;random_chunk random{};CHECK(!w.begin_merger_random(h,12,rp,random,e)&&random.admitted&&random.after.failed&&!random.after.public_add_attempts);
    random_status old{};status before{};REQUIRE(w.inspect_merger_random(h,old,e)&&w.inspect_merger_automatic(h,before,e));CHECK(old.initialized&&old.state.progress.terminal&&!before.initialized&&old.ready&&old.usable);
    const auto memory=observe(main);const auto held=w.reserved_bytes();chunk r{};auto p=normal();
    CHECK(!w.begin_merger_automatic(h,12,2,p,r,e)&&r.admitted&&!r.completed&&e.code==errc::resource_limit&&r.count==2&&r.operation.rounds.max_iterations==1&&
      r.after.initialized&&r.after.failed&&r.after.terminal&&!r.after.next_iteration&&!r.after.completed_iterations&&r.after.attempted_iterations==1&&!r.after.objective_observed&&r.after.public_add_attempts==5&&
      main.current()==memory.current&&w.reserved_bytes()==held&&frozen.unchanged(*original));
    const auto& n=r.work.rounds;const auto& c=n.last.last.common;CHECK(!n.baseline_added&&n.alternatives_added==4&&n.public_add_attempts==5&&c.merge.graphs_added==5&&c.merge.add_calls==6&&c.merge.add_failures==1&&
      c.last.rank==1&&c.last.eligible==2&&c.last.added==2&&c.last.jobs[0].assignment.added&&c.last.jobs[1].assignment.added&&
      c.baseline_batch.succeeded==2&&c.baseline[0].verified&&c.baseline[0].add_attempted&&!c.baseline[0].added&&c.baseline[1].verified&&!c.baseline[1].add_attempted);retired(r);
    status installed{};random_status cleared{};REQUIRE(w.inspect_merger_automatic(h,installed,e)&&w.inspect_merger_random(h,cleared,e));
    CHECK(installed.initialized&&installed.state.count==2&&installed.state.start==12&&installed.state.progress.failed&&installed.state.progress.public_add_attempts==5&&!installed.stale&&!installed.ready&&!installed.usable&&
      !cleared.initialized&&!cleared.state.progress.initialized&&!cleared.state.merger.owner&&installed.current_revision==installed.state.progress.mutation_revision);
    const saved terminal{installed.state};const auto idle=observe(main);chunk rejected{};CHECK(!w.step_merger_automatic(h,1,rejected,e)&&!rejected.admitted&&e.code==errc::invalid_graph&&same(idle,observe(main)));
    REQUIRE(w.inspect_merger_automatic(h,installed,e));CHECK(terminal.matches(installed.state));larch3::object_handle denied{};larch3::resident_merger_publish_report no_publication{};
    CHECK(!w.publish_merger("poisoned",h,denied,no_publication,e)&&!denied.owner);larch3::resident_merger_retire_report owner{};REQUIRE(w.retire_merger(h,owner,e));
    CHECK(!owner.released.current_bytes&&frozen.unchanged(*original)&&ac::science(*original,seed()));
  }CHECK(!main.current());}
} // namespace
int main(){char directory[]="/tmp/ogi-counted-begin-guards-XXXXXX";if(!mkdtemp(directory))return 1;char paths[2][512]{};
  for(unsigned i=0;i<2;++i){snprintf(paths[i],sizeof paths[i],"%s/source%u.pb",directory,i);memory_budget memory{32*mib},writer{8*mib};graph g{};error e{};
    if(!(i?ac::ct::emit(g,{.memory=&memory},e):fc::emit(constant(),g,{.memory=&memory},e))||!save_native(g,paths[i],writer,e))return 1;}
  cheap_preserves(paths[0],false);cheap_preserves(paths[0],true);alias_step_stale(paths[0]);admitted_replacement(paths[1]);
  for(auto path:paths)CHECK(!unlink(path));CHECK(!rmdir(directory));if(!failures)puts("counted owned-begin guards pass");return failures?1:0;}
