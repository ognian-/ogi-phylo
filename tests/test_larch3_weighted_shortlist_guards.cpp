#include "weighted_radii_fixture.hpp"
#include "../src/larch3_automatic_response.hpp"
#include "../src/larch3_resume_response.hpp"
#include <ogi_phylo/larch3.hpp>
#include <ogi_phylo/save_native.hpp>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
using namespace ogi_phylo;
namespace fc=final_context_test;namespace wr=weighted_radii_test;
namespace {
constexpr uint64_t mib=uint64_t{1}<<20;
using chunk=larch3::resident_merger_auto_chunk_report;using status=larch3::resident_merger_optimize_status_report;
int failures{};void check(bool v,int line){if(!v){fprintf(stderr,"weighted shortlist guard at %d\n",line);++failures;}}
#define CHECK(v) check(bool(v),__LINE__)
#define REQUIRE(v) do{if(!(v)){check(false,__LINE__);return;}}while(false)
template<class T>struct saved{unsigned char bytes[sizeof(T)]{};explicit saved(const T& v){memcpy(bytes,&v,sizeof v);}bool matches(const T& v)const{return !memcmp(bytes,&v,sizeof v);}};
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
  s.evaluation_work_bytes=4*mib;s.evaluation_output_bytes=16*mib;s.parsimony_coefficient=3;s.novelty_coefficient=1;s.delta_ceiling=-1;s.max_moves=1;s.query_bytes=1;return p;}
void retired(const chunk& r){const auto& n=r.work.rounds;const auto& d=n.last.last;const auto& c=d.common;CHECK(!n.initial_source.current_bytes&&!n.initial_trees[0].current_bytes&&
  !c.controller.current_bytes&&!c.working[0].current_bytes&&!c.assigned[0].current_bytes&&!c.extracted[0].current_bytes&&!d.query[0].current_bytes&&
  !d.evaluation_waves.working.current_bytes&&!d.evaluation_waves.assigned.current_bytes&&!d.parallel.working.current_bytes&&!d.parallel.scoring.current_bytes);}
bool read(FILE* f,char* out,size_t cap){if(fflush(f)||fseek(f,0,SEEK_SET))return false;const auto n=fread(out,1,cap-1,f);out[n]=0;return !ferror(f)&&n<cap-1;}
void copied_bounds(const chunk& r){FILE* file=tmpfile();REQUIRE(file);char bytes[65536]{};
  CHECK(larch3::write_merger_optimize_chunk_response(file,"copied",true,r)&&read(file,bytes,sizeof bytes)&&
    strstr(bytes,"last_shortlist_applied=1 last_shortlist_limit=3")&&strstr(bytes,"last_row0_eligible_candidates=6 last_row0_shortlisted_candidates=3"));fclose(file);
  for(unsigned i=0;i<11;++i){auto bad=r;auto& d=bad.work.rounds.last.last;if(i==0)d.shortlist_applied=false;if(i==1)d.shortlist_limit=0;if(i==2)d.shortlist_limit=4;
    if(i==3)d.eligible_candidates[0]=__UINT64_MAX__;if(i==4)d.shortlisted_candidates[0]=4;if(i==5)d.shortlisted_candidates[0]=2;if(i==6)d.evaluated[0]=4;
    if(i==7)d.selected_count[0]=1;if(i==8)d.eligible_candidates[1]=d.shortlisted_candidates[1]=1;
    if(i==9)d.evaluation_last.rank=3;if(i==10)d.evaluation_last.jobs[0].selected.candidate_index=56;
    file=tmpfile();REQUIRE(file);CHECK(!larch3::write_merger_optimize_chunk_response(file,"copied",true,bad)&&ftell(file)==0);fclose(file);
    file=tmpfile();REQUIRE(file);CHECK(!larch3::write_merger_optimize_response(file,"copied",bad.work.rounds)&&ftell(file)==0);fclose(file);}}
void zero_and_signed(const char* path){memory_budget main{64*mib};error e{};
  {larch3::workspace w{main,options()};larch3::merger_handle h{};REQUIRE(open(w,path,h,e));uint64_t reservation{};
    for(unsigned i=0;i<2;++i){auto p=run();auto& o=p.rounds;o.explicit_scoring=false;auto& s=o.radii.scoring;s.max_moves=2;s.evaluation_lanes=1;
      s.evaluation_work_bytes=s.evaluation_output_bytes=__UINT64_MAX__;s.novelty_coefficient=i?-1:0;s.query_bytes=i?16*mib:__UINT64_MAX__;
      const auto current=main.current(),held=w.reserved_bytes();chunk r{};REQUIRE(w.begin_merger_automatic(h,12,p,r,e));const auto& d=r.work.rounds.last.last;
      CHECK(d.shortlist_applied&&d.shortlist_limit==(i?6u:2u)&&!d.eligible_candidates[0]&&!d.shortlisted_candidates[0]&&d.evaluation_complete&&
        !d.evaluated[0]&&!d.negative[0]&&!d.selected_count[0]&&!d.queries&&!d.evaluation_waves.working.owners&&!d.evaluation_waves.assigned.owners&&
        main.current()==current&&w.reserved_bytes()==held);retired(r);if(!i)reservation=r.work.rounds.reserved_bytes;else CHECK(r.work.rounds.reserved_bytes==reservation+16*mib);
      if(!i){auto all=r.work.rounds;all.operation.move_policy=larch3::automatic_move_policy::all_profitable;all.operation.radii.scoring.parsimony_coefficient=1;all.operation.radii.scoring.max_moves=0;
        FILE* file=tmpfile();REQUIRE(file);CHECK(!larch3::write_merger_optimize_response(file,"copied",all)&&ftell(file)==0);fclose(file);}
    }
  }CHECK(!main.current());}
