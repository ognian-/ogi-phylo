#include "retained_subdag_fixture.hpp"
#include "../src/larch3_grammar.hpp"
#include <ogi_phylo/larch3.hpp>
#include <ogi_phylo/save_native.hpp>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
using namespace ogi_phylo;
namespace sd=subdag_test;namespace sf=subdags_test;namespace rt=retained_test;namespace fc=final_context_test;
namespace g=ckit::grammar;namespace l=larch3::grammar_detail;
namespace {
constexpr uint64_t mib=uint64_t{1}<<20;int failures{};
void check(bool v,int line){if(!v){fprintf(stderr,"trim command guard at %d\n",line);++failures;}}
#define CHECK(v) check(bool(v),__LINE__)
#define REQUIRE(v) do{if(!(v)){check(false,__LINE__);return;}}while(false)
byte_view text(const char* s){return {reinterpret_cast<const uint8_t*>(s),strlen(s)};}
bool ready(larch3::command_frontend& f,const char* s,error& e,uint32_t workers=4){return f.begin(text(s),e)&&f.refine(workers,e)==larch3::parse_status::ready;}
struct ledger{uint64_t current,peak,allocations,copies,scratch,scratch_peak;};
ledger observe(const memory_budget& m){return {m.current(),m.peak(),m.allocation_count(),m.tracked_copy_bytes(),m.scratch_current(),m.scratch_peak()};}
bool same(ledger a,ledger b){return !memcmp(&a,&b,sizeof a);}
bool same(const larch3::merger_stats& a,const larch3::merger_stats& b){return a.phase==b.phase&&a.nodes==b.nodes&&a.edges==b.edges&&
  a.problem==b.problem&&a.problem_offset==b.problem_offset&&a.retained.intent_count==b.retained.intent_count&&
  a.retained.matched_intents==b.retained.matched_intents&&a.retained.dirty==b.retained.dirty&&
  !memcmp(&a.merger,&b.merger,sizeof a.merger);}
larch3::workspace_options options(){larch3::workspace_options o{};o.storage=storage_backend::cdra;o.workers=4;o.aggregate_bytes=512*mib;
  o.merge_bytes=o.output_bytes=32*mib;o.controller_bytes=o.score_bytes=16*mib;o.max_nodes=128;o.max_edges=512;return o;}
struct inputs{larch3::object_handle base{},a{},b{},bad{};larch3::merger_handle merger{};};
bool setup(larch3::workspace& w,const char* const* paths,inputs& h,error& e,bool donors=false){larch3::resident_merger_begin_report r{};
  return w.load("base",paths[0],h.base,e)&&(!donors||(w.load("a",paths[1],h.a,e)&&w.load("b",paths[2],h.b,e)))&&w.begin_merger("builder",h.base,h.merger,r,e);}
uint64_t selected(larch3::workspace& w,larch3::object_handle h,bool first,error& e){const auto* a=w.graph_view(h,e);if(!a)return sd::none;
  for(uint64_t i=0;i<a->edges.size();++i){const auto n=a->edges[i].child;if(first?fitch_test::base(*a,n,1)==0&&fitch_test::base(*a,n,2)==0&&fitch_test::base(*a,n,3)==3:
    fitch_test::base(*a,n,1)==0&&fitch_test::base(*a,n,2)==1&&fitch_test::base(*a,n,3)==0)return i;}return sd::none;}

// Explicit helper-input facts test the actual compiled meaning/dependency
// contract, separately from actual frontend and native command cases.
struct probe{bool meaning{};size_t bindings{24},extra_reads{};uint64_t calls{};g::status status{},composed{};
  g::native_result result{g::native_result::ready};l::resident_command_syntax syntax{};l::original_arguments arguments{};};
ckit::options graph_options(){ckit::options o{};o.budget.source_bytes=4096;o.budget.regions=16;o.budget.tokens=256;o.budget.facts=128;o.budget.rules=1;return o;}
ckit::region_handle find(const ckit::graph& graph,const char* name){for(size_t i=0;i<graph.region_count();++i){auto at=graph.region(i).handle;
  if(ckit::equal(graph.token_text(graph.region_token(at,0)),ckit::literal(name)))return at;}return {};}
g::native_result leaf(ckit::context&,void* opaque,uint16_t action,const ckit::fact_value* inputs,size_t count,ckit::fact_value& out,ckit::diagnostic& d)noexcept{
  auto& p=*static_cast<probe*>(opaque);CHECK(action==23&&count==2&&inputs);++p.calls;out.words[14]=inputs[1].words[14]+9;
  if(p.result==g::native_result::error)memcpy(d.message,"trim selected leaf",19);return p.result;}
void rule(ckit::context& c,ckit::delta& d,void* opaque)noexcept{auto& p=*static_cast<probe*>(opaque);
  if(!p.meaning){size_t end=c.token_count();while(end&&c.token_at(end-1).kind==ckit::token_kind::newline)--end;
    if(end&&ckit::equal(c.text(c.token_at(end-1)),ckit::literal(";")))--end;p.status=l::recognize_resident_command(c,0,end,p.syntax);
    if(p.status==g::status::matched&&p.syntax.kind==56)p.composed=l::compose_original_arguments(c,0,end,p.arguments);return;}
  if(ckit::equal(c.text(c.token_at(0)),ckit::literal("prior")))return;
  for(size_t i=0;i<p.extra_reads;++i)c.read({},0x7472696d00000000ULL+i);ckit::region_handle prior{};
  for(size_t i=0;i<c.owner().region_count();++i){auto at=c.owner().region(i).handle;if(at==c.subject().handle)break;prior=at;}
  const g::input_binding inputs[]{{c.subject().handle,true},{prior,bool(prior)}};
  p.status=l::apply_resident_command_semantics({inputs,2,{},leaf,&p,p.bindings},c,d);}
uint32_t install(ckit::graph& graph,probe& p,const char* source){uint32_t id{};CHECK(graph.valid()&&graph.add_rule({0x7472696d67756172ULL,rule,&p},&id)==ckit::result::ok&&graph.set_source(ckit::literal(source))==ckit::result::ok);return id;}
void commit(ckit::graph& graph,uint32_t id,ckit::region_handle at){ckit::delta d;CHECK(graph.prepare(id,at,d)==ckit::result::ok&&graph.commit(d)==ckit::result::ok);}
ckit::fact_value value(){ckit::fact_value v{};for(unsigned i=0;i<16;++i)v.words[i]=100+i;v.words[0]=56;v.words[5]=1;v.words[15]=2;return v;}
void syntax_and_meaning(){probe p{};ckit::graph graph{graph_options()};auto id=install(graph,p,"merger_publish_trimmed(out,builder,(capacity+1)*2);");auto at=graph.region(0).handle;commit(graph,id,at);
  CHECK(p.status==g::status::matched&&p.composed==g::status::matched&&p.syntax.kind==56&&p.syntax.candidates==(uint64_t{1}<<55)&&p.syntax.name_count==2&&p.syntax.edge_count==1&&p.arguments.count==3);
  CHECK(p.syntax.names[0].begin==2&&p.syntax.names[0].end==3&&p.syntax.names[1].begin==4&&p.syntax.names[1].end==5&&p.syntax.source_edges[0].begin==6&&p.syntax.source_edges[0].end==13);
  const auto wrapper=graph.grammarlet(at,p.arguments.wrapper.index);CHECK(wrapper.closed&&wrapper.first_token==1&&wrapper.token_count==13&&wrapper.handle.owner==at);
  CHECK(p.arguments.ranges[2].begin==6&&p.arguments.ranges[2].end==13&&!graph.fact(at,l::syntax_key).present&&!graph.fact(at,l::command_key).present);
  struct example{const char* text;g::status expected;};const example cases[]{
    {"merger_publish_trimmed(out,builder,1+);",g::status::matched},{"merger_publish_trimmed(out,builder);",g::status::native_error},
    {"merger_publish_trimmed(out,builder,1,2);",g::status::native_error},{"merger_publish_trimmed(out,builder,);",g::status::native_error},
    {"merger_publish_trimmed((out),builder,1);",g::status::native_error},{"merger_publish_trimmed(out,builder,1)(x);",g::status::native_error},
    {"unrelated(out,builder,1);",g::status::no_match}};
  for(const auto& item:cases){probe q{};ckit::graph other{graph_options()};auto r=install(other,q,item.text);commit(other,r,other.region(0).handle);CHECK(q.status==item.expected);}
  for(size_t binding=23;binding<=24;++binding){probe q{};q.meaning=true;q.bindings=binding;ckit::graph other{graph_options()};auto r=install(other,q,"use;");auto owner=find(other,"use");auto v=value();
    CHECK(other.publish_fact(owner,l::syntax_key,v,ckit::fact_domain::syntax)==ckit::result::ok);commit(other,r,owner);CHECK(q.status==(binding==24?g::status::matched:g::status::invalid)&&q.calls==(binding==24));
    const auto out=other.fact(owner,l::command_key);CHECK(out.present==(binding==24));if(out.present)for(unsigned i=0;i<16;++i)CHECK(out.value.words[i]==(i==14?9:v.words[i]));}
  constexpr uint64_t invalid[][2]{{0,55},{5,0},{5,2},{15,1},{15,3}};
  for(const auto& change:invalid){probe q{};q.meaning=true;ckit::graph other{graph_options()};auto r=install(other,q,"use;");auto owner=find(other,"use");auto v=value();v.words[change[0]]=change[1];
    CHECK(other.publish_fact(owner,l::syntax_key,v,ckit::fact_domain::syntax)==ckit::result::ok);commit(other,r,owner);CHECK(q.status==g::status::no_match&&!q.calls&&!other.fact(owner,l::command_key).present);}
  constexpr g::native_result modes[]{g::native_result::blocked,g::native_result::error};
  for(auto mode:modes){probe q{};q.meaning=true;q.result=mode;ckit::graph other{graph_options()};auto r=install(other,q,"use;");auto owner=find(other,"use");
    CHECK(other.publish_fact(owner,l::syntax_key,value(),ckit::fact_domain::syntax)==ckit::result::ok);commit(other,r,owner);CHECK(q.calls==1&&q.status==(mode==g::native_result::blocked?g::status::blocked:g::status::native_error)&&!other.fact(owner,l::command_key).present);}
}
void dependency_states(){probe p{};p.meaning=true;ckit::graph graph{graph_options()};auto id=install(graph,p,"prior; use;");auto at=find(graph,"use"),prior=find(graph,"prior");
  commit(graph,id,at);CHECK(p.status==g::status::blocked&&!p.calls);CHECK(graph.publish_fact(at,l::syntax_key,value(),ckit::fact_domain::syntax)==ckit::result::ok);commit(graph,id,at);CHECK(p.status==g::status::blocked&&!p.calls);
  ckit::delta stale;CHECK(graph.prepare(id,at,stale)==ckit::result::ok&&graph.publish_fact(prior,l::command_key,{})==ckit::result::ok&&graph.commit(stale)==ckit::result::stale);
  CHECK(graph.run(4).status==ckit::result::ok&&graph.fact(at,l::command_key).value.words[14]==9);auto changed=value();changed.words[14]=7;
  CHECK(graph.prepare(id,at,stale)==ckit::result::ok&&graph.publish_fact(prior,l::command_key,changed)==ckit::result::ok&&graph.commit(stale)==ckit::result::stale);
  CHECK(graph.run(1).status==ckit::result::ok&&graph.fact(at,l::command_key).value.words[14]==16);auto calls=graph.counters().rule_calls;CHECK(graph.run(4).status==ckit::result::ok&&calls==graph.counters().rule_calls);
  for(size_t reads=22;reads<=23;++reads){probe q{};q.meaning=true;q.extra_reads=reads;ckit::graph other{graph_options()};auto r=install(other,q,"prior; use;");auto owner=find(other,"use");
    CHECK(other.publish_fact(owner,l::syntax_key,value(),ckit::fact_domain::syntax)==ckit::result::ok&&other.publish_fact(find(other,"prior"),l::command_key,{})==ckit::result::ok);ckit::delta d;
    auto expected=reads==22?ckit::result::ok:ckit::result::exhausted;CHECK(other.prepare(r,owner,d)==expected&&other.commit(d)==expected&&q.calls==1&&other.fact(owner,l::command_key).present==(reads==22));}
}
void malformed(uint32_t workers){memory_budget main{32*mib},parse{16*mib};error e{};{larch3::workspace w{main,options()};larch3::command_frontend f{parse};
  struct bad{const char* source;const char* message;};const bad cases[]{
    {"merger_publish_trimmed(out,builder,1+);","expected unsigned integer"},{"merger_publish_trimmed(out,builder,0);","SOURCE_BYTES must be positive"},
    {"merger_publish_trimmed(out,builder,1-2);","subtraction underflow"},{"merger_publish_trimmed(out,builder,18446744073709551615+1-1);","addition overflow"},
    {"merger_publish_trimmed(out,builder,0*(18446744073709551615+1));","addition overflow"},{"merger_publish_trimmed(out,builder,missing);","unknown constant name"},
    {"merger_publish_trimmed(out,builder,later);const later=1;","unknown constant name"},{"merger_publish_trimmed(out,builder,1/2);","unexpected token in numeric expression"},
    {"merger_publish_trimmed(out,builder);","expected merger_publish_trimmed"},{"merger_publish_trimmed(out,builder,1,2);","expected merger_publish_trimmed"}};
  auto reject=[&](const char* source,const char* message){const auto before=observe(main);larch3::dispatch_result r{};CHECK(f.begin(text(source),e)&&f.refine(workers,e)==larch3::parse_status::invalid&&strstr(e.message,message));
    CHECK(!f.dispatch(w,nullptr,r,e)&&!r.committed_commands&&same(before,observe(main))&&!w.object_count());};
  for(const auto& item:cases)reject(item.source,item.message);
  char name[65]{},source[4096]{};memset(name,'n',64);snprintf(source,sizeof source,"merger_publish_trimmed(%s,builder,1+);",name);reject(source,"expected unsigned integer");
  snprintf(source,sizeof source,"merger_publish_trimmed(%s,builder,1-2);",name);reject(source,"object name exceeds 63 bytes");
  snprintf(source,sizeof source,"merger_publish_trimmed(out,%s,0);",name);reject(source,"object name exceeds 63 bytes");
  size_t used{};for(unsigned i=0;i<22;++i){auto n=i?snprintf(source+used,sizeof(source)-used,"const c%02u=c%02u+0;",i,i-1):snprintf(source+used,sizeof(source)-used,"const c00=16777216;");REQUIRE(n>0&&size_t(n)<sizeof(source)-used);used+=size_t(n);}
  REQUIRE(snprintf(source+used,sizeof(source)-used,"help;merger_publish_trimmed(out,builder,c00);")>0);const auto before=observe(main);REQUIRE(ready(f,source,e,workers));auto runs=f.metrics().rule_runs;
  CHECK(f.refine(workers,e)==larch3::parse_status::ready&&runs==f.metrics().rule_runs&&same(before,observe(main)));
  snprintf(source+used,sizeof(source)-used,"const c22=1;");reject(source,"exceeds 22 constant declarations");
  REQUIRE(ready(f,"const bytes=16777216;merger_publish_trimmed(out,builder,bytes);",e,workers));reject("merger_publish_trimmed(out,builder,bytes);","unknown constant name");
}CHECK(!main.current()&&!parse.current());}
void cheap_dispatch(const char* const* paths,unsigned mode){memory_budget main{32*mib},parse{16*mib};auto o=options();ogi::stop_source stop{};o.cancellation=stop.get_token();error e{};
  {larch3::workspace w{main,o};inputs h{};REQUIRE(setup(w,paths,h,e));
    if(mode==0)REQUIRE(stop.request_stop());
    if(mode==1)while(w.object_count()<16){char name[24]{};snprintf(name,sizeof name,"held%llu",(unsigned long long)w.object_count());larch3::object_handle held{};REQUIRE(w.load(name,paths[0],held,e));}
    if(mode==4){REQUIRE(w.load("bad",paths[3],h.bad,e));auto edge=selected(w,h.bad,true,e);REQUIRE(edge!=sd::none);larch3::resident_merger_stage_report bad{};
      CHECK(!w.stage_merger(h.merger,h.bad,edge,bad,e)&&bad.stage.attempted&&bad.status.phase==larch3::merger_phase::failed);}
    const char* source=mode==2?"merger_publish_trimmed(out,builder,18446744073709551615);drop(base);":mode==3?"merger_publish_trimmed(out,absent,16777216);drop(base);":"merger_publish_trimmed(out,builder,16777216);drop(base);";
    larch3::command_frontend f{parse};larch3::dispatch_result r{};REQUIRE(ready(f,source,e));larch3::merger_stats before{},after{};REQUIRE(w.inspect_merger(h.merger,before,e));auto history=observe(main);
    CHECK(!f.dispatch(w,nullptr,r,e)&&!r.committed_commands&&same(history,observe(main))&&w.graph_view(h.base,e));REQUIRE(w.inspect_merger(h.merger,after,e));CHECK(same(before,after));
    const auto failed=observe(main);CHECK(!f.dispatch(w,nullptr,r,e)&&!r.committed_commands&&same(failed,observe(main)));
  }CHECK(!main.current()&&!parse.current());}
void sticky(larch3::command_frontend& f,larch3::workspace& w,memory_budget& main,larch3::merger_handle h,uint64_t expected){error e{};larch3::dispatch_result r{};
  larch3::merger_stats before{},after{};REQUIRE(w.inspect_merger(h,before,e));auto history=observe(main);CHECK(!f.dispatch(w,nullptr,r,e)&&r.committed_commands==expected&&same(history,observe(main)));
  REQUIRE(w.inspect_merger(h,after,e));CHECK(same(before,after));}
void lifecycle(const char* const* paths){memory_budget main{32*mib},parse{16*mib};error e{};{larch3::workspace w{main,options()};inputs h{};REQUIRE(setup(w,paths,h,e,true));
  larch3::object_handle prior{};larch3::resident_merger_publish_report pub{};REQUIRE(w.publish_merger("prior",h.merger,prior,pub,e));auto* old=w.graph_view(prior,e);REQUIRE(old);fitch_test::frozen saved{*old};
  larch3::resident_merger_stage_report stage{};auto a=selected(w,h.a,true,e),b=selected(w,h.b,false,e);REQUIRE(a!=sd::none&&b!=sd::none&&w.stage_merger(h.merger,h.a,a,stage,e));
  larch3::command_frontend f{parse};larch3::dispatch_result r{};REQUIRE(ready(f,"merger_publish_trimmed(waiting,builder,1);",e));REQUIRE(f.dispatch(w,nullptr,r,e));CHECK(r.committed_commands==1);
  larch3::merger_stats once{},again{};REQUIRE(w.inspect_merger(h.merger,once,e));CHECK(once.phase==larch3::merger_phase::waiting);auto history=observe(main);
  REQUIRE(f.refine(4,e)==larch3::parse_status::ready&&f.dispatch(w,nullptr,r,e)&&w.inspect_merger(h.merger,again,e));CHECK(r.committed_commands==1&&same(once,again)&&same(history,observe(main)));
  REQUIRE(w.stage_merger(h.merger,h.b,b,stage,e));REQUIRE(ready(f,"merger_publish_trimmed(fail,builder,1);drop(base);",e));
  CHECK(!f.dispatch(w,nullptr,r,e)&&e.code==errc::resource_limit&&r.committed_commands==1&&w.graph_view(h.base,e)&&saved.unchanged(*old));sticky(f,w,main,h.merger,1);
  REQUIRE(w.inspect_merger(h.merger,again,e));CHECK(again.phase==larch3::merger_phase::ready&&!again.retained.dirty&&again.nodes==15&&again.edges==23);
  REQUIRE(ready(f,"merger_publish_trimmed(ready_failure,builder,1);drop(base);",e));CHECK(!f.dispatch(w,nullptr,r,e)&&e.code==errc::resource_limit&&!r.committed_commands&&w.graph_view(h.base,e));sticky(f,w,main,h.merger,0);
  REQUIRE(ready(f,"const bytes=16777216;merger_publish_trimmed(quiet,builder,bytes);",e));REQUIRE(f.dispatch(w,nullptr,r,e));CHECK(r.committed_commands==1&&saved.unchanged(*old));
  larch3::object_handle out{};REQUIRE(w.lookup("quiet",out,e));larch3::resident_validation_report validation{};CHECK(w.validate_graphs(&out,1,validation,e));
}CHECK(!main.current()&&!parse.current());}
void output_paths(const char* const* paths,bool broken){memory_budget main{32*mib},parse{16*mib};error e{};{larch3::workspace w{main,options()};inputs h{};REQUIRE(setup(w,paths,h,e));
  larch3::command_frontend f{parse};larch3::dispatch_result r{};
  if(broken){REQUIRE(ready(f,"merger_publish_trimmed(out,builder,16777216);merger_retire(builder);",e));int descriptors[2]{};REQUIRE(!pipe(descriptors));
    auto old_signal=signal(SIGPIPE,SIG_IGN);REQUIRE(old_signal!=SIG_ERR);REQUIRE(!close(descriptors[0]));FILE* sink=fdopen(descriptors[1],"w");REQUIRE(sink);REQUIRE(!setvbuf(sink,nullptr,_IONBF,0));
    CHECK(!f.dispatch(w,sink,r,e)&&e.code==errc::io&&r.committed_commands==1);fclose(sink);signal(SIGPIPE,old_signal);sticky(f,w,main,h.merger,1);
    larch3::object_handle out{};REQUIRE(w.lookup("out",out,e));larch3::merger_stats status{};REQUIRE(w.inspect_merger(h.merger,status,e));CHECK(status.phase==larch3::merger_phase::ready);
    REQUIRE(w.drop_graph(h.base,e));larch3::resident_merger_retire_report retired{};REQUIRE(w.retire_merger(h.merger,retired,e));const auto* a=w.graph_view(out,e);REQUIRE(a);CHECK(a->nodes.size()==10&&a->edges.size()==9&&a->mutations.size()==3);
  }else{FILE* input=tmpfile();FILE* output=tmpfile();FILE* diagnostics=tmpfile();REQUIRE(input&&output&&diagnostics);
    for(unsigned i=0;i<20;++i)REQUIRE(fputs("help;",input)>=0);REQUIRE(fputs("merger_publish_trimmed(stream,builder,16777216);\n",input)>=0&&!fflush(input)&&!fseek(input,0,SEEK_SET));
    REQUIRE(larch3::run_stream(input,output,diagnostics,false,w,f,4,e));CHECK(!fflush(output)&&ftell(output)>16384&&!fflush(diagnostics)&&ftell(diagnostics)==0);
    larch3::object_handle out{};CHECK(w.lookup("stream",out,e));fclose(input);fclose(output);fclose(diagnostics);
  }
}CHECK(!main.current()&&!parse.current());}
} // namespace
int main(){char directory[]="/tmp/ogi-trim-command-guards-XXXXXX";if(!mkdtemp(directory))return 1;char names[4][512]{};const char* paths[4]{};
  for(unsigned i=0;i<4;++i){snprintf(names[i],sizeof names[i],"%s/input%u.pb",directory,i);paths[i]=names[i];auto literal=i==0?sd::base():i==2?sf::second():sf::first();if(i==3)literal.state[6][0]=2;
    memory_budget source{32*mib},writer{mib};graph a{};error e{};if(!fc::emit(literal,a,{.memory=&source},e)||!save_native(a,paths[i],writer,e)){fprintf(stderr,"fixture: %s\n",e.message);return 1;}}
  syntax_and_meaning();dependency_states();malformed(1);malformed(4);lifecycle(paths);for(unsigned mode=0;mode<5;++mode)cheap_dispatch(paths,mode);output_paths(paths,false);output_paths(paths,true);
  for(auto path:paths)CHECK(!unlink(path));CHECK(!rmdir(directory));if(!failures)puts("trim command guards pass: grammar roles/providers/24reads, NOFOLD-name-fold,22constants, durable consume-once/WAITING/READY, cheap failed-owner0, full16/stop, quiet/stream/EPIPE");return failures?1:0;}
