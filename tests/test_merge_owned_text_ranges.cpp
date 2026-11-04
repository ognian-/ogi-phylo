#include "fitch_fixture.hpp"
#include <ogi_phylo/anchored.hpp>
#include <ogi_phylo/merge_prepare.hpp>
#include <string.h>

using namespace ogi_phylo;
namespace {
constexpr uint64_t mib=uint64_t{1}<<20, reference_size=32773, name_size=17003;
int failures{};
void check(bool value,int line) {
  if(!value){fprintf(stderr,"owned merge text assertion at %d\n",line);++failures;}
}
#define CHECK(v) check(bool(v),__LINE__)
#define REQUIRE(v) do{if(!(v)){check(false,__LINE__);return;}}while(false)
load_options options(memory_budget& memory) {
  return {.memory=&memory,.storage=storage_backend::chain,.force_hash_collisions=true,
          .workers=1,.max_nodes=16,.max_edges=16};
}
struct ledger {uint64_t current,peak,allocations,copies,scratch,scratch_peak;};
ledger observe(const memory_budget& m) {
  return {m.current(),m.peak(),m.allocation_count(),m.tracked_copy_bytes(),m.scratch_current(),m.scratch_peak()};
}
bool same(ledger a,ledger b) {
  return a.current==b.current&&a.peak==b.peak&&a.allocations==b.allocations&&
         a.copies==b.copies&&a.scratch==b.scratch&&a.scratch_peak==b.scratch_peak;
}
uint8_t reference_byte(uint64_t i){return uint8_t("ACGT"[i%4]);}
uint8_t name_byte(uint64_t i){return uint8_t('m'+i%7);}
bool source_graph(graph& g,memory_budget& memory,error& e) {
  constexpr uint64_t reference_at=7,name_at=reference_at+reference_size,last_at=name_at+name_size;
  if(!g.initialize({.nodes=4,.edges=3,.strings=last_at+1,.samples=2},options(memory),e))return false;
  for(uint64_t i=0;i<reference_at;++i)g.strings[i]='!';
  for(uint64_t i=0;i<reference_size;++i)g.strings[reference_at+i]=reference_byte(i);
  for(uint64_t i=0;i<name_size;++i)g.strings[name_at+i]=name_byte(i);
  g.strings[last_at]='z';g.reference_sequence={reference_at,reference_size};
  g.samples[0]={name_at,name_size};g.samples[1]={last_at,1};
  for(uint64_t i=0;i<4;++i)g.nodes[i].source_id=int64_t(101+i);
  for(uint64_t i=0;i<2;++i){auto& n=g.nodes[2+i];n.samples_begin=i;n.sample_count=1;
    n.compat_sample_present=true;n.compat_sample=g.samples[i];n.label=g.samples[i];}
  g.edges[0]={.source_id=201,.parent=0,.child=1,.clade=0,.weight=1};
  g.edges[1]={.source_id=202,.parent=1,.child=2,.clade=0,.weight=2};
  g.edges[2]={.source_id=203,.parent=1,.child=3,.clade=1,.weight=3};
  return finalize_graph(g,options(memory),e);
}
bool name_is(const graph& g,text_ref text,bool long_name) {
  if(text.size!=(long_name?name_size:1)||text.offset>g.strings.size()||text.size>g.strings.size()-text.offset)return false;
  for(uint64_t i=0;i<text.size;++i)if(g.strings[text.offset+i]!=(long_name?name_byte(i):uint8_t('z')))return false;
  return true;
}
bool expected(const graph& g,memory_budget& validation,error& e) {
  if(!g.finalized||g.nodes.size()!=4||g.edges.size()!=3||g.samples.size()!=2||
     g.mutations.size()||g.alleles.size()||g.reference_sequence.size!=reference_size||
     g.reference_sequence.offset>g.strings.size()||reference_size>g.strings.size()-g.reference_sequence.offset)return false;
  for(uint64_t i=0;i<reference_size;++i)
    if(g.strings[g.reference_sequence.offset+i]!=reference_byte(i))return false;
  if(!validate_semantics(g,options(validation),e)||g.root>=4)return false;
  const auto& ua=g.nodes[g.root];if(ua.kind!=node_kind::ua||ua.outgoing_count!=1)return false;
  const auto& stem=g.edges[g.outgoing[ua.outgoing_begin]];
  if(stem.parent!=g.root||stem.clade||stem.weight!=1)return false;
  const auto& root=g.nodes[stem.child];if(root.kind!=node_kind::inner||root.outgoing_count!=2)return false;
  bool seen[2]{};
  for(uint64_t i=0;i<2;++i){const auto& edge=g.edges[g.outgoing[root.outgoing_begin+i]];
    if(edge.clade>1||seen[edge.clade]||edge.weight!=float(2+edge.clade))return false;seen[edge.clade]=true;
    const auto& leaf=g.nodes[edge.child];
    if(leaf.kind!=node_kind::leaf||leaf.sample_count!=1||!leaf.compat_sample_present||
       !name_is(g,leaf.compat_sample,edge.clade==0)||!name_is(g,g.samples[leaf.samples_begin],edge.clade==0))return false;
  }
  for(uint64_t n=0;n<4;++n)if(g.nodes[n].genome.count)return false;
  return seen[0]&&seen[1]&&!validation.current()&&!validation.scratch_current();
}
void scenario(memory_budget& sources,memory_budget& state,memory_budget& prepared_memory,
              memory_budget& atlas_memory,memory_budget& output,memory_budget& validation) {
  graph snapshots[3]{};uint64_t snapshot_copies[3]{};error e{};
  {
    graph source{};REQUIRE(source_graph(source,sources,e)&&expected(source,validation,e));
    fitch_test::frozen frozen{source};const auto source_ledger=observe(sources);
    {
      merge_preparation prepared{};merge_preparation_report preparation{};anchored_source atlas{};
      REQUIRE(prepared.initialize(source,options(prepared_memory),preparation,e)&&preparation.prepared&&
              prepared.usable()&&prepared.source()==&source&&atlas.initialize(source,1,options(atlas_memory),e));
      const auto prepared_ledger=observe(prepared_memory),atlas_ledger=observe(atlas_memory);
      for(unsigned route=0;route<3;++route){
        {
          merge_dag owner{};REQUIRE(owner.initialize(options(state),e));
          if(route==0){REQUIRE(owner.add(source,e));}
          else if(route==1){merge_prepared_add_report report{};
            REQUIRE(owner.add_prepared(prepared,report,e)&&report.attempted&&report.added&&report.problem==errc::none);}
          else{REQUIRE(owner.bind_source(atlas,e));}
          CHECK(owner.usable()&&!state.scratch_current());const auto before=output.tracked_copy_bytes();
          REQUIRE(owner.snapshot(snapshots[route],options(output),e));
          snapshot_copies[route]=output.tracked_copy_bytes()-before;
          CHECK(expected(snapshots[route],validation,e)&&snapshots[route].memory==&output&&
                frozen.unchanged(source)&&same(source_ledger,observe(sources))&&
                same(prepared_ledger,observe(prepared_memory))&&same(atlas_ledger,observe(atlas_memory))&&
                prepared.usable()&&prepared.source()==&source&&atlas.source()==&source&&atlas.generation()==1&&
                !state.scratch_current()&&!output.scratch_current());
        }
        CHECK(!state.current()&&!state.scratch_current());
      }
    }
    CHECK(frozen.unchanged(source)&&same(source_ledger,observe(sources))&&
          !prepared_memory.current()&&!prepared_memory.scratch_current()&&!atlas_memory.current()&&!atlas_memory.scratch_current());
  }
  CHECK(!sources.current()&&!sources.scratch_current()&&output.current()&&
        snapshot_copies[0]&&snapshot_copies[0]==snapshot_copies[1]&&snapshot_copies[1]==snapshot_copies[2]);
  for(const auto& snapshot:snapshots)CHECK(expected(snapshot,validation,e));
}
} // namespace
int main(){
  memory_budget sources{32*mib},state{32*mib},prepared{16*mib},atlas{16*mib},output{32*mib},validation{16*mib};
  scenario(sources,state,prepared,atlas,output,validation);
  CHECK(!sources.current()&&!state.current()&&!prepared.current()&&!atlas.current()&&!output.current()&&
        !validation.current()&&!sources.scratch_current()&&!state.scratch_current()&&!prepared.scratch_current()&&
        !atlas.scratch_current()&&!output.scratch_current()&&!validation.scratch_current());
  if(!failures)puts("owned logical text ranges: reference32773/name17003; ordinary/prepared/anchored snapshots survive all inputs");
  return failures?1:0;
}
