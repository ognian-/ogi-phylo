#include "selected_dag_prepared_fixture.hpp"
#include <ogi_phylo/merge_prepare.hpp>
#include <ogi_phylo/sampling.hpp>
#include <stdio.h>
using namespace ogi_phylo;
namespace ps=selected_dag_prepared_test;
namespace {
int failures{};void check(bool value,int line){if(!value){fprintf(stderr,"prepared selected DAG science assertion at %d\n",line);++failures;}}
#define CHECK(v) check(bool(v),__LINE__)
#define REQUIRE(v) do{if(!(v)){check(false,__LINE__);return;}}while(false)
load_options options(memory_budget& memory,storage_backend storage,genome_mode mode){return {.memory=&memory,.storage=storage,.genomes=mode,.force_hash_collisions=true,.workers=1,.max_nodes=64,.max_edges=128};}
struct slot{memory_budget memory{16*ps::mib};merge_preparation value{};merge_preparation_report report{};};
void preparation(const slot& p,const graph& g,uint64_t edge,uint64_t nodes,uint64_t edges,uint64_t leaves,uint64_t boundary,uint64_t partitions){
  const auto& r=p.report;const auto& s=r.selection;
  CHECK(r.attempted&&r.prepared&&!r.cancelled&&r.problem==errc::none&&r.kind==merge_preparation_kind::selected_dag&&
    r.scope==merge_preparation_scope::structural&&p.value.source()==&g&&r.source_nodes==g.nodes.size()&&r.source_edges==g.edges.size()&&
    r.validation.nodes_checked==g.nodes.size()&&r.validation.edges_checked==g.edges.size()&&s.source_validated&&s.selection_complete&&
    s.source_edge==edge&&s.source_parent==g.edges[edge].parent&&s.source_root==g.edges[edge].child&&s.selected_nodes==nodes&&s.selected_edges==edges&&
    s.selected_leaves==leaves&&r.boundary_entries==boundary&&s.boundary_entries==boundary&&r.structural_nodes==nodes&&
    r.structural_names==leaves&&r.structural_unique_names==leaves&&!r.structural_generated_names&&r.structural_clade_edges==edges-1&&
    r.structural_partition_entries==partitions&&r.projection_work.edges==nodes&&r.alternative_scanned_edges==edges&&r.alternative_checks==edges-nodes&&
    r.selection_payload_bytes&&r.structural_payload_bytes&&
    r.budget_current_bytes==p.memory.current()&&r.budget_peak_bytes==p.memory.peak());
}
void prepare(slot (&slots)[2],graph* const (&sources)[2],const uint64_t (&edges)[2],memory_budget& control,uint32_t workers,storage_backend storage,genome_mode mode){
  sampling_executor executor{};merge_preparation_job jobs[2]{};merge_preparation_batch_metrics batch{};
  const sampling_batch_options plan{.memory=&control,.workers=workers,.aggregate_owned_bytes=128*ps::mib};error e{};
  REQUIRE(executor.initialize(2,plan,e));const auto held=control.current();uint64_t source_current=sources[0]->memory->current();
  if(sources[1]->memory!=sources[0]->memory)source_current+=sources[1]->memory->current();
  for(unsigned i=0;i<2;++i){jobs[i].id=71+i;jobs[i].source=sources[i];jobs[i].source_edge=edges[i];jobs[i].output=&slots[i].value;
    jobs[i].options=options(slots[i].memory,storage,mode);jobs[i].scope=merge_preparation_scope::structural;jobs[i].kind=merge_preparation_kind::selected_dag;}
  REQUIRE(executor.run_merge_preparation(jobs,2,batch,e));CHECK(batch.started&&batch.submitted==2&&batch.succeeded==2&&!batch.failed&&!batch.cancelled&&
    batch.workers_used==(workers==1?1u:2u)&&batch.aggregate_reserved_bytes==source_current+held+32*ps::mib);
  for(unsigned i=0;i<2;++i){CHECK(jobs[i].status==merge_preparation_status::succeeded&&slots[i].value.usable());slots[i].report=jobs[i].report;}
}
void stage(const prepared_subdag_stage_work& s,const slot& p,uint64_t nodes,uint64_t edges,uint64_t leaves,uint64_t partitions){
  const auto& r=p.report;const auto& selection=r.selection;
  CHECK(s.source_nodes==r.source_nodes&&s.source_edges==r.source_edges&&s.source_edge==selection.source_edge&&
    s.source_parent==selection.source_parent&&s.source_root==selection.source_root&&s.selected_nodes==nodes&&s.selected_edges==edges&&
    s.selected_leaves==leaves&&s.boundary_entries==r.boundary_entries&&s.rank_map_bytes==leaves*sizeof(uint64_t)&&
    s.transfer_roots==nodes&&s.structural_nodes==nodes&&s.structural_partition_entries==partitions&&
    s.leaf_transfer_source_branches==r.structural_leaf_branches&&s.work.local_nodes==nodes&&s.work.internal_edges==edges-1&&
    !s.work.validation_ns&&!s.work.projection.edges&&!s.work.projection.mutation_records&&!s.work.projection.allele_values&&
    !s.work.projection.shared_updates&&!s.work.projection.copied_builds&&!s.work.projection.copied_materializations&&
    !s.work.context_attachments&&!s.work.context_node_scans);
}
void late(bool prepared,storage_backend storage,genome_mode mode,uint32_t workers,unsigned repeat){
  memory_budget state{64*ps::mib},sources_memory{32*ps::mib},control{8*ps::mib},out_memory{32*ps::mib},scratch{32*ps::mib};
  graph out{};error e{};ps::identity identity{};const uint64_t a=1+(repeat==1),b=1+(repeat==2),count=a+b;
  {merge_dag owner{};REQUIRE(owner.initialize(options(state,storage,mode),e));
    {graph base{},first{},second{};const auto load=options(sources_memory,storage==storage_backend::chain?storage_backend::cdra:storage_backend::chain,
        mode==genome_mode::shared?genome_mode::copied:genome_mode::shared);
      const auto ma=ps::sf::first(),mb=ps::sf::second();REQUIRE(ps::fc::emit(ps::sd::base(),base,load,e)&&ps::fc::emit(ma,first,load,e)&&ps::fc::emit(mb,second,load,e)&&owner.add(base,e));
      REQUIRE(identity.capture(owner));const auto before=owner.metrics;const auto destination=ps::observe(state);
      fitch_test::frozen frozen_base{base},fa{first},fb{second};const auto source=ps::observe(sources_memory);
      slot slots[2]{};const uint64_t edges[]{ps::sf::selected(ma,true),ps::sf::selected(mb,false)};CHECK(edges[0]==8&&edges[1]==6);
      graph* donors[]{&first,&second};if(prepared){prepare(slots,donors,edges,control,workers,storage,mode);REQUIRE(slots[0].value.usable()&&slots[1].value.usable());
        preparation(slots[0],first,edges[0],3,3,2,1,4);preparation(slots[1],second,edges[1],6,8,3,2,9);
        CHECK(!slots[0].report.alternative_checks&&slots[1].report.alternative_checks==2);}
      CHECK(ps::same(destination,ps::observe(state))&&ps::same(source,ps::observe(sources_memory))&&frozen_base.unchanged(base)&&fa.unchanged(first)&&fb.unchanged(second));
      const ps::charge private_before[]{ps::observe(slots[0].memory),ps::observe(slots[1].memory)};
      if(prepared){const merge_preparation* requests[]{&slots[0].value,&slots[1].value,repeat==1?&slots[0].value:&slots[1].value};
        prepared_subdag_context_batch_report r{};REQUIRE(owner.add_subdags_prepared_final_contexts(requests,size_t(count),r,e));const auto& c=r.common;
        CHECK(c.attempted&&c.complete&&c.count==count&&c.stage_attempted==count&&c.staged==count&&c.attach_attempted==count&&c.attached==count&&
          c.final_prefix_nodes==15&&c.work.local_nodes==3*a+6*b&&c.work.internal_edges==2*a+7*b&&c.work.context_attachments==count&&c.work.context_node_scans==14*count);
        for(uint64_t i=0;i<count;++i){const unsigned p=i<2?unsigned(i):repeat==1?0:1;CHECK(c.inputs[i].stage_attempted&&c.inputs[i].staged&&c.inputs[i].attach_attempted&&c.inputs[i].attached);
          stage(r.stages[i],slots[p],p?6:3,p?8:3,p?3:2,p?6:2);}
      }else{const subdag_context_request requests[]{{&first,edges[0]},{&second,edges[1]}};subdag_context_final_report r{};
        REQUIRE(owner.add_subdags_final_contexts(requests,2,r,e));CHECK(r.fragment.complete&&r.fragment.final_prefix_nodes==15);}
      CHECK(identity.counts(owner,true,a,b)&&owner.metrics.graphs_added==1&&owner.metrics.source_nodes==11&&owner.metrics.source_edges==12&&
        owner.metrics.add_calls==before.add_calls&&owner.metrics.duplicate_nodes-before.duplicate_nodes==3*a+6*b-4&&
        owner.metrics.duplicate_edges-before.duplicate_edges==3*a+8*b-11&&frozen_base.unchanged(base)&&fa.unchanged(first)&&fb.unchanged(second)&&
        ps::same(source,ps::observe(sources_memory))&&ps::same(private_before[0],ps::observe(slots[0].memory))&&ps::same(private_before[1],ps::observe(slots[1].memory)));
    } // Donor graphs, private preparations, selector/boundary/name borrowers retire.
    CHECK(!sources_memory.current()&&!control.current()&&identity.counts(owner,true,a,b));REQUIRE(owner.snapshot(out,options(out_memory,storage,mode),e));
    CHECK(out.mutations.size()==23&&ps::sd::science(out,ps::sf::expected(),scratch,e));
  }CHECK(!state.current()&&ps::sd::science(out,ps::sf::expected(),scratch,e));
}
void boundaries(storage_backend storage,genome_mode mode,uint32_t workers,bool zeros,bool reverse){
  memory_budget state{64*ps::mib},sources_memory{32*ps::mib},control{8*ps::mib},out_memory{32*ps::mib},scratch{32*ps::mib};
  graph out{};error e{};ps::identity identity{};const float weight=zeros?(reverse?0.0f:-0.0f):-3.5f;
  {merge_dag owner{};REQUIRE(owner.initialize(options(state,storage,mode),e));
    {graph base{},donor{};auto m=ps::sd::donor();if(zeros)m.arcs[4].weight=0.0f;
      REQUIRE(ps::fc::emit(ps::sd::base(),base,options(sources_memory,storage,mode),e)&&
        ps::fc::emit(m,donor,options(sources_memory,storage,mode),e)&&owner.add(base,e)&&identity.capture(owner));
      fitch_test::frozen fb{base},fd{donor};const auto source=ps::observe(sources_memory);const auto destination=ps::observe(state);const auto before=owner.metrics;
      slot slots[2]{};graph* donors[]{&donor,&donor};const uint64_t edges[]{1,4};prepare(slots,donors,edges,control,workers,storage,mode);
      REQUIRE(slots[0].value.usable()&&slots[1].value.usable());preparation(slots[0],donor,1,8,10,4,1,12);preparation(slots[1],donor,4,8,10,4,2,12);
      CHECK(slots[0].report.selection.source_root==3&&slots[1].report.selection.source_root==3&&
        slots[0].report.selection.source_parent==1&&slots[1].report.selection.source_parent==2&&
        donor.incoming[donor.nodes[3].incoming_begin]==1&&donor.incoming[donor.nodes[3].incoming_begin+1]==4&&
        ps::same(source,ps::observe(sources_memory))&&ps::same(destination,ps::observe(state))&&fb.unchanged(base)&&fd.unchanged(donor));
      const ps::charge private_before[]{ps::observe(slots[0].memory),ps::observe(slots[1].memory)};
      const unsigned a=reverse?1:0,b=reverse?0:1;const merge_preparation* requests[]{&slots[a].value,&slots[b].value,&slots[a].value};
      prepared_subdag_context_batch_report r{};REQUIRE(owner.add_subdags_prepared_final_contexts(requests,3,r,e));const auto& c=r.common;
      CHECK(c.complete&&c.staged==3&&c.attached==3&&c.final_prefix_nodes==14&&c.work.local_nodes==24&&c.work.internal_edges==27&&
        c.work.context_attachments==6&&c.work.context_node_scans==39);
      for(unsigned i=0;i<3;++i)stage(r.stages[i],slots[i==1?b:a],8,10,4,8);
      CHECK(identity.counts(owner,false,3,0,weight)&&owner.metrics.graphs_added==1&&owner.metrics.source_nodes==11&&owner.metrics.source_edges==12&&
        owner.metrics.add_calls==before.add_calls&&owner.metrics.duplicate_nodes-before.duplicate_nodes==21&&owner.metrics.duplicate_edges-before.duplicate_edges==24&&
        fb.unchanged(base)&&fd.unchanged(donor)&&ps::same(source,ps::observe(sources_memory))&&
        ps::same(private_before[0],ps::observe(slots[0].memory))&&ps::same(private_before[1],ps::observe(slots[1].memory)));
    }CHECK(!sources_memory.current()&&!control.current()&&identity.counts(owner,false,3,0,weight));
    REQUIRE(owner.snapshot(out,options(out_memory,storage,mode),e));CHECK(out.mutations.size()==22&&ps::sd::science(out,ps::sd::expected(weight),scratch,e));
  }CHECK(!state.current()&&ps::sd::science(out,ps::sd::expected(weight),scratch,e));
}
void old_ordered_has_no_context(){memory_budget sources{32*ps::mib},state{32*ps::mib};graph base{},first{};error e{};
  const auto ma=ps::sf::first();REQUIRE(ps::fc::emit(ps::sd::base(),base,options(sources,storage_backend::chain,genome_mode::shared),e)&&
    ps::fc::emit(ma,first,options(sources,storage_backend::chain,genome_mode::shared),e));merge_dag owner{};
  REQUIRE(owner.initialize(options(state,storage_backend::chain,genome_mode::shared),e)&&owner.add(base,e));subdag_context_report r{};
  CHECK(!owner.add_subdag_contexts(first,ps::sf::selected(ma,true),r,e)&&!owner.usable()&&r.fragment.staged==1&&r.fragment.attach_attempted==1&&!r.fragment.attached);
}
} // namespace
int main(){CHECK(ps::mutations(ps::sf::expected())==23&&ps::mutations(ps::sd::expected())==22);
  old_ordered_has_no_context();
  late(false,storage_backend::chain,genome_mode::shared,1,0);late(true,storage_backend::chain,genome_mode::shared,1,0);
  late(true,storage_backend::cdra,genome_mode::shared,4,1);late(true,storage_backend::chain,genome_mode::copied,4,2);
  boundaries(storage_backend::chain,genome_mode::shared,1,false,false);boundaries(storage_backend::cdra,genome_mode::copied,4,true,false);
  boundaries(storage_backend::cdra,genome_mode::shared,4,true,true);
  if(!failures)puts("prepared selected DAG final rescue, shared alternatives/rank holes/occurrences and source-free P1P4 science pass");return failures?1:0;}
