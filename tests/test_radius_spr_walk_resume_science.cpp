#include "radius_spr_walk_fixture.hpp"
#include "budgeted_command_fixture.hpp"
#include <ogi_phylo/radius_spr_walk.hpp>
#include <ogi_phylo/working_fitch_batch.hpp>
#include <stdio.h>

using namespace ogi_phylo;
namespace wt=radius_walk_test;
namespace bt=budgeted_command_test;
namespace {
int failures{};
void check(bool good,int line) {
  if(!good){fprintf(stderr,"walk continuation science assertion at %d\n",line);++failures;}
}
#define CHECK(v) check(bool(v),__LINE__)
#define REQUIRE(v) do{if(!(v)){check(false,__LINE__);return;}}while(false)
load_options options(memory_budget& memory,storage_backend backing,genome_mode mode,
                     const graph* boundary=nullptr) {
  load_options out{.memory=&memory,.storage=backing,.genomes=mode,.workers=1,.max_nodes=160,.max_edges=640};
  if(boundary)out.root_boundary={&boundary->genome_storage,boundary->nodes[boundary->root].genome};
  return out;
}
radius_spr_walk_job make_job(working_tree& tree,memory_budget& score,radius_spr_candidate* pairs,
                            radius_spr_walk_step* steps,storage_backend backing,genome_mode mode,
                            uint64_t id,radius_spr_walk_options operation) {
  return {.id=id,.working=&tree,.memory=&score,.options=options(score,backing,mode),
    .algorithm={2,8,1000000},.operation=operation,.candidates=pairs,.candidate_capacity=96,
    .steps=steps,.step_capacity=3};
}
struct predicted_step {
  wt::step scan{};
  uint64_t spent_before{},spent_after{},delta{},score{},ua{};
  bool blocked{};
};
// One independent mathematical step with EXTERNAL carried RNG/spend. The old
// pure ordered topology and four-state solver supply no production decisions.
bool advance(wt::model& m,uint64_t& rng,uint64_t& spent,const radius_spr_walk_options& o,
             predicted_step& out) {
  out={};auto& x=out.scan;x.initial_rng=rng;x.initial_nodes=m.slots;x.initial_edges=m.edge_slots;
  int32_t assigned[wt::capacity][3]{};
  if(!m.score(x.baseline,x.ua,assigned))return false;
  x.best_score=x.baseline;x.best_ua=x.ua;size_t count{};
  if(!m.enumerate(o.radius,x.pairs,count)||count>o.pair_cap)return false;
  x.count=count;x.complete=true;uint64_t eligible[wt::pair_capacity]{};
  for(uint64_t c=0;c<count;++c){const auto& p=x.pairs[c];
    if(!p.valid){++x.invalid;continue;}
    const auto before=m;m.apply(p.src,p.dst);const auto nodes=m.slots,edges=m.edge_slots;
    m=before;m.slots=nodes;m.edge_slots=edges;++x.scored;
    if(p.score<x.baseline)++x.improving;else if(p.score==x.baseline)++x.ties;else ++x.worse;
    if(p.score<=x.baseline||p.score-x.baseline<=o.accept_threshold)eligible[x.eligible++]=c;
    if(p.score<x.best_score||(x.best!=wt::none&&p.score==x.best_score&&
       (p.src<x.pairs[x.best].src||(p.src==x.pairs[x.best].src&&p.dst<x.pairs[x.best].dst)))){
      x.best=c;x.best_score=p.score;x.best_ua=p.ua;
    }
  }
  x.scan_nodes=m.slots;x.scan_edges=m.edge_slots;out.spent_before=out.spent_after=spent;
  out.score=x.baseline;out.ua=x.ua;
  if(x.eligible){x.ordinal=wt::choose(rng,x.eligible,x.draws);x.chosen=eligible[x.ordinal];const auto& p=x.pairs[x.chosen];
    out.delta=p.score>x.baseline?p.score-x.baseline:0;
    if(out.delta>o.worsening_budget-spent)out.blocked=true;
    else{x.move=m.apply(p.src,p.dst);x.committed=true;spent+=out.delta;out.spent_after=spent;out.score=p.score;out.ua=p.ua;}
  }
  x.final_rng=rng;x.final_nodes=m.slots;x.final_edges=m.edge_slots;return true;
}
bool live(const working_tree& tree,const wt::model& m) {
  if(!tree.usable()||tree.trial_pending()||tree.root()!=m.root||tree.live_node_count()!=m.count||
     tree.live_edge_count()+1!=m.count||tree.node_slots()!=m.slots||tree.edge_slots()!=m.edge_slots)return false;
  for(uint64_t n=0;n<m.slots;++n){const auto& a=tree.node_at(n);const auto& b=m.nodes[n];
    if(a.active!=b.active)return false;if(!a.active)continue;
    if(a.kind!=b.kind||a.child_count!=b.degree||(n!=m.root&&a.parent_edge!=b.incoming))return false;
    auto edge=a.first_child;
    for(uint64_t c=0;c<b.degree;++c){if(edge==spr_no_id||tree.edge_at(edge).child!=b.children[c])return false;edge=tree.edge_at(edge).next;}
    if(edge!=spr_no_id)return false;
    for(unsigned site=0;site<3;++site){int32_t actual{};auto cursor=tree.source()->genome_storage.begin(a.genome);genome_entry e{};
      while(tree.source()->genome_storage.next(cursor,e))if(e.position==int32_t(site+1))actual=e.base;
      if(actual!=b.bases[site])return false;}
  }
  for(uint64_t e=0;e<m.edge_slots;++e){const auto& a=tree.edge_at(e);const auto& b=m.edges[e];
    if(a.active!=b.active||(a.active&&(a.parent!=b.parent||a.child!=b.child||final_context_test::bits(a.weight)!=final_context_test::bits(b.weight))))return false;}
  return true;
}
void compare_step(const radius_spr_walk_step& a,const predicted_step& p) {
  const auto& x=p.scan;const auto& s=a.scan;
  CHECK(a.attempted&&a.completed&&a.selected==(x.chosen!=wt::none)&&a.committed==x.committed&&!a.cancelled&&
    a.eligible==x.eligible&&a.chosen_index==x.chosen&&a.chosen_ordinal==x.ordinal&&a.initial_rng_state==x.initial_rng&&
    a.final_rng_state==x.final_rng&&a.rng_draws==x.draws&&a.budget_blocked==p.blocked&&a.worsening_delta==p.delta&&
    a.worsening_spent_before==p.spent_before&&a.worsening_spent_after==p.spent_after&&a.problem==errc::none);
  CHECK(s.attempted&&s.baseline_scored&&s.complete&&!s.incomplete&&!s.selected&&!s.committed&&
    s.baseline_score==x.baseline&&s.baseline_ua_score==x.ua&&s.pairs==x.count&&s.invalid_pairs==x.invalid&&
    s.scored_pairs==x.scored&&s.query_count==1+x.scored&&s.improving==x.improving&&s.ties==x.ties&&s.worse==x.worse&&
    s.best_index==x.best&&s.best_score==x.best_score&&s.best_ua_score==x.best_ua&&
    s.initial_node_slots==x.initial_nodes&&s.initial_edge_slots==x.initial_edges&&s.node_slots==x.scan_nodes&&s.edge_slots==x.scan_edges);
  if(x.chosen!=wt::none){const auto& c=x.pairs[x.chosen];
    CHECK(a.src==c.src&&a.dst==c.dst&&a.lca==c.lca&&a.chosen_score==c.score&&a.chosen_ua_score==c.ua);}
  if(x.committed)CHECK(a.move.new_parent==x.move.new_parent&&a.move.suppressed==x.move.suppressed);
  if(p.blocked)CHECK(!a.replay_ns&&!a.validation_ns&&!a.move.new_count);
}
struct sums {
  uint64_t pairs{},invalid{},scored{},queries{},improving{},ties{},worse{},draws{},accepted{},profitable{},neutral{},worsening{},spent{};
  uint64_t allocations{},copies{};
  void add(const radius_spr_walk_report& r){pairs+=r.pairs;invalid+=r.invalid_pairs;scored+=r.scored_pairs;queries+=r.query_count;
    improving+=r.improving;ties+=r.ties;worse+=r.worse;draws+=r.rng_draws;accepted+=r.accepted_steps;profitable+=r.profitable_commits;
    neutral+=r.neutral_commits;worsening+=r.worsening_commits;spent+=r.worsening_spent;allocations+=r.allocation_delta;copies+=r.copy_delta;}
};
void compare_sum(const sums& s,const radius_spr_walk_report& full) {
  CHECK(s.pairs==full.pairs&&s.invalid==full.invalid_pairs&&s.scored==full.scored_pairs&&s.queries==full.query_count&&
    s.improving==full.improving&&s.ties==full.ties&&s.worse==full.worse&&s.draws==full.rng_draws&&
    s.accepted==full.accepted_steps&&s.profitable==full.profitable_commits&&s.neutral==full.neutral_commits&&
    s.worsening==full.worsening_commits&&s.spent==full.worsening_spent);
}
void check_progress(const radius_spr_walk_job& job,const graph& source,uint64_t rng,uint64_t spent,uint64_t score,uint64_t ua) {
  const auto& p=job.continuation;
  CHECK(p.enabled&&p.initialized&&p.score_known&&p.owner==job.working&&p.source==&source&&p.id==job.id&&
    p.move_seed==job.operation.move_seed&&p.worsening_budget==job.operation.worsening_budget&&p.rng_state==rng&&
    p.worsening_spent==spent&&p.score==score&&p.ua_score==ua);
}
void compare_segment(const radius_spr_walk_job& job,const predicted_step& p,const wt::model& m) {
  const auto& r=job.report;const auto& x=p.scan;
  CHECK(job.status==sampling_job_status::succeeded&&r.attempted&&r.score_known&&!r.cancelled&&
    r.attempted_steps==1&&r.completed_steps==1&&r.accepted_steps==uint64_t(x.committed)&&
    r.initial_score==x.baseline&&r.initial_ua_score==x.ua&&r.score==p.score&&r.ua_score==p.ua&&
    r.trajectory_spent_before==p.spent_before&&r.trajectory_spent_after==p.spent_after&&
    r.worsening_spent==p.spent_after-p.spent_before&&r.worsening_commits==uint64_t(x.committed&&p.delta)&&
    r.worsening_budget_exhausted==p.blocked&&r.blocked_worsening==(p.blocked?p.delta:0)&&
    r.step_limit_reached==x.committed&&r.no_eligible==!x.eligible&&r.initial_rng_state==x.initial_rng&&
    r.final_rng_state==x.final_rng&&r.rng_draws==x.draws&&r.query_count==1+x.scored&&live(*job.working,m));
  compare_step(job.steps[0],p);compare_step(r.last,p);
}
bool assigned(working_tree& tree,graph& out,memory_budget& memory,storage_backend backing,genome_mode mode,
              uint64_t id,uint64_t score,uint64_t ua) {
  graph projection{};working_fitch_job job{.id=id,.input=&tree,.memory=&memory,.options=options(memory,backing,mode),
    .algorithm={2,8,1000000},.mode=working_fitch_mode::compact_snapshot,.projection=&projection,.output=&out};
  return run_working_fitch(job)&&job.score==score&&job.ua_score==ua;
}
// SAME split owner/source/job/journals survive every joined segment. The full
// owner is a separate control, with independently planned initial capacity.
void scientific(bool six,bool positive,uint64_t id,storage_backend backing,genome_mode mode,bool vary=false) {
  memory_budget full_output_memory{32*wt::mib},split_output_memory{32*wt::mib},scratch{16*wt::mib};
  graph full_output{},split_output{};error err{};uint64_t final_score{},final_ua{};
  {
    memory_budget source_memory{32*wt::mib},full_work{32*wt::mib},split_work{32*wt::mib},full_score{16*wt::mib},split_score{16*wt::mib};graph source{};
    REQUIRE(six?bt::source(source,options(source_memory,backing,mode),err):
      radius_test::fixture(source,options(source_memory,backing,mode),err,1,positive));
    wt::model model{};REQUIRE(model.initialize(source));predicted_step predicted[3]{};
    const radius_spr_walk_options operation{six?3u:2u,six?64u:8u,3,2718,six?1u:0u,six?1u:0u};
    uint64_t rng=wt::keyed(2718,id),spent{};
    for(auto& step:predicted)REQUIRE(advance(model,rng,spent,operation,step));
    if(!six){constexpr uint64_t indexes[]{3,1,5},src[]{3,3,5},dst[]{5,4,4};
      for(unsigned i=0;i<3;++i){const auto& x=predicted[i].scan;
        CHECK(x.count==8&&x.scored==4&&x.invalid==4&&x.chosen==indexes[i]&&x.pairs[x.chosen].src==src[i]&&
          x.pairs[x.chosen].dst==dst[i]&&predicted[i].score==uint64_t(positive)&&predicted[i].ua==uint64_t(positive));}
      CHECK(model.slots==21&&model.edge_slots==65&&rng==9456986407121163364ULL&&!spent);
    }else if(id==4)CHECK(predicted[0].score==2&&predicted[1].score==3&&predicted[2].score==2&&
      predicted[0].spent_after==0&&predicted[1].spent_after==1&&predicted[2].spent_after==1&&
      model.slots==129&&model.edge_slots==435&&rng==4725082934196725272ULL);
    else CHECK(id==12&&predicted[2].blocked&&predicted[0].spent_after==1&&predicted[1].spent_after==1&&
      predicted[2].spent_after==1&&model.slots==134&&model.edge_slots==430&&rng==9456986407121163364ULL);
    {
      working_tree full{},split{};REQUIRE(full.initialize(source,options(full_work,backing,mode,&source),err,{256})&&
        split.initialize(source,options(split_work,backing,mode,&source),err,{256}));
      fitch_test::frozen frozen{source};
      radius_spr_candidate full_pairs[96]{},split_pairs[96]{};radius_spr_walk_step full_steps[3]{},split_steps[3]{};
      auto whole=make_job(full,full_score,full_pairs,full_steps,backing,mode,id,operation);
      auto part=make_job(split,split_score,split_pairs,split_steps,backing,mode,id,operation);part.operation.max_steps=1;
      part.continuation.enabled=true;REQUIRE(run_radius_spr_walk(whole));
      CHECK(!whole.continuation.enabled&&!whole.continuation.initialized&&live(full,model));
      for(unsigned i=0;i<3;++i)compare_step(whole.steps[i],predicted[i]);
      wt::model prefix{};REQUIRE(prefix.initialize(source));uint64_t state=wt::keyed(2718,id),paid{};sums total{};
      const auto allocations=split_work.allocation_count()+split_score.allocation_count(),
        copies=split_work.tracked_copy_bytes()+split_score.tracked_copy_bytes();
      const auto* first_node=&split.node_at(0);const auto* first_edge=&split.edge_at(0);
      for(unsigned i=0;i<3;++i){part.status=sampling_job_status::pending;
        if(vary){part.operation.radius=i==1?3:2;part.operation.pair_cap=i==1?16:8;part.operation.accept_threshold=i==1?1:0;}
        predicted_step expected{};REQUIRE(advance(prefix,state,paid,part.operation,expected));
        REQUIRE(run_radius_spr_walk(part));compare_segment(part,expected,prefix);check_progress(part,source,state,paid,expected.score,expected.ua);
        CHECK(first_node==&split.node_at(0)&&first_edge==&split.edge_at(0)&&!split_score.current()&&frozen.unchanged(source));
        total.add(part.report);
      }
      compare_sum(total,whole.report);
      // Telescope this actual split working+score pair; do not equate separately
      // preplanned owners' allocations, peaks, RSS or phase timings.
      CHECK(total.allocations==split_work.allocation_count()+split_score.allocation_count()-allocations&&
        total.copies==split_work.tracked_copy_bytes()+split_score.tracked_copy_bytes()-copies&&
        whole.report.final_rng_state==state&&whole.report.trajectory_spent_before==0&&whole.report.trajectory_spent_after==paid&&
        whole.report.score==part.report.score&&whole.report.ua_score==part.report.ua_score&&frozen.unchanged(source));
      final_score=part.report.score;final_ua=part.report.ua_score;
      REQUIRE(assigned(full,full_output,full_output_memory,backing,mode,id,final_score,final_ua)&&
        assigned(split,split_output,split_output_memory,backing,mode,id,final_score,final_ua));
      CHECK(frozen.unchanged(source)&&wt::exact_output(source,model,full_output)&&wt::exact_output(source,prefix,split_output));
    }
    CHECK(!full_work.current()&&!split_work.current()&&!full_score.current()&&!split_score.current());
  }
  // Both outputs now outlive source, working owners, jobs and progress values.
  const auto full_options=options(scratch,backing,mode,positive?&full_output:nullptr);
  const auto split_options=options(scratch,backing,mode,positive?&split_output:nullptr);
  CHECK(full_output.mutations.size()==final_score&&split_output.mutations.size()==final_score&&
    validate_semantics(full_output,full_options,err)&&validate_semantics(split_output,split_options,err));
  if(positive){CHECK(full_output.nodes[full_output.root].genome.count==1&&split_output.nodes[split_output.root].genome.count==1&&
      fitch_test::base(full_output,full_output.root,1)==1&&fitch_test::base(split_output,split_output.root,1)==1);}
  uint64_t ua{};for(uint64_t e=0;e<split_output.edges.size();++e)if(split_output.edges[e].parent==split_output.root)ua+=split_output.edges[e].mutation_count;
  CHECK(ua==final_ua);
}
void disabled_rekeys() {
  memory_budget source_memory{32*wt::mib},work{32*wt::mib},score{16*wt::mib};graph source{};error err{};
  REQUIRE(radius_test::fixture(source,options(source_memory,storage_backend::chain,genome_mode::shared),err,1));
  wt::model m{};REQUIRE(m.initialize(source));working_tree tree{};
  REQUIRE(tree.initialize(source,options(work,storage_backend::chain,genome_mode::shared),err,{64}));
  radius_spr_candidate pairs[96]{};radius_spr_walk_step steps[3]{};
  auto job=make_job(tree,score,pairs,steps,storage_backend::chain,genome_mode::shared,12,{2,8,1,2718});
  uint64_t first_index{};
  for(unsigned i=0;i<2;++i){job.status=sampling_job_status::pending;uint64_t rng=wt::keyed(2718,12),spent{};predicted_step expected{};
    REQUIRE(advance(m,rng,spent,job.operation,expected)&&run_radius_spr_walk(job));compare_segment(job,expected,m);
    CHECK(!job.continuation.enabled&&!job.continuation.initialized&&job.report.initial_rng_state==12148330096570671141ULL);
    if(!i)first_index=job.report.last.chosen_index;else CHECK(first_index==3&&job.report.last.chosen_index!=1);
  }
}
// The existing executor joins four logical trajectories per segment. Persist
// each exact job/owner/source but reuse bounded journals only AFTER each join.
void batch(storage_backend backing,uint32_t workers) {
  memory_budget source_memory{32*wt::mib},controller{16*wt::mib};graph source{};error err{};
  REQUIRE(bt::source(source,options(source_memory,backing,genome_mode::shared),err));
  memory_budget full_work[4]{memory_budget{32*wt::mib},memory_budget{32*wt::mib},memory_budget{32*wt::mib},memory_budget{32*wt::mib}},
    split_work[4]{memory_budget{32*wt::mib},memory_budget{32*wt::mib},memory_budget{32*wt::mib},memory_budget{32*wt::mib}},
    full_score[4]{memory_budget{16*wt::mib},memory_budget{16*wt::mib},memory_budget{16*wt::mib},memory_budget{16*wt::mib}},
    split_score[4]{memory_budget{16*wt::mib},memory_budget{16*wt::mib},memory_budget{16*wt::mib},memory_budget{16*wt::mib}};
  working_tree full[4]{},split[4]{};radius_spr_candidate full_pairs[4][96]{},split_pairs[4][96]{};
  radius_spr_walk_step full_steps[4][3]{},split_steps[4][3]{};radius_spr_walk_job one[4]{},parts[4]{};
  constexpr uint64_t ids[]{4,12,5,7};wt::model models[4]{};uint64_t states[4]{},spent[4]{};sums totals[4]{};
  const radius_spr_walk_options operation{3,64,3,2718,1,1};
  for(unsigned i=0;i<4;++i){REQUIRE(full[i].initialize(source,options(full_work[i],backing,genome_mode::shared),err,{256})&&
      split[i].initialize(source,options(split_work[i],backing,genome_mode::shared),err,{256})&&models[i].initialize(source));
    one[i]=make_job(full[i],full_score[i],full_pairs[i],full_steps[i],backing,genome_mode::shared,ids[i],operation);
    parts[i]=make_job(split[i],split_score[i],split_pairs[i],split_steps[i],backing,genome_mode::shared,ids[i],operation);
    parts[i].operation.max_steps=1;parts[i].continuation.enabled=true;states[i]=wt::keyed(2718,ids[i]);}
  fitch_test::frozen frozen{source};sampling_spr_batch_metrics metrics{};
  {
    sampling_executor executor{};REQUIRE(executor.initialize(4,{.memory=&controller,.workers=workers,.aggregate_owned_bytes=uint64_t{1}<<30},err));
    REQUIRE(executor.run_radius_spr_walk(one,4,metrics,err));CHECK(metrics.succeeded==4&&metrics.workers_used==workers);
    for(unsigned segment=0;segment<3;++segment){predicted_step expected[4]{};
      for(unsigned i=0;i<4;++i){parts[i].status=sampling_job_status::pending;REQUIRE(advance(models[i],states[i],spent[i],parts[i].operation,expected[i]));}
      REQUIRE(executor.run_radius_spr_walk(parts,4,metrics,err));
      CHECK(metrics.submitted==4&&metrics.succeeded==4&&!metrics.failed&&!metrics.cancelled&&metrics.workers_used==workers&&frozen.unchanged(source));
      for(unsigned i=0;i<4;++i){compare_segment(parts[i],expected[i],models[i]);check_progress(parts[i],source,states[i],spent[i],expected[i].score,expected[i].ua);
        compare_step(one[i].steps[segment],expected[i]);totals[i].add(parts[i].report);CHECK(!split_score[i].current());}
    }
    for(unsigned i=0;i<4;++i){compare_sum(totals[i],one[i].report);CHECK(live(full[i],models[i])&&live(split[i],models[i])&&
      one[i].report.final_rng_state==states[i]&&one[i].report.trajectory_spent_after==spent[i]&&!full_score[i].current());}
  }
  CHECK(!controller.current()&&frozen.unchanged(source));
}
} // namespace

int main() {
  scientific(false,false,12,storage_backend::chain,genome_mode::shared);
  scientific(false,true,12,storage_backend::cdra,genome_mode::copied);
  scientific(false,false,12,storage_backend::cdra,genome_mode::shared,true);
  scientific(true,false,4,storage_backend::chain,genome_mode::shared);
  scientific(true,false,4,storage_backend::cdra,genome_mode::copied);
  scientific(true,false,12,storage_backend::chain,genome_mode::shared);
  disabled_rekeys();batch(storage_backend::chain,1);batch(storage_backend::cdra,4);
  if(!failures)puts("joined walk continuation science, cumulative budgets and independent endpoints passed");
  return failures?1:0;
}
