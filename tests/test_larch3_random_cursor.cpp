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
void check(bool v,int line){if(!v){fprintf(stderr,"random cursor science assertion at %d\n",line);++failures;}}
#define CHECK(v) check(bool(v),__LINE__)
#define REQUIRE(v) do{if(!(v)){check(false,__LINE__);return;}}while(false)
uint64_t keyed(uint64_t seed,uint64_t id){uint64_t x=seed+0x9e3779b97f4a7c15ULL*(id+1);
  x=(x^(x>>30))*0xbf58476d1ce4e5b9ULL;x=(x^(x>>27))*0x94d049bb133111ebULL;return x^(x>>31);}
uint64_t draw(uint64_t& state,uint64_t bound,uint64_t& draws){const auto threshold=(uint64_t{0}-bound)%bound;
  for(;;){if(!state)state=0x9e3779b97f4a7c15ULL;state^=state>>12;state^=state<<25;state^=state>>27;++draws;
    const uint64_t value=state*2685821657736338717ULL;if(value>=threshold)return value%bound;}}
fc::model quiet_source(){fc::model m{};m.nodes=4;for(unsigned n=1;n<4;++n)m.state[n][0]=1;m.name[2]='a';m.name[3]='b';
  fc::add(m,0,1,0,-0.0f);fc::add(m,1,2,0,2);fc::add(m,1,3,1,3);return m;}
rf::named_tree named(const fc::model& source){rf::named_tree out{};auto& m=out.tree;m.slots=m.count=m.source_nodes=source.nodes;m.edge_slots=source.edges;
  for(uint64_t n=0;n<m.count;++n){m.active[n]=n;m.nodes[n].active=true;m.nodes[n].kind=!n?node_kind::ua:source.name[n]?node_kind::leaf:node_kind::inner;
    out.names[n]=source.name[n];for(unsigned s=0;s<3;++s)m.nodes[n].bases[s]=source.state[n][s];}
  for(uint64_t e=0;e<source.edges;++e){const auto& a=source.arcs[e];m.edges[e]={a.parent,a.child,a.weight,true};m.nodes[a.child].parent=a.parent;
    m.nodes[a.child].incoming=e;m.nodes[a.parent].children[m.nodes[a.parent].degree++]=a.child;}return out;}
struct quiet_truth{uint64_t initial{},final[10]{},last_initial[10]{},src[10]{},dst[10]{},draws[10]{},pairs[10]{};
  uint64_t total(uint64_t next)const{uint64_t n{};for(uint64_t i=0;i<next;++i)n+=pairs[i];return n;}
  bool initialize(){const auto m=named(quiet_source());initial=keyed(1979,12);uint64_t state=initial;
    for(unsigned i=0;i<10;++i){unsigned accepted{};for(unsigned n=0;n<100&&accepted<10;++n){last_initial[i]=state;src[i]=1+draw(state,3,draws[i]);dst[i]=draw(state,4,draws[i]);
      ++pairs[i];if(rt::random_valid(m.tree,src[i],dst[i]))++accepted;final[i]=state;}if(accepted!=10)return false;}return true;}
};
cp::union_model quiet_expected(uint64_t iterations){cp::union_model out{};auto m=named(quiet_source());if(!rt::add_named(out,m))return {};
  for(uint64_t i=0;i<iterations;++i){for(unsigned n=0;n<10;++n){auto alt=m;if(!rt::random_apply(alt.tree,2,3)||!rt::add_named(out,alt))return {};}
    if(!rt::add_named(out,m))return {};m.tree.edges[1].weight=m.tree.edges[2].weight=1;}return out;}
constexpr uint64_t attempts[2][10]{{2,3,7,8,10,11,15,16,18,21},{9,11,12,16,17,19,20,22,23,24}},
  sources[2][10]{{6,6,9,7,6,7,8,7,8,9},{5,8,7,8,5,2,5,6,2,4}},destinations[2][10]{{9,8,5,2,7,4,9,2,9,6},{9,2,6,1,6,7,2,1,5,1}},
  scores[2][10]{{4,4,4,4,4,3,4,4,4,4},{4,3,3,3,4,4,3,4,3,3}},ua_scores[2][10]{};
