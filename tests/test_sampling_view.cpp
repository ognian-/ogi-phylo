#include "sampling_fixture.hpp"
#include <ogi_phylo/sampling_view.hpp>
#include <ogi_phylo/save_native.hpp>
#include <unistd.h>

using namespace sampling_test;
namespace {
int failures{};
void check(bool value, int line) { if (!value) { printf("sampling view assertion failed at %d\n", line); ++failures; } }
#define CHECK(expression) check(bool(expression), __LINE__)

bool same_selection(const sampling_metrics& a, const sampling_metrics& b) {
  return a.selected_nodes==b.selected_nodes && a.selected_edges==b.selected_edges &&
    a.selected_mutations==b.selected_mutations && a.selected_alleles==b.selected_alleles &&
    a.clades==b.clades && a.choice_groups==b.choice_groups && a.rng_draws==b.rng_draws &&
    a.source_edges_examined==b.source_edges_examined && a.selection_signature==b.selection_signature;
}
bool same_consumer(sampling_consumer_metrics a, sampling_consumer_metrics b) {
  a.total_ns=b.total_ns=0; return !memcmp(&a, &b, sizeof(a));
}
bool same_files(const char* a, const char* b) {
  auto* left=fopen(a,"rb"); auto* right=fopen(b,"rb");
  if (!left || !right) { if(left)fclose(left); if(right)fclose(right); return false; }
  bool equal=true; uint8_t x[4096]{}, y[4096]{};
  for (;;) {
    const auto nx=fread(x,1,sizeof(x),left), ny=fread(y,1,sizeof(y),right);
    if(nx!=ny || memcmp(x,y,nx)) { equal=false; break; }
    if(!nx)break;
  }
  equal=equal && !ferror(left) && !ferror(right); fclose(left); fclose(right); return equal;
}
void serialized_identity(const graph& owned, const graph& bridge, memory_budget& a, memory_budget& b, error& err) {
  char directory[]="/tmp/ogi-phylo-view-XXXXXX";
  auto* temporary=mkdtemp(directory); CHECK(temporary); if(!temporary)return;
  char left[128]{}, right[128]{};
  snprintf(left,sizeof(left),"%s/owned.pb",directory); snprintf(right,sizeof(right),"%s/view.pb",directory);
  CHECK(save_native(owned,left,a,err)); CHECK(save_native(bridge,right,b,err)); CHECK(same_files(left,right));
  CHECK(unlink(left)==0); CHECK(unlink(right)==0); CHECK(rmdir(directory)==0);
}

void crossing(storage_backend source_pool, storage_backend view_pool, storage_backend output_pool,
              genome_mode source_mode, genome_mode output_mode, bool collisions, bool reordered) {
  memory_budget source_memory{uint64_t{32}<<20}, view_memory{uint64_t{32}<<20};
  memory_budget owned_memory{uint64_t{32}<<20}, bridge_memory{uint64_t{32}<<20};
  {
    load_options so{.memory=&source_memory,.storage=source_pool,.genomes=source_mode,.force_hash_collisions=collisions};
    load_options vo{.memory=&view_memory,.storage=view_pool,.genomes=output_mode,.force_hash_collisions=collisions};
    load_options oo{.memory=&owned_memory,.storage=output_pool,.genomes=output_mode,.force_hash_collisions=collisions};
    auto bo=oo; bo.memory=&bridge_memory;
    graph source{}; error err{}; CHECK(fixture(source,so,err,reordered));
    tree_sampler sampler{}; CHECK(sampler.initialize(source,so,err)); frozen_tables frozen{source};
    const uint64_t ids[]{0,1,13,17,__UINT64_MAX__};
    for(const auto id:ids) {
      sampled_tree_view view{}; graph owned{}, bridge{}; sampling_metrics vm{},om{},bm{};
      CHECK(sampler.sample_view(1979,id,view,vo,vm,err));
      CHECK(view.usable() && view.source()==&source && view.memory()==&view_memory && view.root()==0);
      CHECK(view.seed()==1979 && view.logical_id()==id && vm.payload_copied_bytes==0);
      CHECK(vm.workspace_bytes==source.nodes.size()*32 && view_memory.tracked_copy_bytes()==0);
      const auto expected=oracle(source,1979,id);
      CHECK(view.node_count()==expected.node_count && view.edge_count()==expected.edge_count && vm.rng_draws==expected.draws);
      for(uint64_t n=0;n<view.node_count();++n) {
        CHECK(view.source_node_id(n)==expected.nodes[n]);
        CHECK(&view.node_payload(n)==&source.nodes[expected.nodes[n]]);
        CHECK(&view.node_payload(n).genome==&source.nodes[expected.nodes[n]].genome);
        const auto label=view.node_payload(n).label;
        if(label.size)CHECK(&view.source()->strings[label.offset]==&source.strings[label.offset]);
      }
      for(uint64_t e=0;e<view.edge_count();++e) {
        CHECK(view.source_edge_id(e)==expected.edges[e]); CHECK(&view.edge_payload(e)==&source.edges[expected.edges[e]]);
        CHECK(view.source_node_id(view.edge_parent(e))==view.edge_payload(e).parent);
        CHECK(view.source_node_id(view.edge_child(e))==view.edge_payload(e).child);
      }
      const auto* stable_id=&view.source_node_id(0); const auto* stable_payload=&view.node_payload(0);
      const auto allocations=view_memory.allocation_count(), live=view_memory.current();
      sampling_validation_metrics validation{};
      CHECK(sampler.verify_view(view,vo,err,&validation)); CHECK(validation.nodes==view.node_count());
      CHECK(validation.edges==view.edge_count() && validation.clades==vm.clades && validation.leaves==3);
      CHECK(validation.semantics_ns==0 && validation.genome.branch_visits==0 && validation.genome.leaf_visits==0 &&
            validation.genome.shared_entries_skipped==0 && validation.genome.shared_subtrees_skipped==0);
      CHECK(sampler.sample(1979,id,owned,oo,om,err)); CHECK(sampler.verify(owned,oo,err));
      CHECK(sampler.materialize_view(view,bridge,bo,bm,err)); CHECK(sampler.verify(bridge,bo,err));
      CHECK(same_selection(vm,om) && same_selection(vm,bm) && bm.plan_ns==0);
      CHECK(om.payload_copied_bytes==bm.payload_copied_bytes && bm.payload_copied_bytes>0);
      CHECK(oracle_matches(source,owned,1979,id,om) && oracle_matches(source,bridge,1979,id,bm));
      CHECK(exact_payloads(source,owned) && exact_payloads(source,bridge));
      CHECK(literal_states(owned,reordered) && literal_states(bridge,reordered));
      CHECK(validate_semantics_dense(bridge,bo,err));
      sampling_consumer_metrics vc{},oc{},bc{};
      CHECK(consume_sample(view,vc,err)); CHECK(consume_sample(owned,oc,err)); CHECK(consume_sample(bridge,bc,err));
      CHECK(same_consumer(vc,oc) && same_consumer(vc,bc));
      CHECK(vc.nodes==view.node_count() && vc.edges==view.edge_count() && vc.leaves==3 && vc.genome_entries>0);
      CHECK(vc.text_bytes>long_label_bytes && vc.alleles==vm.selected_alleles && vc.mutations==vm.selected_mutations);
      CHECK(view_memory.allocation_count()==allocations && view_memory.current()==live && view_memory.tracked_copy_bytes()==0);
      CHECK(stable_id==&view.source_node_id(0) && stable_payload==&view.node_payload(0));
      CHECK(!sampler.sample_view(1979,id,view,vo,vm,err)); CHECK(sampler.verify_view(view,vo,err));
      CHECK(!sampler.materialize_view(view,bridge,bo,bm,err)); CHECK(sampler.verify(bridge,bo,err));
      if(id==13)serialized_identity(owned,bridge,owned_memory,bridge_memory,err);
      CHECK(frozen.unchanged(source));
    }
  }
  CHECK(source_memory.current()==0 && view_memory.current()==0 && owned_memory.current()==0 && bridge_memory.current()==0);
}

void faults_and_invalid() {
  memory_budget sm{uint64_t{32}<<20}, vm{uint64_t{32}<<20}, om{uint64_t{32}<<20};
  load_options so{.memory=&sm}, vo{.memory=&vm}, oo{.memory=&om}; graph source{}; error err{};
  CHECK(fixture(source,so,err)); tree_sampler sampler{}; CHECK(sampler.initialize(source,so,err)); frozen_tables frozen{source};
  sampled_tree_view view{}; sampling_metrics m{}; CHECK(sampler.sample_view(1979,13,view,vo,m,err));
  for(unsigned variant=0;variant<5;++variant) {
    auto& changed=variant<3 ? const_cast<uint64_t&>(view.source_node_id(variant==1?1:0)) :
                             const_cast<uint64_t&>(view.source_edge_id(0));
    const auto saved=changed;
    if(variant==0)changed=source.nodes.size();
    if(variant==1)changed=view.source_node_id(0);
    if(variant==2)changed=1;
    if(variant==3)changed=source.edges.size();
    if(variant==4)changed=(changed+1)%source.edges.size();
    CHECK(!sampler.verify_view(view,vo,err) && err.code==errc::invalid_graph);
    changed=saved; CHECK(sampler.verify_view(view,vo,err));
  }
  tree_sampler empty{}; sampled_tree_view blank{}; graph output{}; sampling_consumer_metrics c{};
  CHECK(!empty.sample_view(0,0,blank,vo,m,err)); CHECK(!empty.verify_view(view,vo,err));
  CHECK(!empty.materialize_view(view,output,oo,m,err)); CHECK(!consume_sample(blank,c,err));
  CHECK(!consume_sample(output,c,err));
  for(unsigned variant=0;variant<6;++variant) {
    memory_budget memory{uint64_t{32}<<20}; auto options=vo; options.memory=&memory;
    if(variant==0)options.workers=0;
    if(variant==1)options.storage=storage_backend(99);
    if(variant==2)options.genomes=genome_mode(99);
    if(variant==3)options.memory=nullptr;
    if(variant==4)options.max_nodes=1;
    if(variant==5)options.max_edges=0;
    {sampled_tree_view failed{}; CHECK(!sampler.sample_view(1979,13,failed,options,m,err)); CHECK(!failed.usable());
      CHECK(!sampler.verify_view(failed,vo,err));
      if(variant<4)CHECK(memory.allocation_count()==0);
    }
    CHECK(memory.current()==0 && memory.scratch_current()==0);
  }
  // A different valid source cannot validate/materialize this view.
  {memory_budget other_memory{uint64_t{32}<<20}; load_options other_options{.memory=&other_memory};
    graph other{}; CHECK(fixture(other,other_options,err)); tree_sampler other_sampler{};
    CHECK(other_sampler.initialize(other,other_options,err)); CHECK(!other_sampler.verify_view(view,vo,err));
    CHECK(!other_sampler.materialize_view(view,output,oo,m,err)); CHECK(!output.memory);}
  CHECK(frozen.unchanged(source));
}

void exact_caps(storage_backend pool) {
  memory_budget sm{uint64_t{32}<<20}; load_options so{.memory=&sm}; graph source{}; error err{};
  CHECK(fixture(source,so,err)); tree_sampler sampler{}; CHECK(sampler.initialize(source,so,err));
  uint64_t peak{};
  {memory_budget memory{uint64_t{32}<<20}; load_options options{.memory=&memory,.storage=pool};
    {sampled_tree_view view{}; sampling_metrics m{}; CHECK(sampler.sample_view(1979,13,view,options,m,err));
      CHECK(sampler.verify_view(view,options,err)); peak=memory.peak(); CHECK(memory.current()==peak);}
    CHECK(memory.current()==0 && memory.scratch_current()==0);}
  CHECK(peak>1);
  for(bool short_by_one:booleans) {
    memory_budget memory{peak-uint64_t(short_by_one)}; load_options options{.memory=&memory,.storage=pool};
    {sampled_tree_view view{}; sampling_metrics m{};
      const bool sampled=sampler.sample_view(1979,13,view,options,m,err); CHECK(sampled!=short_by_one);
      if(short_by_one)CHECK(err.code==errc::resource_limit && !view.usable());
      else {CHECK(sampler.verify_view(view,options,err)); sampling_consumer_metrics c{}; CHECK(consume_sample(view,c,err));}}
    CHECK(memory.current()==0 && memory.scratch_current()==0);
  }
}

void lifetime_and_combined_budget(storage_backend pool, genome_mode mode) {
  memory_budget output_memory{uint64_t{32}<<20}; load_options options{.memory=&output_memory,.storage=pool,.genomes=mode};
  {graph retained{}; error err{}; sampling_consumer_metrics before{};
    {memory_budget source_memory{uint64_t{32}<<20}, view_memory{uint64_t{32}<<20};
      load_options so{.memory=&source_memory}, vo{.memory=&view_memory,.storage=pool}; graph source{};
      CHECK(fixture(source,so,err)); tree_sampler sampler{}; CHECK(sampler.initialize(source,so,err)); frozen_tables frozen{source};
      {sampled_tree_view view{}; sampling_metrics m{}; CHECK(sampler.sample_view(1979,13,view,vo,m,err));
        CHECK(sampler.verify_view(view,vo,err)); CHECK(consume_sample(view,before,err));
        CHECK(sampler.materialize_view(view,retained,options,m,err)); CHECK(sampler.verify(retained,options,err));}
      CHECK(view_memory.current()==0 && frozen.unchanged(source));
      // Combined private budget: two owning pools, one explicit overlapping cap.
      {memory_budget combined{uint64_t{32}<<20}; auto co=options; co.memory=&combined;
        {sampled_tree_view view{}; graph materialized{}; sampling_metrics a{},b{};
          CHECK(sampler.sample_view(1979,17,view,co,a,err)); const auto view_live=combined.current();
          CHECK(sampler.materialize_view(view,materialized,co,b,err)); CHECK(combined.current()>view_live);
          CHECK(sampler.verify(materialized,co,err)); CHECK(sampler.verify_view(view,co,err));}
        CHECK(combined.current()==0 && combined.scratch_current()==0);}
    }
    CHECK(validate_semantics(retained,options,err)); CHECK(literal_states(retained,false));
    sampling_consumer_metrics after{}; CHECK(consume_sample(retained,after,err)); CHECK(same_consumer(before,after));
  }
  CHECK(output_memory.current()==0 && output_memory.scratch_current()==0);
}

void singleton_and_rejection() {
  memory_budget sm{uint64_t{16}<<20}, vm{uint64_t{16}<<20}; load_options so{.memory=&sm}, vo{.memory=&vm};
  graph source{}; error err{}; CHECK(source.initialize({.nodes=1,.strings=1},so,err));
  source.strings[0]='A'; source.reference_sequence={0,1}; CHECK(finalize_graph(source,so,err));
  tree_sampler sampler{}; CHECK(sampler.initialize(source,so,err)); sampled_tree_view view{}; sampling_metrics m{};
  CHECK(sampler.sample_view(__UINT64_MAX__,__UINT64_MAX__,view,vo,m,err)); CHECK(sampler.verify_view(view,vo,err));
  CHECK(view.node_count()==1 && view.edge_count()==0 && m.rng_draws==0 && m.workspace_bytes==32);
  sampling_consumer_metrics c{}; CHECK(consume_sample(view,c,err)); CHECK(c.nodes==1 && c.edges==0 && c.leaves==0);
  // A literal rejection vector, independent of the shared production planner.
  graph reject{}; CHECK(reject.initialize({.nodes=5,.edges=6,.strings=2,.samples=1},so,err));
  reject.strings[0]='A'; reject.strings[1]='a'; reject.reference_sequence={0,1}; reject.samples[0]={1,1};
  reject.nodes[4].sample_count=1; reject.nodes[4].compat_sample_present=true; reject.nodes[4].compat_sample={1,1};
  for(uint64_t i=0;i<3;++i) { reject.edges[i]={.parent=0,.child=i+1}; reject.edges[i+3]={.parent=i+1,.child=4}; }
  CHECK(finalize_graph(reject,so,err)); tree_sampler rejecting{}; CHECK(rejecting.initialize(reject,so,err));
  const uint64_t seed=(uint64_t(0)-0x9e3779b97f4a7c15ULL)^avalanche(0x9e3779b97f4a7c15ULL);
  sampled_tree_view rejected_draw{}; CHECK(rejecting.sample_view(seed,0,rejected_draw,vo,m,err));
  CHECK(m.rng_draws==2 && rejected_draw.source_edge_id(0)==0xe220a8397b1dcdafULL%3);
  CHECK(rejecting.verify_view(rejected_draw,vo,err));
}

void consumer_payload_sensitivity() {
  memory_budget sm{uint64_t{32}<<20}, om{uint64_t{32}<<20}; load_options so{.memory=&sm}, oo{.memory=&om};
  graph source{}; error err{}; CHECK(fixture(source,so,err)); tree_sampler sampler{}; CHECK(sampler.initialize(source,so,err));
  frozen_tables frozen{source};
  for(unsigned variant=0;variant<11;++variant) {
    graph output{}; sampling_metrics m{}; CHECK(sampler.sample(1979,13,output,oo,m,err));
    sampling_consumer_metrics before{}, after{}; CHECK(consume_sample(output,before,err));
    if(variant==0)output.strings[32]^=1;
    if(variant==1)output.nodes[1].compat_sample_present=!output.nodes[1].compat_sample_present;
    if(variant==2)output.annotations[0].size=1;
    if(variant==3) { uint32_t bits{}; memcpy(&bits,&output.edges[0].weight,4); bits^=0x80000000U; memcpy(&output.edges[0].weight,&bits,4); }
    if(variant==4)output.mutations[0].reference^=1;
    if(variant==5)output.mutations[0].has_reference=!output.mutations[0].has_reference;
    if(variant==6)output.mutations[0].parent^=1;
    if(variant==7)output.mutations[0].chromosome.size=0;
    if(variant==8) {
      const auto& edge=output.edges[0];
      const auto& last=output.mutations[edge.mutation_begin+edge.mutation_count-1];
      CHECK(last.allele_count==2); output.alleles[last.alleles_begin+1]^=1;
    }
    if(variant==9)output.nodes[1].genome={};
    if(variant==10)output.strings[0]='C';
    CHECK(consume_sample(output,after,err)); CHECK(!same_consumer(before,after)); CHECK(frozen.unchanged(source));
  }
}
}  // namespace

int main() {
  for(auto source_pool:pools)for(auto view_pool:pools)for(auto output_pool:pools)
    for(auto source_mode:modes)for(auto output_mode:modes)for(bool collisions:booleans)for(bool reordered:booleans)
      crossing(source_pool,view_pool,output_pool,source_mode,output_mode,collisions,reordered);
  faults_and_invalid(); singleton_and_rejection(); consumer_payload_sensitivity();
  for(auto pool:pools) { exact_caps(pool); for(auto mode:modes)lifetime_and_combined_budget(pool,mode); }
  if(!failures)printf("sampling view exact projection/borrow/consumer/materialization tests passed\n");
  return failures?1:0;
}
