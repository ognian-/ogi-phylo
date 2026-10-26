#include "weighted_radii_fixture.hpp"
#include "../src/larch3_automatic_response.hpp"
#include <ogi_phylo/larch3.hpp>
#include <ogi_phylo/save_native.hpp>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
using namespace ogi_phylo;
namespace fc=final_context_test;namespace wr=weighted_radii_test;
namespace {
constexpr uint64_t mib=uint64_t{1}<<20;using best=larch3::resident_merger_auto_best_report;using rounds=larch3::resident_merger_auto_rounds_report;
int failures{};void check(bool v,int line){if(!v){fprintf(stderr,"COUNT evaluation wave guard at %d\n",line);++failures;}}
#define CHECK(v) check(bool(v),__LINE__)
#define REQUIRE(v) do{if(!(v)){check(false,__LINE__);return;}}while(false)
struct ledger{uint64_t current,peak,allocations,copies,scratch,scratch_peak;};
ledger observe(const memory_budget& m){return {m.current(),m.peak(),m.allocation_count(),m.tracked_copy_bytes(),m.scratch_current(),m.scratch_peak()};}
bool same(ledger a,ledger b){return a.current==b.current&&a.peak==b.peak&&a.allocations==b.allocations&&a.copies==b.copies&&a.scratch==b.scratch&&a.scratch_peak==b.scratch_peak;}
larch3::workspace_options options(){larch3::workspace_options o{};o.workers=4;o.storage=storage_backend::cdra;o.aggregate_bytes=768*mib;o.max_nodes=128;o.max_edges=512;
  o.merge_bytes=32*mib;o.controller_bytes=o.output_bytes=16*mib;o.working_bytes=o.seed_bytes=o.score_bytes=8*mib;o.max_search_nodes=64;o.max_search_leaves=8;o.tile_sites=2;return o;}
fc::model star(bool c_pair=false){fc::model m{};m.nodes=c_pair?12:10;fc::add(m,0,1,0,-0.0f);
  for(unsigned i=0;i<8;++i){m.name[2+i]=uint8_t('a'+i);m.state[2+i][0]=uint8_t(i/2);fc::add(m,1,2+i,i,float(i+2));}
  if(c_pair){m.state[11][0]=1;fc::add(m,0,10,0,-0.0f);for(unsigned i=0;i<8;++i){if(i==2){fc::add(m,10,11,2,1);++i;}else fc::add(m,10,2+i,i<2?i:i-1,float(i+2));}
    fc::add(m,11,4,0,1);fc::add(m,11,5,1,1);}return m;}
bool open(larch3::workspace& w,const char* path,larch3::merger_handle& h,error& e){larch3::object_handle g{};larch3::resident_merger_begin_report r{};
  return w.load("source",path,g,e)&&w.begin_merger("builder",g,h,r,e)&&w.drop_graph(g,e);}
larch3::automatic_clade_options selection(){larch3::automatic_clade_options p{};p.switch_after=__UINT64_MAX__;p.min_leaves=2;p.max_leaves=8;p.selection_seed=1979;p.radius=2;p.pair_cap=64;return p;}
larch3::weighted_collect_options scoring(uint64_t lanes=2,uint64_t query=16*mib){larch3::weighted_collect_options p{};p.parsimony_coefficient=3;p.novelty_coefficient=1;p.delta_ceiling=-1;
  p.max_moves=1;p.query_bytes=query;p.scan_lanes=1;p.evaluation_lanes=lanes;p.evaluation_work_bytes=8*mib;p.evaluation_output_bytes=16*mib;return p;}
void retired(const best& r){CHECK(!r.common.controller.current_bytes&&!r.evaluation_waves.working.current_bytes&&!r.evaluation_waves.assigned.current_bytes&&
  !r.parallel.working.current_bytes&&!r.parallel.scoring.current_bytes);for(unsigned i=0;i<4;++i)CHECK(!r.common.working[i].current_bytes&&!r.common.assigned[i].current_bytes&&!r.common.extracted[i].current_bytes&&!r.query[i].current_bytes);}
bool read(FILE* f,char* out,size_t cap){if(fflush(f)||fseek(f,0,SEEK_SET))return false;const auto n=fread(out,1,cap-1,f);out[n]=0;return !ferror(f)&&n<cap-1;}
bool assigned(larch3::workspace& w,const char* path,larch3::object_handle& tree,error& e){larch3::object_handle source{},raw{},out[4]{};
  if(!w.load("donor",path,source,e)||!w.sample("raw",source,1979,12,raw,e))return false;const larch3::resident_fitch_request request{raw,"assigned"};larch3::resident_fitch_report r{};
  if(!w.fitch_trees(&request,1,out,r,e)||!w.drop_graph(source,e)||!w.drop_graph(raw,e))return false;tree=out[0];return true;}
void one_bank_reservation(const char* path,bool enough){auto o=options();o.aggregate_bytes=288*mib-uint64_t(!enough);memory_budget main{64*mib},scratch{16*mib};error e{};
  {larch3::workspace w{main,o};larch3::merger_handle h{};larch3::object_handle tree{};REQUIRE(open(w,path,h,e)&&assigned(w,path,tree,e));const auto* donor=w.graph_view(tree,e);REQUIRE(donor);
    fitch_test::frozen frozen{*donor};const auto memory=observe(main);const auto held=w.reserved_bytes(),objects=w.object_count();const larch3::object_handle sources[]{tree,tree};best r{};
    CHECK(held==112*mib&&w.collect_merger_auto_best(h,sources,2,12,selection(),scoring(),r,e)==enough&&r.common.reserved_bytes==288*mib&&
      main.current()==memory.current&&w.reserved_bytes()==held&&w.object_count()==objects&&frozen.unchanged(*donor));retired(r);
    if(!enough){CHECK(e.code==errc::resource_limit&&!r.common.attempted&&!r.common.baseline_added&&!r.common.alternatives_added&&same(memory,observe(main))&&
      !r.evaluation_waves.working.owners&&!r.evaluation_waves.assigned.owners);}
    else{
    const auto& c=r.common;const auto& q=r.evaluation_waves;
    CHECK(c.completed&&r.evaluation_complete&&r.queries==12&&!r.shortlist_applied&&c.baseline_added==2&&c.alternatives_added==2&&
      c.replay_batches_attempted==1&&c.replay_batches_verified==1&&c.replay_batches_completed==1&&c.last.rank==0&&c.last.eligible==2&&c.last.added==2&&
      c.status.nodes==12&&c.status.edges==19&&c.merge.graphs_added==5&&c.merge.add_calls==5&&!c.merge.add_failures&&c.merge.source_nodes==52&&c.merge.source_edges==47);
    for(unsigned row=0;row<2;++row){CHECK(r.evaluated[row]==6&&r.negative[row]==6&&r.selected_count[row]==1&&r.selected[row][0].move.candidate_index==16&&
      r.selected[row][0].novel_partitions==2&&r.selected[row][0].cost==-1&&
      c.last.jobs[row].eligible&&c.last.jobs[row].assignment.added&&c.last.jobs[row].rolled_back&&r.query[row].limit_bytes==16*mib);}
    CHECK(!r.cost_last[0].attempted&&!r.cost_last[0].complete&&!r.cost_last[0].negative&&!r.cost_last[0].parsimony_delta&&!r.cost_last[0].cost&&!r.cost_last[0].query.attempted&&
      r.cost_last[1].attempted&&r.cost_last[1].complete&&r.cost_last[1].negative&&r.cost_last[1].parsimony_delta==-1&&r.cost_last[1].cost==-1&&
      r.cost_last[1].query.attempted&&r.cost_last[1].query.complete&&r.cost_last[1].query.novel_partitions==2);
    CHECK(q.lanes==2&&q.lane_reserved_bytes==48*mib&&q.working.owners==2&&q.assigned.owners==2&&q.working.limit_bytes==16*mib&&q.assigned.limit_bytes==32*mib&&
      q.attempted==6&&q.verified==6&&q.completed==6&&q.generated==12&&q.queries==12&&q.evaluated==12&&q.initialized_lanes==12&&q.submitted==12&&q.succeeded==12&&!q.failed&&!q.cancelled&&
      q.last_row==1&&q.last_source_id==13&&!q.last_stage&&!q.last_generation&&q.last_count==2&&q.last[0].replay.selected.candidate_index==48&&q.last[1].replay.selected.candidate_index==55&&
      r.evaluation_last.rank==55&&r.evaluation_last.eligible==1&&!r.evaluation_last.jobs[0].eligible&&r.evaluation_last.jobs[1].eligible&&r.evaluation_last.jobs[1].selected.candidate_index==55);
    larch3::object_handle output{};larch3::resident_merger_prepared_publish_report published{};larch3::resident_merger_retire_report retired_owner{};
    REQUIRE(w.drop_graph(tree,e)&&w.publish_merger_prepared("owned",h,output,published,e)&&w.retire_merger(h,retired_owner,e));const auto* g=w.graph_view(output,e);REQUIRE(g);
    CHECK(!retired_owner.released.current_bytes&&wr::science(*g,star(true),scratch,e,'h'));}
  }CHECK(!main.current()&&!scratch.current());}
void copied_rows(const rounds& r){FILE* file=tmpfile();REQUIRE(file);char bytes[65536]{};
  CHECK(larch3::write_merger_optimize_response(file,"copied",r)&&read(file,bytes,sizeof bytes)&&strstr(bytes,"last_candidate_wave_row=0")&&strstr(bytes,"last_candidate_wave_source_id=12"));fclose(file);
  for(unsigned i=0;i<6;++i){auto bad=r;auto& d=bad.last.last;auto& q=d.evaluation_waves;
    if(i==0)q.last_row=4;if(i==1)q.last_source_id=13;if(i==2)d.common.count=1;
    if(i==3){q.last_row=1;q.last_source_id=13;}
    if(i==4){q={};q.last_row=1;}
    if(i==5){d.common.start=__UINT64_MAX__;q.last_row=1;q.last_source_id=0;d.evaluation_last={};}
    file=tmpfile();REQUIRE(file);CHECK(!larch3::write_merger_optimize_response(file,"copied",bad)&&ftell(file)==0);fclose(file);}}
void joined_query_failure(const char* path){memory_budget main{64*mib},scratch{16*mib};error e{};
  {larch3::workspace w{main,options()};larch3::merger_handle h{};REQUIRE(open(w,path,h,e));larch3::automatic_round_options p{};p.sample_seed=1979;p.max_iterations=p.patience=1;
    p.source_bytes=p.initial_tree_bytes=16*mib;p.selection=selection();p.radii.max_stages=1;p.radii.scoring=scoring(4,1);p.move_policy=larch3::automatic_move_policy::exhaustive_weighted;
    const auto current=main.current(),held=w.reserved_bytes();rounds r{};
    CHECK(!w.collect_merger_auto_rounds(h,12,4,p,r,e)&&e.code==errc::resource_limit&&r.attempted&&!r.completed&&r.attempted_iterations==1&&!r.completed_iterations&&
      !r.objective_observed&&r.baseline_added==4&&!r.alternatives_added&&r.public_add_attempts==4&&main.current()==current&&w.reserved_bytes()==held&&!w.object_count());
    const auto& d=r.last.last;const auto& c=d.common;const auto& q=d.evaluation_waves;
    CHECK(!d.evaluation_complete&&!d.shortlist_applied&&d.queries==1&&d.evaluation_batches_attempted==1&&d.evaluation_batches_verified==1&&!d.evaluation_batches_completed&&
      c.baseline_added==4&&!c.alternatives_added&&!c.replay_batches_attempted&&!c.last.eligible&&c.merge.graphs_added==5&&c.merge.add_calls==5&&!c.merge.add_failures&&c.status.phase==larch3::merger_phase::ready);
    for(unsigned row=0;row<4;++row)CHECK(!d.evaluated[row]&&!d.negative[row]&&!d.selected_count[row]&&c.baseline[row].verified&&c.baseline[row].added&&
      !r.initial_trees[row].current_bytes&&c.phase.jobs[row].search.pairs==56&&c.phase.jobs[row].search.scored_pairs==56);
    CHECK(q.lanes==4&&q.working.owners==4&&q.assigned.owners==4&&q.lane_reserved_bytes==96*mib&&q.attempted==1&&q.verified==1&&!q.completed&&
      q.generated==4&&q.queries==1&&!q.evaluated&&q.initialized_lanes==4&&q.submitted==4&&q.succeeded==4&&!q.failed&&!q.cancelled&&
      !q.last_row&&q.last_source_id==12&&!q.last_stage&&!q.last_generation&&q.last_count==4&&d.evaluation_last.rank==16&&d.evaluation_last.eligible==1&&d.evaluation_last.jobs[0].eligible);
    constexpr uint64_t index[]{16,23,32,39};for(unsigned lane=0;lane<4;++lane)CHECK(q.last[lane].initialized&&q.last[lane].replay.rolled_back&&q.last[lane].replay.assignment.verified&&
      q.last[lane].replay.selected.candidate_index==index[lane]&&q.last[lane].term.attempted==bool(!lane)&&!q.last[lane].term.complete&&!q.last[lane].replay.assignment.add_attempted);
    for(unsigned row=1;row<4;++row)CHECK(!d.evaluation_last.jobs[row].eligible);
    CHECK(!r.initial_source.current_bytes);retired(d);copied_rows(r);larch3::object_handle output{};larch3::resident_merger_prepared_publish_report published{};larch3::resident_merger_retire_report retired_owner{};
    REQUIRE(w.publish_merger_prepared("prefix",h,output,published,e)&&w.retire_merger(h,retired_owner,e));const auto* g=w.graph_view(output,e);REQUIRE(g);
    CHECK(!retired_owner.released.current_bytes&&wr::science(*g,star(),scratch,e,'h'));
  }CHECK(!main.current()&&!scratch.current());}
} // namespace
int main(){char directory[]="/tmp/ogi-count-waves-guards-XXXXXX";if(!mkdtemp(directory))return 1;char path[512]{};snprintf(path,sizeof path,"%s/source.pb",directory);
  {memory_budget memory{32*mib},writer{8*mib};graph g{};error e{};if(!fc::emit(star(),g,{.memory=&memory},e)||!save_native(g,path,writer,e))return 1;}
  one_bank_reservation(path,false);one_bank_reservation(path,true);joined_query_failure(path);CHECK(!unlink(path)&&!rmdir(directory));if(!failures)puts("COUNT evaluation wave guards pass");return failures?1:0;}