rf::named_tree second_tree(){rf::named_tree out{};auto& m=out.tree;m.slots=m.count=m.source_nodes=10;m.edge_slots=9;
  constexpr uint64_t parent[]{0,1,1,3,3,4,4,7,7};constexpr float weight[]{-0.0f,2,3,1,1,1,1,8,9};
  constexpr uint8_t names[]{0,0,'a',0,0,'c','b',0,'d','e'};
  for(uint64_t n=0;n<10;++n){m.active[n]=n;m.nodes[n].active=true;m.nodes[n].kind=!n?node_kind::ua:names[n]?node_kind::leaf:node_kind::inner;out.names[n]=names[n];}
  m.nodes[8].bases[1]=1;constexpr unsigned colored[]{4,6,7,9};for(auto n:colored)m.nodes[n].bases[0]=m.nodes[n].bases[1]=1;
  for(uint64_t e=0;e<9;++e){const auto n=e+1;m.edges[e]={parent[e],n,weight[e],true};m.nodes[n].parent=parent[e];m.nodes[n].incoming=e;
    m.nodes[parent[e]].children[m.nodes[parent[e]].degree++]=n;}return out;}
bool embedded(const cp::union_model& source,const rf::named_tree& tree){cp::union_model want{};if(!rt::add_named(want,tree))return false;uint64_t map[64]{};
  for(uint64_t n=0;n<want.nodes;++n){uint64_t at{};while(at<source.nodes&&!cp::union_model::equal(source.roles[at],want.roles[n]))++at;if(at==source.nodes)return false;map[n]=at;}
  for(uint64_t e=0;e<want.edges;++e){const auto& a=want.arcs[e];uint64_t at{};while(at<source.edges&&(source.arcs[at].parent!=map[a.parent]||source.arcs[at].child!=map[a.child]))++at;
    if(at==source.edges||fc::bits(source.arcs[at].weight)!=fc::bits(a.weight))return false;}return true;}
bool minimum(const cp::union_model& p,uint64_t& score,uint64_t& worlds){uint64_t costs[64]{},counts[64]{},root=none;bool ready[64]{};
  for(uint64_t n=0;n<p.nodes;++n)if(p.roles[n].kind==node_kind::ua)root=n;if(root==none)return false;
  for(uint64_t pass=0;pass<p.nodes;++pass)for(uint64_t n=0;n<p.nodes;++n)if(!ready[n]){bool complete=true;uint64_t total{},product=1;
    for(uint64_t c=0;c<p.roles[n].degree;++c){uint64_t best=none,ties{};
      for(uint64_t e=0;e<p.edges;++e){const auto& a=p.arcs[e];if(a.parent!=n||p.roles[a.child].leaves!=p.roles[n].parts[c])continue;
        if(!ready[a.child]){complete=false;continue;}uint64_t cost=costs[a.child];for(unsigned s=0;s<3;++s)cost+=p.roles[n].bases[s]!=p.roles[a.child].bases[s];
        if(cost<best){best=cost;ties=counts[a.child];}else if(cost==best)ties+=counts[a.child];}
      if(best==none)complete=false;else{total+=best;product*=ties;}}
    if(complete){ready[n]=true;costs[n]=total;counts[n]=product;}}
  if(!ready[root])return false;score=costs[root];worlds=counts[root];return true;}
bool positive_expected(unsigned iterations,cp::union_model& out){if(!iterations||iterations>2)return false;out=rt::base();for(unsigned i=0;i<iterations;++i){const auto base=i?second_tree():rf::initial();
    if(i){uint64_t score{},worlds{};if(!embedded(out,base)||!minimum(out,score,worlds)||score!=3||worlds!=1)return false;}
    for(unsigned n=0;n<10;++n){auto changed=base;if(!rt::random_apply(changed.tree,sources[i][n],destinations[i][n]))return false;
      uint64_t score{},ua{};int32_t assigned[wt::capacity][3]{};if(!changed.tree.score(score,ua,assigned)||score!=scores[i][n]||ua!=ua_scores[i][n]||!rt::add_named(out,changed))return false;}
    if(!rt::add_named(out,base))return false;}return true;}
