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
void check(bool good,int line) {
  if(!good){fprintf(stderr,"retained checkpoint science assertion at %d\n",line);++failures;}
}
#define CHECK(v) check(bool(v),__LINE__)
#define REQUIRE(v) do{if(!(v)){check(false,__LINE__);return;}}while(false)

bool same(const radius_spr_walk_options& a,const radius_spr_walk_options& b) {
  return a.radius==b.radius&&a.pair_cap==b.pair_cap&&a.max_steps==b.max_steps&&a.move_seed==b.move_seed&&
    a.accept_threshold==b.accept_threshold&&a.worsening_budget==b.worsening_budget;
}
struct expectation {
  wt::model models[4]{};
  cp::step steps[4][4]{};
  cp::union_model all{};
  bool active[4][4]{},ended[4]{};
  uint64_t rng[4]{},spent[4]{},accepted[4]{},last_level[4]{},levels{},added{};
  uint64_t active_rows[4]{},eligible[4]{};
  uint64_t live[4][4]{},compact[4][4]{},baseline_nodes{},baseline_score{},baseline_ua{};
  bool initialize(const graph& source,bool six,uint64_t start,size_t count,const radius_spr_walk_options& o) {
    wt::model initial{};
    if(!initial.initialize(source)||!all.add(initial,six))return false;
    int32_t assigned[wt::capacity][3]{};baseline_nodes=initial.count;
    if(!initial.score(baseline_score,baseline_ua,assigned))return false;
    for(size_t i=0;i<count;++i){models[i]=initial;rng[i]=wt::keyed(o.move_seed,start+i);
      if(!all.add(initial,six))return false;}
    for(uint64_t level=0;level<o.max_steps;++level){
      for(size_t i=0;i<count;++i)if(!ended[i]){
        active[level][i]=true;++active_rows[level];last_level[i]=level;
        auto& s=steps[level][i];
        if(!cp::advance(models[i],rng[i],spent[i],o,s)||!s.scan.complete)return false;
        live[level][i]=models[i].count;compact[level][i]=models[i].endpoint();
        ended[i]=s.blocked||!s.scan.eligible;
        if(s.scan.committed){++eligible[level];++accepted[i];++added;if(!all.add(models[i],six))return false;}
      }
      if(!active_rows[level])break;
      ++levels;
    }
    return true;
  }
};
void compare_segment(const radius_spr_walk_report& a,const cp::step& p) {
  const auto& s=p.scan;const auto& last=a.last;const auto& strict=last.scan;
  CHECK(a.attempted&&a.score_known&&!a.cancelled&&a.attempted_steps==1&&a.completed_steps==1&&
    a.accepted_steps==uint64_t(s.committed)&&a.profitable_commits==uint64_t(s.committed&&p.score<s.baseline)&&
    a.neutral_commits==uint64_t(s.committed&&p.score==s.baseline)&&a.worsening_commits==uint64_t(s.committed&&p.delta)&&
    a.initial_score==s.baseline&&a.initial_ua_score==s.ua&&a.score==p.score&&a.ua_score==p.ua&&
    a.trajectory_spent_before==p.spent_before&&a.trajectory_spent_after==p.spent_after&&
    a.worsening_spent==p.spent_after-p.spent_before&&a.worsening_budget_exhausted==p.blocked&&
    a.blocked_worsening==(p.blocked?p.delta:0)&&a.step_limit_reached==s.committed&&a.no_eligible==!s.eligible);
  CHECK(a.initial_rng_state==s.initial_rng&&a.final_rng_state==s.final_rng&&a.rng_draws==s.draws&&
    a.pairs==s.count&&a.scored_pairs==s.scored&&a.invalid_pairs==s.invalid&&a.query_count==1+s.scored&&
    a.improving==s.improving&&a.ties==s.ties&&a.worse==s.worse&&a.node_slots==s.final_nodes&&a.edge_slots==s.final_edges);
  CHECK(last.attempted&&last.completed&&last.selected==(s.chosen!=wt::none)&&last.committed==s.committed&&
    last.budget_blocked==p.blocked&&last.worsening_delta==p.delta&&last.worsening_spent_before==p.spent_before&&
    last.worsening_spent_after==p.spent_after&&last.chosen_index==s.chosen&&last.chosen_ordinal==s.ordinal&&
    last.eligible==s.eligible&&last.initial_rng_state==s.initial_rng&&last.final_rng_state==s.final_rng&&last.rng_draws==s.draws);
  CHECK(strict.baseline_scored&&strict.complete&&!strict.incomplete&&!strict.selected&&!strict.committed&&
    strict.baseline_score==s.baseline&&strict.baseline_ua_score==s.ua&&strict.pairs==s.count&&
    strict.scored_pairs==s.scored&&strict.invalid_pairs==s.invalid&&strict.query_count==1+s.scored&&
    strict.initial_node_slots==s.initial_nodes&&strict.initial_edge_slots==s.initial_edges&&
    strict.node_slots==s.scan_nodes&&strict.edge_slots==s.scan_edges);
  if(s.chosen!=wt::none){const auto& chosen=s.pairs[s.chosen];
    CHECK(last.src==chosen.src&&last.dst==chosen.dst&&last.lca==chosen.lca&&
      last.chosen_score==chosen.score&&last.chosen_ua_score==chosen.ua);}
  if(s.committed)CHECK(last.move.new_parent==s.move.new_parent&&last.move.suppressed==s.move.suppressed);
  if(p.blocked)CHECK(!last.replay_ns&&!last.validation_ns&&!last.move.new_count);
}
void assignment(const larch3::resident_feedback_assignment& a,const cp::step& p,uint64_t nodes,uint64_t compact) {
  CHECK(a.attempted==p.scan.committed&&a.verified==p.scan.committed&&
    a.add_attempted==p.scan.committed&&a.added==p.scan.committed);
  if(p.scan.committed){CHECK(a.status==sampling_job_status::succeeded&&a.problem==errc::none&&
      a.score==p.score&&a.ua_score==p.ua&&a.mutations==p.score&&a.nodes==nodes&&a.edges+1==nodes&&
      a.compact_mutations==compact);}
}
void cleanup(const larch3::resident_merger_walk_checkpoints_report& r) {
  CHECK(!r.source_budget.current_bytes&&!r.controller.current_bytes);
  for(size_t i=0;i<r.count&&i<4;++i)CHECK(!r.working[i].current_bytes&&!r.assigned[i].current_bytes);
}
void report_science(const larch3::resident_merger_walk_checkpoints_report& r,const expectation& e,
                    const radius_spr_walk_options& o,uint64_t start,size_t count,uint32_t workers) {
  CHECK(r.attempted&&r.completed&&!r.cancelled&&r.problem==errc::none&&same(r.operation,o)&&
    r.start==start&&r.count==count&&r.sample_seed==1979&&r.attempted_levels==e.levels&&r.completed_levels==e.levels&&
    r.baseline_added==count&&r.checkpoint_eligible==e.added&&r.checkpoint_added==e.added&&
    r.copied_report_bytes==sizeof(r.level)&&r.initial.complete&&r.initial.validated&&
    r.phase.preparation.prepared&&same(r.phase.operation,o)&&r.baseline_batch.succeeded==count&&!r.phase.published);
  CHECK(r.status.phase==larch3::merger_phase::ready&&r.status.nodes==e.all.nodes&&r.status.edges==e.all.edges&&
    r.merge.graphs_added==e.all.inputs&&r.merge.add_calls==e.all.inputs&&r.merge.add_successes==e.all.inputs&&
    !r.merge.add_failures&&r.merge.source_nodes==e.all.source_nodes&&r.merge.source_edges==e.all.source_edges&&
    r.merge.duplicate_nodes==e.all.source_nodes-e.all.inputs-(e.all.nodes-1)&&
    r.merge.duplicate_edges==e.all.source_edges-e.all.edges);
  for(uint64_t level=0;level<e.levels;++level){const auto& l=r.level[level];
    CHECK(l.index==level&&l.attempted&&l.joined&&l.successful&&l.verified==bool(l.eligible)&&l.completed&&
      l.active_rows==e.active_rows[level]&&l.eligible==e.eligible[level]&&l.added==e.eligible[level]&&
      l.search.started&&l.search.submitted==l.active_rows&&l.search.succeeded==l.active_rows&&
      l.search.workers_used==(workers<l.active_rows?workers:l.active_rows)&&
      l.search_source_current_bytes==r.baseline_source_current_bytes&&l.search_controller_current_bytes);
    CHECK(l.assignment.started==bool(l.eligible)&&l.assignment.submitted==l.eligible&&l.assignment.succeeded==l.eligible);
    if(l.eligible)CHECK(l.assignment_source_current_bytes==r.baseline_source_current_bytes&&l.assignment_controller_current_bytes);
    for(size_t i=0;i<count;++i){const auto& actual=l.jobs[i];
      CHECK(actual.active==e.active[level][i]);
      if(!e.active[level][i])continue;
      const auto& p=e.steps[level][i];
      CHECK(actual.id==start+i&&actual.status==sampling_job_status::succeeded&&actual.problem==errc::none&&
        actual.eligible==p.scan.committed&&actual.ended==(p.blocked||!p.scan.eligible));
      compare_segment(actual.segment,p);assignment(actual.checkpoint,p,e.live[level][i],e.compact[level][i]);
    }
  }
  for(size_t i=0;i<count;++i){const auto& f=r.final[i];const auto& p=e.steps[e.last_level[i]][i];
    const auto& baseline=r.baseline[i];
    CHECK(baseline.attempted&&baseline.verified&&baseline.add_attempted&&baseline.added&&
      baseline.nodes==e.baseline_nodes&&baseline.edges+1==e.baseline_nodes&&
      baseline.score==e.baseline_score&&baseline.ua_score==e.baseline_ua&&baseline.mutations==e.baseline_score);
    CHECK(f.id==start+i&&f.initialized&&f.score_known&&f.stopped==e.ended[i]&&
      f.search_status==sampling_job_status::succeeded&&f.problem==errc::none&&f.rng_state==e.rng[i]&&
      f.worsening_spent==e.spent[i]&&f.score==p.score&&f.ua_score==p.ua&&
      f.accepted_steps==e.accepted[i]&&f.checkpoint_added==e.accepted[i]);
    compare_segment(r.phase.jobs[i].search,p);
  }
  cleanup(r);
}
bool open_builder(larch3::workspace& w,const char* path,larch3::merger_handle& h,error& err) {
  larch3::object_handle source{};larch3::resident_merger_begin_report begin{};
  return w.load("source",path,source,err)&&w.begin_merger("builder",source,h,begin,err)&&w.drop_graph(source,err);
}
void literals(const expectation& e,bool six,bool positive,uint64_t start,size_t count,const radius_spr_walk_options& o) {
  if(!six&&o.radius==2){constexpr uint64_t indexes[]{3,1,5},src[]{3,3,5},dst[]{5,4,4};
    CHECK(e.levels==3&&e.added==3&&e.all.inputs==5&&e.all.source_nodes==30&&e.all.source_edges==25&&
      e.all.nodes==10&&e.all.edges==15&&e.all.mutations()==(positive?3u:0u)&&e.all.rooted_tiny_topologies()==3);
    for(unsigned s=0;s<3;++s){const auto& x=e.steps[s][0].scan;
      CHECK(x.chosen==indexes[s]&&x.pairs[x.chosen].src==src[s]&&x.pairs[x.chosen].dst==dst[s]&&
        x.count==8&&x.scored==4&&e.steps[s][0].score==uint64_t(positive)&&e.steps[s][0].ua==uint64_t(positive));}
    CHECK(e.rng[0]==9456986407121163364ULL&&!e.spent[0]);
  }
  if(six&&start==4&&count==1){CHECK(e.steps[0][0].score==2&&e.steps[1][0].score==3&&e.steps[2][0].score==2&&
      e.steps[0][0].spent_after==0&&e.steps[1][0].spent_after==1&&e.steps[2][0].spent_after==1&&
      e.all.nodes==18&&e.all.edges==29&&e.all.mutations()==7&&e.all.inputs==5);}
  if(six&&start==12){CHECK(e.accepted[0]==2&&e.steps[2][0].blocked&&e.spent[0]==1&&
      e.all.nodes==16&&e.all.edges==25&&e.all.mutations()==7&&e.all.inputs==4);}
  if(six&&start==4&&count==4){CHECK(e.all.nodes==38&&e.all.edges==78&&e.all.mutations()==24&&
      e.all.inputs==16&&e.all.source_nodes==176&&e.all.source_edges==160&&e.accepted[3]==2&&e.steps[2][3].blocked);}
  if(six&&start==3&&count==4){CHECK(e.levels==2&&e.active_rows[0]==4&&e.active_rows[1]==3&&
      !e.active[1][0]&&e.active[1][1]&&e.active[1][2]&&e.active[1][3]&&
      e.eligible[0]==3&&!e.eligible[1]&&e.all.nodes==17&&e.all.edges==26&&e.all.mutations()==6&&e.all.inputs==8);}
}
void scientific(const char* path,const graph& source,bool six,bool positive,storage_backend backing,uint32_t workers,
                uint64_t start,size_t count,radius_spr_walk_options o,bool alias=false) {
  expectation expected{};REQUIRE(expected.initialize(source,six,start,count,o));literals(expected,six,positive,start,count,o);
  auto options=larch3_test::options(backing,workers);options.max_search_nodes=32;
  memory_budget main{64*cp::mib},scratch{16*cp::mib};error err{};
  {
    larch3::workspace w{main,options};larch3::merger_handle h{};REQUIRE(open_builder(w,path,h,err));
    larch3::object_handle prior_handle{},result{};larch3::resident_merger_prepared_publish_report pub{};
    REQUIRE(w.publish_merger_prepared("before",h,prior_handle,pub,err));
    const auto* prior=w.graph_view(prior_handle,err);REQUIRE(prior);fitch_test::frozen before{*prior};
    const auto held=w.reserved_bytes(),objects=w.object_count(),current=main.current();
    larch3::resident_merger_walk_checkpoints_report r{};r.operation=o;
    REQUIRE(w.walk_merger_checkpoints(h,1979,start,count,alias?r.operation:o,r,err));
    report_science(r,expected,o,start,count,workers);
    CHECK(w.object_count()==objects&&w.reserved_bytes()==held&&main.current()==current&&before.unchanged(*prior)&&
      r.reserved_bytes==held+options.output_bytes+options.controller_bytes+count*(options.working_bytes+options.output_bytes));
    // Fixed copied level storage belongs to the caller; ONE output LIMIT per
    // row is reused at every level, rather than max_steps output owners.
    CHECK(r.source_budget.limit_bytes==options.output_bytes&&r.controller.limit_bytes==options.controller_bytes);
    for(size_t i=0;i<count;++i)CHECK(r.assigned[i].limit_bytes==options.output_bytes&&r.working[i].limit_bytes==options.working_bytes);
    REQUIRE(w.publish_merger_prepared("after",h,result,pub,err));
    const auto* output=w.graph_view(result,err);REQUIRE(output);fitch_test::frozen survivor{*output};
    larch3::resident_merger_retire_report retired{};REQUIRE(w.retire_merger(h,retired,err));
    CHECK(!retired.released.current_bytes&&before.unchanged(*prior)&&survivor.unchanged(*output));
    // Dense scientific reads intentionally charge their own source-copy
    // histories, so the immutable exclusive-budget checks precede them.
    CHECK(expected.all.matches(*output)&&validate_semantics(*output,{.memory=&scratch},err));
    cp::union_model original{};wt::model original_model{};
    REQUIRE(original_model.initialize(source)&&original.add(original_model,six));CHECK(original.matches(*prior));
    w.clear();
  }
  CHECK(!main.current()&&!scratch.current());
}
void final_only_control(const char* path,const graph& source) {
  auto options=larch3_test::options(storage_backend::chain,1);memory_budget main{64*cp::mib};error err{};
  wt::model model{};REQUIRE(model.initialize(source));cp::union_model final_only{};
  REQUIRE(final_only.add(model,false)&&final_only.add(model,false));
  uint64_t rng=wt::keyed(2718,12),spent{};const radius_spr_walk_options o{2,8,3,2718};
  for(unsigned s=0;s<3;++s){cp::step p{};REQUIRE(cp::advance(model,rng,spent,o,p));}
  REQUIRE(final_only.add(model,false));CHECK(final_only.nodes==6&&final_only.edges==5&&!final_only.mutations());
  {
    larch3::workspace w{main,options};larch3::merger_handle h{};REQUIRE(open_builder(w,path,h,err));
    larch3::resident_merger_walk_report old{};
    REQUIRE(w.walk_merger(h,1979,2718,12,1,2,8,3,old,err));
    CHECK(old.completed&&old.baseline_added==1&&old.endpoint_added==1&&old.merge.graphs_added==3&&
      old.status.nodes==6&&old.status.edges==5&&old.phase.jobs[0].search.accepted_steps==3&&
      old.phase.jobs[0].search.final_rng_state==rng);
    larch3::object_handle output{};larch3::resident_merger_publish_report pub{};
    REQUIRE(w.publish_merger("final_only",h,output,pub,err));
    larch3::resident_merger_retire_report retired{};REQUIRE(w.retire_merger(h,retired,err));
    const auto* survivor=w.graph_view(output,err);REQUIRE(survivor);CHECK(final_only.matches(*survivor));w.clear();
  }
  CHECK(!main.current());
}
void run() {
  char directory[]="/tmp/larch3-checkpoints-XXXXXX";REQUIRE(mkdtemp(directory));
  char tiny_path[256]{},positive_path[256]{},six_path[256]{};
  snprintf(tiny_path,sizeof tiny_path,"%s/tiny.pb",directory);
  snprintf(positive_path,sizeof positive_path,"%s/positive.pb",directory);
  snprintf(six_path,sizeof six_path,"%s/six.pb",directory);
  memory_budget memory{32*cp::mib},writer{8*cp::mib};graph tiny{},positive{},six{};error err{};native_save_metrics saved{};
  REQUIRE(cp::tiny_source(tiny,{.memory=&memory},err)&&cp::tiny_source(positive,{.memory=&memory},err,true)&&
    budgeted_command_test::source(six,{.memory=&memory},err));
  REQUIRE(save_native(tiny,tiny_path,writer,err,saved)&&save_native(positive,positive_path,writer,err,saved)&&
    save_native(six,six_path,writer,err,saved));
  scientific(tiny_path,tiny,false,false,storage_backend::chain,1,12,1,{2,8,3,2718},true);
  scientific(positive_path,positive,false,true,storage_backend::cdra,4,12,1,{2,8,3,2718});
  scientific(tiny_path,tiny,false,false,storage_backend::cdra,4,12,1,{1,4,3,2718});
  scientific(six_path,six,true,false,storage_backend::chain,1,4,1,{3,64,3,2718,1,1});
  scientific(six_path,six,true,false,storage_backend::cdra,4,12,1,{3,64,3,2718,1,1});
  constexpr storage_backend backings[]{storage_backend::chain,storage_backend::cdra};
  for(auto backing:backings){
    const uint32_t workers=backing==storage_backend::chain?1:4;
    scientific(six_path,six,true,false,backing,workers,4,4,{3,64,3,2718,1,1});
    scientific(six_path,six,true,false,backing,workers,3,4,{3,64,3,2718,1,0});
  }
  final_only_control(tiny_path,tiny);
  CHECK(!unlink(tiny_path)&&!unlink(positive_path)&&!unlink(six_path)&&!rmdir(directory));
}
} // namespace
int main(){run();if(!failures)puts("every accepted checkpoint science, packed rows and source-free merge-back passed");return failures?1:0;}
