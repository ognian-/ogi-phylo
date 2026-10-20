#include "larch3_science_fixture.hpp"
#include <ogi_phylo/save_native.hpp>
#include <stdio.h>
#include <unistd.h>

using namespace ogi_phylo;
namespace {
int failures{};
void check(bool value,int line){if(!value){fprintf(stderr,"constant command assertion failed at %d\n",line);++failures;}}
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
  char bytes[16384]{},field[80]{};if(fflush(stream)||fseek(stream,0,SEEK_SET))return false;snprintf(field,sizeof(field)," %s=",key);
  while(fgets(bytes,sizeof(bytes),stream)){const auto* at=strstr(bytes,field);unsigned long long value{};
    if(at)return sscanf(at+strlen(field),"%llu",&value)==1&&uint64_t(value)==expected;}return false;
}
void invalid(larch3::command_frontend& frontend,larch3::workspace& w,memory_budget& main,uint32_t workers,
             const char* source,size_t offset=__SIZE_MAX__,const char* message=nullptr){
  const auto before=observe(main);const auto objects=w.object_count(),loads=w.load_count();error err{};larch3::dispatch_result result{};
  REQUIRE(frontend.begin(text(source),err));CHECK(frontend.refine(workers,err)==larch3::parse_status::invalid&&err.code==errc::malformed);
  if(offset!=__SIZE_MAX__)CHECK(err.offset==offset);if(message)CHECK(strstr(err.message,message));
  CHECK(!frontend.dispatch(w,nullptr,result,err)&&result.committed_commands==0&&w.object_count()==objects&&w.load_count()==loads&&same(before,observe(main)));
}
size_t cascade(char* source,size_t capacity,unsigned count,uint64_t value){
  size_t used{};for(unsigned i=0;i<count;++i){const auto n=i?snprintf(source+used,capacity-used,"const c%02u=c%02u+0;\n",i,i-1):
      snprintf(source+used,capacity-used,"const c00=%llu;\n",(unsigned long long)value);CHECK(n>0&&size_t(n)<capacity-used);
    if(n<=0||size_t(n)>=capacity-used)return used;used+=size_t(n);}return used;
}

