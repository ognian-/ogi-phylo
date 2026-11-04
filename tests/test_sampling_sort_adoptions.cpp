// Independent C300 original: frozen public contracts and closed C299 fixtures.
// No selected producer implementation supplies an oracle or a private hook.
#include <ogi_phylo/diverse_sampling.hpp>
#include <ogi_phylo/sampling.hpp>
#include <ogi_phylo/sampling_view.hpp>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "fitch_fixture.hpp"

namespace {
using namespace ogi_phylo;
constexpr uint64_t mib = uint64_t{1} << 20;
constexpr uint64_t none = __UINT64_MAX__;
const char* stage = "setup";
unsigned cases{}, diverse_calls{}, rf_calls{}, rf_samples{}, survivors{};
#define CHECK(x) do { if (!(x)) { ::fprintf(stderr,"sampling_sort_adoptions:%d %s case=%s\n",__LINE__,#x,stage); ::abort(); } } while (false)

struct arc { uint64_t parent, child, clade; float weight; };
struct model {
  unsigned nodes{}, edges{};
  arc arcs[18]{};
  uint8_t names[14]{}, states[14][3]{};
};
constexpr arc five_arcs[]{
  {0,1,0,-0.0f},{0,2,0,2},{1,3,0,3},{1,13,1,4},
  {3,4,0,5},{3,12,1,6},{4,5,0,7},{4,11,1,8},
  {5,9,0,9},{5,10,1,10},{2,6,0,11},{2,13,1,12},
  {6,7,0,13},{6,12,1,14},{7,8,0,15},{7,10,1,16},
  {8,9,0,17},{8,11,1,+0.0f}
};
constexpr arc four_arcs[]{
  {0,1,0,-0.0f},{0,2,0,2},{1,3,0,3},{1,4,1,4},
  {2,5,0,-3.5f},{2,6,1,6},{3,7,0,7},{3,8,1,8},
  {4,9,0,9},{4,10,1,10},{5,7,0,11},{5,9,1,+0.0f},
  {6,8,0,13},{6,10,1,14}
};
model five(bool reverse = false) {
  model out{}; out.nodes=14; out.edges=18;
  for (unsigned i=0;i<18;++i) out.arcs[i]=five_arcs[i];
  for (unsigned i=0;i<5;++i) out.names[9+i]=uint8_t(reverse?'e'-i:'a'+i);
  return out;
}
model four(bool reverse = false, bool changed = false) {
  model out{}; out.nodes=11; out.edges=14;
  for (unsigned i=0;i<14;++i) out.arcs[i]=four_arcs[i];
  for (unsigned i=0;i<4;++i) out.names[7+i]=uint8_t(reverse?'d'-i:'a'+i);
  if (changed) out.states[9][0]=out.states[10][0]=1;
  return out;
}
model single() {
  model out{}; out.nodes=2; out.edges=1; out.names[1]='a';
  out.arcs[0]={0,1,0,-0.0f}; return out;
}
model pair() {
  model out{}; out.nodes=4; out.edges=3; out.names[2]='a'; out.names[3]='b';
  out.arcs[0]={0,1,0,-0.0f}; out.arcs[1]={1,2,0,1}; out.arcs[2]={1,3,1,2};
  return out;
}
load_options options(memory_budget& memory) {
  return {.memory=&memory,.storage=storage_backend::chain,.genomes=genome_mode::shared,
          .workers=1,.max_nodes=1024,.max_edges=4096};
}
uint32_t bits(float value) { uint32_t result{}; ::memcpy(&result,&value,sizeof result); return result; }
bool fresh(const graph& value) {
  return !value.memory&&!value.finalized&&!value.nodes.size()&&!value.edges.size()&&
    !value.mutations.size()&&!value.alleles.size()&&!value.strings.size()&&
    !value.samples.size()&&!value.annotations.size();
}
void diagnostic(const error& e) {
  ::fprintf(stderr,"actual error code=%u offset=%llu message=%s\n",unsigned(e.code),
            static_cast<unsigned long long>(e.offset),e.message);
}
void exact_error(const error& e, uint64_t offset, const char* message) {
  if (e.code!=errc::unsupported||e.offset!=offset||::strcmp(e.message,message)) diagnostic(e);
  CHECK(e.code==errc::unsupported&&e.offset==offset&&!::strcmp(e.message,message));
}

// Only construction from the literal node/arc/state tables; no sorting/DP oracle.
void emit(const model& value, graph& out, memory_budget& memory, text_ref* extra_e = nullptr) {
  uint64_t samples{}, mutations{};
  for (unsigned n=0;n<value.nodes;++n) samples+=bool(value.names[n]);
  for (unsigned i=0;i<value.edges;++i) for (unsigned p=0;p<3;++p)
    mutations+=value.states[value.arcs[i].parent][p]!=value.states[value.arcs[i].child][p];
  error e{}; const auto selected=options(memory);
  CHECK(out.initialize({.nodes=value.nodes,.edges=value.edges,.mutations=mutations,
    .alleles=mutations,.strings=3+samples+uint64_t(extra_e!=nullptr),.samples=samples},selected,e));
  for (unsigned p=0;p<3;++p) out.strings[p]='A';
  out.reference_sequence={0,3};
  uint64_t sample{}, mutation{};
  for (unsigned n=0;n<value.nodes;++n) {
    auto& target=out.nodes[n]; target.source_id=int64_t(1000+7*n);
    if (!value.names[n]) continue;
    out.strings[3+sample]=value.names[n]; out.samples[sample]={3+sample,1};
    target.compat_sample_present=true; target.compat_sample=out.samples[sample];
    target.samples_begin=sample++; target.sample_count=1;
  }
  if (extra_e) { out.strings[3+sample]='e'; *extra_e={3+sample,1}; }
  for (unsigned i=0;i<value.edges;++i) {
    const auto& input=value.arcs[i]; auto& target=out.edges[i];
    target={.source_id=int64_t(9000+13*i),.parent=input.parent,.child=input.child,
            .clade=input.clade,.mutation_begin=mutation,.weight=input.weight};
    for (unsigned p=0;p<3;++p) {
      const auto from=value.states[input.parent][p],to=value.states[input.child][p];
      if (from==to) continue;
      out.mutations[mutation]={.position=int32_t(p+1),.parent=from,.reference=0,
        .has_reference=true,.alleles_begin=mutation,.allele_count=1};
      out.alleles[mutation++]=to; ++target.mutation_count;
    }
  }
  CHECK(mutation==mutations&&finalize_graph(out,selected,e)&&out.finalized&&out.root==0);
}

constexpr uint64_t five_A_nodes[]{0,1,3,13,4,12,5,11,9,10};
constexpr uint64_t five_A_edges[]{0,2,3,4,5,6,7,8,9};
constexpr uint64_t five_B_nodes[]{0,2,6,13,7,12,8,10,9,11};
constexpr uint64_t five_B_edges[]{1,10,11,12,13,14,15,16,17};
constexpr uint64_t four_A_nodes[]{0,1,3,4,7,8,9,10};
constexpr uint64_t four_A_edges[]{0,2,3,6,7,8,9};
constexpr uint64_t four_B_nodes[]{0,2,5,6,7,9,8,10};
constexpr uint64_t four_B_edges[]{1,4,5,10,11,12,13};
constexpr uint64_t one_nodes[]{0,1}, one_edges[]{0};
struct literal_tree { const uint64_t* nodes; const uint64_t* edges; unsigned count; };
literal_tree tree(const model& value, bool family_B) {
  if (value.nodes==2) return {one_nodes,one_edges,2};
  if (value.nodes==14) return family_B?literal_tree{five_B_nodes,five_B_edges,10}:
    literal_tree{five_A_nodes,five_A_edges,10};
  CHECK(value.nodes==11);
  return family_B?literal_tree{four_B_nodes,four_B_edges,8}:literal_tree{four_A_nodes,four_A_edges,8};
}
uint8_t expected_base(const model& value, uint64_t original, unsigned position, bool assigned_CD) {
  if (assigned_CD&&original==4&&position==1) return 1;
  return value.states[original][position-1];
}
void owned(const graph& out, const model& value, bool family_B, bool assigned_CD,
           memory_budget& memory, memory_budget& scratch) {
  const auto wanted=tree(value,family_B); uint64_t map[14];
  for (auto& entry:map) entry=none;
  for (unsigned n=0;n<wanted.count;++n) map[wanted.nodes[n]]=n;
  CHECK(out.memory==&memory&&out.finalized&&out.root==0&&out.nodes.size()==wanted.count&&
    out.edges.size()==wanted.count-1&&out.reference_sequence.size==3&&!out.reference_id.size&&
    !out.newick.size&&!out.annotations.size());
  for (unsigned p=0;p<3;++p) CHECK(out.strings[out.reference_sequence.offset+p]=='A');
  uint64_t leaves{}, changes{};
  for (unsigned n=0;n<wanted.count;++n) {
    const auto original=wanted.nodes[n]; const auto& actual=out.nodes[n];
    const bool leaf=value.names[original]!=0; leaves+=leaf;
    CHECK(actual.source_id==int64_t(original)&&actual.kind==(n==0?node_kind::ua:leaf?node_kind::leaf:node_kind::inner)&&
      !actual.label.size&&!actual.annotation_count&&actual.sample_count==uint64_t(leaf));
    if (leaf) {
      CHECK(actual.compat_sample_present&&actual.compat_sample.size==1&&
        out.strings[actual.compat_sample.offset]==value.names[original]&&actual.samples_begin<out.samples.size());
      const auto sample=out.samples[actual.samples_begin];
      CHECK(sample.size==1&&out.strings[sample.offset]==value.names[original]);
    }
    for (unsigned p=1;p<=3;++p) CHECK(fitch_test::base(out,n,int32_t(p))==expected_base(value,original,p,assigned_CD));
  }
  CHECK(out.samples.size()==leaves);
  for (unsigned i=0;i+1<wanted.count;++i) {
    const auto original=wanted.edges[i]; const auto& a=value.arcs[original]; const auto& e=out.edges[i];
    CHECK(e.source_id==int64_t(original)&&e.parent==map[a.parent]&&e.child==map[a.child]&&
      e.clade==a.clade&&bits(e.weight)==bits(a.weight));
    uint64_t at{};
    for (unsigned p=1;p<=3;++p) {
      const auto from=expected_base(value,a.parent,p,assigned_CD),to=expected_base(value,a.child,p,assigned_CD);
      if (from==to) continue;
      CHECK(at<e.mutation_count&&e.mutation_begin+at<out.mutations.size());
      const auto& m=out.mutations[e.mutation_begin+at++];
      CHECK(m.position==int32_t(p)&&m.parent==from&&m.has_reference&&!m.reference&&
        m.allele_count==1&&m.alleles_begin<out.alleles.size()&&out.alleles[m.alleles_begin]==to&&!m.chromosome.size);
    }
    CHECK(at==e.mutation_count); changes+=at;
  }
  CHECK(out.mutations.size()==changes&&out.alleles.size()==changes&&changes==uint64_t(assigned_CD));
  error e{}; sampling_consumer_metrics consumed{};
  CHECK(validate_semantics(out,options(scratch),e)&&validate_semantics_dense(out,options(scratch),e)&&
    consume_sample(out,consumed,e)&&consumed.nodes==wanted.count&&consumed.edges==wanted.count-1&&consumed.leaves==leaves);
  CHECK(!scratch.current()&&!scratch.scratch_current()); ++survivors;
}
diverse_sampling_options diverse_options(memory_budget& memory, uint64_t count, uint64_t pool) {
  diverse_sampling_options out{}; out.memory=&memory; out.graphs=options(memory);
  out.seed=1979; out.start=0; out.pool_size=pool; out.requested_trees=out.keep_target=count;
  out.working_bytes=out.score_bytes=16*mib; out.aggregate_owned_bytes=512*mib; out.algorithm.tile_sites=2;
  return out;
}
bool drained(const diverse_sampling_report& r) {
  return !r.controller.current_bytes&&!r.working.current_bytes&&!r.score.current_bytes;
}

void diverse_success(unsigned which, const char* label) {
  stage=label; ++cases; const bool one=which==0, changed=which==3;
  const model value=one?single():changed?four(false,true):five(which==2);
  const unsigned count=one||changed?1:2, pool=one?1:4, unique=one?1:2;
  memory_budget out0{16*mib},out1{16*mib},scratch{16*mib};
  {
    graph outputs[2]{};
    {
      memory_budget source_memory{32*mib},controller{32*mib};
      {
      graph source{}; emit(value,source,source_memory); fitch_test::frozen frozen{source};
      diverse_sampling_job jobs[2]{}; jobs[0].output=&outputs[0]; jobs[0].options=options(out0);
      jobs[1].output=&outputs[1]; jobs[1].options=options(out1);
      const auto selected=diverse_options(controller,count,pool);
      const auto reservation=source_memory.current()+controller.limit()+32*mib+uint64_t(count)*16*mib;
      diverse_sampling_report report{}; error e{}; ++diverse_calls;
      const bool ok=extract_diverse_trees(source,selected,jobs,2,report,e); if (!ok) diagnostic(e);
      CHECK(ok&&e.code==errc::none&&report.attempted&&report.completed&&!report.cancelled&&
        report.requested_trees==count&&report.pool_size==pool&&report.effective_keep==count&&
        report.sampled==pool&&report.unique_topologies==unique&&report.duplicates==pool-unique&&
        report.retained==count&&report.selected==count&&report.completed_outputs==count&&!report.shortfall&&
        report.cutoff_score==uint64_t(changed)&&report.fitch_evaluations==unique&&report.fitch_completed==unique&&
        report.regenerations==count&&report.clade_records==(one?0u:changed?4u:6u)&&
        report.topology_comparisons==(one?0u:4u)&&report.pair_evaluations==(count==2?2u:0u)&&
        report.aggregate_reserved_bytes==reservation&&report.problem==errc::none&&drained(report));
      for (unsigned i=0;i<count;++i) {
        const auto id=changed?1u:i;
        CHECK(jobs[i].complete&&jobs[i].logical_id==id&&jobs[i].pool_index==id&&
          jobs[i].fitch_score==uint64_t(changed)&&jobs[i].reassignment.score==jobs[i].fitch_score&&
          jobs[i].total_rf==(count==2?2u:0u)&&jobs[i].minimum_rf_to_selected==(i?2u:0u)&&
          jobs[i].sum_rf_to_selected==(i?2u:0u));
      }
      CHECK(frozen.unchanged(source)&&!controller.current()&&!controller.scratch_current());
      if (count==1) CHECK(fresh(outputs[1])&&!out1.current());
      }
      CHECK(!source_memory.current()&&!controller.current());
    }
    owned(outputs[0],value,!one&&!changed,changed,out0,scratch);
    if (count==2) owned(outputs[1],value,false,false,out1,scratch);
  }
  CHECK(!out0.current()&&!out1.current()&&!scratch.current());
  ::printf("C300 %s:literal candidate/RF order,payload and SOURCE/output retirement PASS\n",label);
}

void duplicate_primaries(graph& source, bool two) {
  const unsigned first=two?2:7, end=two?4:11;
  const auto common=source.nodes[first].compat_sample;
  for (unsigned n=first;n<end;++n) source.nodes[n].compat_sample=common;
}
void diverse_duplicate(bool two, const char* label) {
  stage=label; ++cases; const auto value=two?pair():four();
  memory_budget sm{32*mib},controller{32*mib},output_memory{16*mib};
  {
    graph source{},output{}; emit(value,source,sm); duplicate_primaries(source,two);
    fitch_test::frozen frozen{source}; diverse_sampling_job job{}; job.output=&output; job.options=options(output_memory);
    job.logical_id=987; job.complete=true; diverse_sampling_report report{}; report.completed=true;
    error e{}; ++diverse_calls;
    CHECK(!extract_diverse_trees(source,diverse_options(controller,1,1),&job,1,report,e));
    exact_error(e,two?2:9,"diverse extraction needs unique primary taxon names");
    CHECK(report.attempted&&!report.completed&&!report.sampled&&!report.selected&&!report.completed_outputs&&
      report.problem==e.code&&report.problem_offset==e.offset&&drained(report)&&!job.complete&&!job.logical_id&&
      fresh(output)&&!output_memory.current()&&!controller.current()&&!controller.scratch_current()&&frozen.unchanged(source));
  }
  CHECK(!sm.current()&&!controller.current()&&!output_memory.current());
  ::printf("C300 %s:literal unstable duplicate ID%u,accepted-work reset and zero retained owners PASS\n",label,two?2:9);
}

void rf_success(unsigned which, const char* label) {
  stage=label; ++cases; const bool one=which==0, external=which==2;
  const auto value=one?single():four();
  memory_budget output_memory{16*mib},scratch{16*mib};
  {
    graph output{};
    {
      memory_budget sm{32*mib},preparation{16*mib},reference_memory{32*mib};
      {
      graph source{}; emit(value,source,sm); fitch_test::frozen frozen{source};
      {
        rf_sampling_plan plan{}; rf_sampling_report report{}; error e{}; ++rf_calls; bool ok{};
        if (external) {
          graph reference{}; emit(four(true),reference,reference_memory); fitch_test::frozen other{reference};
          ok=plan.initialize(source,reference,options(preparation),rf_sampling_objective::minimum_sum,
                             minimum_sampling_policy::full_minimum_trees,report,e);
          CHECK(other.unchanged(reference));
        } else ok=plan.initialize(source,options(preparation),rf_sampling_objective::minimum_sum,
                                  minimum_sampling_policy::full_minimum_trees,report,e);
        if (!ok) diagnostic(e);
        CHECK(ok&&e.code==errc::none&&report.attempted&&report.prepared&&!report.cancelled&&
          plan.usable()&&plan.source()==&source&&plan.memory()==&preparation&&plan.separate_reference()==external&&
          plan.reference_trees()==(one?1u:2u)&&plan.optimal_trees()==(one?1u:2u)&&
          plan.shift_sum()==(one?1:14)&&plan.optimal_unshifted_sum()==(one?-1:-10)&&plan.optimal_sum()==(one?0:4)&&
          report.reference_trees==(one?1u:2u)&&report.optimal_trees==(one?1u:2u)&&
          report.shift_sum==(one?1:14)&&report.optimal_unshifted_sum==(one?-1:-10)&&report.optimal_sum==(one?0:4)&&
          report.payload_bytes==(one?32u:176u)&&report.count_payload_bytes==(one?16u:88u)&&
          report.budget_current_bytes==preparation.current()&&preparation.current()&&!preparation.scratch_current());
        if (!external) CHECK(plan.represented_trees()==(one?1u:2u)&&report.represented_trees==(one?1u:2u));
        CHECK(!reference_memory.current()); // No reference/context borrow survives prepare.
        tree_sampler sampler{}; sampling_metrics sampled{}; CHECK(sampler.initialize(plan,e)); ++rf_samples;
        CHECK(sampler.sample(1979,0,output,options(output_memory),sampled,e)&&sampled.selected_rf_sum==(one?0:4)&&
          sampler.verify(output,options(scratch),e)&&frozen.unchanged(source));
      }
      CHECK(!preparation.current()&&!preparation.scratch_current()&&frozen.unchanged(source));
      }
      CHECK(!sm.current()&&!preparation.current()&&!reference_memory.current());
    }
    owned(output,value,!one,false,output_memory,scratch);
  }
  CHECK(!output_memory.current()&&!scratch.current());
  ::printf("C300 %s:literal RF multiplicity/count and owned survivor after dependent-owner retirement PASS\n",label);
}
void rf_duplicate(bool two, const char* label) {
  stage=label; ++cases; const auto value=two?pair():four(); memory_budget sm{32*mib},preparation{16*mib};
  {
    graph source{}; emit(value,source,sm); duplicate_primaries(source,two); fitch_test::frozen frozen{source};
    rf_sampling_plan plan{}; rf_sampling_report report{}; error e{}; ++rf_calls;
    CHECK(!plan.initialize(source,options(preparation),rf_sampling_objective::minimum_sum,
                           minimum_sampling_policy::full_minimum_trees,report,e));
    exact_error(e,two?2:9,"RF sampling requires unique scalar leaf names");
    CHECK(report.attempted&&!report.prepared&&!plan.usable()&&!plan.source()&&!plan.memory()&&
      !preparation.current()&&!preparation.scratch_current()&&!report.budget_current_bytes&&frozen.unchanged(source));
  }
  CHECK(!sm.current()&&!preparation.current());
  ::printf("C300 %s:literal unstable RF duplicate ID%u and fresh failed plan PASS\n",label,two?2:9);
}
void rf_mismatch() {
  stage="R06"; ++cases; memory_budget sm{32*mib},rm{32*mib},preparation{16*mib};
  {
    graph source{},reference{}; emit(four(),source,sm); text_ref extra{}; emit(four(true),reference,rm,&extra);
    reference.nodes[7].compat_sample=extra; fitch_test::frozen before{source},other{reference};
    rf_sampling_plan plan{}; rf_sampling_report report{}; error e{}; ++rf_calls;
    CHECK(!plan.initialize(source,reference,options(preparation),rf_sampling_objective::minimum_sum,
                           minimum_sampling_policy::full_minimum_trees,report,e));
    exact_error(e,3,"RF source/reference taxon sets differ");
    CHECK(report.attempted&&!report.prepared&&!plan.usable()&&!plan.source()&&!plan.memory()&&
      !preparation.current()&&!preparation.scratch_current()&&!report.budget_current_bytes&&
      before.unchanged(source)&&other.unchanged(reference));
  }
  CHECK(!sm.current()&&!rm.current()&&!preparation.current());
  ::puts("C300 R06:literal sorted taxon mismatch rank3 and both source owners held PASS");
}
} // namespace

int main() {
  diverse_success(0,"D01"); diverse_success(1,"D02");
  diverse_success(2,"D03"); diverse_success(3,"D04");
  diverse_duplicate(true,"D05"); diverse_duplicate(false,"D06");
  rf_success(0,"R01"); rf_success(1,"R02"); rf_success(2,"R03");
  rf_duplicate(true,"R04"); rf_duplicate(false,"R05"); rf_mismatch();
  CHECK(cases==12&&diverse_calls==6&&rf_calls==6&&rf_samples==3&&survivors==9);
  ::puts("C300 sampling sort adoptions:12 public cases,Diverse6/RF6,3 RF samples,9 owned survivors;literal order/ties/full payload/resources:PASS");
}