void literals(){static_assert(larch3::random_run_options{}.total_iterations==10&&larch3::random_run_options{}.rounds.patience==0);
  quiet_truth truth{};REQUIRE(truth.initialize());constexpr uint64_t finals[]{5516841673101089582ULL,6894486072655769542ULL,16626734196817641411ULL,13944456629706632134ULL,
    4616319079944411423ULL,11030546309922643314ULL,3917701013077259802ULL,18388457350350388026ULL,17714961090650387346ULL,13765646740078806686ULL},pairs[]{64,39,65,36,70,48,53,53,46,37};
  CHECK(truth.initial==15525607012204094028ULL);for(unsigned i=0;i<10;++i)CHECK(truth.final[i]==finals[i]&&truth.pairs[i]==pairs[i]&&truth.draws[i]==2*pairs[i]);
  // Bound3 rejects only raw0; nonzero xorshift and odd multiply never produce0.
  // Bound4 rejects none, so511 proposal pairs consume exactly1022 draws.
  const auto quiet=quiet_expected(10);CHECK(quiet.nodes==4&&quiet.edges==3&&quiet.mutations()==1&&quiet.inputs==111&&quiet.source_nodes==444&&quiet.source_edges==333);
  cp::union_model first{},all{};REQUIRE(positive_expected(1,first)&&positive_expected(2,all));CHECK(first.nodes==25&&first.edges==45&&first.mutations()==27&&
    all.nodes==40&&all.edges==82&&all.mutations()==42&&all.inputs==23&&all.source_nodes==231&&all.source_edges==210);}
struct inventory{larch3::object_handle held[16]{};};
larch3::workspace_options options(unsigned workers){auto p=larch3_test::options(workers==1?storage_backend::chain:storage_backend::cdra,workers);p.aggregate_bytes=2048*mib;return p;}
bool open(larch3::workspace& w,const char* path,larch3::merger_handle& h,inventory& held,error& e){larch3::object_handle source{};larch3::resident_merger_begin_report b{};
  if(!w.load("source",path,source,e)||!w.begin_merger("builder",source,h,b,e)||!w.drop_graph(source,e))return false;
  for(unsigned n=0;n<16;++n){char name[24]{};snprintf(name,sizeof name,"held%u",n);if(!w.load(name,path,held.held[n],e))return false;}return w.object_count()==16;}
larch3::random_run_options policy(uint64_t total=10,uint64_t patience=0,bool counted=false){larch3::random_run_options p{};p.total_iterations=total;
  p.rounds.sample_seed=p.rounds.move_seed=1979;p.rounds.patience=patience;p.rounds.source_bytes=p.rounds.tree_bytes=32*mib;
  if(counted)p.rounds.sampling_policy=minimum_sampling_policy::full_minimum_trees;return p;}
bool unchanged(const fitch_test::frozen& frozen,const graph& g){bool equal=frozen.count==fitch_test::frozen::size(g);if(equal)frozen.transfer(g,nullptr,equal);
  return equal&&frozen.live==g.memory->current()&&!memcmp(&frozen.metrics,&g.metrics,sizeof frozen.metrics)&&!memcmp(&frozen.genomes,&g.genome_storage.metrics(),sizeof frozen.genomes);}
