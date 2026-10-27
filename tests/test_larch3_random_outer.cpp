#include "automatic_repeated_drift_fixture.hpp"
#include "larch3_science_fixture.hpp"
#include <ogi_phylo/save_native.hpp>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
using namespace ogi_phylo;
namespace rt=repeated_drift_test;namespace rf=weighted_refresh_test;namespace wt=radius_walk_test;
namespace cp=checkpoint_test;namespace ac=all_collect_test;namespace fc=final_context_test;
namespace {
constexpr uint64_t mib=uint64_t{1}<<20,none=__UINT64_MAX__;int failures{};
void check(bool v,int line){if(!v){fprintf(stderr,"random outer science assertion at %d\n",line);++failures;}}
#define CHECK(v) check(bool(v),__LINE__)
#define REQUIRE(v) do{if(!(v)){check(false,__LINE__);return;}}while(false)
// Separate SplitMix/xorshift arithmetic, initial-node inventory and parent-tree
// validity. No production random/scored-SPR/sampling/merging builds the oracle.
uint64_t keyed(uint64_t seed,uint64_t id){uint64_t x=seed+0x9e3779b97f4a7c15ULL*(id+1);
  x=(x^(x>>30))*0xbf58476d1ce4e5b9ULL;x=(x^(x>>27))*0x94d049bb133111ebULL;return x^(x>>31);}
uint64_t first_sample(uint64_t seed,uint64_t id){return larch3_test::avalanche((seed^larch3_test::avalanche(id+0x9e3779b97f4a7c15ULL))+0x9e3779b97f4a7c15ULL);}
uint64_t draw(uint64_t& state,uint64_t bound,uint64_t& draws){const uint64_t threshold=(uint64_t{0}-bound)%bound;
  for(;;){if(!state)state=0x9e3779b97f4a7c15ULL;state^=state>>12;state^=state<<25;state^=state>>27;++draws;
    const uint64_t value=state*2685821657736338717ULL;if(value>=threshold)return value%bound;}}
uint64_t arc_cost(const cp::union_model& p,const cp::arc& a,bool ua_free){uint64_t result{};
  if(ua_free&&p.roles[a.parent].kind==node_kind::ua)return 0;
  for(unsigned s=0;s<3;++s)result+=p.roles[a.parent].bases[s]!=p.roles[a.child].bases[s];return result;}
// These preparations have exactly ONE physical minimum. Recover its named
// BFS tree from explicit stored genomes/child partitions and record costs.
bool minimum_tree(const cp::union_model& p,bool ua_free,rf::named_tree& out,uint64_t& minimum,uint64_t& worlds){
  uint64_t costs[64]{},counts[64]{},root=none;bool ready[64]{};
  for(uint64_t n=0;n<p.nodes;++n)if(p.roles[n].kind==node_kind::ua){if(root!=none)return false;root=n;}
  if(root==none)return false;
  for(uint64_t pass=0;pass<p.nodes;++pass)for(uint64_t n=0;n<p.nodes;++n)if(!ready[n]){const auto& role=p.roles[n];
    bool complete=true;uint64_t total{},product=1;
    for(uint64_t c=0;c<role.degree;++c){uint64_t best=none,ties{};
      for(uint64_t e=0;e<p.edges;++e){const auto& a=p.arcs[e];if(a.parent!=n||p.roles[a.child].leaves!=role.parts[c])continue;
        if(!ready[a.child]){complete=false;continue;}const auto cost=costs[a.child]+arc_cost(p,a,ua_free);
        if(cost<best){best=cost;ties=counts[a.child];}else if(cost==best)ties+=counts[a.child];}
      if(best==none)complete=false;else{total+=best;product*=ties;}}
    if(complete){ready[n]=true;costs[n]=total;counts[n]=product;}}
  if(!ready[root])return false;minimum=costs[root];worlds=counts[root];if(worlds!=1)return false;
  out={};auto& m=out.tree;uint64_t order[64]{root},size=1;
  for(uint64_t at=0;at<size;++at){const auto role=order[at];const auto& r=p.roles[role];auto& n=m.nodes[at];
    n.active=true;n.kind=r.kind;out.names[at]=r.name;m.active[at]=at;for(unsigned s=0;s<3;++s)n.bases[s]=r.bases[s];
    for(uint64_t c=0;c<r.degree;++c){uint64_t chosen=none,best=none;
      for(uint64_t e=0;e<p.edges;++e){const auto& a=p.arcs[e];if(a.parent!=role||p.roles[a.child].leaves!=r.parts[c])continue;
        const auto cost=costs[a.child]+arc_cost(p,a,ua_free);if(cost<best){best=cost;chosen=e;}}
      if(chosen==none||size==64)return false;const auto& a=p.arcs[chosen];const auto child=size++,edge=child-1;
      order[child]=a.child;n.children[n.degree++]=child;m.nodes[child].parent=at;m.nodes[child].incoming=edge;m.edges[edge]={at,child,a.weight,true};}}
  m.slots=m.count=m.source_nodes=size;m.edge_slots=size-1;return true;}
fc::model small(bool empty){fc::model m{};m.nodes=empty?4:6;
  for(uint64_t n=1;n<m.nodes;++n)m.state[n][0]=1;
  if(empty){m.name[2]='a';m.name[3]='b';fc::add(m,0,1,0,-0.0f);fc::add(m,1,2,0,2);fc::add(m,1,3,1,3);}
  else{m.name[3]='c';m.name[4]='a';m.name[5]='b';fc::add(m,0,1,0,-0.0f);fc::add(m,1,2,0,2);fc::add(m,1,3,1,3);fc::add(m,2,4,0,4);fc::add(m,2,5,1,5);}return m;}
bool literal_named(const fc::model& source,rf::named_tree& out){out={};auto& m=out.tree;m.slots=m.count=m.source_nodes=source.nodes;m.edge_slots=source.edges;
  for(uint64_t n=0;n<m.count;++n){m.active[n]=n;m.nodes[n].active=true;m.nodes[n].kind=!n?node_kind::ua:source.name[n]?node_kind::leaf:node_kind::inner;
    out.names[n]=source.name[n];for(unsigned s=0;s<3;++s)m.nodes[n].bases[s]=source.state[n][s];}
  for(uint64_t e=0;e<source.edges;++e){const auto& a=source.arcs[e];m.edges[e]={a.parent,a.child,a.weight,true};m.nodes[a.child].parent=a.parent;
    m.nodes[a.child].incoming=e;m.nodes[a.parent].children[m.nodes[a.parent].degree++]=a.child;}return source.edges+1==source.nodes;}
enum class fixture{five,tiny,empty};
struct alternative{uint64_t attempt{},src{},dst{},score{},ua{},rng{},nodes{},edges{},mutations{};};
struct iteration{uint64_t id{},pre{},minimum{},sampled{},score{},ua{},worlds{},source_nodes{},source_edges{},source_mutations{},tree_nodes{},
  attempts{},generated{},better{},ties{},worse{},initial_rng{},final_rng{},draws{},last_initial_rng{},last_draws{},last_src{},last_dst{},idle{};
  bool last_valid{};alternative alternatives[10]{};};
struct oracle{cp::union_model output{};iteration rows[4]{};uint64_t initial_rng{},final_rng{},iterations{},best=none,idle{},attempts{},generated{},draws{};
  bool patience{};
  bool initialize(fixture kind,uint64_t start,const larch3::random_round_options& p){
    *this={};best=none;if(kind==fixture::five)output=rt::base();else{rf::named_tree source{};if(!literal_named(small(kind==fixture::empty),source)||!rt::add_named(output,source))return false;}
    uint64_t rng=keyed(p.move_seed,start);initial_rng=rng;
    for(uint64_t i=0;i<p.max_iterations;++i){auto& r=rows[i];r.id=start+i*(p.max_alternatives+1);r.initial_rng=rng;
      r.source_nodes=output.nodes;r.source_edges=output.edges;r.source_mutations=output.mutations();rf::named_tree raw{},base{};
      if(!minimum_tree(output,p.root_policy==mutation_record_root_policy::exclude_ua,raw,r.minimum,r.worlds)||!rf::canonical_fitch(raw,base))return false;
      r.sampled=raw.tree.endpoint();r.tree_nodes=base.tree.count;int32_t assigned[wt::capacity][3]{};if(!base.tree.score(r.score,r.ua,assigned))return false;
      // The single ALL-local case below independently selects this optimum:
      // first SplitMix draw4845963460270374814 chooses AAA before GGA.
      if(p.sampling_domain!=tree_sampling_domain::minimum_records&&
         (kind!=fixture::five||i||first_sample(p.sample_seed,r.id)!=4845963460270374814ULL||p.sampling_domain!=tree_sampling_domain::all_local))return false;
      r.pre=p.sampling_domain==tree_sampling_domain::minimum_records?r.minimum:r.score;
      if(r.pre<best){best=r.pre;idle=0;}else ++idle;r.idle=idle;
      uint64_t sources[wt::capacity]{},count{};for(uint64_t n=0;n<base.tree.count;++n)if(base.tree.nodes[n].kind==node_kind::inner)sources[count++]=n;
      for(uint64_t n=0;n<base.tree.count;++n)if(base.tree.nodes[n].kind==node_kind::leaf)sources[count++]=n;
      for(uint64_t at=0;count>=2&&base.tree.count>=4&&at<p.total_attempts&&r.generated<p.max_alternatives;++at){
        r.last_initial_rng=rng;const auto before=r.draws;r.last_src=sources[draw(rng,count,r.draws)];r.last_dst=draw(rng,base.tree.count,r.draws);
        r.last_draws=r.draws-before;++r.attempts;r.last_valid=rt::random_valid(base.tree,r.last_src,r.last_dst);if(!r.last_valid)continue;
        auto changed=base;if(!rt::random_apply(changed.tree,r.last_src,r.last_dst))return false;auto& a=r.alternatives[r.generated];a.attempt=r.attempts;a.src=r.last_src;a.dst=r.last_dst;a.rng=rng;
        if(!changed.tree.score(a.score,a.ua,assigned)||!rt::add_named(output,changed))return false;
        a.nodes=output.nodes;a.edges=output.edges;a.mutations=output.mutations();++r.generated;
        if(a.score<r.score)++r.better;else if(a.score==r.score)++r.ties;else ++r.worse;}
      if(!rt::add_named(output,base))return false;r.final_rng=rng;attempts+=r.attempts;generated+=r.generated;draws+=r.draws;++iterations;
      if(idle>=p.patience){patience=true;break;}}
    final_rng=rng;return true;}
};
larch3::random_round_options policy(uint64_t iterations=1,uint64_t patience=1,uint64_t attempts=100){larch3::random_round_options p{};
  p.sample_seed=p.move_seed=1979;p.max_iterations=iterations;p.patience=patience;p.total_attempts=attempts;p.source_bytes=p.tree_bytes=32*mib;return p;}
void literals(){oracle one{},two{},tiny{},empty{},budget{};REQUIRE(one.initialize(fixture::five,12,policy())&&two.initialize(fixture::five,12,policy(2,4))&&
  tiny.initialize(fixture::tiny,12,policy())&&empty.initialize(fixture::empty,12,policy(4,1))&&budget.initialize(fixture::five,12,policy(1,1,1)));
  constexpr uint64_t attempt[]{2,3,7,8,10,11,15,16,18,21},src[]{6,6,9,7,6,7,8,7,8,9},dst[]{9,8,5,2,7,4,9,2,9,6},score[]{4,4,4,4,4,3,4,4,4,4},ua[10]{};
  constexpr uint64_t nodes[]{14,17,17,21,22,25,25,25,25,25},edges[]{19,26,26,35,38,45,45,45,45,45},mutations[]{15,19,19,23,24,27,27,27,27,27};
  const auto& r=one.rows[0];for(unsigned i=0;i<10;++i){const auto& a=r.alternatives[i];CHECK(a.attempt==attempt[i]&&a.src==src[i]&&a.dst==dst[i]&&a.score==score[i]&&a.ua==ua[i]&&
    a.nodes==nodes[i]&&a.edges==edges[i]&&a.mutations==mutations[i]);}
  CHECK(one.initial_rng==15525607012204094028ULL&&one.final_rng==11330314386948589888ULL&&r.attempts==21&&r.draws==42&&r.better==1&&r.ties==9&&!r.worse&&
    r.pre==5&&r.sampled==5&&r.score==4&&!r.ua&&one.output.nodes==25&&one.output.edges==45&&one.output.mutations()==27&&one.output.inputs==12&&
    one.output.source_nodes==121&&one.output.source_edges==111);
  // ALT ordinal7 repeats ordinal3. Regraft ordinal4 already introduces the
  // fresh baseline roles, but BASE-LAST remains another physical occurrence.
  CHECK(src[3]==src[7]&&dst[3]==dst[7]&&nodes[3]<nodes[7]&&nodes[6]==nodes[7]&&r.alternatives[9].nodes==one.output.nodes&&r.alternatives[9].edges==one.output.edges);
  constexpr uint64_t second_attempt[]{9,11,12,16,17,19,20,22,23,24},second_src[]{5,8,7,8,5,2,5,6,2,4},second_dst[]{9,2,6,1,6,7,2,1,5,1},second_score[]{4,3,3,3,4,4,3,4,3,3};
  const auto& s=two.rows[1];for(unsigned i=0;i<10;++i)CHECK(s.alternatives[i].attempt==second_attempt[i]&&s.alternatives[i].src==second_src[i]&&
    s.alternatives[i].dst==second_dst[i]&&s.alternatives[i].score==second_score[i]);
  CHECK(s.id==23&&s.pre==3&&s.worlds==1&&s.score==3&&s.attempts==24&&s.draws==48&&s.better==0&&s.ties==6&&s.worse==4&&two.attempts==45&&two.generated==20&&
    two.draws==90&&two.final_rng==2940876657738626175ULL&&!two.patience&&tiny.rows[0].attempts==27&&tiny.rows[0].ties==10&&tiny.final_rng==1433925701495150951ULL&&
    tiny.output.nodes==10&&tiny.output.edges==15&&tiny.output.mutations()==3&&empty.iterations==2&&empty.patience&&empty.attempts==103&&empty.generated==20&&
    empty.rows[0].final_rng==5516841673101089582ULL&&empty.output.nodes==4&&empty.output.edges==3&&empty.output.mutations()==1&&
    budget.attempts==1&&!budget.generated&&budget.output.nodes==14&&budget.output.edges==19&&budget.output.mutations()==15);
  auto exclude=policy();exclude.root_policy=mutation_record_root_policy::exclude_ua;oracle ua_free{};REQUIRE(ua_free.initialize(fixture::tiny,12,exclude));
  CHECK(ua_free.rows[0].pre==0&&ua_free.rows[0].sampled==1&&ua_free.rows[0].score==1&&ua_free.rows[0].ua==1&&ua_free.rows[0].ties==10);
  ac::projection source{};for(auto edge:ac::base)source.add(edge);source.finish();uint64_t costs[16]{},worlds{};
  CHECK(ac::world_scores(source,0,costs,worlds)&&worlds==2&&costs[0]==5&&costs[1]==8&&first_sample(1975,12)==4845963460270374814ULL&&!(first_sample(1975,12)%2));
  auto all=policy(1,1,1);all.sample_seed=1975;all.max_alternatives=1;all.sampling_domain=tree_sampling_domain::all_local;oracle unrestricted{};
  REQUIRE(unrestricted.initialize(fixture::five,12,all));CHECK(unrestricted.rows[0].minimum==5&&unrestricted.rows[0].sampled==5&&unrestricted.rows[0].score==4&&
    unrestricted.rows[0].pre==4&&unrestricted.attempts==1&&!unrestricted.generated&&unrestricted.output.nodes==14&&unrestricted.output.edges==19&&unrestricted.output.mutations()==15);
}
struct inventory{larch3::object_handle held[16]{};};
larch3::workspace_options options(unsigned workers){auto p=larch3_test::options(workers==1?storage_backend::chain:storage_backend::cdra,workers);p.aggregate_bytes=2048*mib;return p;}
bool open(larch3::workspace& w,const char* path,larch3::merger_handle& merger,inventory& held,error& e){larch3::object_handle input{};larch3::resident_merger_begin_report begin{};
  if(!w.load("input",path,input,e)||!w.begin_merger("builder",input,merger,begin,e)||!w.drop_graph(input,e))return false;
  for(unsigned n=0;n<16;++n){char name[32]{};snprintf(name,sizeof name,"held%u",n);if(!w.load(name,path,held.held[n],e))return false;}return w.object_count()==16;}
void history(const merge_metrics& m,const cp::union_model& expected){CHECK(m.graphs_added==expected.inputs&&m.add_calls==expected.inputs&&m.add_successes==expected.inputs&&!m.add_failures&&
  m.source_nodes==expected.source_nodes&&m.source_edges==expected.source_edges&&m.duplicate_nodes==expected.source_nodes-expected.inputs-(expected.nodes-1)&&m.duplicate_edges==expected.source_edges-expected.edges);}
void source_free(larch3::workspace& w,larch3::merger_handle merger,const inventory& held,const char* directory,const cp::union_model& expected,error& e){
  static unsigned sequence{};char saved[600]{};snprintf(saved,sizeof saved,"%s/owned-%u.pb",directory,sequence++);
  for(auto h:held.held)REQUIRE(w.drop_graph(h,e));larch3::object_handle g{},restored{};
  larch3::resident_merger_prepared_publish_report publication{};larch3::resident_merger_retire_report retired{};
  REQUIRE(w.publish_merger_prepared("owned",merger,g,publication,e)&&w.retire_merger(merger,retired,e));CHECK(!retired.released.current_bytes);
  memory_budget writer{8*mib},scratch{16*mib};native_save_metrics encoded{};
  REQUIRE(w.save_graph(g,saved,writer,e,encoded)&&w.load("restored",saved,restored,e)&&w.drop_graph(g,e));const auto* output=w.graph_view(restored,e);REQUIRE(output);
  CHECK(expected.matches(*output)&&validate_semantics(*output,{.memory=&scratch},e)&&validate_semantics_dense(*output,{.memory=&scratch},e)&&
    encoded.encoded_bytes==encoded.bytes_written&&!writer.current()&&!scratch.current()&&w.object_count()==1&&!unlink(saved));}
void trace(const larch3::resident_random_round_trace& actual,const iteration& want,uint64_t index,uint64_t best){
  CHECK(actual.iteration==index&&actual.sample_id==want.id&&actual.attempted&&actual.prepared&&actual.completed&&!actual.cancelled&&
    actual.problem==errc::none&&!actual.problem_offset&&actual.objective_observed&&actual.observed_pre_iteration_objective==want.pre&&actual.best_observed_objective==best&&
    actual.idle_iterations==want.idle&&actual.initial_sampled_mutations==want.sampled&&actual.initial_score==want.score&&actual.initial_ua_score==want.ua&&
    actual.attempted_pairs==want.attempts&&actual.rejected_pairs==want.attempts-want.generated&&actual.generated==want.generated&&
    actual.alternatives_added==want.generated&&actual.baseline_added==1&&actual.public_add_attempts==want.generated+1&&actual.better==want.better&&actual.ties==want.ties&&
    actual.worse==want.worse&&actual.initial_rng_state==want.initial_rng&&actual.final_rng_state==want.final_rng&&actual.rng_draws==want.draws);}
void last(const larch3::resident_random_iteration_report& actual,const iteration& want,const larch3::random_round_options& p){
  CHECK(actual.attempted&&actual.prepared&&actual.completed&&!actual.cancelled&&!actual.source_too_small&&actual.problem==errc::none&&!actual.problem_offset&&
    actual.sample_id==want.id&&actual.attempted_pairs==want.attempts&&actual.rejected_pairs==want.attempts-want.generated&&actual.generated==want.generated&&
    actual.alternatives_added==want.generated&&actual.baseline_added==1&&actual.public_add_attempts==want.generated+1&&actual.better==want.better&&actual.ties==want.ties&&actual.worse==want.worse&&
    actual.initial_rng_state==want.initial_rng&&actual.final_rng_state==want.final_rng&&actual.rng_draws==want.draws&&
    actual.alternative_limit_reached==(want.generated==p.max_alternatives)&&actual.attempt_limit_reached==(want.attempts==p.total_attempts));
  const auto& initial=actual.initial;const auto& row=initial.rows[0];const auto& prep=initial.preparation;const bool counted=p.sampling_policy==minimum_sampling_policy::full_minimum_trees;
  CHECK(initial.attempted&&initial.complete&&!initial.cancelled&&initial.problem==errc::none&&initial.count==1&&initial.snapshot.nodes==want.source_nodes&&
    initial.snapshot.edges==want.source_edges&&initial.snapshot.mutations==want.source_mutations&&prep.attempted&&prep.prepared&&prep.minimum_mutations==want.minimum&&
    prep.policy==p.sampling_policy&&prep.root_policy==p.root_policy&&prep.minimum_trees==(counted?want.worlds:0)&&prep.count_scope==(counted?tree_count_scope::minimum:tree_count_scope::none)&&
    row.id==want.id&&row.active&&row.assigned&&row.sample_status==sampling_job_status::succeeded&&row.sampling.selected_mutations==want.sampled&&
    row.score==want.score&&row.ua_score==want.ua&&row.nodes==want.tree_nodes&&row.edges+1==want.tree_nodes&&row.mutations==want.score);
  CHECK(row.sampling.rng_draws==uint64_t(p.sampling_domain==tree_sampling_domain::all_local)&&row.sampling.choice_groups==uint64_t(p.sampling_domain==tree_sampling_domain::all_local));
  const auto& baseline=actual.baseline;CHECK(baseline.attempted&&baseline.verified&&baseline.add_attempted&&baseline.added&&baseline.status==sampling_job_status::succeeded&&
    baseline.score==want.score&&baseline.ua_score==want.ua&&baseline.nodes==want.tree_nodes&&baseline.edges+1==want.tree_nodes&&baseline.mutations==want.score&&baseline.problem==errc::none);
  const auto& proposal=actual.last_proposal;CHECK(proposal.attempt==want.attempts&&proposal.src==want.last_src&&proposal.dst==want.last_dst&&
    proposal.initial_rng_state==want.last_initial_rng&&proposal.final_rng_state==want.final_rng&&proposal.rng_draws==want.last_draws&&
    proposal.status==(want.last_valid?scored_spr_status::scored:scored_spr_status::exhausted));
  for(uint64_t n=0;n<want.generated;++n){const auto& got=actual.alternatives[n];const auto& a=want.alternatives[n];const auto& metrics=got.metrics;
    CHECK(got.id==want.id+1+n&&got.ordinal==n&&got.attempt==a.attempt&&got.src==a.src&&got.dst==a.dst&&got.score==a.score&&got.ua_score==a.ua&&
      got.generated&&got.add_attempted&&got.added&&got.status==scored_spr_status::scored&&got.problem==errc::none&&!got.problem_offset&&
      metrics.initial_state==a.rng&&metrics.final_state==a.rng&&metrics.attempted==1&&!metrics.rejected&&metrics.accepted==1&&
      metrics.move.src==a.src&&metrics.move.dst==a.dst&&metrics.reassignment.score==a.score&&metrics.validation.ua_score==a.ua);}
  for(uint64_t n=want.generated;n<10;++n){const auto& a=actual.alternatives[n];CHECK(!a.generated&&!a.add_attempted&&!a.added&&a.status==scored_spr_status::pending);}
  // Factory, CURRENT TREE, per-pair WORK/snapshot and OUTPUT, and controller
  // have all drained before publication. Peaks describe their actual histories.
  CHECK(!actual.source.current_bytes&&!actual.tree.current_bytes&&!actual.working.current_bytes&&!actual.assigned.current_bytes&&!actual.controller.current_bytes&&
    actual.source.peak_bytes&&actual.tree.peak_bytes&&actual.working.peak_bytes&&actual.controller.peak_bytes&&(!want.generated||actual.assigned.peak_bytes));
}
void bounded(const char* path,const char* directory,fixture kind,unsigned workers,larch3::random_round_options p){oracle expected{};REQUIRE(expected.initialize(kind,12,p));
  memory_budget main{64*mib};error e{};
  {larch3::workspace w{main,options(workers)};larch3::merger_handle merger{};inventory held{};REQUIRE(open(w,path,merger,held,e));
    const auto* original=w.graph_view(held.held[0],e);REQUIRE(original);fitch_test::frozen frozen{*original};const auto current=main.current(),reserved=w.reserved_bytes();
    larch3::resident_merger_random_rounds_report result{};
    if(!w.collect_merger_random_rounds(merger,12,p,result,e)){fprintf(stderr,"random outer error %u/%llu %s\n",unsigned(e.code),static_cast<unsigned long long>(e.offset),e.message);check(false,__LINE__);return;}
    CHECK(result.admitted&&result.attempted&&result.completed&&!result.cancelled&&result.problem==errc::none&&!result.problem_offset&&result.count==1&&result.start==12&&
      result.attempted_iterations==expected.iterations&&result.completed_iterations==expected.iterations&&result.objective_observed&&result.patience_triggered==expected.patience&&
      result.iteration_limit_reached==(!expected.patience&&expected.iterations==p.max_iterations)&&result.attempted_pairs==expected.attempts&&result.generated==expected.generated&&
      result.rejected_pairs==expected.attempts-expected.generated&&result.alternatives_added==expected.generated&&result.baseline_added==expected.iterations&&
      result.public_add_attempts==expected.generated+expected.iterations&&result.initial_rng_state==expected.initial_rng&&result.final_rng_state==expected.final_rng&&
      result.rng_draws==expected.draws&&result.best_observed_objective==expected.best&&result.idle_iterations==expected.idle&&
      result.observed_pre_iteration_objective==expected.rows[expected.iterations-1].pre&&result.operation.move_seed==p.move_seed&&result.operation.sample_seed==p.sample_seed&&
      result.operation.max_alternatives==p.max_alternatives&&result.operation.total_attempts==p.total_attempts&&result.operation.root_policy==p.root_policy&&
      result.operation.sampling_domain==p.sampling_domain&&result.caller_report_bytes==sizeof result);
    uint64_t best=none;for(uint64_t i=0;i<expected.iterations;++i){if(expected.rows[i].pre<best)best=expected.rows[i].pre;trace(result.iterations[i],expected.rows[i],i,best);}
    last(result.last,expected.rows[expected.iterations-1],p);history(result.merge,expected.output);
    bool equal=frozen.count==fitch_test::frozen::size(*original);if(equal)frozen.transfer(*original,nullptr,equal);
    CHECK(equal&&frozen.live==original->memory->current()&&!memcmp(&frozen.metrics,&original->metrics,sizeof frozen.metrics)&&
      !memcmp(&frozen.genomes,&original->genome_storage.metrics(),sizeof frozen.genomes)&&result.status.nodes==expected.output.nodes&&result.status.edges==expected.output.edges&&
      w.object_count()==16&&main.current()==current&&w.reserved_bytes()==reserved);
    source_free(w,merger,held,directory,expected.output,e);
  }CHECK(!main.current());}
} // namespace
int main(){literals();char directory[]="/tmp/ogi-random-outer-XXXXXX";if(!mkdtemp(directory))return 1;char paths[3][512]{};
  for(unsigned i=0;i<3;++i){snprintf(paths[i],sizeof paths[i],"%s/source%u.pb",directory,i);memory_budget memory{32*mib},writer{8*mib};graph source{};error e{};
    const bool emitted=i==0?ac::ct::emit(source,{.memory=&memory},e):fc::emit(small(i==2),source,{.memory=&memory},e);
    if(!emitted||!save_native(source,paths[i],writer,e))return 1;}
  bounded(paths[0],directory,fixture::five,1,policy());auto counted=policy(2,4);counted.sampling_policy=minimum_sampling_policy::full_minimum_trees;
  counted.root_policy=mutation_record_root_policy::exclude_ua;bounded(paths[0],directory,fixture::five,4,counted);
  auto ua_free=policy();ua_free.sampling_policy=minimum_sampling_policy::full_minimum_trees;ua_free.root_policy=mutation_record_root_policy::exclude_ua;
  bounded(paths[1],directory,fixture::tiny,4,ua_free);bounded(paths[0],directory,fixture::five,1,policy(1,1,1));bounded(paths[2],directory,fixture::empty,1,policy(4,1));
  auto all=policy(1,1,1);all.sample_seed=1975;all.max_alternatives=1;all.sampling_domain=tree_sampling_domain::all_local;bounded(paths[0],directory,fixture::five,1,all);
  for(const auto* path:paths)CHECK(!unlink(path));CHECK(!rmdir(directory));if(!failures)puts("independent random outer stream, worse/tied/duplicate frozen-baseline imports, CURRENT resampling, exact owned payload and P1/P4 pass");return failures?1:0;}
