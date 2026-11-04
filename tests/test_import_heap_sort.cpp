// Independent C302 original: closed-source duplicate order and tiny literal
// format bindings. No selected importer/sort implementation supplies an oracle.
#include <ogi_phylo/fasta_newick.hpp>
#include <ogi_phylo/vcf.hpp>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "fitch_fixture.hpp"

namespace {
using namespace ogi_phylo;
constexpr uint64_t mib=uint64_t{1}<<20;
constexpr char duplicates[]=">a\nAA\n>a\nAA\n>a\nAA\n>a\nAA\n";
constexpr char first_width[]=">a\nAA\n>a\nA\n>a\nAA\n>a\nAA\n";
constexpr char later_width[]=">a\nAA\n>a\nAA\n>a\nA\n>a\nAA\n";
constexpr char duplicate_tree[]="(a,a,a,a);";
constexpr char alignment[]=">aa\nC\n>a\nG\n",topology[]="(a,aa);",reference[]=">r\nA\n";
constexpr char overlay_text[]=
  "#CHROM\tPOS\tID\tREF\tALT\tQUAL\tFILTER\tINFO\tFORMAT\taa\ta\n"
  "chr1\t1\t.\tA\tC,G\t.\tPASS\t.\tGT\t0\t1\n";
constexpr char duplicate_header[]="#CHROM\tPOS\tID\tREF\tALT\tQUAL\tFILTER\tINFO\tFORMAT\ta\n";
static_assert(sizeof(duplicates)-1==24&&sizeof(first_width)-1==23&&sizeof(later_width)-1==23&&
  sizeof(alignment)-1==11&&sizeof(topology)-1==7&&sizeof(reference)-1==5&&sizeof(overlay_text)-1==82);
const char* stage="setup";
unsigned cases{},fasta_calls{},vcf_calls{},successes{},rejections{},owned_survivors{};
#define CHECK(x) do { if (!(x)) { ::fprintf(stderr,"import_heap_sort:%d %s case=%s\n",__LINE__,#x,stage); ::abort(); } } while(false)
load_options options(memory_budget& memory) {
  return {.memory=&memory,.storage=storage_backend::chain,.genomes=genome_mode::shared,
    .workers=1,.max_record_bytes=4096,.max_nodes=64,.max_edges=64};
}
byte_view view(const char* bytes,size_t count,uint64_t offset) {
  return {reinterpret_cast<const uint8_t*>(bytes),count,offset};
}
bool fresh(const graph& g) {
  return !g.memory&&!g.finalized&&g.root==__UINT64_MAX__&&
    !g.nodes.size()&&!g.edges.size()&&!g.mutations.size()&&!g.alleles.size()&&
    !g.strings.size()&&!g.samples.size()&&!g.annotations.size();
}
void actual(const error& e) {
  ::fprintf(stderr,"actual code=%u offset=%llu message=%s\n",unsigned(e.code),
    static_cast<unsigned long long>(e.offset),e.message);
}
void exact(const error& e,uint64_t offset,const char* message) {
  if(e.code!=errc::invalid_graph||e.offset!=offset||::strcmp(e.message,message))actual(e);
  CHECK(e.code==errc::invalid_graph&&e.offset==offset&&!::strcmp(e.message,message));
}
bool same(text_ref a,text_ref b) { return a.offset==b.offset&&a.size==b.size; }
void text(const graph& g,text_ref at,const char* wanted) {
  const auto size=::strlen(wanted);
  CHECK(at.size==size&&at.offset<=g.strings.size()&&size<=g.strings.size()-at.offset);
  for(size_t i=0;i<size;++i)CHECK(g.strings[at.offset+i]==uint8_t(wanted[i]));
}
uint32_t bits(float value) { uint32_t out{};::memcpy(&out,&value,sizeof out);return out; }

void duplicate_fasta(const char* name,const char* input,uint64_t offset,const char* message) {
  stage=name;++cases;++fasta_calls;memory_budget memory{32*mib};
  {
    graph output{};char borrowed[64]{},tree[sizeof duplicate_tree],ref[]{'A','A'};
    const auto size=::strlen(input);CHECK(size<sizeof borrowed);
    ::memcpy(borrowed,input,size+1);::memcpy(tree,duplicate_tree,sizeof tree);
    fasta_newick_metrics report{};report.records=99;error e{};
    CHECK(!load_fasta_newick(view(borrowed,size,100),view(tree,sizeof tree-1,1000),
      view(ref,2,2000),options(memory),output,e,report));
    exact(e,offset,message);
    CHECK(!::memcmp(borrowed,input,size+1)&&!::memcmp(tree,duplicate_tree,sizeof tree)&&
      !::memcmp(ref,"AA",2)&&fresh(output)&&!memory.current()&&!memory.scratch_current()&&
      report.records==4&&report.leaves==4&&report.sites==2&&report.nodes==6&&
      report.edges==5&&!report.mutations);
  }
  CHECK(!memory.current()&&!memory.scratch_current());++rejections;
  ::printf("C302 %s:literal heap-selected FASTA diagnostic offset%llu,priority/fresh-output/drain PASS\n",name,
    static_cast<unsigned long long>(offset));
}

// Exact four-node/one-site contract, checked independently after input/source death.
void content(const graph& g,bool overlaid,bool negative_zero,memory_budget& scratch) {
  constexpr const char* labels[]{"","a","aa",""};
  constexpr uint64_t parents[]{3,0,0},clades[]{0,0,1},begins[]{0,0,1};
  constexpr int32_t initial_alleles[]{2,1};
  CHECK(g.finalized&&g.format==source_format::fasta_newick&&g.root==3&&
    g.nodes.size()==4&&g.edges.size()==3&&g.strings.size()==5&&g.samples.size()==2&&
    !g.annotations.size()&&!g.newick.size&&same(g.reference_id,{0,1})&&same(g.reference_sequence,{1,1}));
  constexpr char bytes[]="rAaaa";
  for(size_t i=0;i<5;++i)CHECK(g.strings[i]==uint8_t(bytes[i]));
  text(g,g.reference_id,"r");text(g,g.reference_sequence,"A");
  CHECK(same(g.samples[0],{2,1})&&same(g.samples[1],{3,2}));
  for(uint64_t n=0;n<4;++n){const auto& node=g.nodes[n];const bool leaf=n==1||n==2;
    CHECK(node.source_id==(n==3?-1:int64_t(n))&&
      node.kind==(n==3?node_kind::ua:leaf?node_kind::leaf:node_kind::inner)&&
      !node.annotation_count&&node.sample_count==uint64_t(leaf));
    text(g,node.label,labels[n]);
    if(leaf)CHECK(node.compat_sample_present&&node.samples_begin==n-1&&same(node.compat_sample,g.samples[n-1])&&same(node.label,g.samples[n-1]));
    else CHECK(!node.compat_sample_present);
    const uint8_t wanted=overlaid?(n==1?1:0):(n==1?2:n==2?1:0);
    CHECK(fitch_test::base(g,n,1)==wanted);
  }
  for(uint64_t i=0;i<3;++i){const auto& edge=g.edges[i];
    CHECK(edge.source_id==int64_t(i)&&edge.parent==parents[i]&&edge.child==i&&edge.clade==clades[i]&&
      bits(edge.weight)==(negative_zero&&i==0?0x80000000u:0u)&&edge.mutation_begin==begins[i]&&
      edge.mutation_count==(i==0?0u:overlaid&&i==2?0u:1u));
  }
  const uint64_t count=overlaid?1:2;CHECK(g.mutations.size()==count&&g.alleles.size()==count);
  for(uint64_t i=0;i<count;++i){const auto& change=g.mutations[i];
    CHECK(change.position==1&&!change.parent&&change.has_reference&&!change.reference&&
      change.allele_count==1&&change.alleles_begin==i&&!change.chromosome.size&&
      g.alleles[i]==(overlaid?1:initial_alleles[i]));
  }
  CHECK(g.metrics.copied_bytes==5&&g.metrics.source_records==(overlaid?1u:2u));
  error e{};CHECK(validate_semantics(g,options(scratch),e)&&validate_semantics_dense(g,options(scratch),e));
  CHECK(!scratch.current()&&!scratch.scratch_current());
}
void source_tree(graph& output,memory_budget& memory,memory_budget& scratch) {
  stage="F4";++cases;++fasta_calls;
  char input[sizeof alignment],tree[sizeof topology],ref[sizeof reference];
  ::memcpy(input,alignment,sizeof input);::memcpy(tree,topology,sizeof tree);::memcpy(ref,reference,sizeof ref);
  fasta_newick_metrics report{};error e{};
  const bool ok=load_fasta_newick(view(input,sizeof input-1,100),view(tree,sizeof tree-1,1000),
    view(ref,sizeof ref-1,2000),options(memory),output,e,report);
  CHECK(!::memcmp(input,alignment,sizeof input)&&!::memcmp(tree,topology,sizeof tree)&&!::memcmp(ref,reference,sizeof ref));
  ::memset(input,'?',sizeof input);::memset(tree,'?',sizeof tree);::memset(ref,'?',sizeof ref);
  if(!ok)actual(e);
  CHECK(ok&&e.code==errc::none&&report.records==2&&report.leaves==2&&report.sites==1&&
    report.nodes==4&&report.edges==3&&report.mutations==2&&report.workspace_bytes&&
    memory.current()&&!memory.scratch_current());
  content(output,false,false,scratch);++successes;++owned_survivors;
  ::puts("C302 F4:actual typed record binding,5 text bytes/full2 mutations,borrowed inputs retired PASS");
}
void duplicate_primary(const graph& source) {
  stage="V2";++cases;++vcf_calls;memory_budget memory{32*mib};fitch_test::frozen frozen{source};
  {
    graph output{};char input[sizeof duplicate_header];::memcpy(input,duplicate_header,sizeof input);
    char contig[]{'c','h','r','1'};vcf_metrics report{};report.sample_columns=99;error e{};
    CHECK(!apply_vcf_snps(source,view(input,sizeof input-1,3000),view(contig,4,0),options(memory),output,e,report));
    exact(e,3046,"VCF sample matches multiple primary leaves");
    CHECK(!::memcmp(input,duplicate_header,sizeof input)&&!::memcmp(contig,"chr1",4)&&
      fresh(output)&&!report.sample_columns&&!report.records&&!report.calls&&
      !memory.current()&&!memory.scratch_current()&&frozen.unchanged(source));
  }
  CHECK(!memory.current()&&!memory.scratch_current());++rejections;
  ::puts("C302 V2:equal-primary/next-equal before alias rejection,source held/fresh output/drain PASS");
}
void overlay(const graph& source,graph& output,memory_budget& memory) {
  stage="V1";++cases;++vcf_calls;fitch_test::frozen frozen{source};
  char input[sizeof overlay_text];::memcpy(input,overlay_text,sizeof input);char contig[]{'c','h','r','1'};
  vcf_metrics report{};error e{};
  const bool ok=apply_vcf_snps(source,view(input,sizeof input-1,3000),view(contig,4,0),options(memory),output,e,report);
  CHECK(!::memcmp(input,overlay_text,sizeof input)&&!::memcmp(contig,"chr1",4));
  ::memset(input,'?',sizeof input);::memset(contig,'?',sizeof contig);
  if(!ok)actual(e);
  CHECK(ok&&e.code==errc::none&&report.sample_columns==2&&report.records==1&&report.calls==2&&
    report.reference_calls==1&&report.changed_calls==2&&report.changed_leaves==2&&
    report.nodes==4&&report.edges==3&&report.mutations==1&&report.workspace_bytes&&
    memory.current()&&!memory.scratch_current()&&frozen.unchanged(source));++successes;
}
} // namespace

