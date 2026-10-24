#include "minimum_sampling_fixture.hpp"
#include "counted_sampling_guard_fixture.hpp"
#include <stdio.h>
using namespace ogi_phylo;
namespace mt=minimum_test;namespace cg=counted_guard_test;
namespace {
constexpr uint64_t mib=uint64_t{1}<<20;
int failures{};void check(bool okay,int line){if(!okay){fprintf(stderr,"minimum DAG trim guard at %d\n",line);++failures;}}
#define CHECK(v) check(bool(v),__LINE__)
#define REQUIRE(v) do{if(!(v)){check(false,__LINE__);return;}}while(false)
load_options options(memory_budget& memory,storage_backend backend=storage_backend::chain){return {.memory=&memory,.storage=backend,
  .force_hash_collisions=true,.workers=1,.max_nodes=1024,.max_edges=4096};}
struct ledger{uint64_t current,peak,allocations,copies,scratch,scratch_peak;};
ledger observe(const memory_budget& m){return {m.current(),m.peak(),m.allocation_count(),m.tracked_copy_bytes(),m.scratch_current(),m.scratch_peak()};}
bool same(ledger a,ledger b){return a.current==b.current&&a.peak==b.peak&&a.allocations==b.allocations&&a.copies==b.copies&&a.scratch==b.scratch&&a.scratch_peak==b.scratch_peak;}
template<class T>struct bytes{unsigned char value[sizeof(T)]{};explicit bytes(const T& t){memcpy(value,&t,sizeof t);}
  bool unchanged(const T& t)const{return !memcmp(value,&t,sizeof t);}};
bool surviving_family(const graph& out,memory_budget& scratch,error& e){
  if(out.nodes.size()!=194||out.edges.size()!=257||out.mutations.size()||out.alleles.size()||out.samples.size()!=64||
     out.strings.size()!=195||out.reference_sequence.offset||out.reference_sequence.size!=3)return false;
  for(unsigned p=0;p<3;++p)if(out.strings[p]!='A')return false;
  for(unsigned i=0;i<64;++i){const auto text=out.samples[i];if(text.offset!=3+3*i||text.size!=3||out.strings[text.offset]!='L'||
      out.strings[text.offset+1]!='0'+i/10||out.strings[text.offset+2]!='0'+i%10)return false;}
  bool nodes[194]{},edges[257]{};uint64_t leaves{};
  for(uint64_t i=0;i<out.nodes.size();++i){const auto& n=out.nodes[i];if(n.source_id<0||n.source_id>=194||nodes[n.source_id]||n.genome.count)return false;nodes[n.source_id]=true;
    if(n.kind==node_kind::leaf){if(n.incoming_count!=2)return false;++leaves;}}
  for(uint64_t i=0;i<out.edges.size();++i){const auto& edge=out.edges[i];if(edge.source_id<0||edge.source_id>=257||edges[edge.source_id])return false;edges[edge.source_id]=true;
    const float weight=edge.source_id?float(edge.source_id):-0.0f;uint32_t a{},b{};memcpy(&a,&weight,4);memcpy(&b,&edge.weight,4);if(a!=b)return false;}
  return leaves==64&&validate_semantics(out,{.memory=&scratch},e)&&validate_semantics_dense(out,{.memory=&scratch},e);
}
bool exact_family(const graph& source,const graph& out,memory_budget& scratch,error& e){return surviving_family(out,scratch,e)&&sampling_test::exact_payloads(source,out);}
void oversized_family(storage_backend backend){memory_budget output_memory{32*mib},scratch{16*mib};error e{};
  {graph owned{};
    {memory_budget source_memory{64*mib},plan_memory{16*mib},count_memory{16*mib};graph source{};
      REQUIRE(cg::emit(64,false,source,options(source_memory,backend),e));minimum_mutation_plan counted{},plan{};minimum_mutation_report preparation{};
      CHECK(!counted.initialize(source,options(count_memory,backend),minimum_sampling_policy::full_minimum_trees,preparation,e)&&e.code==errc::overflow&&
        !counted.usable()&&!counted.minimum_trees()&&!count_memory.current()&&preparation.count_payload_bytes>=8*194);
      REQUIRE(plan.initialize(source,options(plan_memory,backend),preparation,e));
      CHECK(plan.sampling_policy()==minimum_sampling_policy::local_edges&&!plan.minimum_mutations()&&!plan.minimum_trees()&&!preparation.count_payload_bytes);
      fitch_test::frozen frozen{source};const bytes saved{plan};const auto source_before=observe(source_memory),plan_before=observe(plan_memory);
      minimum_trim_report r{};REQUIRE(plan.trim(owned,options(output_memory,backend),r,e));
      CHECK(r.attempted&&r.complete&&!r.cancelled&&r.problem==errc::none&&r.source_nodes==194&&r.source_edges==257&&!r.minimum_mutations&&
        r.projection.selected_nodes==194&&r.projection.selected_edges==257&&!r.projection.selected_mutations&&!r.projection.selected_alleles&&
        !r.projection.rng_draws&&!r.projection.choice_groups&&!r.projection.selection_signature&&r.projection.payload_copied_bytes&&
        r.budget_current_bytes==output_memory.current()&&r.budget_peak_bytes==output_memory.peak()&&!output_memory.scratch_current());
      minimum_trim_validation_report v{};REQUIRE(plan.verify_trim(owned,options(scratch,backend),v,e));
      CHECK(v.attempted&&v.complete&&!v.cancelled&&v.source_nodes==194&&v.source_edges==257&&!v.minimum_mutations&&
        !v.budget_current_bytes&&!scratch.current()&&!scratch.scratch_current()&&exact_family(source,owned,scratch,e)&&frozen.unchanged(source)&&
        saved.unchanged(plan)&&same(source_before,observe(source_memory))&&same(plan_before,observe(plan_memory)));
    }
    CHECK(surviving_family(owned,scratch,e));
  }CHECK(!output_memory.current()&&!scratch.current());
}
void domains_and_caps(storage_backend backend){memory_budget source_memory{32*mib},plan_memory{16*mib},output_memory{16*mib},scratch{16*mib};graph source{};error e{};
  REQUIRE(mt::emit(mt::trap(),source,options(source_memory,backend),e,true));minimum_mutation_plan plan{};minimum_mutation_report preparation{};
  REQUIRE(plan.initialize(source,options(plan_memory,backend),preparation,e));CHECK(plan.minimum_mutations()==4);
  fitch_test::frozen frozen{source};const bytes saved{plan};const auto source_before=observe(source_memory),plan_before=observe(plan_memory);
  const auto unchanged=[&](){return frozen.unchanged(source)&&saved.unchanged(plan)&&same(source_before,observe(source_memory))&&same(plan_before,observe(plan_memory));};
  const auto rejected=[&](const load_options& o,memory_budget& watched){graph fresh{};minimum_trim_report r{};const auto before=observe(watched);
    CHECK(!plan.trim(fresh,o,r,e)&&!r.attempted&&!r.complete&&!fresh.memory&&same(before,observe(watched))&&unchanged());};
  auto o=options(output_memory,backend);o.memory=nullptr;rejected(o,output_memory);
  o=options(output_memory,backend);o.workers=0;rejected(o,output_memory);o.workers=257;rejected(o,output_memory);
  o=options(source_memory,backend);rejected(o,source_memory);o=options(plan_memory,backend);rejected(o,plan_memory);
  o=options(output_memory,backend);o.root_boundary={&source.genome_storage,source.nodes[3].genome};REQUIRE(o.root_boundary.genome.count);rejected(o,output_memory);
  {graph fresh{};minimum_mutation_plan unready{};minimum_trim_report r{};const auto before=observe(output_memory);
    CHECK(!unready.trim(fresh,options(output_memory,backend),r,e)&&!r.attempted&&!fresh.memory&&same(before,observe(output_memory)));}
  {minimum_trim_report r{};const auto before=observe(output_memory);CHECK(!plan.trim(source,options(output_memory,backend),r,e)&&!r.attempted&&same(before,observe(output_memory))&&unchanged());}
  ogi::stop_source stop{};REQUIRE(stop.request_stop());
  {graph fresh{};minimum_trim_report r{};const auto before=observe(output_memory);
    CHECK(!plan.trim(fresh,options(output_memory,backend),r,e,stop.get_token())&&r.attempted&&r.cancelled&&!r.complete&&!fresh.memory&&
      !r.projection.selected_nodes&&same(before,observe(output_memory))&&unchanged());}
  {memory_budget tiny{1};{graph partial{};minimum_trim_report r{};CHECK(!plan.trim(partial,options(tiny,backend),r,e)&&e.code==errc::resource_limit&&
      r.attempted&&!r.complete&&r.problem==errc::resource_limit&&r.budget_current_bytes==tiny.current()&&!tiny.scratch_current()&&unchanged());}CHECK(!tiny.current());}
  for(unsigned edge=0;edge<2;++edge){graph fresh{};minimum_trim_report r{};o=options(output_memory,backend);o.max_nodes=edge?7:6;o.max_edges=edge?7:8;
    CHECK(!plan.trim(fresh,o,r,e)&&e.code==errc::resource_limit&&r.attempted&&!r.complete&&!fresh.memory&&!output_memory.current()&&!output_memory.scratch_current()&&unchanged());}
  {graph complete{};minimum_trim_report r{};o=options(output_memory,backend);o.max_nodes=7;o.max_edges=8;
    o.root_boundary={&source.genome_storage,source.nodes[source.root].genome};REQUIRE(plan.trim(complete,o,r,e));
    CHECK(r.complete&&r.minimum_mutations==4&&r.projection.selected_nodes==7&&r.projection.selected_edges==8&&
      r.projection.selected_mutations==6&&r.projection.selected_alleles==9&&sampling_test::exact_payloads(source,complete)&&unchanged());
    fitch_test::frozen original{complete};const auto before=observe(output_memory);CHECK(!plan.trim(complete,o,r,e)&&!r.attempted&&original.unchanged(complete)&&same(before,observe(output_memory))&&unchanged());
    const auto verify_rejected=[&](const load_options& v,memory_budget& watched){minimum_trim_validation_report vr{};const auto old=observe(watched);
      CHECK(!plan.verify_trim(complete,v,vr,e)&&!vr.attempted&&!vr.complete&&same(old,observe(watched))&&original.unchanged(complete)&&unchanged());};
    verify_rejected(options(source_memory,backend),source_memory);verify_rejected(options(plan_memory,backend),plan_memory);verify_rejected(options(output_memory,backend),output_memory);
    minimum_trim_validation_report vr{};const auto old=observe(scratch);CHECK(!plan.verify_trim(complete,options(scratch,backend),vr,e,stop.get_token())&&
      vr.attempted&&vr.cancelled&&!vr.complete&&!vr.workspace_bytes&&same(old,observe(scratch))&&original.unchanged(complete)&&unchanged());
    REQUIRE(plan.verify_trim(complete,options(scratch,backend),vr,e));CHECK(vr.complete&&!vr.budget_current_bytes&&!scratch.current()&&original.unchanged(complete)&&unchanged());
  }CHECK(!output_memory.current()&&!scratch.current());
}
void exact_verifier(){memory_budget source_memory{32*mib},plan_memory{16*mib},candidate_memory{32*mib},scratch{16*mib};graph source{},trimmed{},missing{},extra{};error e{};
  REQUIRE(mt::emit(mt::trap(),source,options(source_memory),e,true));minimum_mutation_plan plan{};minimum_mutation_report preparation{};
  REQUIRE(plan.initialize(source,options(plan_memory),preparation,e));fitch_test::frozen frozen{source};const bytes saved{plan};const auto before=observe(plan_memory);
  minimum_trim_report r{};REQUIRE(plan.trim(trimmed,options(candidate_memory),r,e));minimum_trim_validation_report vr{};
  tree_sampler sampler{};sampling_metrics selected{};REQUIRE(sampler.initialize(plan,e)&&sampler.sample(1979,12,missing,options(candidate_memory),selected,e)&&
    sampler.verify(missing,options(scratch),e));
  CHECK(!plan.verify_trim(missing,options(scratch),vr,e)&&e.code==errc::invalid_graph&&!vr.complete);
  // This independently emitted candidate is semantically valid and embeds ALL
  // physical source IDs, including the strictly nonminimum branch.
  REQUIRE(mt::emit(mt::trap(),extra,options(candidate_memory),e,true));extra.newick={};
  for(uint64_t i=0;i<extra.nodes.size();++i)extra.nodes[i].source_id=int64_t(i);for(uint64_t i=0;i<extra.edges.size();++i)extra.edges[i].source_id=int64_t(i);
  REQUIRE(validate_semantics(extra,options(scratch),e));CHECK(!plan.verify_trim(extra,options(scratch),vr,e)&&e.code==errc::invalid_graph&&!vr.complete);
  const auto id=trimmed.nodes[1].source_id;trimmed.nodes[1].source_id=trimmed.nodes[0].source_id;
  CHECK(!plan.verify_trim(trimmed,options(scratch),vr,e)&&e.code==errc::invalid_graph&&!vr.complete);trimmed.nodes[1].source_id=id;
  const auto weight=trimmed.edges[0].weight;trimmed.edges[0].weight=weight+0.5f;
  CHECK(!plan.verify_trim(trimmed,options(scratch),vr,e)&&e.code==errc::invalid_graph&&!vr.complete);trimmed.edges[0].weight=weight;
  REQUIRE(plan.verify_trim(trimmed,options(scratch),vr,e));CHECK(vr.complete&&frozen.unchanged(source)&&saved.unchanged(plan)&&same(before,observe(plan_memory))&&!scratch.current());
}
} // namespace
int main(){for(auto backend:sampling_test::pools){oversized_family(backend);domains_and_caps(backend);}exact_verifier();
  if(!failures)puts("minimum DAG trim guards pass: cost-only2^64/full-count overflow, shared children, exact ties/records/caps, aliases/boundary/quota/stops and source-free ownership");return failures?1:0;}
