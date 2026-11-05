#include "sampling_fixture.hpp"

using namespace sampling_test;
namespace {
int failures{};
void check(bool value,int line){if(!value){printf("sampling assertion failed at %d\n",line);++failures;}}
#define CHECK(expression) check(bool(expression),__LINE__)

void crossing(storage_backend source_pool,storage_backend output_pool,genome_mode source_mode,
              genome_mode output_mode,bool collisions,bool reordered) {
  memory_budget source_memory{uint64_t{32}<<20},output_memory{uint64_t{32}<<20};
  {
    load_options source_options{.memory=&source_memory,.storage=source_pool,.genomes=source_mode,.force_hash_collisions=collisions};
    load_options output_options{.memory=&output_memory,.storage=output_pool,.genomes=output_mode,.force_hash_collisions=collisions};
    graph source{};error err{};CHECK(fixture(source,source_options,err,reordered));
    tree_sampler sampler{};CHECK(sampler.initialize(source,source_options,err));CHECK(sampler.usable());
    frozen_tables frozen{source};const auto* stable_node=&source.nodes[0];const auto* stable_edge=&source.edges[0];
    // Exhaustively reach each literal completion with deterministic seeds/IDs.
    unsigned completions=0;
    for(uint64_t id=0;id<16;++id){
      graph output{};sampling_metrics metrics{};CHECK(sampler.sample(1979,id,output,output_options,metrics,err));
      CHECK(oracle_matches(source,output,1979,id,metrics));CHECK(literal_states(output,reordered));CHECK(exact_payloads(source,output));
      sampling_validation_metrics validation{};CHECK(sampler.verify(output,output_options,err,&validation));
      CHECK(validate_semantics_dense(output,output_options,err));CHECK(validation.leaves==3);
      CHECK(output.newick.size==0 && same_text(source,source.reference_id,output,output.reference_id));
      CHECK(output.strings.size()==source.strings.size() && output.samples.size()==source.samples.size());
      CHECK(output.annotations.size()==source.annotations.size());
      bool b=false,d=false;for(uint64_t n=0;n<output.nodes.size();++n){auto l=logical_node(uint64_t(output.nodes[n].source_id),reordered);b|=l==2;d|=l==4;}
      completions|=b?(d?4:2):1;
      CHECK(frozen.unchanged(source));CHECK(stable_node==&source.nodes[0]&&stable_edge==&source.edges[0]);
    }
    CHECK(completions==7);
  }
  CHECK(source_memory.current()==0&&output_memory.current()==0);
}
void rejected_corruption() {
  memory_budget source_memory{uint64_t{32}<<20},memory{uint64_t{32}<<20};
  load_options so{.memory=&source_memory},options{.memory=&memory};graph source{};error err{};
  CHECK(fixture(source,so,err));tree_sampler sampler{};CHECK(sampler.initialize(source,so,err));
  for(unsigned variant=0;variant<18;++variant){
    graph output{};sampling_metrics metrics{};CHECK(sampler.sample(1979,0,output,options,metrics,err));
    if(variant==0)output.nodes[1].source_id=-1;
    if(variant==1)output.edges[0].source_id=__INT64_MAX__;
    if(variant==2)output.nodes[1].source_id=output.nodes[0].source_id;
    if(variant==3)output.edges[0].weight=42;
    if(variant==4)output.edges[0].clade=99;
    if(variant==5)output.edges[0].parent=1;
    if(variant==6)output.nodes[1].genome=output.nodes[0].genome;
    if(variant==7)output.reference_id.size=1;
    if(variant==8)output.strings[0]='T';
    if(variant==9)output.strings[32]^=1;
    if(variant==10)output.samples[0].size=0;
    if(variant==11)output.annotations[0].size=0;
    if(variant==12)output.mutations[0].reference=3;
    if(variant==13)output.mutations[0].has_reference=false;
    if(variant==14)output.mutations[0].parent^=1;
    if(variant==15)output.mutations[0].chromosome.size=0;
    if(variant==16)output.alleles[output.mutations[output.edges[0].mutation_begin+output.edges[0].mutation_count-1].alleles_begin+1]^=1;
    if(variant==17)output.root=1;
    const bool accepted=sampler.verify(output,options,err);
    if(accepted||err.code!=errc::invalid_graph)printf("corruption variant %u accepted=%u error=%u %s\n",variant,unsigned(accepted),unsigned(err.code),err.message);
    CHECK(!accepted);CHECK(err.code==errc::invalid_graph);
  }
}
void binary_identity_extents() {
  memory_budget source_memory{uint64_t{32}<<20}, output_memory{uint64_t{32}<<20};
  for(bool empty:booleans) {
    {
      load_options so{.memory=&source_memory}, options{.memory=&output_memory};
      graph source{},output{};error err{};CHECK(fixture(source,so,err));
      if(empty)source.reference_id={source.strings.size(),0};
      CHECK(validate_semantics(source,so,err));
      tree_sampler sampler{};CHECK(sampler.initialize(source,so,err));
      frozen_tables frozen{source};sampling_metrics metrics{};
      CHECK(sampler.sample(1979,13,output,options,metrics,err));
      CHECK(sampler.verify(output,options,err)&&exact_payloads(source,output));
      if(empty) {
        const auto saved=output.reference_id;
        output.reference_id={output.strings.size(),0};
        CHECK(sampler.verify(output,options,err));
        output.reference_id={output.strings.size()+1,0};err={};
        CHECK(!sampler.verify(output,options,err)&&err.code==errc::invalid_graph);
        output.reference_id={__UINT64_MAX__,0};err={};
        CHECK(!sampler.verify(output,options,err)&&err.code==errc::invalid_graph);
        output.reference_id=saved;
      } else {
        CHECK(output.reference_id.size==5&&output.strings[output.reference_id.offset+3]==0&&
              output.strings[output.reference_id.offset+4]=='x');
        auto& suffix=output.strings[output.reference_id.offset+4];
        const auto saved=suffix;suffix='y';err={};
        CHECK(!sampler.verify(output,options,err)&&err.code==errc::invalid_graph);
        suffix=saved;
      }
      CHECK(sampler.verify(output,options,err)&&exact_payloads(source,output));
      CHECK(frozen.unchanged(source));
    }
    CHECK(source_memory.current()==0&&source_memory.scratch_current()==0&&
          output_memory.current()==0&&output_memory.scratch_current()==0);
  }
}
void lifetime_and_retry() {
  for(auto pool:pools)for(auto mode:modes){
    memory_budget output_memory{uint64_t{32}<<20};
    {graph output{};load_options options{.memory=&output_memory,.storage=pool,.genomes=mode};error err{};
      {memory_budget source_memory{uint64_t{32}<<20};load_options so{.memory=&source_memory};graph source{};
        CHECK(fixture(source,so,err));tree_sampler sampler{};CHECK(sampler.initialize(source,so,err));
        memory_budget tiny{128};
        {graph failed{};load_options to{.memory=&tiny,.storage=pool,.genomes=mode};sampling_metrics m{};
          CHECK(!sampler.sample(1979,0,failed,to,m,err));CHECK(err.code==errc::resource_limit);}
        CHECK(tiny.current()==0&&tiny.scratch_current()==0);sampling_metrics m{};
        CHECK(sampler.sample(1979,0,output,options,m,err));CHECK(sampler.verify(output,options,err));
        CHECK(!sampler.sample(1979,0,output,options,m,err));CHECK(sampler.verify(output,options,err));
      }
      CHECK(literal_states(output,false));CHECK(validate_semantics(output,options,err));
    }CHECK(output_memory.current()==0);
  }
}
void singleton_and_invalid() {
  memory_budget memory{uint64_t{16}<<20};load_options options{.memory=&memory};error err{};
  tree_sampler uninitialized{};graph blank{},output{};sampling_metrics metrics{};
  CHECK(!uninitialized.sample(0,0,output,options,metrics,err));CHECK(!uninitialized.initialize(blank,options,err));
  graph singleton{};CHECK(singleton.initialize({.nodes=1,.strings=1},options,err));singleton.strings[0]='A';singleton.reference_sequence={0,1};
  CHECK(finalize_graph(singleton,options,err));tree_sampler sampler{};CHECK(sampler.initialize(singleton,options,err));
  CHECK(sampler.sample(__UINT64_MAX__,__UINT64_MAX__,output,options,metrics,err));
  CHECK(output.nodes.size()==1&&output.edges.size()==0&&metrics.rng_draws==0);CHECK(sampler.verify(output,options,err));
  graph invalid{};CHECK(fixture(invalid,options,err));invalid.edges[0].clade=99;
  CHECK(!uninitialized.initialize(invalid,options,err));CHECK(!uninitialized.usable());
}
void one_taxon() {
  memory_budget sm{uint64_t{16}<<20},om{uint64_t{16}<<20};load_options so{.memory=&sm},options{.memory=&om};
  graph source{},out{};error err{};CHECK(source.initialize({.nodes=2,.edges=1,.mutations=1,.alleles=2,.strings=3,.samples=1},so,err));
  source.strings[0]='A';source.strings[1]=0;source.strings[2]='x';source.reference_sequence={0,1};source.samples[0]={1,2};
  source.nodes[1].sample_count=1;source.nodes[1].compat_sample_present=true;source.nodes[1].compat_sample={1,2};
  source.edges[0]={.parent=0,.child=1,.mutation_count=1,.weight=-0.0f};
  source.mutations[0]={.position=1,.parent=0,.allele_count=2};source.alleles[0]=2;source.alleles[1]=3;
  CHECK(finalize_graph(source,so,err));tree_sampler sampler{};CHECK(sampler.initialize(source,so,err));sampling_metrics metrics{};
  CHECK(sampler.sample(1979,0,out,options,metrics,err));sampling_validation_metrics verified{};CHECK(sampler.verify(out,options,err,&verified));
  CHECK(out.nodes.size()==2&&out.edges.size()==1&&verified.leaves==1&&metrics.rng_draws==0);
  CHECK(out.nodes[1].kind==node_kind::leaf&&out.nodes[1].sample_count==1&&out.nodes[1].source_id==1);
  auto cursor=out.genome_storage.begin(out.nodes[1].genome);genome_entry value{};
  CHECK(out.genome_storage.next(cursor,value)&&value.position==1&&value.base==2);CHECK(!out.genome_storage.next(cursor,value));
  CHECK(exact_payloads(source,out));
}
void high_degree_deep_unary(storage_backend pool,genome_mode mode) {
  constexpr uint64_t chain=1024,degree=273,count=chain+degree+1;
  memory_budget sm{uint64_t{32}<<20},om{uint64_t{32}<<20};load_options so{.memory=&sm,.storage=pool,.genomes=mode};
  load_options options{.memory=&om,.storage=pool,.genomes=mode};graph source{},out{};error err{};
  CHECK(source.initialize({.nodes=count,.edges=count-1,.mutations=degree,.alleles=degree,.strings=2,.samples=degree},so,err));
  source.strings[0]='A';source.strings[1]='a';source.reference_sequence={0,1};
  for(uint64_t n=1;n<=chain;++n)source.edges[n-1]={.parent=n-1,.child=n,.weight=1};
  for(uint64_t i=0;i<degree;++i){const auto child=chain+i+1;
    source.nodes[child].samples_begin=i;source.nodes[child].sample_count=1;source.nodes[child].compat_sample_present=true;
    source.nodes[child].compat_sample=source.samples[i]={1,1};
    source.edges[chain+i]={.parent=chain,.child=child,.clade=i,.mutation_begin=i,.mutation_count=1,.weight=float(i)};
    source.mutations[i]={.position=1,.parent=0,.alleles_begin=i,.allele_count=1};source.alleles[i]=1;}
  CHECK(finalize_graph(source,so,err));tree_sampler sampler{};CHECK(sampler.initialize(source,so,err));sampling_metrics metrics{};
  CHECK(sampler.sample(1979,9,out,options,metrics,err));sampling_validation_metrics validation{};CHECK(sampler.verify(out,options,err,&validation));
  CHECK(out.nodes.size()==count&&out.edges.size()==count-1&&validation.leaves==degree&&metrics.rng_draws==0);
  CHECK(out.nodes[chain].outgoing_count==degree);
  for(uint64_t n=0;n<count;++n){CHECK(out.nodes[n].source_id==int64_t(n));
    auto cursor=out.genome_storage.begin(out.nodes[n].genome);genome_entry value{};
    if(n>chain)CHECK(out.genome_storage.next(cursor,value)&&value.position==1&&value.base==1);
    CHECK(!out.genome_storage.next(cursor,value));}
  CHECK(exact_payloads(source,out));
}
void exact_private_caps(storage_backend pool,genome_mode mode) {
  memory_budget sm{uint64_t{32}<<20};load_options so{.memory=&sm};graph source{};error err{};
  CHECK(fixture(source,so,err));tree_sampler sampler{};CHECK(sampler.initialize(source,so,err));uint64_t peak{};
  {memory_budget memory{uint64_t{32}<<20};load_options options{.memory=&memory,.storage=pool,.genomes=mode};
    {graph output{};sampling_metrics metrics{};CHECK(sampler.sample(1979,13,output,options,metrics,err));peak=memory.peak();}
    CHECK(memory.current()==0&&memory.scratch_current()==0);}
  CHECK(peak>1);
  for(bool short_by_one:booleans){memory_budget memory{peak-uint64_t(short_by_one)};
    load_options options{.memory=&memory,.storage=pool,.genomes=mode};
    {graph output{};sampling_metrics metrics{};const bool sampled=sampler.sample(1979,13,output,options,metrics,err);
      CHECK(sampled!=short_by_one);if(short_by_one)CHECK(err.code==errc::resource_limit);
      else CHECK(literal_states(output,false)&&exact_payloads(source,output));}
    CHECK(memory.current()==0&&memory.scratch_current()==0);}
  memory_budget retry_memory{peak};load_options retry_options{.memory=&retry_memory,.storage=pool,.genomes=mode};
  graph retry{};sampling_metrics metrics{};CHECK(sampler.sample(1979,13,retry,retry_options,metrics,err));
  CHECK(literal_states(retry,false));
}
void literal_vectors() {
  memory_budget sm{uint64_t{16}<<20},om{uint64_t{16}<<20};load_options so{.memory=&sm},options{.memory=&om};
  graph source{};error err{};CHECK(fixture(source,so,err));tree_sampler sampler{};CHECK(sampler.initialize(source,so,err));
  const uint64_t ids[]{0,1,13},counts[]{5,4,6},draws[]{2,1,2};
  const uint64_t edges[3][6]{{1,5,7,8,9,0},{0,2,3,4,0,0},{1,6,7,10,11,12}};
  for(unsigned i=0;i<3;++i){graph output{};sampling_metrics m{};CHECK(sampler.sample(1979,ids[i],output,options,m,err));
    CHECK(output.edges.size()==counts[i]&&m.rng_draws==draws[i]);
    for(uint64_t j=0;j<counts[i];++j)CHECK(output.edges[j].source_id==int64_t(edges[i][j]));}
}
void unbiased_rejection_vector() {
  memory_budget sm{uint64_t{16}<<20},om{uint64_t{16}<<20};load_options so{.memory=&sm},options{.memory=&om};
  graph source{},out{};error err{};CHECK(source.initialize({.nodes=5,.edges=6,.strings=2,.samples=1},so,err));
  source.strings[0]='A';source.strings[1]='a';source.reference_sequence={0,1};source.samples[0]={1,1};
  source.nodes[4].sample_count=1;source.nodes[4].compat_sample_present=true;source.nodes[4].compat_sample={1,1};
  for(uint64_t i=0;i<3;++i){source.edges[i]={.parent=0,.child=i+1};source.edges[i+3]={.parent=i+1,.child=4};}
  CHECK(finalize_graph(source,so,err));tree_sampler sampler{};CHECK(sampler.initialize(source,so,err));
  // Invert the stream initialization so its first raw value is avalanche(0)=0.
  // With bound3 the rejection threshold is1, so that value MUST be rejected.
  const uint64_t seed=(uint64_t(0)-0x9e3779b97f4a7c15ULL)^avalanche(0x9e3779b97f4a7c15ULL);
  sampling_metrics metrics{};CHECK(sampler.sample(seed,0,out,options,metrics,err));
  CHECK(metrics.rng_draws==2&&out.edges[0].source_id==int64_t(0xe220a8397b1dcdafULL%3));
  CHECK(sampler.verify(out,options,err));
}
}
int main(){
  // 32 source/output policy crossings, each with true node+edge runtime permutations.
  for(auto source_pool:pools)for(auto output_pool:pools)for(auto source_mode:modes)for(auto output_mode:modes)
    for(bool collisions:booleans)for(bool reordered:booleans)crossing(source_pool,output_pool,source_mode,output_mode,collisions,reordered);
  rejected_corruption();lifetime_and_retry();singleton_and_invalid();one_taxon();literal_vectors();unbiased_rejection_vector();
  binary_identity_extents();
  for(auto pool:pools)for(auto mode:modes){high_degree_deep_unary(pool,mode);exact_private_caps(pool,mode);}
  if(!failures)printf("sampling exact local-choice/state/payload tests passed\n");return failures?1:0;
}