void shortlist_query_failure(const char* path){memory_budget main{64*mib},scratch{16*mib};error e{};
  {larch3::workspace w{main,options()};larch3::merger_handle h{};REQUIRE(open(w,path,h,e));const auto current=main.current(),held=w.reserved_bytes();chunk r{};
    CHECK(!w.begin_merger_automatic(h,12,run(),r,e)&&r.admitted&&!r.completed&&e.code==errc::resource_limit&&r.after.failed&&r.after.terminal&&!r.after.next_iteration&&
      !r.after.completed_iterations&&r.after.attempted_iterations==1&&!r.after.objective_observed&&r.after.public_add_attempts==1&&main.current()==current&&w.reserved_bytes()==held);
    const auto& d=r.work.rounds.last.last;const auto& c=d.common;const auto& q=d.evaluation_waves;
    CHECK(d.shortlist_applied&&d.shortlist_limit==3&&d.eligible_candidates[0]==6&&d.shortlisted_candidates[0]==3&&!d.evaluation_complete&&
      !d.evaluated[0]&&!d.negative[0]&&!d.selected_count[0]&&d.queries==1&&d.evaluation_batches_attempted==1&&d.evaluation_batches_verified==1&&!d.evaluation_batches_completed&&
      c.phase.jobs[0].search.pairs==56&&c.phase.jobs[0].search.scored_pairs==56&&c.baseline_added==1&&!c.alternatives_added&&!c.replay_batches_attempted&&
      !c.last.eligible&&c.merge.graphs_added==2&&c.merge.add_calls==2&&!c.merge.add_failures&&c.status.phase==larch3::merger_phase::ready);
    CHECK(q.lanes==4&&q.attempted==1&&q.verified==1&&!q.completed&&q.generated==3&&q.queries==1&&!q.evaluated&&q.initialized_lanes==3&&
      q.submitted==3&&q.succeeded==3&&!q.failed&&!q.cancelled&&q.last_count==3&&q.last_source_id==12&&!q.last_stage&&!q.last_generation&&
      q.last_batch.started&&q.last_batch.workers_requested==4&&q.last_batch.workers_used==3&&q.last_batch.submitted==3&&q.last_batch.succeeded==3&&
      q.working.owners==4&&q.assigned.owners==4&&q.working.limit_bytes==16*mib&&q.assigned.limit_bytes==64*mib);
    constexpr uint64_t indices[]{16,23,32},sources[]{4,5,6},destinations[]{5,4,7};
    for(unsigned i=0;i<3;++i){const auto& l=q.last[i];CHECK(l.initialized&&l.replay.eligible&&l.replay.begun&&l.replay.rolled_back&&l.replay.selected.candidate_index==indices[i]&&
      l.replay.selected.src==sources[i]&&l.replay.selected.dst==destinations[i]&&l.replay.selected.score==5&&!l.replay.selected.ua_score&&l.replay.assignment.verified&&
      !l.replay.assignment.add_attempted&&!l.replay.assignment.added&&l.term.attempted==bool(!i)&&!l.term.complete&&l.working.trial_started==1&&l.working.trial_rolled_back==1&&!l.working.trial_committed);}
    CHECK(!q.last[3].initialized&&!q.last[3].replay.eligible&&!q.last[3].term.attempted&&d.evaluation_last.rank==0&&d.evaluation_last.eligible==1&&
      d.evaluation_last.jobs[0].selected.candidate_index==16&&d.evaluation_last.jobs[0].problem==errc::resource_limit&&!d.evaluation_last.jobs[1].eligible);
    retired(r);copied_bounds(r);status before{},after{};REQUIRE(w.inspect_merger_automatic(h,before,e));CHECK(before.initialized&&before.ready&&before.usable&&!before.stale);
    const saved unchanged{before.state};const auto allocations=main.allocation_count(),copies=main.tracked_copy_bytes();REQUIRE(w.inspect_merger_automatic(h,after,e));
    CHECK(unchanged.matches(after.state)&&main.current()==current&&main.allocation_count()==allocations&&main.tracked_copy_bytes()==copies);
    larch3::object_handle prefix{};larch3::resident_merger_prepared_publish_report published{};larch3::resident_merger_retire_report retired_owner{};
    REQUIRE(w.publish_merger_prepared("prefix",h,prefix,published,e)&&w.retire_merger(h,retired_owner,e));const auto* g=w.graph_view(prefix,e);REQUIRE(g);
    CHECK(!retired_owner.released.current_bytes&&wr::science(*g,star(),scratch,e,'h'));
  }CHECK(!main.current()&&!scratch.current());}
} // namespace
int main(){char directory[]="/tmp/ogi-shortlist-guards-XXXXXX";if(!mkdtemp(directory))return 1;char paths[2][512]{};
  for(unsigned i=0;i<2;++i){snprintf(paths[i],sizeof paths[i],"%s/source%u.pb",directory,i);memory_budget memory{32*mib},writer{8*mib};graph g{};error e{};
    if(!fc::emit(i?star():constant(),g,{.memory=&memory},e)||!save_native(g,paths[i],writer,e))return 1;}
  zero_and_signed(paths[0]);shortlist_query_failure(paths[1]);for(auto path:paths)CHECK(!unlink(path));CHECK(!rmdir(directory));if(!failures)puts("weighted shortlist guards pass");return failures?1:0;}
