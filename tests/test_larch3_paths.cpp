#include "larch3_science_fixture.hpp"
#include <ogi_phylo/save_native.hpp>
#include <stdio.h>
#include <sys/stat.h>
#include <unistd.h>

using namespace ogi_phylo;
namespace {
int failures{};
void check(bool okay,int line){if(!okay){fprintf(stderr,"path command assertion failed at %d\n",line);++failures;}}
#define CHECK(value) check(bool(value),__LINE__)
#define REQUIRE(value) do{if(!(value)){check(false,__LINE__);return;}}while(false)
byte_view text(const char* value){return {reinterpret_cast<const uint8_t*>(value),strlen(value)};}
struct charge {uint64_t current{},peak{},allocations{},copies{},scratch{},scratch_peak{};};
charge observe(const memory_budget& m){return {m.current(),m.peak(),m.allocation_count(),m.tracked_copy_bytes(),m.scratch_current(),m.scratch_peak()};}
bool same(charge a,charge b){return a.current==b.current&&a.peak==b.peak&&a.allocations==b.allocations&&a.copies==b.copies&&a.scratch==b.scratch&&a.scratch_peak==b.scratch_peak;}
bool exists(const char* path){struct stat st{};return lstat(path,&st)==0;}
bool execute(larch3::command_frontend& frontend,larch3::workspace& w,const char* source,uint32_t workers,uint64_t commands,error& err,FILE* output=nullptr){
  larch3::dispatch_result result{};return frontend.begin(text(source),err)&&frontend.refine(workers,err)==larch3::parse_status::ready&&
    frontend.dispatch(w,output,result,err)&&result.committed_commands==commands;
}
bool quote(const char* path,char* output,size_t capacity){
  size_t at{};if(capacity<3)return false;output[at++]='"';for(size_t i=0;path[i];++i){const auto c=path[i];const bool escaped=c=='\\'||c=='"'||c=='\n'||c=='\t';
    if(at+size_t(escaped?2:1)+2>capacity)return false;if(escaped){output[at++]='\\';output[at++]=c=='\n'?'n':c=='\t'?'t':c;}else output[at++]=c;}
  output[at++]='"';output[at]=0;return true;
}
void invalid(larch3::command_frontend& frontend,larch3::workspace& w,memory_budget& memory,uint32_t workers,const char* source,
             size_t offset=__SIZE_MAX__,const char* message=nullptr){
  const auto before=observe(memory);const auto count=w.object_count(),loads=w.load_count();error err{};larch3::dispatch_result result{};
  REQUIRE(frontend.begin(text(source),err));CHECK(frontend.refine(workers,err)==larch3::parse_status::invalid&&err.code==errc::malformed);
  if(offset!=__SIZE_MAX__)CHECK(err.offset==offset);if(message)CHECK(strstr(err.message,message));
  CHECK(!frontend.dispatch(w,nullptr,result,err)&&!result.committed_commands&&same(before,observe(memory))&&w.object_count()==count&&w.load_count()==loads);
}
// Independent projected-wire comparison: primary names/reference/genomes and
// ordered geometry/weights/mutations survive, not labels/aliases/provenance.
bool projection(const graph& a,const graph& b){
  if(a.nodes.size()!=b.nodes.size()||a.edges.size()!=b.edges.size()||a.mutations.size()!=b.mutations.size()||a.alleles.size()!=b.alleles.size()||a.root!=b.root||
      !larch3_test::same_text(a,a.reference_sequence,b,b.reference_sequence)||!larch3_test::same_text(a,a.reference_id,b,b.reference_id))return false;
  for(uint64_t n=0;n<a.nodes.size();++n){const auto& x=a.nodes[n];const auto& y=b.nodes[n];text_ref sample{};
    if(x.kind==node_kind::leaf)sample=x.compat_sample_present?x.compat_sample:x.sample_count?a.samples[x.samples_begin]:text_ref{};
    if(x.kind!=y.kind||y.source_id!=int64_t(n)||y.sample_count!=uint64_t(x.kind==node_kind::leaf)||
      !larch3_test::same_text(a,sample,b,y.compat_sample)||!larch3_test::same_genome(a,n,b,n))return false;}
  for(uint64_t e=0;e<a.edges.size();++e){const auto& x=a.edges[e];const auto& y=b.edges[e];
    if(x.parent!=y.parent||x.child!=y.child||x.clade!=y.clade||x.mutation_count!=y.mutation_count||larch3_test::float_bits(x.weight)!=larch3_test::float_bits(y.weight))return false;
    for(uint64_t j=0;j<x.mutation_count;++j){const auto& m=a.mutations[x.mutation_begin+j];const auto& n=b.mutations[y.mutation_begin+j];
      if(m.position!=n.position||m.parent!=n.parent||m.allele_count!=n.allele_count||!larch3_test::same_text(a,m.chromosome,b,n.chromosome))return false;
      for(uint64_t k=0;k<m.allele_count;++k)if(a.alleles[m.alleles_begin+k]!=b.alleles[n.alleles_begin+k])return false;}}
  return true;
}

void parsing(uint32_t workers){
  memory_budget memory{uint64_t{64}<<20},arena{uint64_t{16}<<20};error err{};
  {larch3::workspace w{memory};larch3::command_frontend frontend{arena};
    const char* ready[]{R"(const a="1";)",R"(const p="x"; const alias=p; const second=alias; const n=2+3*4; const numeric=n; load(out,second);)",
      R"(const p="-"; const alias=p;)",R"(const p="a\"b\\c\nd\te"; load(absent,p); save(unknown,p);)",
      R"(const n=3; const alias=n; sample(out,unknown,alias,12);)",R"(const p="missing"; quit; load(unknown,p);)"};
    for(const auto* source:ready){const auto before=observe(memory);REQUIRE(frontend.begin(text(source),err));
      CHECK(frontend.refine(workers,err)==larch3::parse_status::ready&&same(before,observe(memory))&&!w.object_count());}
    auto* output=tmpfile();REQUIRE(output);REQUIRE(execute(frontend,w,R"(const p="x"; const a=p; const n=1; const b=n;)",workers,0,err,output));CHECK(ftell(output)==0);CHECK(!fclose(output));
    struct bad {const char* source;const char* at;const char* message;};
    const bad cases[]{
      {R"(const p="x"; sample(out,dag,p,12);)",",p,","numeric expression requires a uint64 constant"},
      {R"(const p="x"; const n=(p);)","(p)","numeric expression requires a uint64 constant"},
      {R"(const p="x"; const n=p+1;)","=p+","numeric expression requires a uint64 constant"},
      {R"(const n=1; const alias=n; load(out,alias);)",",alias)","path argument requires a path constant"},
      {R"(const n=1; save(out,n);)",",n)","path argument requires a path constant"},
      {R"(const p="-"; const alias=p; save(out,alias);)",",alias)","save requires a file path, not '-'"},
      {R"(const p="x"; const p=1;)","const p=1","duplicate constant name"},
      {R"(const p=missing;)","=missing","unknown constant name"},
      {R"(const p=p;)","=p;","unknown constant name"},
      {R"(const p=later; const later="x";)","=later","unknown constant name"},
      {R"(const p="x"; load(out,P);)",",P)","unknown constant name"}
    };
    for(const auto& p:cases){const auto* at=strstr(p.source,p.at);REQUIRE(at);const auto shift=!strncmp(p.at,"const ",6)?6:1;
      invalid(frontend,w,memory,workers,p.source,size_t(at+shift-p.source),p.message);}
    const char* malformed[]{R"(const p="x"+"y";)",R"(const p="x" 1;)",R"(const p="x"; load(out,(p));)",R"(const p="x"; save(out,p+0);)",
      R"(const p="x"; const a=p("y");)",R"(const p="x"; const a=-p;)",R"(const p="x"; const a=p; a="y";)"};
    for(const auto* source:malformed)invalid(frontend,w,memory,workers,source);
    const bad literals[]{
      {R"(help; const unused="";)","\"\"","path must not be empty"},
      {R"(const unused="a\q";)","\"a","path escape must be backslash"},
      {R"(quit; const unused="a\0";)","\"a","path escape must be backslash"}
    };
    for(const auto& p:literals){const auto* at=strstr(p.source,p.at);REQUIRE(at);invalid(frontend,w,memory,workers,p.source,size_t(at-p.source),p.message);}
    constexpr char nul[]="const unused=\"a\0b\";";const auto before=observe(memory);REQUIRE(frontend.begin({reinterpret_cast<const uint8_t*>(nul),sizeof(nul)-1},err));
    CHECK(frontend.refine(workers,err)==larch3::parse_status::invalid&&same(before,observe(memory))&&!w.object_count());
    // Decoded4095/4096 are LANGUAGE limits, not OS PATH_MAX/name limits. No
    // dispatch is attempted; escaped newlines also pin decoded rather than raw size.
    char script[17000]{};constexpr unsigned lengths[]{4095,4096};for(unsigned escaped=0;escaped<2;++escaped)for(unsigned length:lengths){
      size_t used=size_t(snprintf(script,sizeof(script),"const large=\""));const auto quote_at=used-1;
      for(unsigned i=0;i<length;++i){script[used++]=escaped?'\\':'a';if(escaped)script[used++]='n';}
      constexpr char tail[]="\"; const alias=large; load(unknown,alias);";memcpy(script+used,tail,sizeof(tail));
      if(length==4095){REQUIRE(frontend.begin(text(script),err));CHECK(frontend.refine(workers,err)==larch3::parse_status::ready&&same(before,observe(memory)));}
      else invalid(frontend,w,memory,workers,script,quote_at,"path exceeds 4095 bytes");}
    char first[64]{},second[64]{};memset(first,'a',63);memcpy(second,first,sizeof(first));second[62]='b';
    snprintf(script,sizeof(script),"const %s=\"x\"; const %s=1; load(out,%s); sample(tree,dag,%s,12);",first,second,first,second);
    REQUIRE(frontend.begin(text(script),err));CHECK(frontend.refine(workers,err)==larch3::parse_status::ready);
    CHECK(!memory.current()&&!w.object_count());
  }CHECK(!memory.current()&&!arena.current());
}

