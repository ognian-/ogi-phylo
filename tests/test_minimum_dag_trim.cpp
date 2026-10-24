#include "uniform_minimum_fixture.hpp"
#include <ogi_phylo/working_fitch.hpp>
#include <stdio.h>
using namespace ogi_phylo;
namespace mt=minimum_test;namespace ut=uniform_minimum_test;
namespace {
int failures{};void check(bool v,int line){if(!v){fprintf(stderr,"minimum DAG trim science assertion at %d\n",line);++failures;}}
#define CHECK(v) check(bool(v),__LINE__)
#define REQUIRE(v) do{if(!(v)){check(false,__LINE__);return;}}while(false)
load_options options(memory_budget& m,storage_backend b,genome_mode g,unsigned workers=1,const graph* context=nullptr){
  load_options out{.memory=&m,.storage=b,.genomes=g,.workers=workers,.max_nodes=64,.max_edges=128};
  if(context)out.root_boundary={&context->genome_storage,context->nodes[context->root].genome};return out;}
struct ledger{uint64_t current,peak,allocations,copies,scratch,scratch_peak;};
ledger observe(const memory_budget& m){return {m.current(),m.peak(),m.allocation_count(),m.tracked_copy_bytes(),m.scratch_current(),m.scratch_peak()};}
bool same(ledger a,ledger b){return a.current==b.current&&a.peak==b.peak&&a.allocations==b.allocations&&a.copies==b.copies&&a.scratch==b.scratch&&a.scratch_peak==b.scratch_peak;}
void binary_names(graph& g){g.strings[32]='a';g.strings[33]='a';g.strings[34]=0;g.strings[35]='a';g.strings[36]='a';
  g.samples[0]={32,1};g.samples[1]={33,2};g.samples[2]={35,2};
  for(uint64_t i=0;i<g.nodes.size();++i){auto& n=g.nodes[i];if(n.sample_count)n.compat_sample=g.samples[n.samples_begin];}}
// Exact source-record inclusion: trap worlds cost5/4/4; exclude node2/edges1,5,6.
bool exact(const graph& source,const graph& out,const mt::model& literal,bool records,bool reordered){
  const uint64_t nodes=records?7:9,edges=records?8:15;uint64_t mutations{},alleles{};
  bool want_nodes[mt::node_cap]{},want_edges[mt::edge_cap]{},seen_nodes[mt::node_cap]{},seen_edges[mt::edge_cap]{};
  for(uint64_t n=0;n<literal.nodes;++n)if(!records||n!=2)want_nodes[mt::node_id(literal,n,reordered)]=true;
  for(uint64_t e=0;e<literal.edges;++e)if(!records||(e!=1&&e!=5&&e!=6)){const auto id=mt::edge_id(literal,e,reordered);want_edges[id]=true;
    mutations+=source.edges[id].mutation_count;for(uint64_t k=0;k<source.edges[id].mutation_count;++k)alleles+=source.mutations[source.edges[id].mutation_begin+k].allele_count;}
  if(out.nodes.size()!=nodes||out.edges.size()!=edges||out.mutations.size()!=mutations||out.alleles.size()!=alleles||out.format!=source.format||
     out.newick.offset||out.newick.size||out.strings.size()!=source.strings.size()||out.samples.size()!=source.samples.size()||
     out.annotations.size()!=source.annotations.size()||!sampling_test::exact_payloads(source,out))return false;
  for(uint64_t i=0;i<source.strings.size();++i)if(source.strings[i]!=out.strings[i])return false;
  for(uint64_t n=0;n<nodes;++n){const auto id=out.nodes[n].source_id;if(id<0||uint64_t(id)>=literal.nodes||!want_nodes[id]||seen_nodes[id])return false;seen_nodes[id]=true;
    auto a=source.genome_storage.begin(source.nodes[id].genome),b=out.genome_storage.begin(out.nodes[n].genome);
    for(;;){genome_entry x{},y{};const auto ax=source.genome_storage.next(a,x),by=out.genome_storage.next(b,y);if(ax!=by)return false;if(!ax)break;if(x.position!=y.position||x.base!=y.base)return false;}}
  for(uint64_t e=0;e<edges;++e){const auto id=out.edges[e].source_id;if(id<0||uint64_t(id)>=literal.edges||!want_edges[id]||seen_edges[id])return false;seen_edges[id]=true;}
  return true;
}
struct frozen_owner{alignas(fitch_test::frozen) unsigned char bytes[sizeof(fitch_test::frozen)]{};fitch_test::frozen* value{};
  ~frozen_owner(){if(value)value->~frozen();}void capture(const graph& g){value=::new(bytes) fitch_test::frozen{g};}};
void science(ut::variant kind,storage_backend backing,genome_mode genomes,unsigned workers,bool reordered,bool binary,bool boundary=false){
  const bool records=kind==ut::variant::records;const uint64_t minimum=records?4+uint64_t(boundary):0;
  const auto literal=records?mt::trap(boundary):ut::model(kind);memory_budget output_memory{32*mt::mib},verify_memory{16*mt::mib};graph output{};frozen_owner saved{};error e{};
  {
    memory_budget source_memory{32*mt::mib},controller{16*mt::mib};graph source{};
    REQUIRE(mt::emit(literal,source,options(source_memory,backing,genomes),e,records,reordered));
    if(kind==ut::variant::duplicate){constexpr unsigned duplicate_nodes[]{3,4,5};for(auto original:duplicate_nodes){auto& n=source.nodes[mt::node_id(literal,original,reordered)];source.strings[n.label.offset]='U';n.annotations_begin=0;}}
    if(binary)binary_names(source);fitch_test::frozen frozen{source};mt::worlds worlds{};REQUIRE(worlds.enumerate(source));
    uint64_t minima{};for(uint64_t i=0;i<worlds.count;++i)minima+=worlds.values[i].cost==minimum;
    CHECK(worlds.count==(records?3u:4u)&&worlds.minimum()==minimum&&minima==(records?2u:4u));
    if(records)CHECK(source.mutations.size()==9+uint64_t(boundary)&&source.alleles.size()==12+uint64_t(boundary));
    {
      minimum_mutation_plan plan{};minimum_mutation_report prepared{};REQUIRE(plan.initialize(source,options(controller,backing,genomes,1,&source),prepared,e));
      CHECK(plan.sampling_policy()==minimum_sampling_policy::local_edges&&!plan.minimum_trees()&&!prepared.count_payload_bytes&&prepared.minimum_mutations==minimum);
      const auto control=observe(controller);unsigned char plan_bytes[sizeof plan]{};memcpy(plan_bytes,&plan,sizeof plan);
      minimum_trim_report r{};REQUIRE(plan.trim(output,options(output_memory,backing,genomes,workers),r,e));const auto& p=r.projection;
      CHECK(r.attempted&&r.complete&&!r.cancelled&&r.problem==errc::none&&r.source_nodes==literal.nodes&&r.source_edges==literal.edges&&r.minimum_mutations==minimum&&
        p.selected_nodes==(records?7u:9u)&&p.selected_edges==(records?8u:15u)&&p.selected_mutations==(records?6+uint64_t(boundary):0)&&
        p.selected_alleles==(records?9+uint64_t(boundary):0)&&p.clades==(records?7u:12u)&&p.source_edges_examined==(records?9u:15u)&&
        !p.rng_draws&&!p.selection_signature&&!p.choice_groups&&p.payload_copied_bytes&&
        r.budget_current_bytes==output_memory.current()&&r.budget_peak_bytes==output_memory.peak()&&!output_memory.scratch_current());
      REQUIRE(exact(source,output,literal,records,reordered));minimum_trim_validation_report verified{};
      REQUIRE(plan.verify_trim(output,options(verify_memory,backing,genomes,workers),verified,e));
      CHECK(verified.attempted&&verified.complete&&!verified.cancelled&&verified.problem==errc::none&&verified.minimum_mutations==minimum&&
        verified.validation.nodes==output.nodes.size()&&verified.validation.edges==output.edges.size()&&!verified.budget_current_bytes&&!verify_memory.current()&&!verify_memory.scratch_current()&&
        frozen.unchanged(source)&&same(control,observe(controller))&&!memcmp(plan_bytes,&plan,sizeof plan));
      // Count the retained physical completions; this is not a TREE-only trim.
      memory_budget count_memory{16*mt::mib};minimum_mutation_plan counted{};minimum_mutation_report count{};
      REQUIRE(counted.initialize(output,options(count_memory,backing,genomes,1,&output),minimum_sampling_policy::full_minimum_trees,count,e));
      CHECK(count.minimum_mutations==minimum&&count.minimum_trees==(records?2u:4u)&&counted.minimum_trees()==count.minimum_trees);
      if(records){memory_budget sample_memory{16*mt::mib},work_memory{16*mt::mib};graph tree{};tree_sampler sampler{};sampling_metrics sample{};working_tree work{};working_fitch_metrics score{};
        REQUIRE(sampler.initialize(counted,e)&&sampler.sample(1979,12,tree,options(sample_memory,backing,genomes,1,&output),sample,e)&&work.initialize(tree,options(work_memory,backing,genomes,1,&tree),e)&&
          score_working_tree(work,verify_memory,{2,8,1000000},score,e));CHECK(sample.selected_mutations==minimum&&score.score==2+uint64_t(boundary));}
      CHECK(exact(source,output,literal,records,reordered)&&frozen.unchanged(source));saved.capture(output);
    }
    CHECK(!controller.current()&&frozen.unchanged(source));
  }
  CHECK(saved.value&&saved.value->unchanged(output)&&validate_semantics(output,options(verify_memory,backing,genomes,1,&output),e)&&
    validate_semantics_dense(output,options(verify_memory,backing,genomes,1,&output),e)&&!verify_memory.current()&&!verify_memory.scratch_current());
}
} // namespace
int main(){science(ut::variant::records,storage_backend::chain,genome_mode::shared,1,false,false);
  science(ut::variant::records,storage_backend::cdra,genome_mode::copied,4,true,true);
  science(ut::variant::records,storage_backend::chain,genome_mode::shared,4,false,false,true);
  science(ut::variant::four,storage_backend::chain,genome_mode::shared,1,false,false);
  science(ut::variant::duplicate,storage_backend::cdra,genome_mode::copied,4,true,true);
  if(!failures)puts("exact all-minimum DAG closure/ties/record objective, owned payload and source-free P1P4 configurations pass");return failures?1:0;}