void retired(const larch3::resident_random_iteration_report& r){CHECK(!r.source.current_bytes&&!r.tree.current_bytes&&!r.working.current_bytes&&!r.assigned.current_bytes&&!r.controller.current_bytes);}
void history(const merge_metrics& m,const cp::union_model& expected){CHECK(m.graphs_added==expected.inputs&&m.add_calls==expected.inputs&&m.add_successes==expected.inputs&&!m.add_failures&&
  m.source_nodes==expected.source_nodes&&m.source_edges==expected.source_edges&&m.duplicate_nodes==expected.source_nodes-expected.inputs-(expected.nodes-1)&&m.duplicate_edges==expected.source_edges-expected.edges);}
void source_free(larch3::workspace& w,larch3::merger_handle h,const inventory& held,const char* directory,const cp::union_model& expected,error& e){
  static unsigned sequence{};char saved[600]{};snprintf(saved,sizeof saved,"%s/owned-%u.pb",directory,sequence++);for(auto g:held.held)REQUIRE(w.drop_graph(g,e));
  larch3::object_handle output{},restored{};larch3::resident_merger_prepared_publish_report pub{};larch3::resident_merger_retire_report retired_owner{};
  REQUIRE(w.publish_merger_prepared("owned",h,output,pub,e)&&w.retire_merger(h,retired_owner,e));CHECK(!retired_owner.released.current_bytes);
  memory_budget writer{8*mib},scratch{16*mib};native_save_metrics encoded{};
  REQUIRE(w.save_graph(output,saved,writer,e,encoded)&&w.load("restored",saved,restored,e)&&w.drop_graph(output,e));const auto* g=w.graph_view(restored,e);REQUIRE(g);
  CHECK(expected.matches(*g)&&validate_semantics(*g,{.memory=&scratch},e)&&validate_semantics_dense(*g,{.memory=&scratch},e)&&
    encoded.encoded_bytes==encoded.bytes_written&&!writer.current()&&!scratch.current()&&w.object_count()==1&&!unlink(saved));}
void status(larch3::workspace& w,larch3::merger_handle h,memory_budget& main,const larch3::random_run_options& p,const larch3::random_run_progress& expected,error& e){
  larch3::resident_merger_random_status_report s{};const auto allocations=main.allocation_count(),copies=main.tracked_copy_bytes(),current=main.current(),reserved=w.reserved_bytes();
  REQUIRE(w.inspect_merger_random(h,s,e));const auto& state=s.state;const auto& r=state.progress;
  CHECK(s.initialized&&!s.stale&&s.ready&&s.usable&&s.current_revision==r.mutation_revision&&state.merger.generation==h.generation&&state.merger.owner==&w&&
    state.start==12&&state.operation.total_iterations==p.total_iterations&&state.operation.rounds.patience==p.rounds.patience&&state.operation.rounds.sample_seed==1979&&
    state.operation.rounds.move_seed==1979&&state.operation.rounds.sampling_policy==p.rounds.sampling_policy&&r.initialized&&r.terminal==expected.terminal&&!r.failed&&
    r.next_iteration==expected.next_iteration&&r.completed_iterations==expected.completed_iterations&&r.attempted_iterations==expected.attempted_iterations&&
    r.attempted_pairs==expected.attempted_pairs&&r.rejected_pairs==expected.rejected_pairs&&r.generated==expected.generated&&r.baseline_added==expected.baseline_added&&
    r.alternatives_added==expected.alternatives_added&&r.public_add_attempts==expected.public_add_attempts&&r.initial_rng_state==expected.initial_rng_state&&
    r.final_rng_state==expected.final_rng_state&&r.rng_draws==expected.rng_draws&&r.observed_pre_iteration_objective==expected.observed_pre_iteration_objective&&
    r.best_observed_objective==expected.best_observed_objective&&r.idle_iterations==expected.idle_iterations&&r.patience_triggered==expected.patience_triggered&&
    r.iteration_limit_reached==expected.iteration_limit_reached&&main.allocation_count()==allocations&&main.tracked_copy_bytes()==copies&&main.current()==current&&w.reserved_bytes()==reserved);}
