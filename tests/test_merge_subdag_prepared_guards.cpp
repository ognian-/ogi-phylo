#include "subdags_final_context_fixture.hpp"
#include <ogi_phylo/merge_prepare.hpp>
#include <ogi_phylo/sampling.hpp>
#include <stdio.h>
using namespace ogi_phylo;
namespace sd=subdag_test;
namespace {
constexpr uint64_t mib=uint64_t{1}<<20;
int failures{};
void check(bool okay,int line){if(!okay){fprintf(stderr,"selected DAG preparation guard assertion at %d\n",line);++failures;}}
#define CHECK(v) check(bool(v),__LINE__)
#define REQUIRE(v) do{if(!(v)){check(false,__LINE__);return;}}while(false)
load_options options(memory_budget& m){return {.memory=&m,.storage=storage_backend::cdra,.genomes=genome_mode::shared,
  .force_hash_collisions=true,.workers=1,.max_nodes=64,.max_edges=128};}
struct ledger{uint64_t current,peak,allocations,copies,scratch,scratch_peak;};
ledger observe(const memory_budget& m){return {m.current(),m.peak(),m.allocation_count(),m.tracked_copy_bytes(),m.scratch_current(),m.scratch_peak()};}
bool same(ledger a,ledger b){return a.current==b.current&&a.peak==b.peak&&a.allocations==b.allocations&&a.copies==b.copies&&a.scratch==b.scratch&&a.scratch_peak==b.scratch_peak;}
constexpr auto selected=merge_preparation_kind::selected_dag;
constexpr auto structural=merge_preparation_scope::structural;
void corrupt_outside_nonfirst(graph& g){
  // Selected R3 reaches a,b,c,d. Outside leaf e11 has first P1->e edge2 and
  // NONFIRST Q2->e edge5, so this changes no selected mutation or cached vertex.
  const auto& n=g.nodes[11];REQUIRE(n.incoming_count==2&&g.incoming[n.incoming_begin]==2&&g.incoming[n.incoming_begin+1]==5);
  const auto& edge=g.edges[5];REQUIRE(edge.parent==2&&edge.child==11&&edge.mutation_count);
  const auto& mutation=g.mutations[edge.mutation_begin];g.alleles[mutation.alleles_begin]=2;
}
void direct_validation(){memory_budget sources{16*mib},private_memory{16*mib},tiny{1};error e{};
  graph good{},bad{};const auto model=sd::donor();const auto edge=sd::selected_edge(model,false);
  REQUIRE(sd::tiny::emit(model,good,options(sources),e)&&sd::tiny::emit(model,bad,options(sources),e));corrupt_outside_nonfirst(bad);
  fitch_test::frozen valid{good},invalid{bad};const auto source_history=observe(sources);
  {merge_preparation p{};merge_preparation_report r{};
    CHECK(!p.initialize_subdag(bad,edge,options(private_memory),r,e)&&e.code==errc::invalid_graph&&r.attempted&&!r.prepared&&
      !p.usable()&&!p.source()&&invalid.unchanged(bad)&&same(source_history,observe(sources)));}
  CHECK(!private_memory.current());
  const uint64_t selectors[]{0,__UINT64_MAX__};for(auto selector:selectors){merge_preparation p{};merge_preparation_report r{};
    CHECK(!p.initialize_subdag(good,selector,options(private_memory),r,e)&&r.attempted&&!p.usable()&&!r.prepared&&valid.unchanged(good));}
  CHECK(!private_memory.current());
  {merge_preparation p{};merge_preparation_report r{};auto plan=options(private_memory);plan.root_boundary={&good.genome_storage,good.nodes[1].genome};
    CHECK(!p.initialize_subdag(good,edge,plan,r,e)&&r.attempted&&!r.prepared&&!p.usable()&&valid.unchanged(good));}
  {merge_preparation p{};merge_preparation_report r{};CHECK(!p.initialize_subdag(good,edge,options(tiny),r,e)&&
      e.code==errc::resource_limit&&r.attempted&&!r.prepared&&!p.usable()&&valid.unchanged(good));}
  CHECK(!tiny.current()&&!private_memory.current());
  {ogi::stop_source stop{};REQUIRE(stop.request_stop());merge_preparation p{};merge_preparation_report r{};
    CHECK(!p.initialize_subdag(good,edge,options(private_memory),r,e,stop.get_token())&&r.attempted&&r.cancelled&&!r.prepared&&
      !p.usable()&&valid.unchanged(good)&&same(source_history,observe(sources)));}
  CHECK(!private_memory.current()&&valid.unchanged(good)&&invalid.unchanged(bad));
}
void preflight_aliases(){memory_budget sources{16*mib},controller{8*mib};memory_budget private_memory[2]{memory_budget{16*mib},memory_budget{16*mib}};
  error e{};graph source{};const auto model=sd::donor();REQUIRE(sd::tiny::emit(model,source,options(sources),e));fitch_test::frozen frozen{source};
  merge_preparation p[2]{};merge_preparation_job jobs[2]{};
  for(unsigned i=0;i<2;++i)jobs[i]={.id=40+i,.source=&source,.output=p+i,.options=options(private_memory[i]),
    .scope=structural,.kind=selected,.source_edge=sd::selected_edge(model,bool(i))};
  const auto original=jobs[1];const auto source_history=observe(sources);
  for(unsigned fault=0;fault<7;++fault){jobs[1]=original;
    if(fault==0)jobs[1].scope=merge_preparation_scope::genomes_only;
    if(fault==1)jobs[1].kind=static_cast<merge_preparation_kind>(255);
    if(fault==2)jobs[1].output=p;
    if(fault==3)jobs[1].options.memory=&private_memory[0];
    if(fault==4)jobs[1].options.memory=&sources;
    if(fault==5)jobs[1].options.memory=&controller;
    if(fault==6)jobs[1].source=reinterpret_cast<const graph*>(jobs);
    unsigned char saved[sizeof jobs]{};memcpy(saved,jobs,sizeof jobs);uint64_t admission{};
    CHECK(!merge_preparation_detail::check_jobs(jobs,2,&controller,64*mib,admission,e)&&!memcmp(saved,jobs,sizeof jobs)&&
      p[0].fresh()&&p[1].fresh()&&!private_memory[0].current()&&!private_memory[1].current()&&frozen.unchanged(source)&&same(source_history,observe(sources)));}
  jobs[1]=original;uint64_t admission{};const uint64_t exact=controller.current()+sources.current()+32*mib;
  CHECK(merge_preparation_detail::check_jobs(jobs,2,&controller,exact,admission,e)&&admission==exact);
  unsigned char saved[sizeof jobs]{};memcpy(saved,jobs,sizeof jobs);
  CHECK(!merge_preparation_detail::check_jobs(jobs,2,&controller,exact-1,admission,e)&&e.code==errc::resource_limit&&
    !memcmp(saved,jobs,sizeof jobs)&&p[0].fresh()&&p[1].fresh()&&!controller.current());
}
void private_barrier(uint32_t workers,bool quota){memory_budget sources{16*mib},controller{8*mib},destination{32*mib};
  memory_budget private_memory[2]{memory_budget{16*mib},memory_budget{quota?1u:16*mib}};memory_budget retry_memory{16*mib};
  error e{};graph base{},good{},bad{};const auto model=sd::donor();const auto edge=sd::selected_edge(model,false);
  REQUIRE(sd::tiny::emit(sd::base(),base,options(sources),e)&&sd::tiny::emit(model,good,options(sources),e)&&sd::tiny::emit(model,bad,options(sources),e));
  if(!quota)corrupt_outside_nonfirst(bad);fitch_test::frozen first{good},second{bad};const auto source_history=observe(sources);
  {merge_dag owner{};REQUIRE(owner.initialize(options(destination),e)&&owner.add(base,e));const auto before=owner.metrics;const auto owned=observe(destination);
    merge_preparation p[2]{},retry{};merge_preparation_job jobs[2]{};
    for(unsigned i=0;i<2;++i)jobs[i]={.id=70+i,.source=i?&bad:&good,.output=p+i,.options=options(private_memory[i]),
      .scope=structural,.kind=selected,.source_edge=edge};
    sampling_executor executor{};REQUIRE(executor.initialize(2,{.memory=&controller,.workers=workers,.aggregate_owned_bytes=64*mib},e));
    const auto control_current=controller.current();merge_preparation_batch_metrics r{};
    const bool joined=executor.run_merge_preparation(jobs,2,r,e);
    CHECK(!joined&&r.started&&r.submitted==2&&r.succeeded==1&&r.failed==1&&!r.cancelled&&r.workers_used==(workers<2?workers:2)&&
      r.aggregate_reserved_bytes==control_current+sources.current()+private_memory[0].limit()+private_memory[1].limit()&&
      jobs[0].status==merge_preparation_status::succeeded&&jobs[1].status==merge_preparation_status::failed&&p[0].usable()&&!p[1].usable());
    // No fragment import is authorized unless the COMPLETE private batch joins.
    if(joined){const merge_preparation* unexpected[]{p};prepared_subdag_context_batch_report add{};CHECK(owner.add_subdags_prepared_final_contexts(unexpected,1,add,e));}
    CHECK(owner.usable()&&!memcmp(&before,&owner.metrics,sizeof before)&&same(owned,observe(destination))&&
      first.unchanged(good)&&second.unchanged(bad)&&same(source_history,observe(sources)));
    // Reusing this executor immediately proves the failed siblings drained;
    // use a fresh artifact/budget, never recycle a failed one-shot owner.
    merge_preparation_job next{.id=90,.source=&good,.output=&retry,.options=options(retry_memory),
      .scope=structural,.kind=selected,.source_edge=edge};merge_preparation_batch_metrics completed{};
    REQUIRE(executor.run_merge_preparation(&next,1,completed,e));CHECK(completed.succeeded==1&&retry.usable()&&
      first.unchanged(good)&&second.unchanged(bad)&&same(owned,observe(destination)));
  }CHECK(!controller.current()&&!private_memory[0].current()&&!private_memory[1].current()&&!retry_memory.current()&&!destination.current());
}
sd::model whole_selection(){auto m=sd::base();m.nodes=12;m.state[11][2]=3;m.arcs[0].parent=11;sd::add(m,0,11,0,30);return m;}
void destination_failures(unsigned fault){memory_budget sources{16*mib},private_memory{16*mib},bad_memory{16*mib},destination{32*mib},output_memory{16*mib},scratch{16*mib};
  error e{};graph survivor{};
  {merge_dag owner{};graph base{},good{},bad{};const auto good_model=sd::donor();
    const auto bad_model=fault==2?whole_selection():sd::donor(fault==0?2:1);const auto bad_edge=fault==2?uint64_t{0}:sd::selected_edge(bad_model,false);
    REQUIRE(sd::tiny::emit(sd::base(),base,options(sources),e)&&sd::tiny::emit(good_model,good,options(sources),e)&&
      sd::tiny::emit(bad_model,bad,options(sources),e)&&owner.initialize(options(destination),e)&&owner.add(base,e));
    merge_preparation a{},b{};merge_preparation_report prepared{},bad_prepared{};
    REQUIRE(a.initialize_subdag(good,sd::selected_edge(good_model,false),options(private_memory),prepared,e)&&
      b.initialize_subdag(bad,bad_edge,options(bad_memory),bad_prepared,e));
    const auto first=observe(private_memory),second=observe(bad_memory),source_history=observe(sources);fitch_test::frozen fa{good},fb{bad};
    const merge_preparation* one[]{&a};prepared_subdag_context_batch_report added{};
    REQUIRE(owner.add_subdags_prepared_final_contexts(one,1,added,e)&&owner.snapshot(survivor,options(output_memory),e));
    CHECK(sd::science(survivor,sd::expected(),scratch,e));fitch_test::frozen old{survivor};
    const merge_preparation* repeated[]{&a,&b};prepared_subdag_context_batch_report failed{};
    CHECK(!owner.add_subdags_prepared_final_contexts(repeated,2,failed,e)&&!owner.usable()&&failed.common.attempted&&!failed.common.complete&&
      failed.common.stage_attempted==2&&failed.common.staged==1&&!failed.common.attach_attempted&&!failed.common.attached&&
      !failed.common.final_prefix_nodes&&failed.common.inputs[0].staged&&!failed.common.inputs[1].staged&&
      !destination.scratch_current()&&old.unchanged(survivor)&&fa.unchanged(good)&&fb.unchanged(bad)&&
      same(first,observe(private_memory))&&same(second,observe(bad_memory))&&same(source_history,observe(sources)));
    CHECK(e.code==(fault==2?errc::unsupported:errc::invalid_graph));
    CHECK(owner.metrics.graphs_added==1&&owner.metrics.source_nodes==11&&owner.metrics.source_edges==12);
    if(fault<2)CHECK(owner.node_count()==14&&owner.edge_count()==21);
  }CHECK(!sources.current()&&!private_memory.current()&&!bad_memory.current()&&!destination.current()&&sd::science(survivor,sd::expected(),scratch,e));
}
void invalid_imports(){memory_budget sources{16*mib},private_memory{16*mib},destination{32*mib};error e{};graph base{};
  REQUIRE(sd::tiny::emit(sd::base(),base,options(sources),e));merge_preparation wrong{};merge_preparation_report prepared{};
  REQUIRE(wrong.initialize(base,options(private_memory),prepared,e));
  for(unsigned fault=0;fault<4;++fault){merge_dag owner{};REQUIRE(owner.initialize(options(destination),e)&&owner.add(base,e));
    const merge_preparation* values[]{fault==0?nullptr:&wrong};prepared_subdag_context_batch_report r{};
    const auto count=fault==2?0u:fault==3?4u:1u;
    CHECK(!owner.add_subdags_prepared_final_contexts(values,count,r,e)&&r.common.attempted&&!r.common.complete&&!owner.usable()&&
      !r.common.stage_attempted&&!r.common.attach_attempted&&owner.node_count()==11&&owner.edge_count()==12&&!destination.scratch_current());}
  CHECK(!destination.current());
}
} // namespace
int main(){direct_validation();preflight_aliases();private_barrier(1,false);private_barrier(4,false);private_barrier(4,true);
  for(unsigned fault=0;fault<3;++fault)destination_failures(fault);invalid_imports();
  if(!failures)puts("selected DAG guards pass: ALL-donor nonselected/nonfirst paths, aliases/quotas/stop, joined private barrier/drain, serial namespace/universe poison and immutable owned survivor");
  return failures?1:0;
}
