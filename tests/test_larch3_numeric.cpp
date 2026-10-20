#include "larch3_science_fixture.hpp"
#include <ogi_phylo/save_native.hpp>
#include <stdio.h>
#include <unistd.h>

using namespace ogi_phylo;
namespace {
int failures{};
void check(bool value,int line){if(!value){fprintf(stderr,"numeric command assertion failed at %d\n",line);++failures;}}
#define CHECK(value) check(bool(value),__LINE__)
#define REQUIRE(value) do{if(!(value)){check(false,__LINE__);return;}}while(false)
byte_view text(const char* value){return {reinterpret_cast<const uint8_t*>(value),strlen(value)};}
struct charge {uint64_t current{},peak{},allocations{},copies{},scratch{},scratch_peak{};};
charge observe(const memory_budget& m){return {m.current(),m.peak(),m.allocation_count(),m.tracked_copy_bytes(),m.scratch_current(),m.scratch_peak()};}
bool same(charge a,charge b){return a.current==b.current&&a.peak==b.peak&&a.allocations==b.allocations&&a.copies==b.copies&&a.scratch==b.scratch&&a.scratch_peak==b.scratch_peak;}
bool execute(larch3::command_frontend& frontend,larch3::workspace& w,const char* source,uint32_t workers,uint64_t commands,error& err,FILE* output=nullptr){
  larch3::dispatch_result result{};return frontend.begin(text(source),err)&&frontend.refine(workers,err)==larch3::parse_status::ready&&
    frontend.dispatch(w,output,result,err)&&result.committed_commands==commands;
}
bool number(FILE* stream,const char* key,uint64_t expected){
  char bytes[16384]{},field[80]{};if(fflush(stream)||fseek(stream,0,SEEK_SET))return false;
  snprintf(field,sizeof(field)," %s=",key);
  while(fgets(bytes,sizeof(bytes),stream)){const auto* at=strstr(bytes,field);unsigned long long value{};
    if(at)return sscanf(at+strlen(field),"%llu",&value)==1&&uint64_t(value)==expected;}
  return false;
}
void invalid(larch3::command_frontend& frontend,larch3::workspace& empty,memory_budget& main,uint32_t workers,
             const char* source,const char* message=nullptr,size_t offset=__SIZE_MAX__){
  const auto before=observe(main);error err{};larch3::dispatch_result result{};
  REQUIRE(frontend.begin(text(source),err));CHECK(frontend.refine(workers,err)==larch3::parse_status::invalid&&err.code==errc::malformed);
  if(message)CHECK(strstr(err.message,message));if(offset!=__SIZE_MAX__)CHECK(err.offset==offset);
  CHECK(!frontend.dispatch(empty,nullptr,result,err)&&result.committed_commands==0&&empty.object_count()==0&&empty.load_count()==0&&same(before,observe(main)));
}
void plus_zeros(char* destination,size_t capacity,uint64_t value,unsigned zeros,bool newlines=false){
  const auto first=snprintf(destination,capacity,"%llu",(unsigned long long)value);CHECK(first>0&&size_t(first)<capacity);size_t at=first>0?size_t(first):0;
  for(unsigned i=0;i<zeros;++i){const char* next=newlines?"\n+\n0":"+0";const auto count=strlen(next);CHECK(at+count<capacity);if(at+count>=capacity)return;
    memcpy(destination+at,next,count+1);at+=count;}
}
void parsing(uint32_t workers){
  memory_budget main{uint64_t{64}<<20},arena{uint64_t{16}<<20};error err{};
  {larch3::workspace empty{main};larch3::command_frontend frontend{arena};
    struct problem {const char* expression;const char* message;const char* mark;};
    const problem bad[]{
      {"18446744073709551615+1-1","addition overflow","+"},
      {"(18446744073709551615+1)*0","addition overflow","+"},
      {"0*(18446744073709551615+1)","addition overflow","+"},
      {"1-2+1","subtraction underflow","-"},
      {"0-1","subtraction underflow","-"},
      {"18446744073709551615*2","multiplication overflow","*"},
      {"18446744073709551616*0","integer must be unsigned decimal","18446744073709551616"},
      {"(\n1\n-\n2\n)","subtraction underflow","-"}
    };
    for(const auto& p:bad){char script[512]{};snprintf(script,sizeof(script),"sample(out,dag,%s,12);\n",p.expression);
      const auto* begin=strstr(script,p.expression);REQUIRE(begin);const auto* mark=strstr(begin,p.mark);REQUIRE(mark);
      invalid(frontend,empty,main,workers,script,p.message,size_t(mark-script));}
    const char* syntax[]{
      "sample(out,dag,-1,12);", "sample(out,dag,+1,12);", "sample(out,dag,1+-2,12);", "sample(out,dag,1--2,12);",
      "sample(out,dag,1**2,12);", "sample(out,dag,1/2,12);", "sample(out,dag,1<<2,12);", "sample(out,dag,name,12);",
      "sample(out,dag,f(1),12);", "sample(out,dag,(1,2),12);", "sample(out,dag,(1;2),12);", "sample(out,dag,1 2,12);",
      "sample(out,dag,(),12);", "sample(out,dag,1+,12);", "sample(out,dag,1,);", "sample(out,dag,1,12,13);",
      "sample(1+2,dag,1,12);", "stats((dag));", "load(out,(\"x\"));", "fitch(out,a+b);", "merge(out,(a));",
      "spr(out,1,12,1,a,2+3);", "fitch(out,a,b,c,d,e);", "merge(out,a,b,c,d,e);", "begin(run,tree,1,2,3,1,1,1,2718,0);"
    };
    for(const auto* source:syntax)invalid(frontend,empty,main,workers,source);
    // Syntax of EVERY argument precedes numeric folding: a later malformed
    // argument wins over an earlier arithmetically overflowing expression.
    {constexpr char source[]="sample(out,dag,18446744073709551615+1,1+);";
      REQUIRE(frontend.begin(text(source),err));CHECK(frontend.refine(workers,err)==larch3::parse_status::invalid&&
        strstr(err.message,"expected unsigned integer")&&!strstr(err.message,"overflow"));}
    struct domain {const char* source;const char* message;const char* argument;};
    const domain domains[]{
      {"sample_batch(out,dag,0,0,(2-2));","COUNT must be 1..4","(2-2)"},
      {"sample_batch(out,dag,0,18446744073709551615-0,(1+1));","START + COUNT","(1+1)"},
      {"spr(out,0,(18446744073709551615-0),1,a,b);","START + source count","(18446744073709551615-0)"},
      {"spr(out,0,12,(4+5),a);","TRIALS must be 1..8","(4+5)"},
      {"begin(run,tree,1,2,3,1,(1+4),1,2718);","WAVES must be 1..4","(1+4)"},
      {"begin(run,tree,1,2,3,1,1,(4*3),2718);","TRIALS must be 1..8","(4*3)"},
      {"clades(tree,0,(3-2),8,32,4);","MIN_LEAVES","(3-2)"},
      {"clades(tree,0,7,(2*3),32,4);","MAX_LEAVES","(2*3)"},
      {"clades(tree,0,2,8,(2-2),4);","SCAN must be positive","(2-2)"},
      {"clades(tree,0,2,8,32,(9*8));","LIMIT must be 1..64","(9*8)"}
    };
    for(const auto& p:domains){const auto* at=strstr(p.source,p.argument);REQUIRE(at);invalid(frontend,empty,main,workers,p.source,p.message,size_t(at-p.source));}
    char expression[256]{},script[1024]{};plus_zeros(expression,sizeof(expression),1,15);
    snprintf(script,sizeof(script),"sample(out,dag,%s,12);",expression);REQUIRE(frontend.begin(text(script),err));CHECK(frontend.refine(workers,err)==larch3::parse_status::ready);
    // Binary/grouped expression lengths are odd:31 is the highest legal
    // length under nominal32;33 is the next STRUCTURALLY VALID expression.
    plus_zeros(expression,sizeof(expression),1,16);snprintf(script,sizeof(script),"sample(out,dag,%s,12);",expression);
    invalid(frontend,empty,main,workers,script,"exceeds 32 tokens",size_t(strstr(script,expression)-script)+32);
    constexpr char depth8[]="((((((((1))))))))",depth9[]="(((((((((1)))))))))";
    snprintf(script,sizeof(script),"sample(out,dag,%s,12);",depth8);REQUIRE(frontend.begin(text(script),err));CHECK(frontend.refine(workers,err)==larch3::parse_status::ready);
    snprintf(script,sizeof(script),"sample(out,dag,%s,12);",depth9);invalid(frontend,empty,main,workers,script,"parenthesis depth 8",size_t(strstr(script,depth9)-script)+8);
    const char* old_names[]{"help; objects();", "fitch(out,a);", "fitch(out,a,b,c,d);", "merge(out,a);", "merge(out,a,b,c,d);", "spr(out,2700+3*6,3*4,2-1,a,b,c,d);"};
    for(const auto* source:old_names){REQUIRE(frontend.begin(text(source),err));CHECK(frontend.refine(workers,err)==larch3::parse_status::ready);}
    CHECK(!empty.load_count()&&!empty.object_count()&&!main.current());
  }CHECK(!main.current()&&!arena.current());
}

void values(const char* path,storage_backend backing,uint32_t workers){
  memory_budget main{uint64_t{64}<<20},reference_memory{uint64_t{64}<<20},arena{uint64_t{16}<<20};auto o=larch3_test::options(backing,workers);error err{};
  {larch3::workspace w{main,o},reference{reference_memory,o};larch3::object_handle dag{},original{};larch3::command_frontend frontend{arena};
    REQUIRE(w.load("dag",path,dag,err)&&reference.load("dag",path,original,err));const auto* source=reference.graph_view(original,err);REQUIRE(source);
    struct value {const char* expression;uint64_t expected;};
    const value cases[]{
      {"2+3*4",14},{"(2+3)*4",20},{"20-3-2",15},{"20-(3-2)",19},{"0001979+0",1979},{"2000\n-\n21",1979},
      {"0*18446744073709551615",0},{"18446744073709551615-18446744073709551615",0},{"18446744073709551615*1",__UINT64_MAX__},
      {"(18446744073709551615-1)+1",__UINT64_MAX__},{"0-0-0",0},{"((((((((1))))))))",1}
    };
    for(const auto& p:cases)for(unsigned position=0;position<2;++position){char script[1024]{};
      if(position)snprintf(script,sizeof(script),"sample(out,dag,1979,%s);",p.expression);else snprintf(script,sizeof(script),"sample(out,dag,%s,12);",p.expression);
      auto* output=tmpfile();REQUIRE(output);REQUIRE(execute(frontend,w,script,workers,1,err,output));
      const auto seed=position?1979:p.expected,id=position?p.expected:12;CHECK(number(output,"seed",seed)&&number(output,"id",id));CHECK(!fclose(output));
      larch3::object_handle result{};REQUIRE(w.lookup("out",result,err)&&w.graph_view(result,err));
      CHECK(larch3_test::independent_sample(*source,*w.graph_view(result,err),seed,id)&&larch3_test::same_graph(*source,*w.graph_view(dag,err)));
      REQUIRE(w.drop_graph(result,err));CHECK(!w.graph_view(result,err)&&w.load_count()==1&&w.object_count()==1);
    }
    char expression[256]{},script[1024]{};plus_zeros(expression,sizeof(expression),1,15,true);snprintf(script,sizeof(script),"sample(out,dag,%s,3*4);",expression);
    REQUIRE(execute(frontend,w,script,workers,1,err));larch3::object_handle out{};REQUIRE(w.lookup("out",out,err));
    CHECK(larch3_test::independent_sample(*source,*w.graph_view(out,err),1,12));w.clear();reference.clear();
  }CHECK(!main.current()&&!reference_memory.current()&&!arena.current());
}

void all_positions(const char* path,storage_backend backing,uint32_t workers){
  memory_budget main{uint64_t{64}<<20},literal_memory{uint64_t{64}<<20},arena{uint64_t{16}<<20};auto o=larch3_test::options(backing,workers);error err{};
  {larch3::workspace w{main,o},literal{literal_memory,o};larch3::command_frontend frontend{arena};larch3::object_handle dag{},control_dag{};
    REQUIRE(w.load("dag",path,dag,err)&&literal.load("dag",path,control_dag,err));auto* output=tmpfile();REQUIRE(output);
    REQUIRE(execute(frontend,w,"sample_batch(batch,dag,2000-21,3*4,2+2);",workers,1,err,output));CHECK(number(output,"seed",1979)&&number(output,"start",12)&&number(output,"count",4));CHECK(!fclose(output));
    larch3::object_handle a[4]{},b[4]{};larch3::resident_sample_report sampled{};REQUIRE(literal.sample_trees("batch",control_dag,1979,12,4,b,sampled,err));
    for(unsigned i=0;i<4;++i){char name[16]{};snprintf(name,sizeof(name),"batch_%u",i);REQUIRE(w.lookup(name,a[i],err));CHECK(larch3_test::same_graph(*w.graph_view(a[i],err),*literal.graph_view(b[i],err)));}
    output=tmpfile();REQUIRE(output);REQUIRE(execute(frontend,w,"spr(next,2700+3*6,(3*4),5-4,batch_0,batch_1,batch_2,batch_3);",workers,1,err,output));
    larch3::object_handle assigned[4]{};larch3::resident_spr_report searched{};REQUIRE(literal.spr_trees("next",b,4,2718,12,1,assigned,searched,err));
    CHECK(number(output,"seed",2718)&&number(output,"start",12)&&number(output,"trials",1)&&
      number(output,"initial_rng_state",searched.jobs[0].initial_rng_state)&&number(output,"final_rng_state",searched.jobs[0].final_rng_state));CHECK(!fclose(output));
    for(unsigned i=0;i<4;++i){char name[16]{};snprintf(name,sizeof(name),"next_%u",i);larch3::object_handle handle{};REQUIRE(w.lookup(name,handle,err));
      CHECK(larch3_test::same_graph(*w.graph_view(handle,err),*literal.graph_view(assigned[i],err)));REQUIRE(w.drop_graph(handle,err)&&literal.drop_graph(assigned[i],err));}
    for(unsigned i=1;i<4;++i)REQUIRE(w.drop_graph(a[i],err)&&literal.drop_graph(b[i],err));
    output=tmpfile();REQUIRE(output);REQUIRE(execute(frontend,w,"clades(batch_0,1-1,1+1,2*4,2*16,2+2);",workers,1,err,output));
    larch3::clade_row rows[4]{};larch3::clade_page page{};REQUIRE(literal.inventory(b[0],{.cursor=0,.min_leaves=2,.max_leaves=8,.scan_nodes=32,.limit=4},rows,4,page,err));
    CHECK(number(output,"cursor",0)&&number(output,"min_leaves",2)&&number(output,"max_leaves",8)&&number(output,"scan",32)&&number(output,"limit",4)&&
      number(output,"examined",page.examined)&&number(output,"rows",page.row_count)&&number(output,"next_cursor",page.next_cursor));CHECK(!fclose(output));
    // Each of the seven arguments independently reaches31 meaningful tokens;
    // embedded newlines make raw-token indices larger still. No old global
    // 24-token command array/cap can implement this valid nine-argument begin.
    char expressions[7][256]{};constexpr uint64_t expected[]{1,2,3,1,1,1,2718};for(unsigned i=0;i<7;++i)plus_zeros(expressions[i],sizeof(expressions[i]),expected[i],15,true);
    char script[4096]{};snprintf(script,sizeof(script),"begin(run,batch_0,%s,%s,%s,%s,%s,%s,%s);",expressions[0],expressions[1],expressions[2],expressions[3],expressions[4],expressions[5],expressions[6]);
    REQUIRE(execute(frontend,w,script,workers,1,err));larch3::run_handle run{},control{};REQUIRE(w.lookup_run("run",run,err)&&literal.begin_run("run",b[0],larch3_test::roots,4,1,1,2718,control,err));
    larch3::run_stats stats{};REQUIRE(w.inspect(run,stats,err));CHECK(stats.phase==larch3::run_phase::ready&&stats.planned_waves==1&&stats.planned_trials==4);
    REQUIRE(w.advance(run,err)&&literal.advance(control,err));const auto* actual=w.search_view(run,err);const auto* direct=literal.search_view(control,err);REQUIRE(actual&&direct);
    CHECK(larch3_test::same_session(*actual,*direct));for(unsigned i=0;i<4;++i){REQUIRE(actual->projection(i)&&actual->output(i)&&direct->output(i));
      CHECK(larch3_test::same_graph(*actual->output(i),*direct->output(i))&&larch3_test::exact_assignment(*actual->projection(i),*actual->output(i)));}
    REQUIRE(w.retire_run(run,err)&&literal.retire_run(control,err));CHECK(w.graph_view(a[0],err)&&literal.graph_view(b[0],err));w.clear();literal.clear();
  }CHECK(!main.current()&&!literal_memory.current()&&!arena.current());
}

void reuse_and_effects(const char* path,storage_backend backing,uint32_t workers){
  memory_budget main{uint64_t{64}<<20},arena{uint64_t{16}<<20},fresh_arena{uint64_t{16}<<20};auto o=larch3_test::options(backing,workers);error err{};
  {larch3::workspace w{main,o};larch3::object_handle dag{};REQUIRE(w.load("dag",path,dag,err));larch3::command_frontend frontend{arena};larch3::dispatch_result result{};
    const auto initial=observe(main);REQUIRE(frontend.begin(text("help; sample(one,dag,2000-\n"),err));CHECK(frontend.refine(workers,err)==larch3::parse_status::need_input);
    CHECK(!frontend.dispatch(w,nullptr,result,err)&&result.committed_commands==0&&same(initial,observe(main))&&w.object_count()==1);
    const auto before_append=frontend.metrics();REQUIRE(frontend.append(text("21,3*4);\n"),err));CHECK(frontend.refine(workers,err)==larch3::parse_status::ready);
    const auto completed=frontend.metrics();CHECK(completed.reused_regions>before_append.reused_regions&&completed.invalidated_regions>before_append.invalidated_regions);
    constexpr char full[]="help; sample(one,dag,2000-\n21,3*4);\n";larch3::command_frontend fresh{fresh_arena};REQUIRE(fresh.begin(text(full),err));CHECK(fresh.refine(1,err)==larch3::parse_status::ready);
    CHECK(completed.rule_runs-before_append.rule_runs<fresh.metrics().rule_runs&&same(initial,observe(main)));
    REQUIRE(frontend.dispatch(w,nullptr,result,err));CHECK(result.committed_commands==2&&w.object_count()==2);larch3::object_handle first{};REQUIRE(w.lookup("one",first,err));
    CHECK(larch3_test::independent_sample(*w.graph_view(dag,err),*w.graph_view(first,err),1979,12));
    REQUIRE(w.drop_graph(first,err));const auto rules=frontend.metrics().rule_runs;REQUIRE(frontend.begin(text(full),err));CHECK(frontend.refine(workers,err)==larch3::parse_status::ready&&frontend.metrics().rule_runs==rules);
    REQUIRE(frontend.dispatch(w,nullptr,result,err));larch3::object_handle second{};REQUIRE(w.lookup("one",second,err));CHECK(result.committed_commands==2&&second.slot==first.slot&&second.generation>first.generation&&!w.graph_view(first,err));
    CHECK(!frontend.append(text("objects;"),err));
    // Full begin is conservatively a whole-source replacement, not an edit API.
    // Do not claim unrelated completed-owner reuse here; only append above can.
    REQUIRE(w.drop_graph(second,err));const auto before_change=frontend.metrics();constexpr char changed[]="help; sample(one,dag,2000-22,3*4);";
    REQUIRE(frontend.begin(text(changed),err));CHECK(frontend.refine(workers,err)==larch3::parse_status::ready);
    CHECK(frontend.metrics().invalidated_regions>before_change.invalidated_regions&&frontend.metrics().rule_runs>before_change.rule_runs);
    REQUIRE(fresh.begin(text(changed),err));CHECK(fresh.refine(1,err)==larch3::parse_status::ready);REQUIRE(frontend.dispatch(w,nullptr,result,err));REQUIRE(w.lookup("one",second,err));
    CHECK(larch3_test::independent_sample(*w.graph_view(dag,err),*w.graph_view(second,err),1978,12));
    // Replacing the actual source/name/slot cannot resurrect consumed effects.
    const auto old_dag=dag,old_one=second;REQUIRE(w.drop_graph(old_dag,err)&&w.sample("dag",second,1979,12,dag,err)&&w.drop_graph(second,err));
    REQUIRE(w.sample("one",dag,1979,14,second,err));CHECK(!w.graph_view(old_dag,err)&&!w.graph_view(old_one,err));const auto before_replay=observe(main);
    REQUIRE(frontend.dispatch(w,nullptr,result,err));CHECK(result.committed_commands==2&&same(before_replay,observe(main))&&w.graph_view(dag,err)&&w.graph_view(second,err)&&w.load_count()==1);
    // begin() copies the caller's expression bytes. No persistent source/range
    // pointer may borrow this overwritten buffer during later refinement.
    char owned[]="sample(owned,dag,2000-21,3*4);";REQUIRE(frontend.begin(text(owned),err));memset(owned,'?',sizeof(owned)-1);
    CHECK(frontend.refine(workers,err)==larch3::parse_status::ready);REQUIRE(frontend.dispatch(w,nullptr,result,err));larch3::object_handle copied{};REQUIRE(w.lookup("owned",copied,err));
    CHECK(larch3_test::independent_sample(*w.graph_view(dag,err),*w.graph_view(copied,err),1979,12));w.clear();
  }CHECK(!main.current()&&!arena.current()&&!fresh_arena.current());
}
void failed_effects(const char* path,storage_backend backing,uint32_t workers){
  memory_budget main{uint64_t{64}<<20},arena{uint64_t{16}<<20};auto o=larch3_test::options(backing,workers);error err{};
  {larch3::workspace w{main,o};larch3::object_handle dag{};REQUIRE(w.load("dag",path,dag,err));larch3::command_frontend frontend{arena};larch3::dispatch_result result{};
    REQUIRE(frontend.begin(text("help; sample(bad,missing,2000-21,3*4); drop(dag);"),err));CHECK(frontend.refine(workers,err)==larch3::parse_status::ready);
    CHECK(!frontend.dispatch(w,nullptr,result,err)&&result.committed_commands==1);const auto code=err.code;const auto offset=err.offset;
    larch3::object_handle alias{},bad{};REQUIRE(w.sample("missing",dag,1979,12,alias,err));const auto before=observe(main);
    CHECK(!frontend.dispatch(w,nullptr,result,err)&&result.committed_commands==1&&err.code==code&&err.offset==offset&&same(before,observe(main))&&!w.lookup("bad",bad,err)&&w.graph_view(dag,err));
    REQUIRE(frontend.begin(text("sample(written,dag,2000-21,3*4); drop(dag);"),err));CHECK(frontend.refine(workers,err)==larch3::parse_status::ready);
    auto* full=fopen("/dev/full","w");REQUIRE(full);CHECK(!setvbuf(full,nullptr,_IONBF,0));CHECK(!frontend.dispatch(w,full,result,err)&&result.committed_commands==1&&err.code==errc::io);fclose(full);
    larch3::object_handle written{};REQUIRE(w.lookup("written",written,err)&&w.graph_view(dag,err));CHECK(larch3_test::independent_sample(*w.graph_view(dag,err),*w.graph_view(written,err),1979,12));
    REQUIRE(w.drop_graph(written,err)&&w.sample("written",alias,1979,14,written,err));const auto after=observe(main);
    CHECK(!frontend.dispatch(w,nullptr,result,err)&&result.committed_commands==1&&err.code==errc::io&&same(after,observe(main))&&w.graph_view(written,err)&&w.graph_view(dag,err));w.clear();
  }CHECK(!main.current()&&!arena.current());
}
} // namespace
int main(){
  char path[]="/tmp/ogi-numeric-XXXXXX";const auto descriptor=mkstemp(path);if(descriptor<0){perror("mkstemp");return 1;}close(descriptor);unlink(path);
  {memory_budget memory{uint64_t{32}<<20};graph source{};error err{};if(!larch3_test::fixture(source,{.memory=&memory},err)||!save_native(source,path,memory,err)){
      fprintf(stderr,"numeric fixture: %s\n",err.message);unlink(path);return 1;}}
  constexpr uint32_t workers[]{1,4};constexpr storage_backend backings[]{storage_backend::chain,storage_backend::cdra};
  for(auto count:workers)parsing(count);for(auto backing:backings)for(auto count:workers){values(path,backing,count);all_positions(path,backing,count);reuse_and_effects(path,backing,count);failed_effects(path,backing,count);}
  CHECK(!unlink(path));if(!failures)printf("numeric command manual-values/diagnostics/bounds/pure-refinement/lifetime/replay tests passed\n");return failures?1:0;
}