void quiet_chunk(const larch3::resident_merger_random_chunk_report& r,const quiet_truth& truth,uint64_t first,uint64_t count,const larch3::random_run_options& p){
  const auto next=first+count;const bool patience=p.rounds.patience&&next-1>=p.rounds.patience,terminal=patience||next==p.total_iterations;const auto& a=r.after;const auto& w=r.work;
  CHECK(r.admitted&&r.completed&&!r.cancelled&&r.problem==errc::none&&!r.problem_offset&&r.start==12&&r.first_iteration==first&&r.before.next_iteration==first&&
    r.resumed_previous==bool(first)&&r.run_completed==terminal&&r.chunk_limit_reached==!terminal&&r.operation.total_iterations==p.total_iterations&&
    r.operation.rounds.patience==p.rounds.patience&&r.caller_report_bytes==sizeof r&&a.initialized&&!a.failed&&a.terminal==terminal&&a.objective_observed&&
    a.next_iteration==next&&a.attempted_iterations==next&&a.completed_iterations==next&&a.attempted_pairs==truth.total(next)&&a.rejected_pairs==truth.total(next)-10*next&&a.generated==10*next&&
    a.alternatives_added==10*next&&a.baseline_added==next&&a.public_add_attempts==11*next&&a.initial_rng_state==truth.initial&&a.final_rng_state==truth.final[next-1]&&
    a.rng_draws==2*truth.total(next)&&a.observed_pre_iteration_objective==1&&a.best_observed_objective==1&&a.idle_iterations==next-1&&
    a.patience_triggered==patience&&a.iteration_limit_reached==(next==p.total_iterations)&&w.admitted&&w.completed&&!w.cancelled&&
    w.start==12&&w.count==1&&w.completed_iterations==count&&w.attempted_iterations==count&&w.attempted_pairs==truth.total(next)-truth.total(first)&&w.rejected_pairs==w.attempted_pairs-10*count&&w.generated==10*count&&
    w.alternatives_added==10*count&&w.baseline_added==count&&w.public_add_attempts==11*count&&w.initial_rng_state==(first?truth.final[first-1]:truth.initial)&&
    w.final_rng_state==truth.final[next-1]&&w.rng_draws==2*(truth.total(next)-truth.total(first)));
  for(uint64_t i=0;i<count;++i){const auto global=first+i;const auto& t=w.iterations[i];CHECK(t.iteration==global&&t.sample_id==12+11*global&&t.attempted&&t.prepared&&
    t.completed&&!t.cancelled&&t.objective_observed&&t.initial_sampled_mutations==1&&t.initial_score==1&&t.initial_ua_score==1&&t.observed_pre_iteration_objective==1&&
    t.best_observed_objective==1&&t.idle_iterations==global&&t.attempted_pairs==truth.pairs[global]&&t.rejected_pairs==truth.pairs[global]-10&&t.generated==10&&!t.better&&t.ties==10&&!t.worse&&
    t.alternatives_added==10&&t.baseline_added==1&&t.public_add_attempts==11&&t.initial_rng_state==(global?truth.final[global-1]:truth.initial)&&
    t.final_rng_state==truth.final[global]&&t.rng_draws==2*truth.pairs[global]);}
  const auto& last=w.last;const auto index=next-1;CHECK(last.completed&&last.prepared&&!last.source_too_small&&last.alternative_limit_reached&&!last.attempt_limit_reached&&
    last.sample_id==12+11*index&&last.attempted_pairs==truth.pairs[index]&&last.rejected_pairs==truth.pairs[index]-10&&last.generated==10&&last.baseline_added==1&&last.baseline.verified&&last.baseline.added&&
    last.last_proposal.attempt==truth.pairs[index]&&last.last_proposal.src==truth.src[index]&&last.last_proposal.dst==truth.dst[index]&&last.last_proposal.status==scored_spr_status::scored&&
    last.last_proposal.initial_rng_state==truth.last_initial[index]&&last.last_proposal.final_rng_state==truth.final[index]&&last.last_proposal.rng_draws==2&&
    last.initial.snapshot.nodes==4&&last.initial.snapshot.edges==3&&last.initial.snapshot.mutations==1&&last.initial.preparation.minimum_mutations==1&&
    last.initial.rows[0].id==12+11*index&&last.initial.rows[0].sampling.selected_mutations==1&&last.initial.rows[0].score==1&&last.initial.rows[0].ua_score==1&&
    last.assigned.peak_bytes&&last.working.peak_bytes&&last.tree.peak_bytes);retired(last);const auto out=quiet_expected(next);history(w.merge,out);
  CHECK(w.status.nodes==4&&w.status.edges==3);}
