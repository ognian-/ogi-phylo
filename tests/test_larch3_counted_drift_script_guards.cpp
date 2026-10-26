#include "collect_all_fixture.hpp"
#include "fitch_fixture.hpp"
#include "../src/larch3_grammar.hpp"
#include <ogi_phylo/larch3.hpp>
#include <ogi_phylo/save_native.hpp>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
using namespace ogi_phylo;
namespace ac=all_collect_test;namespace fc=final_context_test;namespace gd=larch3::grammar_detail;namespace grammar=ckit::grammar;
namespace {
constexpr uint64_t mib=uint64_t{1}<<20;using status=larch3::resident_merger_optimize_status_report;
int failures{};void check(bool v,int line){if(!v){fprintf(stderr,"counted drift script guard at %d\n",line);++failures;}}
#define CHECK(v) check(bool(v),__LINE__)
#define REQUIRE(v) do{if(!(v)){check(false,__LINE__);return;}}while(false)
template<class T>struct saved{unsigned char bytes[sizeof(T)]{};explicit saved(const T& v){memcpy(bytes,&v,sizeof v);}bool matches(const T& v)const{return !memcmp(bytes,&v,sizeof v);}};
struct ledger{uint64_t current,peak,allocations,copies,scratch,scratch_peak;};
ledger observe(const memory_budget& m){return {m.current(),m.peak(),m.allocation_count(),m.tracked_copy_bytes(),m.scratch_current(),m.scratch_peak()};}
bool same(ledger a,ledger b){return a.current==b.current&&a.peak==b.peak&&a.allocations==b.allocations&&a.copies==b.copies&&a.scratch==b.scratch&&a.scratch_peak==b.scratch_peak;}
byte_view text(const char* s){return {reinterpret_cast<const uint8_t*>(s),strlen(s)};}
larch3::workspace_options options(bool poison=false){larch3::workspace_options o{};o.storage=storage_backend::cdra;o.workers=4;o.aggregate_bytes=1024*mib;o.max_nodes=poison?14:128;o.max_edges=512;
  o.merge_bytes=32*mib;o.controller_bytes=o.output_bytes=16*mib;o.working_bytes=o.seed_bytes=o.score_bytes=8*mib;o.max_search_nodes=64;o.max_search_leaves=8;o.tile_sites=2;return o;}
bool ready(larch3::command_frontend& f,const char* source,error& e){return f.begin(text(source),e)&&f.refine(4,e)==larch3::parse_status::ready;}
bool command(char* out,size_t cap,const char* name,const char* const v[24],bool counted=true){const auto n=snprintf(out,cap,
  "merger_optimize_drift_begin(%s,%s,%s,%s,sampling(minimum,%s,%s),rounds(all_profitable,%s,%s,%s,%s,%s,execution(%s,%s,%s,%s,scoring(%s,%s,%s))),drift(walk_only,uniform,final,%s,%s,%s,%s,%s,%s)%s%s);",
  name,v[0],v[1],v[2],v[3],v[4],v[5],v[6],v[7],v[8],v[9],v[10],v[11],v[12],v[13],v[14],v[15],v[16],v[17],v[18],v[19],v[20],v[21],v[22],counted?",":"",counted?v[23]:"");return n>0&&size_t(n)<cap;}
struct probe{grammar::status outer{},sampling{},rounds{},drift{};gd::optimize_session_command_syntax command{};gd::optimize_sampling_syntax source{};gd::optimize_rounds_syntax ladder{};gd::optimize_drift_syntax policy{};};
void syntax_rule(ckit::context& c,ckit::delta&,void* opaque)noexcept{auto& p=*static_cast<probe*>(opaque);size_t end=c.token_count();while(end&&c.token_at(end-1).kind==ckit::token_kind::newline)--end;
  if(end&&ckit::equal(c.text(c.token_at(end-1)),ckit::literal(";")))--end;p.outer=gd::recognize_optimize_session_command(c,0,end,p.command);
  if(p.outer==grammar::status::matched){p.sampling=gd::recognize_optimize_sampling(c,p.command.sampling_range,p.command.outer.wrapper,p.source);p.rounds=gd::recognize_optimize_rounds(c,p.command.rounds_range,p.command.outer.wrapper,p.ladder);
    if(p.command.drift_range.present)p.drift=gd::recognize_optimize_drift(c,p.command.drift_range,p.command.outer.wrapper,p.policy);}}
void captures_and_edits(){const char* source="merger_optimize_drift_begin(builder,1979,12,0,sampling(minimum,16777216,16777216),rounds(3,1,1,64,0),drift(walk_only,uniform,final,1,64,2718,1000,1000000,1),2+2);";
  ckit::options o{};o.budget.source_bytes=4096;o.budget.regions=16;o.budget.tokens=256;o.budget.facts=128;o.budget.rules=1;ckit::graph g{o};probe p{};uint32_t id{};
  REQUIRE(g.valid()&&g.add_rule({0x636f756e74647267ULL,syntax_rule,&p},&id)==ckit::result::ok&&g.set_source(ckit::literal(source))==ckit::result::ok);
  const auto refine=[&](){ckit::delta d;return g.prepare(id,g.region(0).handle,d)==ckit::result::ok&&g.commit(d)==ckit::result::ok;};REQUIRE(refine());
  CHECK(p.outer==grammar::status::matched&&p.sampling==grammar::status::matched&&p.rounds==grammar::status::matched&&p.drift==grammar::status::matched&&p.command.kind==62&&
    p.command.candidates==(uint64_t{1}<<61)&&p.command.outer.count==8&&p.policy.inner.count==9&&p.command.count_range.present&&p.command.count_range.begin==53&&p.command.count_range.end==56&&
    p.command.count_range.begin==p.command.outer.ranges[7].begin);
  constexpr size_t starts[]{4,6,8,14,16,21,23,25,27,29,40,42,44,46,48,50};for(unsigned i=0;i<16;++i){const auto r=i<3?p.command.expressions[i]:i<5?p.source.expressions[i-3]:i<10?p.ladder.expressions[i-5]:p.policy.expressions[i-10];CHECK(r.present&&r.begin==starts[i]&&r.end==r.begin+1);}
  const auto rule=gd::optimize_session_count_numeric_rule();CHECK(rule.word==15&&rule.minimum==1&&rule.maximum==4);
  const auto at=size_t(strstr(source,",2+2);")-source)+1;REQUIRE(g.replace(at,3,ckit::literal("4"))==ckit::result::ok&&refine());CHECK(p.command.outer.count==8&&p.command.count_range.end==54);
  REQUIRE(g.replace(at-1,2,ckit::literal(""))==ckit::result::ok&&refine());CHECK(p.command.outer.count==7&&!p.command.count_range.present);
  p={};REQUIRE(g.set_source(ckit::literal("merger_optimize_begin(builder,1979,12,0,sampling(minimum,16777216,16777216),rounds(3,1,1,64,0),3);"))==ckit::result::ok&&refine());
  CHECK(p.outer==grammar::status::matched&&p.command.kind==59&&p.command.candidates==(uint64_t{1}<<58)&&p.command.outer.count==7&&p.command.count_range.present&&!p.command.drift_range.present);}
void numeric_order(){memory_budget main{64*mib},parse{16*mib};error e{};
  {larch3::workspace w{main,options()};larch3::command_frontend f{parse};const char* v[24]{"1979","12","0","16777216","16777216","3","1","1","64","0","1","4","8388608","16777216","1","0","0","1","64","2718","1000","1000000","1","4"};char source[4096]{};size_t diagnostic_offset{};
    const auto reject=[&](const char* message,bool count_span=false){const auto before=observe(main);CHECK(f.begin(text(source),e)&&f.refine(4,e)==larch3::parse_status::invalid&&(!message||strstr(e.message,message))&&
      (!count_span||e.offset==size_t(strrchr(source,',')+1-source)));diagnostic_offset=e.offset;larch3::dispatch_result d{};CHECK(!f.dispatch(w,nullptr,d,e)&&!d.committed_commands&&!w.object_count()&&same(before,observe(main)));};
    for(unsigned i=0;i<24;++i){const auto old=v[i];v[i]="1+";REQUIRE(command(source,sizeof source,"builder",v));reject("expected unsigned integer");v[i]=old;}
    v[22]=v[23]="1+";REQUIRE(command(source,sizeof source,"builder",v));reject("expected unsigned integer");CHECK(diagnostic_offset>=size_t(strstr(source,"1+")-source)&&diagnostic_offset<size_t(strrchr(source,',')+1-source));v[22]="1";v[23]="4";
    char long_name[65]{};memset(long_name,'x',64);v[0]="1-2";REQUIRE(command(source,sizeof source,long_name,v));reject("object name exceeds 63 bytes");v[23]="1+";REQUIRE(command(source,sizeof source,long_name,v));reject("expected unsigned integer");v[0]="1979";v[23]="4";
    v[0]="unknown_seed";v[10]="unknown_scan";v[14]="unknown_pc";v[17]="unknown_steps";v[22]="unknown_attempts";v[23]="unknown_count";const unsigned roles[]{0,10,14,17,22,23};
    for(auto role:roles){REQUIRE(command(source,sizeof source,"builder",v));CHECK(f.begin(text(source),e)&&f.refine(4,e)==larch3::parse_status::invalid&&strstr(e.message,"unknown constant name")&&e.offset==size_t(strstr(source,v[role])-source));v[role]=role==0?"1979":role==23?"4":"1";}
    const char* counts[]{"0","5"};for(const auto count:counts){v[23]=count;REQUIRE(command(source,sizeof source,"builder",v));reject("COUNT",true);}v[23]="4";
    v[1]="0";v[5]="4611686018427387903";REQUIRE(command(source,sizeof source,"builder",v));reject("START + TOTAL * (STAGES + ATTEMPTS) * COUNT",true);
    v[5]="3074457345618258602";v[7]="2";v[22]="4";v[23]="2";REQUIRE(command(source,sizeof source,"builder",v));reject("START + TOTAL * (STAGES + ATTEMPTS) * COUNT",true);
    v[5]="1";v[7]=v[22]="1";v[23]="4";v[1]="18446744073709551608";REQUIRE(command(source,sizeof source,"builder",v)&&ready(f,source,e));
    v[1]="18446744073709551609";REQUIRE(command(source,sizeof source,"builder",v));reject("START + TOTAL * (STAGES + ATTEMPTS) * COUNT",true);
    v[1]="12";v[23]="4,1";REQUIRE(command(source,sizeof source,"builder",v));reject(nullptr);
  }CHECK(!main.current()&&!parse.current());}
fc::model constant(){fc::model m{};m.nodes=6;for(unsigned n=1;n<6;++n)m.state[n][0]=1;m.name[3]='c';m.name[4]='a';m.name[5]='b';
  fc::add(m,0,1,0,-0.0f);fc::add(m,1,2,0,2);fc::add(m,1,3,1,3);fc::add(m,2,4,0,4);fc::add(m,2,5,1,5);return m;}
ac::projection seed(){ac::projection p{};for(auto a:ac::base)p.add(a);p.finish();return p;}
bool open(larch3::workspace& w,const char* path,larch3::merger_handle& h,error& e){larch3::object_handle source{};larch3::resident_merger_begin_report r{};
  return w.load("source",path,source,e)&&w.begin_merger("builder",source,h,r,e)&&w.drop_graph(source,e);}
void unchanged(const status& a,const status& b){const saved old{a.state};CHECK(old.matches(b.state)&&a.current_revision==b.current_revision&&a.status.phase==b.status.phase&&a.status.nodes==b.status.nodes&&a.status.edges==b.status.edges);}
void compatibility_and_append(const char* path){memory_budget main{64*mib},parse{16*mib},scratch{16*mib};error e{};
  {larch3::workspace w{main,options()};larch3::merger_handle h{};REQUIRE(open(w,path,h,e));larch3::object_handle prior{};larch3::resident_merger_prepared_publish_report pub{};
    REQUIRE(w.publish_merger_prepared("prior",h,prior,pub,e));const auto* original=w.graph_view(prior,e);REQUIRE(original);fitch_test::frozen frozen{*original};larch3::command_frontend f{parse};larch3::dispatch_result d{};
    const char* old="merger_optimize_drift_begin(builder,1979,12,0,sampling(minimum,16777216,16777216),rounds(3,1,1,64,0),drift(walk_only,uniform,final,1,64,2718,1000,1000000,1));";
    REQUIRE(ready(f,old,e)&&f.dispatch(w,nullptr,d,e));status before{},after{};REQUIRE(w.inspect_merger_automatic(h,before,e));
    CHECK(d.committed_commands==1&&before.state.count==1&&before.state.progress.next_iteration==1&&before.state.progress.public_add_attempts==1&&before.state.operation.drift.enabled);
    const auto done=observe(main);CHECK(f.dispatch(w,nullptr,d,e)&&d.committed_commands==1&&same(done,observe(main)));REQUIRE(w.inspect_merger_automatic(h,after,e));unchanged(before,after);
    const char* prefix="const n=2;merger_optimize_drift_begin(builder,1979,12,0,sampling(minimum,16777216,16777216),rounds(all_profitable,3,1,1,64,0,execution(1,4,8388608,16777216,scoring(1,0,0))),drift(walk_only,uniform,final,1,64,2718,1000,1000000,1),n";
    const auto memory=observe(main);REQUIRE(f.begin(text(prefix),e));CHECK(f.refine(4,e)==larch3::parse_status::need_input&&same(memory,observe(main)));
    REQUIRE(f.append(text("+n"),e));CHECK(f.refine(4,e)==larch3::parse_status::need_input&&same(memory,observe(main)));
    REQUIRE(f.append(text(");"),e)&&f.refine(4,e)==larch3::parse_status::ready&&f.dispatch(w,nullptr,d,e)&&w.inspect_merger_automatic(h,after,e));
    CHECK(d.committed_commands==1&&after.state.count==4&&after.state.start==12&&after.state.operation.total_iterations==3&&after.state.operation.drift.enabled&&
      after.state.operation.drift.mode==larch3::automatic_drift_mode::walk_only&&after.state.operation.drift.max_attempts==1&&after.state.operation.rounds.radii.scoring.scan_lanes==1&&
      after.state.progress.next_iteration==1&&after.state.progress.public_add_attempts==4&&!after.state.progress.failed&&!after.stale&&frozen.unchanged(*original));
    const saved cursor{after.state};const auto committed=observe(main);CHECK(f.dispatch(w,nullptr,d,e)&&d.committed_commands==1&&same(committed,observe(main)));REQUIRE(w.inspect_merger_automatic(h,after,e));CHECK(cursor.matches(after.state));
    larch3::object_handle output{};larch3::resident_merger_retire_report owner{};REQUIRE(w.publish_merger_prepared("owned",h,output,pub,e)&&w.retire_merger(h,owner,e));const auto* g=w.graph_view(output,e);REQUIRE(g);
    CHECK(!owner.released.current_bytes&&frozen.unchanged(*original)&&fc::science(*g,constant(),scratch,e));
  }CHECK(!main.current()&&!parse.current()&&!scratch.current());}
void failure_or_epipe(const char* path,bool native_failure){memory_budget main{64*mib},parse{16*mib},scratch{16*mib};error e{};
  {larch3::workspace w{main,options(native_failure)};larch3::merger_handle h{};REQUIRE(open(w,path,h,e));larch3::object_handle held{},prior{};larch3::resident_merger_prepared_publish_report pub{};
    REQUIRE(w.load("held",path,held,e)&&w.publish_merger_prepared("prior",h,prior,pub,e));const auto* original=w.graph_view(prior,e);REQUIRE(original);fitch_test::frozen frozen{*original};
    const char* source="merger_optimize_drift_begin(builder,1979,12,0,sampling(minimum,16777216,16777216),rounds(all_profitable,3,1,1,64,0,execution(1,4,8388608,16777216)),drift(walk_only,uniform,final,1,64,2718,1000,1000000,1),4);drop(held);";
    larch3::command_frontend f{parse};larch3::dispatch_result d{};REQUIRE(ready(f,source,e));const auto current=main.current(),reserved=w.reserved_bytes();int descriptors[2]{};FILE* sink{};void(*previous)(int)=SIG_DFL;
    if(!native_failure){REQUIRE(!pipe(descriptors)&&!close(descriptors[0]));previous=signal(SIGPIPE,SIG_IGN);REQUIRE(previous!=SIG_ERR);sink=fdopen(descriptors[1],"w");REQUIRE(sink&&!setvbuf(sink,nullptr,_IONBF,0));}
    CHECK(!f.dispatch(w,sink,d,e)&&d.committed_commands==1&&e.code==(native_failure?errc::resource_limit:errc::io)&&main.current()==current&&w.reserved_bytes()==reserved&&w.graph_view(held,e));
    if(sink){fclose(sink);signal(SIGPIPE,previous);}status before{},after{};REQUIRE(w.inspect_merger_automatic(h,before,e));
    CHECK(before.initialized&&before.state.count==4&&before.state.operation.total_iterations==3&&before.state.operation.drift.enabled&&!before.stale&&before.ready==!native_failure&&before.usable==!native_failure&&
      before.state.progress.attempted_iterations==1&&before.state.progress.completed_iterations==uint64_t(!native_failure)&&before.state.progress.next_iteration==uint64_t(!native_failure)&&
      before.state.progress.public_add_attempts==(native_failure?9u:4u)&&before.state.progress.failed==native_failure&&before.state.progress.terminal==native_failure&&before.state.progress.objective_observed==!native_failure);
    if(native_failure)CHECK(before.status.phase==larch3::merger_phase::failed&&before.status.nodes==14&&before.status.edges==19);
    const auto committed=observe(main);CHECK(!f.dispatch(w,nullptr,d,e)&&d.committed_commands==1&&same(committed,observe(main))&&w.graph_view(held,e));REQUIRE(w.inspect_merger_automatic(h,after,e));unchanged(before,after);
    REQUIRE(w.drop_graph(held,e));larch3::object_handle output{};if(native_failure){larch3::resident_merger_publish_report denied{};CHECK(!w.publish_merger("poisoned",h,output,denied,e)&&!output.owner);}
    else REQUIRE(w.publish_merger_prepared("owned",h,output,pub,e));larch3::resident_merger_retire_report owner{};REQUIRE(w.retire_merger(h,owner,e));
    CHECK(!owner.released.current_bytes&&frozen.unchanged(*original));if(native_failure)CHECK(ac::science(*original,seed()));else{const auto* g=w.graph_view(output,e);REQUIRE(g);CHECK(fc::science(*g,constant(),scratch,e));}
  }CHECK(!main.current()&&!parse.current()&&!scratch.current());}
} // namespace
int main(){captures_and_edits();numeric_order();char directory[]="/tmp/ogi-counted-drift-guards-XXXXXX";if(!mkdtemp(directory))return 1;char paths[2][512]{};
  for(unsigned i=0;i<2;++i){snprintf(paths[i],sizeof paths[i],"%s/source%u.pb",directory,i);memory_budget memory{32*mib},writer{8*mib};graph g{};error e{};
    if(!(i?ac::ct::emit(g,{.memory=&memory},e):fc::emit(constant(),g,{.memory=&memory},e))||!save_native(g,paths[i],writer,e))return 1;}
  compatibility_and_append(paths[0]);failure_or_epipe(paths[1],true);failure_or_epipe(paths[0],false);for(auto path:paths)CHECK(!unlink(path));CHECK(!rmdir(directory));if(!failures)puts("counted drift script guards pass");return failures?1:0;}
