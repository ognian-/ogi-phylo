#include "selected_dag_prepared_fixture.hpp"
#include "larch3_science_fixture.hpp"
#include <ogi_phylo/merge_prepare.hpp>
#include <ogi_phylo/sampling.hpp>
#include <ogi_phylo/input.hpp>
#include <ogi_phylo/save_native.hpp>
#include <stdio.h>
#include <stdlib.h>
#include <errno.h>
#include <unistd.h>
using namespace ogi_phylo;namespace ps=selected_dag_prepared_test;
namespace {
int failures{};void check(bool v,int line){if(!v){fprintf(stderr,"shared donor science assertion at %d\n",line);++failures;}}
#define CHECK(v) check(bool(v),__LINE__)
#define REQUIRE(v) do{if(!(v)){check(false,__LINE__);return;}}while(false)
constexpr uint64_t mib=uint64_t{1}<<20;
load_options options(memory_budget& b,storage_backend storage){return {.memory=&b,.storage=storage,.genomes=storage==storage_backend::chain?genome_mode::shared:genome_mode::copied,
  .force_hash_collisions=true,.max_nodes=64,.max_edges=128};}
struct slot{memory_budget memory{16*mib};merge_preparation value{};merge_preparation_report report{};};
bool equal(larch3::object_handle a,larch3::object_handle b){return a.owner==b.owner&&a.slot==b.slot&&a.generation==b.generation;}
bool unchanged(const fitch_test::frozen& before,const graph& g){bool same=before.count==fitch_test::frozen::size(g);if(same)before.transfer(g,nullptr,same);
  return same&&!memcmp(&before.metrics,&g.metrics,sizeof before.metrics)&&!memcmp(&before.genomes,&g.genome_storage.metrics(),sizeof before.genomes);}
void selector_report(const merge_preparation_report& p,const graph& g,uint64_t edge,bool shared,uint64_t donor_current){
  CHECK(p.prepared&&p.kind==merge_preparation_kind::selected_dag&&p.scope==merge_preparation_scope::structural&&p.source_nodes==g.nodes.size()&&p.source_edges==g.edges.size()&&
    p.selection.source_validated&&p.selection.source_edge==edge&&p.selection.source_parent==g.edges[edge].parent&&p.selection.source_root==g.edges[edge].child&&p.borrowed_donor==shared&&
    p.boundary_entries==g.nodes[g.edges[edge].parent].genome.count&&p.selection.boundary_entries==p.boundary_entries);
  if(shared)CHECK(p.borrowed_nodes==g.nodes.size()&&p.borrowed_genome_current_bytes==donor_current&&!p.payload_bytes&&!p.validation_ns&&!p.validation.nodes_checked&&
    !p.validation.edges_checked&&!p.projection_work.edges&&!p.projection_work.mutation_records&&!p.alternative_scanned_edges&&!p.alternative_checks);
  else CHECK(!p.borrowed_nodes&&!p.borrowed_genome_current_bytes&&p.validation.nodes_checked==g.nodes.size()&&p.validation.edges_checked==g.edges.size()&&
    p.projection_work.edges==p.selection.selected_nodes&&p.alternative_checks==p.selection.selected_edges-p.selection.selected_nodes);
}
void check_stage_maps(const prepared_subdag_context_batch_report& r,genome_mode genomes,bool late,bool retained){
  for(unsigned i=0;i<3;++i){const auto bytes=r.stages[i].transfer_map_bytes;
    if(genomes==genome_mode::copied)CHECK(!bytes);
    else {CHECK(bytes%sizeof(uint64_t)==0);if(!late)CHECK(bytes>0);}}
  if(retained)CHECK(r.stages[0].transfer_map_bytes<=r.stages[2].transfer_map_bytes);
  else CHECK(r.stages[0].transfer_map_bytes==r.stages[2].transfer_map_bytes);
}
void check_transfer_work(const prepared_subdag_context_batch_report& r,genome_mode genomes,bool shared,bool late,bool distinct){
  const bool retained=shared&&genomes==genome_mode::shared;const auto& t=r.transfer;
  if(!retained)CHECK(!r.unique_transfer_sources&&!t.attempted&&!t.prepared&&!t.poisoned&&!t.released&&!t.uses&&!t.calls&&!t.roots&&
    !t.branches&&!t.memo_hits&&!t.zeroed_bytes&&!t.memo_copy_bytes&&!t.map_bytes);
  else {const uint64_t uses=distinct?2:3;
    CHECK(r.unique_transfer_sources==(distinct?2u:1u)&&t.attempted&&t.prepared&&!t.poisoned&&t.released&&t.first_input==0&&t.last_input==2&&
      t.uses==uses&&t.calls==1&&t.source_branches&&t.roots==uses*(late?3u:8u)&&t.branches==(late?0u:1u)&&t.memo_hits==(late?0u:uses-1)&&
      t.map_bytes==r.stages[2].transfer_map_bytes);
    if(late)CHECK(!t.map_bytes&&!t.zeroed_bytes&&!t.memo_copy_bytes);
    else CHECK(t.map_bytes&&t.zeroed_bytes);
  }
  uint64_t roots{},branches{},hits{},zeroed{},copied{};
  for(unsigned i=0;i<3;++i){const auto& s=r.stages[i];const bool use=retained&&(!distinct||i!=1);CHECK(s.reused_transfer==use);
    if(use){CHECK(s.transfer_branches==(!late&&!i?1u:0u)&&s.transfer_memo_hits==(!late&&i?1u:0u));
      if(i)CHECK(!s.transfer_zeroed_bytes&&!s.transfer_memo_copy_bytes);
      roots+=s.transfer_roots;branches+=s.transfer_branches;hits+=s.transfer_memo_hits;zeroed+=s.transfer_zeroed_bytes;copied+=s.transfer_memo_copy_bytes;}
    else CHECK(!s.transfer_branches&&!s.transfer_memo_hits&&!s.transfer_zeroed_bytes&&!s.transfer_memo_copy_bytes);
  }
  CHECK(roots==t.roots&&branches==t.branches&&hits==t.memo_hits&&zeroed==t.zeroed_bytes&&copied==t.memo_copy_bytes);
}
void native(storage_backend storage,unsigned workers,bool shared,bool late,bool zeros=false){
  memory_budget state{64*mib},sources{32*mib},control{8*mib},out_memory{32*mib},scratch{32*mib};graph out{};error e{};ps::identity identity{};
  {merge_dag owner{};REQUIRE(owner.initialize(options(state,storage),e));
    {graph base{},a{},b{};auto literal=late?ps::sf::first():ps::sd::donor();if(zeros)literal.arcs[4].weight=0.0f;
      REQUIRE(ps::fc::emit(ps::sd::base(),base,options(sources,storage),e)&&ps::fc::emit(literal,a,options(sources,storage),e)&&owner.add(base,e)&&identity.capture(owner));
      if(late)REQUIRE(ps::fc::emit(ps::sf::second(),b,options(sources,storage),e));graph* graphs[]{&a,late?&b:&a};const uint64_t edges[]{late?8u:1u,late?6u:4u};
      fitch_test::frozen frozen_base{base},fa{a},fb{late?b:a};const auto source_before=ps::observe(sources);const auto before=owner.metrics;
      slot donors[2]{},selected[2]{};sampling_executor executor{};sampling_batch_options batch_options{.memory=&control,.workers=workers,.aggregate_owned_bytes=256*mib};
      REQUIRE(executor.initialize(2,batch_options,e));const auto controller_current=control.current();const unsigned dcount=shared?(late?2:1):0;uint64_t donor_current{};
      merge_preparation_job donor_jobs[2]{};merge_preparation_batch_metrics dbatch{};
      if(shared){for(unsigned i=0;i<dcount;++i){auto& j=donor_jobs[i];j.source=graphs[i];j.output=&donors[i].value;j.options=options(donors[i].memory,storage);j.kind=merge_preparation_kind::subdag_donor;}
        REQUIRE(executor.run_merge_preparation(donor_jobs,dcount,dbatch,e));CHECK(dbatch.succeeded==dcount&&dbatch.aggregate_reserved_bytes==sources.current()+controller_current+dcount*16*mib);
        for(unsigned i=0;i<dcount;++i){donors[i].report=donor_jobs[i].report;const auto& p=donors[i].report;donor_current+=donors[i].memory.current();
          CHECK(donors[i].value.donor_ready()&&p.kind==merge_preparation_kind::subdag_donor&&p.scope==merge_preparation_scope::genomes_only&&p.prepared&&
            p.validation.nodes_checked==graphs[i]->nodes.size()&&p.validation.edges_checked==graphs[i]->edges.size()&&p.projection_work.edges+1==graphs[i]->nodes.size()&&
            p.alternative_scanned_edges==graphs[i]->edges.size()&&p.alternative_checks==graphs[i]->edges.size()-graphs[i]->nodes.size()+1&&!p.structural_nodes&&!p.selection_payload_bytes);}}
      const ps::charge dcharge[]{ps::observe(donors[0].memory),ps::observe(donors[1].memory)};unsigned char dbits[2][sizeof(merge_preparation)]{};
      for(unsigned i=0;i<2;++i)memcpy(dbits[i],&donors[i].value,sizeof(merge_preparation));
      merge_preparation_job jobs[2]{};merge_preparation_batch_metrics ubatch{};
      for(unsigned i=0;i<2;++i){auto& j=jobs[i];j.source=graphs[i];j.source_edge=edges[i];j.output=&selected[i].value;j.options=options(selected[i].memory,storage);
        j.kind=merge_preparation_kind::selected_dag;j.scope=merge_preparation_scope::structural;if(shared)j.borrowed_donor=&donors[late?i:0].value;}
      REQUIRE(executor.run_merge_preparation(jobs,2,ubatch,e));CHECK(ubatch.succeeded==2&&ubatch.workers_used==(workers==1?1u:2u)&&
        ubatch.aggregate_reserved_bytes==sources.current()+controller_current+donor_current+32*mib);
      merge_partition_view view{};REQUIRE(owner.capture_partition_view(view,e));
      for(unsigned i=0;i<2;++i){selected[i].report=jobs[i].report;selector_report(selected[i].report,*graphs[i],edges[i],shared,shared?donors[late?i:0].memory.current():0);
        const auto& p=selected[i].report;CHECK(p.selection.selected_nodes==(late?(i?6u:3u):8u)&&p.selection.selected_edges==(late?(i?8u:3u):10u)&&
          p.structural_partition_entries==(late?(i?9u:4u):12u));merge_prepared_partition_novelty_report q{};
        REQUIRE(owner.count_novel_prepared_partitions(view,selected[i].value,scratch,q,e));CHECK(q.complete&&q.novel_labels==(late?(i?3u:1u):0u)&&!q.query_current_bytes);}
      const ps::charge ucharge[]{ps::observe(selected[0].memory),ps::observe(selected[1].memory)};
      const merge_preparation* requests[]{&selected[0].value,&selected[1].value,&selected[0].value};prepared_subdag_context_batch_report r{};
      REQUIRE(owner.add_subdags_prepared_final_contexts(requests,3,r,e));const auto& c=r.common;
      check_stage_maps(r,options(state,storage).genomes,late,shared&&options(state,storage).genomes==genome_mode::shared);
      check_transfer_work(r,options(state,storage).genomes,shared,late,late);
      CHECK(c.complete&&c.staged==3&&c.attached==3&&c.work.local_nodes==(late?12u:24u)&&c.work.internal_edges==(late?11u:27u)&&
        c.work.context_attachments==(late?3u:6u)&&identity.counts(owner,late,late?2:3,late?1:0,zeros?-0.0f:-3.5f)&&owner.metrics.graphs_added==1&&
        owner.metrics.source_nodes==11&&owner.metrics.source_edges==12&&owner.metrics.duplicate_nodes-before.duplicate_nodes==(late?8u:21u)&&
        owner.metrics.duplicate_edges-before.duplicate_edges==(late?3u:24u));
      for(unsigned i=0;i<3;++i){const auto& s=r.stages[i];CHECK(s.source_edge==edges[i==1?1:0]&&!s.work.validation_ns&&!s.work.projection.edges&&s.transfer_roots==(late?(i==1?6u:3u):8u));}
      for(unsigned i=0;i<2;++i)CHECK(ps::same(dcharge[i],ps::observe(donors[i].memory))&&!memcmp(dbits[i],&donors[i].value,sizeof(merge_preparation))&&ps::same(ucharge[i],ps::observe(selected[i].memory)));
      CHECK(ps::same(source_before,ps::observe(sources))&&frozen_base.unchanged(base)&&fa.unchanged(a)&&fb.unchanged(late?b:a));
    } // Every selector retires before donor projections and original graphs.
    CHECK(!sources.current()&&!control.current());REQUIRE(owner.snapshot(out,options(out_memory,storage),e));
    CHECK(ps::sd::science(out,late?ps::sf::expected():ps::sd::expected(zeros?-0.0f:-3.5f),scratch,e));
  }CHECK(!state.current()&&ps::sd::science(out,late?ps::sf::expected():ps::sd::expected(zeros?-0.0f:-3.5f),scratch,e));}
void resident(const char* const* paths,storage_backend storage,unsigned workers,unsigned scenario,bool shared){
  const bool late=scenario==2;const uint64_t dcount=shared?(scenario?2:1):0;
  memory_budget main{64*mib},scratch{32*mib};error e{};auto o=larch3_test::options(storage,workers);o.aggregate_bytes=1024*mib;
  o.merge_preparation_bytes=16*mib;if(shared)o.merge_donor_bytes=16*mib;
  {larch3::workspace w{main,o};larch3::object_handle held[15]{};const char* labels[]{"base","D","copy","A","B"};const unsigned file[]{0,1,1,2,3};
    for(unsigned i=0;i<5;++i)REQUIRE(w.load(labels[i],paths[file[i]],held[i],e));
    for(unsigned i=5;i<15;++i){char name[24]{};snprintf(name,sizeof name,"held%u",i);REQUIRE(w.load(name,paths[0],held[i],e));}
    const auto a=late?held[3]:held[1],b=late?held[4]:scenario?held[2]:held[1];
    const larch3::resident_subdag_request requests[]{{a,late?8u:1u},{b,late?6u:4u},{a,late?8u:1u}};
    const auto* ga=w.graph_view(a,e);const auto* gb=w.graph_view(b,e);const auto* base=w.graph_view(held[0],e);REQUIRE(ga&&gb&&base);
    CHECK(ga->memory==&main&&gb->memory==&main&&base->memory==&main&&!equal(held[1],held[2]));fitch_test::frozen fa{*ga},fb{*gb},fbase{*base};
    const auto current=main.current(),allocated=main.allocation_count(),copied=main.tracked_copy_bytes(),held_limit=w.reserved_bytes();
    const larch3::subdag_novelty_options diagnostic{.enabled=true,.query_bytes=16*mib};larch3::object_handle result{};larch3::resident_subdag_prepared_final_report r{};
    REQUIRE(w.merge_subdags_final_prepared("owned",held[0],requests,3,diagnostic,result,r,e));const auto& c=r.common;const auto& f=r.subdags.common;
    check_stage_maps(r.subdags,genome_mode::shared,late,shared);
    check_transfer_work(r.subdags,genome_mode::shared,shared,late,scenario!=0);
    CHECK(c.published==1&&w.object_count()==16&&c.added==4&&r.unique_preparations==2&&r.unique_donors==dcount&&r.input_to_preparation[0]==0&&
      r.input_to_preparation[1]==1&&r.input_to_preparation[2]==0&&c.output_nodes==(late?15u:14u)&&c.output_edges==(late?23u:21u)&&c.output_mutations==(late?23u:22u)&&
      c.reserved_bytes==held_limit+o.merge_bytes+o.output_bytes+o.controller_bytes+2*o.merge_preparation_bytes+dcount*o.merge_donor_bytes+diagnostic.query_bytes&&
      !c.merger.current_bytes&&!r.controller.current_bytes&&r.source_current_bytes>=current&&r.batch.succeeded==2&&
      r.batch.aggregate_reserved_bytes==r.source_current_bytes+r.donor_current_bytes+r.controller_current_bytes+2*o.merge_preparation_bytes);
    if(shared){CHECK(r.donor_batch.succeeded==dcount&&r.donor_batch.workers_used==(workers<dcount?workers:dcount)&&r.donor_current_bytes&&
        r.donor_batch.aggregate_reserved_bytes==r.source_current_bytes+r.controller_current_bytes+dcount*o.merge_donor_bytes);
      for(unsigned i=0;i<dcount;++i){const auto& d=r.donors[i];const auto* g=i?gb:ga;CHECK(equal(d.source,i?b:a)&&d.input_index==i+1&&
        d.status==merge_preparation_status::succeeded&&d.preparation.kind==merge_preparation_kind::subdag_donor&&d.preparation.prepared&&
        d.preparation.validation.nodes_checked==g->nodes.size()&&d.preparation.validation.edges_checked==g->edges.size()&&d.preparation.projection_work.edges+1==g->nodes.size()&&
        d.memory.limit_bytes==o.merge_donor_bytes&&!d.memory.current_bytes&&d.memory.peak_bytes);}}
    else CHECK(!r.donor_batch.started&&!r.donor_current_bytes);
    for(unsigned i=0;i<2;++i){const auto& u=r.preparations[i];const auto* g=i?gb:ga;selector_report(u.preparation,*g,requests[i].source_edge,shared,
        shared?u.preparation.borrowed_genome_current_bytes:0);CHECK(u.status==merge_preparation_status::succeeded&&!u.memory.current_bytes&&u.memory.limit_bytes==o.merge_preparation_bytes);
      if(shared)CHECK(r.preparation_to_donor[i]==(scenario?i:0)&&u.preparation.borrowed_genome_current_bytes==r.donors[scenario?i:0].preparation.budget_current_bytes);}
    if(shared){uint64_t donor_sum{};for(unsigned i=0;i<dcount;++i)donor_sum+=r.donors[i].preparation.budget_current_bytes;CHECK(donor_sum==r.donor_current_bytes);}
    CHECK(r.novelty.complete&&r.novelty.completed_queries==2&&r.novelty.unique_novel_labels==(late?4u:0u)&&r.novelty.logical_novel_labels==(late?5u:0u)&&
      !r.novelty.query.current_bytes&&f.complete&&f.staged==3&&f.attached==3&&f.work.local_nodes==(late?12u:24u)&&f.work.internal_edges==(late?11u:27u)&&
      f.work.context_attachments==(late?3u:6u)&&c.merge.graphs_added==1&&c.merge.source_nodes==11&&c.merge.source_edges==12&&
      c.merge.duplicate_nodes==(late?8u:21u)&&c.merge.duplicate_edges==(late?3u:24u)&&unchanged(fa,*ga)&&unchanged(fb,*gb)&&unchanged(fbase,*base)&&
      main.allocation_count()>allocated&&main.tracked_copy_bytes()>=copied);
    const auto* out=w.graph_view(result,e);REQUIRE(out);CHECK(ps::sd::science(*out,late?ps::sf::expected():ps::sd::expected(-3.5f),scratch,e));
    for(auto h:held)REQUIRE(w.drop_graph(h,e));CHECK(w.object_count()==1&&ps::sd::science(*out,late?ps::sf::expected():ps::sd::expected(-3.5f),scratch,e));
  }CHECK(!main.current()&&!scratch.current());}
void missing_context(){memory_budget state{32*mib},sources{32*mib},donor_memory{16*mib},selector_memory{16*mib},out_memory{32*mib},scratch{16*mib};
  graph prior{};error e{};{graph base{},first{};merge_dag owner{};
    REQUIRE(ps::fc::emit(ps::sd::base(),base,options(sources,storage_backend::chain),e)&&ps::fc::emit(ps::sf::first(),first,options(sources,storage_backend::chain),e)&&
      owner.initialize(options(state,storage_backend::chain),e)&&owner.add(base,e)&&owner.snapshot(prior,options(out_memory,storage_backend::chain),e));
    fitch_test::frozen saved{prior};merge_preparation donor{},selected{};merge_preparation_report d{},u{};
    REQUIRE(donor.initialize_subdag_donor(first,options(donor_memory,storage_backend::chain),d,e)&&selected.initialize_subdag(donor,8,options(selector_memory,storage_backend::chain),u,e));
    const merge_preparation* request[]{&selected};prepared_subdag_context_batch_report r{};
    CHECK(!owner.add_subdags_prepared_final_contexts(request,1,r,e)&&!owner.usable()&&r.common.staged==1&&r.common.attach_attempted==1&&!r.common.attached&&
      owner.node_count()==12&&owner.edge_count()==14&&saved.unchanged(prior));
  }CHECK(!state.current()&&!sources.current()&&!donor_memory.current()&&!selector_memory.current()&&ps::sd::science(prior,ps::sd::base(),scratch,e));}
void integer(const char* key,uint64_t value){printf(" %s=%llu",key,static_cast<unsigned long long>(value));}
void budget(const char* key,const memory_budget& m){printf("budget %s",key);integer("limit_bytes",m.limit());integer("current_bytes",m.current());integer("peak_bytes",m.peak());
  integer("allocations",m.allocation_count());integer("tracked_copy_bytes",m.tracked_copy_bytes());integer("scratch_peak_bytes",m.scratch_peak());putchar('\n');}
load_options large(memory_budget& m){return {.memory=&m,.max_nodes=1000000,.max_edges=8000000};}
int bench(int argc,char** argv){
  if((argc!=8&&argc!=9)||strcmp(argv[1],"--bench")||(strcmp(argv[2],"independent")&&strcmp(argv[2],"shared"))||(strcmp(argv[5],"1")&&strcmp(argv[5],"4")))return 2;
  const bool shared=!strcmp(argv[2],"shared");const unsigned count=unsigned(argc-6),workers=!strcmp(argv[5],"4")?4:1;uint64_t edges[3]{};
  for(unsigned i=0;i<count;++i){char* end{};errno=0;edges[i]=strtoull(argv[6+i],&end,10);if(*argv[6+i]<'0'||*argv[6+i]>'9'||!end||*end||errno==ERANGE)return 2;}
  memory_budget source_memory{512*mib},state{256*mib},donor_memory{256*mib},control{32*mib},output_memory{128*mib},scratch{128*mib},writer{mib};
  memory_budget selected_memory[3]{memory_budget{128*mib},memory_budget{128*mib},memory_budget{128*mib}};graph output{};error e{};
  merge_preparation_report d{},u[3]{};merge_preparation_batch_metrics dbatch{},ubatch{};prepared_subdag_context_batch_report imported{};merge_metrics merged{};
  uint64_t load_ns{},seed_ns{},donor_ns{},selector_ns{},import_ns{},snapshot_ns{},validate_ns{},save_ns{},donor_current{},source_nodes{},source_edges{},source_mutations{};
  const auto started=clock_ns();bool okay=[&](){merge_dag owner{};
    {input_source input{};graph source{};auto at=clock_ns();if(!input.open(argv[3],{},source_memory,e)||!load_native(input.view(),large(source_memory),source,e)||!finalize_graph(source,large(source_memory),e))return false;
      load_ns=clock_ns()-at;source_nodes=source.nodes.size();source_edges=source.edges.size();source_mutations=source.mutations.size();for(unsigned i=0;i<count;++i)
        if(edges[i]>=source_edges)return fail(e,errc::invalid_graph,edges[i],"benchmark selector edge is outside donor");
      at=clock_ns();if(!owner.initialize(large(state),e)||!owner.add(source,e))return false;seed_ns=clock_ns()-at;
      merge_preparation donor{},selected[3]{};sampling_executor executor{};sampling_batch_options batch{.memory=&control,.workers=workers,.aggregate_owned_bytes=2048*mib};
      if(!executor.initialize(count,batch,e))return false;
      if(shared){merge_preparation_job job{};job.source=&source;job.output=&donor;job.options=large(donor_memory);job.kind=merge_preparation_kind::subdag_donor;
        at=clock_ns();if(!executor.run_merge_preparation(&job,1,dbatch,e))return false;donor_ns=clock_ns()-at;d=job.report;donor_current=donor_memory.current();}
      merge_preparation_job jobs[3]{};for(unsigned i=0;i<count;++i){jobs[i].source=&source;jobs[i].source_edge=edges[i];jobs[i].output=&selected[i];jobs[i].options=large(selected_memory[i]);
        jobs[i].kind=merge_preparation_kind::selected_dag;jobs[i].scope=merge_preparation_scope::structural;if(shared)jobs[i].borrowed_donor=&donor;}
      at=clock_ns();if(!executor.run_merge_preparation(jobs,count,ubatch,e))return false;selector_ns=clock_ns()-at;
      const merge_preparation* requests[3]{};for(unsigned i=0;i<count;++i){u[i]=jobs[i].report;requests[i]=&selected[i];}
      at=clock_ns();if(!owner.add_subdags_prepared_final_contexts(requests,count,imported,e))return false;import_ns=clock_ns()-at;
    } // Source, executor, all selectors and donor retire before snapshot.
    auto at=clock_ns();if(!owner.snapshot(output,large(output_memory),e))return false;snapshot_ns=clock_ns()-at;merged=owner.metrics;
    at=clock_ns();if(!validate_semantics(output,large(scratch),e))return false;validate_ns=clock_ns()-at;return true;
  }();
  if(okay){const auto at=clock_ns();okay=save_native(output,argv[4],writer,e);save_ns=clock_ns()-at;}
  if(!okay){fprintf(stderr,"shared donor benchmark: %s code%u offset%llu\n",e.message,unsigned(e.code),static_cast<unsigned long long>(e.offset));return 1;}
  printf("shared_donor_bench mode=%s",argv[2]);integer("workers_requested",workers);integer("selectors",count);integer("source_nodes",source_nodes);integer("source_edges",source_edges);
  integer("source_mutations",source_mutations);integer("output_nodes",output.nodes.size());integer("output_edges",output.edges.size());integer("output_mutations",output.mutations.size());
  integer("donor_current_bytes_during_selectors",donor_current);integer("load_ns",load_ns);integer("seed_ns",seed_ns);integer("donor_wall_ns",donor_ns);integer("selector_wall_ns",selector_ns);
  integer("import_ns",import_ns);integer("snapshot_ns",snapshot_ns);integer("validation_ns",validate_ns);integer("save_ns",save_ns);integer("total_ns",clock_ns()-started);
  integer("donor_workers_used",dbatch.workers_used);integer("selector_workers_used",ubatch.workers_used);putchar('\n');
  printf("donor");integer("validation_nodes",d.validation.nodes_checked);integer("validation_edges",d.validation.edges_checked);integer("projection_edges",d.projection_work.edges);
  integer("projection_records",d.projection_work.mutation_records);integer("alternative_checks",d.alternative_checks);integer("handle_payload_bytes",d.payload_bytes);
  integer("validation_ns",d.validation_ns);integer("projection_ns",d.projection_ns);integer("alternative_ns",d.alternative_ns);putchar('\n');
  const auto& t=imported.transfer;printf("transfer");integer("unique_sources",imported.unique_transfer_sources);integer("attempted",t.attempted);
  integer("prepared",t.prepared);integer("poisoned",t.poisoned);integer("released",t.released);integer("first_input",t.first_input);integer("last_input",t.last_input);
  integer("uses",t.uses);integer("calls",t.calls);integer("roots",t.roots);integer("source_branches",t.source_branches);integer("branches",t.branches);
  integer("memo_hits",t.memo_hits);integer("zeroed_bytes",t.zeroed_bytes);integer("memo_copy_bytes",t.memo_copy_bytes);integer("memo_grows",t.memo_grows);
  integer("dense_promotions",t.dense_promotions);integer("map_slots",t.map_slots);integer("map_bytes",t.map_bytes);integer("plan_ns",t.plan_ns);integer("cleanup_ns",t.cleanup_ns);putchar('\n');
  for(unsigned i=0;i<count;++i){printf("selector");integer("index",i);integer("source_edge",edges[i]);integer("nodes",u[i].selection.selected_nodes);integer("edges",u[i].selection.selected_edges);
    integer("validation_nodes",u[i].validation.nodes_checked);integer("validation_edges",u[i].validation.edges_checked);integer("projection_edges",u[i].projection_work.edges);
    integer("projection_records",u[i].projection_work.mutation_records);integer("alternative_checks",u[i].alternative_checks);integer("handle_payload_bytes",u[i].payload_bytes);
    integer("selection_payload_bytes",u[i].selection_payload_bytes);integer("structural_payload_bytes",u[i].structural_payload_bytes);integer("validation_ns",u[i].validation_ns);
    integer("projection_ns",u[i].projection_ns);integer("structure_ns",u[i].structure_ns);integer("import_map_bytes",imported.stages[i].transfer_map_bytes);
    integer("import_roots",imported.stages[i].transfer_roots);integer("import_transfer_ns",imported.stages[i].transfer_ns);
    integer("reused_transfer",imported.stages[i].reused_transfer);integer("transfer_branches",imported.stages[i].transfer_branches);
    integer("transfer_memo_hits",imported.stages[i].transfer_memo_hits);integer("transfer_zeroed_bytes",imported.stages[i].transfer_zeroed_bytes);
    integer("transfer_memo_copy_bytes",imported.stages[i].transfer_memo_copy_bytes);putchar('\n');}
  printf("merge");integer("graphs_added",merged.graphs_added);integer("duplicate_nodes",merged.duplicate_nodes);integer("duplicate_edges",merged.duplicate_edges);
  integer("fragment_local_nodes",merged.fragment_local_nodes);integer("fragment_internal_edges",merged.fragment_internal_edges);integer("attachments",merged.fragment_context_attachments);putchar('\n');
  budget("source",source_memory);budget("merge",state);budget("donor",donor_memory);budget("controller",control);budget("output",output_memory);budget("validation",scratch);budget("writer",writer);
  for(unsigned i=0;i<count;++i){char name[32]{};snprintf(name,sizeof name,"selector%u",i);budget(name,selected_memory[i]);}
  return 0;
}
} // namespace
int main(int argc,char** argv){if(argc>1)return bench(argc,argv);char directory[]="/tmp/ogi-shared-subdag-XXXXXX";if(!mkdtemp(directory))return 1;
  char paths[4][512]{};const char* names[4]{};const ps::sd::model literals[]{ps::sd::base(),ps::sd::donor(),ps::sf::first(),ps::sf::second()};
  for(unsigned i=0;i<4;++i){snprintf(paths[i],sizeof paths[i],"%s/source%u.pb",directory,i);names[i]=paths[i];memory_budget memory{32*mib},writer{8*mib};graph g{};error e{};
    if(!ps::fc::emit(literals[i],g,options(memory,storage_backend::chain),e)||!save_native(g,paths[i],writer,e))return 1;}
  missing_context();native(storage_backend::chain,1,true,false,true);native(storage_backend::cdra,4,true,false,true);
  for(unsigned shared=0;shared<2;++shared){native(storage_backend::chain,1,shared,false);native(storage_backend::cdra,4,shared,false);
    native(storage_backend::chain,1,shared,true);native(storage_backend::cdra,4,shared,true);
    for(unsigned scenario=0;scenario<3;++scenario){resident(names,storage_backend::chain,1,scenario,shared);resident(names,storage_backend::cdra,4,scenario,shared);}}
  for(auto path:names)CHECK(!unlink(path));CHECK(!rmdir(directory));if(!failures)puts("shared donor D/U/N joins, immutable borrowed stores, exact occurrences/weights/novelty and source-free P1P4 science passed");return failures?1:0;}
