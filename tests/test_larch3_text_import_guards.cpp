#include "final_context_fixture.hpp"
#include <ogi_phylo/larch3.hpp>
#include <ogi_phylo/save_native.hpp>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
using namespace ogi_phylo;
namespace fc=final_context_test;
namespace {
constexpr uint64_t mib=uint64_t{1}<<20;int failures{};
void check(bool value,int line){if(!value){fprintf(stderr,"text import guard at %d\n",line);++failures;}}
#define CHECK(v) check(bool(v),__LINE__)
#define REQUIRE(v) do{if(!(v)){check(false,__LINE__);return;}}while(false)
struct paths{char pb[512]{},fasta[512]{},tree[512]{},reference[512]{},vcf[512]{},bad_fasta[512]{},bad_vcf[512]{},missing[512]{};};
bool write(const char* path,const char* value){FILE* f=fopen(path,"wb");if(!f)return false;const auto size=strlen(value);const bool okay=fwrite(value,1,size,f)==size;return fclose(f)==0&&okay;}
byte_view text(const char* s){return {reinterpret_cast<const uint8_t*>(s),strlen(s)};}
struct ledger{uint64_t current,peak,allocations,copies,scratch,scratch_peak;};
ledger observe(const memory_budget& m){return {m.current(),m.peak(),m.allocation_count(),m.tracked_copy_bytes(),m.scratch_current(),m.scratch_peak()};}
bool same(ledger a,ledger b){return a.current==b.current&&a.peak==b.peak&&a.allocations==b.allocations&&a.copies==b.copies&&a.scratch==b.scratch&&a.scratch_peak==b.scratch_peak;}
bool handle(larch3::object_handle a,larch3::object_handle b){return a.slot==b.slot&&a.generation==b.generation&&a.owner==b.owner;}
bool payload(const fitch_test::frozen& frozen,const graph& g){bool equal=frozen.count==fitch_test::frozen::size(g);if(equal)frozen.transfer(g,nullptr,equal);return equal&&!memcmp(&frozen.metrics,&g.metrics,sizeof frozen.metrics)&&!memcmp(&frozen.genomes,&g.genome_storage.metrics(),sizeof frozen.genomes);}
larch3::workspace_options options(uint64_t output=16*mib){larch3::workspace_options o{};o.storage=storage_backend::cdra;o.workers=1;o.aggregate_bytes=512*mib;o.output_bytes=output;o.max_nodes=128;o.max_edges=512;return o;}
fc::model model(){fc::model m{};m.nodes=4;m.name[2]='a';m.name[3]='b';m.state[2][0]=m.state[3][0]=1;fc::add(m,0,1,0,-0.0f);fc::add(m,1,2,0,2);fc::add(m,1,3,1,3);return m;}
bool same_inventory(const larch3::workspace_snapshot& a,const larch3::workspace_snapshot& b){if(a.graph_count!=b.graph_count||a.load_count!=b.load_count||a.reserved_bytes!=b.reserved_bytes||a.main_owned_bytes!=b.main_owned_bytes||a.private_owned_bytes!=b.private_owned_bytes)return false;
  for(uint64_t i=0;i<a.graph_count;++i)if(!handle(a.graphs[i].handle,b.graphs[i].handle)||strcmp(a.graphs[i].name,b.graphs[i].name)||a.graphs[i].nodes!=b.graphs[i].nodes||a.graphs[i].edges!=b.graphs[i].edges||a.graphs[i].mutations!=b.graphs[i].mutations)return false;return true;}
template<class Call>void reject(larch3::workspace& w,memory_budget& main,larch3::object_handle held,Call call,errc code,bool attempted,bool cheap){error e{};larch3::workspace_snapshot before{},after{};REQUIRE(w.list_objects(before,e));const auto* g=w.graph_view(held,e);REQUIRE(g);fitch_test::frozen frozen{*g};const auto memory=observe(main);larch3::object_handle out=held;larch3::resident_text_import_report r{};
  CHECK(!call(out,r,e)&&e.code==code&&!r.completed&&!r.published&&!r.load_number&&r.attempted==attempted&&!r.output_current_bytes&&r.output_scratch_peak_bytes<=r.output_peak_bytes&&handle(out,held));
  CHECK(w.list_objects(after,e)&&same_inventory(before,after)&&main.current()==memory.current&&w.graph_view(held,e)==g&&payload(frozen,*g));if(cheap)CHECK(same(memory,observe(main)));}
void typed_failures(const paths& p,uint64_t output){memory_budget main{64*mib};error e{};
  {larch3::workspace w{main,options(output)},foreign{main,options(output)};larch3::object_handle held{};REQUIRE(w.load("held",p.pb,held,e));
    const auto load=[&](const char* name,const char* path,errc code,bool attempted,bool cheap){reject(w,main,held,[&,name,path](auto& out,auto& r,auto& err){return w.load_fasta_newick(name,path,p.tree,p.reference,out,r,err);},code,attempted,cheap);};
    load("held",p.missing,errc::invalid_graph,false,true);load("fresh","-",errc::malformed,false,true);
    if(output==1){load("fresh",p.fasta,errc::resource_limit,true,false);reject(w,main,held,[&](auto& out,auto& r,auto& err){return w.apply_vcf_snps("fresh",held,p.vcf,text("chr1"),out,r,err);},errc::resource_limit,true,false);}
    else{load("fresh",p.missing,errc::io,false,false);load("fresh",p.bad_fasta,errc::unsupported,true,false);
      reject(w,main,held,[&](auto& out,auto& r,auto& err){return w.apply_vcf_snps("fresh",held,p.missing,text("chr1"),out,r,err);},errc::io,false,false);
      reject(w,main,held,[&](auto& out,auto& r,auto& err){return w.apply_vcf_snps("fresh",held,p.bad_vcf,text("chr1"),out,r,err);},errc::unsupported,true,false);
      auto stale=held;++stale.generation;auto other=held;other.owner=&foreign;const larch3::object_handle bad[]{stale,other};for(auto source:bad)reject(w,main,held,[&,source](auto& out,auto& r,auto& err){return w.apply_vcf_snps("fresh",source,p.missing,text("chr1"),out,r,err);},errc::invalid_graph,false,true);
      reject(w,main,held,[&](auto& out,auto& r,auto& err){return w.apply_vcf_snps("held",held,p.missing,text("chr1"),out,r,err);},errc::invalid_graph,false,true);
    }
  }CHECK(!main.current()&&!main.scratch_current());}
void slots_and_syntax(const paths& p){memory_budget main{64*mib},parse{16*mib};error e{};
  {larch3::workspace w{main,options()};larch3::object_handle held{};REQUIRE(w.load("held",p.pb,held,e));const auto* g=w.graph_view(held,e);REQUIRE(g);fitch_test::frozen frozen{*g};larch3::command_frontend f{parse};const auto memory=observe(main);const auto reservation=w.reserved_bytes();
    const char* invalid[]{"load_fasta(out,\"absent\",\"absent\");","load_fasta(out,1,\"absent\",\"absent\");","load_fasta(\"out\",\"absent\",\"absent\",\"absent\");","load_fasta(out,\"bad\\q\",\"absent\",\"absent\");","const p=7;load_fasta(out,p,\"absent\",\"absent\");","apply_vcf(out,held,\"absent\");","apply_vcf(out,\"held\",\"absent\",\"chr1\");","apply_vcf(out,held,1,\"chr1\");","apply_vcf(out,held,\"absent\",1);"};
    for(const auto* command:invalid){CHECK(f.begin(text(command),e)&&f.refine(4,e)==larch3::parse_status::invalid);larch3::dispatch_result d{};CHECK(!f.dispatch(w,nullptr,d,e)&&!d.committed_commands&&w.object_count()==1&&w.graph_view(held,e)==g&&payload(frozen,*g)&&same(memory,observe(main))&&w.reserved_bytes()==reservation);}
    for(unsigned i=1;i<16;++i){char name[24]{};snprintf(name,sizeof name,"slot%u",i);larch3::object_handle out{};REQUIRE(w.load(name,p.pb,out,e));}CHECK(w.object_count()==16);
    reject(w,main,held,[&](auto& out,auto& r,auto& err){return w.load_fasta_newick("overflow",p.missing,p.missing,p.missing,out,r,err);},errc::resource_limit,false,true);
    reject(w,main,held,[&](auto& out,auto& r,auto& err){return w.apply_vcf_snps("overflow",held,p.missing,text("chr1"),out,r,err);},errc::resource_limit,false,true);
  }CHECK(!main.current()&&!parse.current());}
void committed_prefix(const paths& p){memory_budget main{64*mib},parse{16*mib};error e{};
  {larch3::workspace w{main,options()};larch3::command_frontend f{parse};char command[4096]{};snprintf(command,sizeof command,"load_fasta(imported,\"%s\",\"%s\",\"%s\");apply_vcf(rejected,imported,\"%s\",\"chr1\");drop(imported);",p.fasta,p.tree,p.reference,p.bad_vcf);REQUIRE(f.begin(text(command),e)&&f.refine(4,e)==larch3::parse_status::ready);larch3::dispatch_result d{};CHECK(!f.dispatch(w,nullptr,d,e)&&e.code==errc::unsupported&&d.committed_commands==1&&w.object_count()==1);larch3::object_handle imported{};REQUIRE(w.lookup("imported",imported,e));const auto* g=w.graph_view(imported,e);REQUIRE(g);CHECK(g->nodes.size()==4&&g->edges.size()==3&&g->mutations.size()==2&&!g->nodes[g->edges[g->outgoing[g->nodes[g->root].outgoing_begin]].child].genome.count);fitch_test::frozen frozen{*g};const auto memory=observe(main);const auto reservation=w.reserved_bytes();
    CHECK(!f.dispatch(w,nullptr,d,e)&&e.code==errc::unsupported&&d.committed_commands==1&&w.graph_view(imported,e)==g&&payload(frozen,*g)&&same(memory,observe(main))&&w.reserved_bytes()==reservation);larch3::workspace_snapshot inventory{};CHECK(w.list_objects(inventory,e)&&inventory.graph_count==1&&inventory.load_count==1);
  }CHECK(!main.current()&&!parse.current());}
}
int main(){char directory[]="/tmp/ogi-text-import-guards-XXXXXX";if(!mkdtemp(directory))return 1;paths p{};char* names[]{p.pb,p.fasta,p.tree,p.reference,p.vcf,p.bad_fasta,p.bad_vcf,p.missing};const char* suffix[]{"source.pb","source.fa","source.nwk","reference.fa","valid.vcf","invalid.fa","invalid.vcf","absent"};for(unsigned i=0;i<8;++i)snprintf(names[i],512,"%s/%s",directory,suffix[i]);const char* vcf="#CHROM\tPOS\tID\tREF\tALT\tQUAL\tFILTER\tINFO\tFORMAT\ta\nchr1\t1\t.\tA\tG\t.\t.\t.\tGT\t0\n";const char* invalid="#CHROM\tPOS\tID\tREF\tALT\tQUAL\tFILTER\tINFO\tFORMAT\ta\nchr1\t1\t.\tA\tG\t.\t.\t.\tGT\t0/1\n";
  if(!write(p.fasta,">a\nCAA\n>b\nCAA\n")||!write(p.tree,"(a,b);\n")||!write(p.reference,"AAA\n")||!write(p.vcf,vcf)||!write(p.bad_fasta,">a\nNAA\n>b\nCAA\n")||!write(p.bad_vcf,invalid))return 1;{memory_budget source{16*mib},writer{mib};graph g{};error e{};if(!fc::emit(model(),g,{.memory=&source},e)||!save_native(g,p.pb,writer,e))return 1;}
  typed_failures(p,16*mib);typed_failures(p,1);slots_and_syntax(p);committed_prefix(p);for(unsigned i=0;i<7;++i)CHECK(!unlink(names[i]));CHECK(!rmdir(directory));if(!failures)puts("resident text imports preserve staged roles, atomic publication/load counts, owned raw prefix and failure budget drain");return failures?1:0;}
