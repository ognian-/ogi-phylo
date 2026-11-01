#include "automatic_rounds_drift_fixture.hpp"
#include "../src/larch3_grammar.hpp"
#include <ogi_phylo/larch3.hpp>
#include <ogi_phylo/save_native.hpp>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
using namespace ogi_phylo;
namespace dt=automatic_rounds_drift_test;namespace fc=final_context_test;
namespace g=ckit::grammar;namespace l=larch3::grammar_detail;
namespace {
constexpr uint64_t mib=uint64_t{1}<<20;int failures{};
void check(bool v,int line){if(!v){fprintf(stderr,"optimize command guard at %d\n",line);++failures;}}
#define CHECK(v) check(bool(v),__LINE__)
#define REQUIRE(v) do{if(!(v)){check(false,__LINE__);return;}}while(false)
byte_view text(const char* s){return {reinterpret_cast<const uint8_t*>(s),strlen(s)};}
bool ready(larch3::command_frontend& f,const char* s,error& e,uint32_t workers=4){return f.begin(text(s),e)&&f.refine(workers,e)==larch3::parse_status::ready;}
struct ledger{uint64_t current,peak,allocations,copies,scratch,scratch_peak;};
ledger observe(const memory_budget& m){return {m.current(),m.peak(),m.allocation_count(),m.tracked_copy_bytes(),m.scratch_current(),m.scratch_peak()};}
bool same(ledger a,ledger b){return a.current==b.current&&a.peak==b.peak&&a.allocations==b.allocations&&a.copies==b.copies&&a.scratch==b.scratch&&a.scratch_peak==b.scratch_peak;}
bool same(const larch3::merger_stats& a,const larch3::merger_stats& b){return a.phase==b.phase&&a.nodes==b.nodes&&a.edges==b.edges&&
  a.problem==b.problem&&a.problem_offset==b.problem_offset&&!memcmp(&a.merger,&b.merger,sizeof a.merger);}
merge_metrics counters(larch3::workspace& w,larch3::merger_handle h){larch3::resident_merger_prepared_add_report r{};error ignored{};
  // This rejected zero-input request copies the existing cumulative counters.
  // It does not interpret sources, start private work or change a poisoned owner.
  CHECK(!w.add_merger_prepared(h,nullptr,0,r,ignored)&&!r.count&&!r.added&&!r.unique_sources&&
    !r.batch.started&&!r.batch.submitted&&!r.batch.succeeded&&!r.batch.failed&&!r.batch.cancelled&&same(r.before,r.after));
  for(unsigned i=0;i<4;++i)CHECK(!r.inputs[i].attempted&&!r.inputs[i].added&&!r.imports[i].attempted&&!r.imports[i].added);
  return r.cumulative;}
larch3::workspace_options options(){larch3::workspace_options o{};o.storage=storage_backend::cdra;o.workers=4;o.aggregate_bytes=512*mib;
  o.merge_bytes=32*mib;o.controller_bytes=o.output_bytes=16*mib;o.working_bytes=o.seed_bytes=o.score_bytes=8*mib;
  o.max_nodes=256;o.max_edges=1024;o.max_search_nodes=256;o.max_search_leaves=256;return o;}
fc::model constant(){fc::model m{};m.nodes=6;for(unsigned n=1;n<6;++n)m.state[n][0]=1;m.name[3]='c';m.name[4]='a';m.name[5]='b';
  fc::add(m,0,1,0,-0.0f);fc::add(m,1,2,0,2);fc::add(m,1,3,1,3);fc::add(m,2,4,0,4);fc::add(m,2,5,1,5);return m;}
bool setup(larch3::workspace& w,const char* path,larch3::object_handle& base,larch3::merger_handle& h,error& e){larch3::resident_merger_begin_report r{};
  return w.load("base",path,base,e)&&w.begin_merger("builder",base,h,r,e);}
const char* simple="merger_optimize(builder,1979,12,1,sampling(minimum,16777216,16777216),rounds(1,1,1,64,1));";
void sticky(larch3::command_frontend& f,larch3::workspace& w,memory_budget& main,larch3::merger_handle h,uint64_t expected){error e{};larch3::dispatch_result r{};
  larch3::merger_stats before{},after{};REQUIRE(w.inspect_merger(h,before,e));const auto history=observe(main);
  CHECK(!f.dispatch(w,nullptr,r,e)&&r.committed_commands==expected&&same(history,observe(main)));
  REQUIRE(w.inspect_merger(h,after,e));CHECK(same(before,after));}
bool command(char* out,size_t cap,const char* name,const char* mode,const char* const n[10]){
  const int size=snprintf(out,cap,"merger_optimize(%s,%s,%s,%s,sampling(%s,%s,%s),rounds(%s,%s,%s,%s,%s));",
    name,n[0],n[1],n[2],mode,n[3],n[4],n[5],n[6],n[7],n[8],n[9]);return size>0&&size_t(size)<cap;}
void malformed(uint32_t workers){memory_budget main{64*mib},parse{16*mib};error e{};
  {larch3::workspace w{main,options()};larch3::command_frontend f{parse};
    const auto reject=[&](const char* source,const char* message){const auto before=observe(main);larch3::dispatch_result r{};
      CHECK(f.begin(text(source),e)&&f.refine(workers,e)==larch3::parse_status::invalid&&(!message||strstr(e.message,message)));
      CHECK(!f.dispatch(w,nullptr,r,e)&&!r.committed_commands&&same(before,observe(main))&&!w.object_count());};
    const char* valid[10]{"1979","12","1","16777216","16777216","1","1","1","64","1"};char source[4096]{};
    // Every original numeric range is certified before name admission/folding.
    for(unsigned i=0;i<10;++i){const auto* saved=valid[i];valid[i]="1+";REQUIRE(command(source,sizeof source,"builder","minimum",valid));reject(source,"expected unsigned integer");valid[i]=saved;}
    const char* cross[]{"merger_optimize(builder,1,12,1,rounds(minimum,16,16),sampling(1,1,1,64,1));",
      "merger_optimize(builder,1,12,1,sampling(minimum,16,16,1),rounds(1,1,1,64,1));",
      "merger_optimize(builder,1,12,1,sampling(minimum,16,16),rounds(1,1,1,64));",
      "merger_optimize(builder,1,12,1,sampling(minimum,16,16),rounds(1,1,1,64,1))(extra);",
      "merger_optimize(builder,1,12,1,sampling(unknown,16,16),rounds(1,1,1,64,1));",
      "merger_optimize(builder,1,12,1,sampling(minimum+1,16,16),rounds(1,1,1,64,1));",
      "merger_optimize(builder,1,12,1,sampling((minimum),16,16),rounds(1,1,1,64,1));"};
    for(auto item:cross)reject(item,nullptr);
    valid[0]="1-2";valid[9]="1+";REQUIRE(command(source,sizeof source,"builder","minimum",valid));reject(source,"expected unsigned integer");
    valid[9]="18446744073709551615+1";REQUIRE(command(source,sizeof source,"builder","minimum",valid));reject(source,"subtraction underflow");
    valid[0]="0*(18446744073709551615+1)";valid[9]="1";REQUIRE(command(source,sizeof source,"builder","minimum",valid));reject(source,"addition overflow");
    char long_name[65]{};memset(long_name,'n',64);valid[0]="1-2";REQUIRE(command(source,sizeof source,long_name,"minimum",valid));reject(source,"object name exceeds 63 bytes");
    valid[0]="1979";valid[9]="1+";REQUIRE(command(source,sizeof source,long_name,"minimum",valid));reject(source,"expected unsigned integer");valid[9]="1";
    valid[0]="later";REQUIRE(command(source,sizeof source,"builder","minimum",valid));const auto used=strlen(source);REQUIRE(snprintf(source+used,sizeof(source)-used,"const later=1;")>0);reject(source,"unknown constant name");
    REQUIRE(ready(f,"const bytes=16777216;",e,workers));valid[0]="1979";valid[3]="bytes";REQUIRE(command(source,sizeof source,"builder","minimum",valid));reject(source,"unknown constant name");
    valid[0]="1979";valid[3]="16777216";
    struct bad_number{unsigned index;const char* number;const char* message;};const bad_number bounds[]{
      {2,"0","COUNT must be 1..4"},{2,"5","COUNT must be 1..4"},{3,"0","SOURCE_BYTES must be positive"},{4,"0","TREE_BYTES must be positive"},
      {5,"0","ITERATIONS must be 1..4"},{5,"5","ITERATIONS must be 1..4"},{6,"0","PATIENCE must be 1..4"},{6,"5","PATIENCE must be 1..4"},
      {7,"0","STAGES must be 1..64"},{7,"65","STAGES must be 1..64"},{8,"0","PAIR_CAP must be positive"},{9,"0","K must be 1..50"},{9,"51","K must be 1..50"}};
    for(const auto& item:bounds){const auto* saved=valid[item.index];valid[item.index]=item.number;REQUIRE(command(source,sizeof source,"builder","minimum",valid));reject(source,item.message);valid[item.index]=saved;}
    valid[1]="18446744073709551615";valid[2]="2";REQUIRE(command(source,sizeof source,"builder","minimum",valid));reject(source,"START + COUNT - 1");
    valid[1]="18446744073709551614";valid[2]="1";valid[5]="2";valid[7]="2";REQUIRE(command(source,sizeof source,"builder","minimum",valid));reject(source,"START + ITERATIONS * STAGES * COUNT - 1");
    valid[1]="12";valid[5]=valid[7]="1";valid[8]="18446744073709551615";REQUIRE(command(source,sizeof source,"builder","minimum",valid));reject(source,"optimizer candidate/journal plan");valid[8]="64";
    size_t offset{};for(unsigned i=0;i<22;++i){const int size=i?snprintf(source+offset,sizeof(source)-offset,"const c%02u=c%02u+0;",i,i-1):snprintf(source+offset,sizeof(source)-offset,"const c00=1979;");
      REQUIRE(size>0&&size_t(size)<sizeof(source)-offset);offset+=size_t(size);}
    valid[0]="c21";REQUIRE(command(source+offset,sizeof(source)-offset,"builder","minimum",valid)&&ready(f,source,e,workers));const auto runs=f.metrics().rule_runs;
    CHECK(f.refine(workers,e)==larch3::parse_status::ready&&f.metrics().rule_runs==runs&&!w.object_count());
    REQUIRE(snprintf(source+offset,sizeof(source)-offset,"const c22=1;")>0);reject(source,"exceeds 22 constant declarations");
  }CHECK(!main.current()&&!parse.current());}
void held_boundary(const char* path,bool enough){memory_budget main{64*mib},parse{16*mib};auto o=options();o.aggregate_bytes=200*mib-!enough;error e{};
  {larch3::workspace w{main,o};larch3::object_handle base{};larch3::merger_handle h{};REQUIRE(setup(w,path,base,h,e));larch3::command_frontend f{parse};
    REQUIRE(ready(f,simple,e));const auto before=observe(main);larch3::dispatch_result r{};CHECK(f.dispatch(w,nullptr,r,e)==enough&&r.committed_commands==uint64_t(enough));
    larch3::merger_stats status{};REQUIRE(w.inspect_merger(h,status,e));const auto metrics=counters(w,h);CHECK(status.phase==larch3::merger_phase::ready&&metrics.graphs_added==1+uint64_t(enough)&&
      metrics.add_calls==1+uint64_t(enough)&&w.object_count()==1);
    if(!enough){CHECK(e.code==errc::resource_limit&&same(before,observe(main)));sticky(f,w,main,h,0);}
  }CHECK(!main.current()&&!parse.current());}
void full_slots_and_once(const char* path){memory_budget main{64*mib},parse{16*mib};auto o=options();o.aggregate_bytes=256*mib;error e{};
  {larch3::workspace w{main,o};larch3::object_handle base{};larch3::merger_handle h{};REQUIRE(setup(w,path,base,h,e));
    for(unsigned i=1;i<16;++i){char name[24]{};snprintf(name,sizeof name,"held%u",i);larch3::object_handle held{};REQUIRE(w.load(name,path,held,e));}
    larch3::command_frontend f{parse};larch3::dispatch_result r{};REQUIRE(ready(f,"merger_optimize(builder,1979,12,2,sampling(minimum,16777216,16777216),rounds(2,1,1,64,4));",e));
    REQUIRE(f.dispatch(w,nullptr,r,e));CHECK(r.committed_commands==1&&w.object_count()==16&&w.graph_view(base,e));larch3::merger_stats before{},after{};REQUIRE(w.inspect_merger(h,before,e));
    const auto metrics=counters(w,h);CHECK(before.phase==larch3::merger_phase::ready&&metrics.graphs_added==5&&metrics.add_calls==5);
    const auto history=observe(main);const auto runs=f.metrics().rule_runs;REQUIRE(f.refine(4,e)==larch3::parse_status::ready&&f.dispatch(w,nullptr,r,e)&&w.inspect_merger(h,after,e));
    CHECK(r.committed_commands==1&&runs==f.metrics().rule_runs&&same(history,observe(main))&&same(before,after));
  }CHECK(!main.current()&&!parse.current());}
void cheap_dispatch(const char* path,unsigned mode){memory_budget main{64*mib},parse{16*mib};auto o=options();ogi::stop_source stop{};o.cancellation=stop.get_token();error e{};
  {larch3::workspace w{main,o};larch3::object_handle base{};larch3::merger_handle h{};REQUIRE(setup(w,path,base,h,e));if(mode==0)REQUIRE(stop.request_stop());
    const char* source=mode==1?"merger_optimize(absent,1979,12,1,sampling(minimum,16777216,16777216),rounds(1,1,1,64,1));drop(base);":
      mode==2?"merger_optimize(builder,1979,12,1,sampling(minimum,18446744073709551615,16777216),rounds(1,1,1,64,1));drop(base);":simple;
    larch3::command_frontend f{parse};larch3::dispatch_result r{};REQUIRE(ready(f,source,e));larch3::merger_stats before{},after{};REQUIRE(w.inspect_merger(h,before,e));const auto history=observe(main);
    CHECK(!f.dispatch(w,nullptr,r,e)&&!r.committed_commands&&same(history,observe(main))&&w.graph_view(base,e));REQUIRE(w.inspect_merger(h,after,e));CHECK(same(before,after));sticky(f,w,main,h,0);
  }CHECK(!main.current()&&!parse.current());}
void private_quota(const char* path,bool tree){memory_budget main{64*mib},parse{16*mib};error e{};
  {larch3::workspace w{main,options()};larch3::object_handle base{};larch3::merger_handle h{};REQUIRE(setup(w,path,base,h,e));
    const char* source=tree?"merger_optimize(builder,1979,12,1,sampling(minimum,16777216,1),rounds(1,1,1,64,1));drop(base);":
      "merger_optimize(builder,1979,12,1,sampling(minimum,1,16777216),rounds(1,1,1,64,1));drop(base);";
    larch3::command_frontend f{parse};larch3::dispatch_result r{};REQUIRE(ready(f,source,e));CHECK(!f.dispatch(w,nullptr,r,e)&&e.code==errc::resource_limit&&!r.committed_commands&&w.graph_view(base,e));
    larch3::merger_stats status{};REQUIRE(w.inspect_merger(h,status,e));const auto metrics=counters(w,h);CHECK(status.phase==larch3::merger_phase::ready&&metrics.graphs_added==1&&metrics.add_calls==1);sticky(f,w,main,h,0);
  }CHECK(!main.current()&&!parse.current());}
void durable_failure(const char* path,bool poison){memory_budget main{64*mib},parse{16*mib},scratch{16*mib};auto o=options();if(poison)o.max_nodes=11;error e{};
  {larch3::workspace w{main,o};larch3::object_handle base{};larch3::merger_handle h{};REQUIRE(setup(w,path,base,h,e));larch3::object_handle prior{};
    larch3::resident_merger_prepared_publish_report p{};REQUIRE(w.publish_merger_prepared("prior",h,prior,p,e));const auto* old=w.graph_view(prior,e);REQUIRE(old);fitch_test::frozen frozen{*old};
    const char* source=poison?"merger_optimize(builder,1979,1,1,sampling(all_local,16777216,16777216),rounds(1,1,1,64,1));drop(base);":
      "merger_optimize(builder,1979,1,1,sampling(all_local,16777216,16777216),rounds(1,1,1,1,1));drop(base);";
    larch3::command_frontend f{parse};larch3::dispatch_result r{};REQUIRE(ready(f,source,e));
    // CURRENT rounds import alternatives before their baseline. CAP1 fails
    // before any import; a full11-node owner fails the actual added0 import.
    CHECK(!f.dispatch(w,nullptr,r,e)&&e.code==errc::resource_limit&&r.committed_commands==uint64_t(poison)&&w.graph_view(base,e)&&frozen.unchanged(*old));
    larch3::merger_stats status{};REQUIRE(w.inspect_merger(h,status,e));const auto metrics=counters(w,h);CHECK(metrics.add_calls==1+uint64_t(poison)&&metrics.graphs_added==1&&
      metrics.add_failures==uint64_t(poison)&&status.phase==(poison?larch3::merger_phase::failed:larch3::merger_phase::ready));sticky(f,w,main,h,uint64_t(poison));
    if(poison){REQUIRE(ready(f,simple,e));const auto before=observe(main);CHECK(!f.dispatch(w,nullptr,r,e)&&!r.committed_commands&&same(before,observe(main)));sticky(f,w,main,h,0);}
    REQUIRE(w.drop_graph(base,e));larch3::resident_merger_retire_report retired{};REQUIRE(w.retire_merger(h,retired,e));
    CHECK(frozen.unchanged(*old)&&validate_semantics(*old,{.memory=&scratch},e));
  }CHECK(!main.current()&&!parse.current()&&!scratch.current());}
void epipe(const char* path){memory_budget main{64*mib},parse{16*mib};error e{};
  {larch3::workspace w{main,options()};larch3::object_handle base{};larch3::merger_handle h{};REQUIRE(setup(w,path,base,h,e));
    larch3::command_frontend f{parse};larch3::dispatch_result r{};char source[512]{};REQUIRE(snprintf(source,sizeof source,"%sdrop(base);",simple)>0&&ready(f,source,e));
    int descriptors[2]{};REQUIRE(!pipe(descriptors));auto previous=signal(SIGPIPE,SIG_IGN);REQUIRE(previous!=SIG_ERR);REQUIRE(!close(descriptors[0]));FILE* sink=fdopen(descriptors[1],"w");REQUIRE(sink);
    REQUIRE(!setvbuf(sink,nullptr,_IONBF,0));CHECK(!f.dispatch(w,sink,r,e)&&e.code==errc::io&&r.committed_commands==1);fclose(sink);signal(SIGPIPE,previous);
    larch3::merger_stats status{};REQUIRE(w.inspect_merger(h,status,e));const auto metrics=counters(w,h);CHECK(metrics.graphs_added==2&&metrics.add_calls==2&&w.graph_view(base,e));sticky(f,w,main,h,1);
  }CHECK(!main.current()&&!parse.current());}
void need_input(const char* path){memory_budget main{64*mib},parse{16*mib};error e{};
  {larch3::workspace w{main,options()};larch3::object_handle base{};larch3::merger_handle h{};REQUIRE(setup(w,path,base,h,e));larch3::command_frontend f{parse};
    const auto before=observe(main);larch3::merger_stats initial{},after{};REQUIRE(w.inspect_merger(h,initial,e));
    REQUIRE(f.begin(text("merger_optimize(builder,1979,12,1,sampling(minimum,16777216,16777216),rounds(1,1,"),e));
    CHECK(f.refine(4,e)==larch3::parse_status::need_input&&same(before,observe(main)));larch3::dispatch_result r{};
    CHECK(!f.dispatch(w,nullptr,r,e)&&!r.committed_commands&&same(before,observe(main)));REQUIRE(w.inspect_merger(h,after,e));CHECK(same(initial,after));
    REQUIRE(f.append(text("1,64,1));"),e)&&f.refine(4,e)==larch3::parse_status::ready&&f.dispatch(w,nullptr,r,e));CHECK(r.committed_commands==1);
    REQUIRE(w.inspect_merger(h,initial,e));CHECK(counters(w,h).graphs_added==2);const auto history=observe(main);
    REQUIRE(f.dispatch(w,nullptr,r,e)&&w.inspect_merger(h,after,e));CHECK(r.committed_commands==1&&same(initial,after)&&same(history,observe(main)));
  }CHECK(!main.current()&&!parse.current());}
struct probe{bool meaning{};size_t bindings{1},extra_reads{};uint64_t calls{};g::status status{},sampling{},rounds{},wrong_parent{},swapped{};
  g::native_result result{g::native_result::ready};l::optimize_command_syntax outer{};l::optimize_sampling_syntax source{};l::optimize_rounds_syntax ladder{};};
ckit::options grammar_options(){ckit::options o{};o.budget.source_bytes=4096;o.budget.regions=16;o.budget.tokens=256;o.budget.facts=128;o.budget.rules=1;return o;}
ckit::region_handle find(const ckit::graph& graph,const char* name){for(size_t i=0;i<graph.region_count();++i){const auto at=graph.region(i).handle;
  if(ckit::equal(graph.token_text(graph.region_token(at,0)),ckit::literal(name)))return at;}return {};}
g::native_result leaf(ckit::context&,void* opaque,uint16_t action,const ckit::fact_value* inputs,size_t count,ckit::fact_value& out,ckit::diagnostic& d)noexcept{
  auto& p=*static_cast<probe*>(opaque);CHECK(action==0&&count==2&&inputs);++p.calls;out.words[14]=inputs[1].words[14]+9;
  if(p.result==g::native_result::error)memcpy(d.message,"optimize selected leaf",23);return p.result;}
void rule(ckit::context& c,ckit::delta& d,void* opaque)noexcept{auto& p=*static_cast<probe*>(opaque);
  if(!p.meaning){size_t end=c.token_count();while(end&&c.token_at(end-1).kind==ckit::token_kind::newline)--end;
    if(end&&ckit::equal(c.text(c.token_at(end-1)),ckit::literal(";")))--end;p.status=l::recognize_optimize_command(c,0,end,p.outer);
    if(p.status==g::status::matched){p.sampling=l::recognize_optimize_sampling(c,p.outer.sampling_range,p.outer.outer.wrapper,p.source);
      p.rounds=l::recognize_optimize_rounds(c,p.outer.rounds_range,p.outer.outer.wrapper,p.ladder);
      l::optimize_sampling_syntax invalid{};p.wrong_parent=l::recognize_optimize_sampling(c,p.outer.sampling_range,p.ladder.inner.wrapper,invalid);
      l::optimize_rounds_syntax swapped{};p.swapped=l::recognize_optimize_rounds(c,p.outer.sampling_range,p.outer.outer.wrapper,swapped);}return;}
  if(ckit::equal(c.text(c.token_at(0)),ckit::literal("prior")))return;
  for(size_t i=0;i<p.extra_reads;++i)c.read({},0x6f70746775617200ULL+i);ckit::region_handle prior{};
  for(size_t i=0;i<c.owner().region_count();++i){const auto at=c.owner().region(i).handle;if(at==c.subject().handle)break;prior=at;}
  const g::input_binding inputs[]{{c.subject().handle,true},{prior,bool(prior)}};
  p.status=g::apply(l::optimize_command_semantics(),{inputs,2,{},leaf,&p,p.bindings},c,d);}
uint32_t install(ckit::graph& graph,probe& p,const char* source){uint32_t id{};CHECK(graph.valid()&&graph.add_rule({0x6f70746775617264ULL,rule,&p},&id)==ckit::result::ok&&graph.set_source(ckit::literal(source))==ckit::result::ok);return id;}
void commit(ckit::graph& graph,uint32_t id,ckit::region_handle at){ckit::delta d;CHECK(graph.prepare(id,at,d)==ckit::result::ok&&graph.commit(d)==ckit::result::ok);}
ckit::fact_value value(){ckit::fact_value v{};for(unsigned i=0;i<16;++i)v.words[i]=100+i;v.words[0]=57;v.words[5]=4;v.words[13]=0;v.words[15]=1;return v;}
void syntax_and_meaning(){probe p{};ckit::graph graph{grammar_options()};auto id=install(graph,p,"merger_optimize(builder,1979,12,1,sampling(all_uniform,16777216,16777216),rounds(1,1,1,64,4));");const auto at=graph.region(0).handle;commit(graph,id,at);
  CHECK(p.status==g::status::matched&&p.sampling==g::status::matched&&p.rounds==g::status::matched&&p.wrong_parent==g::status::native_error&&p.swapped==g::status::native_error&&
    p.outer.candidates==(uint64_t{1}<<56)&&p.outer.outer.count==6&&p.source.inner.count==3&&p.ladder.inner.count==5&&p.source.mode==l::optimize_sampling_mode::all_uniform);
  const auto outer=graph.grammarlet(at,p.outer.outer.wrapper.index),sampling=graph.grammarlet(at,p.source.inner.wrapper.index),rounds=graph.grammarlet(at,p.ladder.inner.wrapper.index);
  CHECK(outer.closed&&outer.first_token==1&&outer.token_count==31&&sampling.closed&&sampling.first_token==11&&sampling.token_count==7&&
    rounds.closed&&rounds.first_token==20&&rounds.token_count==11&&sampling.parent==outer.handle&&rounds.parent==outer.handle);
  CHECK(p.outer.name.begin==2&&p.outer.name.end==3&&p.outer.sampling_range.begin==10&&p.outer.sampling_range.end==18&&p.outer.rounds_range.begin==19&&p.outer.rounds_range.end==31);
  constexpr size_t begins[]{4,6,8,14,16,21,23,25,27,29};constexpr uint8_t words[]{6,7,8,9,10,11,12,3,4,5};
  for(unsigned i=0;i<10;++i){const auto range=i<3?p.outer.expressions[i]:i<5?p.source.expressions[i-3]:p.ladder.expressions[i-5];
    CHECK(range.present&&range.begin==begins[i]&&range.end==begins[i]+1&&l::optimize_numeric_rule(i).word==words[i]);}
  CHECK(!graph.fact(at,l::syntax_key).present&&!graph.fact(at,l::command_key).present);
  for(size_t bindings=0;bindings<=1;++bindings)for(uint64_t mode=0;mode<4;++mode){probe q{};q.meaning=true;q.bindings=bindings;ckit::graph other{grammar_options()};auto r=install(other,q,"use;");const auto owner=find(other,"use");auto v=value();v.words[13]=mode;
    CHECK(other.publish_fact(owner,l::syntax_key,v,ckit::fact_domain::syntax)==ckit::result::ok);commit(other,r,owner);CHECK(q.status==(bindings?g::status::matched:g::status::invalid)&&q.calls==bindings);
    const auto out=other.fact(owner,l::command_key);CHECK(out.present==bool(bindings));if(out.present)for(unsigned i=0;i<16;++i)CHECK(out.value.words[i]==(i==14?9:v.words[i]));}
  constexpr uint64_t invalid[][2]{{0,56},{13,12},{15,0},{15,2}};
  for(const auto& change:invalid){probe q{};q.meaning=true;ckit::graph other{grammar_options()};auto r=install(other,q,"use;");const auto owner=find(other,"use");auto v=value();v.words[change[0]]=change[1];
    CHECK(other.publish_fact(owner,l::syntax_key,v,ckit::fact_domain::syntax)==ckit::result::ok);commit(other,r,owner);CHECK(q.status==g::status::no_match&&!q.calls&&!other.fact(owner,l::command_key).present);}
  constexpr g::native_result modes[]{g::native_result::blocked,g::native_result::error};for(auto mode:modes){probe q{};q.meaning=true;q.result=mode;ckit::graph other{grammar_options()};auto r=install(other,q,"use;");const auto owner=find(other,"use");
    CHECK(other.publish_fact(owner,l::syntax_key,value(),ckit::fact_domain::syntax)==ckit::result::ok);commit(other,r,owner);CHECK(q.calls==1&&q.status==(mode==g::native_result::blocked?g::status::blocked:g::status::native_error)&&!other.fact(owner,l::command_key).present);}
}
void dependency_states(){probe p{};p.meaning=true;ckit::graph graph{grammar_options()};auto id=install(graph,p,"prior; use;");const auto at=find(graph,"use"),prior=find(graph,"prior");
  commit(graph,id,at);CHECK(p.status==g::status::blocked&&!p.calls);CHECK(graph.publish_fact(at,l::syntax_key,value(),ckit::fact_domain::syntax)==ckit::result::ok);commit(graph,id,at);CHECK(p.status==g::status::blocked&&!p.calls);
  ckit::delta stale;CHECK(graph.prepare(id,at,stale)==ckit::result::ok&&graph.publish_fact(prior,l::command_key,{})==ckit::result::ok&&graph.commit(stale)==ckit::result::stale);
  CHECK(graph.run(4).status==ckit::result::ok&&graph.fact(at,l::command_key).value.words[14]==9);auto changed=value();changed.words[14]=7;
  CHECK(graph.prepare(id,at,stale)==ckit::result::ok&&graph.publish_fact(prior,l::command_key,changed)==ckit::result::ok&&graph.commit(stale)==ckit::result::stale);
  CHECK(graph.run(1).status==ckit::result::ok&&graph.fact(at,l::command_key).value.words[14]==16);const auto calls=graph.counters().rule_calls;CHECK(graph.run(4).status==ckit::result::ok&&calls==graph.counters().rule_calls);
  for(size_t reads=22;reads<=23;++reads){probe q{};q.meaning=true;q.extra_reads=reads;ckit::graph other{grammar_options()};auto r=install(other,q,"prior; use;");const auto owner=find(other,"use");
    CHECK(other.publish_fact(owner,l::syntax_key,value(),ckit::fact_domain::syntax)==ckit::result::ok&&other.publish_fact(find(other,"prior"),l::command_key,{})==ckit::result::ok);ckit::delta d;
    const auto expected=reads==22?ckit::result::ok:ckit::result::exhausted;CHECK(other.prepare(r,owner,d)==expected&&other.commit(d)==expected&&q.calls==1&&other.fact(owner,l::command_key).present==(reads==22));}
}
} // namespace
int main(){char directory[]="/tmp/ogi-optimize-command-guards-XXXXXX";if(!mkdtemp(directory))return 1;char paths[2][512]{};
  for(unsigned i=0;i<2;++i){snprintf(paths[i],sizeof paths[i],"%s/source%u.pb",directory,i);memory_budget source{32*mib},writer{16*mib};graph a{};error e{};
    if(!(i?dt::ac::ct::emit(a,{.memory=&source},e):fc::emit(constant(),a,{.memory=&source},e))||!save_native(a,paths[i],writer,e))return 1;}
  syntax_and_meaning();dependency_states();malformed(1);malformed(4);held_boundary(paths[0],false);held_boundary(paths[0],true);full_slots_and_once(paths[0]);
  for(unsigned i=0;i<3;++i)cheap_dispatch(paths[0],i);private_quota(paths[0],false);private_quota(paths[0],true);durable_failure(paths[1],false);durable_failure(paths[1],true);epipe(paths[0]);need_input(paths[0]);
  for(auto path:paths)CHECK(!unlink(path));CHECK(!rmdir(directory));if(!failures)puts("optimize command guards pass: nested grammar/providers,10 NOFOLD ranges,22/24 bounds,200/256MiB source owners, full16, durable prefix/added0 poison, cheap0 and EPIPE/NeedInput/nativeonce");return failures?1:0;}
