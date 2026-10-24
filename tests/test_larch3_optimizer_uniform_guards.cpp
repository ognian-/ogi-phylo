#include "counted_sampling_guard_fixture.hpp"
#include "fitch_fixture.hpp"
#include "automatic_rounds_drift_fixture.hpp"
#include <ogi_phylo/larch3.hpp>
#include <ogi_phylo/save_native.hpp>
#include <ogi_phylo/spr_merge.hpp>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
using namespace ogi_phylo;
namespace cg=counted_guard_test;namespace fc=final_context_test;namespace dt=automatic_rounds_drift_test;
namespace {
constexpr uint64_t mib=uint64_t{1}<<20;using policy=minimum_sampling_policy;using scope=tree_count_scope;using domain=tree_sampling_domain;
using report_type=larch3::resident_merger_auto_rounds_report;int failures{};
void check(bool v,int line){if(!v){fprintf(stderr,"optimizer uniform guard at %d\n",line);++failures;}}
#define CHECK(v) check(bool(v),__LINE__)
#define REQUIRE(v) do{if(!(v)){check(false,__LINE__);return;}}while(false)
struct ledger{uint64_t current,peak,allocations,copies,scratch,scratch_peak;};
ledger observe(const memory_budget& m){return {m.current(),m.peak(),m.allocation_count(),m.tracked_copy_bytes(),m.scratch_current(),m.scratch_peak()};}
bool same(ledger a,ledger b){return a.current==b.current&&a.peak==b.peak&&a.allocations==b.allocations&&a.copies==b.copies&&a.scratch==b.scratch&&a.scratch_peak==b.scratch_peak;}
load_options graph_options(memory_budget& memory){return {.memory=&memory,.storage=storage_backend::cdra,.workers=1,.max_nodes=1024,.max_edges=4096};}
larch3::workspace_options options(){larch3::workspace_options o{};o.storage=storage_backend::cdra;o.workers=4;o.max_nodes=1024;o.max_edges=4096;
  o.max_search_nodes=1024;o.max_search_leaves=256;o.aggregate_bytes=512*mib;o.merge_bytes=32*mib;o.controller_bytes=o.output_bytes=16*mib;
  o.working_bytes=o.seed_bytes=o.score_bytes=8*mib;return o;}
larch3::automatic_round_options normal(){larch3::automatic_round_options n{};n.selection.switch_after=100;n.selection.min_leaves=2;n.selection.max_leaves=256;
  n.selection.radius=2;n.selection.pair_cap=64;n.sample_seed=1979;n.max_iterations=2;n.patience=1;n.source_bytes=n.initial_tree_bytes=16*mib;
  n.radii.scoring.query_bytes=0;n.sampling_domain=domain::all_uniform;return n;}
fc::model constant(){fc::model m{};m.nodes=6;for(unsigned n=1;n<6;++n)m.state[n][0]=1;m.name[3]='c';m.name[4]='a';m.name[5]='b';
  fc::add(m,0,1,0,-0.0f);fc::add(m,1,2,0,2);fc::add(m,1,3,1,3);fc::add(m,2,4,0,4);fc::add(m,2,5,1,5);return m;}
bool setup(larch3::workspace& w,const char* path,larch3::merger_handle& h,error& e){larch3::object_handle raw{};larch3::resident_merger_begin_report b{};
  return w.load("raw",path,raw,e)&&w.begin_merger("builder",raw,h,b,e)&&w.drop_graph(raw,e);}
void released(const report_type& r){const auto& c=r.last.last.common;CHECK(!r.initial_source.current_bytes&&!r.last.refresh_source.current_bytes&&!c.controller.current_bytes);
  for(unsigned i=0;i<4;++i)CHECK(!r.initial_trees[i].current_bytes&&!c.extracted[i].current_bytes&&!c.working[i].current_bytes&&!c.assigned[i].current_bytes&&!r.last.last.query[i].current_bytes);}
// One good AAA star (cost0, one tree) versus64 independent CAA/GAA pairs
// (cost192,2^64 trees). Distinct genomes/partitions survive canonical MERGE.
bool binary_nonoptimal(graph& g,const load_options& o,error& e){constexpr uint64_t leaf=130,star=258,nodes=259,edges=514,mutations=384;
  if(!g.initialize({.nodes=nodes,.edges=edges,.mutations=mutations,.alleles=mutations,.strings=515,.samples=128},o,e))return false;
  g.strings[0]=g.strings[1]=g.strings[2]='A';g.reference_sequence={0,3};for(uint64_t n=0;n<nodes;++n)g.nodes[n].source_id=int64_t(n);
  for(uint64_t i=0;i<128;++i){const auto at=3+4*i;g.strings[at]='L';g.strings[at+1]=uint8_t('0'+i/100);g.strings[at+2]=uint8_t('0'+i/10%10);g.strings[at+3]=uint8_t('0'+i%10);
    g.samples[i]={at,4};auto& n=g.nodes[leaf+i];n.samples_begin=i;n.sample_count=1;n.compat_sample_present=true;n.compat_sample=g.samples[i];}
  uint64_t edge_id{},mutation_id{};const auto state=[](uint64_t n){return n>=2&&n<leaf?int32_t(1+(n-2)%2):0;};
  const auto add=[&](uint64_t p,uint64_t c,uint64_t clade){const auto id=edge_id++;auto& a=g.edges[id];a={.source_id=int64_t(id),.parent=p,.child=c,.clade=clade,.mutation_begin=mutation_id,.weight=id?float(id):-0.0f};
    if(state(p)!=state(c)){g.mutations[mutation_id]={.position=1,.parent=state(p),.reference=0,.has_reference=true,.alleles_begin=mutation_id,.allele_count=1};g.alleles[mutation_id++]=state(c);a.mutation_count=1;}};
  add(0,1,0);add(0,star,0);for(uint64_t i=0;i<64;++i){add(1,2+2*i,i);add(1,3+2*i,i);}
  for(uint64_t i=0;i<64;++i)for(uint64_t a=0;a<2;++a){add(2+2*i+a,leaf+2*i,0);add(2+2*i+a,leaf+2*i+1,1);}
  for(uint64_t i=0;i<128;++i)add(star,leaf+i,i);return edge_id==edges&&mutation_id==mutations&&finalize_graph(g,o,e);}
void family(size_t choices,bool nonoptimal){memory_budget survivor_memory{16*mib},scratch{16*mib};graph survivor{};error e{};
  {memory_budget source_memory{32*mib},minimum_memory{16*mib},all_memory{16*mib},view_memory{16*mib};graph source{};
    REQUIRE(cg::emit(choices,nonoptimal,source,graph_options(source_memory),e)&&validate_semantics(source,graph_options(scratch),e));fitch_test::frozen frozen{source};
    minimum_mutation_plan minimum{},all{};minimum_mutation_report old{},r{};
    REQUIRE(minimum.initialize(source,graph_options(minimum_memory),policy::full_minimum_trees,old,e));
    CHECK(old.count_scope==scope::minimum&&!old.all_trees&&minimum.all_trees()==0&&old.minimum_trees==(nonoptimal?1:uint64_t{1}<<63)&&!old.minimum_mutations);
    // Invalid policy/scope pairs are rejected before report or owners change.
    struct bad{policy p;scope s;};const bad invalid[]{{policy::local_edges,scope::minimum},{policy::full_minimum_trees,scope::all},
      {policy::full_minimum_trees,scope::none},{static_cast<policy>(255),scope::all},{policy::local_edges,static_cast<scope>(255)}};
    for(auto q:invalid){r.all_trees=77;unsigned char bytes[sizeof r]{};memcpy(bytes,&r,sizeof r);auto before=observe(all_memory);
      CHECK(!all.initialize(source,graph_options(all_memory),q.p,q.s,r,e)&&e.code==errc::invalid_graph&&!memcmp(bytes,&r,sizeof r)&&
        !all.usable()&&same(before,observe(all_memory))&&frozen.unchanged(source));}
    {memory_budget tiny{1};minimum_mutation_plan failed{};CHECK(!failed.initialize(source,graph_options(tiny),policy::local_edges,scope::all,r,e)&&
      e.code==errc::resource_limit&&r.attempted&&!r.prepared&&!failed.usable()&&!tiny.current()&&frozen.unchanged(source));}
    {memory_budget stopped_memory{16*mib};minimum_mutation_plan stopped{};ogi::stop_source stop{};REQUIRE(stop.request_stop());
      CHECK(!stopped.initialize(source,graph_options(stopped_memory),policy::local_edges,scope::all,r,e,stop.get_token())&&r.attempted&&r.cancelled&&!r.prepared&&
        !r.dp_nodes&&!r.count_nodes&&!stopped_memory.current()&&!stopped.usable());}
    const bool overflow=choices==64;const auto accepted=all.initialize(source,graph_options(all_memory),policy::local_edges,scope::all,r,e);
    if(overflow){CHECK(!accepted&&e.code==errc::overflow&&r.count_scope==scope::all&&r.attempted&&!r.prepared&&!r.minimum_trees&&!r.all_trees&&
        r.count_payload_bytes&&!all.usable()&&!all.source()&&!all.memory()&&!all_memory.current()&&frozen.unchanged(source));
      tree_sampler rejected{};CHECK(!rejected.initialize(all,domain::all_uniform,e)&&!rejected.usable());
      REQUIRE(all.initialize(source,graph_options(all_memory),r,e));CHECK(all.count_scope()==scope::none&&!all.all_trees()&&!r.count_payload_bytes);
      tree_sampler old_sampler{};REQUIRE(old_sampler.initialize(minimum,e));sampling_metrics m{};REQUIRE(old_sampler.sample(1979,12,survivor,graph_options(survivor_memory),m,e));
      CHECK(cg::all_a(survivor,choices,scratch,e));
    }else{REQUIRE(accepted);const auto expected=(uint64_t{1}<<63)+uint64_t(nonoptimal);
      CHECK(all.all_trees()==expected&&r.all_trees==expected&&r.count_scope==scope::all&&!r.minimum_trees&&!all.minimum_trees()&&!r.minimum_mutations&&
        r.count_payload_bytes&&r.payload_bytes&&r.budget_current_bytes==all_memory.current()&&all_memory.current()>=r.count_payload_bytes+r.payload_bytes);
      tree_sampler sampler{},local{},wrong{};CHECK(!wrong.initialize(minimum,domain::all_uniform,e)&&e.code==errc::invalid_graph&&!wrong.usable());
      REQUIRE(sampler.initialize(all,domain::all_uniform,e)&&local.initialize(all,domain::all_local,e));CHECK(!sampler.minimum_policy()&&sampler.sampling_domain()==domain::all_uniform&&
        sampler.sampling_policy()==policy::local_edges&&sampler.preparation_memory()==&all_memory&&!local.preparation_memory());
      auto before=observe(all_memory);CHECK(!sampler.initialize(all,domain::all_local,e)&&sampler.sampling_domain()==domain::all_uniform&&sampler.preparation_memory()==&all_memory&&same(before,observe(all_memory)));
      sampled_tree_view view{};sampling_metrics m{};REQUIRE(sampler.sample_view(1979,12,view,graph_options(view_memory),m,e)&&sampler.verify_view(view,graph_options(scratch),e));
      sampling_validation_metrics v{};CHECK(!local.verify_view(view,graph_options(scratch),e,&v)&&e.code==errc::invalid_graph&&!v.nodes);
      REQUIRE(sampler.materialize_view(view,survivor,graph_options(survivor_memory),m,e)&&sampler.verify(survivor,graph_options(scratch),e));
      sampling_consumer_metrics c{};CHECK(consume_sample(survivor,c,e)&&c.leaves==choices&&!c.genome_entries&&c.mutations<=uint64_t(nonoptimal)&&frozen.unchanged(source));
    }
  }CHECK(validate_semantics(survivor,graph_options(scratch),e)&&validate_semantics_dense(survivor,graph_options(scratch),e));
  CHECK(!scratch.current());}
void native_admission(unsigned place){memory_budget source_memory{32*mib},controller{16*mib},third{16*mib};graph source{};error e{};
  REQUIRE(cg::emit(3,false,source,graph_options(source_memory),e));auto* plan_memory=place==0?&controller:place==1?&source_memory:&third;
  minimum_mutation_plan plan{};minimum_mutation_report preparation{};REQUIRE(plan.initialize(source,graph_options(*plan_memory),policy::local_edges,scope::all,preparation,e));
  tree_sampler sampler{};REQUIRE(sampler.initialize(plan,domain::all_uniform,e));CHECK(plan.all_trees()==8&&!sampler.minimum_policy()&&sampler.preparation_memory()==plan_memory);
  fitch_test::frozen frozen{source};memory_budget memories[2]{memory_budget{16*mib},memory_budget{16*mib}};graph output{};sampled_tree_view view{};sampling_job jobs[2]{};
  for(unsigned i=0;i<2;++i){jobs[i].id=12+i;jobs[i].options=graph_options(memories[i]);}jobs[0].output=&output;jobs[1].view=&view;jobs[1].mode=sampling_output_mode::source_view;
  sampling_batch_options b{.memory=&controller,.workers=4,.aggregate_owned_bytes=128*mib};sampling_batch_metrics r{};
  if(place==2){auto before=observe(third);CHECK(!sample_batch(sampler,1979,jobs,2,b,r,e)&&e.code==errc::invalid_graph&&same(before,observe(third))&&
      !output.memory&&!view.usable()&&jobs[0].status==sampling_job_status::pending&&jobs[1].status==sampling_job_status::pending&&frozen.unchanged(source));return;}
  jobs[0].options.memory=plan_memory;CHECK(!sample_batch(sampler,1979,jobs,2,b,r,e)&&e.code==errc::invalid_graph&&!output.memory&&!view.usable()&&frozen.unchanged(source));jobs[0].options.memory=&memories[0];
  sampling_executor_plan geometry{};REQUIRE(sampling_executor::requirements(2,b,geometry,e));const auto expected=source_memory.current()+controller.current()+32*mib+geometry.owned_bytes;
  b.aggregate_owned_bytes=expected-1;CHECK(!sample_batch(sampler,1979,jobs,2,b,r,e)&&e.code==errc::resource_limit&&!output.memory&&!view.usable()&&frozen.unchanged(source));
  b.aggregate_owned_bytes=expected;REQUIRE(sample_batch(sampler,1979,jobs,2,b,r,e));CHECK(r.succeeded==2&&r.aggregate_reserved_bytes==expected&&
    jobs[0].sampling.rng_draws==3&&jobs[1].sampling.rng_draws==3&&view.usable()&&output.nodes.size()==8&&output.edges.size()==7&&frozen.unchanged(source));
  memory_budget scratch{16*mib};CHECK(sampler.verify_view(view,graph_options(scratch),e)&&cg::all_a(output,3,scratch,e));}
void retained_view_admission(){memory_budget source_memory{32*mib},controller{16*mib},other{16*mib},private_memory{16*mib};graph source{};error e{};
  REQUIRE(fc::emit(constant(),source,graph_options(source_memory),e));minimum_mutation_plan plan{};minimum_mutation_report prep{};
  REQUIRE(plan.initialize(source,graph_options(controller),policy::local_edges,scope::all,prep,e));tree_sampler sampler{};
  REQUIRE(sampler.initialize(plan,domain::all_uniform,e));sampled_tree_view view{};sampling_job sample{.id=12,.options=graph_options(private_memory),.view=&view,.mode=sampling_output_mode::source_view};
  sampling_executor good{},bad{};sampling_batch_options b{.memory=&controller,.workers=1,.aggregate_owned_bytes=128*mib};sampling_batch_metrics sampled{};
  REQUIRE(good.initialize(1,b,e)&&good.run(sampler,1979,&sample,1,sampled,e)&&view.usable());b.memory=&other;REQUIRE(bad.initialize(1,b,e));
  working_tree work{};spr_merge_job job{.sample=&sample,.working=&work};job.allocation_delta=777;unsigned char saved[sizeof job]{};memcpy(saved,&job,sizeof job);
  spr_merge_options op{};op.spr.moves=0;op.spr.attempts=1;sampling_spr_batch_metrics r{};const auto before=observe(controller);fitch_test::frozen frozen{source};
  // ALL is not minimum-filtered, but its borrowed count table is still an
  // admitted owner. Here that table belongs to neither SOURCE nor executor.
  CHECK(!bad.run_spr_merge(sampler,op,&job,1,r,e)&&e.code==errc::invalid_graph&&!r.started&&
    !memcmp(&job,saved,sizeof job)&&job.status==sampling_job_status::pending&&job.allocation_delta==777&&!work.usable()&&same(before,observe(controller))&&frozen.unchanged(source));}
void cheap(const char* path){memory_budget main{64*mib};error e{};ogi::stop_source stop{};auto o=options();o.cancellation=stop.get_token();
  {larch3::workspace w{main,o};larch3::merger_handle h{};REQUIRE(setup(w,path,h,e));auto n=normal();const auto before=observe(main);report_type r{};
    n.sampling_domain=static_cast<domain>(255);CHECK(!w.collect_merger_auto_rounds(h,12,1,n,r,e)&&e.code==errc::invalid_graph&&strstr(e.message,"invalid tree sampling domain")&&
      !r.initial.snapshot.attempted&&!r.attempted_iterations&&!r.public_add_attempts&&same(before,observe(main)));released(r);
    n.sampling_domain=domain::all_uniform;n.sampling_policy=policy::full_minimum_trees;
    CHECK(!w.collect_merger_auto_rounds(h,12,1,n,r,e)&&e.code==errc::invalid_graph&&strstr(e.message,"requires local edges and disabled drift")&&
      !r.initial.snapshot.attempted&&!r.attempted_iterations&&!r.public_add_attempts&&same(before,observe(main)));released(r);
    n.sampling_policy=policy::local_edges;larch3::automatic_drift_options d{};d.enabled=true;d.objective_source_bytes=16*mib;
    d.walk={3,64,1,2718,0,0};d.fanout={2,64,1};larch3::resident_merger_auto_drift_report extended{};
    CHECK(!w.collect_merger_auto_rounds(h,12,1,n,d,extended,e)&&e.code==errc::invalid_graph&&strstr(e.message,"requires local edges and disabled drift")&&
      !extended.rounds.initial.snapshot.attempted&&!extended.attempted_drifts&&!extended.objective.attempted&&same(before,observe(main)));released(extended.rounds);
    d.enabled=false;d.walk.radius=0;d.max_attempts=0;d.fanout_radius=static_cast<larch3::fanout_radius_policy>(255);n.max_iterations=1;
    REQUIRE(w.collect_merger_auto_rounds(h,12,1,n,d,extended,e));CHECK(extended.rounds.completed&&extended.rounds.operation.sampling_domain==domain::all_uniform&&
      extended.rounds.initial.preparation.count_scope==scope::all&&extended.rounds.initial.preparation.all_trees==1&&
      !extended.rounds.initial.preparation.minimum_trees&&!extended.attempted_drifts&&!extended.objective.attempted);released(extended.rounds);
    auto stopped=observe(main);REQUIRE(stop.request_stop());CHECK(!w.collect_merger_auto_rounds(h,12,1,n,r,e)&&r.cancelled&&!r.initial.snapshot.attempted&&
      !r.attempted_iterations&&!r.public_add_attempts&&same(stopped,observe(main)));released(r);
  }CHECK(!main.current());}
void aliases_and_slots(const char* path){memory_budget old_memory{64*mib},main{64*mib};error e{};
  {larch3::workspace old{old_memory,options()},fresh{main,options()};larch3::merger_handle x{},h{};REQUIRE(setup(old,path,x,e)&&setup(fresh,path,h,e));auto n=normal();
    n.sampling_domain=domain::minimum_records;report_type control{},r{};REQUIRE(old.collect_merger_auto_rounds(x,12,2,n,control,e));
    larch3::object_handle held[16]{};for(unsigned i=0;i<16;++i){char name[24]{};snprintf(name,sizeof name,"held%u",i);REQUIRE(fresh.load(name,path,held[i],e));}
    r.before.handle=h;r.start=12;r.count=2;r.operation=normal();const auto current=main.current(),reservation=fresh.reserved_bytes();
    REQUIRE(fresh.collect_merger_auto_rounds(r.before.handle,r.start,size_t(r.count),r.operation,r,e));
    CHECK(r.completed&&r.completed_iterations==2&&r.public_add_attempts==4&&r.merge.graphs_added==5&&r.best_observed_objective==1&&r.idle_iterations==1&&
      r.reserved_bytes==240*mib&&r.reserved_bytes==control.reserved_bytes&&r.caller_report_bytes==sizeof r&&fresh.object_count()==16&&
      main.current()==current&&fresh.reserved_bytes()==reservation&&r.initial.preparation.count_scope==scope::all&&r.initial.preparation.all_trees==1&&
      !r.initial.preparation.minimum_trees&&r.initial.preparation.count_payload_bytes&&control.initial.preparation.count_scope==scope::none&&
      !control.initial.preparation.all_trees&&!control.initial.preparation.count_payload_bytes&&r.status.nodes==control.status.nodes&&r.status.edges==control.status.edges);
    for(unsigned i=0;i<2;++i)CHECK(r.iterations[i].initial_sampled_mutations[0]==1&&r.iterations[i].initial_sampled_mutations[1]==1&&
      r.iterations[i].initial_score[0]==1&&r.iterations[i].initial_score[1]==1&&r.iterations[i].observed_pre_iteration_objective==1&&
      r.iterations[i].reserved_bytes==240*mib&&r.iterations[i].initial_count_scope==scope::all&&r.iterations[i].initial_all_trees==1&&
      !r.iterations[i].initial_minimum_trees&&r.iterations[i].initial_count_payload_bytes);
    released(control);released(r);
  }CHECK(!old_memory.current()&&!main.current());}
void held_boundary(const char* path,bool enough){auto o=options();o.aggregate_bytes=184*mib-!enough;memory_budget main{64*mib};error e{};
  {larch3::workspace w{main,o};larch3::merger_handle h{};REQUIRE(setup(w,path,h,e));auto n=normal();n.max_iterations=1;
    const auto before=observe(main);report_type r{};CHECK(w.collect_merger_auto_rounds(h,12,1,n,r,e)==enough&&r.reserved_bytes==184*mib);
    if(enough)CHECK(r.completed&&r.initial.preparation.count_scope==scope::all&&r.initial.preparation.all_trees==1&&r.initial.preparation.count_payload_bytes);
    else CHECK(e.code==errc::resource_limit&&!r.initial.snapshot.attempted&&!r.public_add_attempts&&same(before,observe(main)));released(r);
  }CHECK(!main.current());}
void private_failure(const char* path,bool tree_quota){memory_budget main{64*mib};error e{};
  {larch3::workspace w{main,options()};larch3::merger_handle h{};REQUIRE(setup(w,path,h,e));auto n=normal();
    if(tree_quota)n.initial_tree_bytes=1;else n.source_bytes=1;report_type r{};
    CHECK(!w.collect_merger_auto_rounds(h,12,1,n,r,e)&&e.code==errc::resource_limit&&r.initial.attempted&&r.initial.snapshot.attempted&&
      !r.iterations[0].collector_entered&&!r.public_add_attempts&&!r.completed_iterations&&!r.objective_observed&&!r.best_observed_objective&&
      !r.idle_iterations&&r.merge.graphs_added==1&&r.status.phase==larch3::merger_phase::ready);
    if(tree_quota)CHECK(r.initial.snapshot.complete&&r.initial.preparation.prepared&&r.initial.preparation.count_scope==scope::all&&r.initial.preparation.all_trees==1&&
      r.initial.preparation.count_payload_bytes&&r.initial.sampling.submitted==1&&!r.initial.complete);
    else CHECK(!r.initial.snapshot.complete&&!r.initial.preparation.attempted&&!r.initial.sampling.submitted);released(r);
  }CHECK(!main.current());}
void canonical_overflow(const char* path){memory_budget main{64*mib},scratch{16*mib};error e{};
  {larch3::workspace w{main,options()};larch3::merger_handle h{};REQUIRE(setup(w,path,h,e));larch3::object_handle prior{};
    larch3::resident_merger_prepared_publish_report p{};REQUIRE(w.publish_merger_prepared("prior",h,prior,p,e));const auto* old=w.graph_view(prior,e);REQUIRE(old);
    CHECK(old->nodes.size()==259&&old->edges.size()==514&&old->mutations.size()==384);
    {minimum_mutation_plan minimum{};minimum_mutation_report prep{};REQUIRE(minimum.initialize(*old,graph_options(scratch),policy::full_minimum_trees,prep,e));
      CHECK(!prep.minimum_mutations&&prep.minimum_trees==1&&prep.count_scope==scope::minimum&&!prep.all_trees);}
    fitch_test::frozen frozen{*old};auto n=normal();n.max_iterations=1;report_type r{};
    CHECK(!w.collect_merger_auto_rounds(h,12,1,n,r,e)&&e.code==errc::overflow&&r.initial.attempted&&r.initial.snapshot.complete&&
      r.initial.snapshot.nodes==259&&r.initial.snapshot.edges==514&&r.initial.preparation.attempted&&!r.initial.preparation.prepared&&
      r.initial.preparation.count_scope==scope::all&&!r.initial.preparation.all_trees&&!r.initial.preparation.minimum_trees&&r.initial.preparation.count_payload_bytes&&
      r.iterations[0].initial_count_scope==scope::all&&!r.iterations[0].initial_all_trees&&
      r.iterations[0].initial_count_payload_bytes==r.initial.preparation.count_payload_bytes&&!r.initial.sampling.submitted&&
      !r.iterations[0].collector_entered&&!r.public_add_attempts&&!r.completed_iterations&&!r.objective_observed&&!r.best_observed_objective&&!r.idle_iterations&&
      r.merge.graphs_added==1&&r.merge.add_calls==1&&r.status.phase==larch3::merger_phase::ready&&frozen.unchanged(*old));released(r);
    larch3::resident_merger_retire_report retired{};REQUIRE(w.retire_merger(h,retired,e));CHECK(frozen.unchanged(*old)&&validate_semantics(*old,graph_options(scratch),e));
  }CHECK(!main.current()&&!scratch.current());}
void refresh_prefix(const char* path){memory_budget main{64*mib},scratch{16*mib};error e{};
  {larch3::workspace w{main,options()};larch3::merger_handle h{};REQUIRE(setup(w,path,h,e));larch3::object_handle prior{};
    larch3::resident_merger_prepared_publish_report initial{};REQUIRE(w.publish_merger_prepared("prior",h,prior,initial,e));const auto* old=w.graph_view(prior,e);REQUIRE(old);fitch_test::frozen frozen{*old};
    auto n=normal();n.max_iterations=1;n.radii.max_stages=2;n.radii.refresh_whole=true;n.radii.refresh_seed=1979;n.radii.refresh_source_bytes=1;report_type r{};
    // INITIAL has two one-completion worlds; ALL and local CDFs coincide.
    // Key1979/id1 selects DEAAA, then R2 candidate6 imports baseline+4->7.
    CHECK(!w.collect_merger_auto_rounds(h,1,1,n,r,e)&&e.code==errc::resource_limit&&r.initial.complete&&r.initial.preparation.minimum_mutations==5&&
      r.initial.preparation.count_scope==scope::all&&r.initial.preparation.all_trees==2&&r.initial.preparation.count_payload_bytes&&
      r.iterations[0].initial_count_scope==scope::all&&r.iterations[0].initial_all_trees==2&&r.iterations[0].initial_sampled_mutations[0]==5&&
      r.iterations[0].initial_score[0]==4&&r.iterations[0].collector_entered&&!r.iterations[0].completed&&r.public_add_attempts==2&&r.baseline_added==1&&
      r.alternatives_added==1&&r.completed_stages==1&&r.last.refresh_attempts==1&&!r.last.refresh_completed&&r.last.last_refresh.snapshot.attempted&&
      !r.last.last_refresh.snapshot.complete&&!r.last.last_refresh.preparation.attempted&&!r.completed_iterations&&!r.objective_observed&&
      !r.best_observed_objective&&!r.idle_iterations&&r.status.phase==larch3::merger_phase::ready&&r.merge.graphs_added==3&&r.merge.add_calls==3&&frozen.unchanged(*old));released(r);
    larch3::object_handle out{};larch3::resident_merger_prepared_publish_report p{};larch3::resident_merger_retire_report retired{};
    REQUIRE(w.publish_merger_prepared("prefix",h,out,p,e)&&w.retire_merger(h,retired,e));const auto* a=w.graph_view(out,e);REQUIRE(a);
    CHECK(frozen.unchanged(*old)&&a->nodes.size()==17&&a->edges.size()==26&&a->mutations.size()==18&&validate_semantics(*a,graph_options(scratch),e)&&validate_semantics_dense(*a,graph_options(scratch),e));
  }CHECK(!main.current()&&!scratch.current());}
} // namespace
int main(){char directory[]="/tmp/ogi-optimizer-uniform-guards-XXXXXX";if(!mkdtemp(directory))return 1;char paths[3][512]{};
  for(unsigned i=0;i<3;++i){snprintf(paths[i],sizeof paths[i],"%s/source%u.pb",directory,i);memory_budget source{32*mib},writer{16*mib};graph a{};error e{};
    const bool made=i==0?fc::emit(constant(),a,{.memory=&source},e):i==1?binary_nonoptimal(a,graph_options(source),e):dt::ac::ct::emit(a,{.memory=&source},e);
    if(!made||!save_native(a,paths[i],writer,e))return 1;}
  family(63,false);family(63,true);family(64,true);for(unsigned i=0;i<3;++i)native_admission(i);retained_view_admission();
  cheap(paths[0]);aliases_and_slots(paths[0]);held_boundary(paths[0],false);held_boundary(paths[0],true);
  private_failure(paths[0],false);private_failure(paths[0],true);canonical_overflow(paths[1]);refresh_prefix(paths[2]);
  for(auto path:paths)CHECK(!unlink(path));CHECK(!rmdir(directory));if(!failures)puts("optimizer uniform guards pass: exact ALL64 counts, overflow, borrowed plan admission, aliases/full16,184/240MiB and real accepted-prefix quota failure");return failures?1:0;}