void parsing(uint32_t workers){
  memory_budget main{uint64_t{64}<<20},arena{uint64_t{16}<<20};error err{};
  {larch3::workspace empty{main};larch3::command_frontend frontend{arena};
    // Empty/separator-only submissions have no effects; declarations are not
    // scientific commands or output boundaries. Coarse carving can skip these
    // separators entirely, so this does not force a defensive no-op owner.
    const char* no_effects[]{"","; ;\n;\n","const zero=0;","const a=2+3*4; ; const b=(a-4)*2;\nconst c=b-b;"};
    for(const auto* source:no_effects){auto* output=tmpfile();REQUIRE(output);const auto before=observe(main);
      REQUIRE(execute(frontend,empty,source,workers,0,err,output));CHECK(ftell(output)==0&&same(before,observe(main))&&!empty.object_count());
      const auto metrics=frontend.metrics();larch3::dispatch_result result{};CHECK(frontend.refine(workers,err)==larch3::parse_status::ready&&
        frontend.metrics().rule_runs==metrics.rule_runs&&frontend.dispatch(empty,output,result,err)&&!result.committed_commands&&ftell(output)==0);CHECK(!fclose(output));}
    auto* full=fopen("/dev/full","w");REQUIRE(full);CHECK(!setvbuf(full,nullptr,_IONBF,0));
    CHECK(execute(frontend,empty,"const a=1; ; const b=a+1;",workers,0,err,full));fclose(full);
    const char* malformed[]{"const;","const a;","const a=;","const a=1,2;","const a=(1,2);","const a=\"1\"+\"2\";",
      "const 1a=2;","const a=1=2;","const a=1; a=2;","const a=1; const a+=2;","const a()=1;",
      "const a=+1;","const a=-1;","const a=1/2;","const a=f(1);","const a=1; sample(a+1,dag,a,12);"};
    for(const auto* source:malformed)invalid(frontend,empty,main,workers,source);
    struct bad_name {const char* source;const char* at;bool last;const char* message;};
    const bad_name names[]{
      {"const missing=missing;","missing",true,"unknown constant name"}, {"const a=later; const later=1;","later",false,"unknown constant name"},
      {"const a=1; sample(out,dag,absent,12);","absent",false,"unknown constant name"}, {"const seed=1; const seed=2;","seed",true,"duplicate constant name"},
      {"const seed=1; sample(out,dag,SEED,12);","SEED",false,"unknown constant name"}, {"const unused=unknown; help;","unknown",false,"unknown constant name"}
    };
    for(const auto& p:names){const auto* at=strstr(p.source,p.at);REQUIRE(at);if(p.last){const auto* next=at;while((next=strstr(next+1,p.at)))at=next;}
      invalid(frontend,empty,main,workers,p.source,size_t(at-p.source),p.message);}
    struct arithmetic {const char* source;const char* mark;const char* message;};
    const arithmetic errors[]{
      {"const unused=18446744073709551615+1-1; help;","+","addition overflow"},
      {"const a=18446744073709551615; const unused=0*(a+1); help;","+","addition overflow"},
      {"const a=1; const unused=a-2+1; help;","-","subtraction underflow"},
      {"const a=18446744073709551615; const unused=a*2; help;","*","multiplication overflow"},
      {"const unused=18446744073709551616*0; help;","18446744073709551616","integer must be unsigned decimal"}
    };
    for(const auto& p:errors){const auto* at=strstr(p.source,p.mark);REQUIRE(at);invalid(frontend,empty,main,workers,p.source,size_t(at-p.source),p.message);}
    char name64[65]{};memset(name64,'n',64);char source[8192]{};snprintf(source,sizeof(source),"const %s=1;",name64);
    invalid(frontend,empty,main,workers,source,6,"constant name exceeds 63 bytes");
    snprintf(source,sizeof(source),"const one=1; sample(out,dag,%s,12);",name64);
    invalid(frontend,empty,main,workers,source,size_t(strstr(source,name64)-source),"constant name exceeds 63 bytes");
    struct domain {const char* source;const char* use;const char* message;};
    const domain domains[]{
      {"const count=0; sample_batch(out,dag,0,0,count);",",count)","COUNT must be 1..4"},
      {"const trials=9; spr(out,0,0,trials,tree);",",trials,","TRIALS must be 1..8"},
      {"const scan=0; clades(tree,0,2,8,scan,4);",",scan,","SCAN must be positive"}
    };
    for(const auto& p:domains){const auto* at=strstr(p.source,p.use);REQUIRE(at);invalid(frontend,empty,main,workers,p.source,size_t(at+1-p.source),p.message);}
    auto used=cascade(source,sizeof(source),22,1979);snprintf(source+used,sizeof(source)-used,"help; sample(out,dag,c00,c00-c00+12);\n");
    const auto before=observe(main);REQUIRE(frontend.begin(text(source),err));CHECK(frontend.refine(workers,err)==larch3::parse_status::ready&&same(before,observe(main)));
    // First-run cascades test real dependency closure with P1/P4. No public
    // hook pauses a missing producer, so no hidden blocked-state claim is made.
    const auto metrics=frontend.metrics();CHECK(frontend.refine(workers,err)==larch3::parse_status::ready&&frontend.metrics().rule_runs==metrics.rule_runs);
    used=cascade(source,sizeof(source),23,1979);(void)used;invalid(frontend,empty,main,workers,source,size_t(strstr(source,"c22")-source),"exceeds 22 constant declarations");
    // Forty NONconstant owners forward the prefix without accumulating a
    // lookup read for each. Interspersed separators are ignored by carving;
    // this is not a claim that forty explicit empty owners were created.
    used=size_t(snprintf(source,sizeof(source),"const seed=2000-21;\n"));
    for(unsigned i=0;i<40;++i)used+=size_t(snprintf(source+used,sizeof(source)-used,"help; ;\n"));
    snprintf(source+used,sizeof(source)-used,"sample(out,dag,seed,12);\n");REQUIRE(frontend.begin(text(source),err));CHECK(frontend.refine(workers,err)==larch3::parse_status::ready);
    CHECK(!empty.object_count()&&!main.current());
  }CHECK(!main.current()&&!arena.current());
}

