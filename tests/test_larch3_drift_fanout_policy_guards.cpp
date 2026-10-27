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
constexpr uint64_t mib=uint64_t{1}<<20;using status=larch3::resident_merger_optimize_status_report;
int failures{};void check(bool value,int line){if(!value){fprintf(stderr,"drift fanout policy guard at %d\n",line);++failures;}}
#define CHECK(v) check(bool(v),__LINE__)
#define REQUIRE(v) do{if(!(v)){check(false,__LINE__);return;}}while(false)
template<class T>struct saved{unsigned char bytes[sizeof(T)]{};explicit saved(const T& value){memcpy(bytes,&value,sizeof value);}bool matches(const T& value)const{return !memcmp(bytes,&value,sizeof value);}};
byte_view text(const char* value){return {reinterpret_cast<const uint8_t*>(value),strlen(value)};}
fc::model star(){fc::model m{};m.nodes=10;fc::add(m,0,1,0,-0.0f);for(unsigned i=0;i<8;++i){m.name[2+i]=uint8_t('a'+i);m.state[2+i][0]=uint8_t(i/2);fc::add(m,1,2+i,i,float(i+2));}return m;}
larch3::workspace_options options(bool poison=false){larch3::workspace_options o{};o.workers=4;o.storage=storage_backend::cdra;o.aggregate_bytes=1024*mib;o.max_nodes=poison?18:128;o.max_edges=512;
  o.merge_bytes=32*mib;o.controller_bytes=o.output_bytes=16*mib;o.working_bytes=o.seed_bytes=o.score_bytes=8*mib;o.max_search_nodes=64;o.max_search_leaves=8;o.tile_sites=2;return o;}
bool open(larch3::workspace& w,const char* path,larch3::merger_handle& h,error& e){larch3::object_handle g{};larch3::resident_merger_begin_report r{};
  return w.load("source",path,g,e)&&w.begin_merger("builder",g,h,r,e)&&w.drop_graph(g,e);}
bool ready(larch3::command_frontend& f,const char* source,error& e){return f.begin(text(source),e)&&f.refine(4,e)==larch3::parse_status::ready;}
bool command(char* out,size_t size,const char* name,const char* const v[28],const char* emission="final",const char* wrapper="fanout"){
  const int n=snprintf(out,size,"merger_optimize_drift_begin(%s,%s,%s,%s,sampling(minimum_uniform,%s,%s),rounds(%s,%s,%s,%s,%s,execution(%s,%s,%s,%s,scoring(%s,%s,%s))),drift(uniform,%s,%s,%s,%s,%s,%s,%s,%s(%s,%s,%s,%s)),%s);",
    name,v[0],v[1],v[2],v[3],v[4],v[5],v[6],v[7],v[8],v[9],v[10],v[11],v[12],v[13],v[14],v[15],v[16],emission,v[17],v[18],v[19],v[20],v[21],v[22],wrapper,v[23],v[24],v[25],v[26],v[27]);return n>0&&size_t(n)<size;}
struct probe{grammar::status outer{},drift{},fanout{},wrong{};gd::optimize_session_command_syntax session{};gd::optimize_drift_syntax policy{};gd::optimize_drift_fanout_syntax search{};};
void syntax_rule(ckit::context& c,ckit::delta&,void* opaque)noexcept{auto& p=*static_cast<probe*>(opaque);size_t end=c.token_count();while(end&&c.token_at(end-1).kind==ckit::token_kind::newline)--end;
  if(end&&ckit::equal(c.text(c.token_at(end-1)),ckit::literal(";")))--end;p.outer=gd::recognize_optimize_session_command(c,0,end,p.session);if(p.outer!=grammar::status::matched)return;
  p.drift=gd::recognize_optimize_drift(c,p.session.drift_range,p.session.outer.wrapper,p.policy);if(p.drift!=grammar::status::matched||!p.policy.fanout_range.present)return;
  p.fanout=gd::recognize_optimize_drift_fanout(c,p.policy.fanout_range,p.policy.inner.wrapper,p.search);gd::optimize_drift_fanout_syntax wrong{};
  p.wrong=gd::recognize_optimize_drift_fanout(c,p.policy.fanout_range,p.session.outer.wrapper,wrong);}
