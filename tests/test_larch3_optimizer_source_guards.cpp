#include "uniform_minimum_fixture.hpp"
#include "automatic_rounds_drift_fixture.hpp"
#include <ogi_phylo/larch3.hpp>
#include <ogi_phylo/sampling_view.hpp>
#include <ogi_phylo/save_native.hpp>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
using namespace ogi_phylo;
namespace ut=uniform_minimum_test;namespace fc=final_context_test;namespace dt=automatic_rounds_drift_test;
namespace {
constexpr uint64_t mib=uint64_t{1}<<20;using domain=tree_sampling_domain;using report_type=larch3::resident_merger_auto_rounds_report;
int failures{};void check(bool v,int line){if(!v){fprintf(stderr,"optimizer source guard at %d\n",line);++failures;}}
#define CHECK(v) check(bool(v),__LINE__)
#define REQUIRE(v) do{if(!(v)){check(false,__LINE__);return;}}while(false)
struct ledger{uint64_t current,peak,allocations,copies,scratch,scratch_peak;};
ledger observe(const memory_budget& m){return {m.current(),m.peak(),m.allocation_count(),m.tracked_copy_bytes(),m.scratch_current(),m.scratch_peak()};}
bool same(ledger a,ledger b){return a.current==b.current&&a.peak==b.peak&&a.allocations==b.allocations&&a.copies==b.copies&&a.scratch==b.scratch&&a.scratch_peak==b.scratch_peak;}
larch3::workspace_options options(){larch3::workspace_options o{};o.storage=storage_backend::cdra;o.workers=4;o.max_nodes=512;o.max_edges=2048;
  o.max_search_nodes=512;o.max_search_leaves=256;o.aggregate_bytes=512*mib;o.merge_bytes=32*mib;o.controller_bytes=o.output_bytes=16*mib;
  o.working_bytes=o.seed_bytes=o.score_bytes=8*mib;return o;}
larch3::automatic_round_options normal(){larch3::automatic_round_options n{};n.selection.switch_after=100;n.selection.min_leaves=2;n.selection.max_leaves=256;
  n.selection.radius=2;n.selection.pair_cap=64;n.sample_seed=1979;n.max_iterations=2;n.patience=1;n.source_bytes=n.initial_tree_bytes=16*mib;
  n.radii.scoring.query_bytes=0;return n;}
fc::model constant(){fc::model m{};m.nodes=6;for(unsigned n=1;n<6;++n)m.state[n][0]=1;m.name[3]='c';m.name[4]='a';m.name[5]='b';
  fc::add(m,0,1,0,-0.0f);fc::add(m,1,2,0,2);fc::add(m,1,3,1,3);fc::add(m,2,4,0,4);fc::add(m,2,5,1,5);return m;}
bool setup(larch3::workspace& w,const char* path,larch3::merger_handle& h,error& e){larch3::object_handle raw{};larch3::resident_merger_begin_report b{};
  return w.load("raw",path,raw,e)&&w.begin_merger("builder",raw,h,b,e)&&w.drop_graph(raw,e);}
void released(const report_type& r){const auto& c=r.last.last.common;CHECK(!r.initial_source.current_bytes&&!r.last.refresh_source.current_bytes&&!c.controller.current_bytes);
  for(unsigned i=0;i<4;++i)CHECK(!r.initial_trees[i].current_bytes&&!c.extracted[i].current_bytes&&!c.working[i].current_bytes&&!c.assigned[i].current_bytes&&!r.last.last.query[i].current_bytes);}
void native_contract(){memory_budget source_memory{32*mib},controller{16*mib},output_memory{16*mib},scratch{16*mib};error e{};
  {graph source{},owned{};REQUIRE(ut::emit(ut::variant::four,source,{.memory=&source_memory},e));tree_sampler all{};
    {minimum_mutation_plan unready{},counted{};minimum_mutation_report prep{};tree_sampler fresh{};
      CHECK(!fresh.initialize(unready,domain::all_local,e)&&e.code==errc::invalid_graph&&!fresh.usable());
      REQUIRE(counted.initialize(source,{.memory=&controller},minimum_sampling_policy::full_minimum_trees,prep,e));CHECK(prep.minimum_trees==4&&prep.count_payload_bytes);
      const auto source_before=observe(source_memory),before=observe(controller);fitch_test::frozen frozen{source};
      CHECK(!fresh.initialize(counted,static_cast<domain>(255),e)&&e.code==errc::invalid_graph&&!fresh.usable()&&same(before,observe(controller))&&same(source_before,observe(source_memory)));
      REQUIRE(all.initialize(counted,domain::all_local,e));CHECK(all.usable()&&all.source()==&source&&!all.minimum_policy()&&all.sampling_policy()==minimum_sampling_policy::local_edges&&!all.preparation_memory());
      tree_sampler old{},explicit_min{};REQUIRE(old.initialize(counted,e)&&explicit_min.initialize(counted,domain::minimum_records,e));
      CHECK(old.source()==&source&&old.minimum_policy()&&old.preparation_memory()==&controller&&old.sampling_policy()==minimum_sampling_policy::full_minimum_trees&&
        explicit_min.minimum_policy()&&explicit_min.sampling_policy()==old.sampling_policy());
      CHECK(!old.initialize(counted,domain::all_local,e)&&e.code==errc::invalid_graph&&old.minimum_policy()&&old.preparation_memory()==&controller);
      CHECK(!old.initialize(counted,static_cast<domain>(255),e)&&e.code==errc::invalid_graph&&old.minimum_policy()&&same(before,observe(controller))&&frozen.unchanged(source));
    }CHECK(!controller.current());
    // all_local retains the validated SOURCE, not the retired cost/count plan.
    CHECK(!all.preparation_memory()&&!all.minimum_policy());sampled_tree_view view{};sampling_metrics selection{},materialization{};
    REQUIRE(all.sample_view(1979,0,view,{.memory=&scratch},selection,e)&&all.verify_view(view,{.memory=&scratch},e));
    REQUIRE(all.materialize_view(view,owned,{.memory=&output_memory},materialization,e)&&all.verify(owned,{.memory=&scratch},e));
    CHECK(selection.selected_nodes==owned.nodes.size()&&selection.selected_edges==owned.edges.size()&&selection.selected_mutations==0&&owned.mutations.size()==0&&
      selection.selection_signature==materialization.selection_signature);
    memory_budget tiny{1};graph partial{};sampling_metrics failed{};CHECK(!all.sample(1979,0,partial,{.memory=&tiny},failed,e)&&e.code==errc::resource_limit&&all.usable());
    // This is a true private-quota failure, without asserting its internal stage.
  }CHECK(!source_memory.current()&&!controller.current()&&!output_memory.current()&&!scratch.current());}
void cheap(const char* path){memory_budget main{64*mib};error e{};ogi::stop_source stop{};auto o=options();o.cancellation=stop.get_token();
  {larch3::workspace w{main,o};larch3::merger_handle h{};REQUIRE(setup(w,path,h,e));auto n=normal();const auto before=observe(main);report_type r{};
    n.sampling_domain=static_cast<domain>(255);CHECK(!w.collect_merger_auto_rounds(h,12,1,n,r,e)&&e.code==errc::invalid_graph&&strstr(e.message,"invalid tree sampling domain")&&
      !r.initial.snapshot.attempted&&!r.attempted_iterations&&!r.public_add_attempts&&same(before,observe(main)));released(r);
    n.sampling_domain=domain::all_local;n.sampling_policy=minimum_sampling_policy::full_minimum_trees;
    CHECK(!w.collect_merger_auto_rounds(h,12,1,n,r,e)&&e.code==errc::invalid_graph&&strstr(e.message,"requires local edges and disabled drift")&&
      !r.initial.snapshot.attempted&&!r.attempted_iterations&&!r.public_add_attempts&&same(before,observe(main)));released(r);
    n.sampling_policy=minimum_sampling_policy::local_edges;larch3::automatic_drift_options d{};d.enabled=true;d.objective_source_bytes=16*mib;
    d.walk={3,64,1,2718,0,0};d.fanout={2,64,1};larch3::resident_merger_auto_drift_report extended{};
    CHECK(!w.collect_merger_auto_rounds(h,12,1,n,d,extended,e)&&e.code==errc::invalid_graph&&strstr(e.message,"requires local edges and disabled drift")&&
      !extended.rounds.initial.snapshot.attempted&&!extended.attempted_drifts&&!extended.objective.attempted&&same(before,observe(main)));released(extended.rounds);
    d.enabled=false;d.walk.radius=0;d.max_attempts=0;d.fanout_radius=static_cast<larch3::fanout_radius_policy>(255);n.max_iterations=1;
    REQUIRE(w.collect_merger_auto_rounds(h,12,1,n,d,extended,e));CHECK(extended.rounds.completed&&extended.rounds.operation.sampling_domain==domain::all_local&&
      !extended.attempted_drifts&&!extended.objective.attempted);released(extended.rounds);
    auto stopped=observe(main);REQUIRE(stop.request_stop());CHECK(!w.collect_merger_auto_rounds(h,12,1,n,r,e)&&r.cancelled&&!r.initial.snapshot.attempted&&
      !r.attempted_iterations&&!r.public_add_attempts&&same(stopped,observe(main)));released(r);
  }CHECK(!main.current());}
void default_aliases(const char* path){memory_budget old_memory{64*mib},main{64*mib};error e{};
  {larch3::workspace old{old_memory,options()},fresh{main,options()};larch3::merger_handle x{},h{};REQUIRE(setup(old,path,x,e)&&setup(fresh,path,h,e));auto n=normal();
    CHECK(n.sampling_domain==domain::minimum_records);report_type control{},r{};REQUIRE(old.collect_merger_auto_rounds(x,12,2,n,control,e));
    larch3::object_handle held[16]{};for(unsigned i=0;i<16;++i){char name[24]{};snprintf(name,sizeof name,"held%u",i);REQUIRE(fresh.load(name,path,held[i],e));}
    r.before.handle=h;r.start=12;r.count=2;r.operation=n;r.operation.sampling_domain=domain::all_local;auto current=main.current(),reservation=fresh.reserved_bytes();
    REQUIRE(fresh.collect_merger_auto_rounds(r.before.handle,r.start,size_t(r.count),r.operation,r,e));
    CHECK(r.completed&&r.completed_iterations==2&&r.public_add_attempts==4&&r.merge.graphs_added==5&&r.best_observed_objective==1&&r.idle_iterations==1&&
      r.reserved_bytes==240*mib&&r.reserved_bytes==control.reserved_bytes&&r.caller_report_bytes==sizeof r&&fresh.object_count()==16&&
      main.current()==current&&fresh.reserved_bytes()==reservation&&r.initial.preparation.minimum_mutations==1&&!r.initial.preparation.count_payload_bytes&&
      r.initial.preparation.policy==minimum_sampling_policy::local_edges&&r.status.nodes==control.status.nodes&&r.status.edges==control.status.edges);
    for(unsigned i=0;i<2;++i){CHECK(r.iterations[i].initial_sampled_mutations[0]==1&&r.iterations[i].initial_sampled_mutations[1]==1&&
      r.iterations[i].initial_score[0]==1&&r.iterations[i].initial_score[1]==1&&r.iterations[i].observed_pre_iteration_objective==1&&
      r.iterations[i].reserved_bytes==240*mib&&!r.iterations[i].initial_count_payload_bytes);}
    released(control);released(r);
  }CHECK(!old_memory.current()&&!main.current());}
void held_boundary(const char* path,bool enough){auto o=options();o.aggregate_bytes=184*mib-!enough;memory_budget main{64*mib};error e{};
  {larch3::workspace w{main,o};larch3::merger_handle h{};REQUIRE(setup(w,path,h,e));auto n=normal();n.max_iterations=1;n.sampling_domain=domain::all_local;
    auto before=observe(main);report_type r{};CHECK(w.collect_merger_auto_rounds(h,12,1,n,r,e)==enough&&r.reserved_bytes==184*mib);
    if(enough)CHECK(r.completed&&r.initial.preparation.minimum_mutations==1&&r.iterations[0].initial_sampled_mutations[0]==1&&!r.initial.preparation.count_payload_bytes);
    else CHECK(e.code==errc::resource_limit&&!r.initial.snapshot.attempted&&!r.public_add_attempts&&same(before,observe(main)));released(r);
  }CHECK(!main.current());}
void private_failure(const char* path,bool tree_quota){memory_budget main{64*mib};error e{};
  {larch3::workspace w{main,options()};larch3::merger_handle h{};REQUIRE(setup(w,path,h,e));auto n=normal();n.sampling_domain=domain::all_local;
    if(tree_quota)n.initial_tree_bytes=1;else n.source_bytes=1;report_type r{};
    CHECK(!w.collect_merger_auto_rounds(h,12,1,n,r,e)&&e.code==errc::resource_limit&&r.initial.attempted&&r.initial.snapshot.attempted&&
      !r.iterations[0].collector_entered&&!r.public_add_attempts&&!r.completed_iterations&&!r.objective_observed&&!r.best_observed_objective&&
      !r.idle_iterations&&r.merge.graphs_added==1&&r.status.phase==larch3::merger_phase::ready);
    if(tree_quota)CHECK(r.initial.snapshot.complete&&r.initial.preparation.prepared&&r.initial.preparation.policy==minimum_sampling_policy::local_edges&&
      !r.initial.preparation.count_payload_bytes&&r.initial.sampling.submitted==1&&!r.initial.complete);
    else CHECK(!r.initial.snapshot.complete&&!r.initial.preparation.attempted&&!r.initial.sampling.submitted);released(r);
  }CHECK(!main.current());}
void proper_fixed(const char* path){memory_budget main{64*mib};error e{};
  {larch3::workspace w{main,options()};larch3::merger_handle h{};REQUIRE(setup(w,path,h,e));auto n=normal();n.max_iterations=1;n.sampling_domain=domain::all_local;
    n.selection.switch_after=0;n.selection.min_leaves=n.selection.max_leaves=2;n.radii.max_stages=2;n.radii.refresh_whole=true;n.radii.refresh_source_bytes=16*mib;report_type r{};
    REQUIRE(w.collect_merger_auto_rounds(h,12,1,n,r,e));const auto& c=r.last.last.common;CHECK(c.rows[0].proper&&!c.rows[0].whole&&c.rows[0].boundary_entries==1&&
      !r.last.refresh_attempts&&!r.last.refresh_completed&&!r.last.refresh_source.allocations&&!r.last.source_generation[0]&&!r.last.private_whole_source[0]&&r.last.working_initializations[0]==1);released(r);
  }CHECK(!main.current());}
void refresh_prefix(const char* path){memory_budget main{64*mib},scratch{16*mib};error e{};
  {larch3::workspace w{main,options()};larch3::merger_handle h{};REQUIRE(setup(w,path,h,e));larch3::object_handle prior{};
    larch3::resident_merger_prepared_publish_report initial{};REQUIRE(w.publish_merger_prepared("prior",h,prior,initial,e));const auto* old=w.graph_view(prior,e);REQUIRE(old);fitch_test::frozen frozen{*old};
    auto n=normal();n.max_iterations=1;n.sampling_domain=domain::all_local;n.radii.max_stages=2;n.radii.refresh_whole=true;n.radii.refresh_seed=1979;n.radii.refresh_source_bytes=1;report_type r{};
    // Independent key1979/id1 chooses DEAAA from the two physical alternatives;
    // actual R2 candidate6 imports baseline+4→7 before the later SOURCE quota.
    CHECK(!w.collect_merger_auto_rounds(h,1,1,n,r,e)&&e.code==errc::resource_limit&&r.initial.complete&&r.initial.preparation.minimum_mutations==5&&
      r.initial.preparation.policy==minimum_sampling_policy::local_edges&&!r.initial.preparation.count_payload_bytes&&r.iterations[0].initial_sampled_mutations[0]==5&&
      r.iterations[0].initial_score[0]==4&&r.iterations[0].collector_entered&&!r.iterations[0].completed&&r.public_add_attempts==2&&r.baseline_added==1&&
      r.alternatives_added==1&&r.completed_stages==1&&r.last.refresh_attempts==1&&!r.last.refresh_completed&&r.last.last_refresh.snapshot.attempted&&
      !r.last.last_refresh.snapshot.complete&&!r.last.last_refresh.preparation.attempted&&!r.completed_iterations&&!r.objective_observed&&
      !r.best_observed_objective&&!r.idle_iterations&&r.status.phase==larch3::merger_phase::ready&&r.merge.graphs_added==3&&r.merge.add_calls==3&&frozen.unchanged(*old));released(r);
    larch3::object_handle out{};larch3::resident_merger_prepared_publish_report p{};larch3::resident_merger_retire_report retired{};
    REQUIRE(w.publish_merger_prepared("prefix",h,out,p,e)&&w.retire_merger(h,retired,e));const auto* a=w.graph_view(out,e);REQUIRE(a);
    CHECK(frozen.unchanged(*old)&&a->nodes.size()==17&&a->edges.size()==26&&a->mutations.size()==18&&validate_semantics(*a,{.memory=&scratch},e)&&validate_semantics_dense(*a,{.memory=&scratch},e));
  }CHECK(!main.current()&&!scratch.current());}
} // namespace
int main(){char directory[]="/tmp/ogi-optimizer-source-guards-XXXXXX";if(!mkdtemp(directory))return 1;char paths[2][512]{};
  for(unsigned i=0;i<2;++i){snprintf(paths[i],sizeof paths[i],"%s/source%u.pb",directory,i);memory_budget source{32*mib},writer{16*mib};graph a{};error e{};
    if(!(i?dt::ac::ct::emit(a,{.memory=&source},e):fc::emit(constant(),a,{.memory=&source},e))||!save_native(a,paths[i],writer,e))return 1;}
  native_contract();cheap(paths[0]);default_aliases(paths[0]);held_boundary(paths[0],false);held_boundary(paths[0],true);
  private_failure(paths[0],false);private_failure(paths[0],true);proper_fixed(paths[0]);refresh_prefix(paths[1]);
  for(auto path:paths)CHECK(!unlink(path));CHECK(!rmdir(directory));if(!failures)puts("optimizer source guards pass: ready/count-plan lifetime, domain/combinations/aliases/prestop,184/240MiB, full16, fixed proper and real accepted-prefix SOURCE failure");return failures?1:0;}
