#include "collect_all_fixture.hpp"
#include "../src/larch3_grammar.hpp"
#include "../src/larch3_automatic_response.hpp"
#include "../src/larch3_resume_response.hpp"
#include <ogi_phylo/larch3.hpp>
#include <ogi_phylo/save_native.hpp>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

using namespace ogi_phylo;
namespace ac=all_collect_test;
namespace fc=final_context_test;
namespace gd=larch3::grammar_detail;
namespace grammar=ckit::grammar;
namespace {
constexpr uint64_t mib=uint64_t{1}<<20;
using chunk=larch3::resident_merger_random_chunk_report;
using status=larch3::resident_merger_random_status_report;
int failures{};
void check(bool good,int line) { if(!good) { fprintf(stderr,"random cursor script guard at %d\n",line); ++failures; } }
#define CHECK(v) check(bool(v),__LINE__)
#define REQUIRE(v) do { if(!(v)) { check(false,__LINE__); return; } } while(false)
template<class T> struct saved {
  unsigned char bytes[sizeof(T)]{};explicit saved(const T& value) { memcpy(bytes,&value,sizeof value); }
  bool matches(const T& value) const { return !memcmp(bytes,&value,sizeof value); }
};
struct ledger { uint64_t current,peak,allocations,copies,scratch,scratch_peak; };
ledger observe(const memory_budget& m) { return {m.current(),m.peak(),m.allocation_count(),m.tracked_copy_bytes(),m.scratch_current(),m.scratch_peak()}; }
bool same(ledger a,ledger b) { return a.current==b.current&&a.peak==b.peak&&a.allocations==b.allocations&&a.copies==b.copies&&a.scratch==b.scratch&&a.scratch_peak==b.scratch_peak; }
byte_view text(const char* s) { return {reinterpret_cast<const uint8_t*>(s),strlen(s)}; }
larch3::workspace_options options() {
  larch3::workspace_options o{};o.storage=storage_backend::chain;o.workers=1;o.aggregate_bytes=512*mib;o.max_nodes=128;o.max_edges=512;
  o.merge_bytes=32*mib;o.controller_bytes=o.output_bytes=16*mib;o.working_bytes=o.seed_bytes=8*mib;o.score_bytes=0;
  o.max_search_nodes=64;o.max_search_leaves=8;o.tile_sites=2;return o;
}
fc::model two_leaf() {
  fc::model m{};m.nodes=4;for(unsigned n=1;n<4;++n)m.state[n][0]=1;m.name[2]='a';m.name[3]='b';
  fc::add(m,0,1,0,-0.0f);fc::add(m,1,2,0,2);fc::add(m,1,3,1,3);return m;
}
bool open(larch3::workspace& w,const char* path,larch3::merger_handle& h,error& e) {
  larch3::object_handle source{};larch3::resident_merger_begin_report r{};
  return w.load("source",path,source,e)&&w.begin_merger("builder",source,h,r,e)&&w.drop_graph(source,e);
}
bool ready(larch3::command_frontend& f,const char* source,error& e,unsigned workers=4) {
  return f.begin(text(source),e)&&f.refine(workers,e)==larch3::parse_status::ready;
}
bool read(FILE* file,char* out,size_t capacity) {
  if(fflush(file)||fseek(file,0,SEEK_SET))return false;const auto n=fread(out,1,capacity-1,file);out[n]=0;
  return !ferror(file)&&n<capacity-1;
}
bool command(char* out,size_t capacity,const char* name,const char* mode,const char* const v[9]) {
  const int n=snprintf(out,capacity,"merger_optimize_random_begin(%s,%s,%s,%s,sampling(%s,%s,%s),random(%s,%s,%s,%s));",
    name,v[0],v[1],v[2],mode,v[3],v[4],v[5],v[6],v[7],v[8]);return n>0&&size_t(n)<capacity;
}
struct probe {
  bool meaning{};uint64_t calls{},kind{64};
  grammar::status outer{},sampling{},random{},wrong_parent{};
  gd::optimize_random_command_syntax command{};gd::optimize_sampling_syntax source{};gd::optimize_random_syntax policy{};
};
ckit::options grammar_options() {
  ckit::options o{};o.budget.source_bytes=4096;o.budget.regions=16;o.budget.tokens=256;o.budget.facts=128;o.budget.rules=1;return o;
}
grammar::native_result leaf(ckit::context&,void* opaque,uint16_t action,const ckit::fact_value* inputs,size_t count,
                            ckit::fact_value& output,ckit::diagnostic&) noexcept {
  auto& p=*static_cast<probe*>(opaque);CHECK(action==uint16_t(p.kind==64)&&count==2&&inputs);++p.calls;output.words[14]=9;return grammar::native_result::ready;
}
void rule(ckit::context& c,ckit::delta& d,void* opaque) noexcept {
  auto& p=*static_cast<probe*>(opaque);
  if(p.meaning) {
    const grammar::input_binding inputs[]{{c.subject().handle,true},{{},false}};
    const auto& description=p.kind==64?gd::optimize_random_begin_command_semantics():gd::optimize_random_command_semantics();
    p.outer=grammar::apply(description,{inputs,2,{},leaf,&p,2},c,d);return;
  }
  size_t end=c.token_count();while(end&&c.token_at(end-1).kind==ckit::token_kind::newline)--end;
  if(end&&ckit::equal(c.text(c.token_at(end-1)),ckit::literal(";")))--end;
  p.outer=gd::recognize_optimize_random_command(c,0,end,p.command);if(p.outer!=grammar::status::matched)return;
  p.sampling=gd::recognize_optimize_sampling(c,p.command.sampling_range,p.command.outer.wrapper,p.source);
  p.random=gd::recognize_optimize_random(c,p.command.random_range,p.command.outer.wrapper,p.policy);
  gd::optimize_random_syntax other{};p.wrong_parent=gd::recognize_optimize_random(c,p.command.random_range,p.source.inner.wrapper,other);
}
uint32_t install(ckit::graph& graph,probe& p,const char* source) {
  uint32_t id{};CHECK(graph.valid()&&graph.add_rule({0x72616e6463757273ULL,rule,&p},&id)==ckit::result::ok&&
    graph.set_source(ckit::literal(source))==ckit::result::ok);return id;
}
void commit(ckit::graph& graph,uint32_t id) {
  ckit::delta d;CHECK(graph.prepare(id,graph.region(0).handle,d)==ckit::result::ok&&graph.commit(d)==ckit::result::ok);
}
void meaning_case(uint64_t description,uint64_t kind,uint64_t mode,uint64_t names,bool allowed) {
  probe p{};p.meaning=true;p.kind=description;ckit::graph graph{grammar_options()};const auto id=install(graph,p,"use;");
  ckit::fact_value value{};for(unsigned i=0;i<16;++i)value.words[i]=100+i;
  value.words[0]=kind;value.words[5]=0;value.words[13]=mode;value.words[15]=names;
  REQUIRE(graph.publish_fact(graph.region(0).handle,gd::syntax_key,value,ckit::fact_domain::syntax)==ckit::result::ok);
  commit(graph,id);CHECK(p.outer==(allowed?grammar::status::matched:grammar::status::no_match)&&p.calls==uint64_t(allowed));
  const auto output=graph.fact(graph.region(0).handle,gd::command_key);CHECK(output.present==allowed);
  if(output.present)for(unsigned i=0;i<16;++i)CHECK(output.value.words[i]==(i==14?9:value.words[i]));
}
void grammar_roles() {
  CHECK(gd::merger_optimize_random_begin_kind==64);
  CHECK(gd::optimize_random_begin_command_semantics().count==12&&gd::optimize_random_command_semantics().count==12&&
    gd::optimize_random_begin_command_semantics().clauses!=gd::optimize_random_command_semantics().clauses);
  constexpr const char* modes[]{"minimum","minimum_uniform","all_local","all_uniform","edge_weight","edge_weight_uniform",
    "rf_minsum","rf_minsum_uniform","rf_maxsum","rf_maxsum_uniform","minimum_ua_free","minimum_ua_free_uniform"};
  const char* v[9]{"1979","2718","12","16777216","16777216","10","0","1","100"};
  for(unsigned mode=0;mode<12;++mode) {
    meaning_case(64,64,mode,1,true);meaning_case(63,63,mode,1,true);
    meaning_case(64,63,mode,1,false);meaning_case(63,64,mode,1,false);
    char source[1024]{};REQUIRE(command(source,sizeof source,"builder",modes[mode],v));probe p{};ckit::graph graph{grammar_options()};
    const auto id=install(graph,p,source);commit(graph,id);
    CHECK(p.outer==grammar::status::matched&&p.sampling==grammar::status::matched&&p.random==grammar::status::matched&&
      p.wrong_parent==grammar::status::native_error&&p.command.kind==64&&p.command.candidates==(uint64_t{1}<<63)&&
      p.command.outer.count==6&&p.source.inner.count==3&&p.policy.inner.count==4&&uint64_t(p.source.mode)==mode);
    constexpr size_t starts[]{4,6,8,14,16,21,23,25,27};constexpr uint8_t words[]{6,7,8,9,10,11,12,3,4};
    for(unsigned i=0;i<9;++i) {
      const auto range=i<3?p.command.expressions[i]:i<5?p.source.expressions[i-3]:p.policy.expressions[i-5];
      const auto n=gd::optimize_random_begin_numeric_rule(i);
      constexpr uint64_t minimums[]{0,0,0,1,1,1,0,1,1},maximums[]{__UINT64_MAX__,__UINT64_MAX__,__UINT64_MAX__,__UINT64_MAX__,__UINT64_MAX__,__UINT64_MAX__,__UINT64_MAX__,10,100};
      CHECK(range.present&&range.begin==starts[i]&&range.end==starts[i]+1&&n.word==words[i]&&n.minimum==minimums[i]&&n.maximum==maximums[i]);
    }
  }
  constexpr uint64_t invalid[]{12,255,uint64_t{1}<<32,(uint64_t{1}<<32)|3,uint64_t{1}<<63,__UINT64_MAX__};
  for(auto mode:invalid)meaning_case(64,64,mode,1,false);meaning_case(64,64,0,0,false);meaning_case(64,64,0,2,false);
  const auto total=gd::optimize_random_begin_numeric_rule(5),patience=gd::optimize_random_begin_numeric_rule(6);
  CHECK(total.minimum==1&&total.maximum==__UINT64_MAX__&&!patience.minimum&&patience.maximum==__UINT64_MAX__&&
    gd::optimize_random_numeric_rule(5).maximum==4&&gd::optimize_random_numeric_rule(6).minimum==1);
}
void numeric_order(unsigned workers) {
  memory_budget main{32*mib},parse{16*mib};error e{};
  {
    larch3::workspace w{main,options()};larch3::command_frontend f{parse};char source[2048]{};
    const char* v[9]{"1979","2718","12","16777216","16777216","10","0","1","100"};
    const auto reject=[&](const char* input,const char* message,const char* at=nullptr) {
      const auto memory=observe(main);CHECK(f.begin(text(input),e)&&f.refine(workers,e)==larch3::parse_status::invalid&&
        (!message||strstr(e.message,message))&&(!at||e.offset==size_t(strstr(input,at)-input)));
      larch3::dispatch_result d{};CHECK(!f.dispatch(w,nullptr,d,e)&&!d.committed_commands&&!w.object_count()&&same(memory,observe(main)));
    };
    for(unsigned i=0;i<9;++i) { const auto prior=v[i];v[i]="1+";REQUIRE(command(source,sizeof source,"builder","minimum",v));reject(source,"expected unsigned integer");v[i]=prior; }
    char name[65]{};memset(name,'x',64);v[0]="1-2";REQUIRE(command(source,sizeof source,name,"minimum",v));reject(source,"object name exceeds 63 bytes");
    v[8]="1+";REQUIRE(command(source,sizeof source,name,"minimum",v));reject(source,"expected unsigned integer");
    v[8]="100";v[0]="missing_seed";v[7]="missing_alternatives";
    REQUIRE(command(source,sizeof source,"builder","minimum",v));reject(source,"unknown constant name","missing_seed");
    v[0]="1979";v[3]="0";REQUIRE(command(source,sizeof source,"builder","minimum",v));reject(source,"SOURCE_BYTES");
    v[3]="16777216";v[7]="1";v[5]="0";REQUIRE(command(source,sizeof source,"builder","minimum",v));reject(source,"TOTAL");
    v[5]="10";v[6]="18446744073709551615";REQUIRE(command(source,sizeof source,"builder","minimum",v)&&ready(f,source,e,workers));
    v[6]="0";v[2]="18446744073709551597";v[8]="missing_attempts";
    REQUIRE(command(source,sizeof source,"builder","minimum",v));reject(source,"START + TOTAL * (ALTERNATIVES + 1)","1,missing_attempts");
    v[2]="18446744073709551596";v[8]="100";REQUIRE(command(source,sizeof source,"builder","minimum",v)&&ready(f,source,e,workers));
    v[2]="0";v[5]="184467440737095517";REQUIRE(command(source,sizeof source,"builder","minimum",v));reject(source,"TOTAL * TOTAL_ATTEMPTS","100");
    v[5]="10";v[2]="12";
    constexpr const char* bad_modes[]{"minimum+0","(minimum)","minimum_suffix","all_profitable"};
    for(auto mode:bad_modes) { REQUIRE(command(source,sizeof source,"builder",mode,v));reject(source,nullptr); }
    REQUIRE(ready(f,"const minimum=99;merger_optimize_random_begin(builder,1979,2718,12,sampling(minimum,16777216,16777216),random(10,0,1,100));",e,workers));
    REQUIRE(f.begin(text("merger_optimize_random_begin(builder,1979,2718,12,sampling(minimum,16777216,16777216),random(10,0,"),e));
    CHECK(f.refine(workers,e)==larch3::parse_status::need_input);
    REQUIRE(f.append(text("1,100));"),e)&&f.refine(workers,e)==larch3::parse_status::ready);
  }
  CHECK(!main.current()&&!parse.current());
}
bool same_owner(const status& a,const status& b) {
  return a.current_revision==b.current_revision&&a.status.phase==b.status.phase&&a.status.nodes==b.status.nodes&&a.status.edges==b.status.edges;
}
void sticky(larch3::command_frontend& f,larch3::workspace& w,memory_budget& main,larch3::merger_handle h,uint64_t committed,error& e) {
  status before{},after{};larch3::resident_merger_optimize_status_report a{},b{};
  REQUIRE(w.inspect_merger_random(h,before,e)&&w.inspect_merger_automatic(h,a,e));const saved random{before.state};const saved automatic{a.state};
  const auto memory=observe(main);larch3::dispatch_result d{};
  CHECK(!f.dispatch(w,nullptr,d,e)&&d.committed_commands==committed&&same(memory,observe(main)));
  REQUIRE(w.inspect_merger_random(h,after,e)&&w.inspect_merger_automatic(h,b,e));
  CHECK(random.matches(after.state)&&automatic.matches(b.state)&&same_owner(before,after));
}
constexpr char random_begin[]="merger_optimize_random_begin(builder,1979,2718,12,sampling(minimum,16777216,16777216),random(10,0,1,1));";
constexpr char auto_begin[]="merger_optimize_begin(builder,1979,12,0,sampling(minimum,16777216,16777216),rounds(6,10,1,64,0));";
void route_and_preserve(const char* path) {
  memory_budget main{64*mib},parse{16*mib};error e{};
  {
    larch3::workspace w{main,options()};larch3::merger_handle h{};REQUIRE(open(w,path,h,e));larch3::object_handle held{};
    REQUIRE(w.load("held",path,held,e));larch3::command_frontend f{parse};larch3::dispatch_result d{};
    REQUIRE(ready(f,"const bytes=16777216;merger_optimize_random_begin(builder,1900+79,2700+18,3*4,sampling(all_uniform,bytes,bytes),random(2*5,1-1,1,1));",e)&&f.dispatch(w,nullptr,d,e));
    status before{},after{};larch3::resident_merger_optimize_status_report automatic{};
    REQUIRE(w.inspect_merger_random(h,before,e)&&w.inspect_merger_automatic(h,automatic,e));const auto& p=before.state.operation;
    CHECK(d.committed_commands==1&&before.initialized&&!automatic.initialized&&before.state.progress.next_iteration==1&&
      p.total_iterations==10&&!p.rounds.patience&&p.rounds.max_iterations==1&&p.rounds.sample_seed==1979&&p.rounds.move_seed==2718&&
      p.rounds.sampling_domain==tree_sampling_domain::all_uniform&&p.rounds.sampling_policy==minimum_sampling_policy::local_edges);
    REQUIRE(ready(f,"merger_optimize_step(builder,2);merger_optimize_status(builder);",e));FILE* file=tmpfile();REQUIRE(file);char bytes[32768]{};
    CHECK(f.dispatch(w,file,d,e)&&d.committed_commands==1&&read(file,bytes,sizeof bytes)&&
      strstr(bytes,"merger_optimize_random_step builder ")&&strstr(bytes,"total_iterations=10 first_iteration=1 patience=0")&&
      strstr(bytes,"merger_optimize_random_status builder ")&&!strstr(bytes,"optimizer_progress builder "));fclose(file);
    REQUIRE(w.inspect_merger_random(h,before,e));CHECK(before.state.progress.next_iteration==3&&before.state.progress.public_add_attempts==3&&before.state.progress.rng_draws==6);
    const saved cursor{before.state};const auto memory=observe(main);
    REQUIRE(ready(f,"merger_optimize_random_begin(builder,1979,2718,12,sampling(minimum,18446744073709551615,16777216),random(10,0,1,1));drop(held);",e));
    CHECK(!f.dispatch(w,nullptr,d,e)&&!d.committed_commands&&e.code==errc::overflow&&same(memory,observe(main))&&w.graph_view(held,e));
    REQUIRE(w.inspect_merger_random(h,after,e));CHECK(cursor.matches(after.state)&&same_owner(before,after));sticky(f,w,main,h,0,e);
    REQUIRE(ready(f,auto_begin,e)&&f.dispatch(w,nullptr,d,e)&&w.inspect_merger_automatic(h,automatic,e)&&w.inspect_merger_random(h,after,e));
    CHECK(automatic.initialized&&!after.initialized);
    REQUIRE(ready(f,"merger_optimize_status(builder);",e));file=tmpfile();REQUIRE(file);
    CHECK(f.dispatch(w,file,d,e)&&!d.committed_commands&&read(file,bytes,sizeof bytes)&&
      strstr(bytes,"merger_optimize_status builder ")&&!strstr(bytes,"merger_optimize_random_progress"));fclose(file);
  }
  CHECK(!main.current()&&!parse.current());
}
void admitted_failure(const char* path,bool poison) {
  auto o=options();if(poison)o.max_nodes=24;memory_budget main{64*mib},parse{16*mib};error e{};
  {
    larch3::workspace w{main,o};larch3::merger_handle h{};REQUIRE(open(w,path,h,e));larch3::object_handle held{};REQUIRE(w.load("held",path,held,e));
    larch3::command_frontend f{parse};larch3::dispatch_result d{};
    if(!poison) {
      REQUIRE(ready(f,auto_begin,e)&&f.dispatch(w,nullptr,d,e));larch3::resident_merger_optimize_status_report old{},after{};
      REQUIRE(w.inspect_merger_automatic(h,old,e));const saved cursor{old.state};const auto memory=observe(main);
      REQUIRE(ready(f,"merger_optimize_random_begin(builder,1979,2718,12,sampling(minimum,18446744073709551615,16777216),random(10,0,1,1));drop(held);",e));
      CHECK(!f.dispatch(w,nullptr,d,e)&&!d.committed_commands&&e.code==errc::overflow&&same(memory,observe(main))&&w.graph_view(held,e));
      REQUIRE(w.inspect_merger_automatic(h,after,e));CHECK(cursor.matches(after.state));sticky(f,w,main,h,0,e);
    }
    const char* source=poison?
      "merger_optimize_random_begin(builder,1979,1979,12,sampling(minimum,16777216,16777216),random(10,0,10,100));drop(held);":
      "merger_optimize_random_begin(builder,1979,2718,12,sampling(minimum,1,16777216),random(10,0,1,1));drop(held);";
    REQUIRE(ready(f,source,e));CHECK(!f.dispatch(w,nullptr,d,e)&&d.committed_commands==1&&e.code==errc::resource_limit&&w.graph_view(held,e));
    status s{};larch3::resident_merger_optimize_status_report automatic{};
    REQUIRE(w.inspect_merger_random(h,s,e)&&w.inspect_merger_automatic(h,automatic,e));
    CHECK(s.initialized&&!s.stale&&!automatic.initialized&&s.state.progress.failed&&s.state.progress.terminal&&!s.state.progress.next_iteration&&
      s.state.progress.attempted_iterations==1&&!s.state.progress.completed_iterations&&s.state.progress.public_add_attempts==uint64_t(poison?6:0));
    if(poison)CHECK(s.state.progress.rng_draws==22&&s.state.progress.generated==6&&s.state.progress.alternatives_added==5&&!s.state.progress.baseline_added&&s.status.phase==larch3::merger_phase::failed&&!s.usable);
    else CHECK(!s.state.progress.rng_draws&&s.ready&&s.usable);
    sticky(f,w,main,h,1,e);REQUIRE(ready(f,"merger_optimize_status(builder);",e));FILE* file=tmpfile();REQUIRE(file);char bytes[8192]{};
    CHECK(f.dispatch(w,file,d,e)&&!d.committed_commands&&read(file,bytes,sizeof bytes)&&
      strstr(bytes,"merger_optimize_random_status builder ")&&
      strstr(bytes,"merger_optimize_random_progress builder side=1 initialized=1 terminal=1 failed=1"));fclose(file);
    REQUIRE(ready(f,"merger_optimize_step(builder,1);drop(held);",e));const auto memory=observe(main);
    CHECK(!f.dispatch(w,nullptr,d,e)&&!d.committed_commands&&e.code==errc::invalid_graph&&same(memory,observe(main))&&w.graph_view(held,e));sticky(f,w,main,h,0,e);
  }
  CHECK(!main.current()&&!parse.current());
}
void epipe_once(const char* path,unsigned variant) {
  memory_budget main{64*mib},parse{16*mib};error e{};
  {
    larch3::workspace w{main,options()};larch3::merger_handle h{};REQUIRE(open(w,path,h,e));larch3::object_handle held{};REQUIRE(w.load("held",path,held,e));
    larch3::command_frontend f{parse};larch3::dispatch_result d{};if(variant)REQUIRE(ready(f,random_begin,e)&&f.dispatch(w,nullptr,d,e));
    char source[1024]{};const char* first=!variant?random_begin:variant==1?"merger_optimize_step(builder,1);":"merger_optimize_status(builder);";
    REQUIRE(snprintf(source,sizeof source,"%sdrop(held);",first)>0&&ready(f,source,e));int descriptors[2]{};
    REQUIRE(!pipe(descriptors)&&!close(descriptors[0]));const auto previous=signal(SIGPIPE,SIG_IGN);REQUIRE(previous!=SIG_ERR);
    FILE* sink=fdopen(descriptors[1],"w");REQUIRE(sink&&!setvbuf(sink,nullptr,_IONBF,0));
    CHECK(!f.dispatch(w,sink,d,e)&&e.code==errc::io&&d.committed_commands==uint64_t(variant!=2));fclose(sink);signal(SIGPIPE,previous);
    status s{};REQUIRE(w.inspect_merger_random(h,s,e));CHECK(s.initialized&&s.state.progress.next_iteration==uint64_t(variant==1?2:1)&&w.graph_view(held,e));
    sticky(f,w,main,h,variant!=2,e);
  }
  CHECK(!main.current()&&!parse.current());
}
void copied_context(const char* path) {
  memory_budget main{64*mib};error e{};
  {
    larch3::workspace w{main,options()};larch3::merger_handle h{};REQUIRE(open(w,path,h,e));
    larch3::random_run_options p{};p.total_iterations=10;p.rounds.source_bytes=p.rounds.tree_bytes=16*mib;
    p.rounds.max_alternatives=p.rounds.total_attempts=1;chunk r{};
    FILE* file=tmpfile();REQUIRE(file);char bytes[32768]{};
    REQUIRE(w.begin_merger_random(h,12,p,r,e));
    CHECK(larch3::write_merger_random_chunk_response(file,"begin",true,r)&&read(file,bytes,sizeof bytes)&&
      strstr(bytes,"merger_optimize_random_begin begin ")&&strstr(bytes,"total_iterations=10 first_iteration=0 patience=0"));fclose(file);
    REQUIRE(w.step_merger_random(h,2,r,e));status s{};REQUIRE(w.inspect_merger_random(h,s,e));file=tmpfile();REQUIRE(file);
    CHECK(larch3::write_merger_random_chunk_response(file,"copied",false,r)&&read(file,bytes,sizeof bytes)&&
      strstr(bytes,"max_iterations=2 total_iterations=10 first_iteration=1 patience=0")&&
      strstr(bytes,"merger_optimize_random_progress copied side=0 ")&&strstr(bytes,"merger_optimize_random_progress copied side=1 ")&&
      strstr(bytes,"merger_optimize_random_iteration copied index=0 iteration=1 sample_id=14")&&
      strstr(bytes,"merger_optimize_random_iteration copied index=1 iteration=2 sample_id=16"));fclose(file);
    file=tmpfile();REQUIRE(file);CHECK(!larch3::write_merger_random_chunk_response(file,"copied",true,r)&&ftell(file)==0);fclose(file);
    for(unsigned variant=0;variant<30;++variant) { auto bad=r;
      if(variant==0)bad.operation.total_iterations=0;if(variant==1)bad.operation.rounds.max_iterations=5;
      if(variant==2)bad.operation.rounds.patience=1;if(variant==3)++bad.start;if(variant==4)bad.first_iteration=0;
      if(variant==5)bad.before.initialized=false;if(variant==6)bad.before.next_iteration=0;if(variant==7)bad.before.failed=true;
      if(variant==8)++bad.before.public_add_attempts;if(variant==9)++bad.before.rng_draws;
      if(variant==10)++bad.after.next_iteration;if(variant==11)++bad.after.attempted_iterations;
      if(variant==12)++bad.after.completed_iterations;if(variant==13)++bad.after.attempted_pairs;
      if(variant==14)++bad.after.rejected_pairs;if(variant==15)++bad.after.public_add_attempts;
      if(variant==16)++bad.after.rng_draws;if(variant==17)++bad.after.final_rng_state;if(variant==18)++bad.after.initial_rng_state;
      if(variant==19)bad.work.iterations[0].iteration=0;if(variant==20)bad.work.iterations[0].sample_id=12;
      if(variant==21)++bad.work.last.sample_id;if(variant==22)bad.work.attempted_iterations=5;
      if(variant==23)bad.work.operation.source_bytes=0;if(variant==24)bad.after.failed=true;
      if(variant==25)++bad.before.final_rng_state;if(variant==26)++bad.work.initial_rng_state;
      if(variant==27)++bad.work.iterations[0].initial_rng_state;if(variant==28)++bad.work.iterations[1].initial_rng_state;
      if(variant==29)++bad.work.iterations[1].final_rng_state;
      file=tmpfile();REQUIRE(file);CHECK(!larch3::write_merger_random_chunk_response(file,"copied",false,bad)&&ftell(file)==0);fclose(file);
    }
    file=tmpfile();REQUIRE(file);CHECK(larch3::write_merger_random_status_response(file,"copied",s)&&read(file,bytes,sizeof bytes));fclose(file);
    unsigned lines{};for(const char* at=bytes;*at;++at)lines+=*at=='\n';CHECK(lines==2);
    for(unsigned variant=0;variant<8;++variant) { auto bad=s;auto& q=bad.state.progress;
      if(variant==0)bad.state.operation.total_iterations=0;if(variant==1)bad.state.operation.rounds.max_iterations=5;
      if(variant==2)++q.completed_iterations;if(variant==3)++q.public_add_attempts;if(variant==4)++q.baseline_added;
      if(variant==5)q.rng_draws=0;if(variant==6)++q.initial_rng_state;if(variant==7)bad.state.operation.rounds.sampling_domain=tree_sampling_domain(255);
      file=tmpfile();REQUIRE(file);CHECK(!larch3::write_merger_random_status_response(file,"copied",bad)&&ftell(file)==0);fclose(file);
    }
    // Use the actual native overflow report; preserve its legitimate MAX marker and exact local work.
    auto cursor=s.state;p=cursor.operation;p.rounds.max_iterations=1;cursor.progress.rng_draws=__UINT64_MAX__-1;
    REQUIRE(!w.collect_merger_random_chunk(h,12,p,cursor,r,e)&&r.admitted&&r.problem==errc::overflow&&r.work.completed&&r.work.rng_draws==2);
    file=tmpfile();REQUIRE(file);CHECK(larch3::write_merger_random_chunk_response(file,"overflow",false,r)&&read(file,bytes,sizeof bytes));fclose(file);
    for(unsigned variant=0;variant<3;++variant) { auto bad=r;
      if(variant==0)--bad.after.rng_draws;if(variant==1)bad.after.failed=false;if(variant==2)bad.problem=errc::none;
      file=tmpfile();REQUIRE(file);CHECK(!larch3::write_merger_random_chunk_response(file,"overflow",false,bad)&&ftell(file)==0);fclose(file);
    }
    larch3::random_run_state fresh{};p.rounds.source_bytes=__UINT64_MAX__;
    REQUIRE(!w.collect_merger_random_chunk(h,12,p,fresh,r,e)&&!r.admitted&&r.problem==errc::overflow);
    file=tmpfile();REQUIRE(file);CHECK(larch3::write_merger_random_chunk_response(file,"cheap",true,r)&&read(file,bytes,sizeof bytes));fclose(file);
    auto outside=r;outside.first_iteration=outside.operation.total_iterations+1;
    file=tmpfile();REQUIRE(file); // The step label isolates the unadmitted TOTAL bound from begin-label validation.
    CHECK(!larch3::write_merger_random_chunk_response(file,"cheap",false,outside)&&ftell(file)==0);fclose(file);
    for(unsigned variant=0;variant<3;++variant) { auto bad=r;
      if(variant==0)bad.work.generated=1;if(variant==1)bad.work.initial_rng_state=1;if(variant==2)bad.work.objective_observed=true;
      file=tmpfile();REQUIRE(file);CHECK(!larch3::write_merger_random_chunk_response(file,"cheap",true,bad)&&ftell(file)==0);fclose(file);
    }
  }
  CHECK(!main.current());
}
void legacy_bytes() {
  larch3::resident_merger_optimize_status_report r{};r.handle={7,reinterpret_cast<const larch3::workspace*>(&r)};r.initialized=r.ready=r.usable=true;
  r.state.start=12;r.state.count=1;r.state.operation.total_iterations=6;r.state.operation.rounds.patience=10;
  auto& p=r.state.progress;p.initialized=p.objective_observed=true;p.next_iteration=p.attempted_iterations=p.completed_iterations=1;
  p.best_observed_objective=p.public_add_attempts=1;
  constexpr char expected[]=
    "merger_optimize_status copied builder_generation=7 initialized=1 stale=0 ready=1 usable=1 start=12 count=1\n"
    "optimizer_progress copied initialized=1 next_iteration=1 total_iterations=6 terminal=0 failed=0 objective_observed=1 best_objective=1 idle_iterations=0 patience=10 patience_triggered=0 iteration_limit_reached=0 pending_resume=0 attempted_iterations=1 completed_iterations=1 public_add_attempts=1 scan_lanes=1\n";
  FILE* file=tmpfile();REQUIRE(file);char bytes[4096]{};
  CHECK(larch3::write_merger_optimize_status_response(file,"copied",r)&&read(file,bytes,sizeof bytes)&&!strcmp(bytes,expected));fclose(file);
}
} // namespace

