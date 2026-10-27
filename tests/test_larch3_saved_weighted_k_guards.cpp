#include "weighted_radii_fixture.hpp"
#include "../src/larch3_grammar.hpp"
#include "../src/larch3_resume_response.hpp"
#include <ogi_phylo/larch3.hpp>
#include <ogi_phylo/save_native.hpp>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
using namespace ogi_phylo;
namespace fc=final_context_test;namespace wr=weighted_radii_test;namespace gd=larch3::grammar_detail;namespace grammar=ckit::grammar;
namespace {
constexpr uint64_t mib=uint64_t{1}<<20;
int failures{};void check(bool value,int line){if(!value){fprintf(stderr,"saved weighted K guard at %d\n",line);++failures;}}
#define CHECK(v) check(bool(v),__LINE__)
#define REQUIRE(v) do{if(!(v)){check(false,__LINE__);return;}}while(false)
template<class T>struct saved{unsigned char bytes[sizeof(T)]{};explicit saved(const T& value){memcpy(bytes,&value,sizeof value);}bool matches(const T& value)const{return !memcmp(bytes,&value,sizeof value);}};
byte_view text(const char* value){return {reinterpret_cast<const uint8_t*>(value),strlen(value)};}
fc::model star(){fc::model m{};m.nodes=10;fc::add(m,0,1,0,-0.0f);for(unsigned i=0;i<8;++i){m.name[2+i]=uint8_t('a'+i);m.state[2+i][0]=uint8_t(i/2);fc::add(m,1,2+i,i,float(i+2));}return m;}
larch3::workspace_options options(bool poison=false){larch3::workspace_options o{};o.workers=4;o.storage=storage_backend::cdra;o.aggregate_bytes=768*mib;o.max_nodes=poison?14:128;o.max_edges=512;
  o.merge_bytes=32*mib;o.controller_bytes=o.output_bytes=16*mib;o.working_bytes=o.seed_bytes=o.score_bytes=8*mib;o.max_search_nodes=64;o.max_search_leaves=8;o.tile_sites=2;return o;}
bool open(larch3::workspace& w,const char* path,larch3::merger_handle& h,error& e){larch3::object_handle g{};larch3::resident_merger_begin_report r{};
  return w.load("source",path,g,e)&&w.begin_merger("builder",g,h,r,e)&&w.drop_graph(g,e);}
bool ready(larch3::command_frontend& f,const char* command,error& e){return f.begin(text(command),e)&&f.refine(4,e)==larch3::parse_status::ready;}
bool command(char* out,size_t size,const char* name,const char* const v[19],const char* selector=""){
  const int n=snprintf(out,size,"merger_optimize_begin(%s,%s,%s,%s,sampling(minimum,%s,%s),rounds(%s%s%s,%s,%s,%s,%s,execution(%s,%s,%s,%s,scoring(%s,%s,%s)),%s),%s);",
    name,v[0],v[1],v[2],v[3],v[4],selector,*selector?",":"",v[5],v[6],v[7],v[8],v[9],v[10],v[11],v[12],v[13],v[14],v[15],v[16],v[17],v[18]);return n>0&&size_t(n)<size;}
struct probe{grammar::status outer{},rounds{},execution{},scoring{},legacy{},wrong{};gd::optimize_session_command_syntax session{};gd::optimize_rounds_syntax ladder{};gd::optimize_execution_syntax policy{};gd::optimize_scoring_syntax costs{};};
void syntax_rule(ckit::context& c,ckit::delta&,void* opaque)noexcept{auto& p=*static_cast<probe*>(opaque);size_t end=c.token_count();while(end&&c.token_at(end-1).kind==ckit::token_kind::newline)--end;
  if(end&&ckit::equal(c.text(c.token_at(end-1)),ckit::literal(";")))--end;p.outer=gd::recognize_optimize_session_command(c,0,end,p.session);if(p.outer!=grammar::status::matched)return;
  p.rounds=gd::recognize_optimize_rounds(c,p.session.rounds_range,p.session.outer.wrapper,p.ladder,true);gd::optimize_rounds_syntax legacy{};
  p.legacy=gd::recognize_optimize_rounds(c,p.session.rounds_range,p.session.outer.wrapper,legacy);if(p.rounds!=grammar::status::matched)return;
  p.execution=gd::recognize_optimize_execution(c,p.ladder.execution_range,p.ladder.inner.wrapper,p.policy);if(p.execution!=grammar::status::matched)return;
  p.scoring=gd::recognize_optimize_scoring(c,p.policy.scoring_range,p.policy.inner.wrapper,p.costs);gd::optimize_execution_syntax wrong{};
  p.wrong=gd::recognize_optimize_execution(c,p.ladder.execution_range,p.session.outer.wrapper,wrong);}
void ranges(){const char* selectors[]{"","all_profitable","exhaustive_weighted"};const char* v[19]{"1979","12","0","16777216","16777216","3","0","1","64","0","1","1","0","0","0","0","0","50","1"};
  for(unsigned which=0;which<3;++which){char source[4096]{};REQUIRE(command(source,sizeof source,"builder",v,selectors[which]));ckit::options o{};o.budget.source_bytes=4096;o.budget.regions=16;o.budget.tokens=256;o.budget.facts=128;o.budget.rules=1;
    probe p{};ckit::graph graph{o};uint32_t id{};REQUIRE(graph.valid()&&graph.add_rule({0x73617665646b6775ULL,syntax_rule,&p},&id)==ckit::result::ok&&graph.set_source(ckit::literal(source))==ckit::result::ok);
    ckit::delta d;REQUIRE(graph.prepare(id,graph.region(0).handle,d)==ckit::result::ok&&graph.commit(d)==ckit::result::ok);const auto offset=which?2u:0u;
    CHECK(p.outer==grammar::status::matched&&p.session.kind==59&&p.session.candidates==(uint64_t{1}<<58)&&p.session.outer.count==7&&p.rounds==grammar::status::matched&&p.execution==grammar::status::matched&&p.scoring==grammar::status::matched&&
      p.legacy==grammar::status::native_error&&p.wrong==grammar::status::native_error&&p.ladder.inner.count==7+bool(which)&&p.ladder.ranked_k_range.present&&p.ladder.ranked_k_range.begin==51+offset&&p.ladder.ranked_k_range.end==52+offset&&
      p.ladder.execution_range.begin==31+offset&&p.session.count_range.begin==54+offset&&p.session.count_range.end==55+offset);
    CHECK(p.ladder.move_policy==(which==0?gd::optimize_move_policy::weighted_best:which==1?gd::optimize_move_policy::all_profitable:gd::optimize_move_policy::exhaustive_weighted));
    const auto rule=gd::optimize_session_k_numeric_rule();CHECK(rule.word==6&&rule.minimum==1&&rule.maximum==50&&gd::optimize_session_numeric_rule(9).word==5);
  }}
void numeric(){memory_budget main{64*mib},parse{16*mib};error e{};{larch3::workspace w{main,options()};larch3::command_frontend f{parse};char source[4096]{};
  const char* v[19]{"1979","12","0","16777216","16777216","3","0","1","64","0","1","1","0","0","0","0","0","50","1"};
  uint64_t refinement_offset{};
  const auto reject=[&](const char* message,bool at_k=false){const auto current=main.current(),allocations=main.allocation_count();CHECK(f.begin(text(source),e)&&f.refine(4,e)==larch3::parse_status::invalid&&(!message||strstr(e.message,message)));
    refinement_offset=e.offset;if(at_k){const auto* at=strstr(source,")),");CHECK(at&&e.offset==size_t(at+3-source));}larch3::dispatch_result d{};CHECK(!f.dispatch(w,nullptr,d,e)&&e.code==errc::malformed&&!e.offset&&!d.committed_commands&&!w.object_count()&&main.current()==current&&main.allocation_count()==allocations);};
  for(unsigned i=0;i<19;++i){const auto old=v[i];v[i]="1+";REQUIRE(command(source,sizeof source,"builder",v));reject("expected unsigned integer");v[i]=old;}
  char long_name[65]{};memset(long_name,'x',64);v[0]="0-1";REQUIRE(command(source,sizeof source,long_name,v));reject("object name exceeds 63 bytes");
  v[17]="1+";REQUIRE(command(source,sizeof source,long_name,v));reject("expected unsigned integer");v[0]="1979";v[17]="50";
  constexpr unsigned roles[]{0,10,14,17,18};const char* missing[]{"unknown_seed","unknown_scan","unknown_pc","unknown_k","unknown_count"};
  for(unsigned i=0;i<5;++i)v[roles[i]]=missing[i];for(unsigned i=0;i<5;++i){REQUIRE(command(source,sizeof source,"builder",v));reject("unknown constant name");CHECK(refinement_offset==size_t(strstr(source,missing[i])-source));v[roles[i]]=i==0?"1979":i==3?"50":i==4?"1":i==1?"1":"0";}
  const char* bad_k[]{"0","51"};for(const auto* value:bad_k){v[17]=value;REQUIRE(command(source,sizeof source,"builder",v));reject("K must be 1..50",true);}v[17]="50";
  v[14]="1";REQUIRE(command(source,sizeof source,"builder",v,"all_profitable"));reject("ALL does not accept a ranked K override",true);v[14]="0";
  v[15]="1";v[16]="16777216";REQUIRE(command(source,sizeof source,"builder",v,"exhaustive_weighted")&&ready(f,source,e));v[15]=v[16]="0";
  v[2]="2";v[9]="2";REQUIRE(command(source,sizeof source,"builder",v)&&ready(f,source,e));v[2]=v[9]="0";
  char cap[32]{};const auto bound=__SIZE_MAX__/(2*sizeof(uint64_t))/64;snprintf(cap,sizeof cap,"%llu",static_cast<unsigned long long>((bound-1)/2));v[7]="64";v[8]=cap;v[17]="1";
  REQUIRE(command(source,sizeof source,"builder",v)&&ready(f,source,e));v[17]="2";REQUIRE(command(source,sizeof source,"builder",v));reject("optimizer K history/journal plan",true);v[7]="1";v[8]="64";v[17]="50";
  v[18]="5";REQUIRE(command(source,sizeof source,"builder",v));reject("COUNT must be 1..4");v[18]="1";
  REQUIRE(command(source,sizeof source,"builder",v));char alias[4608]{};REQUIRE(snprintf(alias,sizeof alias,"const execution=25+25;%s",source)>0&&ready(f,alias,e));
  v[17]="execution";REQUIRE(command(source,sizeof source,"builder",v)&&snprintf(alias,sizeof alias,"const execution=25+25;%s",source)>0&&ready(f,alias,e));v[17]="later";
  REQUIRE(command(source,sizeof source,"builder",v));const auto used=strlen(source);REQUIRE(snprintf(source+used,sizeof source-used,"const later=50;")>0);reject("unknown constant name",true);
  const char* excluded[]{"merger_optimize_begin(builder,1979,12,0,sampling(minimum,16777216,16777216),rounds(3,0,1,64,0,50));",
    "merger_optimize(builder,1979,12,1,sampling(minimum,16777216,16777216),rounds(1,1,1,64,1,execution(1,1,0,0),50));",
    "merger_optimize_drift_begin(builder,1979,12,0,sampling(minimum,16777216,16777216),rounds(3,0,1,64,0,execution(1,1,0,0),50),drift(uniform,final,1,0,0,1000,1000000,1));"};
  for(const auto* value:excluded){snprintf(source,sizeof source,"%s",value);reject(nullptr);}
  const char* legacy[]{"merger_optimize_begin(builder,1979,12,0,sampling(minimum,16777216,16777216),rounds(3,0,1,64,0));",
    "merger_optimize_begin(builder,1979,12,0,sampling(minimum,16777216,16777216),rounds(3,0,1,64,0,execution(1,1,0,0)));",
    "merger_optimize_begin(builder,1979,12,0,sampling(minimum,16777216,16777216),rounds(all_profitable,3,0,1,64,0,execution(1,1,0,0)));"};for(const auto* value:legacy)CHECK(ready(f,value,e));
  }CHECK(!main.current()&&!parse.current());}
void effects(const char* path,bool poison){memory_budget main{64*mib},parse{16*mib},scratch{16*mib};error e{};
  {larch3::workspace w{main,options(poison)};larch3::merger_handle h{};REQUIRE(open(w,path,h,e));larch3::object_handle prior{};larch3::resident_merger_prepared_publish_report published{};
    REQUIRE(w.publish_merger_prepared("prior",h,prior,published,e));const auto* original=w.graph_view(prior,e);REQUIRE(original);fitch_test::frozen frozen{*original};larch3::command_frontend f{parse};
    REQUIRE(f.begin(text("const execution=25+25;merger_optimize_begin(builder,1979,12,0,sampling(minimum,16777216,16777216),rounds(3,0,1,64,0,execution(1,4,4194304,16777216,scoring(3,1,16777216)),"),e));
    CHECK(f.refine(4,e)==larch3::parse_status::need_input);REQUIRE(f.append(text("execution));drop(prior);"),e)&&f.refine(4,e)==larch3::parse_status::ready);
    int pipes[2]{};FILE* output{};decltype(signal(SIGPIPE,SIG_IGN)) handler=SIG_DFL;
    if(!poison){REQUIRE(!pipe(pipes)&&!close(pipes[0]));handler=signal(SIGPIPE,SIG_IGN);REQUIRE(handler!=SIG_ERR);output=fdopen(pipes[1],"w");REQUIRE(output&&!setvbuf(output,nullptr,_IONBF,0));}
    larch3::dispatch_result d{};CHECK(!f.dispatch(w,output,d,e)&&d.committed_commands==1&&e.code==(poison?errc::resource_limit:errc::io)&&w.object_count()==1&&frozen.unchanged(*original));
    if(output){fclose(output);signal(SIGPIPE,handler);}const auto code=e.code;const auto offset=e.offset;const auto current=main.current(),allocations=main.allocation_count(),copies=main.tracked_copy_bytes();
    CHECK(!f.dispatch(w,nullptr,d,e)&&d.committed_commands==1&&e.code==code&&e.offset==offset&&w.object_count()==1&&main.current()==current&&main.allocation_count()==allocations&&main.tracked_copy_bytes()==copies);
    larch3::resident_merger_optimize_status_report before{},after{};REQUIRE(w.inspect_merger_automatic(h,before,e));const auto& p=before.state.operation;
    CHECK(before.initialized&&!before.stale&&before.state.count==1&&before.state.start==12&&p.rounds.radii.scoring.max_moves==50&&p.rounds.radii.scoring.evaluation_lanes==4&&p.rounds.radii.scoring.scan_lanes==1&&
      p.rounds.selection.radius==2&&p.rounds.selection.switch_after==__UINT64_MAX__&&!p.drift.enabled&&before.state.progress.next_iteration==uint64_t(!poison)&&before.state.progress.failed==poison&&before.state.progress.terminal==poison&&
      before.state.progress.attempted_iterations==1&&before.state.progress.completed_iterations==uint64_t(!poison)&&before.state.progress.public_add_attempts==(poison?5u:7u));
    FILE* copied=tmpfile();REQUIRE(copied);CHECK(larch3::write_merger_optimize_status_response(copied,"copied",before));fclose(copied);
    const uint64_t invalid[]{0,51};for(const auto k:invalid){auto bad=before;bad.state.operation.rounds.radii.scoring.max_moves=k;copied=tmpfile();REQUIRE(copied);CHECK(!larch3::write_merger_optimize_status_response(copied,"copied",bad)&&ftell(copied)==0);fclose(copied);}
    if(!poison){auto state=before.state;state.operation.rounds.radii.scoring.max_moves=49;const saved old{state};const saved owned{before.state};larch3::resident_merger_auto_chunk_report r{};
      CHECK(!w.collect_merger_auto_chunk(h,12,1,p,state,r,e)&&!r.admitted&&e.code==errc::invalid_graph&&old.matches(state)&&!r.work.rounds.initial.snapshot.attempted&&
        main.current()==current&&main.allocation_count()==allocations&&main.tracked_copy_bytes()==copies);REQUIRE(w.inspect_merger_automatic(h,after,e));CHECK(owned.matches(after.state));}
    larch3::object_handle out{};if(poison){larch3::resident_merger_publish_report denied{};CHECK(!w.publish_merger("poisoned",h,out,denied,e)&&!out.owner&&denied.merge.graphs_added==5&&denied.merge.add_calls==6&&denied.merge.add_failures==1&&denied.merge.source_nodes==54&&denied.merge.source_edges==49);}
    else {REQUIRE(w.publish_merger_prepared("owned",h,out,published,e));CHECK(published.common.merge.graphs_added==8&&published.common.merge.source_nodes==86&&published.common.merge.source_edges==78&&!published.common.merge.add_failures);}
    larch3::resident_merger_retire_report retired{};REQUIRE(w.retire_merger(h,retired,e));CHECK(!retired.released.current_bytes&&frozen.unchanged(*original)&&wr::science(*original,star(),scratch,e,'h'));
    if(!poison){const auto* result=w.graph_view(out,e);REQUIRE(result);CHECK(result->nodes.size()==16&&result->edges.size()==39&&result->mutations.size()==21&&validate_semantics(*result,{.memory=&scratch},e)&&validate_semantics_dense(*result,{.memory=&scratch},e));}
  }CHECK(!main.current()&&!parse.current()&&!scratch.current());}
} // namespace
int main(){ranges();numeric();char directory[]="/tmp/ogi-saved-weighted-k-guards-XXXXXX";if(!mkdtemp(directory))return 1;char path[512]{};snprintf(path,sizeof path,"%s/star.pb",directory);
  {memory_budget memory{32*mib},writer{8*mib};graph g{};error e{};if(!fc::emit(star(),g,{.memory=&memory},e)||!save_native(g,path,writer,e))return 1;}
  effects(path,false);effects(path,true);CHECK(!unlink(path)&&!rmdir(directory));if(!failures)puts("saved ordinary ranked K guards pass");return failures?1:0;}