size_t mixed_prefix(char* source,size_t capacity,const char* quoted){
  size_t used=size_t(snprintf(source,capacity,"const first=%s;\n",quoted));
  for(unsigned i=1;i<=20;++i)used+=size_t(snprintf(source+used,capacity-used,"const n%02u=%u;\n",i,i));
  used+=size_t(snprintf(source+used,capacity-used,"const newest=first;\n"));return used;
}
void bounded_and_real(const char* path,const char* directory,storage_backend backing,uint32_t workers,unsigned ordinal){
  memory_budget memory{uint64_t{64}<<20},reference_memory{uint64_t{64}<<20},arena{uint64_t{16}<<20};auto o=larch3_test::options(backing,workers);error err{};
  char quoted[2048]{},target[1024]{},quoted_target[2048]{};REQUIRE(quote(path,quoted,sizeof(quoted)));
  snprintf(target,sizeof(target),"%s/saved-%u \"q\"\\\t\n.pb",directory,ordinal);REQUIRE(quote(target,quoted_target,sizeof(quoted_target)));
  {larch3::workspace w{memory,o},reference{reference_memory,o};larch3::command_frontend frontend{arena};larch3::object_handle expected{};
    REQUIRE(reference.load("expected",path,expected,err));const auto* original=reference.graph_view(expected,err);REQUIRE(original);
    char script[8192]{};auto used=mixed_prefix(script,sizeof(script),quoted);
    snprintf(script+used,sizeof(script)-used,"help; load(oldest,first); load(aliased,newest);\n");
    // oldest after HELP reaches ownsyntax+prefix+22constant=24. Newest finds
    // its alias immediately but must separately read the OLD literal origin.
    const auto before=observe(memory);REQUIRE(frontend.begin(text(script),err));CHECK(frontend.refine(workers,err)==larch3::parse_status::ready&&same(before,observe(memory)));
    larch3::dispatch_result result{};REQUIRE(frontend.dispatch(w,nullptr,result,err));CHECK(result.committed_commands==3&&w.load_count()==2);
    larch3::object_handle oldest{},aliased{};REQUIRE(w.lookup("oldest",oldest,err)&&w.lookup("aliased",aliased,err));
    CHECK(larch3_test::same_graph(*original,*w.graph_view(oldest,err))&&larch3_test::same_graph(*original,*w.graph_view(aliased,err)));
    w.clear();used=mixed_prefix(script,sizeof(script),quoted);snprintf(script+used,sizeof(script)-used,"const extra=1;");
    invalid(frontend,w,memory,workers,script,size_t(strstr(script,"extra")-script),"exceeds 22 constant declarations");
    // A real alias LOAD -> independent sample -> alias SAVE proves original
    // anchors/escapes without filesystem limits masquerading as language limits.
    snprintf(script,sizeof(script),"const origin=%s; const data=origin; const input=data; const output=%s; const sink=output; const seed=2000-21; load(data,input); sample(tree,data,seed,12); save(tree,sink);",quoted,quoted_target);
    REQUIRE(execute(frontend,w,script,workers,3,err));larch3::object_handle data{},tree{},reloaded{};
    REQUIRE(w.lookup("data",data,err)&&w.lookup("tree",tree,err)&&reference.load("saved",target,reloaded,err));
    CHECK(larch3_test::same_graph(*original,*w.graph_view(data,err))&&larch3_test::independent_sample(*original,*w.graph_view(tree,err),1979,12)&&
      projection(*w.graph_view(tree,err),*reference.graph_view(reloaded,err)));
    const auto old_data=data,old_tree=tree;REQUIRE(w.drop_graph(data,err));CHECK(!w.graph_view(old_data,err)&&larch3_test::independent_sample(*original,*w.graph_view(tree,err),1979,12));
    REQUIRE(w.sample("data",tree,1979,14,data,err)&&w.drop_graph(tree,err)&&w.sample("tree",data,1979,12,tree,err));
    auto* output=tmpfile();REQUIRE(output);const auto replay=observe(memory);REQUIRE(frontend.dispatch(w,output,result,err));
    CHECK(result.committed_commands==3&&ftell(output)==0&&same(replay,observe(memory))&&!w.graph_view(old_tree,err)&&w.graph_view(data,err)&&w.graph_view(tree,err));CHECK(!fclose(output));
    REQUIRE(w.drop_graph(data,err)&&w.drop_graph(tree,err)&&!unlink(target));const auto rules=frontend.metrics().rule_runs;
    REQUIRE(frontend.begin(text(script),err));CHECK(frontend.refine(workers,err)==larch3::parse_status::ready&&frontend.metrics().rule_runs==rules);
    REQUIRE(frontend.dispatch(w,nullptr,result,err)&&w.lookup("data",data,err)&&w.lookup("tree",tree,err));CHECK(result.committed_commands==3&&exists(target)&&
      larch3_test::same_graph(*original,*w.graph_view(data,err))&&larch3_test::independent_sample(*original,*w.graph_view(tree,err),1979,12));
    CHECK(data.generation>old_data.generation||data.slot!=old_data.slot);w.clear();reference.clear();
  }CHECK(!memory.current()&&!reference_memory.current()&&!arena.current());CHECK(!unlink(target));
}