void quiet_owned(const char* path,const char* directory){quiet_truth truth{};REQUIRE(truth.initialize());memory_budget main{64*mib};error e{};
  {larch3::workspace w{main,options(1)};larch3::merger_handle h{};inventory held{};REQUIRE(open(w,path,h,held,e));const auto* original=w.graph_view(held.held[0],e);REQUIRE(original);
    fitch_test::frozen frozen{*original};const auto current=main.current(),reserved=w.reserved_bytes();const auto p=policy();larch3::resident_merger_random_chunk_report r{};
    REQUIRE(w.begin_merger_random(h,12,p,r,e));quiet_chunk(r,truth,0,1,p);status(w,h,main,p,r.after,e);const uint64_t caps[]{4,4,1};uint64_t first=1;
    for(auto cap:caps){REQUIRE(w.step_merger_random(h,cap,r,e));quiet_chunk(r,truth,first,cap,p);status(w,h,main,p,r.after,e);first+=cap;}
    CHECK(first==10&&r.after.terminal&&r.after.iteration_limit_reached&&!r.after.patience_triggered&&r.after.rng_draws==1022&&r.after.baseline_added==10&&
      unchanged(frozen,*original)&&w.object_count()==16&&main.current()==current&&w.reserved_bytes()==reserved);
    source_free(w,h,held,directory,quiet_expected(10),e);
  }CHECK(!main.current());}
void quiet_external(const char* path,const char* directory){quiet_truth truth{};REQUIRE(truth.initialize());memory_budget main{64*mib};error e{};
  {larch3::workspace w{main,options(4)};larch3::merger_handle h{};inventory held{};REQUIRE(open(w,path,h,held,e));const auto* original=w.graph_view(held.held[0],e);REQUIRE(original);
    fitch_test::frozen frozen{*original};const auto current=main.current(),reserved=w.reserved_bytes();auto p=policy(10,6);p.rounds.max_iterations=4;
    larch3::random_run_state state{};larch3::resident_merger_random_chunk_report first{},last{};
    REQUIRE(w.collect_merger_random_chunk(h,12,p,state,first,e));quiet_chunk(first,truth,0,4,p);
    CHECK(state.progress.next_iteration==4&&state.progress.idle_iterations==3&&!state.progress.terminal);
    REQUIRE(w.collect_merger_random_chunk(h,12,p,state,last,e));quiet_chunk(last,truth,4,3,p);
    CHECK(state.merger.owner==&w&&state.merger.generation==h.generation&&state.start==12&&state.operation.rounds.patience==6&&state.operation.total_iterations==10&&
      state.progress.next_iteration==7&&state.progress.terminal&&state.progress.patience_triggered&&!state.progress.iteration_limit_reached&&state.progress.idle_iterations==6&&
      state.progress.rng_draws==750&&state.progress.final_rng_state==truth.final[6]&&state.progress.public_add_attempts==77&&unchanged(frozen,*original)&&
      w.object_count()==16&&main.current()==current&&w.reserved_bytes()==reserved);
    source_free(w,h,held,directory,quiet_expected(7),e);
  }CHECK(!main.current());}
