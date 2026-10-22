#include "merger_checkpoints_fixture.hpp"
#include "larch3_science_fixture.hpp"
#include <ogi_phylo/save_native.hpp>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>

using namespace ogi_phylo;
namespace cp=checkpoint_test;
namespace wt=radius_walk_test;
namespace {
int failures{};
void check(bool good,int line){if(!good){fprintf(stderr,"same-endpoint fanout assertion at %d\n",line);++failures;}}
#define CHECK(v) check(bool(v),__LINE__)
#define REQUIRE(v) do{if(!(v)){check(false,__LINE__);return;}}while(false)
bool same(const radius_spr_walk_options& a,const radius_spr_walk_options& b){return a.radius==b.radius&&a.pair_cap==b.pair_cap&&
  a.max_steps==b.max_steps&&a.move_seed==b.move_seed&&a.accept_threshold==b.accept_threshold&&a.worsening_budget==b.worsening_budget;}
bool same(const radius_spr_collect_options& a,const radius_spr_collect_options& b){return a.radius==b.radius&&a.pair_cap==b.pair_cap&&a.max_moves==b.max_moves&&a.acceptance==b.acceptance;}
bool same(const radius_spr_rank& a,const radius_spr_rank& b){return a.candidate_index==b.candidate_index&&a.src==b.src&&a.dst==b.dst&&a.lca==b.lca&&a.score==b.score&&a.ua_score==b.ua_score;}
struct collection {
  uint64_t score{},ua{},count{},scored{},invalid{},profits{},ties{},worse{},ranked{};
  uint64_t initial_nodes{},initial_edges{},scan_nodes{},scan_edges{};
  radius_spr_rank ranks[4]{};
  static bool less(const radius_spr_rank& a,const radius_spr_rank& b){
    return a.score<b.score||(a.score==b.score&&(a.src<b.src||(a.src==b.src&&a.dst<b.dst)));
  }
  bool prepare(wt::model& m,const radius_spr_collect_options& options){
    initial_nodes=m.slots;initial_edges=m.edge_slots;int32_t assigned[wt::capacity][3]{};
    if(!m.score(score,ua,assigned))return false;
    wt::pair pairs[wt::pair_capacity]{};size_t size{};
    if(!m.enumerate(options.radius,pairs,size)||size>options.pair_cap)return false;count=size;
    for(uint64_t i=0;i<count;++i){const auto& p=pairs[i];if(!p.valid){++invalid;continue;}++scored;
      const auto before=m;m.apply(p.src,p.dst);const auto n=m.slots,e=m.edge_slots;m=before;m.slots=n;m.edge_slots=e;
      if(p.score==score)++ties;else if(p.score>score)++worse;else{
        ++profits;const radius_spr_rank value{.candidate_index=i,.src=p.src,.dst=p.dst,.lca=p.lca,.score=p.score,.ua_score=p.ua};
        uint64_t at{};while(at<ranked&&!less(value,ranks[at]))++at;
        if(at<options.max_moves){if(ranked<options.max_moves)++ranked;
          for(uint64_t j=ranked-1;j>at;--j)ranks[j]=ranks[j-1];ranks[at]=value;}
      }
    }
    scan_nodes=m.slots;scan_edges=m.edge_slots;return true;
  }
};
struct expected {
  wt::model models[4]{};cp::step walk[4]{};collection scans[4]{};cp::union_model all{};
  uint64_t rng[4]{},spent[4]{},endpoints{},ranked{},rank_rows[4]{},rank_nodes[4][4]{},rank_compact[4][4]{};
  bool initialize(const graph& source,bool six,uint64_t start,size_t count,
                  const radius_spr_walk_options& walk_options,const radius_spr_collect_options& fanout){
    wt::model initial{};if(!initial.initialize(source)||!all.add(initial,six))return false;
    for(size_t i=0;i<count;++i){models[i]=initial;rng[i]=wt::keyed(walk_options.move_seed,start+i);
      if(!all.add(initial,six)||!cp::advance(models[i],rng[i],spent[i],walk_options,walk[i])||!walk[i].scan.complete)return false;}
    for(size_t i=0;i<count;++i)if(walk[i].scan.committed){++endpoints;if(!all.add(models[i],six))return false;}
    for(size_t i=0;i<count;++i){if(!scans[i].prepare(models[i],fanout))return false;ranked+=scans[i].ranked;}
    for(uint64_t k=0;k<fanout.max_moves;++k)for(size_t i=0;i<count;++i)if(k<scans[i].ranked){
      ++rank_rows[k];const auto before=models[i];const auto& r=scans[i].ranks[k];models[i].apply(r.src,r.dst);
      rank_nodes[k][i]=models[i].count;rank_compact[k][i]=models[i].endpoint();
      if(!all.add(models[i],six))return false;const auto n=models[i].slots,e=models[i].edge_slots;
      models[i]=before;models[i].slots=n;models[i].edge_slots=e;
    }
    return true;
  }
};
void scan_report(const radius_spr_collect_report& a,const collection& e,const wt::model& endpoint){
  CHECK(a.attempted&&a.baseline_scored&&a.complete&&!a.incomplete&&!a.cancelled&&
    a.baseline_score==e.score&&a.baseline_ua_score==e.ua&&a.pairs==e.count&&a.scored_pairs==e.scored&&
    a.invalid_pairs==e.invalid&&a.profitable_pairs==e.profits&&a.ties==e.ties&&a.worse==e.worse&&
    a.query_count==1+e.scored&&a.ranked_moves==e.ranked&&a.initial_node_slots==e.initial_nodes&&
    a.initial_edge_slots==e.initial_edges&&a.node_slots==e.scan_nodes&&a.edge_slots==e.scan_edges&&
    a.live_nodes==endpoint.count&&a.live_edges+1==endpoint.count);
}
void walk_report(const radius_spr_walk_report& a,const cp::step& e){const auto& s=e.scan;
  CHECK(a.attempted&&a.score_known&&a.attempted_steps==1&&a.completed_steps==1&&
    a.accepted_steps==uint64_t(s.committed)&&a.initial_score==s.baseline&&a.initial_ua_score==s.ua&&
    a.score==e.score&&a.ua_score==e.ua&&a.worsening_spent==e.spent_after&&a.worsening_budget_exhausted==e.blocked&&
    a.blocked_worsening==(e.blocked?e.delta:0)&&a.pairs==s.count&&a.scored_pairs==s.scored&&
    a.query_count==1+s.scored&&a.initial_rng_state==s.initial_rng&&a.final_rng_state==s.final_rng&&a.rng_draws==s.draws&&
    a.node_slots==s.final_nodes&&a.edge_slots==s.final_edges&&a.last.chosen_index==s.chosen&&
    a.last.committed==s.committed&&a.last.chosen_ordinal==s.ordinal);
  if(s.chosen!=wt::none){const auto& p=s.pairs[s.chosen];CHECK(a.last.src==p.src&&a.last.dst==p.dst&&
      a.last.chosen_score==p.score&&a.last.chosen_ua_score==p.ua);}
}
void literals(const expected& e,uint64_t start,size_t count,uint64_t moves,bool blocked){
  if(start==12&&count==1&&!blocked){const auto& w=e.walk[0];const auto& s=e.scans[0];const auto& r=s.ranks[0];
    CHECK(w.scan.chosen==17&&w.scan.pairs[17].src==5&&w.scan.pairs[17].dst==7&&w.score==3&&w.ua==1&&
      e.rng[0]==5102300842184318010ULL&&e.spent[0]==1&&s.score==3&&s.ua==1&&s.count==46&&s.scored==40&&
      s.profits==1&&s.ties==22&&s.worse==17&&s.ranked==1&&r.score==2&&r.ua_score==1&&
      r.src==5&&r.dst==2&&r.candidate_index==17&&r.lca==1&&e.all.nodes==15&&e.all.edges==22&&e.all.mutations()==5&&
      e.all.inputs==4&&e.all.source_nodes==42&&e.all.source_edges==38&&e.models[0].slots==94&&e.models[0].edge_slots==289);
  }
  if(start==13&&count==1){constexpr uint64_t src[]{3,7,7,7},dst[]{7,3,8,9},indexes[]{9,26,27,28};
    const auto& s=e.scans[0];CHECK(s.score==3&&s.ua==2&&s.count==40&&s.scored==34&&s.profits==4&&s.ties==30&&!s.worse&&s.ranked==moves);
    for(uint64_t k=0;k<moves;++k)CHECK(s.ranks[k].score==2&&s.ranks[k].ua_score==1&&
      s.ranks[k].src==src[k]&&s.ranks[k].dst==dst[k]&&s.ranks[k].candidate_index==indexes[k]);
    CHECK(e.all.nodes==(moves<3?14u:moves==3?16u:18u)&&e.all.edges==(moves<3?19u:moves==3?24u:29u)&&
      e.all.mutations()==(moves<3?6u:moves==3?7u:8u)&&e.all.inputs==3+moves);
  }
  if(start==12&&count==4)CHECK(e.scans[0].ranked==1&&e.scans[1].ranked==2&&e.scans[2].ranked==1&&!e.scans[3].ranked&&
    e.ranked==4&&e.all.nodes==24&&e.all.edges==45&&e.all.mutations()==12&&e.all.inputs==13&&e.all.source_nodes==138&&e.all.source_edges==125);
  if(blocked)CHECK(!e.endpoints&&!e.ranked&&e.walk[0].blocked&&e.walk[0].score==2&&e.scans[0].score==2&&!e.scans[0].profits&&e.all.inputs==2);
}
bool open(larch3::workspace& w,const char* path,larch3::merger_handle& h,error& e){
  larch3::object_handle source{};larch3::resident_merger_begin_report begin{};
  return w.load("source",path,source,e)&&w.begin_merger("builder",source,h,begin,e)&&w.drop_graph(source,e);
}
void science(const char* path,const graph& source,bool six,uint64_t start,size_t count,radius_spr_walk_options wo,
             radius_spr_collect_options co,storage_backend backing,uint32_t workers,bool alias=false){
  expected want{};REQUIRE(want.initialize(source,six,start,count,wo,co));if(six)literals(want,start,count,co.max_moves,!wo.worsening_budget);
  auto options=larch3_test::options(backing,workers);memory_budget main{64*cp::mib},scratch{16*cp::mib};error err{};
  {
    larch3::workspace w{main,options};larch3::merger_handle h{};REQUIRE(open(w,path,h,err));
    larch3::object_handle old{},result{};larch3::resident_merger_prepared_publish_report pub{};
    REQUIRE(w.publish_merger_prepared("before",h,old,pub,err));const auto* prior=w.graph_view(old,err);REQUIRE(prior);fitch_test::frozen before{*prior};
    const auto held=w.reserved_bytes(),objects=w.object_count(),current=main.current();
    larch3::resident_merger_walk_fanout_report report{};report.common.operation=wo;report.fanout.operation=co;
    REQUIRE(w.walk_merger_fanout(h,1979,start,count,alias?report.common.operation:wo,alias?report.fanout.operation:co,report,err));
    const auto& c=report.common;const auto& f=report.fanout;
    CHECK(c.attempted&&c.completed&&!c.cancelled&&c.problem==errc::none&&same(c.operation,wo)&&same(c.phase.operation,wo)&&
      same(f.operation,co)&&f.attempted&&f.completed&&!f.cancelled&&c.baseline_added==count&&c.endpoint_eligible==want.endpoints&&
      c.endpoint_added==want.endpoints&&c.phase.sampling.succeeded==count&&c.phase.search.succeeded==count&&
      f.search.started&&f.search.submitted==count&&f.search.succeeded==count&&f.search.workers_used==(workers<count?workers:count)&&
      f.ranked_moves==want.ranked&&f.alternatives_added==want.ranked&&f.source_current_bytes==c.baseline_source_current_bytes&&
      c.status.nodes==want.all.nodes&&c.status.edges==want.all.edges&&c.status.phase==larch3::merger_phase::ready);
    CHECK(c.merge.graphs_added==want.all.inputs&&c.merge.source_nodes==want.all.source_nodes&&c.merge.source_edges==want.all.source_edges&&
      c.merge.duplicate_nodes==want.all.source_nodes-want.all.inputs-(want.all.nodes-1)&&c.merge.duplicate_edges==want.all.source_edges-want.all.edges&&
      c.merge.add_calls==want.all.inputs&&!c.merge.add_failures&&w.object_count()==objects&&w.reserved_bytes()==held&&main.current()==current&&
      c.reserved_bytes==held+options.output_bytes+options.controller_bytes+count*(options.working_bytes+options.output_bytes));
    for(size_t i=0;i<count;++i){const auto& walk=c.phase.jobs[i];const auto& s=want.scans[i];
      CHECK(walk.id==start+i&&f.jobs[i].id==start+i&&f.jobs[i].status==sampling_job_status::succeeded&&
        c.baseline[i].added&&c.endpoint[i].added==want.walk[i].scan.committed&&
        c.endpoint[i].attempted==want.walk[i].scan.committed&&walk.working.trial_committed==uint64_t(want.walk[i].scan.committed)&&
        walk.working.trial_rolled_back==want.walk[i].scan.scored+s.scored+s.ranked&&
        walk.working.live_nodes==want.models[i].count&&walk.working.node_slots==want.models[i].slots&&walk.working.edge_slots==want.models[i].edge_slots);
      walk_report(walk.search,want.walk[i]);scan_report(f.jobs[i].search,s,want.models[i]);
      if(want.walk[i].scan.committed)CHECK(c.endpoint[i].score==want.walk[i].score&&c.endpoint[i].ua_score==want.walk[i].ua&&
        walk.reassignment.score==want.walk[i].score&&walk.reassignment.ua_score==want.walk[i].ua);
      CHECK(!c.working[i].current_bytes&&!c.assigned[i].current_bytes);
    }
    for(uint64_t k=0;k<co.max_moves;++k){const auto& r=f.rank[k];CHECK(r.eligible==want.rank_rows[k]&&r.added==want.rank_rows[k]&&
        r.batch.started==bool(want.rank_rows[k])&&r.batch.succeeded==want.rank_rows[k]);
      if(want.rank_rows[k])CHECK(r.rank==k&&r.source_current_bytes==c.baseline_source_current_bytes);
      for(size_t i=0;i<count;++i){const bool active=k<want.scans[i].ranked;const auto& job=r.jobs[i];
        CHECK(job.eligible==active&&job.begun==active&&job.rolled_back==active&&job.assignment.attempted==active&&
          job.assignment.verified==active&&job.assignment.add_attempted==active&&job.assignment.added==active);
        if(active)CHECK(same(job.selected,want.scans[i].ranks[k])&&job.assignment.nodes==want.rank_nodes[k][i]&&
          job.assignment.mutations==job.selected.score&&job.assignment.score==job.selected.score&&job.assignment.ua_score==job.selected.ua_score&&
          job.assignment.compact_mutations==want.rank_compact[k][i]);
      }
    }
    CHECK(!c.source_budget.current_bytes&&!c.controller.current_bytes&&before.unchanged(*prior));
    REQUIRE(w.publish_merger_prepared("after",h,result,pub,err));const auto* output=w.graph_view(result,err);REQUIRE(output);fitch_test::frozen survivor{*output};
    larch3::resident_merger_retire_report retired{};REQUIRE(w.retire_merger(h,retired,err));
    CHECK(!retired.released.current_bytes&&before.unchanged(*prior)&&survivor.unchanged(*output));
    CHECK(want.all.matches(*output)&&validate_semantics(*output,{.memory=&scratch},err));w.clear();
  }
  CHECK(!main.current());
}
// The old two-call workflow really selects the minimum CURRENT world again.
// Its baseline2 has no strict improvement, unlike SAME paid endpoint3 above.
void resampled_control(const char* path,const graph& source){
  auto options=larch3_test::options(storage_backend::chain,1);memory_budget main{64*cp::mib};error err{};
  {
    larch3::workspace w{main,options};larch3::merger_handle h{};REQUIRE(open(w,path,h,err));
    larch3::resident_merger_walk_report paid{};REQUIRE(w.walk_merger(h,1979,12,1,{3,64,1,2718,1,1},paid,err));
    CHECK(paid.phase.jobs[0].search.score==3&&paid.phase.jobs[0].search.ua_score==1&&paid.status.nodes==14&&paid.status.edges==19);
    larch3::resident_merger_collect_report collected{};REQUIRE(w.collect_merger(h,1979,0,1,3,64,4,collected,err));
    CHECK(collected.completed&&collected.phase.preparation.minimum_mutations==2&&
      collected.phase.jobs[0].search.baseline_score==2&&collected.phase.jobs[0].search.baseline_ua_score==1&&
      !collected.phase.jobs[0].search.profitable_pairs&&!collected.phase.jobs[0].search.ranked_moves&&!collected.alternatives_added&&
      collected.status.nodes==14&&collected.status.edges==19);
    wt::model model{};REQUIRE(model.initialize(source));cp::union_model expected{};REQUIRE(expected.add(model,true)&&expected.add(model,true));
    uint64_t rng=wt::keyed(2718,12),spent{};cp::step step{};REQUIRE(cp::advance(model,rng,spent,{3,64,1,2718,1,1},step)&&expected.add(model,true));
    larch3::object_handle result{};larch3::resident_merger_publish_report pub{};REQUIRE(w.publish_merger("resampled",h,result,pub,err));
    larch3::resident_merger_retire_report retired{};REQUIRE(w.retire_merger(h,retired,err));const auto* output=w.graph_view(result,err);REQUIRE(output);
    CHECK(expected.matches(*output));w.clear();
  }
  CHECK(!main.current());
}
} // namespace
int main(){
  char directory[]="/tmp/larch3-same-endpoint-fanout-XXXXXX";if(!mkdtemp(directory))return 1;
  char path[256]{},tiny_path[256]{};snprintf(path,sizeof path,"%s/six.pb",directory);snprintf(tiny_path,sizeof tiny_path,"%s/tiny.pb",directory);
  memory_budget memory{32*cp::mib},writer{8*cp::mib};graph source{},tiny{};error err{};
  if(!budgeted_command_test::source(source,{.memory=&memory},err)||!cp::tiny_source(tiny,{.memory=&memory},err)||
     !save_native(source,path,writer,err)||!save_native(tiny,tiny_path,writer,err))return 1;
  science(path,source,true,12,1,{3,64,1,2718,1,1},{3,64,4},storage_backend::chain,1,true);
  for(uint64_t k=1;k<=4;++k)science(path,source,true,13,1,{3,64,1,2718,1,1},{3,64,k},storage_backend::cdra,4);
  science(path,source,true,12,4,{3,64,1,2718,1,1},{3,64,2},storage_backend::chain,1);
  science(path,source,true,12,4,{3,64,1,2718,1,1},{3,64,2},storage_backend::cdra,4);
  science(path,source,true,12,1,{3,64,1,2718,1,0},{3,64,4},storage_backend::chain,1);
  science(tiny_path,tiny,false,12,1,{1,4,1,2718},{2,8,4},storage_backend::cdra,4);
  resampled_control(path,source);
  CHECK(!unlink(path)&&!unlink(tiny_path)&&!rmdir(directory));
  if(!failures)puts("same walked endpoints, strict ranked fanout and source-free merge science passed");return failures?1:0;
}