void ownership_and_failures(const char* path,const char* directory,storage_backend backing,uint32_t workers,unsigned ordinal){
  memory_budget memory{uint64_t{64}<<20},reference_memory{uint64_t{64}<<20},arena{uint64_t{16}<<20},fresh_arena{uint64_t{16}<<20};auto o=larch3_test::options(backing,workers);error err{};
  char quoted[2048]{},missing[1024]{},quoted_missing[2048]{},target[1024]{},quoted_target[2048]{};REQUIRE(quote(path,quoted,sizeof(quoted)));
  snprintf(missing,sizeof(missing),"%s/missing-%u.pb",directory,ordinal);REQUIRE(quote(missing,quoted_missing,sizeof(quoted_missing)));
  snprintf(target,sizeof(target),"%s/output-%u.pb",directory,ordinal);REQUIRE(quote(target,quoted_target,sizeof(quoted_target)));
  {larch3::workspace w{memory,o},reference{reference_memory,o};larch3::command_frontend frontend{arena},fresh{fresh_arena};larch3::dispatch_result result{};
    larch3::object_handle expected{},known{};REQUIRE(reference.load("expected",path,expected,err)&&w.load("known",path,known,err));const auto* original=reference.graph_view(expected,err);REQUIRE(original);
    char prefix[4096]{},full[8192]{},suffix[4096]{};snprintf(prefix,sizeof(prefix),"const n=1; const data=%.*s",int(strlen(quoted)-1),quoted);
    snprintf(suffix,sizeof(suffix),"\"; const input=data; load(loaded,input);");snprintf(full,sizeof(full),"%s%s",prefix,suffix);
    const auto before=observe(memory);REQUIRE(frontend.begin(text(prefix),err));CHECK(frontend.refine(workers,err)==larch3::parse_status::need_input);
    const auto pending=frontend.metrics();REQUIRE(frontend.append(text(suffix),err));CHECK(frontend.refine(workers,err)==larch3::parse_status::ready&&
      frontend.metrics().reused_regions>pending.reused_regions&&frontend.metrics().invalidated_regions>pending.invalidated_regions&&same(before,observe(memory)));
    REQUIRE(fresh.begin(text(full),err));CHECK(fresh.refine(1,err)==larch3::parse_status::ready);REQUIRE(frontend.dispatch(w,nullptr,result,err));larch3::object_handle loaded{};
    REQUIRE(w.lookup("loaded",loaded,err));CHECK(result.committed_commands==1&&larch3_test::same_graph(*original,*w.graph_view(loaded,err)));REQUIRE(w.drop_graph(loaded,err));
    // begin copies path-origin bytes, including an escaped quote/backslash.
    REQUIRE(frontend.begin(text(full),err));memset(full,'?',strlen(full));CHECK(frontend.refine(workers,err)==larch3::parse_status::ready);
    REQUIRE(frontend.dispatch(w,nullptr,result,err)&&w.lookup("loaded",loaded,err));CHECK(larch3_test::same_graph(*original,*w.graph_view(loaded,err)));REQUIRE(w.drop_graph(loaded,err));
    const auto changed=frontend.metrics();snprintf(full,sizeof(full),"const data=%s; const input=data; load(loaded,input);",quoted_missing);
    REQUIRE(frontend.begin(text(full),err));CHECK(frontend.refine(workers,err)==larch3::parse_status::ready&&frontend.metrics().invalidated_regions>changed.invalidated_regions);
    REQUIRE(fresh.begin(text(full),err));CHECK(fresh.refine(1,err)==larch3::parse_status::ready&&!frontend.dispatch(w,nullptr,result,err)&&!result.committed_commands&&!w.lookup("loaded",loaded,err));
    // A failed consumed submission never retries even after its missing file
    // becomes valid. Creation here is an explicit test control, not dispatch.
    memory_budget writer{uint64_t{128}<<10};REQUIRE(save_native(*original,missing,writer,err));const auto replay=observe(memory);
    CHECK(!frontend.dispatch(w,nullptr,result,err)&&!result.committed_commands&&same(replay,observe(memory))&&!w.lookup("loaded",loaded,err));CHECK(!unlink(missing));
    snprintf(full,sizeof(full),"const dash=\"-\"; const input=dash; load(no,input);");
    REQUIRE(frontend.begin(text(full),err));CHECK(frontend.refine(workers,err)==larch3::parse_status::ready&&!frontend.dispatch(w,nullptr,result,err)&&!result.committed_commands&&!w.lookup("no",loaded,err));
    // Output failure follows the committed LOAD, not declarations; subsequent
    // DROP is untouched. Reusing the graph name cannot reactivate that source.
    snprintf(full,sizeof(full),"const data=%s; const input=data; load(written,input); drop(known);",quoted);
    REQUIRE(frontend.begin(text(full),err));CHECK(frontend.refine(workers,err)==larch3::parse_status::ready);auto* sink=fopen("/dev/full","w");REQUIRE(sink);CHECK(!setvbuf(sink,nullptr,_IONBF,0));
    CHECK(!frontend.dispatch(w,sink,result,err)&&result.committed_commands==1&&err.code==errc::io);fclose(sink);larch3::object_handle written{};
    REQUIRE(w.lookup("written",written,err)&&w.graph_view(known,err));CHECK(larch3_test::same_graph(*original,*w.graph_view(written,err)));
    REQUIRE(w.drop_graph(written,err)&&w.sample("written",known,1979,12,written,err));const auto load_replay=observe(memory);
    CHECK(!frontend.dispatch(w,nullptr,result,err)&&result.committed_commands==1&&err.code==errc::io&&same(load_replay,observe(memory))&&w.graph_view(written,err)&&w.graph_view(known,err));
    snprintf(full,sizeof(full),"const path=%s; const out=path; save(known,out); drop(known);",quoted_target);
    REQUIRE(frontend.begin(text(full),err));CHECK(frontend.refine(workers,err)==larch3::parse_status::ready);sink=fopen("/dev/full","w");REQUIRE(sink);CHECK(!setvbuf(sink,nullptr,_IONBF,0));
    CHECK(!frontend.dispatch(w,sink,result,err)&&result.committed_commands==1&&err.code==errc::io&&exists(target));fclose(sink);REQUIRE(!unlink(target));const auto save_replay=observe(memory);
    CHECK(!frontend.dispatch(w,nullptr,result,err)&&result.committed_commands==1&&err.code==errc::io&&!exists(target)&&same(save_replay,observe(memory))&&
      larch3_test::same_graph(*original,*w.graph_view(known,err)));w.clear();reference.clear();
  }CHECK(!memory.current()&&!reference_memory.current()&&!arena.current()&&!fresh_arena.current());
}
} // namespace

int main(){
  char directory[]="/tmp/ogi-paths-XXXXXX";if(!mkdtemp(directory)){perror("mkdtemp");return 1;}char path[1024]{};
  snprintf(path,sizeof(path),"%s/source \"q\"\\\t\n.pb",directory);
  {memory_budget memory{uint64_t{32}<<20};graph source{};error err{};if(!larch3_test::fixture(source,{.memory=&memory},err)||!save_native(source,path,memory,err)){
      fprintf(stderr,"path fixture: %s\n",err.message);rmdir(directory);return 1;}}
  constexpr uint32_t workers[]{1,4};constexpr storage_backend backings[]{storage_backend::chain,storage_backend::cdra};for(auto count:workers)parsing(count);
  unsigned ordinal{};for(auto backing:backings)for(auto count:workers){bounded_and_real(path,directory,backing,count,ordinal);ownership_and_failures(path,directory,backing,count,ordinal++);}
  CHECK(!unlink(path)&&!rmdir(directory));if(!failures)printf("path command types/aliases/24reads/escaped-files/ownership/replay tests passed\n");return failures?1:0;
}