void namespaces_and_paths(const char* path,storage_backend backing,uint32_t workers){
  memory_budget main{uint64_t{64}<<20},reference_memory{uint64_t{64}<<20},arena{uint64_t{16}<<20};auto o=larch3_test::options(backing,workers);error err{};
  char saved[]="/tmp/ogi-constants-save-XXXXXX";const auto descriptor=mkstemp(saved);REQUIRE(descriptor>=0);close(descriptor);REQUIRE(!unlink(saved));
  {larch3::workspace w{main,o},reference{reference_memory,o};larch3::command_frontend frontend{arena};larch3::object_handle control{},dag{};
    REQUIRE(reference.load("dag",path,control,err));const auto* source=reference.graph_view(control,err);REQUIRE(source);
    char script[4096]{};snprintf(script,sizeof(script),"const dag=2000-21; load(dag,\"%s\"); ; const out=3*4; sample(out,dag,dag,out); save(out,\"%s\"); const after=dag; sample(tail,out,after,out);",path,saved);
    REQUIRE(execute(frontend,w,script,workers,4,err)&&w.lookup("dag",dag,err));larch3::object_handle out{},tail{},reloaded{};
    REQUIRE(w.lookup("out",out,err)&&w.lookup("tail",tail,err)&&reference.load("saved",saved,reloaded,err));
    CHECK(w.load_count()==1&&w.object_count()==3&&larch3_test::independent_sample(*source,*w.graph_view(out,err),1979,12)&&
      larch3_test::independent_sample(*w.graph_view(out,err),*w.graph_view(tail,err),1979,12));
    // This is a projected native reload, not an archival metadata assertion.
    const auto* projected=reference.graph_view(reloaded,err);const auto* original=w.graph_view(out,err);REQUIRE(projected&&original);
    CHECK(projected->nodes.size()==original->nodes.size()&&projected->edges.size()==original->edges.size()&&projected->mutations.size()==original->mutations.size());
    for(uint64_t n=0;n<projected->nodes.size();++n)for(int32_t p=1;p<=3;++p)CHECK(larch3_test::base(*projected,n,p)==larch3_test::base(*original,n,p));
    REQUIRE(w.drop_graph(out,err)&&w.drop_graph(tail,err));
    char first[64]{},second[64]{};memset(first,'a',63);memcpy(second,first,sizeof(first));second[62]='b';
    snprintf(script,sizeof(script),"const %s=2000-21; const %s=3*4; const seed=1; const SEED=%s; sample(out,dag,SEED,%s);",first,second,first,second);
    REQUIRE(execute(frontend,w,script,workers,1,err)&&w.lookup("out",out,err));CHECK(larch3_test::independent_sample(*source,*w.graph_view(out,err),1979,12));
    // Workspace objects are not implicit numeric bindings, and constants do
    // not persist into a new submission, even while both object names survive.
    invalid(frontend,w,main,workers,"sample(no,dag,dag,12);",14,"unknown constant name");
    invalid(frontend,w,main,workers,"sample(no,dag,SEED,12);",14,"unknown constant name");
    REQUIRE(w.drop_graph(out,err));
    struct value {const char* declarations;uint64_t expected;};
    const value values[]{
      {"const x=2+3*4; const seed=x;",14},{"const x=20; const seed=x-3-2;",15},
      {"const x=20; const seed=x-(3-2);",19},{"const x=0001979; const seed=x+0;",1979},
      {"const x=18446744073709551615; const seed=x-x;",0},
      {"const x=18446744073709551615; const seed=(x-1)+1;",__UINT64_MAX__}
    };
    for(const auto& p:values){snprintf(script,sizeof(script),"%s sample(out,dag,seed,12);",p.declarations);auto* output=tmpfile();REQUIRE(output);
      REQUIRE(execute(frontend,w,script,workers,1,err,output)&&w.lookup("out",out,err));CHECK(number(output,"seed",p.expected)&&
        larch3_test::independent_sample(*source,*w.graph_view(out,err),p.expected,12));CHECK(!fclose(output));REQUIRE(w.drop_graph(out,err));}
    w.clear();reference.clear();
  }CHECK(!main.current()&&!reference_memory.current()&&!arena.current());CHECK(!unlink(saved));
}