void captures(){const char* v[28]{"1979","12","0","16777216","16777216","3","1","1","128","0","1","1","0","0","0","1","16777216","1","0","0","1000","1000000","1","6","4","4194304","16777216","1"};char source[4096]{};
  REQUIRE(command(source,sizeof source,"builder",v));ckit::options o{};o.budget.source_bytes=4096;o.budget.regions=16;o.budget.tokens=256;o.budget.facts=128;o.budget.rules=1;probe p{};ckit::graph graph{o};uint32_t id{};
  REQUIRE(graph.valid()&&graph.add_rule({0x647269667466616eULL,syntax_rule,&p},&id)==ckit::result::ok&&graph.set_source(ckit::literal(source))==ckit::result::ok);
  const auto refine=[&](){ckit::delta d;return graph.prepare(id,graph.region(0).handle,d)==ckit::result::ok&&graph.commit(d)==ckit::result::ok;};REQUIRE(refine());
  CHECK(p.outer==grammar::status::matched&&p.session.kind==62&&p.session.candidates==(uint64_t{1}<<61)&&p.session.outer.count==8&&p.drift==grammar::status::matched&&p.fanout==grammar::status::matched&&p.wrong==grammar::status::native_error&&
    p.policy.inner.count==9&&p.policy.mode==gd::optimize_drift_mode::walk_fanout&&p.policy.fanout_range.begin==70&&p.policy.fanout_range.end==80&&p.search.inner.count==4&&p.session.count_range.begin==82);
  for(unsigned i=0;i<4;++i){const auto range=p.search.expressions[i];const auto rule=gd::optimize_drift_fanout_numeric_rule(i);CHECK(range.present&&range.begin==72+2*i&&range.end==73+2*i&&rule.word==10+i&&
      rule.minimum==(i<2?1u:0u)&&rule.maximum==(i==0?50u:i==1?4u:__UINT64_MAX__));}
  const auto at=size_t(strstr(source,"fanout(6,")-source)+7;REQUIRE(graph.replace(at,1,ckit::literal("50"))==ckit::result::ok&&refine());CHECK(p.fanout==grammar::status::matched&&p.search.expressions[0].begin==72);
  p={};REQUIRE(graph.set_source(ckit::literal("merger_optimize_drift_begin(builder,1979,12,0,sampling(minimum,16777216,16777216),rounds(3,0,1,128,0),drift(walk_only,uniform,final,1,0,0,1000,1000000,1));"))==ckit::result::ok&&refine());
  CHECK(p.drift==grammar::status::matched&&p.policy.inner.count==9&&p.policy.mode==gd::optimize_drift_mode::walk_only&&!p.policy.fanout_range.present);
}
void numeric(){memory_budget main{64*mib},parse{16*mib};error e{};{larch3::workspace w{main,options()};larch3::command_frontend f{parse};char source[4096]{};uint64_t refinement_offset{};
  const char* v[28]{"1979","12","0","16777216","16777216","3","1","1","128","0","1","1","0","0","0","1","16777216","1","0","0","1000","1000000","1","6","4","4194304","16777216","1"};
  const auto reject=[&](const char* message,int fanout_role=-1){const auto current=main.current(),allocations=main.allocation_count();CHECK(f.begin(text(source),e)&&f.refine(4,e)==larch3::parse_status::invalid&&(!message||strstr(e.message,message)));refinement_offset=e.offset;
    if(fanout_role>=0){const auto* at=strstr(source,"fanout(");REQUIRE(at);at+=7;for(int i=0;i<fanout_role;++i){at=strchr(at,',');REQUIRE(at);++at;}CHECK(e.offset==size_t(at-source));}
    larch3::dispatch_result d{};CHECK(!f.dispatch(w,nullptr,d,e)&&e.code==errc::malformed&&!e.offset&&!d.committed_commands&&!w.object_count()&&main.current()==current&&main.allocation_count()==allocations);};
  for(unsigned i=0;i<28;++i){const auto old=v[i];v[i]="1+";REQUIRE(command(source,sizeof source,"builder",v));reject("expected unsigned integer");v[i]=old;}
  char long_name[65]{};memset(long_name,'x',64);v[0]="0-1";REQUIRE(command(source,sizeof source,long_name,v));reject("object name exceeds 63 bytes");v[26]="1+";REQUIRE(command(source,sizeof source,long_name,v));reject("expected unsigned integer");v[0]="1979";v[26]="16777216";
  constexpr unsigned roles[]{0,10,14,17,23,24,25,26,27};const char* missing[]{"unknown_seed","unknown_scan","unknown_pc","unknown_steps","unknown_k","unknown_b","unknown_work","unknown_output","unknown_count"};
  for(unsigned i=0;i<9;++i)v[roles[i]]=missing[i];for(unsigned i=0;i<9;++i){REQUIRE(command(source,sizeof source,"builder",v));reject("unknown constant name");CHECK(refinement_offset==size_t(strstr(source,missing[i])-source));
    v[roles[i]]=i==0?"1979":i==2?"0":i==4?"6":i==5?"4":i==6?"4194304":i==7?"16777216":"1";}
  const unsigned slots[]{23,23,24,24,25,26};const char* bad[]{"0","51","0","5","0","0"};const char* messages[]{"fanout K","fanout K","fanout B","fanout B","WORK","OUTPUT"};
  for(unsigned i=0;i<6;++i){const auto old=v[slots[i]];v[slots[i]]=bad[i];REQUIRE(command(source,sizeof source,"builder",v));reject(messages[i],int(slots[i]-23));v[slots[i]]=old;}
  REQUIRE(command(source,sizeof source,"builder",v,"checkpoints")&&ready(f,source,e));v[27]="5";REQUIRE(command(source,sizeof source,"builder",v));reject("COUNT");v[27]="1";
  v[25]="18446744073709551615";v[26]="2";REQUIRE(command(source,sizeof source,"builder",v));reject("LIMIT",3);
  v[24]="1";REQUIRE(command(source,sizeof source,"builder",v)&&ready(f,source,e));v[23]="50";v[25]=v[26]="0";REQUIRE(command(source,sizeof source,"builder",v,"checkpoints")&&ready(f,source,e));
  char cap[32]{};const auto bound=__SIZE_MAX__/(2*sizeof(uint64_t));snprintf(cap,sizeof cap,"%llu",static_cast<unsigned long long>((bound-63)/63));v[8]=cap;v[17]="62";v[23]="1";
  REQUIRE(command(source,sizeof source,"builder",v)&&ready(f,source,e));v[23]="50";REQUIRE(command(source,sizeof source,"builder",v));reject("history",0);v[8]="128";v[17]="1";v[23]="6";v[24]="4";v[25]="4194304";v[26]="16777216";
  const char* wrappers[]{"fanout_suffix","(fanout)","fanout+0"};for(const auto* wrapper:wrappers){REQUIRE(command(source,sizeof source,"builder",v,"final",wrapper));reject(nullptr);}
  const char* pure_extra="merger_optimize_drift_begin(builder,1979,12,0,sampling(minimum,16777216,16777216),rounds(3,0,1,128,0),drift(walk_only,uniform,final,1,0,0,1000,1000000,1,fanout(6,1,0,0)));";
  snprintf(source,sizeof source,"%s",pure_extra);reject(nullptr);
  }CHECK(!main.current()&&!parse.current());}
