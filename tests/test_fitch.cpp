#include "fitch_fixture.hpp"
using namespace fitch_test;
namespace {
int failures{};
void check(bool value,int line){if(!value){printf("Fitch assertion failed at %d\n",line);++failures;}}
#define CHECK(x) check(bool(x),__LINE__)
void crossing(storage_backend sp,storage_backend op,genome_mode sm,genome_mode om,bool collisions,bool reordered){
  memory_budget source_memory{uint64_t{32}<<20},output_memory{uint64_t{32}<<20};
  {load_options so{.memory=&source_memory,.storage=sp,.genomes=sm,.force_hash_collisions=collisions};
    load_options oo{.memory=&output_memory,.storage=op,.genomes=om,.force_hash_collisions=collisions};
    graph source{};error err{};CHECK(fixture(source,so,err,reordered));tree_fitch owner{};CHECK(owner.initialize(source,so,err));
    frozen snapshot{source};const auto* stable_node=&source.nodes[0];const auto* stable_edge=&source.edges[0];
    constexpr uint64_t tiles[]{1,4,16};for(uint64_t tile:tiles){graph output{};fitch_metrics m{};fitch_options algorithm{.tile_sites=tile};
      const bool success=owner.reassign(output,oo,algorithm,m,err);if(!success)printf("reassign error %u %s\n",unsigned(err.code),err.message);CHECK(success);if(!success)continue;
      uint64_t score{},ua{};CHECK(exact(source,output,score,ua,err));CHECK(score==6&&ua==2);CHECK(m.score==score&&m.ua_score==ua);
      CHECK(m.active_sites==6&&m.dp_passes==2&&m.node_site_cells==72&&m.edge_site_cells==60&&m.mutations==score&&m.alleles==score);
      CHECK(m.source_score>=m.score&&m.workspace_bytes>0);fitch_validation_metrics v{};CHECK(owner.verify(output,oo,algorithm,err,&v));
      CHECK(v.score==score&&v.ua_score==ua&&v.leaves==4&&v.active_sites==6);CHECK(validate_semantics_dense(output,oo,err));
      CHECK(base(output,runtime(1,reordered),1)==0&&base(output,runtime(1,reordered),3)==1&&base(output,runtime(1,reordered),5)==0);
      const auto* output_node=&output.nodes[0];const auto* output_edge=&output.edges[0];
      CHECK(owner.verify(output,oo,algorithm,err));CHECK(output_node==&output.nodes[0]&&output_edge==&output.edges[0]);
      CHECK(snapshot.unchanged(source)&&stable_node==&source.nodes[0]&&stable_edge==&source.edges[0]);}
  }CHECK(source_memory.current()==0&&output_memory.current()==0);
}
// Exhaustive internal-state enumeration, independent of the DP oracle.
void exhaustive_and_tie(){
  for(unsigned pattern=0;pattern<16;++pattern){memory_budget memory{uint64_t{16}<<20},out_memory{uint64_t{16}<<20};load_options o{.memory=&memory},oo{.memory=&out_memory};
    graph source{},output{};error err{};CHECK(source.initialize({.nodes=4,.edges=3,.mutations=3,.alleles=3,.strings=2,.samples=2},o,err));
    source.strings[0]='A';source.strings[1]='x';source.reference_sequence={0,1};source.samples[0]=source.samples[1]={1,1};
    for(uint64_t e=0;e<3;++e){source.edges[e]={.parent=e?uint64_t{1}:uint64_t{0},.child=e+1,.clade=e?e-1:0,.mutation_begin=e,.mutation_count=1};
      source.mutations[e]={.position=1,.parent=e?3:0,.alleles_begin=e,.allele_count=1};source.alleles[e]=e?int32_t((pattern>>(2*(e-1)))&3):3;}
    for(uint64_t n=2;n<4;++n){source.nodes[n].samples_begin=n-2;source.nodes[n].sample_count=1;}
    CHECK(finalize_graph(source,o,err));tree_fitch owner{};CHECK(owner.initialize(source,o,err));fitch_metrics m{};CHECK(owner.reassign(output,oo,{},m,err));
    const int32_t a=int32_t(pattern&3),b=int32_t((pattern>>2)&3);uint64_t minimum=99,subtree_minimum=99;uint8_t mask{};
    for(int32_t internal=0;internal<4;++internal){const uint64_t subtree=uint64_t(internal!=a)+uint64_t(internal!=b);
      const auto cost=subtree+uint64_t(internal!=0);if(cost<minimum)minimum=cost;
      if(subtree<subtree_minimum){subtree_minimum=subtree;mask=uint8_t(1u<<internal);}else if(subtree==subtree_minimum)mask|=uint8_t(1u<<internal);}
    int32_t expected{};if(!(mask&1))while(!(mask&(1u<<expected)))++expected;
    CHECK(m.score==minimum&&base(output,1,1)==expected);CHECK(owner.verify(output,oo,{},err));
    if(a==1&&b==2)CHECK(expected==1&&m.score==2); // Parent A ties conditionally but is OUTSIDE subtree optimum.
  }
}
void corruption(){memory_budget sm{uint64_t{32}<<20},om{uint64_t{32}<<20};load_options so{.memory=&sm},oo{.memory=&om};graph source{};error err{};
  CHECK(fixture(source,so,err));tree_fitch owner{};CHECK(owner.initialize(source,so,err));
  for(unsigned variant=0;variant<17;++variant){graph out{};fitch_metrics m{};CHECK(owner.reassign(out,oo,{},m,err));
    if(variant==0)out.nodes[1].source_id^=1;if(variant==1)out.edges[0].source_id^=1;if(variant==2)out.edges[0].weight=99;
    if(variant==3)out.edges[1].clade=99;if(variant==4)out.edges[1].parent=0;if(variant==5)out.nodes[1].genome=out.nodes[0].genome;
    if(variant==6)out.nodes[2].genome=out.nodes[0].genome;if(variant==7)out.reference_id.size=0;if(variant==8)out.strings[0]='C';
    if(variant==9)out.strings[32]^=1;if(variant==10)out.samples[0].size=0;if(variant==11)out.annotations[0].size=0;
    if(variant==12)out.mutations[0].parent^=1;if(variant==13)out.mutations[0].has_reference=false;
    if(variant==14)out.mutations[0].reference^=1;if(variant==15)out.mutations[0].chromosome={19,2};if(variant==16)out.alleles[0]^=1;
    CHECK(!owner.verify(out,oo,{},err));CHECK(err.code==errc::invalid_graph);}
}
bool two_site_tree(graph& g,const load_options& o,error& err,bool extra){
  if(!g.initialize({.nodes=4,.edges=3,.mutations=extra?uint64_t{5}:uint64_t{2},.alleles=extra?uint64_t{5}:uint64_t{2},.strings=3,.samples=2},o,err))return false;
  g.strings[0]=g.strings[1]='A';g.strings[2]='x';g.reference_sequence={0,2};g.samples[0]=g.samples[1]={2,1};
  for(uint64_t n=2;n<4;++n){g.nodes[n].samples_begin=n-2;g.nodes[n].sample_count=1;}
  uint64_t at{};
  for(uint64_t e=0;e<3;++e){auto& edge=g.edges[e];edge={.parent=e?uint64_t{1}:uint64_t{0},.child=e+1,.clade=e?e-1:0,.mutation_begin=at};
    auto add=[&](int32_t p,int32_t parent,int32_t child){g.mutations[at]={.position=p,.parent=parent,.reference=0,.has_reference=true,.alleles_begin=at,.allele_count=1};g.alleles[at++]=child;++edge.mutation_count;};
    if(extra){if(e==0){add(1,0,1);add(2,0,1);}else{if(e==2)add(1,1,2);add(2,1,0);}}
    else if(e)add(1,0,e==1?1:2);
  }return finalize_graph(g,o,err);
}
void semantic_valid_policy_corruption(){memory_budget sm{uint64_t{16}<<20},om{uint64_t{16}<<20};load_options so{.memory=&sm},oo{.memory=&om};error err{};graph source{};
  CHECK(two_site_tree(source,so,err,false));tree_fitch owner{};CHECK(owner.initialize(source,so,err));
  // Canonical, full-semantic-valid and globally minimum score2, but inner A
  // violates subtree-mask tie policy: expected C (A only ties conditionally).
  {graph wrong_tie{};CHECK(two_site_tree(wrong_tie,oo,err,false));CHECK(validate_semantics(wrong_tie,oo,err));
    CHECK(wrong_tie.mutations.size()==2&&base(wrong_tie,1,1)==0);CHECK(!owner.verify(wrong_tie,oo,{},err));}
  // Source mutations contain ONLY site1. Extra ancestral site2 and exact child
  // reversions preserve leaves and full semantics, so rejection reaches the
  // off-active-site policy check rather than semantic inconsistency.
  {graph extra_site{};CHECK(two_site_tree(extra_site,oo,err,true));CHECK(validate_semantics(extra_site,oo,err));
    CHECK(base(extra_site,1,1)==1&&base(extra_site,1,2)==1&&base(extra_site,2,2)==0&&base(extra_site,3,2)==0);
    CHECK(!owner.verify(extra_site,oo,{},err));}
}
void limits_and_lifetimes(storage_backend pool,genome_mode mode){
  memory_budget om{uint64_t{32}<<20};load_options oo{.memory=&om,.storage=pool,.genomes=mode};graph retained{};error err{};uint64_t peak{};
  {memory_budget sm{uint64_t{32}<<20};load_options so{.memory=&sm};graph source{};CHECK(fixture(source,so,err));tree_fitch owner{};CHECK(owner.initialize(source,so,err));frozen snapshot{source};
    for(unsigned variant=0;variant<4;++variant){memory_budget small{variant==0?128:uint64_t{32}<<20};load_options bad{.memory=&small,.storage=pool,.genomes=mode};
      {graph failed{};fitch_metrics m{};fitch_options algorithm{};if(variant==1)algorithm.tile_sites=0;if(variant==2)algorithm.max_active_sites=5;
        if(variant==3)algorithm.max_node_site_work=35;
        CHECK(!owner.reassign(failed,bad,algorithm,m,err));}CHECK(small.current()==0&&small.scratch_current()==0&&snapshot.unchanged(source));}
    {memory_budget probe{uint64_t{32}<<20};load_options po{.memory=&probe,.storage=pool,.genomes=mode};
      {graph result{};fitch_metrics m{};CHECK(owner.reassign(result,po,{},m,err));peak=probe.peak();}CHECK(probe.current()==0);}
    for(bool short_one:booleans){memory_budget memory{peak-uint64_t(short_one)};load_options o{.memory=&memory,.storage=pool,.genomes=mode};
      {graph out{};fitch_metrics m{};CHECK(owner.reassign(out,o,{},m,err)!=short_one);if(short_one)CHECK(err.code==errc::resource_limit);}CHECK(memory.current()==0&&memory.scratch_current()==0);}
    fitch_metrics m{};fitch_options exact_limits{.tile_sites=16,.max_active_sites=6,.max_node_site_work=36};CHECK(owner.reassign(retained,oo,exact_limits,m,err));
    CHECK(owner.verify(retained,oo,exact_limits,err));CHECK(!owner.reassign(retained,oo,{},m,err));
    {graph huge_tile{};fitch_options huge{.tile_sites=__UINT64_MAX__};CHECK(owner.reassign(huge_tile,oo,huge,m,err));uint64_t score{},ua{};CHECK(exact(source,huge_tile,score,ua,err));CHECK(m.tiles==2&&m.score==6);}
    {graph aliased{};CHECK(!owner.reassign(aliased,so,{},m,err));CHECK(!aliased.finalized);CHECK(!owner.verify(retained,so,{},err));}
    for(bool zero_work:booleans){graph failed{};fitch_options zero{};if(zero_work)zero.max_node_site_work=0;else zero.max_active_sites=0;CHECK(!owner.reassign(failed,oo,zero,m,err));}
    CHECK(snapshot.unchanged(source));}
  CHECK(validate_semantics(retained,oo,err));CHECK(base(retained,2,1)==0&&base(retained,4,1)==1);
}
void boundaries(){
  for(auto pool:pools)for(auto mode:modes){memory_budget sm{uint64_t{32}<<20},om{uint64_t{32}<<20};load_options so{.memory=&sm,.storage=pool,.genomes=mode},oo{.memory=&om,.storage=pool,.genomes=mode};
    for(unsigned kind=0;kind<5;++kind){graph source{},out{};error err{};uint64_t chain=kind==3?1024:0,degree=kind==3?273:kind==4?4:kind==0?0:1,count=chain+degree+1;
      CHECK(source.initialize({.nodes=count,.edges=count-1,.mutations=kind==0||kind==2?0:degree,.alleles=kind==0||kind==2?0:degree,.strings=2,.samples=degree},so,err));
      source.strings[0]='A';source.strings[1]='x';source.reference_sequence={0,1};
      for(uint64_t n=1;n<=chain;++n)source.edges[n-1]={.parent=n-1,.child=n};
      for(uint64_t i=0;i<degree;++i){auto child=chain+i+1;source.samples[i]={1,1};source.nodes[child].samples_begin=i;source.nodes[child].sample_count=1;
        source.edges[chain+i]={.parent=chain,.child=child,.clade=i,.mutation_begin=kind==2?0:i,.mutation_count=kind==2?uint64_t{0}:uint64_t{1}};
        if(kind!=2){source.mutations[i]={.position=1,.parent=0,.alleles_begin=i,.allele_count=1};source.alleles[i]=1;}}
      CHECK(finalize_graph(source,so,err));tree_fitch owner{};CHECK(owner.initialize(source,so,err));fitch_metrics m{};CHECK(owner.reassign(out,oo,{},m,err));
      const uint64_t expected_score=kind==4?4:kind==1||kind==3?1:0;
      CHECK(owner.verify(out,oo,{},err));CHECK(m.score==expected_score);CHECK(m.ua_score==expected_score);
      CHECK(m.active_sites==(kind==0||kind==2?0:1));uint64_t score{},ua{};CHECK(exact(source,out,score,ua,err));
      if(!m.active_sites){graph zero{};fitch_options empty_limits{.tile_sites=__UINT64_MAX__,.max_active_sites=0,.max_node_site_work=0};
        CHECK(owner.reassign(zero,oo,empty_limits,m,err)&&owner.verify(zero,oo,empty_limits,err));CHECK(!m.tiles&&!m.node_site_cells&&!m.edge_site_cells&&m.dp_passes==2);}}
  }
  memory_budget memory{uint64_t{16}<<20};load_options o{.memory=&memory};graph empty{},out{};error err{};tree_fitch owner{};fitch_metrics m{};
  CHECK(!owner.initialize(empty,o,err)&&!owner.usable());CHECK(!owner.reassign(out,o,{},m,err));
  // A genuine alternative diamond DAG is semantically valid, but not a tree.
  graph dag{};CHECK(dag.initialize({.nodes=4,.edges=4,.strings=2,.samples=1},o,err));dag.strings[0]='A';dag.strings[1]='x';dag.reference_sequence={0,1};
  dag.samples[0]={1,1};dag.nodes[3].sample_count=1;dag.edges[0]={.parent=0,.child=1};dag.edges[1]={.parent=0,.child=2};
  dag.edges[2]={.parent=1,.child=3};dag.edges[3]={.parent=2,.child=3};CHECK(finalize_graph(dag,o,err));CHECK(validate_semantics(dag,o,err));CHECK(!owner.initialize(dag,o,err)&&!owner.usable());
  graph nonreference_ua{};CHECK(nonreference_ua.initialize({.nodes=1,.strings=1},o,err));nonreference_ua.strings[0]='A';nonreference_ua.reference_sequence={0,1};
  CHECK(finalize_graph(nonreference_ua,o,err));genome_handle changed{};CHECK(nonreference_ua.genome_storage.update({},1,1,0,changed,err));nonreference_ua.nodes[0].genome=changed;
  CHECK(!owner.initialize(nonreference_ua,o,err)&&!owner.usable());
}
}
int main(){for(auto sp:pools)for(auto op:pools)for(auto sm:modes)for(auto om:modes)for(bool collisions:booleans)for(bool reorder:booleans)
  crossing(sp,op,sm,om,collisions,reorder);
  exhaustive_and_tie();corruption();semantic_valid_policy_corruption();boundaries();for(auto pool:pools)for(auto mode:modes)limits_and_lifetimes(pool,mode);
  if(!failures)printf("Fitch independent Sankoff/exhaustive/payload tests passed\n");return failures?1:0;}
