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
void check(bool good,int line){if(!good){fprintf(stderr,"checkpoint fanout science assertion at %d\n",line);++failures;}}
#define CHECK(v) check(bool(v),__LINE__)
#define REQUIRE(v) do{if(!(v)){check(false,__LINE__);return;}}while(false)
bool same(const radius_spr_walk_options& a,const radius_spr_walk_options& b){return a.radius==b.radius&&a.pair_cap==b.pair_cap&&
  a.max_steps==b.max_steps&&a.move_seed==b.move_seed&&a.accept_threshold==b.accept_threshold&&a.worsening_budget==b.worsening_budget;}
bool same(const radius_spr_collect_options& a,const radius_spr_collect_options& b){return a.radius==b.radius&&a.pair_cap==b.pair_cap&&
  a.max_moves==b.max_moves&&a.acceptance==b.acceptance;}
bool same(const radius_spr_rank& a,const radius_spr_rank& b){return a.candidate_index==b.candidate_index&&a.src==b.src&&a.dst==b.dst&&
  a.lca==b.lca&&a.score==b.score&&a.ua_score==b.ua_score;}
struct scan {
  uint64_t score{},ua{},pairs{},valid{},profits{},ties{},worse{},ranked{},initial_nodes{},initial_edges{},nodes{},edges{};
  radius_spr_rank ranks[4]{};
  static bool less(const radius_spr_rank& a,const radius_spr_rank& b){return a.score<b.score||
    (a.score==b.score&&(a.src<b.src||(a.src==b.src&&a.dst<b.dst)));}
  bool initialize(wt::model& m,const radius_spr_collect_options& o){
    initial_nodes=m.slots;initial_edges=m.edge_slots;int32_t assigned[wt::capacity][3]{};
    wt::pair values[wt::pair_capacity]{};size_t count{};
    if(!m.score(score,ua,assigned)||!m.enumerate(o.radius,values,count)||count>o.pair_cap)return false;
    pairs=count;
    for(uint64_t i=0;i<pairs;++i){const auto& p=values[i];if(!p.valid)continue;++valid;
      const auto before=m;m.apply(p.src,p.dst);const auto n=m.slots,e=m.edge_slots;m=before;m.slots=n;m.edge_slots=e;
      if(p.score==score)++ties;else if(p.score>score)++worse;else{
        ++profits;const radius_spr_rank r{i,p.src,p.dst,p.lca,p.score,p.ua};uint64_t at{};
        while(at<ranked&&!less(r,ranks[at]))++at;
        if(at<o.max_moves){if(ranked<o.max_moves)++ranked;
          for(uint64_t j=ranked-1;j>at;--j)ranks[j]=ranks[j-1];ranks[at]=r;}
      }
    }
    nodes=m.slots;edges=m.edge_slots;return true;
  }
};
struct expected {
  wt::model models[4]{};cp::step steps[4][4]{};scan scans[4]{};
  cp::union_model all{},checkpoints{},final_only{};
  bool active[4][4]{},ended[4]{};
  uint64_t rows[4]{},eligible[4]{},accepted[4]{},last[4]{},rng[4]{},spent[4]{};
  uint64_t levels{},added{},alternatives{},rank_rows[4]{},compact[4][4]{},live[4][4]{},rank_compact[4][4]{};
  bool initialize(const graph& source,bool six,uint64_t start,size_t count,
                  const radius_spr_walk_options& walk,const radius_spr_collect_options& collect){
    wt::model initial{};if(!initial.initialize(source)||!all.add(initial,six)||!final_only.add(initial,six))return false;
    for(size_t i=0;i<count;++i){models[i]=initial;rng[i]=wt::keyed(walk.move_seed,start+i);
      if(!all.add(initial,six)||!final_only.add(initial,six))return false;}
    for(uint64_t k=0;k<walk.max_steps;++k){
      for(size_t i=0;i<count;++i)if(!ended[i]){active[k][i]=true;++rows[k];last[i]=k;auto& p=steps[k][i];
        if(!cp::advance(models[i],rng[i],spent[i],walk,p)||!p.scan.complete)return false;
        compact[k][i]=models[i].endpoint();live[k][i]=models[i].count;ended[i]=p.blocked||!p.scan.eligible;
        if(p.scan.committed){++eligible[k];++accepted[i];++added;if(!all.add(models[i],six))return false;}}
      if(!rows[k])break;++levels;
    }
    checkpoints=all;
    for(size_t i=0;i<count;++i)if(accepted[i]&&!final_only.add(models[i],six))return false;
    for(size_t i=0;i<count;++i)if(!scans[i].initialize(models[i],collect))return false;
    for(uint64_t k=0;k<collect.max_moves;++k)for(size_t i=0;i<count;++i)if(k<scans[i].ranked){
      ++rank_rows[k];++alternatives;const auto before=models[i];const auto& r=scans[i].ranks[k];models[i].apply(r.src,r.dst);
      rank_compact[k][i]=models[i].endpoint();if(!all.add(models[i],six)||!final_only.add(models[i],six))return false;
      const auto n=models[i].slots,e=models[i].edge_slots;models[i]=before;models[i].slots=n;models[i].edge_slots=e;
    }
    return true;
  }
};

