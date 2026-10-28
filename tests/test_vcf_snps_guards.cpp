#include "final_context_fixture.hpp"
#include "spr_min_collect_fixture.hpp"
#include <ogi_phylo/vcf.hpp>
#include <stdio.h>
#include <string.h>
using namespace ogi_phylo;
namespace fc=final_context_test;
namespace {
constexpr uint64_t mib=uint64_t{1}<<20;int failures{};
void check(bool value,int line){if(!value){fprintf(stderr,"VCF guard at %d\n",line);++failures;}}
#define CHECK(v) check(bool(v),__LINE__)
#define REQUIRE(v) do{if(!(v)){check(false,__LINE__);return;}}while(false)
byte_view text(const char* s){return {reinterpret_cast<const uint8_t*>(s),strlen(s)};}
constexpr char header[]="##fileformat=VCFv4.2\n#CHROM\tPOS\tID\tREF\tALT\tQUAL\tFILTER\tINFO\tFORMAT\ta\n";
constexpr char row[]="chr1\t1\t.\tA\tG\t.\t.\t.\tGT\t1\n";
struct ledger{uint64_t current,peak,allocations,copies,scratch,scratch_peak;};
ledger observe(const memory_budget& m){return {m.current(),m.peak(),m.allocation_count(),m.tracked_copy_bytes(),m.scratch_current(),m.scratch_peak()};}
bool same(ledger a,ledger b){return a.current==b.current&&a.peak==b.peak&&a.allocations==b.allocations&&a.copies==b.copies&&a.scratch==b.scratch&&a.scratch_peak==b.scratch_peak;}
bool fresh(const graph& g){return !g.memory&&!g.finalized&&!g.nodes.size()&&!g.edges.size();}
fc::model model(bool boundary=false){fc::model m{};m.nodes=5;if(boundary)m.state[0][0]=1;m.name[2]='a';m.name[3]='b';m.name[4]='c';m.state[2][0]=1;m.state[3][1]=2;m.state[4][2]=3;fc::add(m,0,1,0,-0.0f);fc::add(m,1,2,0,2);fc::add(m,1,3,1,3);fc::add(m,1,4,2,4);return m;}
bool make(char* out,size_t size,const char* sample="a",const char* chrom="chr1",const char* pos="1",const char* ref="A",const char* alt="G",const char* format="GT",const char* call="1"){
  const int n=snprintf(out,size,"##fileformat=VCFv4.2\n#CHROM\tPOS\tID\tREF\tALT\tQUAL\tFILTER\tINFO\tFORMAT\t%s\n%s\t%s\t.\t%s\t%s\t.\t.\t.\t%s\t%s\n",sample,chrom,pos,ref,alt,format,call);return n>0&&size_t(n)<size;}
void reject(const graph& source,const char* vcf,errc code){memory_budget memory{16*mib};error e{};fitch_test::frozen frozen{source};const auto original=observe(*source.memory);
  {graph output{};vcf_metrics m{};m.records=99;CHECK(!apply_vcf_snps(source,text(vcf),text("chr1"),{.memory=&memory},output,e,m)&&e.code==code&&m.records<=2&&fresh(output)&&!memory.current()&&!memory.scratch_current()&&same(original,observe(*source.memory))&&frozen.unchanged(source));}CHECK(!memory.current());}
void format_and_calls(const graph& source){char input[4096]{};
  REQUIRE(make(input,sizeof input,"unknown"));reject(source,input,errc::invalid_graph);REQUIRE(make(input,sizeof input,"a\ta","chr1","1","A","G","GT","1\t0"));reject(source,input,errc::invalid_graph);reject(source,row,errc::malformed);
  REQUIRE(make(input,sizeof input,"a","chr1","1","A","G","GT",""));reject(source,input,errc::unsupported);
  struct bad{const char* format;const char* call;errc code;};const bad calls[]{{"DP","8",errc::unsupported},{"GT",".",errc::unsupported},{"GT","0/1",errc::unsupported},{"GT","10",errc::invalid_graph}};for(const auto& value:calls){REQUIRE(make(input,sizeof input,"a","chr1","1","A","G",value.format,value.call));reject(source,input,value.code);}
  const char* unsupported_alt[]{"AG","N"};for(const auto* alt:unsupported_alt){REQUIRE(make(input,sizeof input,"a","chr1","1","A",alt));reject(source,input,errc::unsupported);}
  REQUIRE(make(input,sizeof input,"a","chr1","1","C"));reject(source,input,errc::invalid_graph);const char* positions[]{"0","4"};for(const auto* pos:positions){REQUIRE(make(input,sizeof input,"a","chr1",pos));reject(source,input,errc::invalid_graph);}REQUIRE(make(input,sizeof input,"a","chr1","1x"));reject(source,input,errc::malformed);
  REQUIRE(make(input,sizeof input,"a","other"));reject(source,input,errc::invalid_graph);snprintf(input,sizeof input,"%s%s%s",header,row,row);reject(source,input,errc::invalid_graph);
  snprintf(input,sizeof input,"%schr1\t2\t.\tA\tG\t.\t.\t.\tGT\t1\n%s",header,row);reject(source,input,errc::invalid_graph);
}
void source_and_roles(){memory_budget source_memory{32*mib},memory{16*mib};error e{};char good[4096]{};REQUIRE(make(good,sizeof good));
  {graph source{},dag{},boundary{};REQUIRE(fc::emit(model(),source,{.memory=&source_memory},e)&&collect_test::emit(dag,{.memory=&source_memory},e)&&fc::emit(model(true),boundary,{.memory=&source_memory},e));format_and_calls(source);reject(dag,good,errc::unsupported);reject(boundary,good,errc::unsupported);
    source.finalized=false;reject(source,good,errc::invalid_graph);source.finalized=true;const auto root=source.root;source.root=source.nodes.size();reject(source,good,errc::invalid_graph);source.root=root;
    const auto leaf=source.nodes[2];source.nodes[2].sample_count=2;reject(source,good,errc::unsupported);source.nodes[2]=leaf;
    const auto ref=source.reference_sequence;const auto base=source.strings[ref.offset];source.strings[ref.offset]='N';reject(source,good,errc::unsupported);source.strings[ref.offset]=base;
    fitch_test::frozen frozen{source};const auto original=observe(source_memory),out=observe(memory);vcf_metrics m{};
    {graph output{};CHECK(!apply_vcf_snps(source,text(good),text("chr1"),{.memory=&source_memory},output,e,m)&&e.code==errc::invalid_graph&&fresh(output)&&same(original,observe(source_memory)));}
    {graph output{};load_options o{.memory=&memory,.root_boundary={&source.genome_storage,source.nodes[source.root].genome}};CHECK(!apply_vcf_snps(source,text(good),text("chr1"),o,output,e,m)&&e.code==errc::unsupported&&fresh(output)&&same(out,observe(memory)));}
    {graph output{};REQUIRE(fc::emit(model(),output,{.memory=&memory},e));fitch_test::frozen populated{output};const auto owned=observe(memory);CHECK(!apply_vcf_snps(source,text(good),text("chr1"),{.memory=&memory},output,e,m)&&e.code==errc::invalid_graph&&same(owned,observe(memory))&&populated.unchanged(output));}
    {graph output{};load_options o{.memory=&memory,.max_record_bytes=1};CHECK(!apply_vcf_snps(source,text(good),text("chr1"),o,output,e,m)&&e.code==errc::resource_limit&&fresh(output)&&!memory.current()&&!memory.scratch_current());}
    memory_budget tiny{1};{graph output{};CHECK(!apply_vcf_snps(source,text(good),text("chr1"),{.memory=&tiny},output,e,m)&&e.code==errc::resource_limit&&!tiny.scratch_current());}CHECK(!tiny.current()&&!tiny.scratch_current());
    CHECK(same(original,observe(source_memory))&&frozen.unchanged(source)&&!memory.current()&&!memory.scratch_current());
  }CHECK(!source_memory.current()&&!memory.current());}
}
int main(){source_and_roles();if(!failures)puts("VCF strict sample/GT/REF/site guards, TREE/reference profile, source immutability and fresh-output ownership drain pass");return failures?1:0;}
