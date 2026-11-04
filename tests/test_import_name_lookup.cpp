// Independent C301 original: literal public-format contracts and closed C300
// interfaces. No selected importer implementation supplies an oracle.
#include <ogi_phylo/fasta_newick.hpp>
#include <ogi_phylo/vcf.hpp>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "fitch_fixture.hpp"

namespace {
using namespace ogi_phylo;
constexpr uint64_t mib=uint64_t{1}<<20;
constexpr char alignment[]=">aa\nAG\n>O'Brien\nTC\n>a b\nCC\n>a\nAA\n";
constexpr char topology[]="('a b',aa,'O''Brien',a)'root';";
constexpr char reference[]=">ref\nAA\n";
constexpr char fixed_header[]="#CHROM\tPOS\tID\tREF\tALT\tQUAL\tFILTER\tINFO\tFORMAT\t";
constexpr char overlay_text[]=
  "#CHROM\tPOS\tID\tREF\tALT\tQUAL\tFILTER\tINFO\tFORMAT\tO'Brien\ta\taa\ta b\n"
  "chr1\t1\t.\tA\tC,G,T\t.\tPASS\t.\tGT\t2\t1\t0\t3\n";
constexpr char expected_strings[]="refAAroota baaO'Briena";
static_assert(sizeof(alignment)-1==33&&sizeof(topology)-1==30&&
  sizeof(reference)-1==8&&sizeof(overlay_text)-1==100&&
  sizeof(fixed_header)-1==46&&sizeof(expected_strings)-1==22);
const char* stage="setup";
unsigned cases{},fasta_calls{},vcf_calls{},successes{},rejections{},owned_survivors{};
#define CHECK(x) do { if (!(x)) { ::fprintf(stderr,"import_name_lookup:%d %s case=%s\n",__LINE__,#x,stage); ::abort(); } } while(false)

load_options options(memory_budget& memory) {
  return {.memory=&memory,.storage=storage_backend::chain,.genomes=genome_mode::shared,
    .workers=1,.max_record_bytes=4096,.max_nodes=64,.max_edges=64};
}
byte_view view(const char* data,size_t size,uint64_t offset) {
  return {reinterpret_cast<const uint8_t*>(data),size,offset};
}
bool same(text_ref a,text_ref b) { return a.offset==b.offset&&a.size==b.size; }
bool fresh(const graph& g) {
  return !g.memory&&!g.finalized&&g.root==__UINT64_MAX__&&
    !g.nodes.size()&&!g.edges.size()&&!g.mutations.size()&&!g.alleles.size()&&
    !g.strings.size()&&!g.samples.size()&&!g.annotations.size();
}
void actual(const error& e) {
  ::fprintf(stderr,"actual error code=%u offset=%llu message=%s\n",unsigned(e.code),
    static_cast<unsigned long long>(e.offset),e.message);
}
void exact(const error& e,errc code,uint64_t offset,const char* message) {
  if(e.code!=code||e.offset!=offset||::strcmp(e.message,message))actual(e);
  CHECK(e.code==code&&e.offset==offset&&!::strcmp(e.message,message));
}
void text(const graph& g,text_ref at,const char* wanted) {
  const auto size=::strlen(wanted);
  CHECK(at.size==size&&at.offset<=g.strings.size()&&size<=g.strings.size()-at.offset);
  for(size_t i=0;i<size;++i)CHECK(g.strings[at.offset+i]==uint8_t(wanted[i]));
}
uint32_t bits(float value) { uint32_t out{};::memcpy(&out,&value,sizeof out);return out; }
constexpr uint32_t seeded_weight_bits[]{0x80000000u,0x40200000u,0xc0800000u,0u,0x40e00000u};
void seed_provenance(graph& g) {
  constexpr float weights[]{-0.0f,2.5f,-4.0f,+0.0f,7.0f};
  for(uint64_t n=0;n<6;++n)g.nodes[n].source_id=int64_t(1000+7*n);
  for(uint64_t e=0;e<5;++e){g.edges[e].source_id=int64_t(900+13*e);g.edges[e].weight=weights[e];}
}

// Every value below comes from the declared tiny input, not a production graph.
void content(const graph& g,bool overlaid,bool seeded,memory_budget& scratch) {
  constexpr const char* labels[]{"root","a b","aa","O'Brien","a",""};
  constexpr text_ref refs[]{{5,4},{9,3},{12,2},{14,7},{21,1},{0,0}};
  constexpr const char* original_states[]{"AA","CC","AG","TC","AA","AA"};
  constexpr const char* overlaid_states[]{"AA","TC","AG","GC","CA","AA"};
  constexpr uint64_t parents[]{5,0,0,0,0},clades[]{0,0,1,2,3};
  constexpr uint64_t begins[]{0,0,2,3,5};
  constexpr uint64_t initial_counts[]{0,2,1,2,0},final_counts[]{0,2,1,2,1};
  constexpr int32_t positions[]{1,2,2,1,2,1};
  constexpr int32_t initial_alleles[]{1,1,2,3,1};
  constexpr int32_t final_alleles[]{3,1,2,2,1,1};
  CHECK(g.finalized&&g.format==source_format::fasta_newick&&g.root==5&&
    g.nodes.size()==6&&g.edges.size()==5&&g.strings.size()==22&&
    g.samples.size()==4&&!g.annotations.size()&&!g.newick.size&&
    same(g.reference_id,{0,3})&&same(g.reference_sequence,{3,2}));
  for(size_t i=0;i<22;++i)CHECK(g.strings[i]==uint8_t(expected_strings[i]));
  text(g,g.reference_id,"ref");text(g,g.reference_sequence,"AA");
  for(uint64_t n=0;n<6;++n){
    const auto& node=g.nodes[n];const bool leaf=n>0&&n<5;
    CHECK(node.source_id==(seeded?int64_t(1000+7*n):n==5?-1:int64_t(n))&&
      node.kind==(n==5?node_kind::ua:leaf?node_kind::leaf:node_kind::inner)&&
      !node.annotation_count&&node.sample_count==uint64_t(leaf));
    text(g,node.label,labels[n]);CHECK(same(node.label,refs[n]));
    if(leaf){CHECK(node.compat_sample_present&&same(node.compat_sample,refs[n])&&
      node.samples_begin==n-1&&same(g.samples[n-1],refs[n]));}
    else CHECK(!node.compat_sample_present);
    const auto* states=overlaid?overlaid_states[n]:original_states[n];
    for(int32_t p=1;p<=2;++p){const auto c=states[p-1];
      const uint8_t expected=c=='A'?0:c=='C'?1:c=='G'?2:3;
      CHECK(fitch_test::base(g,n,p)==expected);}
  }
  for(uint64_t i=0;i<5;++i){const auto& e=g.edges[i];
    CHECK(e.source_id==(seeded?int64_t(900+13*i):int64_t(i))&&
      e.parent==parents[i]&&e.child==i&&e.clade==clades[i]&&
      bits(e.weight)==(seeded?seeded_weight_bits[i]:0u)&&
      e.mutation_begin==begins[i]&&e.mutation_count==(overlaid?final_counts[i]:initial_counts[i]));
  }
  const uint64_t count=overlaid?6:5;
  CHECK(g.mutations.size()==count&&g.alleles.size()==count);
  for(uint64_t i=0;i<count;++i){const auto& m=g.mutations[i];
    CHECK(m.position==positions[i]&&!m.parent&&m.has_reference&&!m.reference&&
      m.allele_count==1&&m.alleles_begin==i&&!m.chromosome.size&&
      g.alleles[i]==(overlaid?final_alleles[i]:initial_alleles[i]));
  }
  CHECK(g.metrics.copied_bytes==22&&g.metrics.source_records==(overlaid?1u:4u));
  error e{};CHECK(validate_semantics(g,options(scratch),e)&&validate_semantics_dense(g,options(scratch),e));
  CHECK(!scratch.current()&&!scratch.scratch_current());
}

void load_source(graph& output,memory_budget& memory,memory_budget& scratch) {
  stage="F1";++cases;++fasta_calls;
  char fasta[sizeof alignment],newick[sizeof topology],ref[sizeof reference];
  ::memcpy(fasta,alignment,sizeof fasta);::memcpy(newick,topology,sizeof newick);
  ::memcpy(ref,reference,sizeof ref);fasta_newick_metrics m{};error e{};
  const bool ok=load_fasta_newick(view(fasta,sizeof fasta-1,100),view(newick,sizeof newick-1,1000),
    view(ref,sizeof ref-1,2000),options(memory),output,e,m);
  CHECK(!::memcmp(fasta,alignment,sizeof fasta)&&!::memcmp(newick,topology,sizeof newick)&&
    !::memcmp(ref,reference,sizeof ref));
  ::memset(fasta,'?',sizeof fasta);::memset(newick,'?',sizeof newick);::memset(ref,'?',sizeof ref);
  if(!ok)actual(e);
  CHECK(ok&&e.code==errc::none&&m.records==4&&m.leaves==4&&m.sites==2&&
    m.nodes==6&&m.edges==5&&m.mutations==5&&m.workspace_bytes&&
    memory.current()&&!memory.scratch_current());
  content(output,false,false,scratch);++successes;++owned_survivors;
  ::puts("C301 F1:shuffled exact/space/apostrophe/prefix bindings,22 text bytes and all5 mutations;borrowed inputs retired PASS");
}
void reject_fasta(const char* label,const char* newick,uint64_t limit,
                  errc code,uint64_t offset,const char* message) {
  stage=label;++cases;++fasta_calls;memory_budget memory{limit};
  {
    graph output{};fasta_newick_metrics m{};m.records=99;m.leaves=99;m.sites=99;error e{};
    char fasta[sizeof alignment],ref[sizeof reference],tree[128]{};
    const auto size=::strlen(newick);CHECK(size<sizeof tree);
    ::memcpy(fasta,alignment,sizeof fasta);::memcpy(ref,reference,sizeof ref);
    ::memcpy(tree,newick,size+1);
    const bool ok=load_fasta_newick(view(fasta,sizeof fasta-1,100),
      view(tree,size,1000),view(ref,sizeof ref-1,2000),
      options(memory),output,e,m);
    CHECK(!ok&&!::memcmp(fasta,alignment,sizeof fasta)&&!::memcmp(ref,reference,sizeof ref)&&
      !::memcmp(tree,newick,size+1));
    if(message)exact(e,code,offset,message);else CHECK(e.code==code);
    CHECK(fresh(output)&&!memory.current()&&!memory.scratch_current());
    if(message)CHECK(m.records==4&&m.leaves==4&&m.sites==2&&m.nodes==6&&m.edges==5&&!m.mutations);
  }
  CHECK(!memory.current()&&!memory.scratch_current());++rejections;
  ::printf("C301 %s:literal FASTA binding/resource rejection,fresh output and complete private drain PASS\n",label);
}
void reject_vcf(const graph& source,const char* label,const char* input,uint64_t limit,
                errc code,uint64_t offset,const char* message) {
  stage=label;++cases;++vcf_calls;memory_budget memory{limit};fitch_test::frozen frozen{source};
  {
    graph output{};vcf_metrics m{};m.sample_columns=99;m.records=99;m.calls=99;error e{};
    const auto size=::strlen(input);CHECK(size<128);char borrowed[128]{};
    ::memcpy(borrowed,input,size+1);char contig[]{'c','h','r','1'};
    const bool ok=apply_vcf_snps(source,view(borrowed,size,3000),view(contig,4,0),
      options(memory),output,e,m);
    CHECK(!ok&&!::memcmp(borrowed,input,size+1)&&!::memcmp(contig,"chr1",4));
    if(message)exact(e,code,offset,message);else CHECK(e.code==code);
    CHECK(!m.sample_columns&&!m.records&&!m.calls&&fresh(output)&&
      !memory.current()&&!memory.scratch_current()&&frozen.unchanged(source));
  }
  CHECK(!memory.current()&&!memory.scratch_current());++rejections;
  ::printf("C301 %s:literal VCF binding/resource rejection,source ledger held and private drain PASS\n",label);
}
void header(char (&out)[128],const char* names) {
  const int n=::snprintf(out,sizeof out,"%s%s\n",fixed_header,names);
  CHECK(n>0&&size_t(n)<sizeof out);
}
void overlay_source(const graph& source,graph& output,memory_budget& memory) {
  stage="V1";++cases;++vcf_calls;fitch_test::frozen frozen{source};
  char input[sizeof overlay_text];::memcpy(input,overlay_text,sizeof input);
  char contig[]{'c','h','r','1'};vcf_metrics m{};error e{};
  const bool ok=apply_vcf_snps(source,view(input,sizeof input-1,3000),view(contig,4,0),
    options(memory),output,e,m);
  CHECK(!::memcmp(input,overlay_text,sizeof input)&&!::memcmp(contig,"chr1",4));
  ::memset(input,'?',sizeof input);::memset(contig,'?',sizeof contig);
  if(!ok)actual(e);
  CHECK(ok&&e.code==errc::none&&m.sample_columns==4&&m.records==1&&m.calls==4&&
    m.reference_calls==1&&m.changed_calls==3&&m.changed_leaves==3&&m.nodes==6&&
    m.edges==5&&m.mutations==6&&m.workspace_bytes&&memory.current()&&
    !memory.scratch_current()&&frozen.unchanged(source));
  ++successes;
}
} // namespace

