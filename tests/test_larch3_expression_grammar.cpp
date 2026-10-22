// Helper facts isolate authored composition/meaning. Actual CLI tests separately
// exercise numeric syntax-before-fold and the real scientific handlers.
#include "../src/larch3_grammar.hpp"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

namespace {
namespace g = ckit::grammar;
namespace l = ogi_phylo::larch3::grammar_detail;
[[noreturn]] void failed(const char* expression, int line) {
  fprintf(stderr,"expression grammar:%d: %s\n",line,expression); abort();
}
#define CHECK(v) do { if (!(v)) failed(#v,__LINE__); } while(false)
struct fixture {
  enum class mode { ranges, roles, meaning } operation{mode::roles};
  l::original_arguments ranges{};
  l::expression_command_syntax roles{};
  g::status outcome{};
  g::native_result leaf_result{g::native_result::ready};
  uint64_t native_calls{}, action{};
  size_t extra_reads{}, actions{3};
};
ckit::region_handle find(ckit::graph const& graph,const char* word) {
  for(size_t i=0;i<graph.region_count();++i){auto owner=graph.region(i).handle;
    if(ckit::equal(graph.token_text(graph.region_token(owner,0)),ckit::literal(word)))return owner;}
  return {};
}
g::native_result leaf(ckit::context&,void* opaque,uint16_t action,
    ckit::fact_value const* inputs,size_t count,ckit::fact_value& out,ckit::diagnostic& error) noexcept {
  auto& f=*static_cast<fixture*>(opaque); CHECK(count==2 && inputs);
  ++f.native_calls; f.action=action; out.words[14]=inputs[1].words[14]+7;
  if(f.leaf_result==g::native_result::error)memcpy(error.message,"selected expression leaf",25);
  return f.leaf_result;
}
void rule(ckit::context& c,ckit::delta& d,void* opaque) noexcept {
  auto& f=*static_cast<fixture*>(opaque);
  if(f.operation!=fixture::mode::meaning){
    size_t end=c.token_count();
    while(end && c.token_at(end-1).kind==ckit::token_kind::newline)--end;
    if(end && ckit::equal(c.text(c.token_at(end-1)),ckit::literal(";")))--end;
    f.outcome=f.operation==fixture::mode::ranges
      ? l::compose_original_arguments(c,0,end,f.ranges)
      : l::recognize_expression_command(c,0,end,f.roles);
    return;
  }
  if(ckit::equal(c.text(c.token_at(0)),ckit::literal("predecessor")))return;
  for(size_t i=0;i<f.extra_reads;++i)c.read({},0x6578707200000000ULL+i);
  ckit::region_handle previous{};
  for(size_t i=0;i<c.owner().region_count();++i){auto at=c.owner().region(i).handle;
    if(at==c.subject().handle)break; previous=at;}
  const g::input_binding inputs[]{{c.subject().handle,true},{previous,bool(previous)}};
  f.outcome=g::apply(l::expression_command_semantics(),{inputs,2,{},leaf,&f,f.actions},c,d);
}
ckit::options options(){ckit::options o{};o.budget.source_bytes=4096;o.budget.regions=16;
  o.budget.tokens=256;o.budget.facts=128;o.budget.rules=1;return o;}
uint32_t install(ckit::graph& graph,fixture& f,const char* source){uint32_t id{};
  CHECK(graph.valid() && graph.add_rule({0x657870726772616dULL,rule,&f},&id)==ckit::result::ok);
  CHECK(graph.set_source(ckit::literal(source))==ckit::result::ok);return id;}
void commit(ckit::graph& graph,uint32_t id,ckit::region_handle owner){ckit::delta d;
  CHECK(graph.prepare(id,owner,d)==ckit::result::ok && graph.commit(d)==ckit::result::ok);}
void publish(ckit::graph& graph,ckit::region_handle owner,uint64_t kind,uint64_t count){
  ckit::fact_value v{};v.words[0]=kind;v.words[5]=count;
  v.words[1]=11;v.words[2]=12;v.words[3]=21;v.words[4]=22;
  CHECK(graph.publish_fact(owner,l::syntax_key,v,ckit::fact_domain::syntax)==ckit::result::ok);
}
void components(){
  struct example{ckit::token_kind kind;const char* text;uint32_t id;};
  const example cases[]{{ckit::token_kind::punctuation,"(",1},{ckit::token_kind::punctuation,")",2},
    {ckit::token_kind::punctuation,",",3},{ckit::token_kind::identifier,"name",4},
    {ckit::token_kind::identifier,"(",4},{ckit::token_kind::quoted,")",4}};
  for(auto const& e:cases){const g::token_view token{e.kind,ckit::literal(e.text)};
    const g::token_stream input{&token,1,[](void const* p,size_t) noexcept{return *static_cast<g::token_view const*>(p);}};
    uint32_t id=99;CHECK(l::recognize_argument_component(input,0,id)==g::status::matched && id==e.id);}
  using a=l::argument_action;
  const a outer[]{a::enter,a::reject,a::separate,a::keep};
  const a nested[]{a::enter,a::leave,a::keep,a::keep};
  for(uint32_t i=1;i<=4;++i)CHECK(l::argument_boundary_semantics(i,false)==outer[i-1] &&
    l::argument_boundary_semantics(i,true)==nested[i-1]);
  CHECK(l::argument_boundary_semantics(99,false)==a::reject);
}
void original_ranges(){
  fixture f{};f.operation=fixture::mode::ranges;ckit::graph graph{options()};
  const auto id=install(graph,f,"anything(a,b,(1+2)*3,4);");const auto owner=graph.region(0).handle;
  commit(graph,id,owner);CHECK(f.outcome==g::status::matched && f.ranges.count==4);
  const size_t starts[]{2,4,6,14},ends[]{3,5,13,15},separators[]{3,5,13};
  for(size_t i=0;i<4;++i)CHECK(f.ranges.ranges[i].present && f.ranges.ranges[i].begin==starts[i] && f.ranges.ranges[i].end==ends[i]);
  for(size_t i=0;i<3;++i)CHECK(f.ranges.separators[i]==separators[i]);
  const auto actual=graph.grammarlet(owner,f.ranges.wrapper.index);
  CHECK(actual.handle==f.ranges.wrapper && actual.handle.owner==owner && actual.closed &&
    actual.kind==ckit::grammarlet_kind::parentheses && actual.first_token==1 && actual.token_count==15);
  CHECK(actual.parent && graph.grammarlet(owner,actual.parent.index).kind==ckit::grammarlet_kind::region);
  const auto retired=f.ranges.wrapper;
  CHECK(graph.replace(0,8,ckit::literal("whatever"))==ckit::result::ok && !graph.contains(retired.owner));
  const char* good[]{"unknown();","unknown(\na,\n(b,\nc),d\n);","unknown(a,[1,2]);"};
  const size_t counts[]{0,3,3}; // Brackets do NOT hide commas in the old language.
  for(size_t i=0;i<3;++i){fixture q{};q.operation=fixture::mode::ranges;ckit::graph g2{options()};
    const auto r=install(g2,q,good[i]);commit(g2,r,g2.region(0).handle);
    CHECK(q.outcome==g::status::matched && q.ranges.count==counts[i]);}
  const char* bad[]{"unknown(a,,b);","unknown(a,b,);","unknown(a)(b);","unknown a;"};
  for(auto s:bad){fixture q{};q.operation=fixture::mode::ranges;ckit::graph g2{options()};
    const auto r=install(g2,q,s);commit(g2,r,g2.region(0).handle);CHECK(q.outcome==g::status::native_error);}
}
void whole_roles(){
  struct example{const char* source;uint64_t kind,count;};
  const example cases[]{{"sample(a,b,0,1);",5,2},{"sample_batch(a,b,0,1,2);",17,3},
    {"extract(a,b,2);",20,1},{"extract_many(a,b,2);",22,1},{"extract_many(a,b,2,3);",22,2},
    {"extract_many(a,b,2,3,4);",22,3},{"extract_many(a,b,2,3,4,5);",22,4},
    // Numeric refinement belongs to MAIN, not this coarse role helper.
    {"sample(a,b,1+,2);",5,2}};
  for(auto const& e:cases){fixture f{};ckit::graph graph{options()};const auto id=install(graph,f,e.source);
    const auto owner=graph.region(0).handle;commit(graph,id,owner);
    CHECK(f.outcome==g::status::matched && f.roles.kind==e.kind && f.roles.number_count==e.count &&
      f.roles.candidates==(uint64_t{1}<<(e.kind-1)) && f.roles.arguments.count==e.count+2);
    for(size_t i=0;i<2;++i){auto r=f.roles.names[i];CHECK(r.present && r.end==r.begin+1);
      auto text=graph.token_text(graph.region_token(owner,r.begin));CHECK(text.size==1 && text.data[0]==char('a'+i));}
    for(size_t i=0;i<e.count;++i)CHECK(f.roles.expressions[i].present && f.roles.expressions[i].begin<f.roles.expressions[i].end);
    CHECK(!graph.fact(owner,l::syntax_key).present && !graph.fact(owner,l::command_key).present);}
  const char* bad[]{"sample(a,b,0);","sample_batch(a,b,0,1,2,3);","extract_many(a,b,1,2,3,4,5);",
    "sample(a+b,b,0,1);","extract(a,(b),0);","extract_many(a,b,);"};
  for(auto s:bad){fixture f{};ckit::graph graph{options()};const auto id=install(graph,f,s);
    commit(graph,id,graph.region(0).handle);CHECK(f.outcome==g::status::native_error);}
  fixture f{};ckit::graph graph{options()};const auto id=install(graph,f,"merge(a,b);");
  commit(graph,id,graph.region(0).handle);CHECK(f.outcome==g::status::no_match);
}
void clauses(){
  const uint64_t cases[][3]{{5,2,0},{17,3,2},{20,1,0},{22,1,1},{22,2,1},{22,3,1},{22,4,1}};
  for(auto const& e:cases){fixture f{};f.operation=fixture::mode::meaning;ckit::graph graph{options()};
    const auto id=install(graph,f,"use;");const auto owner=find(graph,"use");publish(graph,owner,e[0],e[1]);commit(graph,id,owner);
    const auto value=graph.fact(owner,l::command_key);CHECK(f.outcome==g::status::matched && value.present && f.native_calls==1 && f.action==e[2]);
    CHECK(value.value.words[0]==e[0] && value.value.words[5]==e[1] && value.value.words[14]==7 && value.value.words[15]==0);
    CHECK(value.value.words[1]==11 && value.value.words[2]==12 && value.value.words[3]==21 && value.value.words[4]==22);}
  const uint64_t bad[][2]{{5,1},{17,4},{20,2},{22,0},{22,5},{16,2}};
  for(auto const& e:bad){fixture f{};f.operation=fixture::mode::meaning;ckit::graph graph{options()};
    const auto id=install(graph,f,"use;");const auto owner=find(graph,"use");publish(graph,owner,e[0],e[1]);commit(graph,id,owner);
    CHECK(f.outcome==g::status::no_match && !f.native_calls && !graph.fact(owner,l::command_key).present);}
}
void dependencies(size_t workers){
  fixture f{};f.operation=fixture::mode::meaning;ckit::graph graph{options()};const auto id=install(graph,f,"predecessor; use;");
  const auto prior=find(graph,"predecessor"),owner=find(graph,"use");commit(graph,id,owner);
  CHECK(f.outcome==g::status::blocked && !f.native_calls);publish(graph,owner,17,3);commit(graph,id,owner);
  CHECK(f.outcome==g::status::blocked && !f.native_calls);ckit::delta pending;
  CHECK(graph.prepare(id,owner,pending)==ckit::result::ok && graph.publish_fact(prior,l::command_key,{})==ckit::result::ok);
  CHECK(graph.commit(pending)==ckit::result::stale);commit(graph,id,owner);
  CHECK(f.outcome==g::status::matched && graph.fact(owner,l::command_key).value.words[14]==7);
  ckit::delta old;CHECK(graph.prepare(id,owner,old)==ckit::result::ok);ckit::fact_value changed{};changed.words[14]=40;
  CHECK(graph.publish_fact(prior,l::command_key,changed)==ckit::result::ok && graph.commit(old)==ckit::result::stale);
  CHECK(!graph.fact(owner,l::command_key).present && graph.run(workers).status==ckit::result::ok);
  CHECK(graph.fact(owner,l::command_key).value.words[14]==47);
  const auto calls=graph.counters().rule_calls;CHECK(graph.run(workers).status==ckit::result::ok && graph.counters().rule_calls==calls);
  CHECK(graph.erase_fact(prior,l::command_key)==ckit::result::ok);commit(graph,id,owner);CHECK(f.outcome==g::status::blocked);
  CHECK(graph.publish_fact(prior,l::command_key,{})==ckit::result::ok && graph.run(workers).status==ckit::result::ok);
  const g::native_result modes[]{g::native_result::blocked,g::native_result::error};
  for(auto mode:modes){f.leaf_result=mode;
    CHECK(graph.erase_fact(owner,l::command_key)==ckit::result::ok);commit(graph,id,owner);
    CHECK(f.outcome==(mode==g::native_result::blocked?g::status::blocked:g::status::native_error) && !graph.fact(owner,l::command_key).present);}
}
void read_budget(){for(size_t extra=22;extra<=23;++extra){fixture f{};f.operation=fixture::mode::meaning;f.extra_reads=extra;
  ckit::graph graph{options()};const auto id=install(graph,f,"predecessor; use;");auto owner=find(graph,"use");
  publish(graph,owner,5,2);CHECK(graph.publish_fact(find(graph,"predecessor"),l::command_key,{})==ckit::result::ok);
  ckit::delta d;const auto expected=extra==22?ckit::result::ok:ckit::result::exhausted;
  CHECK(graph.prepare(id,owner,d)==expected && graph.commit(d)==expected && f.native_calls==1);
  CHECK(graph.fact(owner,l::command_key).present==(extra==22));}}
}
int main(){components();original_ranges();whole_roles();clauses();dependencies(1);dependencies(4);read_budget();
  puts("original argument components/real wrappers/coarse roles/separate meaning dependencies checked");}
