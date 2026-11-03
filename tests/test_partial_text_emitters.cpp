#include "fitch_fixture.hpp"
#include <ogi_phylo/anchored.hpp>
#include <ogi_phylo/compact_snapshot.hpp>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

// Independent literal payload/layout originals. Expected offsets below were
// selected from the held public behavior, without reading the new copy loops.
namespace {
using namespace ogi_phylo;
constexpr uint64_t mib=uint64_t{1}<<20;
const char* stage="setup";
uint64_t emissions{},resource_failures{};
#define CHECK(x) do { if (!(x)) { fprintf(stderr,"partial_text:%d %s stage=%s\n",__LINE__,#x,stage); abort(); } } while(false)

struct ledger {
  uint64_t current,peak,allocations,copies,scratch,scratch_peak;
  friend bool operator==(const ledger&,const ledger&) = default;
};
ledger observe(const memory_budget& m) {
  return {m.current(),m.peak(),m.allocation_count(),m.tracked_copy_bytes(),m.scratch_current(),m.scratch_peak()};
}
load_options options(memory_budget& m,storage_backend backend,genome_mode mode) {
  return {.memory=&m,.storage=backend,.genomes=mode,.force_hash_collisions=true};
}
enum class text { id,reference,branch,annotation,left,extra,right_label,right,raw_annotation,chromosome,raw_chromosome,outside };
struct pattern { const uint8_t* data; uint64_t period; };
pattern literal(text kind) {
  static constexpr uint8_t id[]{'r','e','f',0,255,'I','D',128,'!'};
  static constexpr uint8_t reference[]{'A','C','G','T'};
  static constexpr uint8_t branch[]{'B','r','a','n','c','h',0,254};
  static constexpr uint8_t annotation[]{'a','n','n',0,255,'\n',130};
  static constexpr uint8_t left[]{'L','E','F','T',0,254,'x'};
  static constexpr uint8_t extra[]{'E',0,129,'x','t','r','a'};
  static constexpr uint8_t right_label[]{'r','i','g','h','t',0,128};
  static constexpr uint8_t right[]{'R','I','G','H','T',0,253};
  static constexpr uint8_t raw_annotation[]{0,255,'A','n',128,'\n','!'};
  static constexpr uint8_t chromosome[]{'c','h','r',0,129};
  static constexpr uint8_t raw_chromosome[]{'Z',0,128};
  static constexpr uint8_t outside[]{'O','U','T','S','I','D','E'};
#define PATTERN(name) case text::name: return {name,sizeof name}
  switch(kind) {
    PATTERN(id); PATTERN(reference); PATTERN(branch); PATTERN(annotation);
    PATTERN(left); PATTERN(extra); PATTERN(right_label); PATTERN(right);
    PATTERN(raw_annotation); PATTERN(chromosome); PATTERN(raw_chromosome); PATTERN(outside);
  }
#undef PATTERN
  abort();
}
void plant(graph& g,uint64_t offset,uint64_t length,text kind) {
  const auto p=literal(kind);
  for(uint64_t i=0;i<length;++i) g.strings[offset+i]=p.data[i%p.period];
}

void fixture(graph& g,const load_options& o,error& e) {
  CHECK(g.initialize({.nodes=6,.edges=5,.mutations=5,.alleles=5,
    .strings=12017,.samples=7,.annotations=7},o,e));
  for(uint64_t i=0;i<12017;++i) g.strings[i]=165;
  plant(g,73,701,text::id); plant(g,819,4,text::reference);
  plant(g,1103,1301,text::branch); plant(g,2609,1027,text::annotation);
  plant(g,4001,513,text::left); plant(g,4709,19,text::extra);
  plant(g,5003,809,text::right_label); plant(g,6209,17,text::right);
  plant(g,7001,7,text::raw_annotation); plant(g,7301,257,text::chromosome);
  plant(g,7801,3,text::raw_chromosome); plant(g,8003,11,text::outside);
  g.reference_id={73,701};g.reference_sequence={819,4};g.newick={9401,19};
  const text_ref samples[]{{9001,31},{4001,513},{4709,19},{6209,17},{8003,11},{12016,0},{9019,23}};
  const text_ref annotations[]{{9101,13},{2609,1027},{12015,0},{7001,7},{12014,0},{9201,17},{12013,0}};
  for(unsigned i=0;i<7;++i){g.samples[i]=samples[i];g.annotations[i]=annotations[i];}
  for(uint64_t i=0;i<6;++i) {
    g.nodes[i].source_id=int64_t(111*i);g.nodes[i].label={12011,0};
    g.nodes[i].compat_sample={12012,0};g.nodes[i].samples_begin=6;g.nodes[i].annotations_begin=6;
  }
  auto& branch=g.nodes[2];branch.label={1103,1301};branch.annotations_begin=1;branch.annotation_count=2;
  auto& left=g.nodes[3];left.compat_sample_present=true;left.compat_sample={4001,513};
  left.samples_begin=1;left.sample_count=2;left.annotations_begin=3;left.annotation_count=1;
  auto& right=g.nodes[4];right.label={5003,809};right.compat_sample_present=true;right.compat_sample={6209,17};
  right.samples_begin=3;right.sample_count=1;right.annotations_begin=4;right.annotation_count=1;
  auto& outside=g.nodes[5];outside.label={9301,71};outside.compat_sample_present=true;outside.compat_sample={8003,11};
  outside.samples_begin=4;outside.sample_count=1;outside.annotations_begin=5;outside.annotation_count=1;
  // UA->boundary->selected branch->two leaves, plus an exterior boundary leaf.
  // The boundary changes reference site2 C->T. The selected incoming edge
  // changes site1 A->C; its children change site3 G->A and site4 T->A.
  constexpr uint64_t parents[]{0,1,2,2,1},children[]{1,2,3,4,5},clades[]{0,0,0,1,1};
  constexpr int32_t positions[]{2,1,3,4,2},before[]{1,0,2,3,3},after[]{3,1,0,0,1},refs[]{1,0,2,3,1};
  const text_ref chromosomes[]{{12010,0},{7301,257},{12009,0},{7801,3},{12008,0}};
  for(unsigned i=0;i<5;++i) {
    g.edges[i]={.source_id=int64_t(101+i),.parent=parents[i],.child=children[i],.clade=clades[i],
      .mutation_begin=i,.mutation_count=1,.weight=float(i+1)};
    g.mutations[i]={.position=positions[i],.parent=before[i],.reference=refs[i],.has_reference=true,
      .alleles_begin=i,.allele_count=1,.chromosome=chromosomes[i]};g.alleles[i]=after[i];
  }
  CHECK(finalize_graph(g,o,e));
}

void ref_is(text_ref actual,uint64_t offset,uint64_t size) {
  CHECK(actual.offset==offset&&actual.size==size);
}
struct segment { uint64_t offset,length; text kind; };
template<size_t Count> void text_layout(const graph& g,const segment (&segments)[Count],uint64_t length) {
  CHECK(g.strings.size()==length);uint64_t covered{};
  for(const auto& row:segments) {
    CHECK(row.offset==covered&&row.length<=length-covered);
    const auto p=literal(row.kind);
    for(uint64_t i=0;i<row.length;++i) CHECK(g.strings[row.offset+i]==p.data[i%p.period]);
    covered+=row.length;
  }
  CHECK(covered==length);
}
void payload_is_literal(const graph& g,bool compact) {
  CHECK(g.finalized&&g.root==0&&g.format==source_format::native);
  CHECK(g.nodes.size()==4&&g.edges.size()==3&&g.mutations.size()==3&&g.alleles.size()==3);
  CHECK(g.samples.size()==3&&g.annotations.size()==4&&!g.newick.size);
  ref_is(g.reference_id,0,701);ref_is(g.reference_sequence,701,4);
  const segment extracted[]{
    {0,701,text::id},{701,4,text::reference},{705,1301,text::branch},
    {2006,1027,text::annotation},{3033,257,text::chromosome},
    {3290,513,text::left},{3803,513,text::left},{4316,19,text::extra},{4335,7,text::raw_annotation},
    {4342,809,text::right_label},{5151,17,text::right},{5168,17,text::right},{5185,3,text::raw_chromosome}
  };
  const segment snapshot[]{
    {0,701,text::id},{701,4,text::reference},{705,1301,text::branch},{2006,1027,text::annotation},
    {3033,513,text::left},{3546,513,text::left},{4059,19,text::extra},{4078,7,text::raw_annotation},
    {4085,809,text::right_label},{4894,17,text::right},{4911,17,text::right}
  };
  if(compact)text_layout(g,snapshot,4928);else text_layout(g,extracted,5188);
  const auto& ua=g.nodes[0];CHECK(ua.kind==node_kind::ua&&ua.source_id==(compact?0:-1));
  CHECK(!ua.compat_sample_present&&!ua.sample_count&&!ua.annotation_count);
  ref_is(ua.label,0,0);ref_is(ua.compat_sample,0,0);
  const auto& branch=g.nodes[1];const auto& left=g.nodes[2];const auto& right=g.nodes[3];
  CHECK(branch.source_id==(compact?1:222)&&left.source_id==(compact?2:333)&&right.source_id==(compact?3:444));
  CHECK(branch.kind==node_kind::inner&&left.kind==node_kind::leaf&&right.kind==node_kind::leaf);
  CHECK(!branch.compat_sample_present&&left.compat_sample_present&&right.compat_sample_present);
  CHECK(!branch.sample_count&&left.sample_count==2&&right.sample_count==1);
  CHECK(branch.samples_begin==0&&left.samples_begin==0&&right.samples_begin==2);
  CHECK(branch.annotation_count==2&&left.annotation_count==1&&right.annotation_count==1);
  CHECK(branch.annotations_begin==0&&left.annotations_begin==2&&right.annotations_begin==3);
  ref_is(branch.label,705,1301);ref_is(branch.compat_sample,compact?0:2006,0);
  ref_is(left.label,compact?0:3290,0);ref_is(left.compat_sample,compact?3033:3290,513);
  ref_is(right.label,compact?4085:4342,809);ref_is(right.compat_sample,compact?4894:5151,17);
  ref_is(g.samples[0],compact?3546:3803,513);ref_is(g.samples[1],compact?4059:4316,19);
  ref_is(g.samples[2],compact?4911:5168,17);
  ref_is(g.annotations[0],2006,1027);ref_is(g.annotations[1],compact?0:3033,0);
  ref_is(g.annotations[2],compact?4078:4335,7);ref_is(g.annotations[3],compact?0:5185,0);

  constexpr uint64_t parents[]{0,1,1},children[]{1,2,3},clades[]{0,0,1};
  constexpr int32_t positions[]{1,3,4},before[]{0,2,3},after[]{1,0,0};
  for(unsigned i=0;i<3;++i) {
    const auto& edge=g.edges[i];const auto& mutation=g.mutations[i];
    CHECK(edge.source_id==int64_t(compact?i:102+i)&&edge.parent==parents[i]&&edge.child==children[i]&&
      edge.clade==clades[i]&&edge.weight==float(i+2)&&edge.mutation_begin==i&&edge.mutation_count==1);
    CHECK(mutation.position==positions[i]&&mutation.parent==before[i]&&mutation.has_reference&&
      mutation.reference==before[i]&&mutation.alleles_begin==i&&mutation.allele_count==1&&g.alleles[i]==after[i]);
  }
  if(compact)for(unsigned i=0;i<3;++i)ref_is(g.mutations[i].chromosome,0,0);
  else {ref_is(g.mutations[0].chromosome,3033,257);ref_is(g.mutations[1].chromosome,4342,0);ref_is(g.mutations[2].chromosome,5185,3);}
  constexpr int32_t reference[]{0,1,2,3};
  constexpr int32_t states[4][4]{{0,3,2,3},{1,3,2,3},{1,3,0,3},{1,3,2,0}};
  for(unsigned n=0;n<4;++n) {
    auto cursor=g.genome_storage.begin(g.nodes[n].genome);genome_entry actual{};uint64_t count{};
    for(unsigned p=0;p<4;++p)if(states[n][p]!=reference[p]) {
      CHECK(g.genome_storage.next(cursor,actual)&&actual.position==int32_t(p+1)&&actual.base==states[n][p]);++count;
    }
    CHECK(!g.genome_storage.next(cursor,actual)&&g.nodes[n].genome.count==count);
  }
}

uint64_t anchored_payload() {
  return 4*sizeof(node)+3*sizeof(edge)+3*sizeof(mutation)+3*sizeof(int32_t)+5188+7*sizeof(text_ref);
}
void crossing(storage_backend source_backend,genome_mode source_mode,storage_backend output_backend,genome_mode output_mode) {
  memory_budget source_memory{32*mib},atlas_memory{16*mib},working_memory{16*mib};
  memory_budget extracted_memory{32*mib},snapshot_memory{32*mib};error e{};
  {
    graph extracted{},snapshot{};
    {
      graph source{};fixture(source,options(source_memory,source_backend,source_mode),e);
      anchored_source atlas{};CHECK(atlas.initialize(source,285,options(atlas_memory,output_backend,output_mode),e));
      anchor_handle anchor{};CHECK(atlas.prepare_anchor(2,anchor,e));
      CHECK(anchor.source_node()==2&&anchor.source_parent()==1&&atlas.subtree_nodes(2)==3&&atlas.subtree_leaves(2)==2);
      working_tree tree{};CHECK(tree.initialize(anchor,options(working_memory,output_backend,output_mode),e));
      fitch_test::frozen frozen{source};const auto source_held=observe(source_memory),atlas_held=observe(atlas_memory);
      const auto working_held=observe(working_memory);spr_metrics held_metrics{};memcpy(&held_metrics,&tree.metrics,sizeof held_metrics);
      stage="actual anchored extraction with literal offsets/payload and fixed boundary";
      anchored_extraction_metrics a{};
      CHECK(atlas.extract(anchor,extracted,options(extracted_memory,output_backend,output_mode),a,e));++emissions;
      payload_is_literal(extracted,false);
      CHECK(a.nodes==4&&a.edges==3&&a.leaves==2&&a.payload_copied_bytes==anchored_payload());
      CHECK(extracted.metrics.copied_bytes==anchored_payload()&&extracted_memory.tracked_copy_bytes()>=anchored_payload());
      CHECK(!extracted_memory.scratch_current());
      stage="actual compact working snapshot with distinct empty-offset policy";
      compact_snapshot_metrics c{};
      CHECK(snapshot_working_tree_compact(tree,snapshot,options(snapshot_memory,output_backend,output_mode),c,e));++emissions;
      payload_is_literal(snapshot,true);
      CHECK(c.nodes==4&&c.edges==3&&c.mutations==3&&c.strings==4928&&c.samples==3&&c.annotations==4);
      CHECK(c.count_edges==3&&c.write_edges==3&&c.remap_bytes==4*sizeof(uint64_t));
      constexpr uint64_t compact_payload=4928+7*sizeof(text_ref);
      CHECK(c.payload_copied_bytes==compact_payload&&snapshot.metrics.copied_bytes==compact_payload);
      CHECK(snapshot_memory.tracked_copy_bytes()>=compact_payload&&!snapshot_memory.scratch_current());
      // The two publications reconstruct the same four genomes/topology.
      // Their remaining aggregate copy charges must therefore agree, while
      // their explicit payload charges obey the two independent formulas.
      CHECK(extracted_memory.tracked_copy_bytes()-anchored_payload()==
            snapshot_memory.tracked_copy_bytes()-compact_payload);
      CHECK(observe(source_memory)==source_held&&observe(atlas_memory)==atlas_held&&observe(working_memory)==working_held);
      CHECK(!memcmp(&held_metrics,&tree.metrics,sizeof held_metrics)&&frozen.unchanged(source));
      CHECK(atlas.verify(anchor,extracted,options(extracted_memory,output_backend,output_mode),e));
      CHECK(tree.verify_snapshot(snapshot,e));
      const auto after_verification=observe(working_memory);

      stage="real tiny-output resource rejection and source/working-owner preservation";
      constexpr uint64_t limits[]{1,256};
      constexpr bool booleans[]{false,true};
      for(auto limit:limits)for(bool compact:booleans) {
        memory_budget tiny{limit};
        {
          graph rejected{};anchored_extraction_metrics failed_a{};compact_snapshot_metrics failed_c{};
          const bool okay=compact?snapshot_working_tree_compact(tree,rejected,options(tiny,output_backend,output_mode),failed_c,e):
                                  atlas.extract(anchor,rejected,options(tiny,output_backend,output_mode),failed_a,e);
          CHECK(!okay&&e.code==errc::resource_limit);++resource_failures;
          CHECK(compact?failed_c.payload_copied_bytes==0:failed_a.payload_copied_bytes==0);
        }
        CHECK(!tiny.current()&&!tiny.scratch_current());
        CHECK(observe(source_memory)==source_held&&observe(atlas_memory)==atlas_held&&
          observe(working_memory)==after_verification&&frozen.unchanged(source));
      }
    } // Working owner, atlas and frozen source all retire before result checks.
    stage="both outputs retain literal text, mutations and genomes after all borrowed owners retire";
    CHECK(!source_memory.current()&&!atlas_memory.current()&&!working_memory.current());
    CHECK(!source_memory.scratch_current()&&!atlas_memory.scratch_current()&&!working_memory.scratch_current());
    payload_is_literal(extracted,false);payload_is_literal(snapshot,true);
    auto extracted_options=options(extracted_memory,output_backend,output_mode);
    extracted_options.root_boundary={&extracted.genome_storage,extracted.nodes[0].genome};
    auto snapshot_options=options(snapshot_memory,output_backend,output_mode);
    snapshot_options.root_boundary={&snapshot.genome_storage,snapshot.nodes[0].genome};
    CHECK(validate_semantics(extracted,extracted_options,e)&&validate_semantics(snapshot,snapshot_options,e));
  }
  CHECK(!extracted_memory.current()&&!snapshot_memory.current());
  CHECK(!extracted_memory.scratch_current()&&!snapshot_memory.scratch_current());
}
} // namespace

int main() {
  constexpr storage_backend backends[]{storage_backend::chain,storage_backend::cdra};
  constexpr genome_mode modes[]{genome_mode::copied,genome_mode::shared};
  for(auto source_backend:backends)for(auto source_mode:modes)
    for(auto output_backend:backends)for(auto output_mode:modes)
      crossing(source_backend,source_mode,output_backend,output_mode);
  CHECK(emissions==32&&resource_failures==64);
  puts("partial text emitters: 32 literal scientific publications, 64 resource failures, both empty-offset contracts and owned retirement: PASS; physical piece count unmeasured");
}
