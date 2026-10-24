#include "selected_dag_prepared_fixture.hpp"
#include "../src/larch3_grammar.hpp"
#include "../src/larch3_subdags_prepared_response.hpp"
#include <ogi_phylo/larch3.hpp>
#include <ogi_phylo/save_native.hpp>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
using namespace ogi_phylo;
namespace ps=selected_dag_prepared_test;
namespace g=ckit::grammar;namespace l=larch3::grammar_detail;
namespace {
#define CHECK(x) do{if(!(x)){fprintf(stderr,"%s:%d: %s failed\n",__FILE__,__LINE__,#x);abort();}}while(false)
constexpr uint64_t mib=uint64_t{1}<<20;
byte_view text(const char* value){return {reinterpret_cast<const uint8_t*>(value),strlen(value)};}
bool ready(larch3::command_frontend& f,const char* source,error& e,uint32_t workers=4){return f.begin(text(source),e)&&f.refine(workers,e)==larch3::parse_status::ready;}
larch3::workspace_options options(){larch3::workspace_options o{};o.storage=storage_backend::cdra;o.workers=4;o.aggregate_bytes=512*mib;
  o.merge_bytes=o.output_bytes=32*mib;o.controller_bytes=o.merge_preparation_bytes=o.merge_donor_bytes=16*mib;o.max_nodes=64;o.max_edges=128;return o;}
struct inputs{larch3::object_handle base{},a{},b{};};
inputs load(larch3::workspace& w,const char* const* paths,error& e){inputs h{};CHECK(w.load("base",paths[0],h.base,e)&&w.load("a",paths[1],h.a,e)&&w.load("b",paths[1],h.b,e));return h;}
void command(char* out,size_t cap,const char* destination,const char* base,const char* const* donors,const char* const* edges,size_t n){
  int used=snprintf(out,cap,"merge_subdags_final_prepared(%s,%s",destination,base);CHECK(used>0&&size_t(used)<cap);
  for(size_t i=0;i<n;++i){const auto wrote=snprintf(out+used,cap-size_t(used),",%s,%s",donors[i],edges[i]);CHECK(wrote>0&&size_t(wrote)<cap-size_t(used));used+=wrote;}
  CHECK(snprintf(out+used,cap-size_t(used),");")>0);
}
void sticky(larch3::command_frontend& f,larch3::workspace& w,memory_budget& main,uint64_t commits){error e{};larch3::dispatch_result r{};
  const auto before=ps::observe(main);const auto count=w.object_count();const auto reserved=w.reserved_bytes();CHECK(!f.dispatch(w,nullptr,r,e)&&r.committed_commands==commits&&ps::same(before,ps::observe(main))&&w.object_count()==count&&w.reserved_bytes()==reserved);}

void malformed_and_priority(uint32_t workers){memory_budget main{32*mib},parse{16*mib};larch3::workspace w{main,options()};larch3::command_frontend f{parse};error e{};
  const auto reject=[&](const char* source,const char* message){const auto before=ps::observe(main);larch3::dispatch_result r{};
    CHECK(f.begin(text(source),e)&&f.refine(workers,e)==larch3::parse_status::invalid&&(!message||strstr(e.message,message)));
    CHECK(!f.dispatch(w,nullptr,r,e)&&!r.committed_commands&&!w.object_count()&&ps::same(before,ps::observe(main)));};
  const char* donors[]{"a","b","a"};const char* edges[]{"1","4","1"};char source[4096]{};
  for(unsigned i=0;i<3;++i){const auto old=edges[i];edges[i]="1+";command(source,sizeof source,"out","base",donors,edges,3);reject(source,"expected unsigned integer");edges[i]=old;}
  edges[0]="1-2";edges[2]="1+";command(source,sizeof source,"out","base",donors,edges,3);reject(source,"expected unsigned integer");
  char long_name[65]{};memset(long_name,'n',64);command(source,sizeof source,long_name,"base",donors,edges,3);reject(source,"expected unsigned integer");
  edges[2]="1";for(unsigned i=0;i<5;++i){const auto saved=i>=2?donors[i-2]:nullptr;if(i>=2)donors[i-2]=long_name;
    command(source,sizeof source,i==0?long_name:"out",i==1?long_name:"base",donors,edges,3);reject(source,"object name exceeds 63 bytes");if(i>=2)donors[i-2]=saved;}
  command(source,sizeof source,"out","base",donors,edges,3);reject(source,"subtraction underflow");
  edges[2]="18446744073709551615+1";command(source,sizeof source,"out","base",donors,edges,3);reject(source,"subtraction underflow");edges[2]="1";
  edges[0]="0*(18446744073709551615+1)";command(source,sizeof source,"out","base",donors,edges,3);reject(source,"addition overflow");
  edges[0]="late";command(source,sizeof source,"out","base",donors,edges,3);CHECK(snprintf(source+strlen(source),sizeof(source)-strlen(source),"const late=1;")>0);reject(source,"unknown constant name");
  CHECK(ready(f,"const prior=1;",e,workers));edges[0]="prior";command(source,sizeof source,"out","base",donors,edges,3);reject(source,"unknown constant name");
  const char* bad[]{"merge_subdags_final_prepared(out,base);","merge_subdags_final_prepared(out,base,a);","merge_subdags_final_prepared(out,base,a,1,b);","merge_subdags_final_prepared(out,base,a,1,b,1,a,1,b,1);","merge_subdags_final_prepared(out,base,a,1)(extra);"};
  for(auto item:bad)reject(item,nullptr);
  size_t used{};for(unsigned i=0;i<22;++i){const auto n=i?snprintf(source+used,sizeof(source)-used,"const c%02u=c%02u+0;",i,i-1):snprintf(source+used,sizeof(source)-used,"const c00=1;");CHECK(n>0&&size_t(n)<sizeof(source)-used);used+=size_t(n);}
  edges[0]="c21";command(source+used,sizeof(source)-used,"out","base",donors,edges,3);CHECK(ready(f,source,e,workers));
  CHECK(snprintf(source+used,sizeof(source)-used,"const c22=1;")>0);reject(source,"exceeds 22 constant declarations");
  puts("prepared_command_all_original_EDGE_NOFOLD_before_names_before_sourceorder_folds_u64_overflow_long_names_submission_constants22_and_arity=checked");
}
void held_boundary(const char* const* paths,bool enough){auto o=options();o.aggregate_bytes=160*mib-!enough;memory_budget main{32*mib},parse{16*mib};error e{};
  {larch3::workspace w{main,o};const auto h=load(w,paths,e);larch3::command_frontend f{parse};larch3::dispatch_result r{};
    CHECK(ready(f,"merge_subdags_final_prepared(out,base,a,1,a,4,a,1);",e));const auto before=ps::observe(main);CHECK(f.dispatch(w,nullptr,r,e)==enough&&r.committed_commands==uint64_t(enough));
    larch3::object_handle out{};if(enough)CHECK(w.lookup("out",out,e)&&w.object_count()==4);else{CHECK(e.code==errc::resource_limit&&ps::same(before,ps::observe(main))&&w.object_count()==3);sticky(f,w,main,0);}CHECK(w.graph_view(h.base,e));
  }CHECK(!main.current()&&!parse.current());}
void one_and_two_requests(const char* const* paths){for(size_t n=1;n<=2;++n){memory_budget main{32*mib},parse{16*mib},scratch{16*mib};error e{};
    {larch3::workspace w{main,options()};const auto h=load(w,paths,e);const char* donors[]{"a","a"};const char* edges[]{"1","4"};char source[256]{};command(source,sizeof source,"out","base",donors,edges,n);
      larch3::command_frontend f{parse};larch3::dispatch_result r{};CHECK(ready(f,source,e)&&f.dispatch(w,nullptr,r,e)&&r.committed_commands==1&&w.object_count()==4);
      larch3::object_handle out{};CHECK(w.lookup("out",out,e)&&w.drop_graph(h.base,e)&&w.drop_graph(h.a,e)&&w.drop_graph(h.b,e));const auto* graph=w.graph_view(out,e);CHECK(graph&&validate_semantics(*graph,{.memory=&scratch},e));}
    CHECK(!main.current()&&!parse.current()&&!scratch.current());}
  puts("prepared_command_actual_N1_N2_typed_dispatch_word15_namecount_not_word5_D0_sourcefree_owned_results=checked");}
void full_slots_and_aliases(const char* const* paths){memory_budget main{32*mib},parse{16*mib};error e{};
  {larch3::workspace w{main,options()};const auto h=load(w,paths,e);for(unsigned i=3;i<16;++i){char name[24]{};snprintf(name,sizeof name,"held%u",i);larch3::object_handle at{};CHECK(w.load(name,paths[0],at,e));}
    larch3::command_frontend f{parse};larch3::dispatch_result r{};CHECK(ready(f,"merge_subdags_final_prepared(out,base,a,1);drop(base);",e));const auto before=ps::observe(main);
    CHECK(!f.dispatch(w,nullptr,r,e)&&!r.committed_commands&&e.code==errc::resource_limit&&ps::same(before,ps::observe(main))&&w.graph_view(h.base,e));sticky(f,w,main,0);
  }
  {larch3::workspace w{main,options()};const auto h=load(w,paths,e);larch3::command_frontend f{parse};larch3::dispatch_result r{};
    const char* cases[]{"merge_subdags_final_prepared(base,base,a,1);","merge_subdags_final_prepared(a,base,a,1);","merge_subdags_final_prepared(out,absent,a,1);","merge_subdags_final_prepared(out,base,a,0);","merge_subdags_final_prepared(out,base,a,18446744073709551615);"};
    for(auto source:cases){CHECK(ready(f,source,e));const auto before=ps::observe(main);CHECK(!f.dispatch(w,nullptr,r,e)&&!r.committed_commands&&ps::same(before,ps::observe(main))&&w.object_count()==3&&w.graph_view(h.base,e));sticky(f,w,main,0);}
  }CHECK(!main.current()&&!parse.current());
  puts("prepared_command_full16_destination_input_aliases_missing_names_u64_edge_max_checked_before_publication_failure0_sticky=checked");
}
void failed_transaction(const char* const* paths,unsigned fault){auto o=options();if(fault==0)o.merge_donor_bytes=1;if(fault==1)o.merge_preparation_bytes=1;memory_budget main{32*mib},parse{16*mib};error e{};
  {larch3::workspace w{main,o};const auto h=load(w,paths,e);if(fault>=2){larch3::object_handle bad{};CHECK(w.load("bad",paths[fault==2?2:3],bad,e));}
    const auto* base=w.graph_view(h.base,e);const auto* donor=w.graph_view(h.a,e);CHECK(base&&donor);fitch_test::frozen fb{*base},fd{*donor};
    larch3::command_frontend f{parse};larch3::dispatch_result r{};const char* source=fault<2?"merge_subdags_final_prepared(out,base,a,1,a,4,a,1);drop(base);":"merge_subdags_final_prepared(out,base,a,1,bad,1,a,1);drop(base);";
    CHECK(ready(f,source,e));const auto current=main.current();const auto count=w.object_count();const auto reserved=w.reserved_bytes();CHECK(!f.dispatch(w,nullptr,r,e)&&!r.committed_commands&&main.current()==current&&w.object_count()==count&&w.reserved_bytes()==reserved&&fb.unchanged(*base)&&fd.unchanged(*donor));
    CHECK(e.code==(fault<2?errc::resource_limit:errc::invalid_graph));larch3::object_handle absent{};CHECK(!w.lookup("out",absent,e)&&w.graph_view(h.base,e));sticky(f,w,main,0);
  }CHECK(!main.current()&&!parse.current());
  puts("prepared_command_private_D_U_fail_and_late_stage_attach_poison_prefix_discard_ALLNONE_committed0_no_following_drop=checked");
}
void need_input_and_epipe(const char* const* paths,bool broken_pipe){memory_budget main{32*mib},parse{16*mib};error e{};
  {larch3::workspace w{main,options()};const auto h=load(w,paths,e);larch3::command_frontend f{parse};larch3::dispatch_result r{};
    CHECK(f.begin(text("const edge=1;merge_subdags_final_prepared(out,base,a,"),e));const auto before=ps::observe(main);CHECK(f.refine(4,e)==larch3::parse_status::need_input&&!f.dispatch(w,nullptr,r,e)&&!r.committed_commands&&ps::same(before,ps::observe(main)));
    CHECK(f.append(text("edge,a,4,a,edge);drop(base);"),e)&&f.refine(4,e)==larch3::parse_status::ready);
    FILE* sink=nullptr;void(*previous)(int)=SIG_DFL;if(broken_pipe){int pipes[2]{};CHECK(!pipe(pipes)&&!close(pipes[0]));previous=signal(SIGPIPE,SIG_IGN);CHECK(previous!=SIG_ERR);sink=fdopen(pipes[1],"w");CHECK(sink&&!setvbuf(sink,nullptr,_IONBF,0));}
    if(broken_pipe){CHECK(!f.dispatch(w,sink,r,e)&&e.code==errc::io&&r.committed_commands==1&&w.graph_view(h.base,e));fclose(sink);signal(SIGPIPE,previous);sticky(f,w,main,1);}
    else{CHECK(f.dispatch(w,nullptr,r,e)&&r.committed_commands==2);larch3::object_handle old{};CHECK(!w.lookup("base",old,e));const auto done=ps::observe(main);CHECK(f.dispatch(w,nullptr,r,e)&&r.committed_commands==2&&ps::same(done,ps::observe(main)));}
    larch3::object_handle owned{};CHECK(w.lookup("out",owned,e)&&w.graph_view(owned,e));
  }CHECK(!main.current()&&!parse.current());
  puts("prepared_command_NeedInput_no_native_work_then_append_current_env_success_once_EPIPE_afterpublication1_sticky_before_following_drop=checked");
}
// Explicit finite helper inputs exercise the compiled composition; the public
// frontend cases independently establish real workspace/transaction state.
struct probe{bool meaning{};size_t bindings{1},extra_reads{};uint64_t calls{};g::status outcome{};l::prepared_subdags_command_syntax syntax{};};
ckit::options grammar_options(){ckit::options o{};o.budget.source_bytes=4096;o.budget.regions=16;o.budget.tokens=256;o.budget.facts=128;o.budget.rules=1;return o;}
ckit::region_handle find(const ckit::graph& graph,const char* name){for(size_t i=0;i<graph.region_count();++i){const auto at=graph.region(i).handle;if(ckit::equal(graph.token_text(graph.region_token(at,0)),ckit::literal(name)))return at;}return {};}
g::native_result leaf(ckit::context&,void* opaque,uint16_t action,const ckit::fact_value* inputs,size_t count,ckit::fact_value& out,ckit::diagnostic&)noexcept{
  auto& p=*static_cast<probe*>(opaque);CHECK(action==0&&count==2&&inputs);++p.calls;out.words[14]=inputs[1].words[14]+9;return g::native_result::ready;
}
void rule(ckit::context& c,ckit::delta& d,void* opaque)noexcept{auto& p=*static_cast<probe*>(opaque);
  if(!p.meaning){size_t end=c.token_count();while(end&&c.token_at(end-1).kind==ckit::token_kind::newline)--end;if(end&&ckit::equal(c.text(c.token_at(end-1)),ckit::literal(";")))--end;p.outcome=l::recognize_prepared_subdags_command(c,0,end,p.syntax);return;}
  if(ckit::equal(c.text(c.token_at(0)),ckit::literal("prior")))return;
  for(size_t i=0;i<p.extra_reads;++i)c.read({},0x7072657067756100ULL+i);ckit::region_handle prior{};
  for(size_t i=0;i<c.owner().region_count();++i){const auto at=c.owner().region(i).handle;if(at==c.subject().handle)break;prior=at;}
  const g::input_binding inputs[]{{c.subject().handle,true},{prior,bool(prior)}};p.outcome=g::apply(l::prepared_subdags_command_semantics(),{inputs,2,{},leaf,&p,p.bindings},c,d);
}
uint32_t install(ckit::graph& graph,probe& p,const char* source){uint32_t id{};CHECK(graph.valid()&&graph.add_rule({0x7072657067756172ULL,rule,&p},&id)==ckit::result::ok&&graph.set_source(ckit::literal(source))==ckit::result::ok);return id;}
void commit(ckit::graph& graph,uint32_t id,ckit::region_handle at){ckit::delta d;CHECK(graph.prepare(id,at,d)==ckit::result::ok&&graph.commit(d)==ckit::result::ok);}
ckit::fact_value value(uint64_t names){ckit::fact_value v{};for(unsigned i=0;i<16;++i)v.words[i]=100+i;v.words[0]=58;v.words[5]=777;v.words[15]=names;return v;}
void literal_grammar_and_meaning(){const char* donors[]{"a","b","a"};const char* edges[]{"1","4","1"};char source[512]{};
  for(size_t n=1;n<=3;++n){command(source,sizeof source,"out","base",donors,edges,n);probe p{};ckit::graph graph{grammar_options()};const auto id=install(graph,p,source);const auto at=graph.region(0).handle;commit(graph,id,at);
    CHECK(p.outcome==g::status::matched&&p.syntax.candidates==(uint64_t{1}<<57)&&p.syntax.name_count==n+2&&p.syntax.edge_count==n&&p.syntax.outer.count==2+2*n);
    const auto wrapper=graph.grammarlet(at,p.syntax.outer.wrapper.index);CHECK(wrapper.closed&&wrapper.first_token==1&&wrapper.token_count==5+4*n);
    const size_t begins[]{2,4,6,10,14};for(size_t i=0;i<n+2;++i)CHECK(p.syntax.names[i].present&&p.syntax.names[i].begin==begins[i]&&p.syntax.names[i].end==begins[i]+1);
    for(size_t i=0;i<n;++i)CHECK(p.syntax.source_edges[i].present&&p.syntax.source_edges[i].begin==8+4*i&&p.syntax.source_edges[i].end==9+4*i);
    CHECK(!graph.fact(at,l::syntax_key).present&&!graph.fact(at,l::command_key).present);
  }
  for(uint64_t names=3;names<=5;++names){probe p{};p.meaning=true;ckit::graph graph{grammar_options()};const auto id=install(graph,p,"use;");const auto at=find(graph,"use");const auto v=value(names);
    CHECK(graph.publish_fact(at,l::syntax_key,v,ckit::fact_domain::syntax)==ckit::result::ok);commit(graph,id,at);CHECK(p.outcome==g::status::matched&&p.calls==1);const auto out=graph.fact(at,l::command_key);CHECK(out.present);
    for(unsigned i=0;i<16;++i)CHECK(out.value.words[i]==(i==14?9:v.words[i]));CHECK(out.value.words[5]==777&&out.value.words[15]==names);
  }
  const uint64_t changes[][2]{{0,57},{15,2},{15,6}};for(const auto& change:changes){probe p{};p.meaning=true;ckit::graph graph{grammar_options()};const auto id=install(graph,p,"use;");const auto at=find(graph,"use");auto v=value(3);v.words[change[0]]=change[1];CHECK(graph.publish_fact(at,l::syntax_key,v,ckit::fact_domain::syntax)==ckit::result::ok);commit(graph,id,at);CHECK(p.outcome==g::status::no_match&&!p.calls&&!graph.fact(at,l::command_key).present);}
  probe bad{};bad.meaning=true;bad.bindings=0;ckit::graph graph{grammar_options()};const auto id=install(graph,bad,"use;");const auto at=find(graph,"use");CHECK(graph.publish_fact(at,l::syntax_key,value(3),ckit::fact_domain::syntax)==ckit::result::ok);commit(graph,id,at);CHECK(bad.outcome==g::status::invalid&&!bad.calls);
  puts("prepared_command_literal3_originalwrappers_kind58_bit57_separate_action0_fact16_word5_D0_777_not_namecount=checked");
}
void actual_dependency_and_read24(){probe p{};p.meaning=true;ckit::graph graph{grammar_options()};const auto id=install(graph,p,"prior; use;");const auto at=find(graph,"use"),prior=find(graph,"prior");
  commit(graph,id,at);CHECK(p.outcome==g::status::blocked&&!p.calls);CHECK(graph.publish_fact(at,l::syntax_key,value(5),ckit::fact_domain::syntax)==ckit::result::ok);commit(graph,id,at);CHECK(p.outcome==g::status::blocked&&!p.calls);
  ckit::delta stale;CHECK(graph.prepare(id,at,stale)==ckit::result::ok&&graph.publish_fact(prior,l::command_key,{})==ckit::result::ok&&graph.commit(stale)==ckit::result::stale);CHECK(graph.run(4).status==ckit::result::ok&&graph.fact(at,l::command_key).value.words[14]==9);
  auto changed=value(3);changed.words[14]=7;CHECK(graph.prepare(id,at,stale)==ckit::result::ok&&graph.publish_fact(prior,l::command_key,changed)==ckit::result::ok&&graph.commit(stale)==ckit::result::stale);CHECK(graph.run(1).status==ckit::result::ok&&graph.fact(at,l::command_key).value.words[14]==16);
  const auto calls=graph.counters().rule_calls;CHECK(graph.run(4).status==ckit::result::ok&&graph.counters().rule_calls==calls);
  for(size_t extra=22;extra<=23;++extra){probe q{};q.meaning=true;q.extra_reads=extra;ckit::graph other{grammar_options()};const auto r=install(other,q,"prior; use;");const auto owner=find(other,"use");CHECK(other.publish_fact(owner,l::syntax_key,value(3),ckit::fact_domain::syntax)==ckit::result::ok&&other.publish_fact(find(other,"prior"),l::command_key,{})==ckit::result::ok);ckit::delta d;const auto expected=extra==22?ckit::result::ok:ckit::result::exhausted;CHECK(other.prepare(r,owner,d)==expected&&other.commit(d)==expected&&q.calls==1&&other.fact(owner,l::command_key).present==(extra==22));}
  puts("prepared_command_actual_syntax_predecessor_blocked_zero_support_stale_delta_wakeup_noop_read24_not25=checked");
}
void wire_row(FILE* file,const char* suffix,const char* schema,size_t count,uint64_t* values){char line[8192]{},keys[4096]{};CHECK(strlen(schema)<sizeof keys);strcpy(keys,schema);CHECK(fgets(line,sizeof line,file));char* saved{};char* key_saved{};
  const auto tag=strtok_r(line," \n",&saved);char expected[96]{};CHECK(snprintf(expected,sizeof expected,"merge_subdags_final_prepared%s",suffix)>0&&tag&&!strcmp(tag,expected));
  const auto label=strtok_r(nullptr," \n",&saved);CHECK(label&&!strcmp(label,"copied"));char* key=strtok_r(keys," ",&key_saved);
  for(size_t i=0;i<count;++i){char* field=strtok_r(nullptr," \n",&saved);CHECK(field&&key);char* equals=strchr(field,'=');CHECK(equals);*equals=0;CHECK(!strcmp(field,key));char* end{};values[i]=strtoull(equals+1,&end,10);CHECK(end!=equals+1&&!*end);key=strtok_r(nullptr," ",&key_saved);}
  CHECK(!key&&!strtok_r(nullptr," \n",&saved));
}
void copied_writer_contract(){
  // Literal pointer-free records test the agreed wire, not graph science.
  larch3::resident_subdag_prepared_final_report r{};r.common.count=4;r.common.added=4;r.common.published=1;r.common.workers_requested=4;r.common.reserved_bytes=1234;
  r.unique_preparations=3;r.unique_donors=3;r.source_current_bytes=101;r.donor_current_bytes=202;r.controller_current_bytes=303;r.caller_report_bytes=__UINT64_MAX__;
  for(unsigned i=0;i<4;++i)r.common.inputs[i].source={10+i,20+i,nullptr};
  for(unsigned i=0;i<3;++i){r.input_to_preparation[i]=i;r.preparation_to_donor[i]=i;r.donors[i].source={30+i,40+i,nullptr};r.donors[i].input_index=i+1;
    r.preparations[i].request={{50+i,60+i,nullptr},70+i};r.preparations[i].input_index=i+1;r.preparations[i].preparation.borrowed_donor=true;
    r.preparations[i].preparation.borrowed_nodes=700+i;r.preparations[i].preparation.borrowed_genome_current_bytes=800+i;
    auto& s=r.subdags.stages[i];s.source_edge=900+i;s.transfer_roots=108+i;s.transfer_map_bytes=208+i;s.reused_transfer=i!=1;}
  r.subdags.transfer={true,true,false,true,0,2,2,31,1,16,1,1,248,9,2,1,31,248,17,19};
  FILE* file=tmpfile();CHECK(file&&larch3::write_subdags_final_prepared_response(file,"copied",r));rewind(file);uint64_t v[64]{};
  const char* summary="count input_count added published unique_preparations unique_donors shared_donors reserved_bytes caller_report_bytes workers_requested integration_workers preparation_started preparation_workers_used preparation_submitted preparation_succeeded preparation_aggregate_reserved_bytes donor_preparation_started donor_workers_used donor_submitted donor_succeeded donor_aggregate_reserved_bytes preparation_source_current_bytes preparation_donor_current_bytes preparation_controller_current_bytes snapshot_attempted snapshot_complete validated cancelled output_nodes output_edges output_mutations output_alleles stage_attempted staged attach_attempted attached final_prefix_nodes unique_transfer_sources merge_graphs_added merge_source_nodes merge_source_edges merge_duplicate_nodes merge_duplicate_edges merger_limit_bytes merger_current_bytes merger_peak_bytes merger_scratch_peak_bytes merger_allocations merger_tracked_copy_bytes controller_limit_bytes controller_current_bytes controller_peak_bytes controller_scratch_peak_bytes controller_allocations controller_tracked_copy_bytes output_limit_bytes output_current_bytes output_peak_bytes output_scratch_peak_bytes output_allocations output_tracked_copy_bytes initialize_ns validation_ns total_ns";
  wire_row(file,"",summary,64,v);CHECK(v[0]==3&&v[1]==4&&v[2]==4&&v[3]==1&&v[4]==3&&v[5]==3&&v[6]==1&&v[7]==1234&&v[8]==__UINT64_MAX__&&v[9]==4&&v[21]==101&&v[22]==202&&v[23]==303);
  const char* input="index source_slot source_generation has_preparation preparation_index attempted added problem problem_offset add_ns";
  for(unsigned i=0;i<4;++i){wire_row(file,"_input",input,10,v);CHECK(v[0]==i&&v[1]==10+i&&v[2]==20+i&&v[3]==uint64_t(i!=0)&&v[4]==(i?i-1:0));}
  const char* donor="index source_slot source_generation input_index status attempted prepared cancelled kind scope source_nodes source_edges validation_nodes validation_edges projection_edges projection_records projection_alleles alternative_scanned_edges alternative_checks alternative_projection_edges alternative_projection_records handle_payload_bytes validation_ns projection_ns alternative_ns total_ns problem problem_offset native_current_bytes native_peak_bytes owner_limit_bytes owner_current_bytes owner_peak_bytes owner_scratch_peak_bytes owner_allocations owner_tracked_copy_bytes";
  for(unsigned i=0;i<3;++i){wire_row(file,"_donor",donor,36,v);CHECK(v[0]==i&&v[1]==30+i&&v[2]==40+i&&v[3]==i+1);}
  const char* prep="index source_slot source_generation input_index source_edge donor_index status attempted prepared cancelled kind scope borrowed_donor borrowed_nodes borrowed_genome_current_bytes source_nodes source_edges selected_nodes selected_edges selected_leaves boundary_entries source_validated selection_complete validation_nodes validation_edges projection_edges projection_records alternative_checks selection_payload_bytes structural_payload_bytes structural_nodes structural_clade_edges structural_partition_entries structural_names structural_unique_names validation_ns projection_ns selection_ns structure_ns total_ns problem problem_offset native_current_bytes native_peak_bytes owner_limit_bytes owner_current_bytes owner_peak_bytes owner_scratch_peak_bytes owner_allocations owner_tracked_copy_bytes";
  for(unsigned i=0;i<3;++i){wire_row(file,"_preparation",prep,50,v);CHECK(v[0]==i&&v[1]==50+i&&v[2]==60+i&&v[3]==i+1&&v[4]==70+i&&v[5]==i&&v[12]==1&&v[13]==700+i&&v[14]==800+i);}
  const char* stage="index preparation_index source_edge source_parent source_root selected_nodes selected_edges selected_leaves stage_attempted staged attach_attempted attached problem problem_offset stage_ns attach_ns boundary_entries rank_map_bytes transfer_roots transfer_map_bytes transfer_ns reused_transfer transfer_branches transfer_memo_hits transfer_zeroed_bytes transfer_memo_copy_bytes structural_nodes structural_partition_entries leaf_transfer_map_bytes leaf_transfer_branches leaf_transfer_memo_hits leaf_transfer_ns";
  for(unsigned i=0;i<3;++i){wire_row(file,"_stage",stage,32,v);CHECK(v[0]==i&&v[1]==i&&v[2]==900+i&&v[18]==108+i&&v[19]==208+i&&v[21]==uint64_t(i!=1));}
  const char* transfer="attempted prepared poisoned released first_input last_input uses source_branches calls roots branches memo_hits zeroed_bytes memo_copy_bytes memo_grows dense_promotions map_slots map_bytes plan_ns cleanup_ns";
  const uint64_t expected[]{1,1,0,1,0,2,2,31,1,16,1,1,248,9,2,1,31,248,17,19};wire_row(file,"_transfer",transfer,20,v);for(unsigned i=0;i<20;++i)CHECK(v[i]==expected[i]);CHECK(fgetc(file)==EOF);fclose(file);
  CHECK(!larch3::write_subdags_final_prepared_response(nullptr,"copied",r));char long_label[65]{};memset(long_label,'x',63);file=tmpfile();CHECK(file&&larch3::write_subdags_final_prepared_response(file,long_label,r)&&ftell(file)>0);fclose(file);long_label[63]='x';
  for(unsigned fault=0;fault<10;++fault){auto bad=r;const char* label="copied";if(fault==0)label=nullptr;if(fault==1)label="bad-name";if(fault==2)label=long_label;if(fault==3)bad.common.count=1;if(fault==4)bad.common.count=5;if(fault==5)bad.unique_preparations=0;if(fault==6)bad.unique_donors=4;if(fault==7)bad.input_to_preparation[2]=3;if(fault==8)bad.preparation_to_donor[1]=3;if(fault==9)bad.unique_preparations=4;
    file=tmpfile();CHECK(file&&!larch3::write_subdags_final_prepared_response(file,label,bad)&&ftell(file)==0);fclose(file);}
  puts("prepared_command_copied_literal15row_wire64_10_36_50_32_20_ordered_keys_D_U_stage_cumulative_markers_mapping_bounds_before_IO=checked");
}
} // namespace
int main(){char directory[]="/tmp/ogi-prepared-command-guards-XXXXXX";CHECK(mkdtemp(directory));char names[4][512]{};const char* paths[4]{};
  for(unsigned i=0;i<4;++i){snprintf(names[i],sizeof names[i],"%s/input%u.pb",directory,i);paths[i]=names[i];memory_budget source{32*mib},writer{mib};graph value{};error e{};
    const auto literal=i==0?ps::sd::base():ps::sd::donor(i==2?1:i==3?8:0);CHECK(ps::fc::emit(literal,value,{.memory=&source},e)&&save_native(value,paths[i],writer,e));}
  literal_grammar_and_meaning();actual_dependency_and_read24();copied_writer_contract();malformed_and_priority(1);malformed_and_priority(4);held_boundary(paths,false);held_boundary(paths,true);one_and_two_requests(paths);full_slots_and_aliases(paths);for(unsigned i=0;i<4;++i)failed_transaction(paths,i);need_input_and_epipe(paths,false);need_input_and_epipe(paths,true);
  for(auto path:paths)CHECK(!unlink(path));CHECK(!rmdir(directory));puts("prepared subdags command guards passed");}
