#include "fitch_fixture.hpp"
#include <ogi_phylo/fasta_newick.hpp>
#include <ogi_phylo/input.hpp>
#include <ogi_phylo/save_native.hpp>
#include <ogi_phylo/save_newick.hpp>
#include <ogi_phylo/vcf.hpp>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>

using namespace ogi_phylo;
namespace {
constexpr uint64_t mib=uint64_t{1}<<20;
int failures{};
void check(bool good,int line){if(!good){fprintf(stderr,"VCF science assertion at %d\n",line);++failures;}}
#define CHECK(v) check(bool(v),__LINE__)
#define REQUIRE(v) do{if(!(v)){check(false,__LINE__);return;}}while(false)
byte_view text(const char* s){return {reinterpret_cast<const uint8_t*>(s),strlen(s)};}
struct model {
  const char *alignment{},*newick{},*reference{},*vcf{},*exported{};
  const char* labels[16]{};const char* leaves[16]{};uint64_t parent[16]{};
  uint64_t nodes{},leaf_count{},columns{},changes{},raw_mutations{},score{},ua{};
};
model fixture(unsigned kind){model m{};
  if(kind<2){m.nodes=8;m.leaf_count=4;m.columns=kind?2:4;m.changes=kind?1:4;m.raw_mutations=kind?5:6;m.score=kind?4:5;m.ua=kind?1:2;m.reference="ACGTAC";
    m.alignment=">O'Brien\nACGTAC\n>two words\nCCGTTC\n>\xce\xbb:[]()\nGCGTTC\n>plain_name\nTCGTTC";
    m.newick="(('O''Brien','two words')'AB',('\xce\xbb:[]()','plain_name')'CD')'root label';";
    m.exported="(('O''Brien','two words'),('\xce\xbb:[]()','plain_name'));\n";
    const char* labels[]{"","root label","AB","O'Brien","two words","CD","\xce\xbb:[]()","plain_name"};
    const uint64_t parents[]{0,0,1,2,2,1,5,5};for(unsigned i=0;i<8;++i){m.labels[i]=labels[i];m.parent[i]=parents[i];}
    m.leaves[3]=kind?"ACGTAC":"GCGTAC";m.leaves[4]="ACGTTC";m.leaves[6]=kind?"GCGTTC":"CCGTTC";m.leaves[7]=kind?"TCGTTC":"GCGTTC";
    m.vcf=kind?"##fileformat=VCFv4.2\n#CHROM\tPOS\tID\tREF\tALT\tQUAL\tFILTER\tINFO\tFORMAT\t\xce\xbb:[]()\ttwo words\nchr1\t1\t.\tA\tC,G\t.\tPASS\t.\tAD:DP:GT\t0,0,3:3:2\t4,0,0:4:0|0":
      "##fileformat=VCFv4.2\r\n#CHROM\tPOS\tID\tREF\tALT\tQUAL\tFILTER\tINFO\tFORMAT\tplain_name\ttwo words\tO'Brien\t\xce\xbb:[]()\r\nchr1\t1\t.\tA\tC,G\t.\tPASS\t.\tDP:GT:AD\t9:2/2:0,0,9\t8:0/0:8,0,0\t7:2:0,0,7\t6:1|1:0,6,0";
  }else{m.nodes=2;m.leaf_count=m.columns=m.changes=1;m.reference="A";m.alignment=">solo\nC";m.newick="'solo';";m.exported="'solo';\n";
    m.labels[0]="";m.labels[1]="solo";m.leaves[1]="A";m.vcf="#CHROM\tPOS\tID\tREF\tALT\tQUAL\tFILTER\tINFO\tFORMAT\tsolo\nchr1\t1\t.\tA\tG\t.\tPASS\t.\tGT\t0";
  }return m;
}
uint8_t base(char c){return c=='A'?0:c=='C'?1:c=='G'?2:3;}
struct truth {uint8_t states[16][8]{};uint64_t score{},ua{};};
// Literal whole-leaf sequences and parent roles supply this full-state oracle.
truth oracle(const model& m){truth out{};for(size_t p=0;p<strlen(m.reference);++p){uint64_t costs[16][4]{};uint8_t masks[16]{};
    for(uint64_t n=m.nodes;n--;){uint64_t best=__UINT64_MAX__;for(uint8_t b=0;b<4;++b){uint64_t value{};
        if(m.leaves[n])value=base(m.leaves[n][p])==b?0:1000000;
        else for(uint64_t child=n+1;child<m.nodes;++child)if(m.parent[child]==n){uint64_t least=__UINT64_MAX__;
          for(uint8_t state=0;state<4;++state){const auto cost=costs[child][state]+uint64_t(state!=b);if(cost<least)least=cost;}value+=least;}
        costs[n][b]=value;if(value<best){best=value;masks[n]=uint8_t(1u<<b);}else if(value==best)masks[n]|=uint8_t(1u<<b);}}
    const auto fixed=base(m.reference[p]);out.score+=costs[0][fixed];out.states[0][p]=fixed;
    for(uint64_t n=1;n<m.nodes;++n){auto chosen=out.states[m.parent[n]][p];if(!(masks[n]&(1u<<chosen))){chosen=0;while(!(masks[n]&(1u<<chosen)))++chosen;}
      out.states[n][p]=chosen;if(!m.parent[n])out.ua+=chosen!=fixed;}}
  return out;
}
bool equal(const graph& g,text_ref value,const char* s){if(value.size!=strlen(s)||value.offset>g.strings.size()||value.size>g.strings.size()-value.offset)return false;
  for(uint64_t i=0;i<value.size;++i)if(g.strings[value.offset+i]!=uint8_t(s[i]))return false;return true;}
bool map(const graph& g,const model& m,uint64_t (&ids)[16]){if(g.nodes.size()!=m.nodes||g.edges.size()!=m.nodes-1||g.root>=m.nodes)return false;
  for(auto& id:ids)id=__UINT64_MAX__;ids[0]=g.root;
  for(uint64_t n=0;n<m.nodes;++n){uint64_t count{};for(uint64_t c=n+1;c<m.nodes;++c)count+=m.parent[c]==n;
    if(g.nodes[ids[n]].outgoing_count!=count||g.nodes[ids[n]].kind!=(!n?node_kind::ua:m.leaves[n]?node_kind::leaf:node_kind::inner))return false;
    uint64_t order{};for(uint64_t c=n+1;c<m.nodes;++c)if(m.parent[c]==n){const auto& edge=g.edges[g.outgoing[g.nodes[ids[n]].outgoing_begin+order]];
      if(edge.parent!=ids[n]||edge.clade!=order++||edge.child>=m.nodes)return false;ids[c]=edge.child;for(uint64_t prior=0;prior<c;++prior)if(ids[prior]==ids[c])return false;}}
  return true;
}
float weight(uint64_t role){constexpr float values[]{0,-0.0f,2.5f,-4.0f,1.25f,7.0f,-0.5f,9.0f};return values[role];}
uint8_t state(const model& m,const truth& t,uint64_t n,size_t p,bool assigned){return assigned?t.states[n][p]:base(m.leaves[n]?m.leaves[n][p]:m.reference[p]);}
bool content(const graph& g,const model& m,const truth& t,bool assigned,bool native){uint64_t ids[16]{};if(!g.finalized||!map(g,m,ids)||
    g.format!=(native?source_format::native:source_format::fasta_newick)||!equal(g,g.reference_sequence,m.reference)||!equal(g,g.reference_id,"ref")||g.newick.size||g.samples.size()!=m.leaf_count)return false;
  uint64_t total{};for(uint64_t n=0;n<m.nodes;++n){const auto& node=g.nodes[ids[n]];
    if(!equal(g,node.label,native?"":m.labels[n])||node.annotation_count||(!native&&node.source_id!=int64_t(900-13*n)))return false;
    if(m.leaves[n]){if(!node.compat_sample_present||node.sample_count!=1||!equal(g,node.compat_sample,m.labels[n])||!equal(g,g.samples[node.samples_begin],m.labels[n]))return false;}
    else if(node.sample_count||node.compat_sample_present)return false;
    for(size_t p=0;p<strlen(m.reference);++p)if(fitch_test::base(g,ids[n],int32_t(p+1))!=state(m,t,n,p,assigned))return false;
    if(!n)continue;const auto& edge=g.edges[g.incoming[node.incoming_begin]];const auto expected=weight(n);uint32_t a{},b{};memcpy(&a,&edge.weight,4);memcpy(&b,&expected,4);
    if(a!=b||(!native&&edge.source_id!=int64_t(300-7*n)))return false;uint64_t at{};
    for(size_t p=0;p<strlen(m.reference);++p){const auto from=state(m,t,m.parent[n],p,assigned),to=state(m,t,n,p,assigned);if(from==to)continue;
      if(at>=edge.mutation_count)return false;const auto& change=g.mutations[edge.mutation_begin+at++];
      if(change.position!=int32_t(p+1)||change.parent!=from||(native?change.has_reference:(!change.has_reference||change.reference!=base(m.reference[p])))||change.allele_count!=1||
        g.alleles[change.alleles_begin]!=to||change.chromosome.size)return false;}
    if(at!=edge.mutation_count)return false;total+=at;}
  return total==g.mutations.size()&&total==(assigned?m.score:m.raw_mutations);
}
bool bytes(const char* path,const char* expected){auto* file=fopen(path,"rb");if(!file)return false;bool same=true;
  for(size_t i=0;i<strlen(expected);++i)if(fgetc(file)!=uint8_t(expected[i]))same=false;same=same&&fgetc(file)==EOF&&!ferror(file);return !fclose(file)&&same;}
void run(const char* directory,unsigned kind,storage_backend backend,unsigned workers){const auto m=fixture(kind);const auto t=oracle(m);CHECK(t.score==m.score&&t.ua==m.ua);
  if(kind<2)CHECK(m.leaves[4][0]=='A'&&m.leaves[4][4]=='T'); // GT0 clears old C; unmentioned position5 stays T.
  memory_budget source_memory{32*mib},overlay_memory{32*mib},assigned_memory{32*mib},setup{8*mib};error e{};
  {graph overlay{};load_options options{.memory=&overlay_memory,.storage=backend,.workers=workers};
    {graph source{};load_options input{.memory=&source_memory,.storage=backend,.workers=workers};char ref[128]{};snprintf(ref,sizeof ref,">ref\n%s",m.reference);
      REQUIRE(load_fasta_newick(text(m.alignment),text(m.newick),text(ref),input,source,e));uint64_t ids[16]{};REQUIRE(map(source,m,ids));
      // Objective weights/provenance are seeded after FASTA import, independently
      // of Newick branch lengths, to exercise payload preservation by overlay.
      for(uint64_t n=0;n<m.nodes;++n){source.nodes[ids[n]].source_id=int64_t(900-13*n);if(n){auto& edge=source.edges[source.incoming[source.nodes[ids[n]].incoming_begin]];edge.source_id=int64_t(300-7*n);edge.weight=weight(n);}}
      CHECK(fitch_test::base(source,ids[kind<2?4:1],1)==1);fitch_test::frozen frozen{source};const auto* stable=&source.nodes[source.root];
      const auto size=strlen(m.vcf);auto* borrowed=static_cast<uint8_t*>(malloc(size));REQUIRE(borrowed);memcpy(borrowed,m.vcf,size);uint8_t contig[]{'c','h','r','1'};vcf_metrics report{};
      const bool applied=apply_vcf_snps(source,{borrowed,size},{contig,4},options,overlay,e,report);memset(borrowed,0x55,size);free(borrowed);memset(contig,0x55,4);
      if(!applied)fprintf(stderr,"VCF overlay %u/%llu %s\n",unsigned(e.code),static_cast<unsigned long long>(e.offset),e.message);REQUIRE(applied);
      CHECK(report.sample_columns==m.columns&&report.records==1&&report.calls==m.columns&&report.reference_calls==1&&report.changed_calls==m.changes&&report.changed_leaves==m.changes&&
        report.nodes==m.nodes&&report.edges==m.nodes-1&&report.mutations==m.raw_mutations&&report.workspace_bytes&&frozen.unchanged(source)&&&source.nodes[source.root]==stable);
    }CHECK(!source_memory.current());CHECK(content(overlay,m,t,false,false));
    if(kind==2)CHECK(!overlay.nodes[overlay.edges[overlay.outgoing[overlay.nodes[overlay.root].outgoing_begin]].child].genome.count&&!overlay.mutations.size());
    {graph assigned{};load_options output{.memory=&assigned_memory,.storage=backend,.workers=workers};fitch_test::frozen frozen{overlay};
      {tree_fitch owner{};load_options init{.memory=&setup};fitch_metrics metrics{};REQUIRE(owner.initialize(overlay,init,e)&&owner.reassign(assigned,output,{},metrics,e)&&owner.verify(assigned,output,{},e));
        CHECK(metrics.source_score==m.raw_mutations&&!metrics.source_ua_score&&metrics.score==m.score&&metrics.ua_score==m.ua&&frozen.unchanged(overlay));}
      CHECK(content(assigned,m,t,true,false));memory_budget writer{8*mib};char pb[512]{},nw[512]{};snprintf(pb,sizeof pb,"%s/result-%u.pb",directory,kind);snprintf(nw,sizeof nw,"%s/result-%u.nwk",directory,kind);
      REQUIRE(save_native(assigned,pb,writer,e)&&save_newick(assigned,nw,writer,e));CHECK(bytes(nw,m.exported)&&!writer.current());
      memory_budget loaded_memory{32*mib},scratch{8*mib};{input_source file;graph loaded{};load_options input{.memory=&loaded_memory};
        REQUIRE(file.open(pb,{},loaded_memory,e)&&load_native(file.view(),input,loaded,e)&&finalize_graph(loaded,input,e));
        CHECK(content(loaded,m,t,true,true)&&validate_semantics(loaded,{.memory=&scratch},e)&&validate_semantics_dense(loaded,{.memory=&scratch},e));}
      CHECK(!loaded_memory.current()&&!scratch.current()&&!unlink(pb)&&!unlink(nw));
    }CHECK(!assigned_memory.current()&&!setup.current());
  }CHECK(!source_memory.current()&&!overlay_memory.current());
}
}
int main(){char directory[]="/tmp/ogi-vcf-science-XXXXXX";if(!mkdtemp(directory))return 1;
  run(directory,0,storage_backend::chain,1);run(directory,1,storage_backend::cdra,4);run(directory,2,storage_backend::chain,1);CHECK(!rmdir(directory));
  if(!failures)puts("VCF explicit GT0, located GT/multiALT, untouched genotypes, owned TREE/Fitch/PB science pass");return failures?1:0;
}
