#include "fitch_fixture.hpp"
#include <ogi_phylo/fasta_newick.hpp>
#include <ogi_phylo/input.hpp>
#include <ogi_phylo/save_native.hpp>
#include <ogi_phylo/save_newick.hpp>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>

using namespace ogi_phylo;
namespace {
constexpr uint64_t mib=uint64_t{1}<<20;
int failures{};
void check(bool good,int line){if(!good){fprintf(stderr,"FASTA/Newick science assertion at %d\n",line);++failures;}}
#define CHECK(v) check(bool(v),__LINE__)
#define REQUIRE(v) do{if(!(v)){check(false,__LINE__);return;}}while(false)
struct model {
  const char *alignment{},*newick{},*reference_input{},*reference{},*reference_id{},*exported{};
  const char* labels[16]{};const char* sequences[16]{};
  uint64_t parent[16]{},nodes{},leaves{},raw_mutations{},score{},ua{};
};
model fixture(unsigned kind,bool fasta_reference){model m{};
  if(!kind){m.nodes=8;m.leaves=4;m.raw_mutations=6;m.score=5;m.ua=1;m.reference="ACGTAC";
    m.reference_input=fasta_reference?"> reference id \t\r\nacg\r\nt a c":" a c\tg t a c \r\n";m.reference_id=fasta_reference?"reference id":"";
    m.alignment="> plain_name \r\nt c g\r\nt t c\r\n>  two words\t\r\ncc\r\ngt tc\r\n>O'Brien\r\na c g t a c\r\n> \xce\xbb:[]() \r\ngCgT\nTc";
    m.newick="(('O''Brien':1.25,'two words':2e0)'AB':-4,('\xce\xbb:[]()':.5,'plain_name':5)'CD':3)'root label':0;\r\n";
    m.exported="(('O''Brien','two words'),('\xce\xbb:[]()','plain_name'));\n";
    const char* labels[]{"","root label","AB","O'Brien","two words","CD","\xce\xbb:[]()","plain_name"};
    const uint64_t parents[]{0,0,1,2,2,1,5,5};for(unsigned i=0;i<8;++i){m.labels[i]=labels[i];m.parent[i]=parents[i];}
    m.sequences[3]="ACGTAC";m.sequences[4]="CCGTTC";m.sequences[6]="GCGTTC";m.sequences[7]="TCGTTC";
  }else if(kind==1){m.nodes=2;m.leaves=1;m.raw_mutations=m.score=m.ua=2;m.reference="AC";m.reference_input=" a c\n";m.reference_id="";
    m.alignment="> one leaf \r\n t g";m.newick="'one leaf':0;";m.labels[0]="";m.labels[1]="one leaf";m.sequences[1]="TG";m.exported="'one leaf';\n";
  }else{m.nodes=5;m.leaves=3;m.raw_mutations=m.score=3;m.ua=1;m.reference="T";m.reference_input=" t \r\n";m.reference_id="";
    m.alignment=">C\nG\n>A\nA\n>B\nC";m.newick="('A':5,'B':3e0,'C':.5);";m.exported="('A','B','C');\n";
    m.labels[0]=m.labels[1]="";for(unsigned i=2;i<5;++i){m.parent[i]=1;m.labels[i]=i==2?"A":i==3?"B":"C";m.sequences[i]=i==2?"A":i==3?"C":"G";}
  }return m;
}
uint8_t base(char c){return c=='A'?0:c=='C'?1:c=='G'?2:3;}
struct truth {uint8_t assigned[16][8]{};uint64_t score{},ua{};};
// Full four-state Sankoff costs, computed from literal leaf sequences and
// parent roles. The production graph/scorer/loader is not an oracle input.
truth oracle(const model& m){truth out{};for(size_t site=0;site<strlen(m.reference);++site){uint64_t costs[16][4]{};uint8_t masks[16]{};
    for(uint64_t n=m.nodes;n--;){uint64_t best=__UINT64_MAX__;
      for(uint8_t b=0;b<4;++b){uint64_t value{};if(m.sequences[n])value=base(m.sequences[n][site])==b?0:1000000;
        else for(uint64_t child=n+1;child<m.nodes;++child)if(m.parent[child]==n){uint64_t minimum=__UINT64_MAX__;
          for(uint8_t state=0;state<4;++state){const auto candidate=costs[child][state]+uint64_t(b!=state);if(candidate<minimum)minimum=candidate;}value+=minimum;}
        costs[n][b]=value;if(value<best){best=value;masks[n]=uint8_t(1u<<b);}else if(value==best)masks[n]|=uint8_t(1u<<b);}}
    const auto fixed=base(m.reference[site]);out.score+=costs[0][fixed];out.assigned[0][site]=fixed;
    for(uint64_t n=1;n<m.nodes;++n){auto chosen=out.assigned[m.parent[n]][site];if(!(masks[n]&(1u<<chosen))){chosen=0;while(!(masks[n]&(1u<<chosen)))++chosen;}
      out.assigned[n][site]=chosen;if(!m.parent[n])out.ua+=chosen!=fixed;}
  }return out;
}
bool same_text(const graph& g,text_ref text,const char* expected){if(text.size!=strlen(expected))return false;
  for(size_t i=0;i<text.size;++i)if(g.strings[text.offset+i]!=uint8_t(expected[i]))return false;return true;}
bool mapping(const graph& g,const model& m,uint64_t (&ids)[16]){if(!g.finalized||g.nodes.size()!=m.nodes||g.edges.size()!=m.nodes-1||g.root>=g.nodes.size())return false;
  for(auto& id:ids)id=__UINT64_MAX__;ids[0]=g.root;for(uint64_t n=0;n<m.nodes;++n){uint64_t children{};for(uint64_t c=n+1;c<m.nodes;++c)children+=m.parent[c]==n;
    if(g.nodes[ids[n]].outgoing_count!=children||g.nodes[ids[n]].kind!=(!n?node_kind::ua:m.sequences[n]?node_kind::leaf:node_kind::inner))return false;
    uint64_t ordinal{};for(uint64_t c=n+1;c<m.nodes;++c)if(m.parent[c]==n){const auto edge_id=g.outgoing[g.nodes[ids[n]].outgoing_begin+ordinal];if(edge_id>=g.edges.size())return false;
      const auto& edge=g.edges[edge_id];if(edge.parent!=ids[n]||edge.child>=g.nodes.size()||edge.clade!=ordinal++)return false;ids[c]=edge.child;
      for(uint64_t prior=0;prior<c;++prior)if(ids[prior]==ids[c])return false;}}
  return true;
}
uint8_t expected_base(const model& m,const truth& t,uint64_t role,size_t site,bool assigned){return assigned?t.assigned[role][site]:base(m.sequences[role]?m.sequences[role][site]:m.reference[site]);}
bool content(const graph& g,const model& m,const truth& t,bool assigned,bool native){uint64_t ids[16]{};if(!mapping(g,m,ids)||g.format!=(native?source_format::native:source_format::fasta_newick)||
    !same_text(g,g.reference_sequence,m.reference)||!same_text(g,g.reference_id,m.reference_id)||g.newick.size||g.samples.size()!=m.leaves)return false;
  uint64_t mutations{};for(uint64_t n=0;n<m.nodes;++n){const auto& node=g.nodes[ids[n]];
    if(!same_text(g,node.label,native?"":m.labels[n])||node.annotation_count)return false;
    if(m.sequences[n]){if(!node.compat_sample_present||node.sample_count!=1||!same_text(g,node.compat_sample,m.labels[n])||!same_text(g,g.samples[node.samples_begin],m.labels[n]))return false;}
    else if(node.compat_sample_present||node.sample_count)return false;
    for(size_t site=0;site<strlen(m.reference);++site)if(fitch_test::base(g,ids[n],int32_t(site+1))!=expected_base(m,t,n,site,assigned))return false;
    if(!n)continue;const auto edge_id=g.incoming[node.incoming_begin];const auto& edge=g.edges[edge_id];uint64_t at{};
    uint32_t bits{};memcpy(&bits,&edge.weight,sizeof bits);if(bits)return false;
    for(size_t site=0;site<strlen(m.reference);++site){const auto parent=expected_base(m,t,m.parent[n],site,assigned),child=expected_base(m,t,n,site,assigned);if(parent==child)continue;
      if(at>=edge.mutation_count)return false;const auto& change=g.mutations[edge.mutation_begin+at++];
      if(change.position!=int32_t(site+1)||change.parent!=parent||change.allele_count!=1||g.alleles[change.alleles_begin]!=child||
          (change.has_reference&&change.reference!=base(m.reference[site])))return false;}
    if(at!=edge.mutation_count)return false;mutations+=at;}
  return mutations==g.mutations.size()&&mutations==(assigned?m.score:m.raw_mutations);
}
void load_owned(const model& m,const load_options& o,graph& g,fasta_newick_metrics& metrics,error& e){const char* inputs[]{m.alignment,m.newick,m.reference_input};char* copies[3]{};byte_view views[3]{};
  for(unsigned i=0;i<3;++i){const auto size=strlen(inputs[i]);copies[i]=static_cast<char*>(malloc(size));if(!copies[i]){check(false,__LINE__);return;}memcpy(copies[i],inputs[i],size);views[i]={reinterpret_cast<const uint8_t*>(copies[i]),size};}
  const bool loaded=load_fasta_newick(views[0],views[1],views[2],o,g,e,metrics);
  for(unsigned i=0;i<3;++i){memset(copies[i],0x55,views[i].size);free(copies[i]);}
  CHECK(loaded);if(!loaded)fprintf(stderr,"FASTA/Newick loader %u/%llu %s\n",unsigned(e.code),static_cast<unsigned long long>(e.offset),e.message);
}
bool bytes(const char* path,const char* expected){auto* file=fopen(path,"rb");if(!file)return false;bool same=true;
  for(size_t i=0;i<strlen(expected);++i)if(fgetc(file)!=uint8_t(expected[i]))same=false;same=same&&fgetc(file)==EOF&&!ferror(file);return !fclose(file)&&same;}
void run(const char* directory,unsigned ordinal,unsigned kind,bool fasta_reference,storage_backend backend){const auto m=fixture(kind,fasta_reference);const auto t=oracle(m);
  CHECK(t.score==m.score&&t.ua==m.ua);if(!kind)CHECK(t.assigned[2][4]==3&&t.assigned[3][4]==0); // T->A reversion on AB->O'Brien.
  uint64_t source_ua{};for(uint64_t n=1;n<m.nodes;++n)if(!m.parent[n])for(size_t site=0;site<strlen(m.reference);++site)
    source_ua+=expected_base(m,t,n,site,false)!=base(m.reference[site]);CHECK(source_ua==(kind==1?2u:0u));
  memory_budget source_memory{32*mib},assigned_memory{32*mib},setup{8*mib};error e{};
  {graph assigned{};load_options out{.memory=&assigned_memory,.storage=backend};
    {graph source{};load_options in{.memory=&source_memory,.storage=backend};fasta_newick_metrics metrics{};load_owned(m,in,source,metrics,e);REQUIRE(source.finalized);
      CHECK(content(source,m,t,false,false)&&metrics.records==m.leaves&&metrics.leaves==m.leaves&&metrics.sites==strlen(m.reference)&&metrics.nodes==m.nodes&&metrics.edges==m.nodes-1&&
        metrics.mutations==m.raw_mutations&&metrics.workspace_bytes&&source.nodes[source.root].genome.count==0);
      fitch_test::frozen frozen{source};const auto* node_address=&source.nodes[source.root];const auto* edge_address=&source.edges[0];tree_fitch owner{};
      load_options init{.memory=&setup};fitch_options algorithm{};algorithm.tile_sites=2;fitch_metrics fitch{};
      REQUIRE(owner.initialize(source,init,e)&&owner.reassign(assigned,out,algorithm,fitch,e)&&owner.verify(assigned,out,algorithm,e));
      CHECK(fitch.source_score==m.raw_mutations&&fitch.source_ua_score==source_ua&&fitch.score==m.score&&fitch.ua_score==m.ua&&frozen.unchanged(source)&&
        &source.nodes[source.root]==node_address&&&source.edges[0]==edge_address);
    }CHECK(!source_memory.current()&&!setup.current());
    // Original byte views and the loaded source TREE are gone before export.
    CHECK(content(assigned,m,t,true,false));fitch_test::frozen frozen{assigned};memory_budget writer{8*mib};char pb[512]{},newick[512]{};
    snprintf(pb,sizeof pb,"%s/assigned-%u.pb",directory,ordinal);snprintf(newick,sizeof newick,"%s/assigned-%u.nwk",directory,ordinal);
    REQUIRE(save_native(assigned,pb,writer,e)&&save_newick(assigned,newick,writer,e));CHECK(bytes(newick,m.exported)&&frozen.unchanged(assigned)&&!writer.current());
    memory_budget loaded_memory{32*mib},validation{8*mib};{graph loaded{};input_source input;load_options options{.memory=&loaded_memory,.storage=backend};
      REQUIRE(input.open(pb,{},loaded_memory,e)&&load_native(input.view(),options,loaded,e)&&finalize_graph(loaded,options,e));
      CHECK(content(loaded,m,t,true,true)&&validate_semantics(loaded,{.memory=&validation},e)&&validate_semantics_dense(loaded,{.memory=&validation},e));
    }CHECK(!loaded_memory.current()&&!validation.current());CHECK(!unlink(pb)&&!unlink(newick));
  }CHECK(!source_memory.current()&&!assigned_memory.current()&&!setup.current());
}
}
int main(){char directory[]="/tmp/ogi-fasta-newick-XXXXXX";if(!mkdtemp(directory))return 1;
  run(directory,0,0,true,storage_backend::chain);run(directory,1,0,false,storage_backend::cdra);
  run(directory,2,1,false,storage_backend::chain);run(directory,3,2,false,storage_backend::cdra);CHECK(!rmdir(directory));
  if(!failures)puts("strict FASTA/Newick owned trees, full-state/reversion Fitch and projected PB/Newick outputs pass");return failures?1:0;
}
