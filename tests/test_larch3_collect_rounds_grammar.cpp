// Real compiled WHOLE roles and independently described meaning, not science.
#include "../src/larch3_grammar.hpp"
#include <ogi_phylo/larch3.hpp>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

namespace {
namespace g=ckit::grammar;
namespace l=ogi_phylo::larch3::grammar_detail;
#define CHECK(v) do { if(!(v)){fprintf(stderr,"round grammar:%d: %s\n",__LINE__,#v);abort();} } while(false)
static_assert(g::max_atoms==64 && g::max_captures==8 && g::max_alternatives==16 && 18<=g::max_atoms && 16+7>g::max_alternatives);
static_assert(sizeof(ckit::fact_value{}.words)/sizeof(uint64_t)==16 && ckit::delta::max_reads==24);
struct fixture {
  bool meaning{}; l::resident_command_syntax syntax{}; l::original_arguments arguments{};
  g::status outcome{},composed{}; g::native_result result{g::native_result::ready};
  size_t bindings{24},extra_reads{}; uint16_t action{22}; uint64_t calls{};
};
ckit::options options(){ckit::options o{};o.budget.source_bytes=4096;o.budget.regions=16;
  o.budget.tokens=256;o.budget.facts=128;o.budget.rules=1;return o;}
ckit::region_handle find(const ckit::graph& graph,const char* name){
  for(size_t i=0;i<graph.region_count();++i){const auto at=graph.region(i).handle;
    if(ckit::equal(graph.token_text(graph.region_token(at,0)),ckit::literal(name)))return at;}return {};
}
g::native_result leaf(ckit::context&,void* opaque,uint16_t action,const ckit::fact_value* inputs,
                     size_t count,ckit::fact_value& out,ckit::diagnostic& diagnostic) noexcept {
  auto& f=*static_cast<fixture*>(opaque);CHECK(inputs&&count==2&&action==f.action);++f.calls;
  out.words[14]=inputs[1].words[14]+11;
  if(f.result==g::native_result::error)memcpy(diagnostic.message,"round selected leaf",20);
  return f.result;
}
void rule(ckit::context& c,ckit::delta& d,void* opaque) noexcept {
  auto& f=*static_cast<fixture*>(opaque);
  if(!f.meaning){size_t end=c.token_count();while(end&&c.token_at(end-1).kind==ckit::token_kind::newline)--end;
    if(end&&ckit::equal(c.text(c.token_at(end-1)),ckit::literal(";")))--end;
    f.outcome=l::recognize_resident_command(c,0,end,f.syntax);
    if(f.outcome==g::status::matched&&f.syntax.kind==55)f.composed=l::compose_original_arguments(c,0,end,f.arguments);
    return;}
  if(ckit::equal(c.text(c.token_at(0)),ckit::literal("prior")))return;
  for(size_t i=0;i<f.extra_reads;++i)c.read({},0x726f756e64670000ULL+i);
  ckit::region_handle prior{};
  for(size_t i=0;i<c.owner().region_count();++i){const auto at=c.owner().region(i).handle;
    if(at==c.subject().handle)break;prior=at;}
  const g::input_binding inputs[]{{c.subject().handle,true},{prior,bool(prior)}};
  f.outcome=l::apply_resident_command_semantics({inputs,2,{},leaf,&f,f.bindings},c,d);
}
uint32_t install(ckit::graph& graph,fixture& f,const char* source){uint32_t id{};
  CHECK(graph.valid()&&graph.add_rule({0x726f756e64677261ULL,rule,&f},&id)==ckit::result::ok);
  CHECK(graph.set_source(ckit::literal(source))==ckit::result::ok);return id;}
void commit(ckit::graph& graph,uint32_t id,ckit::region_handle at){ckit::delta d;
  CHECK(graph.prepare(id,at,d)==ckit::result::ok&&graph.commit(d)==ckit::result::ok);}
ckit::fact_value value(uint64_t kind=55,uint64_t names=1){ckit::fact_value v{};
  for(size_t i=0;i<16;++i)v.words[i]=100+i;
  v.words[0]=kind;v.words[5]=kind==54?5:7;v.words[15]=names;return v;}
void publish(ckit::graph& graph,ckit::region_handle at,const ckit::fact_value& v){
  CHECK(graph.publish_fact(at,l::syntax_key,v,ckit::fact_domain::syntax)==ckit::result::ok);}

void original_roles(){
  fixture f{};ckit::graph graph{options()};const auto id=install(graph,f,
    "merger_collect_all_rounds(m,seed+1,(start+1),1+1,(1+\n2),7*4,(1+3),patience);");
  const auto at=graph.region(0).handle;commit(graph,id,at);
  CHECK(f.outcome==g::status::matched&&f.composed==g::status::matched&&f.syntax.kind==55&&
    f.syntax.candidates==(uint64_t{1}<<54)&&f.syntax.name_count==1&&f.syntax.edge_count==7&&f.arguments.count==8);
  CHECK(f.syntax.names[0].present&&f.syntax.names[0].begin==2&&f.syntax.names[0].end==3);
  constexpr size_t begins[]{4,8,14,18,25,29,35},ends[]{7,13,17,24,28,34,36};
  for(size_t i=0;i<7;++i){const auto r=f.syntax.source_edges[i];CHECK(r.present&&r.begin==begins[i]&&r.end==ends[i]&&
      r.begin==f.arguments.ranges[i+1].begin&&r.end==f.arguments.ranges[i+1].end);}
  const auto outer=graph.grammarlet(at,f.arguments.wrapper.index);
  CHECK(outer.handle.owner==at&&outer.closed&&outer.first_token==1&&outer.token_count==36&&outer.parent&&
    graph.grammarlet(at,outer.parent.index).kind==ckit::grammarlet_kind::region&&graph.region_token(at,21).kind==ckit::token_kind::newline);
  CHECK(!graph.fact(at,l::syntax_key).present&&!graph.fact(at,l::command_key).present&&
    strlen(l::resident_command_signature(55))==63&&strlen(l::resident_command_signature(55))+1==64);
  struct example{const char* source;g::status expected;};
  const example cases[]{
    {"merger_collect_all_rounds(m,1+,0,1,3,28,4,1);",g::status::matched},
    {"merger_collect_all_rounds(m,1,0,1,3,28,4);",g::status::native_error},
    {"merger_collect_all_rounds(m,1,0,1,3,28,4,1,0);",g::status::native_error},
    {"merger_collect_all_rounds(m,1,0,1,3,28,,1);",g::status::native_error},
    {"merger_collect_all_rounds((m),1,0,1,3,28,4,1);",g::status::native_error},
    {"merger_collect_all_rounds(m,1,0,1,3,28,4,1)(x);",g::status::native_error},
    {"merger_collect_all(m,1,0,1,3,28);",g::status::matched},
    {"merger_walk_neutral(m,1+0,2,0,1,3,28,1);",g::status::native_error},
    {"unrelated(m,1,0,1,3,28,4,1);",g::status::no_match}};
  for(const auto& item:cases){fixture q{};ckit::graph other{options()};const auto r=install(other,q,item.source);
    commit(other,r,other.region(0).handle);CHECK(q.outcome==item.expected);}
}

void meanings(){
  struct selection{uint64_t kind,names;uint16_t action;};
  constexpr selection cases[]{{26,3,0},{46,1,20},{54,1,21},{55,1,22}};
  for(const auto& item:cases){fixture f{};f.meaning=true;f.action=item.action;ckit::graph graph{options()};
    const auto id=install(graph,f,"use;");const auto at=find(graph,"use");auto v=value(item.kind,item.names);
    if(item.kind<54)v.words[5]=999;publish(graph,at,v);commit(graph,id,at);const auto out=graph.fact(at,l::command_key);
    CHECK(f.outcome==g::status::matched&&f.calls==1&&out.present&&graph.counters().live_facts==2);
    for(size_t i=0;i<16;++i)CHECK(out.value.words[i]==(i==14?11:v.words[i]));}
  constexpr uint64_t changes[][2]{{0,56},{5,5},{5,6},{5,8},{15,0},{15,2}};
  for(const auto& change:changes){fixture f{};f.meaning=true;ckit::graph graph{options()};const auto id=install(graph,f,"use;");
    const auto at=find(graph,"use");auto v=value();v.words[change[0]]=change[1];publish(graph,at,v);commit(graph,id,at);
    CHECK(f.outcome==g::status::no_match&&!f.calls&&!graph.fact(at,l::command_key).present);}
  for(size_t count=21;count<=22;++count){fixture f{};f.meaning=true;f.bindings=count;ckit::graph graph{options()};
    const auto id=install(graph,f,"use;");const auto at=find(graph,"use");publish(graph,at,value());commit(graph,id,at);
    CHECK(f.outcome==g::status::invalid&&!f.calls&&!graph.fact(at,l::command_key).present);}
  constexpr g::native_result failures[]{g::native_result::blocked,g::native_result::error};
  for(const auto& item:cases)for(auto failure:failures){fixture f{};f.meaning=true;f.action=item.action;f.result=failure;
    ckit::graph graph{options()};const auto id=install(graph,f,"use;");const auto at=find(graph,"use");
    publish(graph,at,value(item.kind,item.names));commit(graph,id,at);
    CHECK(f.calls==1&&f.outcome==(failure==g::native_result::blocked?g::status::blocked:g::status::native_error)&&
      !graph.fact(at,l::command_key).present);}
}

void live_dependencies(uint32_t workers){
  fixture f{};f.meaning=true;ckit::graph graph{options()};const auto id=install(graph,f,"prior; use;");
  const auto prior=find(graph,"prior"),at=find(graph,"use");commit(graph,id,at);CHECK(f.outcome==g::status::blocked&&!f.calls);
  publish(graph,at,value());commit(graph,id,at);CHECK(f.outcome==g::status::blocked&&!f.calls);
  ckit::delta stale;CHECK(graph.prepare(id,at,stale)==ckit::result::ok&&graph.publish_fact(prior,l::command_key,{})==ckit::result::ok&&
    graph.commit(stale)==ckit::result::stale);
  CHECK(graph.run(workers).status==ckit::result::ok&&graph.fact(at,l::command_key).value.words[14]==11);
  CHECK(graph.prepare(id,at,stale)==ckit::result::ok);ckit::fact_value changed{};changed.words[14]=7;
  CHECK(graph.publish_fact(prior,l::command_key,changed)==ckit::result::ok&&graph.commit(stale)==ckit::result::stale&&
    !graph.fact(at,l::command_key).present);
  CHECK(graph.run(workers).status==ckit::result::ok&&graph.fact(at,l::command_key).value.words[14]==18);
  const auto calls=graph.counters().rule_calls;CHECK(graph.run(workers).status==ckit::result::ok&&graph.counters().rule_calls==calls);
  CHECK(graph.prepare(id,at,stale)==ckit::result::ok&&graph.replace(7,3,ckit::literal("next"))==ckit::result::ok&&
    !graph.contains(at)&&graph.commit(stale)==ckit::result::stale);const auto edited=find(graph,"next");publish(graph,edited,value());
  CHECK(graph.run(workers).status==ckit::result::ok&&graph.fact(edited,l::command_key).value.words[14]==18);
  for(size_t reads=22;reads<=23;++reads){fixture q{};q.meaning=true;q.extra_reads=reads;ckit::graph other{options()};
    const auto r=install(other,q,"prior; use;");const auto owner=find(other,"use");publish(other,owner,value());
    CHECK(other.publish_fact(find(other,"prior"),l::command_key,{})==ckit::result::ok);ckit::delta d;
    const auto expected=reads==22?ckit::result::ok:ckit::result::exhausted;
    CHECK(other.prepare(r,owner,d)==expected&&other.commit(d)==expected&&q.calls==1&&other.fact(owner,l::command_key).present==(reads==22));}
}

ogi_phylo::byte_view text(const char* s){return {reinterpret_cast<const uint8_t*>(s),strlen(s)};}
void frontend(uint32_t workers){
  using namespace ogi_phylo;memory_budget memory{uint64_t{16}<<20};error e{};
  {larch3::command_frontend front{memory};
    CHECK(front.begin(text("const n=1; merger_collect_all_rounds(m,n,0,n,3,28,(2+\n"),e)&&front.refine(workers,e)==larch3::parse_status::need_input);
    CHECK(front.append(text("2),n);"),e)&&front.refine(workers,e)==larch3::parse_status::ready);
    const auto runs=front.metrics().rule_runs;CHECK(front.refine(workers,e)==larch3::parse_status::ready&&front.metrics().rule_runs==runs);
    CHECK(front.begin(text("merger_collect_all_rounds(m,n,0,1,3,28,4,1);"),e)&&front.refine(workers,e)==larch3::parse_status::invalid&&strstr(e.message,"unknown constant name"));
    char chain[2048]{};size_t used{};
    for(unsigned i=0;i<22;++i){const int count=i?snprintf(chain+used,sizeof(chain)-used,"const c%02u=c%02u+1; ",i,i-1):snprintf(chain+used,sizeof(chain)-used,"const c00=1; ");
      CHECK(count>0&&size_t(count)<sizeof(chain)-used);used+=size_t(count);}
    CHECK(snprintf(chain+used,sizeof(chain)-used,"help; merger_collect_all_rounds(m,c00,c00-c00,c00,c00+2,c00*28,c00*4,c00);")>0);
    CHECK(front.begin(text(chain),e)&&front.refine(workers,e)==larch3::parse_status::ready); // real22+2 reads, reused for seven roles
    CHECK(front.begin(text("merger_collect_all_rounds(m,0,18446744073709551615-15,2*2,3,28,4,1);"),e)&&front.refine(workers,e)==larch3::parse_status::ready);
    struct bad{const char* source;const char* diagnostic;};
    const bad cases[]{
      {"merger_collect_all_rounds(m,18446744073709551615+1,0,1,3,28,4);",l::resident_command_signature(55)},
      {"merger_collect_all_rounds(m,18446744073709551615+1,0,1,3,28,4,1+);","expected unsigned integer"},
      {"merger_collect_all_rounds(m,0,0,0,1-2,28,4,1);","COUNT must be 1..4"},
      {"merger_collect_all_rounds(m,0,18446744073709551615,2,3,28,4,1);","START + COUNT - 1"},
      {"merger_collect_all_rounds(m,0,0,1,0,1-2,4,1);","RADIUS must be positive"},
      {"merger_collect_all_rounds(m,0,0,1,3,18446744073709551615,missing,1);","ALL collection history/journal"},
      {"merger_collect_all_rounds(m,0,0,1,3,28,0,1-2);","ROUNDS must be 1..4"},
      {"merger_collect_all_rounds(m,0,18446744073709551615-2,1,3,28,4,0);","START + ROUNDS * COUNT - 1"},
      {"merger_collect_all_rounds(m,0,0,1,3,28,4,5);","PATIENCE must be 1..4"}};
    for(const auto& item:cases)CHECK(front.begin(text(item.source),e)&&front.refine(workers,e)==larch3::parse_status::invalid&&strstr(e.message,item.diagnostic));
    char name[65]{},source[256]{};memset(name,'a',64);
    snprintf(source,sizeof(source),"merger_collect_all_rounds(%s,18446744073709551615+1,0,1,3,28,4,1);",name);
    CHECK(front.begin(text(source),e)&&front.refine(workers,e)==larch3::parse_status::invalid&&!strcmp(e.message,"object name exceeds 63 bytes"));
    snprintf(source,sizeof(source),"merger_collect_all_rounds(%s,18446744073709551615+1,0,1,3,28,4,1+);",name);
    CHECK(front.begin(text(source),e)&&front.refine(workers,e)==larch3::parse_status::invalid&&strstr(e.message,"expected unsigned integer"));
  }CHECK(!memory.current());
}
} // namespace
int main(){original_roles();meanings();live_dependencies(1);live_dependencies(4);frontend(1);frontend(4);
  puts("ALL-round eighteen-atom/eight-capture roles, seven folds and third-group live dependencies checked");}
