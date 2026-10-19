#include "scored_spr_fixture.hpp"
#include <ogi_phylo/retained_spr.hpp>
#include <ogi_phylo/sampling_view.hpp>

using namespace ogi_phylo;
namespace {
int failures{};
void check(bool value,int line){if(!value){printf("retained SPR assertion failed at %d\n",line);++failures;}}
#define CHECK(value) check(bool(value),__LINE__)
struct private_slot {
  memory_budget working_memory{uint64_t{16}<<20},score_memory{uint64_t{16}<<20};
  sampled_tree_view view{};working_tree working{};retained_spr_trial trials[8]{};
  graph projection{},output{};
};
retained_spr_trial expected_trials[2][4][8]{};
uint64_t expected_initial[2][4]{},expected_final[2][4]{},expected_ua[2][4]{},expected_rng[2][4]{};
bool same_move(const spr_result& a,const spr_result& b) {
  if(a.src!=b.src||a.dst!=b.dst||a.old_parent!=b.old_parent||a.old_destination_parent!=b.old_destination_parent||
      a.new_parent!=b.new_parent||a.bridge_child!=b.bridge_child||a.suppressed!=b.suppressed||
      a.removed_count!=b.removed_count||a.new_count!=b.new_count)return false;
  for(unsigned i=0;i<4;++i)if(a.removed_edges[i]!=b.removed_edges[i]||a.new_edges[i]!=b.new_edges[i])return false;
  return true;
}
bool same_trial(const retained_spr_trial& a,const retained_spr_trial& b) {
#define SAME(name) if(a.name!=b.name)return false
  SAME(state_before);SAME(state_after);SAME(attempts);SAME(invalid_proposals);SAME(incumbent_score);SAME(incumbent_ua_score);
  SAME(candidate_score);SAME(candidate_ua_score);SAME(accepted);SAME(node_slots);SAME(edge_slots);
  SAME(candidate_nodes);SAME(candidate_edges);SAME(retained_nodes);SAME(retained_edges);
#undef SAME
  return same_move(a.move,b.move);
}
void check_leaf_projection(const working_tree& tree,const working_fitch_metrics& m,working_fitch_leaf_access access) {
  CHECK(m.leaf_lookups==m.leaves*m.active_sites&&m.leaf_projection_ns+m.internal_dp_ns<=m.score_ns);
  if(access==working_fitch_leaf_access::stream&&m.active_sites) {
    uint64_t entries{};for(uint64_t n=0;n<tree.node_slots();++n) {
      const auto& node=tree.node_at(n);if(node.active&&node.kind==node_kind::leaf)entries+=node.genome.count;
    }
    CHECK(!m.leaf_point_lookups&&m.leaf_cursor_initializations==m.leaves&&m.leaf_cursor_entries==entries);
    CHECK(m.leaf_cursor_advances==entries+m.leaves&&m.leaf_cursor_capacity>=m.leaves&&m.leaf_cursor_record_bytes);
    CHECK(m.leaf_cursor_workspace_bytes==m.leaf_cursor_capacity*m.leaf_cursor_record_bytes&&m.workspace_bytes>=m.leaf_cursor_workspace_bytes);
  } else {
    CHECK(m.leaf_point_lookups==m.leaf_lookups&&!m.leaf_cursor_initializations&&!m.leaf_cursor_advances&&
      !m.leaf_cursor_entries&&!m.leaf_cursor_record_bytes&&!m.leaf_cursor_capacity&&!m.leaf_cursor_workspace_bytes);
  }
}
void identity(storage_backend pool,genome_mode genomes,retained_spr_mode mode,uint32_t workers,bool reference=false,
              working_fitch_leaf_access leaf_access=working_fitch_leaf_access::point) {
  memory_budget source_memory{uint64_t{16}<<20},controller{uint64_t{16}<<20};
  {
    graph source{};error err{};CHECK(scored_spr_test::scored_fixture(source,{.memory=&source_memory},err));
    tree_sampler sampler{};CHECK(sampler.initialize(source,{.memory=&source_memory},err));fitch_test::frozen frozen{source};
    private_slot slots[4]{};sampling_job samples[4]{};spr_merge_job initialization[4]{};retained_spr_job jobs[4]{};
    sampling_executor executor{};CHECK(executor.initialize(4,{.memory=&controller,.workers=workers,
      .aggregate_owned_bytes=uint64_t{256}<<20},err));
    const auto roots=controller.current(),root_allocations=controller.allocation_count();const auto geometry=executor.metrics();
    for(size_t i=0;i<4;++i) {
      auto& s=slots[i];samples[i]={.id=12+i,.options={.memory=&s.working_memory,.storage=pool,.genomes=genomes},
        .view=&s.view,.mode=sampling_output_mode::source_view,.consume=true};
      initialization[i]={.sample=samples+i,.working=&s.working};
    }
    sampling_batch_metrics sampled{};sampling_spr_batch_metrics initialized{},batch{};
    CHECK(executor.run(sampler,1979,samples,4,sampled,err));
    spr_merge_options prepare{};prepare.spr.moves=0;prepare.capacity.additional_node_slots=16;
    CHECK(executor.run_spr_merge(sampler,prepare,initialization,4,initialized,err));
    for(size_t i=0;i<4;++i)CHECK(initialization[i].completed_moves==0&&slots[i].working.metrics.planned_additional_node_slots==16);
    for(unsigned wave=0;wave<2;++wave) {
      for(size_t i=0;i<4;++i) {
        auto& s=slots[i];jobs[i]={.id=12+i,.working=&s.working,.memory=&s.score_memory,
          .options={.memory=&s.score_memory,.storage=pool,.genomes=genomes},.algorithm={.tile_sites=3},
          .mode=mode,.leaf_access=leaf_access,.trials=s.trials,.trial_capacity=8};
      }
      CHECK(executor.run_retained_spr(jobs,4,batch,err));
      CHECK(batch.started&&batch.submitted==4&&batch.succeeded==4&&!batch.failed&&!batch.cancelled&&batch.workers_used==workers);
      CHECK(controller.current()==roots&&controller.allocation_count()==root_allocations);
      CHECK(executor.metrics().control_bytes==geometry.control_bytes&&executor.metrics().frame_bytes==geometry.frame_bytes);
      for(size_t i=0;i<4;++i) {
        const auto& j=jobs[i];auto& s=slots[i];CHECK(j.status==sampling_job_status::succeeded&&j.completed_trials==8&&j.query_count==9&&j.leaf_access==leaf_access);
        CHECK(j.accepted+j.ties+j.worse==8&&j.final_score<=j.initial.score&&!s.working.trial_pending());
        CHECK(j.initial_score_ns+j.trials_ns+j.validation_ns<=j.total_ns&&j.total_ns);
        CHECK(s.working.validate(err)&&!s.score_memory.current());
        if(mode==retained_spr_mode::direct)check_leaf_projection(s.working,j.initial.direct,leaf_access);
        CHECK(s.working.metrics.trial_started==uint64_t(wave+1)*8&&
          s.working.metrics.trial_committed+s.working.metrics.trial_rolled_back==uint64_t(wave+1)*8);
        uint64_t score=j.initial.score,ua=j.initial.ua_score,state=j.initial_rng_state;
        for(uint64_t k=0;k<8;++k) {
          const auto& t=j.trials[k];CHECK(t.state_before==state&&t.incumbent_score==score&&t.incumbent_ua_score==ua);
          CHECK(t.attempts&&t.invalid_proposals+1==t.attempts&&t.accepted==(t.candidate_score<score));
          CHECK(t.node_slots==j.initial_node_slots+k+1&&t.candidate_nodes&&t.candidate_edges+1==t.candidate_nodes);
          CHECK(t.query.score==t.candidate_score&&t.query.ua_score==t.candidate_ua_score);
          if(t.accepted){score=t.candidate_score;ua=t.candidate_ua_score;}
          state=t.state_after;
          if(reference)expected_trials[wave][i][k]=t;else CHECK(same_trial(t,expected_trials[wave][i][k]));
          if(mode==retained_spr_mode::direct) {
            check_leaf_projection(s.working,t.query.direct,leaf_access);
            CHECK(t.query.direct.dp_passes==1&&!t.query.copy_delta&&!t.query.snapshot_ns&&!t.query.verification_ns&&!t.query.initialize_ns);
            CHECK(!t.query.projection_planned_bytes&&!t.query.output_planned_bytes);
          } else CHECK(t.query.reassignment.dp_passes==2&&t.query.validation.score==t.candidate_score&&
            t.query.validation.ua_score==t.candidate_ua_score&&t.query.projection_planned_bytes&&t.query.output_planned_bytes);
        }
        CHECK(score==j.final_score&&ua==j.final_ua_score&&state==j.final_rng_state);
        if(reference){expected_initial[wave][i]=j.initial.score;expected_final[wave][i]=j.final_score;
          expected_ua[wave][i]=j.final_ua_score;expected_rng[wave][i]=j.final_rng_state;}
        else CHECK(j.initial.score==expected_initial[wave][i]&&j.final_score==expected_final[wave][i]&&
          j.final_ua_score==expected_ua[wave][i]&&j.final_rng_state==expected_rng[wave][i]);
      }
      // One chosen owned publication only, after all trajectories joined, on
      // the SAME prepared runtime; compare the scalar scores independently.
      working_fitch_job publication[4]{};
      for(size_t i=0;i<4;++i){auto& s=slots[i];publication[i]={.id=12+i,.input=&s.working,.memory=&s.score_memory,
        .options={.memory=&s.score_memory,.storage=pool,.genomes=genomes},.algorithm={.tile_sites=3},
        .mode=working_fitch_mode::snapshot,.projection=&s.projection,.output=&s.output};}
      CHECK(executor.run_working_fitch(publication,4,batch,err));
      for(size_t i=0;i<4;++i) {
        auto& s=slots[i];CHECK(publication[i].score==jobs[i].final_score&&publication[i].ua_score==jobs[i].final_ua_score);
        memory_budget oracle_memory{uint64_t{1}<<20};buffer<int32_t> assignment{oracle_memory};uint64_t score{},ua{};
        CHECK(fitch_test::oracle(s.projection,assignment,score,ua,err));CHECK(score==jobs[i].final_score&&ua==jobs[i].final_ua_score);
        s.output.~graph();::new(static_cast<void*>(&s.output))graph{};
        s.projection.~graph();::new(static_cast<void*>(&s.projection))graph{};CHECK(!s.score_memory.current());
      }
      CHECK(frozen.unchanged(source));
    }
    executor.stop();CHECK(!executor.run_retained_spr(jobs,4,batch,err)&&!batch.started);
  }
  CHECK(!source_memory.current()&&!controller.current());
}
void guards(bool cancel,retained_spr_mode mode,bool multiple=false,
            working_fitch_leaf_access leaf_access=working_fitch_leaf_access::point) {
  memory_budget source_memory{uint64_t{16}<<20},controller{uint64_t{16}<<20};graph source{};error err{};
  CHECK(scored_spr_test::scored_fixture(source,{.memory=&source_memory},err));tree_sampler sampler{};
  CHECK(sampler.initialize(source,{.memory=&source_memory},err));fitch_test::frozen frozen{source};
  private_slot slots[4]{};sampling_job samples[4]{};spr_merge_job initialization[4]{};retained_spr_job jobs[4]{};
  ogi::stop_source stop{};sampling_executor executor{};CHECK(executor.initialize(4,{.memory=&controller,.workers=4,
    .aggregate_owned_bytes=uint64_t{256}<<20,.cancellation=stop.get_token()},err));
  for(size_t i=0;i<4;++i){auto& s=slots[i];samples[i]={.id=12+i,.options={.memory=&s.working_memory},.view=&s.view,.mode=sampling_output_mode::source_view};
    initialization[i]={.sample=samples+i,.working=&s.working};
    jobs[i]={.id=12+i,.working=&s.working,.memory=&s.score_memory,.options={.memory=&s.score_memory},.mode=mode,.leaf_access=leaf_access,.trials=s.trials,.trial_capacity=8};}
  sampling_batch_metrics sampling{};sampling_spr_batch_metrics batch{};spr_merge_options init{};
  init.spr.moves=0;init.capacity.additional_node_slots=8;
  CHECK(executor.run(sampler,1979,samples,4,sampling,err));CHECK(executor.run_spr_merge(sampler,init,initialization,4,batch,err));
  jobs[0].copy_delta=777;const auto original=jobs[0];
  auto rejected=[&]{unsigned char before[sizeof(jobs)]{};memcpy(before,jobs,sizeof(jobs));
    CHECK(!executor.run_retained_spr(jobs,4,batch,err)&&!batch.started);CHECK(!memcmp(before,jobs,sizeof(jobs)));};
  jobs[1].id=12;rejected();jobs[1].id=13;
  jobs[1].working=jobs[0].working;rejected();jobs[1].working=&slots[1].working;
  jobs[1].trials=jobs[0].trials;rejected();jobs[1].trials=slots[1].trials;
  jobs[1].memory=jobs[0].memory;jobs[1].options.memory=jobs[1].memory;rejected();jobs[1].memory=&slots[1].score_memory;jobs[1].options.memory=jobs[1].memory;
  jobs[0].working=reinterpret_cast<working_tree*>(jobs);rejected();jobs[0]=original;
  jobs[0].trials=reinterpret_cast<retained_spr_trial*>(jobs);rejected();jobs[0]=original;
  jobs[0].memory=&source_memory;jobs[0].options.memory=jobs[0].memory;rejected();jobs[0]=original;
  jobs[0].memory=&slots[1].working_memory;jobs[0].options.memory=jobs[0].memory;rejected();jobs[0]=original;
  jobs[0].trial_capacity=__SIZE_MAX__;rejected();jobs[0]=original;
  jobs[0].trial_capacity=7;rejected();jobs[0]=original;
  jobs[0].operation.trials=0;rejected();jobs[0]=original;
  jobs[0].operation.attempts=0;rejected();jobs[0]=original;
  jobs[0].algorithm.tile_sites=0;rejected();jobs[0]=original;
  jobs[0].leaf_access=static_cast<working_fitch_leaf_access>(99);rejected();
  auto invalid_access=jobs[0];CHECK(!ogi_phylo::run_retained_spr(invalid_access)&&invalid_access.problem.code==errc::invalid_graph);
  jobs[0]=original;
  jobs[0].mode=retained_spr_mode::snapshot;jobs[0].leaf_access=working_fitch_leaf_access::stream;rejected();
  invalid_access=jobs[0];CHECK(!ogi_phylo::run_retained_spr(invalid_access)&&invalid_access.problem.code==errc::invalid_graph);
  CHECK(!slots[0].working.trial_pending()&&!slots[0].score_memory.current());jobs[0]=original;
  jobs[0].options.max_nodes=slots[0].working.live_node_count()-1;rejected();jobs[0]=original;
  jobs[0].status=sampling_job_status::succeeded;rejected();jobs[0]=original;
  spr_trial_token pending{};spr_result proposed{};uint64_t state=scored_spr_seed(2718,12);
  CHECK(slots[0].working.random_trial(state,1000,proposed,pending,err));rejected();CHECK(slots[0].working.rollback_trial(pending,err));
  auto direct_alias=jobs[0];direct_alias.working=reinterpret_cast<working_tree*>(&direct_alias);
  CHECK(!ogi_phylo::run_retained_spr(direct_alias)&&direct_alias.status==sampling_job_status::failed);
  void* held{};
  if(multiple){jobs[0].id=99;jobs[1].id=3;jobs[1].algorithm.max_active_sites=0;}
  if(cancel)CHECK(stop.request_stop());else{auto& m=slots[0].score_memory;held=m.allocate(size_t(m.limit()-m.current()-32),err);CHECK(held);}
  CHECK(!executor.run_retained_spr(jobs,4,batch,err)&&batch.started);
  if(cancel){CHECK(batch.cancelled==4&&!batch.succeeded&&!batch.failed);
    for(const auto& j:jobs)CHECK(j.status==sampling_job_status::cancelled&&!j.query_count&&!j.completed_trials);}
  else {
    CHECK(batch.failed==(multiple?2:1)&&batch.succeeded==(multiple?2:3)&&!batch.cancelled);
    CHECK(jobs[0].status==sampling_job_status::failed&&err.code==errc::resource_limit);
    if(multiple)CHECK(jobs[1].status==sampling_job_status::failed&&err.message==jobs[1].problem.message);
    for(size_t i=multiple?2:1;i<4;++i)CHECK(jobs[i].status==sampling_job_status::succeeded&&jobs[i].completed_trials==8);
    slots[0].score_memory.deallocate(held);
  }
  for(const auto& s:slots)CHECK(!s.working.trial_pending()&&s.working.validate(err));CHECK(frozen.unchanged(source));
}
void exhaustion_and_shared_input() {
  error err{};memory_budget source_memory{uint64_t{16}<<20},working_memory{uint64_t{16}<<20},scoring{uint64_t{16}<<20};
  graph source{};CHECK(scored_spr_test::single_leaf(source,{.memory=&source_memory},err));
  working_tree working{};CHECK(working.initialize(source,{.memory=&working_memory},err,{.additional_node_slots=8}));
  retained_spr_trial trials[8]{};retained_spr_job job{.id=12,.working=&working,.memory=&scoring,
    .options={.memory=&scoring},.trials=trials,.trial_capacity=8};
  CHECK(!ogi_phylo::run_retained_spr(job)&&job.status==sampling_job_status::failed&&job.exhausted==1&&
    job.query_count==1&&!job.completed_trials&&!working.trial_pending()&&working.live_node_count()==2);
  CHECK(working.validate(err)&&!scoring.current());
  working_tree shared{};CHECK(shared.initialize(source,{.memory=&source_memory},err));
  retained_spr_job invalid{.id=12,.working=&shared,.memory=&scoring,.options={.memory=&scoring},.trials=trials,.trial_capacity=8};
  const auto live=source_memory.current(),allocations=source_memory.allocation_count(),copies=source_memory.tracked_copy_bytes();
  CHECK(!ogi_phylo::run_retained_spr(invalid)&&invalid.problem.code==errc::invalid_graph);
  CHECK(source_memory.current()==live&&source_memory.allocation_count()==allocations&&source_memory.tracked_copy_bytes()==copies);
}
bool boundary_fixture(graph& g,const load_options& options,error& err) {
  constexpr int32_t states[6][2]{{1,3},{0,0},{0,0},{1,0},{0,3},{1,3}};
  if(!g.initialize({.nodes=6,.edges=5,.mutations=6,.alleles=6,.strings=6,.samples=4},options,err))return false;
  for(uint64_t i=0;i<6;++i)g.strings[i]=uint8_t("AAabcd"[i]);g.reference_sequence={0,2};uint64_t at{};
  for(uint64_t i=0;i<6;++i){g.nodes[i].source_id=int64_t(71*i);
    if(i>=2){g.samples[i-2]={i,1};g.nodes[i].samples_begin=i-2;g.nodes[i].sample_count=1;}
    if(!i)continue;const auto parent=i==1?uint64_t{0}:uint64_t{1};
    auto& e=g.edges[i-1];e={.source_id=int64_t(i+700),.parent=parent,.child=i,.clade=i==1?0:i-2,
      .mutation_begin=at,.weight=i==1?-0.0f:float(i)};
    for(uint64_t p=0;p<2;++p)if(states[parent][p]!=states[i][p]) {
      g.mutations[at]={.position=int32_t(p+1),.parent=states[parent][p],.alleles_begin=at,.allele_count=1};
      g.alleles[at++]=states[i][p];++e.mutation_count;
    }
  }
  return at==6&&finalize_graph(g,options,err);
}
// A dense-by-reference four-state cost oracle, independently respecting the
// ACTUAL inherited UA rather than assuming the reference is the boundary.
bool fixed_oracle(const working_tree& tree,uint64_t& score,uint64_t& ua,error& err) {
  memory_budget scratch{uint64_t{1}<<20};buffer<uint64_t> order{scratch},costs{scratch};
  if(!order.push(tree.root(),err)||!costs.resize(size_t(tree.node_slots()*4),err))return false;
  for(size_t head=0;head<order.size();++head)for(auto e=tree.node_at(order[head]).first_child;e!=spr_no_id;e=tree.edge_at(e).next)
    if(!order.push(tree.edge_at(e).child,err))return false;
  auto base=[&](uint64_t id,int32_t position,int32_t& value) {
    bool present{};const auto& source=*tree.source();
    if(!source.genome_storage.lookup(tree.node_at(id).genome,position,present,value,err))return false;
    if(!present)value=fitch_test::reference(source.strings[source.reference_sequence.offset+uint64_t(position-1)]);return true;
  };
  score=ua=0;
  for(uint64_t p=1;p<=tree.source()->reference_sequence.size;++p) {
    for(size_t at=order.size();at-- >0;) {
      const auto id=order[at];const auto& n=tree.node_at(id);
      for(uint64_t b=0;b<4;++b) {
        uint64_t value{};
        if(n.kind==node_kind::leaf){int32_t leaf{};if(!base(id,int32_t(p),leaf))return false;value=uint64_t(uint64_t(leaf)!=b)*1000000000;}
        else for(auto e=n.first_child;e!=spr_no_id;e=tree.edge_at(e).next) {
          const auto child=tree.edge_at(e).child;uint64_t best=__UINT64_MAX__;
          for(uint64_t c=0;c<4;++c){const auto option=costs[size_t(child*4+c)]+uint64_t(b!=c);if(option<best)best=option;}value+=best;
        }
        costs[size_t(id*4+b)]=value;
      }
    }
    int32_t boundary{};if(!base(tree.root(),int32_t(p),boundary))return false;
    score+=costs[size_t(tree.root()*4+uint64_t(boundary))];
    for(auto e=tree.node_at(tree.root()).first_child;e!=spr_no_id;e=tree.edge_at(e).next) {
      const auto child=tree.edge_at(e).child;uint64_t best=__UINT64_MAX__;
      for(uint64_t b=0;b<4;++b)if(costs[size_t(child*4+b)]<best)best=costs[size_t(child*4+b)];
      ua+=uint64_t(costs[size_t(child*4+uint64_t(boundary))]!=best);
    }
  }
  return true;
}
void fixed_boundaries_and_candidate_failure(storage_backend pool,genome_mode genomes) {
  memory_budget source_memory{uint64_t{16}<<20},controller{uint64_t{16}<<20},oracle_memory{uint64_t{16}<<20};
  graph source{};private_slot slots[3]{};working_tree oracle{};error err{};
  {
    memory_budget seed_memory{uint64_t{4}<<20},view_memory{uint64_t{4}<<20};storage_pool seed_pool{};genome_store seed{};genome_handle boundary{};
    CHECK(seed_pool.initialize(seed_memory,pool,err)&&seed.initialize(seed_memory,seed_pool,genomes,err));
    constexpr genome_entry entries[]{{1,1},{2,3}};CHECK(seed.from_entries(entries,2,boundary,err));
    load_options source_options{.memory=&source_memory,.storage=pool,.genomes=genomes,.root_boundary={&seed,boundary}};
    CHECK(boundary_fixture(source,source_options,err));tree_sampler sampler{};
    source_options.root_boundary={&source.genome_storage,source.nodes[source.root].genome};
    CHECK(sampler.initialize(source,source_options,err));sampled_tree_view view{};sampling_metrics sampled{};
    CHECK(sampler.sample_view(1979,12,view,{.memory=&view_memory,.storage=pool,.genomes=genomes},sampled,err));
    for(auto& s:slots)CHECK(s.working.initialize(view,{.memory=&s.working_memory,.storage=pool,.genomes=genomes},err,{.additional_node_slots=8}));
    CHECK(oracle.initialize(view,{.memory=&oracle_memory,.storage=pool,.genomes=genomes},err,{.additional_node_slots=9}));
  } // The foreign boundary store, sampler, view and selection budget are DEAD.
  fitch_test::frozen frozen{source};uint64_t initial_score{},initial_ua{};CHECK(fixed_oracle(oracle,initial_score,initial_ua,err));
  sampling_executor executor{};CHECK(executor.initialize(3,{.memory=&controller,.workers=2,.aggregate_owned_bytes=uint64_t{256}<<20},err));
  retained_spr_job jobs[3]{};sampling_spr_batch_metrics batch{};
  for(size_t i=0;i<3;++i) {
    auto& s=slots[i];jobs[i]={.id=12,.working=&s.working,.memory=&s.score_memory,
      .options={.memory=&s.score_memory,.storage=pool,.genomes=genomes},
      .mode=i==2?retained_spr_mode::snapshot:retained_spr_mode::direct,
      .leaf_access=i==1?working_fitch_leaf_access::stream:working_fitch_leaf_access::point,.trials=s.trials,.trial_capacity=8};
    CHECK(executor.run_retained_spr(jobs+i,1,batch,err));CHECK(jobs[i].initial.score==initial_score&&jobs[i].initial.ua_score==initial_ua);
  }
  for(uint64_t k=0;k<8;++k) {
    const auto& t=jobs[0].trials[k];CHECK(same_trial(t,jobs[1].trials[k])&&same_trial(t,jobs[2].trials[k]));
    check_leaf_projection(slots[0].working,t.query.direct,working_fitch_leaf_access::point);
    check_leaf_projection(slots[1].working,jobs[1].trials[k].query.direct,working_fitch_leaf_access::stream);
    spr_trial_token token{};spr_result move{};CHECK(oracle.begin_trial(t.move.src,t.move.dst,move,token,err));CHECK(same_move(move,t.move));
    uint64_t score{},ua{};CHECK(fixed_oracle(oracle,score,ua,err));CHECK(score==t.candidate_score&&ua==t.candidate_ua_score);
    CHECK(t.accepted?oracle.commit_trial(token,err):oracle.rollback_trial(token,err));
    CHECK(oracle.live_node_count()==t.retained_nodes&&oracle.live_edge_count()==t.retained_edges);
  }
  working_fitch_job publications[3]{};
  for(size_t i=0;i<3;++i){auto& s=slots[i];publications[i]={.id=i,.input=&s.working,.memory=&s.score_memory,
    .options={.memory=&s.score_memory,.storage=pool,.genomes=genomes},.mode=working_fitch_mode::snapshot,.projection=&s.projection,.output=&s.output};}
  CHECK(executor.run_working_fitch(publications,3,batch,err));
  CHECK(publications[0].score==jobs[0].final_score&&publications[0].ua_score==jobs[0].final_ua_score&&
    publications[1].score==jobs[1].final_score&&publications[1].ua_score==jobs[1].final_ua_score&&
    publications[2].score==jobs[2].final_score&&publications[2].ua_score==jobs[2].final_ua_score);
  for(size_t i=1;i<3;++i) {
    CHECK(fitch_test::payload(slots[0].output,slots[i].output));
    for(uint64_t n=0;n<slots[0].output.nodes.size();++n)for(int32_t p=1;p<=2;++p)
      CHECK(fitch_test::base(slots[0].output,n,p)==fitch_test::base(slots[i].output,n,p));
  }
  CHECK(frozen.unchanged(source));

  // An initial legal star is admitted/scored, but its first nonsuppressing
  // valid candidate has N+1 nodes and fails the per-query cap. No hooks/threads.
  memory_budget cap_work{uint64_t{16}<<20},cap_score{uint64_t{16}<<20};working_tree capped{};
  CHECK(capped.initialize(source,{.memory=&cap_work,.storage=pool,.genomes=genomes,
    .root_boundary={&source.genome_storage,source.nodes[source.root].genome}},err,{.additional_node_slots=8}));
  spr_node before_nodes[6]{};spr_edge before_edges[5]{};
  for(uint64_t n=0;n<6;++n)memcpy(before_nodes+n,&capped.node_at(n),sizeof(spr_node));
  for(uint64_t e=0;e<5;++e)memcpy(before_edges+e,&capped.edge_at(e),sizeof(spr_edge));
  constexpr retained_spr_mode modes[]{retained_spr_mode::direct,retained_spr_mode::direct,retained_spr_mode::snapshot};
  constexpr working_fitch_leaf_access accesses[]{working_fitch_leaf_access::point,working_fitch_leaf_access::stream,working_fitch_leaf_access::point};
  for(unsigned i=0;i<3;++i) {
    const auto node_slots=capped.node_slots(),edge_slots=capped.edge_slots();retained_spr_trial trials[8]{};
    retained_spr_job failed{.id=12,.working=&capped,.memory=&cap_score,
      .options={.memory=&cap_score,.storage=pool,.genomes=genomes,.max_nodes=6},.mode=modes[i],.leaf_access=accesses[i],.trials=trials,.trial_capacity=8};
    CHECK(!ogi_phylo::run_retained_spr(failed)&&failed.status==sampling_job_status::failed&&failed.problem.code==errc::resource_limit);
    CHECK(failed.query_count==2&&!failed.completed_trials&&failed.initial.score==initial_score&&!capped.trial_pending());
    CHECK(capped.node_slots()==node_slots+1&&capped.edge_slots()>edge_slots&&capped.live_node_count()==6&&capped.live_edge_count()==5);
    for(uint64_t n=0;n<6;++n)CHECK(!memcmp(before_nodes+n,&capped.node_at(n),sizeof(spr_node)));
    for(uint64_t e=0;e<5;++e)CHECK(!memcmp(before_edges+e,&capped.edge_at(e),sizeof(spr_edge)));
    for(uint64_t n=6;n<capped.node_slots();++n)CHECK(!capped.node_at(n).active);
    for(uint64_t e=5;e<capped.edge_slots();++e)CHECK(!capped.edge_at(e).active);
    CHECK(capped.validate(err)&&!cap_score.current()&&frozen.unchanged(source));
  }
}
}
int main() {
  identity(storage_backend::chain,genome_mode::shared,retained_spr_mode::snapshot,1,true);
  constexpr storage_backend pools[]{storage_backend::chain,storage_backend::cdra};
  constexpr genome_mode genomes[]{genome_mode::shared,genome_mode::copied};
  constexpr retained_spr_mode modes[]{retained_spr_mode::direct,retained_spr_mode::snapshot};
  constexpr uint32_t workers[]{1,4};
  for(auto pool:pools)for(auto genome:genomes)for(auto mode:modes)for(auto workers_:workers)identity(pool,genome,mode,workers_);
  for(auto pool:pools)for(auto genome:genomes)for(auto workers_:workers)
    identity(pool,genome,retained_spr_mode::direct,workers_,false,working_fitch_leaf_access::stream);
  for(auto mode:modes){guards(false,mode);guards(true,mode);guards(false,mode,true);}
  guards(false,retained_spr_mode::direct,false,working_fitch_leaf_access::stream);
  guards(true,retained_spr_mode::direct,false,working_fitch_leaf_access::stream);
  guards(false,retained_spr_mode::direct,true,working_fitch_leaf_access::stream);
  for(auto pool:pools)for(auto genome:genomes)fixed_boundaries_and_candidate_failure(pool,genome);
  exhaustion_and_shared_input();return failures?1:0;
}