void defaults(const char* path){memory_budget main{64*mib},parse{16*mib};error e{};
  {larch3::workspace w{main,options()};larch3::merger_handle h{};REQUIRE(open(w,path,h,e));larch3::command_frontend f{parse};larch3::dispatch_result d{};
    REQUIRE(ready(f,"merger_optimize_drift_begin(builder,1979,12,0,sampling(minimum_uniform,16777216,16777216),rounds(3,0,1,128,0,execution(1,1,0,0,scoring(0,1,16777216))),drift(uniform,final,1,0,0,1000,1000000,1));",e)&&f.dispatch(w,nullptr,d,e));
    status observed{};REQUIRE(w.inspect_merger_automatic(h,observed,e));CHECK(d.committed_commands==1&&observed.state.progress.next_iteration==1&&observed.state.progress.public_add_attempts==1&&
      observed.state.operation.rounds.radii.scoring.max_moves==1&&observed.state.operation.drift.fanout.max_moves==1&&observed.state.operation.drift.materialization.lanes==1&&
      !observed.state.operation.drift.materialization.work_bytes&&!observed.state.operation.drift.materialization.output_bytes);
    larch3::resident_merger_retire_report retired{};REQUIRE(w.retire_merger(h,retired,e));CHECK(!retired.released.current_bytes);
  }CHECK(!main.current()&&!parse.current());}