void all_positions(const char* path,storage_backend backing,uint32_t workers){
  memory_budget main{uint64_t{64}<<20},literal_memory{uint64_t{64}<<20},arena{uint64_t{16}<<20};auto o=larch3_test::options(backing,workers);error err{};
  {larch3::workspace w{main,o},literal{literal_memory,o};larch3::command_frontend frontend{arena};larch3::object_handle dag{},control_dag{};
    REQUIRE(w.load("dag",path,dag,err)&&literal.load("dag",path,control_dag,err));
    constexpr char source[]="const z=0; const one=z+1; const two=one+one; const three=two+one; const four=two*two; const eight=four*two; const twelve=three*four; const seed=2000-21; const sprseed=2700+three*6; sample_batch(batch,dag,seed,twelve,four); spr(next,sprseed,twelve,one,batch_0,batch_1,batch_2,batch_3); clades(batch_0,z,two,eight,eight*four,four);";
    auto* output=tmpfile();REQUIRE(output);REQUIRE(execute(frontend,w,source,workers,3,err,output));
    CHECK(number(output,"seed",1979)&&number(output,"start",12)&&number(output,"count",4));
    larch3::object_handle sampled[4]{},assigned[4]{},actual[4]{};larch3::resident_sample_report sample_report{};larch3::resident_spr_report spr_report{};
    REQUIRE(literal.sample_trees("batch",control_dag,1979,12,4,sampled,sample_report,err)&&literal.spr_trees("next",sampled,4,2718,12,1,assigned,spr_report,err));
    CHECK(number(output,"initial_rng_state",spr_report.jobs[0].initial_rng_state)&&number(output,"final_rng_state",spr_report.jobs[0].final_rng_state));
    larch3::clade_row rows[4]{};larch3::clade_page page{};REQUIRE(literal.inventory(sampled[0],{.cursor=0,.min_leaves=2,.max_leaves=8,.scan_nodes=32,.limit=4},rows,4,page,err));
    CHECK(number(output,"cursor",0)&&number(output,"min_leaves",2)&&number(output,"max_leaves",8)&&number(output,"scan",32)&&number(output,"limit",4)&&
      number(output,"examined",page.examined)&&number(output,"rows",page.row_count)&&number(output,"next_cursor",page.next_cursor));CHECK(!fclose(output));
    for(unsigned i=0;i<4;++i){char name[16]{};snprintf(name,sizeof(name),"batch_%u",i);REQUIRE(w.lookup(name,actual[i],err));CHECK(larch3_test::same_graph(*w.graph_view(actual[i],err),*literal.graph_view(sampled[i],err)));
      snprintf(name,sizeof(name),"next_%u",i);larch3::object_handle result{};REQUIRE(w.lookup(name,result,err));CHECK(larch3_test::same_graph(*w.graph_view(result,err),*literal.graph_view(assigned[i],err)));
      REQUIRE(w.drop_graph(result,err)&&literal.drop_graph(assigned[i],err));}
    for(unsigned i=1;i<4;++i)REQUIRE(w.drop_graph(actual[i],err)&&literal.drop_graph(sampled[i],err));
    // This oldest-name lookup after a NONconstant predecessor reaches the
    // real24read boundary: own syntax +help semantic +all22 const records.
    // Repeating it across seven arguments must reuse those dependencies.
    char script[4096]{};const auto used=cascade(script,sizeof(script),22,1);
    snprintf(script+used,sizeof(script)-used,"help; begin(run,batch_0,c00,c00+c00,c00*3,c00,c00,c00,c00*2718);\n");
    REQUIRE(execute(frontend,w,script,workers,2,err));larch3::run_handle run{},control{};
    REQUIRE(w.lookup_run("run",run,err)&&literal.begin_run("run",sampled[0],larch3_test::roots,4,1,1,2718,control,err));
    REQUIRE(w.advance(run,err)&&literal.advance(control,err));const auto* a=w.search_view(run,err);const auto* b=literal.search_view(control,err);REQUIRE(a&&b);
    CHECK(larch3_test::same_session(*a,*b));for(unsigned i=0;i<4;++i){REQUIRE(a->projection(i)&&a->output(i)&&b->output(i));
      CHECK(larch3_test::same_graph(*a->output(i),*b->output(i))&&larch3_test::exact_assignment(*a->projection(i),*a->output(i)));}
    REQUIRE(w.retire_run(run,err)&&literal.retire_run(control,err));w.clear();literal.clear();
  }CHECK(!main.current()&&!literal_memory.current()&&!arena.current());
}