int main() {
  duplicate_fasta("F1",duplicates,113,"duplicate alignment FASTA name");
  duplicate_fasta("F2",first_width,107,"alignment FASTA width differs from reference");
  duplicate_fasta("F3",later_width,113,"duplicate alignment FASTA name");
  memory_budget output_memory{32*mib},scratch{8*mib};
  {
    graph output{};
    {
      memory_budget source_memory{32*mib};
      {
        graph source{};source_tree(source,source_memory,scratch);source.edges[0].weight=-0.0f;
        fitch_test::frozen frozen{source};const auto original=source.nodes[2].compat_sample;
        source.nodes[2].compat_sample=source.nodes[1].compat_sample;
        duplicate_primary(source);source.nodes[2].compat_sample=original;CHECK(frozen.unchanged(source));
        overlay(source,output,output_memory);CHECK(frozen.unchanged(source));
      }
      CHECK(!source_memory.current()&&!source_memory.scratch_current());
    }
    stage="V1_owned_after_SOURCE_death";content(output,true,true,scratch);++owned_survivors;
    ::puts("C302 V1:actual typed names/GT0,5 text bytes/full1 mutation;SOURCE and views retired PASS");
  }
  CHECK(!output_memory.current()&&!output_memory.scratch_current()&&!scratch.current()&&!scratch.scratch_current());
  CHECK(cases==6&&fasta_calls==4&&vcf_calls==2&&successes==2&&rejections==4&&owned_survivors==2);
  ::puts("C302 importer heaps:6 public cases,FASTA4/VCF2,positive2/rejected4,owned survivors2;literal duplicate offsets/priority/payload/resources PASS");
}
