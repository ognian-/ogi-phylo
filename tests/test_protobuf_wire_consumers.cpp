#include <ogi_phylo/graph.hpp>
#include <ogi_phylo/input.hpp>
#include <ogi_phylo/save_native.hpp>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

// Independent public-schema literals from closed importer fixtures, not a
// second protobuf parser. Neither old nor selected wire implementations read.
namespace {
using namespace ogi_phylo;
constexpr uint64_t mib=uint64_t{1}<<20;
const char* stage="setup";
unsigned loaded{}, rejected{}, reloads{}, retired_inputs{};
#define CHECK(x) do { if(!(x)) { fprintf(stderr,"protobuf_consumers:%d %s stage=%s\n",__LINE__,#x,stage); abort(); } } while(false)

// Native: UA0 -> inner1 -> leaves2/3; AC reference, binary ID R\0,
// a\0x observes CC, b observes AG. Weights are -0, 1.5 and 2.25.
// The suffix contains unknown fields of every scalar form and a matched group.
constexpr uint8_t native_wire[]{
  0x0a,0x0d,0x08,0x0a,0x10,0x00,0x18,0x00,0x20,0x01,0x35,0,0,0,0x80,
  0x0a,0x15,0x08,0x0b,0x10,0x01,0x18,0x00,0x20,0x02,0x2a,0x06,0x08,0x01,0x10,0x00,0x18,0x01,0x35,0,0,0xc0,0x3f,
  0x0a,0x15,0x08,0x0c,0x10,0x01,0x18,0x01,0x20,0x03,0x2a,0x06,0x08,0x02,0x10,0x01,0x18,0x02,0x35,0,0,0x10,0x40,
  0x12,0x07,0x08,0x02,0x12,0x03,'a',0,'x',
  0x12,0x05,0x08,0x03,0x12,0x01,'b',0x1a,0x02,'R',0,0x22,0x02,'A','C',
  0x90,0x03,0x96,0x01,0x99,0x03,8,7,6,5,4,3,2,1,
  0xa2,0x03,0x03,0,255,128,0xab,0x03,8,1,0xac,0x03,0xb5,0x03,0xef,0xbe,0xad,0xde
};
// UShER: (a,'b''c')r; with three preorder mutation lists. Condensed a
// expands to ordered s\0x/s2, both CC; b'c observes AG. Reference is borrowed.
constexpr uint8_t usher_wire[]{
  0x0a,0x0c,'(','a',',','\'','b','\'','\'','c','\'',')','r',';',
  0x12,0,0x12,0x0a,0x0a,0x08,0x08,1,0x10,0,0x18,0,0x20,1,
  0x12,0x0a,0x0a,0x08,0x08,2,0x10,1,0x18,1,0x20,2,
  0x1a,0x0c,0x0a,1,'a',0x12,3,'s',0,'x',0x12,2,'s','2',
  0x90,0x03,0x96,0x01,0x99,0x03,8,7,6,5,4,3,2,1,
  0xa2,0x03,0x03,0,255,128,0xab,0x03,8,1,0xac,0x03,0xb5,0x03,0xef,0xbe,0xad,0xde
};
static_assert(sizeof native_wire==117 && sizeof usher_wire==86);
constexpr uint8_t reference[]{'A','C'}, native_a[]{'a',0,'x'}, native_b[]{'b'};
constexpr uint8_t usher_a[]{'s',0,'x'}, usher_a2[]{'s','2'}, usher_b[]{'b','\'','c'};

struct borrowed {
  uint8_t* allocation{}; const uint8_t* literal{}; size_t size{}; uint64_t offset{};
  borrowed(const uint8_t* p,size_t n,uint64_t at):literal(p),size(n),offset(at) {
    allocation=static_cast<uint8_t*>(malloc(n+2)); CHECK(allocation);
    allocation[0]=0xa5; allocation[n+1]=0x5a; ::memcpy(allocation+1,p,n);
  }
  borrowed(const borrowed&)=delete; borrowed& operator=(const borrowed&)=delete;
  ~borrowed(){retire();}
  byte_view view()const{return {allocation+1,size,offset};}
  void intact()const{CHECK(allocation && allocation[0]==0xa5 && allocation[size+1]==0x5a && !::memcmp(allocation+1,literal,size));}
  void retire(){if(allocation){intact();::memset(allocation,0xcc,size+2);free(allocation);allocation=nullptr;++retired_inputs;}}
};
void drained(const memory_budget& m){CHECK(!m.current() && !m.scratch_current());}
bool text(const graph& g,text_ref r,const uint8_t* expected,size_t count) {
  CHECK(r.offset<=g.strings.size() && r.size<=g.strings.size()-r.offset);
  if(r.size!=count)return false;
  for(size_t i=0;i<count;++i)if(g.strings[r.offset+i]!=expected[i])return false;
  return true;
}
void at(text_ref r,uint64_t offset,uint64_t count){CHECK(r.offset==offset && r.size==count);}
uint32_t weight(float value){uint32_t bits{};::memcpy(&bits,&value,sizeof bits);return bits;}
void diagnostic(const error& e,uint64_t offset,const char* message){
  CHECK(e.code==errc::malformed && e.offset==offset && !::strcmp(e.message,message));
}

void imported_layout(const graph& g,bool usher) {
  CHECK(!g.finalized && g.format==(usher?source_format::usher:source_format::native));
  CHECK(g.nodes.size()==(usher?5u:4u) && g.edges.size()==(usher?4u:3u));
  CHECK(g.mutations.size()==2 && g.alleles.size()==2 && g.samples.size()==(usher?3u:2u));
  CHECK(!g.annotations.size() && g.strings.size()==(usher?24u:8u));
  CHECK(g.plan.nodes==g.nodes.size() && g.plan.edges==g.edges.size());
  CHECK(g.plan.mutations==2 && g.plan.alleles==2 && g.plan.samples==g.samples.size());
  CHECK(g.plan.strings==g.strings.size() && !g.plan.annotations);
  CHECK(g.metrics.copied_bytes==(usher?24u:8u) && g.metrics.source_records==(usher?5u:3u));
  CHECK(g.metrics.workers_used==1 && !g.metrics.worker_stack_bytes);
  const int64_t native_ids[]{0,1,2,3},usher_ids[]{0,1,2,-1,1};
  for(uint64_t i=0;i<g.nodes.size();++i)CHECK(g.nodes[i].source_id==(usher?usher_ids[i]:native_ids[i]));
  const uint64_t parents_native[]{0,1,1},children_native[]{1,2,3},clades_native[]{0,0,1};
  const uint64_t parents_usher[]{3,0,0,0},children_usher[]{0,1,2,4},clades_usher[]{0,0,1,2};
  const int64_t sources_usher[]{0,1,2,1};
  for(uint64_t i=0;i<g.edges.size();++i){const auto& e=g.edges[i];
    CHECK(e.parent==(usher?parents_usher[i]:parents_native[i]) && e.child==(usher?children_usher[i]:children_native[i]));
    CHECK(e.clade==(usher?clades_usher[i]:clades_native[i]) && e.source_id==(usher?sources_usher[i]:int64_t(10+i)));
    CHECK(e.mutation_count==uint64_t(i!=0));
    if(i)CHECK(e.mutation_begin==(i==2?1u:0u));
    CHECK(weight(e.weight)==(usher?0u:i==0?0x80000000u:i==1?0x3fc00000u:0x40100000u));
  }
  for(uint64_t i=0;i<2;++i){const auto& m=g.mutations[i];
    CHECK(m.position==int32_t(i+1) && m.parent==int32_t(i) && m.allele_count==1 && m.alleles_begin==i);
    CHECK(g.alleles[i]==int32_t(i+1) && m.has_reference==usher && m.reference==(usher?int32_t(i):0));
    CHECK(!m.chromosome.size);
  }
  if(usher){
    CHECK(g.root==3);at(g.newick,0,12);at(g.reference_sequence,12,2);at(g.reference_id,0,0);
    at(g.nodes[0].label,14,1);at(g.nodes[1].label,15,1);at(g.nodes[2].label,16,3);at(g.nodes[4].label,15,1);
    at(g.samples[0],19,3);at(g.samples[1],22,2);at(g.samples[2],16,3);
    const uint8_t all[]{'(','a',',','\'','b','\'','\'','c','\'',')','r',';','A','C','r','a','b','\'','c','s',0,'x','s','2'};
    for(uint64_t i=0;i<24;++i)CHECK(g.strings[i]==all[i]);
  }else{
    at(g.reference_id,0,2);at(g.reference_sequence,2,2);at(g.samples[0],4,3);at(g.samples[1],7,1);
    const uint8_t all[]{'R',0,'A','C','a',0,'x','b'};
    for(uint64_t i=0;i<8;++i)CHECK(g.strings[i]==all[i]);
  }
}
void observations(const graph& g,bool usher,memory_budget& scratch) {
  CHECK(g.finalized && g.nodes.size()==(usher?5u:4u) && g.edges.size()==(usher?4u:3u));
  CHECK(text(g,g.reference_sequence,reference,2));
  const uint8_t identity[]{'R',0}; CHECK(text(g,g.reference_id,usher?nullptr:identity,usher?0:2));
  unsigned seen{}; buffer<genome_entry> entries{scratch,true}; error e{};
  for(uint64_t id=0;id<g.nodes.size();++id){const auto& node=g.nodes[id];
    CHECK(materialize_genome(g,id,entries,e));
    if(node.kind!=node_kind::leaf){CHECK(entries.size()==0);continue;}
    CHECK(node.sample_count==1 && node.samples_begin<g.samples.size());
    const auto name=g.samples[node.samples_begin]; unsigned bit{},site{},base{};
    if(text(g,name,usher?usher_a:native_a,3)){bit=1;site=1;base=1;}
    else if(usher && text(g,name,usher_a2,2)){bit=2;site=1;base=1;}
    else if(text(g,name,usher?usher_b:native_b,usher?3:1)){bit=4;site=2;base=2;}
    else CHECK(false);
    CHECK(!(seen&bit));seen|=bit;
    CHECK(entries.size()==1 && entries[0].position==int32_t(site) && entries[0].base==int32_t(base));
    CHECK(node.incoming_count==1);const auto& edge=g.edges[g.incoming[node.incoming_begin]];
    CHECK(weight(edge.weight)==(usher?0u:site==1?0x3fc00000u:0x40100000u));
  }
  CHECK(seen==(usher?7u:5u));
}
struct temporary {
  char path[48]{"/tmp/ogi-protobuf-consumers-XXXXXX"};
  temporary(){const int fd=mkstemp(path);CHECK(fd>=0 && !close(fd) && !unlink(path));}
  ~temporary(){CHECK(!unlink(path));}
};
void loader_and_roundtrip(bool usher) {
  stage=usher?"UShER owned input, full observations and native projection":"native owned input, weights and native projection";
  memory_budget owner{32*mib},writer{2*mib},validation{8*mib};temporary output;
  const storage_backend storage=usher?storage_backend::cdra:storage_backend::chain;
  {
    graph g;error e{};const load_options options{.memory=&owner,.storage=storage};
    {
      borrowed input{usher?usher_wire:native_wire,usher?sizeof usher_wire:sizeof native_wire,usher?700u:901u};
      if(usher){borrowed ref{reference,sizeof reference,1100};CHECK(load_usher(input.view(),ref.view(),options,g,e));ref.retire();}
      else CHECK(load_native(input.view(),options,g,e));
      input.retire();++loaded;
    }
    imported_layout(g,usher);CHECK(finalize_graph(g,options,e));CHECK(validate_semantics(g,{.memory=&validation},e));
    observations(g,usher,validation);CHECK(!owner.scratch_current());
    const auto current=owner.current(),copies=owner.tracked_copy_bytes();native_save_metrics saved{};
    CHECK(save_native(g,output.path,writer,e,saved));
    CHECK(saved.encoded_bytes>0 && saved.bytes_written==saved.encoded_bytes && saved.buffer_bytes==65536);
    CHECK(saved.allocations==1 && saved.tracked_copy_bytes==0);
    CHECK(owner.current()==current && owner.tracked_copy_bytes()==copies);drained(writer);
    observations(g,usher,validation);
  }
  drained(owner);drained(validation);
  {
    graph restored;error e{};const load_options options{.memory=&owner,.storage=storage};
    {input_source input;CHECK(input.open(output.path,{},owner,e));CHECK(load_native(input.view(),options,restored,e));}
    // Both the original graph and the mapped serialized input have retired.
    CHECK(finalize_graph(restored,options,e) && validate_semantics(restored,{.memory=&validation},e));
    observations(restored,usher,validation);++reloads;
  }
  drained(owner);drained(writer);drained(validation);
}
void wire_failures() {
  stage="two actual loaders: exact reader-fault offsets before graph publication";
  constexpr uint8_t length[]{0x1a,2,'A'},fixed[]{0x99,3,0},group[]{0xab,3,0xb4,3};
  struct row{const uint8_t* bytes;size_t size;const char* message;};
  const row cases[]{{length,sizeof length,"truncated protobuf field"},{fixed,sizeof fixed,"truncated protobuf field"},{group,sizeof group,"unmatched protobuf group"}};
  for(unsigned format=0;format<2;++format)for(const auto& r:cases){
    memory_budget memory{8*mib};error e{};
    {graph g;borrowed input{r.bytes,r.size,format?700u:901u};const load_options options{.memory=&memory};
      const bool ok=format?load_usher(input.view(),{reference,2,1100},options,g,e):load_native(input.view(),options,g,e);
      CHECK(!ok);diagnostic(e,(format?700:901)+2,r.message);input.intact();
      CHECK(!g.memory && !g.finalized && !g.nodes.size() && !g.edges.size());++rejected;
    }drained(memory);
  }
}
} // namespace
int main(){
  loader_and_roundtrip(false);loader_and_roundtrip(true);wire_failures();
  CHECK(loaded==2 && reloads==2 && rejected==6 && retired_inputs==9);
  printf("protobuf_consumers formats=2 unknown_wire_forms=5 owned_reloads=2 exact_faults=6 retired_inputs=9 full_leaf_observations=2/3 budgets_drained PASS\n");
}
