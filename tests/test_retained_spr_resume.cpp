#include "scored_spr_fixture.hpp"
#include <ogi_phylo/retained_spr.hpp>
#include <ogi/atomic.hpp>
#include <pthread.h>
#include <sched.h>

using namespace ogi_phylo;
namespace {
int failures{};
void check(bool value,int line){if(!value){printf("retained SPR continuation assertion failed at %d\n",line);++failures;}}
#define CHECK(value) check(bool(value),__LINE__)
struct slot {
  memory_budget work_memory{uint64_t{16}<<20},score_memory{uint64_t{16}<<20};
  working_tree tree{};retained_spr_trial trials[64]{};
};
retained_spr_job job(slot& s,uint64_t id,storage_backend pool,genome_mode genomes,
                     working_fitch_leaf_access access,uint64_t trials=8) {
  return {.id=id,.working=&s.tree,.memory=&s.score_memory,
    .options={.memory=&s.score_memory,.storage=pool,.genomes=genomes,.force_hash_collisions=true},
    .algorithm={.tile_sites=3},.operation={.trials=trials},.leaf_access=access,
    .trials=s.trials,.trial_capacity=64};
}
bool same_move(const spr_result& x,const spr_result& y) {
  if(x.src!=y.src||x.dst!=y.dst||x.old_parent!=y.old_parent||x.old_destination_parent!=y.old_destination_parent||
      x.new_parent!=y.new_parent||x.bridge_child!=y.bridge_child||x.suppressed!=y.suppressed||
      x.removed_count!=y.removed_count||x.new_count!=y.new_count)return false;
  for(unsigned i=0;i<4;++i)if(x.removed_edges[i]!=y.removed_edges[i]||x.new_edges[i]!=y.new_edges[i])return false;
  return true;
}
bool same_trial(const retained_spr_trial& a,const retained_spr_trial& b) {
#define SAME(name) if(a.name!=b.name)return false
  SAME(state_before);SAME(state_after);SAME(attempts);SAME(invalid_proposals);SAME(incumbent_score);SAME(incumbent_ua_score);
  SAME(candidate_score);SAME(candidate_ua_score);SAME(accepted);SAME(node_slots);SAME(edge_slots);
  SAME(candidate_nodes);SAME(candidate_edges);SAME(retained_nodes);SAME(retained_edges);
#undef SAME
  return same_move(a.move,b.move)&&a.query.score==b.query.score&&a.query.ua_score==b.query.ua_score;
}
bool same_tree(const working_tree& a,const working_tree& b) {
  if(a.source()!=b.source()||a.root()!=b.root()||a.tree_root()!=b.tree_root()||a.node_slots()!=b.node_slots()||
      a.edge_slots()!=b.edge_slots()||a.live_node_count()!=b.live_node_count()||a.live_edge_count()!=b.live_edge_count()||
      a.trial_pending()!=b.trial_pending())return false;
  for(uint64_t i=0;i<a.node_slots();++i) {
    const auto& x=a.node_at(i);const auto& y=b.node_at(i);
    if(x.source_node!=y.source_node||x.parent_edge!=y.parent_edge||x.first_child!=y.first_child||x.last_child!=y.last_child||
        x.child_count!=y.child_count||x.genome.id!=y.genome.id||x.genome.count!=y.genome.count||x.kind!=y.kind||x.active!=y.active)
      return false;
  }
  for(uint64_t i=0;i<a.edge_slots();++i) {
    const auto& x=a.edge_at(i);const auto& y=b.edge_at(i);uint32_t xb{},yb{};
    memcpy(&xb,&x.weight,sizeof(xb));memcpy(&yb,&y.weight,sizeof(yb));
    if(x.parent!=y.parent||x.child!=y.child||x.previous!=y.previous||x.next!=y.next||x.active!=y.active||xb!=yb)return false;
  }
  return true;
}
bool initialize(slot& s,const graph& source,storage_backend pool,genome_mode genomes,uint64_t capacity=33) {
  error err{};return s.tree.initialize(source,{.memory=&s.work_memory,.storage=pool,.genomes=genomes,
    .force_hash_collisions=true},err,{.additional_node_slots=capacity});
}
uint64_t improvements{};
void uninterrupted(storage_backend pool,genome_mode genomes,working_fitch_leaf_access access,uint64_t id,bool zero) {
  memory_budget source_memory{uint64_t{16}<<20};graph source{};error err{};
  CHECK(scored_spr_test::scored_fixture(source,{.memory=&source_memory,.storage=pool,.genomes=genomes},err));
  fitch_test::frozen frozen{source};slot whole{},waves{};CHECK(initialize(whole,source,pool,genomes));CHECK(initialize(waves,source,pool,genomes));
  auto monolithic=job(whole,id,pool,genomes,access,32);
  if(zero){monolithic.operation.rng_start=retained_spr_rng_start::continued;monolithic.operation.rng_state=0;}
  CHECK(ogi_phylo::run_retained_spr(monolithic)&&monolithic.query_count==33&&monolithic.completed_trials==32);
  CHECK(monolithic.initial_rng_state==(zero?0:scored_spr_seed(2718,id)));
  improvements+=monolithic.accepted;
  uint64_t state=monolithic.initial_rng_state,score=monolithic.initial.score,ua=monolithic.initial.ua_score;
  uint64_t accepted{},ties{},worse{},queries{};
  // Reconstruct each fresh control by fully scoring the SAME original prefix,
  // not by seeding from an assigned output or replaying only accepted edits.
  for(uint64_t wave=0;wave<4;++wave) {
    auto current=job(waves,id,pool,genomes,access);
    if(wave||zero){current.operation.rng_start=retained_spr_rng_start::continued;current.operation.rng_state=state;}
    CHECK(ogi_phylo::run_retained_spr(current)&&current.completed_trials==8&&current.query_count==9);
    CHECK(current.initial_rng_state==state&&current.initial.score==score&&current.initial.ua_score==ua);
    CHECK(current.operation.rng_start==((wave||zero)?retained_spr_rng_start::continued:retained_spr_rng_start::keyed));
    for(size_t k=0;k<8;++k)CHECK(same_trial(current.trials[k],monolithic.trials[wave*8+k]));
    state=current.final_rng_state;score=current.final_score;ua=current.final_ua_score;
    accepted+=current.accepted;ties+=current.ties;worse+=current.worse;queries+=current.query_count;
    CHECK(!waves.tree.trial_pending()&&waves.tree.validate(err)&&!waves.score_memory.current());
    CHECK(waves.tree.node_slots()==source.nodes.size()+(wave+1)*8);
    slot fresh{};CHECK(initialize(fresh,source,pool,genomes));
    auto prefix=job(fresh,id,pool,genomes,access,(wave+1)*8);
    if(zero){prefix.operation.rng_start=retained_spr_rng_start::continued;prefix.operation.rng_state=0;}
    CHECK(ogi_phylo::run_retained_spr(prefix)&&prefix.completed_trials==(wave+1)*8&&prefix.query_count==(wave+1)*8+1);
    CHECK(prefix.final_rng_state==state&&prefix.final_score==score&&prefix.final_ua_score==ua&&same_tree(fresh.tree,waves.tree));
    for(size_t k=0;k<(wave+1)*8;++k)CHECK(same_trial(prefix.trials[k],monolithic.trials[k]));
    CHECK(frozen.unchanged(source));
  }
  CHECK(queries==36&&accepted==monolithic.accepted&&ties==monolithic.ties&&worse==monolithic.worse);
  CHECK(state==monolithic.final_rng_state&&score==monolithic.final_score&&ua==monolithic.final_ua_score);
  CHECK(same_tree(whole.tree,waves.tree)&&whole.tree.validate(err));
  // Public records expose all slots/genomes/tombstones; another random trial
  // additionally proves the private active-ID draw inventory has the same order.
  spr_result a{},b{};spr_trial_token at{},bt{};auto next=state;
  CHECK(whole.tree.random_trial(state,1000,a,at,err)&&waves.tree.random_trial(next,1000,b,bt,err));
  CHECK(state==next&&same_move(a,b)&&same_tree(whole.tree,waves.tree));
  CHECK(whole.tree.rollback_trial(at,err)&&waves.tree.rollback_trial(bt,err)&&same_tree(whole.tree,waves.tree));
  CHECK(frozen.unchanged(source)&&!whole.score_memory.current()&&!waves.score_memory.current());
}
void keyed_compatibility_and_executor(storage_backend pool,genome_mode genomes) {
  memory_budget source_memory{uint64_t{16}<<20},controller{uint64_t{16}<<20};graph source{};error err{};
  CHECK(scored_spr_test::scored_fixture(source,{.memory=&source_memory,.storage=pool,.genomes=genomes},err));
  fitch_test::frozen frozen{source};slot slots[3]{};for(auto& s:slots)CHECK(initialize(s,source,pool,genomes));
  auto legacy=job(slots[0],12,pool,genomes,working_fitch_leaf_access::point);
  auto ignored=job(slots[1],12,pool,genomes,working_fitch_leaf_access::point);
  ignored.operation.rng_state=991; // Ignored unless continued is selected.
  auto continued=job(slots[2],12,pool,genomes,working_fitch_leaf_access::stream);
  continued.operation.rng_start=retained_spr_rng_start::continued;continued.operation.rng_state=scored_spr_seed(2718,12);
  CHECK(ogi_phylo::run_retained_spr(legacy)&&ogi_phylo::run_retained_spr(ignored)&&ogi_phylo::run_retained_spr(continued));
  for(size_t k=0;k<8;++k)CHECK(same_trial(legacy.trials[k],ignored.trials[k])&&same_trial(legacy.trials[k],continued.trials[k]));
  CHECK(same_tree(slots[0].tree,slots[1].tree)&&same_tree(slots[0].tree,slots[2].tree));
  // Reuse the prepared executor. Its job reset must retain BOTH continuation
  // fields; raw zero on an already edited tree must not silently become keyed.
  sampling_executor executor{};CHECK(executor.initialize(2,{.memory=&controller,.workers=2,
    .aggregate_owned_bytes=uint64_t{256}<<20},err));
  retained_spr_job jobs[]{job(slots[0],12,pool,genomes,working_fitch_leaf_access::stream),
    job(slots[1],13,pool,genomes,working_fitch_leaf_access::stream)};
  jobs[0].operation.rng_start=jobs[1].operation.rng_start=retained_spr_rng_start::continued;
  jobs[0].operation.rng_state=0;jobs[1].operation.rng_state=legacy.final_rng_state;
  sampling_spr_batch_metrics batch{};CHECK(executor.run_retained_spr(jobs,2,batch,err)&&batch.succeeded==2);
  CHECK(jobs[0].initial_rng_state==0&&jobs[0].trials[0].state_before==0&&jobs[0].final_rng_state);
  CHECK(jobs[1].initial_rng_state==legacy.final_rng_state&&jobs[1].operation.rng_state==legacy.final_rng_state);
  for(const auto& j:jobs)CHECK(j.operation.rng_start==retained_spr_rng_start::continued&&!j.working->trial_pending());
  CHECK(frozen.unchanged(source));
}
void invalid_policy_and_pending() {
  memory_budget source_memory{uint64_t{16}<<20},controller{uint64_t{16}<<20};graph source{};error err{};
  CHECK(scored_spr_test::scored_fixture(source,{.memory=&source_memory},err));fitch_test::frozen frozen{source};slot s{};
  CHECK(initialize(s,source,storage_backend::chain,genome_mode::shared));
  auto invalid=job(s,12,storage_backend::chain,genome_mode::shared,working_fitch_leaf_access::stream);
  invalid.operation.rng_start=static_cast<retained_spr_rng_start>(99);s.trials[0].state_before=777;
  unsigned char before[sizeof(s.trials)]{};memcpy(before,s.trials,sizeof(s.trials));
  const auto nodes=s.tree.node_slots(),edges=s.tree.edge_slots(),allocations=s.work_memory.allocation_count();
  CHECK(!ogi_phylo::run_retained_spr(invalid)&&invalid.problem.code==errc::invalid_graph&&invalid.status==sampling_job_status::failed);
  CHECK(!memcmp(before,s.trials,sizeof(s.trials))&&s.tree.node_slots()==nodes&&s.tree.edge_slots()==edges&&
    s.work_memory.allocation_count()==allocations&&!s.score_memory.current());
  sampling_executor executor{};CHECK(executor.initialize(1,{.memory=&controller,.workers=1,
    .aggregate_owned_bytes=uint64_t{128}<<20},err));
  invalid.status=sampling_job_status::pending;unsigned char preserved[sizeof(invalid)]{};
  memcpy(preserved,&invalid,sizeof(invalid));sampling_spr_batch_metrics batch{};
  CHECK(!executor.run_retained_spr(&invalid,1,batch,err)&&!batch.started&&!memcmp(&invalid,preserved,sizeof(invalid)));
  CHECK(!memcmp(before,s.trials,sizeof(s.trials))&&s.work_memory.allocation_count()==allocations);
  // An already pending foreign edit is rejected without resolving it or
  // consuming its token; no continuation/journal reset may bypass that guard.
  uint64_t state{};spr_trial_token edit{};spr_result move{};
  CHECK(s.tree.random_trial(state,1000,move,edit,err));
  auto pending=job(s,12,storage_backend::chain,genome_mode::shared,working_fitch_leaf_access::stream);
  pending.operation.rng_start=retained_spr_rng_start::continued;pending.operation.rng_state=state;
  CHECK(!ogi_phylo::run_retained_spr(pending)&&s.tree.trial_pending()&&!memcmp(before,s.trials,sizeof(s.trials)));
  CHECK(s.tree.rollback_trial(edit,err)&&s.tree.validate(err)&&frozen.unchanged(source));
  ogi::stop_source stop{};CHECK(stop.request_stop());
  auto cancelled=job(s,12,storage_backend::chain,genome_mode::shared,working_fitch_leaf_access::stream);
  cancelled.operation.rng_start=retained_spr_rng_start::continued;cancelled.operation.rng_state=0;
  const auto n=s.tree.node_slots(),e=s.tree.edge_slots();
  CHECK(!ogi_phylo::run_retained_spr(cancelled,stop.get_token())&&cancelled.status==sampling_job_status::cancelled&&
    !cancelled.query_count&&!cancelled.completed_trials&&cancelled.initial_rng_state==0&&cancelled.final_rng_state==0);
  CHECK(s.tree.node_slots()==n&&s.tree.edge_slots()==e&&!s.tree.trial_pending()&&!s.score_memory.current()&&frozen.unchanged(source));
}
void continued_query_failure_rolls_back() {
  memory_budget source_memory{uint64_t{16}<<20};graph source{};error err{};load_options options{.memory=&source_memory};
  CHECK(source.initialize({.nodes=6,.edges=5,.mutations=2,.alleles=2,.strings=5,.samples=4},options,err));
  for(uint64_t i=0;i<5;++i)source.strings[i]=uint8_t("Aabcd"[i]);source.reference_sequence={0,1};uint64_t at{};
  for(uint64_t n=1;n<6;++n) {
    if(n>=2){source.samples[n-2]={n-1,1};source.nodes[n].samples_begin=n-2;source.nodes[n].sample_count=1;}
    auto& edge=source.edges[n-1];edge={.parent=n==1?0:uint64_t{1},.child=n,.clade=n==1?0:n-2,.mutation_begin=at,.weight=float(n)};
    if(n==3||n==5){edge.mutation_count=1;source.mutations[at]={.position=1,.parent=0,.alleles_begin=at,.allele_count=1};source.alleles[at++]=1;}
  }
  CHECK(at==2&&finalize_graph(source,options,err));fitch_test::frozen frozen{source};
  constexpr working_fitch_leaf_access modes[]{working_fitch_leaf_access::point,working_fitch_leaf_access::stream};
  for(auto access:modes) {
    slot s{};CHECK(initialize(s,source,storage_backend::chain,genome_mode::shared));
    spr_node nodes[6]{};spr_edge edges[5]{};
    for(uint64_t i=0;i<6;++i)memcpy(nodes+i,&s.tree.node_at(i),sizeof(spr_node));
    for(uint64_t i=0;i<5;++i)memcpy(edges+i,&s.tree.edge_at(i),sizeof(spr_edge));
    auto failed=job(s,12,storage_backend::chain,genome_mode::shared,access);
    failed.operation.rng_start=retained_spr_rng_start::continued;failed.operation.rng_state=0;failed.options.max_nodes=6;
    CHECK(!ogi_phylo::run_retained_spr(failed)&&failed.status==sampling_job_status::failed&&failed.problem.code==errc::resource_limit);
    CHECK(failed.initial_rng_state==0&&failed.final_rng_state&&failed.query_count==2&&!failed.completed_trials);
    CHECK(s.tree.node_slots()==7&&!s.tree.node_at(6).active&&s.tree.live_node_count()==6&&!s.tree.trial_pending());
    for(uint64_t i=0;i<6;++i)CHECK(!memcmp(nodes+i,&s.tree.node_at(i),sizeof(spr_node)));
    for(uint64_t i=0;i<5;++i)CHECK(!memcmp(edges+i,&s.tree.edge_at(i),sizeof(spr_edge)));
    CHECK(s.tree.validate(err)&&!s.score_memory.current()&&frozen.unchanged(source));
  }
}
// Repeat a one-site strict-improvement fixture over many sites so a concurrent
// stop can encounter synchronous queries. The test observes only joined state,
// never races by polling the tree or non-atomic query/metric fields.
bool dense_fixture(graph& g,const load_options& o,error& err) {
  constexpr uint64_t sites=512,parents[]{__UINT64_MAX__,0,1,1,2,2,3,3};
  constexpr int32_t states[]{0,0,0,0,0,1,0,1};
  if(!g.initialize({.nodes=8,.edges=7,.mutations=sites*2,.alleles=sites*2,.strings=sites+4,.samples=4},o,err))return false;
  for(uint64_t p=0;p<sites;++p)g.strings[p]='A';g.reference_sequence={0,sites};uint64_t at{};
  for(uint64_t n=0;n<8;++n) {
    if(n>=4){g.strings[sites+n-4]=uint8_t('a'+n-4);g.samples[n-4]={sites+n-4,1};
      g.nodes[n].samples_begin=n-4;g.nodes[n].sample_count=1;}
    if(!n)continue;auto& edge=g.edges[n-1];edge={.parent=parents[n],.child=n,.clade=n==1?0:n%2,.mutation_begin=at,.weight=float(n)};
    if(states[n]!=states[parents[n]])for(uint64_t p=0;p<sites;++p) {
      g.mutations[at]={.position=int32_t(p+1),.parent=0,.alleles_begin=at,.allele_count=1};g.alleles[at++]=1;++edge.mutation_count;
    }
  }
  return at==sites*2&&finalize_graph(g,o,err);
}
struct stop_context {ogi::stop_source* stop{};bool go{};uint64_t delay{};};
void* stop_thread(void* pointer) {
  auto& context=*static_cast<stop_context*>(pointer);
  while(!ogi::atomic_load(&context.go,ogi::memory_order::acquire))sched_yield();
  timespec delay{0,long(context.delay)};nanosleep(&delay,nullptr);(void)context.stop->request_stop();return nullptr;
}
void cancellation_join() {
  memory_budget source_memory{uint64_t{32}<<20};graph source{};error err{};
  CHECK(dense_fixture(source,{.memory=&source_memory},err));fitch_test::frozen frozen{source};
  for(auto pool:fitch_test::pools)for(unsigned repeat=0;repeat<4;++repeat) {
    slot s{};CHECK(initialize(s,source,pool,genome_mode::shared,64));ogi::stop_source stop{};
    auto current=job(s,12,pool,genome_mode::shared,working_fitch_leaf_access::stream,64);
    current.operation.rng_start=retained_spr_rng_start::continued;current.operation.rng_state=0;
    stop_context context{&stop,false,uint64_t(repeat+1)*100000};pthread_t thread{};
    const bool created=pthread_create(&thread,nullptr,stop_thread,&context)==0;CHECK(created);if(!created)continue;
    ogi::atomic_store(&context.go,true,ogi::memory_order::release);
    const bool complete=ogi_phylo::run_retained_spr(current,stop.get_token());CHECK(pthread_join(thread,nullptr)==0);
    CHECK(current.status==(complete?sampling_job_status::succeeded:sampling_job_status::cancelled));
    CHECK(!s.tree.trial_pending()&&s.tree.validate(err)&&!s.score_memory.current()&&frozen.unchanged(source));
    CHECK(s.tree.metrics.trial_started==s.tree.metrics.trial_committed+s.tree.metrics.trial_rolled_back);
    CHECK(s.tree.metrics.trial_committed==current.accepted&&current.completed_trials==current.accepted+current.ties+current.worse);
  }
}
}
int main() {
  constexpr working_fitch_leaf_access access_modes[]{working_fitch_leaf_access::point,working_fitch_leaf_access::stream};
  for(auto pool:fitch_test::pools)for(auto genomes:fitch_test::modes) {
    keyed_compatibility_and_executor(pool,genomes);
    for(auto access:access_modes) {
      uninterrupted(pool,genomes,access,12,false);uninterrupted(pool,genomes,access,13,true);
    }
  }
  CHECK(improvements);invalid_policy_and_pending();continued_query_failure_rolls_back();cancellation_join();return failures?1:0;
}
