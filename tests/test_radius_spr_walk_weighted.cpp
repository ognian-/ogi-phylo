#include "merger_checkpoints_fixture.hpp"
#include <ogi_phylo/sampling_spr.hpp>
#include <ogi_phylo/working_fitch_batch.hpp>
#include <stdio.h>

using namespace ogi_phylo;
namespace wt=radius_walk_test;
namespace cp=checkpoint_test;
namespace {
int failures{};
void check(bool good,int line){if(!good){fprintf(stderr,"weighted radius walk assertion at %d\n",line);++failures;}}
#define CHECK(v) check(bool(v),__LINE__)
#define REQUIRE(v) do{if(!(v)){check(false,__LINE__);return;}}while(false)
constexpr double half_temperature=1.4426950408889634; // 1/log(2), not native exp output.
constexpr uint64_t golden=0x9e3779b97f4a7c15ULL;
constexpr radius_spr_walk_options old_options{3,64,3,2718};
static_assert(old_options.selection==radius_spr_walk_selection::random_uniform&&old_options.initial_temperature==1&&old_options.cooling_rate==0.9);
uint64_t mix(uint64_t n){n=(n^(n>>30))*0xbf58476d1ce4e5b9ULL;n=(n^(n>>27))*0x94d049bb133111ebULL;return n^(n>>31);}
load_options options(memory_budget& m,storage_backend backing,genome_mode mode){
  return {.memory=&m,.storage=backing,.genomes=mode,.workers=1,.max_nodes=160,.max_edges=640};
}
// Independent selection math. At T=1/log(2), costs0/1 have weights1/2.
// Rational CDF bounds deliberately enclose exp's answer broadly; test witnesses
// must lie well INSIDE a bucket, never on a libm-dependent rounding boundary.
struct choice {uint64_t ordinal{wt::none},index{wt::none},draws{};double margin{1};};
bool select(const wt::pair* pairs,uint64_t count,uint64_t baseline,uint64_t threshold,
            bool weighted,double temperature,uint64_t& rng,choice& out){
  uint64_t ids[wt::pair_capacity]{},costs[wt::pair_capacity]{},n{},minimum=wt::none;
  for(uint64_t i=0;i<count;++i)if(pairs[i].valid&&(pairs[i].score<=baseline||pairs[i].score-baseline<=threshold)){
    ids[n]=i;costs[n]=pairs[i].score>baseline?pairs[i].score-baseline:0;
    if(costs[n]<minimum)minimum=costs[n];++n;}
  if(!n)return true;
  if(weighted&&temperature<1e-10){uint64_t best{};
    for(uint64_t i=1;i<n;++i){const auto& a=pairs[ids[i]];const auto& b=pairs[ids[best]];
      if(a.score<b.score||(a.score==b.score&&(a.src<b.src||(a.src==b.src&&a.dst<b.dst))))best=i;}
    out.ordinal=best;out.index=ids[best];return true;}
  bool equal=true;for(uint64_t i=1;i<n;++i)equal&=costs[i]==costs[0];
  if(!weighted||equal){out.ordinal=wt::choose(rng,n,out.draws);out.index=ids[out.ordinal];return true;}
  if(temperature!=half_temperature)return false;
  double low[wt::pair_capacity]{},high[wt::pair_capacity]{},weights[wt::pair_capacity]{},sum{},sum_low{},sum_high{};
  for(uint64_t i=0;i<n;++i){const auto delta=costs[i]-minimum;if(delta>3)return false;
    low[i]=high[i]=weights[i]=1;
    for(uint64_t d=0;d<delta;++d){weights[i]*=0.5;low[i]*=0.499999;high[i]*=0.500001;}
    sum+=weights[i];sum_low+=low[i];sum_high+=high[i];}
  rng+=golden;out.draws=1;const auto bits=mix(rng)>>11;
  const double u=double(bits)*0x1p-53;double prefix{},prefix_low{},prefix_high{};
  for(uint64_t i=0;i<n;++i){const auto before_high=prefix_high/sum_low;
    prefix+=weights[i];prefix_low+=low[i];prefix_high+=high[i];
    if(u*sum<prefix){const auto after_low=prefix_low/sum_high;
      if(!(u>before_high+1e-5&&u<after_low-1e-5))return false;
      out.margin=u-before_high<after_low-u?u-before_high:after_low-u;
      out.ordinal=i;out.index=ids[i];return true;}}
  return false;
}
struct prediction {
  cp::step step[3]{};choice selected[3]{};uint64_t attempted{},completed{},accepted{},profitable{},neutral{},worsening{},spent{},rng{},draws{};
  uint64_t pairs{},scored{},invalid{},queries{},initial_score{},initial_ua{},score{},ua{},cooling_index{};
  double temperature{},used_temperature[3]{};uint64_t used_index[3]{};bool blocked{},no_eligible{},complete{};
};
bool predict(wt::model& m,uint64_t id,uint64_t cap,uint64_t bound,uint64_t threshold,uint64_t budget,bool weighted,
             double initial_temperature,double rate,prediction& out){
  out.rng=wt::keyed(2718,id);out.temperature=initial_temperature;
  for(uint64_t k=0;k<bound;++k){auto& p=out.step[k];auto& s=p.scan;int32_t assigned[wt::capacity][3]{};
    out.used_temperature[k]=weighted?out.temperature:0;out.used_index[k]=out.cooling_index;
    s.initial_nodes=m.slots;s.initial_edges=m.edge_slots;s.initial_rng=out.rng;
    if(!m.score(s.baseline,s.ua,assigned))return false;
    if(!k){out.initial_score=s.baseline;out.initial_ua=s.ua;}
    size_t count{};if(!m.enumerate(3,s.pairs,count))return false;s.complete=count<=cap;s.count=count<cap?count:cap;
    s.best_score=s.baseline;s.best_ua=s.ua;
    for(uint64_t i=0;i<s.count;++i){const auto& a=s.pairs[i];if(!a.valid){++s.invalid;continue;}
      if(m.slots+1>=wt::capacity||m.edge_slots+4>=4*wt::capacity)return false;
      const auto saved=m;m.apply(a.src,a.dst);const auto nodes=m.slots,edges=m.edge_slots;m=saved;m.slots=nodes;m.edge_slots=edges;
      ++s.scored;if(a.score<s.baseline)++s.improving;else if(a.score==s.baseline)++s.ties;else ++s.worse;
      if(a.score<=s.baseline||a.score-s.baseline<=threshold)++s.eligible;
      if(a.score<s.best_score||(s.best!=wt::none&&a.score==s.best_score&&
          (a.src<s.pairs[s.best].src||(a.src==s.pairs[s.best].src&&a.dst<s.pairs[s.best].dst)))){
        s.best=i;s.best_score=a.score;s.best_ua=a.ua;}}
    s.scan_nodes=m.slots;s.scan_edges=m.edge_slots;p.spent_before=p.spent_after=out.spent;
    if(s.complete){auto& selected=out.selected[k];if(!select(s.pairs,s.count,s.baseline,threshold,weighted,out.temperature,out.rng,selected))return false;
      s.ordinal=selected.ordinal;s.chosen=selected.index;s.draws=selected.draws;
      if(s.chosen==wt::none)out.no_eligible=true;
      else{const auto& a=s.pairs[s.chosen];p.delta=a.score>s.baseline?a.score-s.baseline:0;
        if(p.delta>budget-out.spent)p.blocked=out.blocked=true;
        else{if(m.slots+1>=wt::capacity||m.edge_slots+4>=4*wt::capacity)return false;
          s.move=m.apply(a.src,a.dst);s.committed=true;++out.accepted;out.spent+=p.delta;p.spent_after=out.spent;
          if(a.score<s.baseline)++out.profitable;else if(a.score==s.baseline)++out.neutral;else ++out.worsening;
          if(weighted){out.temperature*=rate;++out.cooling_index;}}}
      ++out.completed;}
    out.score=s.committed?s.pairs[s.chosen].score:s.baseline;out.ua=s.committed?s.pairs[s.chosen].ua:s.ua;
    p.score=out.score;p.ua=out.ua;s.final_rng=out.rng;s.final_nodes=m.slots;s.final_edges=m.edge_slots;
    ++out.attempted;out.draws+=s.draws;out.pairs+=s.count;out.scored+=s.scored;out.invalid+=s.invalid;out.queries+=1+s.scored;
    if(!s.complete)return true;if(out.blocked||out.no_eligible)break;}
  out.complete=true;return true;
}
bool live(const working_tree& actual,const wt::model& want){
  if(!actual.usable()||actual.trial_pending()||actual.node_slots()!=want.slots||actual.edge_slots()!=want.edge_slots||
      actual.live_node_count()!=want.count||actual.live_edge_count()+1!=want.count)return false;
  for(uint64_t n=0;n<want.slots;++n){const auto& a=actual.node_at(n);const auto& b=want.nodes[n];
    if(a.active!=b.active)return false;if(!a.active)continue;
    if(a.kind!=b.kind||a.child_count!=b.degree||(n!=want.root&&a.parent_edge!=b.incoming))return false;
    auto edge=a.first_child;for(uint64_t c=0;c<b.degree;++c){if(edge==spr_no_id||actual.edge_at(edge).child!=b.children[c])return false;edge=actual.edge_at(edge).next;}
    if(edge!=spr_no_id)return false;}
  for(uint64_t e=0;e<want.edge_slots;++e){const auto& a=actual.edge_at(e);const auto& b=want.edges[e];
    if(a.active!=b.active||(a.active&&(a.parent!=b.parent||a.child!=b.child||final_context_test::bits(a.weight)!=final_context_test::bits(b.weight))))return false;}
  return true;
}
radius_spr_walk_job job(working_tree& tree,memory_budget& score,radius_spr_candidate* candidates,
                        radius_spr_walk_step* steps,storage_backend backing,genome_mode mode,
                        uint64_t id,uint64_t bound,uint64_t threshold,uint64_t budget,
                        bool weighted,double temperature,double rate){
  radius_spr_walk_job out{.id=id,.working=&tree,.memory=&score,.options=options(score,backing,mode),
    .algorithm={2,8,1000000},.operation={3,64,bound,2718,threshold,budget},.candidates=candidates,.candidate_capacity=64,.steps=steps,.step_capacity=3};
  out.operation.selection=weighted?radius_spr_walk_selection::random_weighted:radius_spr_walk_selection::random_uniform;
  out.operation.initial_temperature=temperature;out.operation.cooling_rate=rate;return out;
}
void compare(const radius_spr_walk_job& j,const wt::model& final,const prediction& p,bool weighted,double initial){
  const auto& r=j.report;CHECK(r.attempted&&r.score_known&&!r.cancelled&&r.attempted_steps==p.attempted&&r.completed_steps==p.completed&&
    r.accepted_steps==p.accepted&&r.profitable_commits==p.profitable&&r.neutral_commits==p.neutral&&r.worsening_commits==p.worsening&&
    r.worsening_spent==p.spent&&r.trajectory_spent_after==p.spent&&r.worsening_budget_exhausted==p.blocked&&r.no_eligible==p.no_eligible&&
    r.step_limit_reached==(p.complete&&!p.blocked&&!p.no_eligible)&&r.initial_score==p.initial_score&&r.initial_ua_score==p.initial_ua&&
    r.score==p.score&&r.ua_score==p.ua&&r.pairs==p.pairs&&r.scored_pairs==p.scored&&r.invalid_pairs==p.invalid&&r.query_count==p.queries&&
    r.rng_draws==p.draws&&r.initial_rng_state==wt::keyed(2718,j.id)&&r.final_rng_state==p.rng&&live(*j.working,final)&&
    r.temperature_before==(weighted?initial:0)&&r.temperature_after==(weighted?p.temperature:0)&&
    !r.cooling_step_before&&r.cooling_step_after==p.cooling_index);
  CHECK(j.status==(p.complete?sampling_job_status::succeeded:sampling_job_status::failed));
  for(uint64_t k=0;k<p.attempted;++k){const auto& a=j.steps[k];const auto& b=p.step[k];const auto& s=b.scan;
    CHECK(a.attempted&&a.completed==s.complete&&a.selected==(s.chosen!=wt::none)&&a.committed==s.committed&&
      a.eligible==s.eligible&&a.chosen_index==s.chosen&&a.chosen_ordinal==s.ordinal&&a.rng_draws==s.draws&&
      a.initial_rng_state==s.initial_rng&&a.final_rng_state==s.final_rng&&a.budget_blocked==b.blocked&&a.worsening_delta==b.delta&&
      a.worsening_spent_before==b.spent_before&&a.worsening_spent_after==b.spent_after&&
      a.temperature==p.used_temperature[k]&&a.cooling_step==p.used_index[k]&&
      a.scan.complete==s.complete&&a.scan.baseline_score==s.baseline&&a.scan.baseline_ua_score==s.ua&&
      a.scan.pairs==s.count&&a.scan.scored_pairs==s.scored&&a.scan.invalid_pairs==s.invalid&&a.scan.query_count==1+s.scored&&
      a.scan.best_index==s.best&&a.scan.best_score==s.best_score&&a.scan.best_ua_score==s.best_ua);
    if(s.chosen!=wt::none){const auto& c=s.pairs[s.chosen];CHECK(a.src==c.src&&a.dst==c.dst&&a.lca==c.lca&&a.chosen_score==c.score&&a.chosen_ua_score==c.ua);}
    if(b.blocked)CHECK(!a.move.new_count&&!a.replay_ns&&!a.validation_ns);
  }
}
void selection_leaf(){
  // Synthetic SCORE records target the real compiled postscan leaf; they are
  // not graph/Fitch science. uint64 differences are exact before conversion.
  radius_spr_candidate c[3]{};for(uint64_t i=0;i<3;++i){c[i].attempted=c[i].valid=c[i].scored=true;c[i].src=2+i;c[i].dst=9-i;}
  const auto run=[&](uint64_t id,double t,uint64_t baseline,uint64_t expected,uint64_t draws){
    radius_spr_walk_job j{};j.id=id;j.status=sampling_job_status::running;j.candidates=c;j.candidate_capacity=3;
    j.operation.selection=radius_spr_walk_selection::random_weighted;j.operation.initial_temperature=t;
    j.operation.accept_threshold=__UINT64_MAX__;j.report.final_rng_state=wt::keyed(2718,id);
    radius_spr_walk_step s{};s.scan.complete=s.scan.baseline_scored=true;s.scan.pairs=s.eligible=3;s.scan.baseline_score=baseline;s.temperature=t;
    const auto initial=j.report.final_rng_state;CHECK(radius_spr_walk_detail::select(j,s)&&s.chosen_ordinal==expected&&s.rng_draws==draws&&
      j.report.final_rng_state==initial+draws*golden&&!s.selected&&!s.committed&&j.status==sampling_job_status::running);
  };
  c[0].score=__UINT64_MAX__-2;c[1].score=__UINT64_MAX__-1;c[2].score=__UINT64_MAX__;
  // ID4 U=.8139576 lies safely between 1/1.75 and 1.5/1.75.
  // Unnormalized all-huge exp would vanish; double-before-subtract would make
  // costs equal and choose old integer ordinal2, not the required ordinal1.
  run(4,half_temperature,0,1,1);
  c[0].score=1000000;c[1].score=1000001;c[2].score=1000002;
  run(4,1e-9,0,0,0); // Only normalized minimum remains positive: zero draws.
  c[0].score=c[2].score=1000000;c[1].score=2000000;
  run(12,1e-9,0,0,1); // Two supports: top53 U<.5; old integer %2 would pick2.
  run(4,1e-10,0,2,1);run(4,9e-11,0,0,0); // Exact strict cutoff, not <=.
  c[0].score=c[1].score=c[2].score=__UINT64_MAX__-1;
  uint64_t rng=wt::keyed(2718,4),draws{};const auto ordinal=wt::choose(rng,3,draws);CHECK(ordinal==2&&draws==1);
  run(4,1e-9,0,ordinal,draws); // Equal costs retain unbiased integer choice.
  c[0].score=8;c[1].score=c[2].score=6;c[1].src=9;c[2].src=2;
  run(12,0,10,2,0);run(12,half_temperature,10,0,1); // Greedy SCORE vs equal-cost positive-T uniform.
  radius_spr_walk_job single{};single.status=sampling_job_status::running;single.candidates=c;single.candidate_capacity=3;
  single.operation.selection=radius_spr_walk_selection::random_weighted;single.operation.accept_threshold=__UINT64_MAX__;
  single.report.final_rng_state=wt::keyed(2718,12);radius_spr_walk_step s{};s.scan.complete=s.scan.baseline_scored=true;
  s.scan.pairs=s.eligible=1;s.temperature=half_temperature;const auto before=single.report.final_rng_state;
  CHECK(radius_spr_walk_detail::select(single,s)&&!s.chosen_ordinal&&!s.rng_draws&&single.report.final_rng_state==before);
}
enum class source_kind{six,profitable,tiny};
bool source(graph& g,const load_options& o,error& e,source_kind kind){
  return kind==source_kind::six?budgeted_command_test::source(g,o,e):
    kind==source_kind::profitable?wt::ct::selected_tree(g,o,e):cp::tiny_source(g,o,e);
}
void science(storage_backend backing,genome_mode mode,source_kind kind,uint64_t id,uint64_t bound,
             uint64_t threshold,uint64_t budget,bool weighted,double temperature,double rate){
  memory_budget out_memory{32*wt::mib},scratch{16*wt::mib};graph out{};error e{};uint64_t final_score{},final_ua{};
  {
    memory_budget src_memory{32*wt::mib},work{32*wt::mib},score{16*wt::mib};graph src{};REQUIRE(source(src,options(src_memory,backing,mode),e,kind));
    wt::model final{};REQUIRE(final.initialize(src));prediction expected{};
    REQUIRE(predict(final,id,64,bound,threshold,budget,weighted,temperature,rate,expected));
    if(kind==source_kind::six&&temperature==half_temperature){const auto& s=expected.step[0].scan;const auto& c=s.pairs[s.chosen];
      CHECK(s.baseline==2&&s.ua==1&&s.count==44&&s.scored==42&&s.ties==18&&s.worse==24&&expected.selected[0].margin>1e-5);
      if(id==12)CHECK(s.chosen==16&&c.src==5&&c.dst==3&&c.score==2&&c.ua==1&&s.final_rng==5102300842184318010ULL);
      if(id==4)CHECK(s.chosen==34&&c.src==8&&c.dst==2&&c.score==3&&c.ua==2&&s.final_rng==370397369259879918ULL);
      if(id==9)CHECK(s.chosen==13&&c.src==4&&c.dst==9&&c.score==3&&c.ua==1&&s.final_rng==5333878299629433087ULL);
      if(id==9&&!rate&&bound==3)CHECK(expected.accepted==3&&expected.spent==1&&expected.draws==1&&expected.step[1].score==2&&
        expected.step[1].spent_after==1&&expected.cooling_index==3&&expected.temperature==0);
    }
    if(kind==source_kind::profitable&&weighted&&temperature<1e-10){const auto& s=expected.step[0].scan;
      CHECK(!s.draws&&s.pairs[s.chosen].score==2&&s.pairs[s.chosen].src==4&&s.pairs[s.chosen].dst==9);}
    working_tree tree{};REQUIRE(tree.initialize(src,options(work,backing,mode),e,{256}));
    const auto* first_node=&tree.node_at(0);const auto* first_edge=&tree.edge_at(0);fitch_test::frozen frozen{src};
    radius_spr_candidate candidates[64]{};radius_spr_walk_step steps[3]{};
    auto j=job(tree,score,candidates,steps,backing,mode,id,bound,threshold,budget,weighted,temperature,rate);
    if(!weighted&&!threshold&&!budget)j.operation={3,64,bound,2718}; // Actual old aggregate, not a rewritten weighted equivalent.
    CHECK(run_radius_spr_walk(j)==expected.complete);compare(j,final,expected,weighted,temperature);
    CHECK(!score.current()&&frozen.unchanged(src)&&first_node==&tree.node_at(0)&&first_edge==&tree.edge_at(0)&&
      tree.metrics.trial_committed==expected.accepted&&tree.metrics.trial_rolled_back==expected.scored);
    if(weighted&&threshold==0&&temperature>=1e-10){
      // Every eligible cost is0 even when SCORE differs. No best-score bias.
      wt::model plain{};REQUIRE(plain.initialize(src));prediction uniform{};
      REQUIRE(predict(plain,id,64,bound,threshold,budget,false,0,0,uniform));
      CHECK(expected.rng==uniform.rng&&expected.draws==uniform.draws&&expected.score==uniform.score&&expected.ua==uniform.ua&&
        expected.step[0].scan.chosen==uniform.step[0].scan.chosen&&final.slots==plain.slots&&final.edge_slots==plain.edge_slots);
    }
    graph projection{};working_fitch_job assign{.id=id,.input=&tree,.memory=&out_memory,.options=options(out_memory,backing,mode),
      .algorithm={2,8,1000000},.mode=working_fitch_mode::compact_snapshot,.projection=&projection,.output=&out};
    REQUIRE(run_working_fitch(assign));CHECK(assign.score==expected.score&&assign.ua_score==expected.ua&&wt::exact_output(src,final,out));
    final_score=expected.score;final_ua=expected.ua;
  }
  CHECK(out.finalized&&out.mutations.size()==final_score&&validate_semantics(out,options(scratch,backing,mode),e));
  uint64_t ua{};for(uint64_t i=0;i<out.edges.size();++i)if(out.edges[i].parent==out.root)ua+=out.edges[i].mutation_count;
  CHECK(ua==final_ua); // Fresh owned output now outlives every borrowed owner.
}
void joined(storage_backend backing,genome_mode mode,uint32_t workers,double rate,uint64_t id,uint64_t budget){
  memory_budget output_memory[2]{memory_budget{32*wt::mib},memory_budget{32*wt::mib}},scratch{16*wt::mib};graph output[2]{};error e{};uint64_t score{},ua{};
  {
    memory_budget src_memory{32*wt::mib},work[2]{memory_budget{32*wt::mib},memory_budget{32*wt::mib}},
      scoring[2]{memory_budget{16*wt::mib},memory_budget{16*wt::mib}},control{16*wt::mib};graph src{};
    REQUIRE(budgeted_command_test::source(src,options(src_memory,backing,mode),e));wt::model final{};REQUIRE(final.initialize(src));prediction p{};
    REQUIRE(predict(final,id,64,3,1,budget,true,half_temperature,rate,p));REQUIRE(p.complete&&p.accepted==3&&!p.blocked);
    working_tree full{},split{};REQUIRE(full.initialize(src,options(work[0],backing,mode),e,{256})&&split.initialize(src,options(work[1],backing,mode),e,{256}));
    radius_spr_candidate pairs[2][64]{};radius_spr_walk_step steps[2][3]{};
    auto whole=job(full,scoring[0],pairs[0],steps[0],backing,mode,id,3,1,budget,true,half_temperature,rate);
    auto part=job(split,scoring[1],pairs[1],steps[1],backing,mode,id,1,1,budget,true,half_temperature,rate);part.continuation.enabled=true;
    REQUIRE(run_radius_spr_walk(whole));compare(whole,final,p,true,half_temperature);
    sampling_executor executor{};REQUIRE(executor.initialize(1,{.memory=&control,.workers=workers,.aggregate_owned_bytes=uint64_t{1}<<30},e));
    sampling_spr_batch_metrics batch{};uint64_t total_pairs{},total_scored{},total_queries{},total_draws{},total_spent{};
    const auto* first=&split.node_at(0);fitch_test::frozen frozen{src};
    for(uint64_t k=0;k<3;++k){part.status=sampling_job_status::pending;REQUIRE(executor.run_radius_spr_walk(&part,1,batch,e));
      const auto& a=part.steps[0];const auto& b=whole.steps[k];const auto& progress=part.continuation;
      CHECK(batch.succeeded==1&&!batch.failed&&batch.workers_used==1&&part.report.accepted_steps==1&&
        a.chosen_index==b.chosen_index&&a.chosen_ordinal==b.chosen_ordinal&&a.src==b.src&&a.dst==b.dst&&a.lca==b.lca&&
        a.chosen_score==b.chosen_score&&a.chosen_ua_score==b.chosen_ua_score&&a.rng_draws==b.rng_draws&&
        a.initial_rng_state==b.initial_rng_state&&a.final_rng_state==b.final_rng_state&&a.temperature==b.temperature&&a.cooling_step==b.cooling_step&&
        a.worsening_spent_before==b.worsening_spent_before&&a.worsening_spent_after==b.worsening_spent_after&&
        part.report.cooling_step_before==k&&part.report.cooling_step_after==k+1&&
        progress.initialized&&progress.score_known&&progress.owner==&split&&progress.source==&src&&progress.id==id&&
        progress.selection==radius_spr_walk_selection::random_weighted&&progress.initial_temperature==half_temperature&&progress.cooling_rate==rate&&
        progress.cooling_step==k+1&&progress.rng_state==b.final_rng_state&&progress.worsening_spent==b.worsening_spent_after&&
        progress.score==b.chosen_score&&progress.ua_score==b.chosen_ua_score&&first==&split.node_at(0)&&!scoring[1].current()&&frozen.unchanged(src));
      total_pairs+=part.report.pairs;total_scored+=part.report.scored_pairs;total_queries+=part.report.query_count;
      total_draws+=part.report.rng_draws;total_spent+=part.report.worsening_spent;
    }
    const auto& r=whole.report;CHECK(total_pairs==r.pairs&&total_scored==r.scored_pairs&&total_queries==r.query_count&&total_draws==r.rng_draws&&
      total_spent==r.worsening_spent&&part.report.score==r.score&&part.report.ua_score==r.ua_score&&
      part.continuation.rng_state==r.final_rng_state&&part.continuation.temperature==r.temperature_after&&
      part.continuation.cooling_step==r.cooling_step_after&&live(split,final));
    // A real later incomplete scan preserves the known accepted endpoint and
    // does not draw, cool, refund spending or commit another private move.
    const auto progress=part.continuation;part.status=sampling_job_status::pending;part.operation.pair_cap=1;
    CHECK(!executor.run_radius_spr_walk(&part,1,batch,e)&&batch.failed==1&&part.report.score_known&&
      part.report.score==progress.score&&part.report.ua_score==progress.ua_score&&!part.report.rng_draws&&!part.report.accepted_steps&&
      part.continuation.rng_state==progress.rng_state&&part.continuation.worsening_spent==progress.worsening_spent&&
      part.continuation.temperature==progress.temperature&&part.continuation.cooling_step==progress.cooling_step&&!split.trial_pending());
    score=r.score;ua=r.ua_score;
    for(unsigned i=0;i<2;++i){graph projection{};working_fitch_job assigned{.id=id,.input=i?&split:&full,.memory=&output_memory[i],
      .options=options(output_memory[i],backing,mode),.algorithm={2,8,1000000},.mode=working_fitch_mode::compact_snapshot,.projection=&projection,.output=&output[i]};
      REQUIRE(run_working_fitch(assigned));CHECK(assigned.score==score&&assigned.ua_score==ua&&wt::exact_output(src,final,output[i]));}
  }
  for(auto& g:output)CHECK(g.mutations.size()==score&&validate_semantics(g,options(scratch,backing,mode),e));
}
} // namespace
int main(){
  selection_leaf();
  constexpr storage_backend backings[]{storage_backend::chain,storage_backend::cdra};
  for(auto backing:backings){const auto mode=backing==storage_backend::chain?genome_mode::shared:genome_mode::copied;
    science(backing,mode,source_kind::six,12,1,1,1,true,half_temperature,1);
    science(backing,mode,source_kind::six,4,1,1,0,true,half_temperature,1); // Chosen paid record blocked AFTER the draw.
    science(backing,mode,source_kind::six,9,3,1,1,true,half_temperature,0); // Paid, greedy improvement, no refund.
    science(backing,mode,source_kind::profitable,12,1,0,0,true,0,1);
    science(backing,mode,source_kind::profitable,12,1,0,0,true,9e-11,1);
    science(backing,mode,source_kind::profitable,12,1,0,0,true,1e-10,1);
    science(backing,mode,source_kind::profitable,12,1,0,0,true,half_temperature,1);
    science(backing,mode,source_kind::profitable,12,1,0,0,false,0,0);
    science(backing,mode,source_kind::six,12,1,1,1,false,0,0); // Explicit uniform is NOT inferred from T=0.
    science(backing,mode,source_kind::tiny,12,3,0,0,true,half_temperature,1);
    joined(backing,mode,backing==storage_backend::chain?1:4,0,9,1);
    joined(backing,mode,backing==storage_backend::chain?1:4,1,12,__UINT64_MAX__);
  }
  if(!failures)puts("weighted walk independent CDF, exact uniform/greedy and cooled joined science passed");
  return failures?1:0;
}
