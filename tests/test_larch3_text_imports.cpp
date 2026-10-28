#include "fitch_fixture.hpp"
#include "larch3_science_fixture.hpp"
#include <ogi_phylo/fasta_newick.hpp>
#include <ogi_phylo/vcf.hpp>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>

using namespace ogi_phylo;
namespace {
constexpr uint64_t mib=uint64_t{1}<<20;
int failures{};
void check(bool good,int line){if(!good){fprintf(stderr,"resident text-import science assertion at %d\n",line);++failures;}}
#define CHECK(v) check(bool(v),__LINE__)
#define REQUIRE(v) do{if(!(v)){check(false,__LINE__);return;}}while(false)
constexpr const char* alignment="> plain_name \r\nt c g\r\nt t c\r\n>  two words\t\r\ncc\r\ngt tc\r\n>O'Brien\r\na c g t a c\r\n> \xce\xbb:[]() \r\ngCgT\nTc";
constexpr const char* topology="(('O''Brien':1.25,'two words':2e0)'AB':-4,('\xce\xbb:[]()':.5,'plain_name':5)'CD':3)'root label':0;\r\n";
constexpr const char* reference="> reference id \t\r\nacg\r\nt a c";
constexpr const char* calls="##fileformat=VCFv4.2\r\n#CHROM\tPOS\tID\tREF\tALT\tQUAL\tFILTER\tINFO\tFORMAT\tplain_name\ttwo words\tO'Brien\t\xce\xbb:[]()\r\nchr1\t1\t.\tA\tC,G\t.\tPASS\t.\tDP:GT:AD\t9:2/2:0,0,9\t8:0/0:8,0,0\t7:2:0,0,7\t6:1|1:0,6,0";
constexpr const char* labels[]{"","root label","AB","O'Brien","two words","CD","\xce\xbb:[]()","plain_name"};
constexpr uint64_t parents[]{0,0,1,2,2,1,5,5};
// Whole-reference literal oracles: raw import, caller Fitch, preserving-ancestor
// VCF overlay, then caller Fitch again. Equal TOTAL5 does not imply equal UA.
constexpr const char* dna[4][8]{
  {"ACGTAC","ACGTAC","ACGTAC","ACGTAC","CCGTTC","ACGTAC","GCGTTC","TCGTTC"},
  {"ACGTAC","ACGTTC","ACGTTC","ACGTAC","CCGTTC","GCGTTC","GCGTTC","TCGTTC"},
  {"ACGTAC","ACGTTC","ACGTTC","GCGTAC","ACGTTC","GCGTTC","CCGTTC","GCGTTC"},
  {"ACGTAC","GCGTTC","GCGTTC","GCGTAC","ACGTTC","GCGTTC","CCGTTC","GCGTTC"}
};
constexpr uint64_t scores[]{6,5,5,5},ua_scores[]{0,1,1,2};
byte_view text(const char* s){return {reinterpret_cast<const uint8_t*>(s),strlen(s)};}
bool equal(const graph& g,text_ref value,const char* s){if(value.size!=strlen(s)||value.offset>g.strings.size()||value.size>g.strings.size()-value.offset)return false;
  for(uint64_t i=0;i<value.size;++i)if(g.strings[value.offset+i]!=uint8_t(s[i]))return false;return true;}
bool mapping(const graph& g,uint64_t (&ids)[8]){if(!g.finalized||g.nodes.size()!=8||g.edges.size()!=7||g.root>=8)return false;
  for(auto& id:ids)id=__UINT64_MAX__;ids[0]=g.root;
  for(uint64_t n=0;n<8;++n){uint64_t count{};for(uint64_t c=n+1;c<8;++c)count+=parents[c]==n;
    if(g.nodes[ids[n]].outgoing_count!=count||g.nodes[ids[n]].kind!=(!n?node_kind::ua:count?node_kind::inner:node_kind::leaf))return false;
    uint64_t ordinal{};for(uint64_t c=n+1;c<8;++c)if(parents[c]==n){const auto& edge=g.edges[g.outgoing[g.nodes[ids[n]].outgoing_begin+ordinal]];
      if(edge.parent!=ids[n]||edge.child>=8||edge.clade!=ordinal++)return false;ids[c]=edge.child;for(uint64_t p=0;p<c;++p)if(ids[p]==ids[c])return false;}}
  return true;
}
bool content(const graph& g,unsigned stage,bool native=false){uint64_t ids[8]{};if(!mapping(g,ids)||g.format!=(native?source_format::native:source_format::fasta_newick)||
    !equal(g,g.reference_sequence,"ACGTAC")||!equal(g,g.reference_id,"reference id")||g.newick.size||g.samples.size()!=4)return false;
  uint64_t total{},ua{};for(uint64_t n=0;n<8;++n){const auto& node=g.nodes[ids[n]];const bool leaf=n==3||n==4||n==6||n==7;
    if(!equal(g,node.label,native?"":labels[n])||node.annotation_count||node.sample_count!=uint64_t(leaf)||node.compat_sample_present!=leaf)return false;
    if(leaf&&(!equal(g,node.compat_sample,labels[n])||!equal(g,g.samples[node.samples_begin],labels[n])))return false;
    for(unsigned site=0;site<6;++site)if(fitch_test::base(g,ids[n],int32_t(site+1))!=fitch_test::reference(uint8_t(dna[stage][n][site])))return false;
    if(!n)continue;const auto& edge=g.edges[g.incoming[node.incoming_begin]];uint32_t bits{};memcpy(&bits,&edge.weight,4);if(bits)return false;uint64_t at{};
    for(unsigned site=0;site<6;++site){const auto from=fitch_test::reference(uint8_t(dna[stage][parents[n]][site])),to=fitch_test::reference(uint8_t(dna[stage][n][site]));if(from==to)continue;
      if(at>=edge.mutation_count)return false;const auto& change=g.mutations[edge.mutation_begin+at++];
      if(change.position!=int32_t(site+1)||change.parent!=from||change.allele_count!=1||g.alleles[change.alleles_begin]!=to||change.chromosome.size||
          (native?change.has_reference:(!change.has_reference||change.reference!=fitch_test::reference(uint8_t("ACGTAC"[site])))))return false;}
    if(at!=edge.mutation_count)return false;total+=at;if(!parents[n])ua+=at;}
  return total==scores[stage]&&total==g.mutations.size()&&ua==ua_scores[stage];
}
bool write(const char* path,const char* value){auto* file=fopen(path,"wb");if(!file)return false;const auto size=strlen(value);const bool okay=fwrite(value,1,size,file)==size;return !fclose(file)&&okay;}
void assign(const graph& source,graph& result,memory_budget& output,memory_budget& setup,error& e){tree_fitch owner{};load_options in{.memory=&setup},out{.memory=&output};fitch_metrics metrics{};
  REQUIRE(owner.initialize(source,in,e)&&owner.reassign(result,out,{},metrics,e)&&owner.verify(result,out,{},e));}
void native(const char* saved){memory_budget source{32*mib},initial_memory{32*mib},overlay_memory{32*mib},final_memory{32*mib},setup{8*mib};error e{};
  {graph final{};{graph overlay{};{graph raw{},initial{};load_options input{.memory=&source};
        const char* originals[]{alignment,topology,reference};char* borrowed[3]{};byte_view views[3]{};
        for(unsigned i=0;i<3;++i){const auto size=strlen(originals[i]);borrowed[i]=static_cast<char*>(malloc(size));REQUIRE(borrowed[i]);memcpy(borrowed[i],originals[i],size);views[i]={reinterpret_cast<const uint8_t*>(borrowed[i]),size};}
        const bool loaded=load_fasta_newick(views[0],views[1],views[2],input,raw,e);for(unsigned i=0;i<3;++i){memset(borrowed[i],0x55,views[i].size);free(borrowed[i]);}REQUIRE(loaded);CHECK(content(raw,0));
        assign(raw,initial,initial_memory,setup,e);CHECK(content(initial,1));fitch_test::frozen frozen{initial};
        const auto size=strlen(calls);auto* vcf=static_cast<uint8_t*>(malloc(size));REQUIRE(vcf);memcpy(vcf,calls,size);load_options out{.memory=&overlay_memory};
        const bool applied=apply_vcf_snps(initial,{vcf,size},text("chr1"),out,overlay,e);memset(vcf,0x55,size);free(vcf);REQUIRE(applied);CHECK(content(overlay,2)&&frozen.unchanged(initial));
      }CHECK(!source.current()&&!initial_memory.current());assign(overlay,final,final_memory,setup,e);CHECK(content(final,3));
    }CHECK(!overlay_memory.current()&&!setup.current());memory_budget writer{8*mib};REQUIRE(save_native(final,saved,writer,e));CHECK(!writer.current());
  }CHECK(!final_memory.current());
}
bool submit(larch3::command_frontend& front,larch3::workspace& w,const char* source,unsigned workers,FILE* output,error& e,uint64_t count){larch3::dispatch_result result{};
  if(!front.begin(text(source),e)||front.refine(workers,e)!=larch3::parse_status::ready||!front.dispatch(w,output,result,e)){
    fprintf(stderr,"text import command %u/%llu %s: %s\n",unsigned(e.code),static_cast<unsigned long long>(e.offset),e.message,source);return false;}
  CHECK(result.committed_commands==count);return true;}
bool number(const char* row,const char* key,uint64_t expected){char marker[128]{};snprintf(marker,sizeof marker," %s=",key);const auto* start=strstr(row,marker);if(!start)return false;
  start+=strlen(marker);if(*start<'0'||*start>'9')return false;char* end{};const auto value=strtoull(start,&end,10);return value==expected&&(*end==' '||*end=='\n'||!*end)&&!strstr(end,marker);}
bool response(FILE* file,const char* prefix,char (&row)[16384]){if(fflush(file)||fseek(file,0,SEEK_SET))return false;const auto size=strlen(prefix);
  while(fgets(row,sizeof row,file))if(!strncmp(row,prefix,size)&&row[size]==' ')return strchr(row,'\n');return false;}
void import_report(const larch3::resident_text_import_report& report,const graph& g,uint64_t load_number,unsigned count,uint64_t limit){CHECK(report.attempted&&report.completed&&report.published&&report.load_number==load_number&&
  report.input_count==count&&report.output_limit_bytes==limit&&report.output_current_bytes==g.memory->current()&&report.output_current_bytes&&report.output_peak_bytes>=report.output_current_bytes&&report.output_scratch_peak_bytes<=report.output_peak_bytes);}
void resident(const char* const (&paths)[4],const char* saved,bool authored){const unsigned workers=authored?4:1;memory_budget main{32*mib},parse{16*mib};error e{};
  {auto options=larch3_test::options(authored?storage_backend::cdra:storage_backend::chain,workers);options.aggregate_bytes=1024*mib;larch3::workspace w{main,options};larch3::command_frontend front{parse};
    larch3::object_handle raw{},initial{},overlay{},updated{};char command[4096]{};char row[16384]{};
    if(authored){snprintf(command,sizeof command,"const F=\"%s\";const R=\"%s\";load_fasta(raw,F,\n\"%s\",R);",paths[0],paths[2],paths[1]);FILE* output=tmpfile();REQUIRE(output&&submit(front,w,command,workers,output,e,1)&&w.lookup("raw",raw,e));
      REQUIRE(response(output,"loaded_fasta raw",row));CHECK(number(row,"loads",1)&&number(row,"load_number",1)&&number(row,"input_count",3)&&number(row,"mutations",6)&&number(row,"records",4)&&number(row,"sites",6));fclose(output);
    }else{larch3::resident_text_import_report report{};REQUIRE(w.load_fasta_newick("raw",paths[0],paths[1],paths[2],raw,report,e));const auto* g=w.graph_view(raw,e);REQUIRE(g);import_report(report,*g,1,3,options.output_bytes);
      CHECK(report.fasta.records==4&&report.fasta.sites==6&&report.fasta.mutations==6&&report.inputs[0].decoded_bytes==strlen(alignment)&&report.inputs[1].decoded_bytes==strlen(topology)&&report.inputs[2].decoded_bytes==strlen(reference));}
    const auto* raw_graph=w.graph_view(raw,e);REQUIRE(raw_graph);CHECK(content(*raw_graph,0)&&raw_graph->memory!=&main&&w.load_count()==1);fitch_test::frozen raw_frozen{*raw_graph};
    if(authored){REQUIRE(submit(front,w,"fitch(initial,raw);",workers,nullptr,e,1)&&w.lookup("initial_0",initial,e));}
    else{larch3::resident_fitch_request request{raw,"initial_0"};larch3::object_handle outputs[4]{};larch3::resident_fitch_report report{};REQUIRE(w.fitch_trees(&request,1,outputs,report,e));initial=outputs[0];}
    CHECK(raw_frozen.unchanged(*raw_graph));REQUIRE(w.drop_graph(raw,e));const auto* initial_graph=w.graph_view(initial,e);REQUIRE(initial_graph);CHECK(content(*initial_graph,1));fitch_test::frozen initial_frozen{*initial_graph};const auto* stable=&initial_graph->nodes[initial_graph->root];
    if(authored){snprintf(command,sizeof command,"const V=\"%s\";const C=\"chr1\";apply_vcf(overlaid,initial_0,\nV,C);",paths[3]);FILE* output=tmpfile();REQUIRE(output&&submit(front,w,command,workers,output,e,1)&&w.lookup("overlaid",overlay,e));
      REQUIRE(response(output,"applied_vcf overlaid",row));CHECK(number(row,"loads",2)&&number(row,"load_number",2)&&number(row,"input_count",1)&&number(row,"mutations",5)&&number(row,"calls",4)&&number(row,"reference_calls",1)&&number(row,"changed_calls",4));fclose(output);
    }else{larch3::resident_text_import_report report{};REQUIRE(w.apply_vcf_snps("overlaid",initial,paths[3],text("chr1"),overlay,report,e));const auto* g=w.graph_view(overlay,e);REQUIRE(g);import_report(report,*g,2,1,options.output_bytes);
      CHECK(report.source.owner==initial.owner&&report.source.slot==initial.slot&&report.source.generation==initial.generation&&report.vcf.calls==4&&report.vcf.reference_calls==1&&report.vcf.changed_calls==4&&report.vcf.changed_leaves==4&&report.vcf.mutations==5&&report.inputs[0].decoded_bytes==strlen(calls));}
    CHECK(initial_frozen.unchanged(*initial_graph)&&&initial_graph->nodes[initial_graph->root]==stable);REQUIRE(w.drop_graph(initial,e));const auto* overlay_graph=w.graph_view(overlay,e);REQUIRE(overlay_graph);CHECK(content(*overlay_graph,2)&&w.load_count()==2&&w.object_count()==1);
    if(authored){REQUIRE(submit(front,w,"fitch(updated,overlaid);",workers,nullptr,e,1)&&w.lookup("updated_0",updated,e));}
    else{larch3::resident_fitch_request request{overlay,"updated_0"};larch3::object_handle outputs[4]{};larch3::resident_fitch_report report{};REQUIRE(w.fitch_trees(&request,1,outputs,report,e));updated=outputs[0];}
    REQUIRE(w.drop_graph(overlay,e));const auto* final=w.graph_view(updated,e);REQUIRE(final);CHECK(content(*final,3));fitch_test::frozen final_frozen{*final};
    if(authored){snprintf(command,sizeof command,"save(updated_0,\"%s\");",saved);REQUIRE(submit(front,w,command,workers,nullptr,e,1));}
    else{memory_budget writer{8*mib};native_save_metrics report{};REQUIRE(w.save_graph(updated,saved,writer,e,report));CHECK(!writer.current());}
    CHECK(final_frozen.unchanged(*final));REQUIRE(w.drop_graph(updated,e));CHECK(!w.object_count());
  }CHECK(!main.current()&&!parse.current());
}
void compare(const char* a,const char* b){memory_budget ma{32*mib},mb{32*mib},scratch{8*mib};error e{};
  {graph ga{},gb{};input_source ia,ib;load_options oa{.memory=&ma},ob{.memory=&mb};REQUIRE(ia.open(a,{},ma,e)&&ib.open(b,{},mb,e)&&load_native(ia.view(),oa,ga,e)&&finalize_graph(ga,oa,e)&&load_native(ib.view(),ob,gb,e)&&finalize_graph(gb,ob,e));
    CHECK(content(ga,3,true)&&content(gb,3,true)&&validate_semantics(ga,{.memory=&scratch},e)&&validate_semantics_dense(gb,{.memory=&scratch},e)&&larch3_test::same_graph(ga,gb));}CHECK(!ma.current()&&!mb.current()&&!scratch.current());}
}
int main(){char directory[]="/tmp/ogi-resident-text-XXXXXX";if(!mkdtemp(directory))return 1;char path[4][512]{},saved[3][512]{};const char* paths[4]{};const char* names[]{"tips \xce\xbb.fa","tree \xce\xb1.nwk","reference O'Brien.fa","calls \xce\xb2.vcf"};const char* values[]{alignment,topology,reference,calls};
  for(unsigned i=0;i<4;++i){snprintf(path[i],sizeof path[i],"%s/%s",directory,names[i]);paths[i]=path[i];if(!write(path[i],values[i]))return 1;}
  for(unsigned i=0;i<3;++i)snprintf(saved[i],sizeof saved[i],"%s/output-%u.pb",directory,i);
  native(saved[0]);resident(paths,saved[1],false);resident(paths,saved[2],true);compare(saved[0],saved[1]);compare(saved[0],saved[2]);
  for(const auto* p:paths)CHECK(!unlink(p));for(const auto& p:saved)CHECK(!unlink(p));CHECK(!rmdir(directory));
  if(!failures)puts("resident/authored owned text imports, explicit Fitch and native-equivalent genotype/payload stages pass");return failures?1:0;
}