// Literal role IDs belong only to this independent oracle, never native IDs.
// Every real role is C at site2, every site3 is A; UA is AAA.
void primary_literal(const cp::union_model& u){
  struct literal{uint8_t name{},site1{};uint64_t parts[3]{};};
  constexpr literal roles[]{
    {'f',1,{}},{'d',1,{}},{'c',1,{}},{'e',0,{}},{'b',0,{}},{'a',0,{}},
    {0,1,{4,8,32}},{0,0,{1,2,16}},{0,0,{19,44}},{0,0,{63}},
    {0,1,{2,4}},{0,1,{6,8,32}},{0,0,{1,16}},{0,0,{17,46}},
    {0,1,{2,32}},{0,1,{4,8,34}},{0,0,{2,17}}
  };
  constexpr cp::arc arcs[]{
    {9,8,-0.0f},{8,7,3},{8,6,4},{7,5,5},{7,4,6},{7,3,7},{6,2,1},{6,1,9},{6,0,1},
    {9,13,-0.0f},{13,12,3},{13,11,4},{12,5,5},{12,3,7},{11,1,9},{11,0,10},
    {11,10,1},{10,2,1},{10,4,1},{13,15,4},{15,1,9},{15,2,1},{15,14,1},{14,0,1},{14,4,1},
    {8,16,1},{16,12,1},{16,4,1}
  };
  CHECK(u.nodes==17&&u.edges==28&&u.mutations()==7&&u.inputs==5&&u.source_nodes==53&&u.source_edges==48);
  for(uint64_t i=0;i<17;++i){const auto& a=u.roles[i];const auto& b=roles[i];uint64_t degree{},mask{};
    for(auto part:b.parts){degree+=bool(part);mask|=part;}
    if(b.name)mask=uint64_t{1}<<(b.name-'a');
    CHECK(a.name==b.name&&a.kind==(i==9?node_kind::ua:b.name?node_kind::leaf:node_kind::inner)&&
      a.leaves==mask&&a.degree==degree&&a.bases[0]==b.site1&&a.bases[1]==(i==9?0:1)&&!a.bases[2]);
    for(uint64_t p=0;p<degree;++p){bool found{};for(auto want:b.parts)found|=want==a.parts[p];CHECK(found);}
  }
  for(uint64_t i=0;i<28;++i)CHECK(u.arcs[i].parent==arcs[i].parent&&u.arcs[i].child==arcs[i].child&&
    final_context_test::bits(u.arcs[i].weight)==final_context_test::bits(arcs[i].weight));
}
void segment(const radius_spr_walk_report& a,const cp::step& p){const auto& s=p.scan;const auto& last=a.last;
  CHECK(a.attempted&&a.score_known&&a.completed_steps==1&&a.accepted_steps==uint64_t(s.committed)&&
    a.initial_score==s.baseline&&a.initial_ua_score==s.ua&&a.score==p.score&&a.ua_score==p.ua&&
    a.initial_rng_state==s.initial_rng&&a.final_rng_state==s.final_rng&&a.rng_draws==s.draws&&
    a.trajectory_spent_before==p.spent_before&&a.trajectory_spent_after==p.spent_after&&
    a.worsening_spent==p.spent_after-p.spent_before&&a.worsening_budget_exhausted==p.blocked&&
    a.no_eligible==!s.eligible&&a.step_limit_reached==s.committed&&a.query_count==1+s.scored&&
    a.pairs==s.count&&a.scored_pairs==s.scored&&a.invalid_pairs==s.invalid&&
    a.node_slots==s.final_nodes&&a.edge_slots==s.final_edges&&last.chosen_index==s.chosen&&
    last.chosen_ordinal==s.ordinal&&last.committed==s.committed&&last.budget_blocked==p.blocked);
  if(s.chosen!=wt::none)CHECK(last.src==s.pairs[s.chosen].src&&last.dst==s.pairs[s.chosen].dst&&
    last.chosen_score==s.pairs[s.chosen].score&&last.chosen_ua_score==s.pairs[s.chosen].ua);
}
void walk_observations(const larch3::resident_merger_walk_checkpoints_report& c,const expected& e,
                       uint64_t start,size_t count,uint32_t workers){
  CHECK(c.attempted_levels==e.levels&&c.completed_levels==e.levels&&c.baseline_added==count&&
    c.checkpoint_added==e.added&&c.checkpoint_eligible==e.added&&c.copied_report_bytes==sizeof(c.level));
  if(e.eligible[e.levels-1])CHECK(c.phase.publication.submitted==e.eligible[e.levels-1]&&
    c.phase.publication.succeeded==e.eligible[e.levels-1]);
  for(uint64_t k=0;k<e.levels;++k){const auto& l=c.level[k];
    CHECK(l.attempted&&l.joined&&l.successful&&l.completed&&l.verified==bool(e.eligible[k])&&
      l.index==k&&l.active_rows==e.rows[k]&&l.eligible==e.eligible[k]&&l.added==e.eligible[k]&&
      l.search.succeeded==e.rows[k]&&l.search.workers_used==(workers<e.rows[k]?workers:e.rows[k])&&
      l.assignment.started==bool(e.eligible[k])&&l.assignment.succeeded==e.eligible[k]);
    for(size_t i=0;i<count;++i){const auto& job=l.jobs[i];CHECK(job.active==e.active[k][i]);if(!job.active)continue;
      const auto& p=e.steps[k][i];segment(job.segment,p);
      CHECK(job.id==start+i&&job.ended==(p.blocked||!p.scan.eligible)&&job.eligible==p.scan.committed&&
        job.checkpoint.attempted==p.scan.committed&&job.checkpoint.verified==p.scan.committed&&
        job.checkpoint.add_attempted==p.scan.committed&&job.checkpoint.added==p.scan.committed);
      if(p.scan.committed)CHECK(job.checkpoint.score==p.score&&job.checkpoint.ua_score==p.ua&&
        job.checkpoint.mutations==p.score&&job.checkpoint.nodes==e.live[k][i]&&job.checkpoint.compact_mutations==e.compact[k][i]);
    }
  }
  for(uint64_t k=e.levels;k<4;++k){CHECK(!c.level[k].attempted&&!c.level[k].assignment.started);
    for(size_t i=0;i<count;++i)CHECK(!c.level[k].jobs[i].active&&!c.level[k].jobs[i].checkpoint.attempted);}
  for(size_t i=0;i<count;++i){const auto& f=c.final[i];const auto& p=e.steps[e.last[i]][i];
    CHECK(f.id==start+i&&f.initialized&&f.score_known&&f.stopped==e.ended[i]&&f.rng_state==e.rng[i]&&
      f.worsening_spent==e.spent[i]&&f.score==p.score&&f.ua_score==p.ua&&
      f.accepted_steps==e.accepted[i]&&f.checkpoint_added==e.accepted[i]);
    segment(c.phase.jobs[i].search,p);
  }
}
bool open(larch3::workspace& w,const char* path,larch3::merger_handle& h,error& e){
  larch3::object_handle source{};larch3::resident_merger_begin_report b{};
  return w.load("source",path,source,e)&&w.begin_merger("builder",source,h,b,e)&&w.drop_graph(source,e);
}
void science(const char* path,const graph& source,bool six,uint64_t start,size_t count,
             radius_spr_walk_options wo,radius_spr_collect_options co,storage_backend backing,uint32_t workers,
             bool slots=false,bool alias=false){
  expected want{};REQUIRE(want.initialize(source,six,start,count,wo,co));
  if(six&&start==12&&count==1&&wo.max_steps==2&&wo.worsening_budget){primary_literal(want.all);
    CHECK(want.checkpoints.nodes==16&&want.checkpoints.edges==25&&want.checkpoints.mutations()==7&&
      want.added==2&&want.alternatives==1&&want.steps[0][0].scan.chosen==17&&want.steps[1][0].scan.chosen==16&&
      want.rng[0]==16503015661507516495ULL&&want.spent[0]==1&&want.scans[0].ranks[0].src==5&&
      want.scans[0].ranks[0].dst==2&&want.models[0].slots==135&&want.models[0].edge_slots==434);}
  if(six&&start==12&&count==2)CHECK(want.checkpoints.nodes==20&&want.checkpoints.edges==35&&want.all.nodes==21&&
    want.all.edges==38&&want.all.mutations()==11&&want.all.inputs==8&&want.all.source_nodes==85&&want.all.source_edges==77&&
    want.scans[0].ranked==1&&!want.scans[1].ranked);
  if(six&&start==13&&wo.max_steps==1)CHECK(want.all.nodes==18&&want.all.edges==29&&want.all.mutations()==8&&
    want.all.inputs==7&&want.all.source_nodes==75&&want.all.source_edges==68&&want.scans[0].ranked==4);
  if(six&&start==3)CHECK(want.rows[0]==4&&want.rows[1]==3&&!want.active[1][0]&&!want.alternatives);
  auto o=larch3_test::options(backing,workers);memory_budget main{64*cp::mib},scratch{16*cp::mib};error err{};
  {
    larch3::workspace w{main,o};larch3::merger_handle h{};REQUIRE(open(w,path,h,err));
    larch3::object_handle prior_handle{},output{},held_slots[15]{};larch3::resident_merger_prepared_publish_report pub{};
    REQUIRE(w.publish_merger_prepared("before",h,prior_handle,pub,err));
    const auto* prior=w.graph_view(prior_handle,err);REQUIRE(prior);fitch_test::frozen before{*prior};
    // The immutable earlier output plus fifteen loaded graphs fill ALL slots.
    if(slots)for(unsigned i=0;i<15;++i){char name[24]{};snprintf(name,sizeof name,"held%u",i);REQUIRE(w.load(name,path,held_slots[i],err));}
    const auto held=w.reserved_bytes(),objects=w.object_count(),current=main.current();
    larch3::resident_merger_walk_checkpoints_fanout_report report{};report.common.operation=wo;report.fanout.operation=co;
    REQUIRE(w.walk_merger_checkpoints_fanout(h,1979,start,count,alias?report.common.operation:wo,alias?report.fanout.operation:co,report,err));
    const auto& c=report.common;const auto& f=report.fanout;walk_observations(c,want,start,count,workers);
    CHECK(c.completed&&!c.cancelled&&c.problem==errc::none&&same(c.operation,wo)&&same(c.phase.operation,wo)&&same(f.operation,co)&&
      f.attempted&&f.completed&&!f.cancelled&&f.ranked_moves==want.alternatives&&f.alternatives_added==want.alternatives&&
      f.search.succeeded==count&&f.search.workers_used==(workers<count?workers:count)&&
      c.merge.graphs_added==want.all.inputs&&c.merge.add_calls==want.all.inputs&&!c.merge.add_failures&&
      c.merge.source_nodes==want.all.source_nodes&&c.merge.source_edges==want.all.source_edges&&
      c.merge.duplicate_nodes==want.all.source_nodes-want.all.inputs-(want.all.nodes-1)&&
      c.merge.duplicate_edges==want.all.source_edges-want.all.edges&&c.status.nodes==want.all.nodes&&c.status.edges==want.all.edges&&
      w.object_count()==objects&&w.reserved_bytes()==held&&main.current()==current&&
      c.reserved_bytes==held+o.output_bytes+o.controller_bytes+count*(o.working_bytes+o.output_bytes));
    for(size_t i=0;i<count;++i){const auto& s=want.scans[i];const auto& a=f.jobs[i].search;const auto& working=c.phase.jobs[i].working;
      uint64_t rolled=s.valid+s.ranked;for(uint64_t k=0;k<want.levels;++k)if(want.active[k][i])rolled+=want.steps[k][i].scan.scored;
      CHECK(a.baseline_scored&&a.complete&&!a.incomplete&&a.baseline_score==s.score&&a.baseline_ua_score==s.ua&&
        a.baseline_score==c.final[i].score&&a.baseline_ua_score==c.final[i].ua_score&&a.pairs==s.pairs&&a.scored_pairs==s.valid&&
        a.profitable_pairs==s.profits&&a.ties==s.ties&&a.worse==s.worse&&a.query_count==1+s.valid&&a.ranked_moves==s.ranked&&
        a.initial_node_slots==s.initial_nodes&&a.initial_edge_slots==s.initial_edges&&a.node_slots==s.nodes&&a.edge_slots==s.edges&&
        working.trial_committed==want.accepted[i]&&working.trial_rolled_back==rolled&&
        working.node_slots==want.models[i].slots&&working.edge_slots==want.models[i].edge_slots&&
        !c.working[i].current_bytes&&!c.assigned[i].current_bytes&&c.assigned[i].limit_bytes==o.output_bytes);
      const auto& endpoint=want.steps[want.last[i]][i];
      if(endpoint.scan.committed)CHECK(c.phase.jobs[i].reassignment.score==endpoint.score&&
        c.phase.jobs[i].reassignment.ua_score==endpoint.ua&&c.phase.jobs[i].compact.mutations==want.compact[want.last[i]][i]);
    }
    for(uint64_t k=0;k<co.max_moves;++k){const auto& rank=f.rank[k];CHECK(rank.eligible==want.rank_rows[k]&&rank.added==want.rank_rows[k]&&
        rank.batch.started==bool(want.rank_rows[k])&&rank.batch.succeeded==want.rank_rows[k]);
      for(size_t i=0;i<count;++i){const bool active=k<want.scans[i].ranked;const auto& r=rank.jobs[i];
        CHECK(r.eligible==active&&r.begun==active&&r.rolled_back==active&&r.assignment.attempted==active&&
          r.assignment.verified==active&&r.assignment.add_attempted==active&&r.assignment.added==active);
        if(active)CHECK(same(r.selected,want.scans[i].ranks[k])&&r.assignment.score==r.selected.score&&
          r.assignment.ua_score==r.selected.ua_score&&r.assignment.mutations==r.selected.score&&
          r.assignment.compact_mutations==want.rank_compact[k][i]);}
    }
    CHECK(!c.source_budget.current_bytes&&!c.controller.current_bytes&&before.unchanged(*prior));
    if(slots)REQUIRE(w.drop_graph(held_slots[0],err));
    REQUIRE(w.publish_merger_prepared("after",h,output,pub,err));const auto* out=w.graph_view(output,err);REQUIRE(out);fitch_test::frozen survivor{*out};
    if(slots)for(unsigned i=1;i<15;++i)REQUIRE(w.drop_graph(held_slots[i],err));
    larch3::resident_merger_retire_report retired{};REQUIRE(w.retire_merger(h,retired,err));
    CHECK(!retired.released.current_bytes&&survivor.unchanged(*out)&&before.unchanged(*prior));
    CHECK(want.all.matches(*out)&&validate_semantics(*out,{.memory=&scratch},err));w.clear();
  }
  CHECK(!main.current());
}
// Actual old85 and87 controls bind the common walk-only observations, and
// show that final-only fanout really omits the earlier distinct checkpoint.
void old_controls(const char* path,const graph& source){
  expected want{};const radius_spr_walk_options wo{3,64,2,2718,1,1};const radius_spr_collect_options co{3,64,4};
  REQUIRE(want.initialize(source,true,12,1,wo,co));
  CHECK(want.final_only.nodes==15&&want.final_only.edges==22&&want.final_only.mutations()==5&&want.final_only.inputs==4);
  auto o=larch3_test::options(storage_backend::chain,1);memory_budget main{64*cp::mib};error err{};
  for(unsigned old=0;old<2;++old){
    larch3::workspace w{main,o};larch3::merger_handle h{};REQUIRE(open(w,path,h,err));
    if(!old){larch3::resident_merger_walk_checkpoints_report r{};REQUIRE(w.walk_merger_checkpoints(h,1979,12,1,wo,r,err));
      walk_observations(r,want,12,1,1);CHECK(r.status.nodes==16&&r.status.edges==25&&r.merge.graphs_added==4&&
        r.phase.jobs[0].reassignment.score==3&&r.phase.jobs[0].reassignment.ua_score==1);}
    else{larch3::resident_merger_walk_fanout_report r{};REQUIRE(w.walk_merger_fanout(h,1979,12,1,wo,co,r,err));
      CHECK(r.common.endpoint_added==1&&r.fanout.alternatives_added==1&&r.common.status.nodes==15&&r.common.status.edges==22&&
        r.common.merge.graphs_added==4&&r.common.phase.jobs[0].search.final_rng_state==want.rng[0]);}
    larch3::object_handle output{};larch3::resident_merger_publish_report p{};REQUIRE(w.publish_merger("control",h,output,p,err));
    larch3::resident_merger_retire_report retired{};REQUIRE(w.retire_merger(h,retired,err));const auto* out=w.graph_view(output,err);REQUIRE(out);
    CHECK((old?want.final_only:want.checkpoints).matches(*out));w.clear();CHECK(!main.current());
  }
}
} // namespace
int main(){
  char directory[]="/tmp/larch3-checkpoint-fanout-XXXXXX";if(!mkdtemp(directory))return 1;
  char paths[3][256]{};for(unsigned i=0;i<3;++i)snprintf(paths[i],sizeof paths[i],"%s/source%u.pb",directory,i);
  memory_budget memory{32*cp::mib},writer{8*cp::mib};graph source[3]{};error err{};
  if(!budgeted_command_test::source(source[0],{.memory=&memory},err)||!cp::tiny_source(source[1],{.memory=&memory},err)||
     !cp::tiny_source(source[2],{.memory=&memory},err,true))return 1;
  for(unsigned i=0;i<3;++i)if(!save_native(source[i],paths[i],writer,err))return 1;
  science(paths[0],source[0],true,12,1,{3,64,2,2718,1,1},{3,64,4},storage_backend::chain,1,false,true);
  science(paths[0],source[0],true,13,1,{3,64,1,2718,1,1},{3,64,4},storage_backend::cdra,4);
  constexpr storage_backend backings[]{storage_backend::chain,storage_backend::cdra};
  for(auto backing:backings){const uint32_t workers=backing==storage_backend::chain?1:4;
    science(paths[0],source[0],true,12,2,{3,64,2,2718,1,1},{3,64,4},backing,workers);
    science(paths[0],source[0],true,12,4,{3,64,2,2718,1,1},{3,64,2},backing,workers);
    science(paths[0],source[0],true,3,4,{3,64,2,2718,1,0},{3,64,4},backing,workers);}
  science(paths[0],source[0],true,12,1,{3,64,2,2718,1,1},{3,64,4},storage_backend::cdra,4,true);
  science(paths[1],source[1],false,12,1,{2,8,3,2718},{2,8,4},storage_backend::chain,1);
  science(paths[2],source[2],false,12,1,{2,8,3,2718},{2,8,4},storage_backend::cdra,4);
  science(paths[1],source[1],false,12,1,{1,4,3,2718},{2,8,4},storage_backend::cdra,4);
  old_controls(paths[0],source[0]);
  for(const auto& path:paths)CHECK(!unlink(path));CHECK(!rmdir(directory));
  if(!failures)puts("checkpoint-retaining same-endpoint fanout, exact unions and source-free observations passed");
  return failures?1:0;
}