int main() {
  memory_budget output_memory{32*mib},scratch{8*mib};
  {
    graph output{};
    {
      memory_budget source_memory{32*mib};
      {
        graph source{};load_source(source,source_memory,scratch);
        reject_fasta("F2","('a ',aa,'O''Brien',a)'root';",32*mib,errc::invalid_graph,1002,
          "Newick leaf has no exact alignment FASTA record");
        reject_fasta("F3","('zz',aa,'O''Brien',a)'root';",32*mib,errc::invalid_graph,1002,
          "Newick leaf has no exact alignment FASTA record");
        reject_fasta("F4","('a b',aa,'O''Brien','a b')'root';",32*mib,errc::invalid_graph,1022,
          "duplicate Newick leaf name");
        reject_fasta("F5",topology,1,errc::resource_limit,0,nullptr);
        seed_provenance(source);fitch_test::frozen frozen{source};char input[128]{};
        header(input,"a ");reject_vcf(source,"V2",input,32*mib,errc::invalid_graph,3046,
          "VCF sample has no exact primary source leaf");
        header(input,"zz");reject_vcf(source,"V3",input,32*mib,errc::invalid_graph,3046,
          "VCF sample has no exact primary source leaf");
        header(input,"aa\taa");reject_vcf(source,"V4",input,32*mib,errc::invalid_graph,3049,
          "duplicate VCF sample column");
        const auto old_primary=source.nodes[2].compat_sample;
        source.nodes[2].compat_sample=source.nodes[4].compat_sample;
        header(input,"a");reject_vcf(source,"V5",input,32*mib,errc::invalid_graph,3046,
          "VCF sample matches multiple primary leaves");
        source.nodes[2].compat_sample=old_primary;CHECK(frozen.unchanged(source));
        reject_vcf(source,"V6",overlay_text,1,errc::resource_limit,0,nullptr);
        overlay_source(source,output,output_memory);CHECK(frozen.unchanged(source));
      }
      CHECK(!source_memory.current()&&!source_memory.scratch_current());
    }
    stage="V1_owned_after_SOURCE_death";content(output,true,true,scratch);++owned_survivors;
    ::puts("C301 V1:reordered exact VCF bindings/GT0,22 preserved text bytes and all6 mutations;SOURCE and views retired PASS");
  }
  CHECK(!output_memory.current()&&!output_memory.scratch_current()&&!scratch.current()&&!scratch.scratch_current());
  CHECK(cases==11&&fasta_calls==5&&vcf_calls==6&&successes==2&&rejections==9&&owned_survivors==2);
  ::puts("C301 import name lookup:11 public cases,FASTA5/VCF6,positive2/rejected9,owned survivors2;literal payload/errors/resources PASS");
}