void reuse_and_effects(const char* path,storage_backend backing,uint32_t workers){
  memory_budget main{uint64_t{64}<<20},arena{uint64_t{16}<<20},fresh_arena{uint64_t{16}<<20};auto o=larch3_test::options(backing,workers);error err{};
  {larch3::workspace w{main,o};larch3::object_handle dag{},one{};REQUIRE(w.load("dag",path,dag,err));larch3::command_frontend frontend{arena},fresh{fresh_arena};larch3::dispatch_result result{};
    const auto initial=observe(main);REQUIRE(frontend.begin(text("const base=2000; ; const seed=(base-\n"),err));CHECK(frontend.refine(workers,err)==larch3::parse_status::need_input);
    CHECK(!frontend.dispatch(w,nullptr,result,err)&&!result.committed_commands&&same(initial,observe(main)));
    const auto pending=frontend.metrics();REQUIRE(frontend.append(text("21); const id=3*4; sample(one,dag,seed,id);\n"),err));CHECK(frontend.refine(workers,err)==larch3::parse_status::ready);
    const auto completed=frontend.metrics();CHECK(completed.reused_regions>pending.reused_regions&&completed.invalidated_regions>pending.invalidated_regions&&same(initial,observe(main)));
    constexpr char full[]="const base=2000; ; const seed=(base-\n21); const id=3*4; sample(one,dag,seed,id);\n";
    REQUIRE(fresh.begin(text(full),err));CHECK(fresh.refine(1,err)==larch3::parse_status::ready);REQUIRE(frontend.dispatch(w,nullptr,result,err)&&w.lookup("one",one,err));
    CHECK(result.committed_commands==1&&larch3_test::independent_sample(*w.graph_view(dag,err),*w.graph_view(one,err),1979,12));
    const auto old_one=one;REQUIRE(w.drop_graph(one,err));const auto rules=frontend.metrics().rule_runs;REQUIRE(frontend.begin(text(full),err));
    CHECK(frontend.refine(workers,err)==larch3::parse_status::ready&&frontend.metrics().rule_runs==rules);REQUIRE(frontend.dispatch(w,nullptr,result,err)&&w.lookup("one",one,err));
    CHECK(result.committed_commands==1&&one.slot==old_one.slot&&one.generation>old_one.generation&&!w.graph_view(old_one,err));
    REQUIRE(w.drop_graph(one,err));const auto before_change=frontend.metrics();constexpr char changed[]="const base=2001; ; const seed=base-21; const id=3*4; sample(one,dag,seed,id);";
    REQUIRE(frontend.begin(text(changed),err));CHECK(frontend.refine(workers,err)==larch3::parse_status::ready&&frontend.metrics().invalidated_regions>before_change.invalidated_regions&&
      frontend.metrics().rule_runs>before_change.rule_runs);REQUIRE(fresh.begin(text(changed),err));CHECK(fresh.refine(1,err)==larch3::parse_status::ready);
    REQUIRE(frontend.dispatch(w,nullptr,result,err)&&w.lookup("one",one,err));CHECK(larch3_test::independent_sample(*w.graph_view(dag,err),*w.graph_view(one,err),1980,12));
    const auto old_dag=dag,old_output=one;REQUIRE(w.drop_graph(dag,err)&&w.sample("dag",one,1979,12,dag,err)&&w.drop_graph(one,err)&&w.sample("one",dag,1979,14,one,err));
    const auto before_replay=observe(main);auto* output=tmpfile();REQUIRE(output);CHECK(frontend.refine(workers,err)==larch3::parse_status::ready&&
      frontend.dispatch(w,output,result,err)&&result.committed_commands==1&&ftell(output)==0&&same(before_replay,observe(main))&&!w.graph_view(old_dag,err)&&!w.graph_view(old_output,err));CHECK(!fclose(output));
    CHECK(!frontend.append(text("const extra=1;"),err));
    char owned[]="const seed=2000-21; const id=3*4; sample(owned,dag,seed,id);";REQUIRE(frontend.begin(text(owned),err));memset(owned,'?',sizeof(owned)-1);
    CHECK(frontend.refine(workers,err)==larch3::parse_status::ready);REQUIRE(frontend.dispatch(w,nullptr,result,err));larch3::object_handle copied{};REQUIRE(w.lookup("owned",copied,err));
    CHECK(larch3_test::independent_sample(*w.graph_view(dag,err),*w.graph_view(copied,err),1979,12));w.clear();
  }CHECK(!main.current()&&!arena.current()&&!fresh_arena.current());
}