int main() {
  grammar_roles();numeric_order(1);numeric_order(4);legacy_bytes();
  char directory[]="/tmp/ogi-random-cursor-script-XXXXXX";if(!mkdtemp(directory))return 1;char paths[2][512]{};
  snprintf(paths[0],sizeof paths[0],"%s/two.pb",directory);snprintf(paths[1],sizeof paths[1],"%s/choice.pb",directory);
  { memory_budget source{32*mib},writer{8*mib};graph g{};error e{};
    if(!fc::emit(two_leaf(),g,{.memory=&source},e)||!save_native(g,paths[0],writer,e))return 1; }
  { memory_budget source{64*mib},writer{8*mib};graph g{};error e{};
    if(!ac::ct::emit(g,{.memory=&source},e)||!save_native(g,paths[1],writer,e))return 1; }
  route_and_preserve(paths[0]);admitted_failure(paths[0],false);admitted_failure(paths[1],true);copied_context(paths[0]);
  for(unsigned variant=0;variant<3;++variant)epipe_once(paths[0],variant);
  for(auto path:paths)CHECK(!unlink(path));CHECK(!rmdir(directory));
  if(!failures)puts("random cursor script guards pass: exact kind64 grammar, TOTAL/P0 windows, generic owner routing, copied global arithmetic and once-only failed/EPIPE cursors");
  return failures?1:0;
}
