#include <ogi_phylo/sampling_view.hpp>
#include <ogi_phylo/save_native.hpp>
#include <ogi_phylo/spr.hpp>
#include <stdio.h>
#include <unistd.h>

using namespace ogi_phylo;
namespace {
int failures{};
void check(bool value, int line) { if (!value) { printf("SPR view assertion failed at %d\n", line); ++failures; } }
#define CHECK(value) check(bool(value), __LINE__)
constexpr storage_backend pools[]{storage_backend::chain,storage_backend::cdra};
constexpr genome_mode modes[]{genome_mode::copied,genome_mode::shared};
constexpr bool booleans[]{false,true};
constexpr uint64_t parents[]{0,0,1,1,2,2,2,3,3}, children[]{1,2,3,6,4,5,6,4,5};
constexpr uint64_t clades[]{0,0,0,1,0,1,2,0,1}, permutation[]{4,1,6,0,5,2,3};
constexpr int32_t states[7][4]{{0,1,2,3},{1,1,2,3},{0,2,2,3},{1,1,0,3},
                              {3,1,2,0},{1,3,0,3},{2,1,0,3}};
uint64_t runtime(uint64_t id,bool reorder) { return reorder?permutation[id]:id; }
uint64_t edge_runtime(uint64_t id,bool reorder) { return reorder?8-id:id; }
bool fixture(graph& g,const load_options& options,error& err,bool reorder=false,bool seeded=false) {
  uint64_t mutations{};
  auto state=[&](uint64_t n,uint64_t site) { return !n && !site && seeded?1:states[n][site]; };
  for(uint64_t e=0;e<9;++e)for(uint64_t s=0;s<4;++s)mutations+=state(parents[e],s)!=state(children[e],s);
  if(!g.initialize({.nodes=7,.edges=9,.mutations=mutations,.alleles=mutations,
                    .strings=17,.samples=3,.annotations=1},options,err))return false;
  const char text[]="ACGTrefabcrootann";
  for(uint64_t i=0;i<17;++i)g.strings[i]=uint8_t(text[i]);
  g.reference_sequence={0,4};g.reference_id={4,3};g.annotations[0]={14,3};
  for(uint64_t n=0;n<7;++n){
    auto& node=g.nodes[runtime(n,reorder)];node.source_id=int64_t(1000+n*17);
    node.label={10,4};node.annotation_count=1;
    if(n>=4){
      node.samples_begin=n-4;node.sample_count=1;node.compat_sample_present=n!=5;
      node.compat_sample={7+n-4,1};g.samples[n-4]=node.compat_sample;
    }
  }
  uint64_t offset{};
  for(uint64_t e=0;e<9;++e){
    auto& edge=g.edges[edge_runtime(e,reorder)];
    edge={.source_id=int64_t(2000+e*31),.parent=runtime(parents[e],reorder),
      .child=runtime(children[e],reorder),.clade=clades[e],.mutation_begin=offset,.weight=float(e+1)};
    if(!e)edge.weight=-0.0f;
    for(uint64_t s=0;s<4;++s)if(state(parents[e],s)!=state(children[e],s)){
      g.mutations[offset]={.position=int32_t(s+1),.parent=state(parents[e],s),.alleles_begin=offset,.allele_count=1};
      g.alleles[offset++]=state(children[e],s);++edge.mutation_count;
    }
  }
  return finalize_graph(g,options,err);
}
bool same_float(float a,float b){uint32_t x{},y{};memcpy(&x,&a,4);memcpy(&y,&b,4);return x==y;}
bool same_result(const spr_result& a,const spr_result& b){
  if(a.src!=b.src||a.dst!=b.dst||a.old_parent!=b.old_parent||a.old_destination_parent!=b.old_destination_parent||
     a.new_parent!=b.new_parent||a.bridge_child!=b.bridge_child||a.removed_count!=b.removed_count||
     a.new_count!=b.new_count||a.suppressed!=b.suppressed)return false;
  for(uint32_t i=0;i<a.removed_count;++i)if(a.removed_edges[i]!=b.removed_edges[i])return false;
  for(uint32_t i=0;i<a.new_count;++i)if(a.new_edges[i]!=b.new_edges[i])return false;
  return true;
}
bool same_trees(const working_tree& a,const graph& as,const working_tree& b,const graph& bs,error& err){
  if(a.root()!=b.root()||a.tree_root()!=b.tree_root()||a.node_slots()!=b.node_slots()||a.edge_slots()!=b.edge_slots())return false;
  for(uint64_t i=0;i<a.node_slots();++i){
    const auto& x=a.node_at(i);const auto& y=b.node_at(i);int order{};
    if(x.parent_edge!=y.parent_edge||x.first_child!=y.first_child||x.last_child!=y.last_child||
       x.child_count!=y.child_count||x.kind!=y.kind||x.active!=y.active||
       !as.genome_storage.compare(x.genome,bs.genome_storage,y.genome,order,err)||order)return false;
  }
  for(uint64_t i=0;i<a.edge_slots();++i){
    const auto& x=a.edge_at(i);const auto& y=b.edge_at(i);
    if(x.parent!=y.parent||x.child!=y.child||x.previous!=y.previous||x.next!=y.next||
       x.active!=y.active||!same_float(x.weight,y.weight))return false;
  }
  return true;
}
bool same_files(const char* a,const char* b){
  auto* x=fopen(a,"rb");auto* y=fopen(b,"rb");
  if(!x||!y){if(x)fclose(x);if(y)fclose(y);return false;}
  bool equal=true;uint8_t left[4096]{},right[4096]{};
  for(;;){auto n=fread(left,1,sizeof(left),x),m=fread(right,1,sizeof(right),y);
    if(n!=m||memcmp(left,right,n)){equal=false;break;}if(!n)break;}
  equal=equal&&!ferror(x)&&!ferror(y);fclose(x);fclose(y);return equal;
}
void exact_native(const graph& a,const graph& b,memory_budget& memory,error& err){
  char directory[]="/tmp/ogi-phylo-spr-view-XXXXXX";
  const auto made=mkdtemp(directory);CHECK(made);if(!made)return;char left[128]{},right[128]{};
  snprintf(left,sizeof(left),"%s/direct.pb",directory);snprintf(right,sizeof(right),"%s/bridge.pb",directory);
  CHECK(save_native(a,left,memory,err));CHECK(save_native(b,right,memory,err));CHECK(same_files(left,right));
  CHECK(unlink(left)==0);CHECK(unlink(right)==0);CHECK(rmdir(directory)==0);
}
struct frozen_source {
  node nodes[7]{};edge edges[9]{};mutation mutations[64]{};int32_t alleles[64]{};
  uint8_t strings[17]{};text_ref samples[3]{},annotations[1]{};uint64_t incoming[9]{},outgoing[9]{},topological[7]{};
  graph_metrics metrics{};genome_metrics genomes{};uint64_t allocations{},live{},copies{};
  explicit frozen_source(const graph& g):metrics{g.metrics},genomes{g.genome_storage.metrics()},
    allocations{g.memory->allocation_count()},live{g.memory->current()},copies{g.memory->tracked_copy_bytes()}{
    for(uint64_t i=0;i<7;++i){nodes[i]=g.nodes[i];topological[i]=g.topological[i];}
    for(uint64_t i=0;i<9;++i){edges[i]=g.edges[i];incoming[i]=g.incoming[i];outgoing[i]=g.outgoing[i];}
    for(uint64_t i=0;i<g.mutations.size();++i)mutations[i]=g.mutations[i];
    for(uint64_t i=0;i<g.alleles.size();++i)alleles[i]=g.alleles[i];
    for(uint64_t i=0;i<17;++i)strings[i]=g.strings[i];
    for(uint64_t i=0;i<3;++i)samples[i]=g.samples[i];annotations[0]=g.annotations[0];
  }
  bool unchanged(const graph& g)const{
    if(allocations!=g.memory->allocation_count()||live!=g.memory->current()||copies!=g.memory->tracked_copy_bytes()||
      memcmp(&metrics,&g.metrics,sizeof(metrics))||memcmp(&genomes,&g.genome_storage.metrics(),sizeof(genomes)))return false;
    for(uint64_t i=0;i<7;++i)if(memcmp(&nodes[i],&g.nodes[i],sizeof(node))||topological[i]!=g.topological[i])return false;
    for(uint64_t i=0;i<9;++i)if(memcmp(&edges[i],&g.edges[i],sizeof(edge))||incoming[i]!=g.incoming[i]||outgoing[i]!=g.outgoing[i])return false;
    for(uint64_t i=0;i<g.mutations.size();++i)if(memcmp(&mutations[i],&g.mutations[i],sizeof(mutation)))return false;
    for(uint64_t i=0;i<g.alleles.size();++i)if(alleles[i]!=g.alleles[i])return false;
    for(uint64_t i=0;i<17;++i)if(strings[i]!=g.strings[i])return false;
    for(uint64_t i=0;i<3;++i)if(memcmp(&samples[i],&g.samples[i],sizeof(text_ref)))return false;
    return !memcmp(annotations,&g.annotations[0],sizeof(annotations));
  }
};
void crossing(storage_backend source_pool,storage_backend view_pool,storage_backend working_pool,
              genome_mode source_mode,genome_mode output_mode,bool reorder,bool collisions=false){
  memory_budget sm{uint64_t{64}<<20},vm{uint64_t{64}<<20},bm{uint64_t{64}<<20},wm{uint64_t{64}<<20},cm{uint64_t{64}<<20},om{uint64_t{64}<<20};
  {
    load_options so{.memory=&sm,.storage=source_pool,.genomes=source_mode,.force_hash_collisions=collisions};
    load_options vo{.memory=&vm,.storage=view_pool,.genomes=output_mode,.force_hash_collisions=collisions};
    auto bo=vo;bo.memory=&bm;
    load_options wo{.memory=&wm,.storage=working_pool,.genomes=output_mode,.force_hash_collisions=collisions};
    auto co=wo;co.memory=&cm;auto oo=wo;oo.memory=&om;
    oo.storage=working_pool==storage_backend::chain?storage_backend::cdra:storage_backend::chain;
    graph source{};error err{};CHECK(fixture(source,so,err,reorder));if(!source.finalized)return;
    tree_sampler sampler{};CHECK(sampler.initialize(source,so,err));frozen_source frozen{source};
    for(uint64_t id=0;id<4;++id){
      sampled_tree_view view{};graph bridge{};sampling_metrics selected{},materialized{};
      CHECK(sampler.sample_view(1979,id,view,vo,selected,err));CHECK(sampler.verify_view(view,vo,err));
      CHECK(sampler.materialize_view(view,bridge,bo,materialized,err));CHECK(sampler.verify(bridge,bo,err));
      working_tree direct{},control{};const auto selection_allocations=vm.allocation_count(),selection_live=vm.current();
      const auto working_copies=wm.tracked_copy_bytes();
      CHECK(direct.initialize(view,wo,err,{.additional_node_slots=32}));
      CHECK(control.initialize(bridge,co,err,{.additional_node_slots=32}));
      if(!direct.usable()||!control.usable())return;
      CHECK(wm.tracked_copy_bytes()==working_copies&&vm.allocation_count()==selection_allocations&&vm.current()==selection_live);
      CHECK(direct.root()==0&&direct.tree_root()==1&&direct.node_slots()==view.node_count()&&direct.edge_slots()==view.edge_count());
      for(uint64_t i=0;i<view.node_count();++i){
        CHECK(direct.node_at(i).source_node==view.source_node_id(i));
        CHECK(direct.node_at(i).genome.id==view.node_payload(i).genome.id&&direct.node_at(i).genome.count==view.node_payload(i).genome.count);
        uint64_t logical{};while(logical<7&&runtime(logical,reorder)!=view.source_node_id(i))++logical;
        CHECK(logical<7);int32_t actual[]{0,1,2,3};genome_entry entry{};
        auto cursor=source.genome_storage.begin(direct.node_at(i).genome);
        while(source.genome_storage.next(cursor,entry)){
          CHECK(entry.position>=1&&entry.position<=4);
          if(entry.position>=1&&entry.position<=4)actual[entry.position-1]=entry.base;
        }
        if(logical<7)for(uint64_t site=0;site<4;++site)CHECK(actual[site]==states[logical][site]);
      }
      CHECK(direct.metrics.initial_nodes==view.node_count()&&direct.metrics.initial_edges==view.edge_count());
      CHECK(direct.validate(err)&&control.validate(err));CHECK(same_trees(direct,source,control,bridge,err));
      const auto* stable_node=&direct.node_at(1);const auto* stable_edge=&direct.edge_at(0);
      uint64_t ds=1979,cs=1979;
      for(uint64_t step=0;step<32;++step){
        spr_result x{},y{};CHECK(direct.random_step(ds,512,x,err));CHECK(control.random_step(cs,512,y,err));
        CHECK(ds==cs&&same_result(x,y));CHECK(same_trees(direct,source,control,bridge,err));
        if(step%13==0||step==31){
          graph a{},b{};CHECK(direct.snapshot(a,oo,err));CHECK(control.snapshot(b,oo,err));
          CHECK(direct.verify_snapshot(a,err)&&control.verify_snapshot(b,err));
          CHECK(validate_semantics(a,oo,err)&&validate_semantics(b,oo,err));CHECK(validate_semantics_dense(a,oo,err));
          if(step==31&&id==1)exact_native(a,b,om,err);
        }
      }
      CHECK(stable_node==&direct.node_at(1)&&stable_edge==&direct.edge_at(0));CHECK(frozen.unchanged(source));
    }
  }
  CHECK(sm.current()==0&&vm.current()==0&&bm.current()==0&&wm.current()==0&&cm.current()==0&&om.current()==0);
}
void lifetime(storage_backend backend,genome_mode source_mode,genome_mode output_mode){
  memory_budget output_memory{uint64_t{64}<<20};load_options oo{.memory=&output_memory,.storage=backend,.genomes=output_mode};
  {
    graph saved{};error err{};
    {
      memory_budget sm{uint64_t{64}<<20},wm{uint64_t{64}<<20};load_options so{.memory=&sm,.storage=backend,.genomes=source_mode};
      auto wo=oo;wo.memory=&wm;graph source{};CHECK(fixture(source,so,err,true));working_tree direct{};
      {
        memory_budget vm{uint64_t{64}<<20};auto vo=wo;vo.memory=&vm;
        {tree_sampler sampler{};sampled_tree_view view{};sampling_metrics metrics{};
          CHECK(sampler.initialize(source,so,err));CHECK(sampler.sample_view(1979,0,view,vo,metrics,err));
          CHECK(sampler.verify_view(view,vo,err));CHECK(direct.initialize(view,wo,err,{.additional_node_slots=32}));}
        CHECK(vm.current()==0&&vm.scratch_current()==0);
      }
      uint64_t state=17;for(uint64_t i=0;i<32;++i){spr_result move{};CHECK(direct.random_step(state,512,move,err));}
      CHECK(direct.validate(err));CHECK(direct.snapshot(saved,oo,err));CHECK(direct.verify_snapshot(saved,err));
    }
    CHECK(validate_semantics(saved,oo,err));CHECK(validate_semantics_dense(saved,oo,err));
  }
  CHECK(output_memory.current()==0&&output_memory.scratch_current()==0);
}
void guards(storage_backend backend){
  memory_budget sm{uint64_t{32}<<20},vm{uint64_t{32}<<20},wm{uint64_t{32}<<20};
  load_options so{.memory=&sm},vo{.memory=&vm},wo{.memory=&wm,.storage=backend};error err{};graph source{};
  CHECK(fixture(source,so,err,true));tree_sampler sampler{};CHECK(sampler.initialize(source,so,err));
  sampled_tree_view view{},blank{};sampling_metrics selected{};CHECK(sampler.sample_view(1979,0,view,vo,selected,err));
  {working_tree tree{};CHECK(!tree.initialize(blank,wo,err));CHECK(!tree.usable()&&tree.node_slots()==0);CHECK(tree.initialize(view,wo,err));
    const auto allocations=wm.allocation_count();CHECK(!tree.initialize(view,wo,err));CHECK(tree.usable()&&wm.allocation_count()==allocations);}
  for(unsigned variant=0;variant<8;++variant){
    auto bad=wo;if(variant==0)bad.memory=nullptr;if(variant==1)bad.workers=0;if(variant==2)bad.workers=257;
    if(variant==3)bad.storage=storage_backend(99);if(variant==4)bad.genomes=genome_mode(99);
    if(variant==5)bad.max_nodes=1;if(variant==6)bad.max_edges=0;if(variant==7)bad.root_boundary.genome={1,1};
    working_tree tree{};const auto allocations=wm.allocation_count();CHECK(!tree.initialize(view,bad,err));
    CHECK(!tree.usable()&&tree.node_slots()==0&&wm.allocation_count()==allocations);CHECK(tree.initialize(view,wo,err));
  }
  {working_tree tree{};CHECK(!tree.initialize(view,wo,err,{.additional_node_slots=__UINT64_MAX__}));
    CHECK(err.code==errc::overflow&&tree.node_slots()==0);CHECK(tree.initialize(view,wo,err));}
  for(unsigned variant=0;variant<5;++variant){
    auto& changed=variant<3?const_cast<uint64_t&>(view.source_node_id(variant==1?1:0)):
                           const_cast<uint64_t&>(view.source_edge_id(0));
    const auto saved=changed;
    if(variant==0)changed=source.nodes.size();if(variant==1)changed=view.source_node_id(0);
    if(variant==2)changed=runtime(1,true);if(variant==3)changed=source.edges.size();if(variant==4)changed=(saved+1)%source.edges.size();
    {working_tree tree{};CHECK(!tree.initialize(view,wo,err));CHECK(!tree.usable()&&tree.node_slots()==0);changed=saved;
      CHECK(sampler.verify_view(view,vo,err));CHECK(tree.initialize(view,wo,err));}
  }
  {auto& changed=source.edges[view.source_edge_id(0)].weight;const auto saved=changed;uint32_t nan=0x7fc00000U;memcpy(&changed,&nan,4);
    working_tree tree{};CHECK(!tree.initialize(view,wo,err));CHECK(err.code==errc::invalid_graph&&!tree.usable());changed=saved;
    CHECK(tree.initialize(view,wo,err));}
  {memory_budget tiny{1};auto small=wo;small.memory=&tiny;{working_tree tree{};CHECK(!tree.initialize(view,small,err));CHECK(!tree.usable());}
    CHECK(tiny.current()==0&&tiny.scratch_current()==0);}
  // Sweep both preflight and partial topology allocation failure positions.
  constexpr uint64_t caps[]{64,256,1024,32768};
  for(uint64_t cap:caps){
    memory_budget tiny{cap};auto small=wo;small.memory=&tiny;{working_tree tree{};CHECK(!tree.initialize(view,small,err));CHECK(!tree.usable());}
    CHECK(tiny.current()==0&&tiny.scratch_current()==0);
  }
  uint64_t exact_peak{};
  {memory_budget memory{uint64_t{32}<<20};auto options=wo;options.memory=&memory;
    {working_tree tree{};CHECK(tree.initialize(view,options,err));exact_peak=memory.peak();}
    CHECK(memory.current()==0&&memory.scratch_current()==0);}
  CHECK(exact_peak>1);
  for(bool short_by_one:booleans){
    memory_budget memory{exact_peak-uint64_t(short_by_one)};auto options=wo;options.memory=&memory;
    {working_tree tree{};const auto initialized=tree.initialize(view,options,err);CHECK(initialized!=short_by_one);
      if(short_by_one)CHECK(!tree.usable()&&err.code==errc::resource_limit);else CHECK(tree.usable());}
    CHECK(memory.current()==0&&memory.scratch_current()==0);
  }
}
void name_and_degree_failures(){
  for(unsigned variant=0;variant<3;++variant){
    memory_budget memory{uint64_t{32}<<20};load_options options{.memory=&memory,.force_hash_collisions=true};
    {graph source{};error err{};
      if(variant<2){CHECK(fixture(source,options,err));
        if(!variant)source.nodes[4].compat_sample=source.nodes[6].compat_sample;
        else source.nodes[4].compat_sample={};
      }else{CHECK(source.initialize({.nodes=3,.edges=2,.strings=2,.samples=1},options,err));
        source.strings[0]='A';source.strings[1]='a';source.reference_sequence={0,1};source.samples[0]={1,1};
        source.nodes[2].sample_count=1;source.edges[0]={.parent=0,.child=1};source.edges[1]={.parent=1,.child=2};
        CHECK(finalize_graph(source,options,err));}
      tree_sampler sampler{};sampled_tree_view view{};sampling_metrics metrics{};CHECK(sampler.initialize(source,options,err));
      CHECK(sampler.sample_view(1979,0,view,options,metrics,err));CHECK(sampler.verify_view(view,options,err));
      working_tree tree{};CHECK(!tree.initialize(view,options,err));CHECK(!tree.usable());
      CHECK(err.code==(!variant?errc::invalid_graph:errc::unsupported));}
    CHECK(memory.current()==0&&memory.scratch_current()==0);
  }
}
void boundary(storage_backend backend,genome_mode mode){
  memory_budget seed_memory{uint64_t{32}<<20},sm{uint64_t{32}<<20},vm{uint64_t{32}<<20},wm{uint64_t{32}<<20},om{uint64_t{32}<<20};
  graph saved{};error err{};
  load_options oo{.memory=&om,.storage=backend,.genomes=mode};
  {
    graph source{};working_tree inherited{},explicit_seed{},mismatch{};
    {
      storage_pool pool{};genome_store seed_store{};CHECK(pool.initialize(seed_memory,backend,err));
      CHECK(seed_store.initialize(seed_memory,pool,mode,err));genome_entry entry{1,1};genome_handle seed{};
      CHECK(seed_store.from_entries(&entry,1,seed,err));
      load_options so{.memory=&sm,.storage=backend,.genomes=mode,.root_boundary={&seed_store,seed}};
      CHECK(fixture(source,so,err,true,true));tree_sampler sampler{};CHECK(sampler.initialize(source,so,err));
      load_options vo{.memory=&vm,.storage=backend,.genomes=mode};sampled_tree_view view{};sampling_metrics metrics{};
      CHECK(sampler.sample_view(1979,0,view,vo,metrics,err));CHECK(sampler.verify_view(view,vo,err));
      auto wo=vo;wo.memory=&wm;CHECK(inherited.initialize(view,wo,err));
      auto explicit_options=wo;explicit_options.root_boundary={&seed_store,seed};CHECK(explicit_seed.initialize(view,explicit_options,err));
      auto wrong=wo;wrong.root_boundary={&seed_store,{}};CHECK(!mismatch.initialize(view,wrong,err));CHECK(!mismatch.usable());
      CHECK(mismatch.initialize(view,wo,err));
    }
    CHECK(seed_memory.current()==0&&vm.current()==0);
    uint64_t state=1979;for(uint64_t i=0;i<16;++i){spr_result move{};CHECK(inherited.random_step(state,512,move,err));}
    CHECK(inherited.snapshot(saved,oo,err));CHECK(inherited.verify_snapshot(saved,err));
    auto validation=oo;validation.root_boundary={&source.genome_storage,source.nodes[source.root].genome};
    CHECK(validate_semantics(saved,validation,err));
  }
  // The external seed, source, view and working owner have all died; the saved
  // UA is now its own canonical boundary and every snapshot genome is owned.
  oo.root_boundary={&saved.genome_storage,saved.nodes[saved.root].genome};CHECK(validate_semantics(saved,oo,err));
}
} // namespace
int main(){
  for(auto sp:pools)for(auto vp:pools)for(auto wp:pools)for(auto sm:modes)for(auto om:modes)for(bool reorder:booleans)
    crossing(sp,vp,wp,sm,om,reorder);
  for(auto pool:pools){crossing(pool,pool,pool,genome_mode::shared,genome_mode::shared,true,true);guards(pool);
    for(auto sm:modes)for(auto om:modes)lifetime(pool,sm,om);for(auto mode:modes)boundary(pool,mode);}
  name_and_degree_failures();return failures?1:0;
}