void failed_effects(const char* path,storage_backend backing,uint32_t workers){
  memory_budget main{uint64_t{64}<<20},arena{uint64_t{16}<<20};auto o=larch3_test::options(backing,workers);error err{};
  {larch3::workspace w{main,o};larch3::object_handle dag{},alias{},bad{};REQUIRE(w.load("dag",path,dag,err));larch3::command_frontend frontend{arena};larch3::dispatch_result result{};
    // Refinement validates UNUSED declarations too; an earlier load/quit
    // cannot hide later constant failures or perform an external operation.
    char source[4096]{};snprintf(source,sizeof(source),"load(other,\"%s\"); quit; const unused=unknown;",path);
    invalid(frontend,w,main,workers,source,size_t(strstr(source,"unknown")-source));
    REQUIRE(frontend.begin(text("const seed=2000-21; help; sample(bad,missing,seed,12); const after=seed; drop(dag);"),err));
    CHECK(frontend.refine(workers,err)==larch3::parse_status::ready&&!frontend.dispatch(w,nullptr,result,err)&&result.committed_commands==1);
    const auto code=err.code;const auto offset=err.offset;REQUIRE(w.sample("missing",dag,1979,12,alias,err));const auto before=observe(main);
    CHECK(!frontend.dispatch(w,nullptr,result,err)&&result.committed_commands==1&&err.code==code&&err.offset==offset&&same(before,observe(main))&&!w.lookup("bad",bad,err)&&w.graph_view(dag,err));
    REQUIRE(frontend.begin(text("const seed=2000-21; sample(written,dag,seed,3*4); const after=seed; drop(dag);"),err));CHECK(frontend.refine(workers,err)==larch3::parse_status::ready);
    auto* full=fopen("/dev/full","w");REQUIRE(full);CHECK(!setvbuf(full,nullptr,_IONBF,0));CHECK(!frontend.dispatch(w,full,result,err)&&result.committed_commands==1&&err.code==errc::io);fclose(full);
    larch3::object_handle written{};REQUIRE(w.lookup("written",written,err)&&w.graph_view(dag,err));CHECK(larch3_test::independent_sample(*w.graph_view(dag,err),*w.graph_view(written,err),1979,12));
    REQUIRE(w.drop_graph(written,err)&&w.sample("written",alias,1979,14,written,err));const auto after=observe(main);
    CHECK(!frontend.dispatch(w,nullptr,result,err)&&result.committed_commands==1&&err.code==errc::io&&same(after,observe(main))&&w.graph_view(written,err)&&w.graph_view(dag,err));w.clear();
  }CHECK(!main.current()&&!arena.current());
}
} // namespace

int main(){
  char path[]="/tmp/ogi-constants-XXXXXX";const auto descriptor=mkstemp(path);if(descriptor<0){perror("mkstemp");return 1;}close(descriptor);unlink(path);
  {memory_budget memory{uint64_t{32}<<20};graph source{};error err{};if(!larch3_test::fixture(source,{.memory=&memory},err)||!save_native(source,path,memory,err)){
      fprintf(stderr,"constant fixture: %s\n",err.message);unlink(path);return 1;}}
  constexpr uint32_t workers[]{1,4};constexpr storage_backend backings[]{storage_backend::chain,storage_backend::cdra};for(auto count:workers)parsing(count);
  for(auto backing:backings)for(auto count:workers){namespaces_and_paths(path,backing,count);all_positions(path,backing,count);reuse_and_effects(path,backing,count);failed_effects(path,backing,count);}
  CHECK(!unlink(path));if(!failures)printf("constant command cascade/manual-values/names/24reads/lifetime/replay tests passed\n");return failures?1:0;
}