void effects(const char* path,bool poison){memory_budget main{64*mib},parse{16*mib},scratch{16*mib};error e{};
  {larch3::workspace w{main,options(poison)};larch3::merger_handle h{};REQUIRE(open(w,path,h,e));larch3::object_handle prior{};larch3::resident_merger_prepared_publish_report published{};
    REQUIRE(w.publish_merger_prepared("prior",h,prior,published,e));const auto* original=w.graph_view(prior,e);REQUIRE(original);fitch_test::frozen frozen{*original};larch3::command_frontend f{parse};larch3::dispatch_result d{};
    REQUIRE(f.begin(text("const fanout=3+3;merger_optimize_drift_begin(builder,1979,12,0,sampling(minimum_uniform,16777216,16777216),rounds(3,1,1,128,0,execution(1,1,0,0,scoring(0,1,16777216))),drift(uniform,final,1,0,0,1000,1000000,1,fanout("),e));
    CHECK(f.refine(4,e)==larch3::parse_status::need_input);REQUIRE(f.append(text("fanout,4,4194304,16777216)));"),e)&&f.refine(4,e)==larch3::parse_status::ready&&f.dispatch(w,nullptr,d,e));
    status before{},after{};REQUIRE(w.inspect_merger_automatic(h,before,e));const auto& p=before.state.operation;const auto& policy=p.drift;
    CHECK(d.committed_commands==1&&before.state.progress.next_iteration==1&&before.state.progress.public_add_attempts==1&&p.rounds.radii.scoring.max_moves==1&&policy.enabled&&!policy.every_step&&
      policy.mode==larch3::automatic_drift_mode::walk_fanout&&policy.fanout.max_moves==6&&policy.fanout_radius==larch3::fanout_radius_policy::endpoint_depth&&policy.materialization.lanes==4&&
      policy.materialization.work_bytes==4*mib&&policy.materialization.output_bytes==16*mib);
    const saved owned{before.state};const auto current=main.current(),allocations=main.allocation_count(),copies=main.tracked_copy_bytes();
    for(unsigned i=0;i<4;++i){auto state=before.state;if(i==0)state.operation.drift.fanout.max_moves=5;if(i==1)state.operation.drift.materialization.lanes=3;if(i==2)++state.operation.drift.materialization.work_bytes;if(i==3)++state.operation.drift.materialization.output_bytes;const saved old{state};
      larch3::resident_merger_auto_chunk_report rejected{};CHECK(!w.collect_merger_auto_chunk(h,12,1,p,state,rejected,e)&&!rejected.admitted&&e.code==errc::invalid_graph&&old.matches(state)&&main.current()==current&&main.allocation_count()==allocations&&main.tracked_copy_bytes()==copies);}
    REQUIRE(w.inspect_merger_automatic(h,after,e));CHECK(owned.matches(after.state));FILE* copied=tmpfile();REQUIRE(copied);CHECK(larch3::write_merger_optimize_status_response(copied,"copied",after));fclose(copied);
    for(unsigned i=0;i<5;++i){auto bad=after;auto& q=bad.state.operation.drift;if(i==0)q.materialization.output_bytes=0;if(i==1)q.materialization.lanes=5;if(i==2)q.materialization.work_bytes=0;if(i==3){q.every_step=true;q.walk.max_steps=5;}if(i==4)bad.state.count=5;
      copied=tmpfile();REQUIRE(copied);CHECK(!larch3::write_merger_optimize_status_response(copied,"copied",bad)&&ftell(copied)==0);fclose(copied);}
    REQUIRE(ready(f,"merger_optimize_step(builder,1);drop(prior);",e));int pipes[2]{};FILE* output{};decltype(signal(SIGPIPE,SIG_IGN)) handler=SIG_DFL;
    if(!poison){REQUIRE(!pipe(pipes)&&!close(pipes[0]));handler=signal(SIGPIPE,SIG_IGN);REQUIRE(handler!=SIG_ERR);output=fdopen(pipes[1],"w");REQUIRE(output&&!setvbuf(output,nullptr,_IONBF,0));}
    CHECK(!f.dispatch(w,output,d,e)&&d.committed_commands==1&&e.code==(poison?errc::resource_limit:errc::io)&&w.object_count()==1&&frozen.unchanged(*original));if(output){fclose(output);signal(SIGPIPE,handler);}
    const auto code=e.code;const auto offset=e.offset;const auto live=main.current(),calls=main.allocation_count(),copied_bytes=main.tracked_copy_bytes();
    CHECK(!f.dispatch(w,nullptr,d,e)&&d.committed_commands==1&&e.code==code&&e.offset==offset&&w.object_count()==1&&main.current()==live&&main.allocation_count()==calls&&main.tracked_copy_bytes()==copied_bytes);
    REQUIRE(w.inspect_merger_automatic(h,after,e));CHECK(after.state.operation.drift.fanout.max_moves==6&&after.state.operation.drift.materialization.lanes==4&&after.state.progress.public_add_attempts==(poison?9u:10u)&&
      after.state.progress.failed==poison&&after.state.progress.terminal==poison&&!after.stale);
    if(!poison)CHECK(after.state.progress.next_iteration==2&&after.state.progress.pending_resume&&after.ready&&after.usable);
    larch3::object_handle out{};if(poison){larch3::resident_merger_publish_report denied{};CHECK(!w.publish_merger("poisoned",h,out,denied,e)&&!out.owner&&denied.merge.graphs_added==9&&denied.merge.add_calls==10&&denied.merge.add_failures==1&&denied.merge.source_nodes==98&&denied.merge.source_edges==89);}
    else {REQUIRE(w.publish_merger_prepared("owned",h,out,published,e));CHECK(published.common.merge.graphs_added==11&&published.common.merge.source_nodes==122&&published.common.merge.source_edges==111&&!published.common.merge.add_failures);}
    larch3::resident_merger_retire_report retired{};REQUIRE(w.retire_merger(h,retired,e));CHECK(!retired.released.current_bytes&&frozen.unchanged(*original)&&wr::science(*original,star(),scratch,e,'h'));
    if(!poison){const auto* g=w.graph_view(out,e);REQUIRE(g);CHECK(g->nodes.size()==20&&g->edges.size()==56&&g->mutations.size()==30&&validate_semantics(*g,{.memory=&scratch},e)&&validate_semantics_dense(*g,{.memory=&scratch},e));}
  }CHECK(!main.current()&&!parse.current()&&!scratch.current());}
} // namespace
int main(){captures();numeric();char directory[]="/tmp/ogi-drift-fanout-policy-guards-XXXXXX";if(!mkdtemp(directory))return 1;char path[512]{};snprintf(path,sizeof path,"%s/star.pb",directory);
  {memory_budget memory{32*mib},writer{8*mib};graph g{};error e{};if(!fc::emit(star(),g,{.memory=&memory},e)||!save_native(g,path,writer,e))return 1;}
  defaults(path);effects(path,false);effects(path,true);CHECK(!unlink(path)&&!rmdir(directory));if(!failures)puts("authored drift fanout policy guards pass");return failures?1:0;}
