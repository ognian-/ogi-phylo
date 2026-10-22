// Private helper facts isolate authored structure/meaning. The actual command
// and CLI tests separately check no-fold error order and scientific dispatch.
#include "../src/larch3_grammar.hpp"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

namespace {
namespace g=ckit::grammar;
namespace l=ogi_phylo::larch3::grammar_detail;
[[noreturn]] void failed(const char* s,int line){fprintf(stderr,"budgeted grammar:%d: %s\n",line,s);abort();}
#define CHECK(v) do{if(!(v))failed(#v,__LINE__);}while(false)
struct fixture {
  enum class mode { outer,nested,wrong_parent,top_level_inner,meaning } operation{mode::nested};
  l::budgeted_command_syntax outer{};
  l::budget_literal_syntax inner{};
  g::status outer_status{},inner_status{};
  g::native_result result{g::native_result::ready};
  uint64_t calls{};
  size_t extra_reads{};
};
ckit::options options(){ckit::options o{};o.budget.source_bytes=4096;o.budget.regions=16;
  o.budget.tokens=256;o.budget.facts=128;o.budget.rules=1;return o;}
ckit::region_handle find(ckit::graph const& graph,const char* text){
  for(size_t i=0;i<graph.region_count();++i){const auto owner=graph.region(i).handle;
    if(ckit::equal(graph.token_text(graph.region_token(owner,0)),ckit::literal(text)))return owner;}
  return {};
}
g::native_result leaf(ckit::context&,void* opaque,uint16_t action,
    ckit::fact_value const* inputs,size_t count,ckit::fact_value& out,ckit::diagnostic& error) noexcept {
  auto& f=*static_cast<fixture*>(opaque);CHECK(inputs && count==2 && action==0);
  ++f.calls;out.words[14]=inputs[1].words[14]+17;
  if(f.result==g::native_result::error)memcpy(error.message,"budgeted selected leaf",23);
  return f.result;
}
void rule(ckit::context& c,ckit::delta& d,void* opaque) noexcept {
  auto& f=*static_cast<fixture*>(opaque);
  if(f.operation!=fixture::mode::meaning){
    size_t end=c.token_count();while(end && c.token_at(end-1).kind==ckit::token_kind::newline)--end;
    if(end && ckit::equal(c.text(c.token_at(end-1)),ckit::literal(";")))--end;
    f.outer_status=l::recognize_budgeted_command(c,0,end,f.outer);
    if(f.outer_status!=g::status::matched || f.operation==fixture::mode::outer)return;
    auto parent=f.outer.outer.wrapper;
    if(f.operation==fixture::mode::wrong_parent)parent=c.owner().grammarlet(parent.owner,parent.index).parent;
    if(f.operation==fixture::mode::top_level_inner){l::original_arguments ignored{};
      f.inner_status=l::compose_original_arguments(c,f.outer.budget_range.begin,f.outer.budget_range.end,ignored);
    }else f.inner_status=l::recognize_budget_literal(c,f.outer.budget_range,parent,f.inner);
    return;
  }
  if(ckit::equal(c.text(c.token_at(0)),ckit::literal("prior")))return;
  for(size_t i=0;i<f.extra_reads;++i)c.read({},0x6275646765740000ULL+i);
  ckit::region_handle previous{};
  for(size_t i=0;i<c.owner().region_count();++i){const auto at=c.owner().region(i).handle;
    if(at==c.subject().handle)break;previous=at;}
  const g::input_binding inputs[]{{c.subject().handle,true},{previous,bool(previous)}};
  f.inner_status=g::apply(l::budgeted_command_semantics(),{inputs,2,{},leaf,&f,1},c,d);
}
uint32_t install(ckit::graph& graph,fixture& f,const char* text){uint32_t id{};
  CHECK(graph.valid() && graph.add_rule({0x627564676772616dULL,rule,&f},&id)==ckit::result::ok);
  CHECK(graph.set_source(ckit::literal(text))==ckit::result::ok);return id;}
void commit(ckit::graph& graph,uint32_t id,ckit::region_handle owner){ckit::delta d;
  CHECK(graph.prepare(id,owner,d)==ckit::result::ok && graph.commit(d)==ckit::result::ok);}
const char* literal="merger_walk_budgeted(m,1,2,3,4,5,6,budget(7,8,9));";
void ranges(){fixture f{};ckit::graph graph{options()};const auto id=install(graph,f,literal);
  const auto owner=graph.region(0).handle;commit(graph,id,owner);
  CHECK(f.outer_status==g::status::matched && f.inner_status==g::status::matched &&
    f.outer.kind==49 && f.outer.candidates==(uint64_t{1}<<48) && f.outer.outer.count==8 && f.inner.inner.count==3);
  CHECK(f.outer.name.present && f.outer.name.begin==2 && f.outer.name.end==3 &&
    f.outer.budget_range.present && f.outer.budget_range.begin==16 && f.outer.budget_range.end==24);
  for(size_t i=0;i<6;++i)CHECK(f.outer.expressions[i].present &&
    f.outer.expressions[i].begin==4+2*i && f.outer.expressions[i].end==5+2*i);
  for(size_t i=0;i<3;++i)CHECK(f.inner.expressions[i].present &&
    f.inner.expressions[i].begin==18+2*i && f.inner.expressions[i].end==19+2*i);
  const auto outer=graph.grammarlet(owner,f.outer.outer.wrapper.index),inner=graph.grammarlet(owner,f.inner.inner.wrapper.index);
  CHECK(outer.handle==f.outer.outer.wrapper && outer.handle.owner==owner && outer.closed && outer.first_token==1 && outer.token_count==24);
  CHECK(inner.handle==f.inner.inner.wrapper && inner.handle.owner==owner && inner.closed && inner.first_token==17 && inner.token_count==7 &&
    inner.parent==outer.handle && outer.parent && graph.grammarlet(owner,outer.parent.index).kind==ckit::grammarlet_kind::region);
  CHECK(!graph.fact(owner,l::syntax_key).present && !graph.fact(owner,l::command_key).present);
  CHECK(graph.replace(0,1,ckit::literal("x"))==ckit::result::ok && !graph.contains(owner));
  const fixture::mode modes[]{fixture::mode::wrong_parent,fixture::mode::top_level_inner};
  for(auto mode:modes){fixture q{};q.operation=mode;ckit::graph other{options()};const auto r=install(other,q,literal);
    commit(other,r,other.region(0).handle);CHECK(q.outer_status==g::status::matched && q.inner_status==g::status::native_error);}
}
void staged_syntax(){
  const char* structural[]{
    "merger_walk_budgeted(m,1+,2,3,4,5,6,budget(7,8,9));",
    "merger_walk_budgeted(m,1,2,3,4,5,6,budget(7+,8,9));",
    "merger_walk_budgeted(m,1,2,3,4,5,6,budget((7+\n1),8,9));"
  }; // Coarse helpers deliberately do not validate numeric syntax or fold.
  for(size_t i=0;i<3;++i){fixture f{};ckit::graph graph{options()};const auto id=install(graph,f,structural[i]);
    const auto owner=graph.region(0).handle;commit(graph,id,owner);
    CHECK(f.outer_status==g::status::matched && f.inner_status==g::status::matched);
    if(i==2)CHECK(f.inner.expressions[0].begin==18 && f.inner.expressions[0].end==24 &&
      graph.region_token(owner,21).kind==ckit::token_kind::newline);}
  const char* inner_bad[]{
    "merger_walk_budgeted(m,1,2,3,4,5,6,budget(7,8));",
    "merger_walk_budgeted(m,1,2,3,4,5,6,budget(7,,9));",
    "merger_walk_budgeted(m,1,2,3,4,5,6,budget(7,8,9,10));",
    "merger_walk_budgeted(m,1,2,3,4,5,6,budget(7,8,9)(x));"
  };
  for(auto text:inner_bad){fixture f{};ckit::graph graph{options()};const auto id=install(graph,f,text);
    commit(graph,id,graph.region(0).handle);CHECK(f.outer_status==g::status::matched && f.inner_status==g::status::native_error);}
  const char* outer_bad[]{"merger_walk_budgeted(m,1,2,3,4,5,budget(7,8,9));",
    "merger_walk_budgeted((m),1,2,3,4,5,6,budget(7,8,9));",
    "merger_walk_budgeted(m,1,2,3,4,5,6,budget(7,8,9),10);"};
  for(auto text:outer_bad){fixture f{};f.operation=fixture::mode::outer;ckit::graph graph{options()};const auto id=install(graph,f,text);
    commit(graph,id,graph.region(0).handle);CHECK(f.outer_status==g::status::native_error);}
  fixture unrelated{};ckit::graph graph{options()};const auto id=install(graph,unrelated,"merge(a,b);");
  commit(graph,id,graph.region(0).handle);CHECK(unrelated.outer_status==g::status::no_match);
}
ckit::fact_value value(){ckit::fact_value v{};for(size_t i=0;i<16;++i)v.words[i]=100+i;
  v.words[0]=49;v.words[5]=9;v.words[15]=1;return v;}
void publish(ckit::graph& graph,ckit::region_handle owner,ckit::fact_value const& v){
  CHECK(graph.publish_fact(owner,l::syntax_key,v,ckit::fact_domain::syntax)==ckit::result::ok);}
void meanings(){fixture f{};f.operation=fixture::mode::meaning;ckit::graph graph{options()};
  const auto id=install(graph,f,"use;");const auto owner=find(graph,"use");const auto v=value();publish(graph,owner,v);commit(graph,id,owner);
  const auto output=graph.fact(owner,l::command_key);CHECK(f.inner_status==g::status::matched && f.calls==1 && output.present);
  for(size_t i=0;i<16;++i)CHECK(output.value.words[i]==(i==14?17:v.words[i]));
  const uint64_t bad[][2]{{0,48},{5,7},{5,8},{5,10},{15,0},{15,2}};
  for(auto const& row:bad){fixture q{};q.operation=fixture::mode::meaning;ckit::graph other{options()};
    const auto r=install(other,q,"use;");const auto at=find(other,"use");auto invalid=value();invalid.words[row[0]]=row[1];
    publish(other,at,invalid);commit(other,r,at);CHECK(q.inner_status==g::status::no_match && !q.calls && !other.fact(at,l::command_key).present);}
  const uint8_t words[]{6,7,8,9,10,11,12,3,4};
  const l::budgeted_guard guards[]{l::budgeted_guard::none,l::budgeted_guard::none,l::budgeted_guard::none,
    l::budgeted_guard::count,l::budgeted_guard::radius,l::budgeted_guard::cap,l::budgeted_guard::steps,
    l::budgeted_guard::none,l::budgeted_guard::none};
  for(size_t i=0;i<9;++i){const auto rule=l::budgeted_numeric_rule(i);CHECK(rule.word==words[i] && rule.guard==guards[i]);}
}
void dependencies(size_t workers){fixture f{};f.operation=fixture::mode::meaning;ckit::graph graph{options()};
  const auto id=install(graph,f,"prior; use;");const auto prior=find(graph,"prior"),owner=find(graph,"use");
  commit(graph,id,owner);CHECK(f.inner_status==g::status::blocked && !f.calls);publish(graph,owner,value());
  commit(graph,id,owner);CHECK(f.inner_status==g::status::blocked && !f.calls);ckit::delta pending;
  CHECK(graph.prepare(id,owner,pending)==ckit::result::ok && graph.publish_fact(prior,l::command_key,{})==ckit::result::ok &&
    graph.commit(pending)==ckit::result::stale);commit(graph,id,owner);
  CHECK(f.inner_status==g::status::matched && graph.fact(owner,l::command_key).value.words[14]==17);
  ckit::delta old;CHECK(graph.prepare(id,owner,old)==ckit::result::ok);ckit::fact_value changed{};changed.words[14]=30;
  CHECK(graph.publish_fact(prior,l::command_key,changed)==ckit::result::ok && graph.commit(old)==ckit::result::stale &&
    !graph.fact(owner,l::command_key).present && graph.run(workers).status==ckit::result::ok);
  CHECK(graph.fact(owner,l::command_key).value.words[14]==47);
  const auto calls=graph.counters().rule_calls;CHECK(graph.run(workers).status==ckit::result::ok && graph.counters().rule_calls==calls);
  CHECK(graph.erase_fact(prior,l::command_key)==ckit::result::ok);commit(graph,id,owner);CHECK(f.inner_status==g::status::blocked);
  CHECK(graph.publish_fact(prior,l::command_key,{})==ckit::result::ok && graph.run(workers).status==ckit::result::ok);
  const g::native_result modes[]{g::native_result::blocked,g::native_result::error};
  for(auto mode:modes){f.result=mode;CHECK(graph.erase_fact(owner,l::command_key)==ckit::result::ok);commit(graph,id,owner);
    CHECK(f.inner_status==(mode==g::native_result::blocked?g::status::blocked:g::status::native_error) && !graph.fact(owner,l::command_key).present);}
}
void read_budget(){for(size_t extra=22;extra<=23;++extra){fixture f{};f.operation=fixture::mode::meaning;f.extra_reads=extra;
  ckit::graph graph{options()};const auto id=install(graph,f,"prior; use;");const auto owner=find(graph,"use");
  publish(graph,owner,value());CHECK(graph.publish_fact(find(graph,"prior"),l::command_key,{})==ckit::result::ok);
  ckit::delta d;const auto expected=extra==22?ckit::result::ok:ckit::result::exhausted;
  CHECK(graph.prepare(id,owner,d)==expected && graph.commit(d)==expected && f.calls==1);
  CHECK(graph.fact(owner,l::command_key).present==(extra==22));}}
}
int main(){ranges();staged_syntax();meanings();dependencies(1);dependencies(4);read_budget();
  puts("nested budgeted grammar ownership, staged roles and independent meaning checked");}