void positive_work(const larch3::resident_merger_random_rounds_report& r,unsigned iteration,bool single){const auto& last=r.last;const auto& t=r.iterations[single?0:iteration];
  constexpr uint64_t pairs[]{21,24},draws[]{42,48},rng[]{11330314386948589888ULL,2940876657738626175ULL},pre[]{5,3},fitch[]{4,3};
  CHECK(r.admitted&&r.completed&&!r.cancelled&&r.start==12&&r.count==1&&t.iteration==iteration&&t.sample_id==12+11*iteration&&t.attempted&&t.prepared&&t.completed&&
    t.objective_observed&&t.observed_pre_iteration_objective==pre[iteration]&&t.best_observed_objective==pre[iteration]&&!t.idle_iterations&&
    t.initial_sampled_mutations==pre[iteration]&&t.initial_score==fitch[iteration]&&!t.initial_ua_score&&t.attempted_pairs==pairs[iteration]&&
    t.rejected_pairs==pairs[iteration]-10&&t.generated==10&&t.alternatives_added==10&&t.baseline_added==1&&t.public_add_attempts==11&&
    t.initial_rng_state==(iteration?rng[0]:keyed(1979,12))&&t.final_rng_state==rng[iteration]&&t.rng_draws==draws[iteration]&&
    t.better==(iteration?0u:1u)&&t.ties==(iteration?6u:9u)&&t.worse==(iteration?4u:0u));
  if(single)CHECK(r.completed_iterations==1&&r.attempted_iterations==1&&r.attempted_pairs==pairs[iteration]&&r.rejected_pairs==pairs[iteration]-10&&r.generated==10&&
    r.baseline_added==1&&r.alternatives_added==10&&r.public_add_attempts==11&&r.initial_rng_state==(iteration?rng[0]:keyed(1979,12))&&r.final_rng_state==rng[iteration]&&r.rng_draws==draws[iteration]);
  if(single||iteration==1){CHECK(last.sample_id==12+11*iteration&&last.prepared&&last.completed&&last.generated==10&&last.alternatives_added==10&&last.baseline_added==1&&
    last.baseline.verified&&last.baseline.added&&last.initial.preparation.minimum_mutations==pre[iteration]&&last.initial.preparation.minimum_trees==1&&
    last.initial.preparation.count_scope==tree_count_scope::minimum&&last.initial.rows[0].id==12+11*iteration&&last.initial.rows[0].score==fitch[iteration]&&
    last.initial.rows[0].sampling.selected_mutations==pre[iteration]&&last.last_proposal.attempt==pairs[iteration]&&last.last_proposal.src==sources[iteration][9]&&
    last.last_proposal.dst==destinations[iteration][9]&&last.last_proposal.status==scored_spr_status::scored&&last.final_rng_state==rng[iteration]);
    for(unsigned n=0;n<10;++n){const auto& a=last.alternatives[n];CHECK(a.id==13+11*iteration+n&&a.ordinal==n&&a.attempt==attempts[iteration][n]&&a.src==sources[iteration][n]&&
      a.dst==destinations[iteration][n]&&a.score==scores[iteration][n]&&a.ua_score==ua_scores[iteration][n]&&a.generated&&a.add_attempted&&a.added&&a.status==scored_spr_status::scored);}
    retired(last);}
}
void positive(const char* path,const char* directory){cp::union_model out{};REQUIRE(positive_expected(2,out));memory_budget one_memory{64*mib},chunk_memory{64*mib};error e{};
  larch3::resident_merger_random_rounds_report one{};
  {larch3::workspace w{one_memory,options(4)};larch3::merger_handle h{};inventory held{};REQUIRE(open(w,path,h,held,e));const auto* original=w.graph_view(held.held[0],e);REQUIRE(original);
    fitch_test::frozen frozen{*original};const auto current=one_memory.current(),reserved=w.reserved_bytes();auto p=policy(2,4,true).rounds;p.max_iterations=2;
    REQUIRE(w.collect_merger_random_rounds(h,12,p,one,e));positive_work(one,0,false);positive_work(one,1,false);
    CHECK(one.completed_iterations==2&&one.attempted_pairs==45&&one.rejected_pairs==25&&one.generated==20&&one.alternatives_added==20&&one.baseline_added==2&&
      one.public_add_attempts==22&&one.rng_draws==90&&one.final_rng_state==2940876657738626175ULL&&one.observed_pre_iteration_objective==3&&one.best_observed_objective==3&&
      unchanged(frozen,*original)&&w.object_count()==16&&one_memory.current()==current&&w.reserved_bytes()==reserved);history(one.merge,out);source_free(w,h,held,directory,out,e);
  }CHECK(!one_memory.current());
  {larch3::workspace w{chunk_memory,options(4)};larch3::merger_handle h{};inventory held{};REQUIRE(open(w,path,h,held,e));const auto* original=w.graph_view(held.held[0],e);REQUIRE(original);
    fitch_test::frozen frozen{*original};const auto current=chunk_memory.current(),reserved=w.reserved_bytes();const auto p=policy(2,4,true);
    larch3::resident_merger_random_chunk_report first{},last{};REQUIRE(w.begin_merger_random(h,12,p,first,e));positive_work(first.work,0,true);status(w,h,chunk_memory,p,first.after,e);
    cp::union_model prefix{};REQUIRE(positive_expected(1,prefix));history(first.work.merge,prefix);
    CHECK(first.completed&&!first.run_completed&&first.chunk_limit_reached&&!first.resumed_previous&&first.first_iteration==0&&first.after.next_iteration==1&&
      !first.after.terminal&&first.after.generated==10&&first.after.public_add_attempts==11&&first.after.best_observed_objective==5&&first.after.rng_draws==42&&
      first.work.status.nodes==25&&first.work.status.edges==45);
    REQUIRE(w.step_merger_random(h,1,last,e));positive_work(last.work,1,true);status(w,h,chunk_memory,p,last.after,e);history(last.work.merge,out);
    const auto& a=last.after;CHECK(last.completed&&last.run_completed&&!last.chunk_limit_reached&&last.resumed_previous&&last.first_iteration==1&&last.before.next_iteration==1&&
      a.next_iteration==2&&a.terminal&&!a.failed&&a.iteration_limit_reached&&!a.patience_triggered&&a.completed_iterations==2&&a.attempted_iterations==2&&
      a.attempted_pairs==one.attempted_pairs&&a.rejected_pairs==one.rejected_pairs&&a.generated==one.generated&&a.alternatives_added==one.alternatives_added&&
      a.baseline_added==one.baseline_added&&a.public_add_attempts==one.public_add_attempts&&a.initial_rng_state==one.initial_rng_state&&a.final_rng_state==one.final_rng_state&&
      a.rng_draws==one.rng_draws&&a.observed_pre_iteration_objective==3&&a.best_observed_objective==3&&!a.idle_iterations&&
      last.work.status.nodes==40&&last.work.status.edges==82&&unchanged(frozen,*original)&&w.object_count()==16&&chunk_memory.current()==current&&w.reserved_bytes()==reserved);
    source_free(w,h,held,directory,out,e);
  }CHECK(!chunk_memory.current());}
} // namespace
int main(){literals();char directory[]="/tmp/ogi-random-cursor-XXXXXX";if(!mkdtemp(directory))return 1;char paths[2][512]{};
  for(unsigned i=0;i<2;++i){snprintf(paths[i],sizeof paths[i],"%s/source%u.pb",directory,i);memory_budget memory{32*mib},writer{8*mib};graph source{};error e{};
    const bool emitted=i?ac::ct::emit(source,{.memory=&memory},e):fc::emit(quiet_source(),source,{.memory=&memory},e);if(!emitted||!save_native(source,paths[i],writer,e))return 1;}
  quiet_owned(paths[0],directory);quiet_external(paths[0],directory);positive(paths[1],directory);
  for(const auto* path:paths)CHECK(!unlink(path));CHECK(!rmdir(directory));if(!failures)puts("native random cursor continuous1022 draws/P0, cross-chunkP6, exact enriched40/82/42 continuation and owned source-free payload pass");return failures?1:0;}
