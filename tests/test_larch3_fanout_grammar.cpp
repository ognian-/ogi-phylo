// Isolated private grammar contracts. Actual command/CLI tests separately prove
// folding, public attempts and science; no synthetic inner semantic fact.
#include "../src/larch3_grammar.hpp"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
namespace {
namespace g=ckit::grammar;
namespace l=ogi_phylo::larch3::grammar_detail;
#define CHECK(v) do { if(!(v)){fprintf(stderr,"fanout grammar:%d: %s\n",__LINE__,#v);abort();} } while(false)
struct fixture { bool meaning{},wrong_parent{};size_t extra{};uint64_t calls{};
  g::status outer_status{},inner_status{};l::budgeted_command_syntax outer{};l::fanout_literal_syntax inner{}; };
ckit::options options(){ckit::options o{};o.budget.source_bytes=4096;o.budget.regions=16;
  o.budget.tokens=256;o.budget.facts=128;o.budget.rules=1;return o;}
ckit::region_handle find(ckit::graph const& graph,const char* name){for(size_t i=0;i<graph.region_count();++i){
  const auto at=graph.region(i).handle;if(ckit::equal(graph.token_text(graph.region_token(at,0)),ckit::literal(name)))return at;}return {};}
g::native_result leaf(ckit::context&,void* state,uint16_t action,ckit::fact_value const* in,size_t count,
                     ckit::fact_value& out,ckit::diagnostic&) noexcept {
  auto& f=*static_cast<fixture*>(state);CHECK(action==2 && in && count==2);++f.calls;
  out.words[14]=in[1].words[14]+23;return g::native_result::ready;
}
void rule(ckit::context& c,ckit::delta& d,void* state) noexcept {
  auto& f=*static_cast<fixture*>(state);
  if(!f.meaning){size_t end=c.token_count();while(end && c.token_at(end-1).kind==ckit::token_kind::newline)--end;
    if(end && ckit::equal(c.text(c.token_at(end-1)),ckit::literal(";")))--end;
    f.outer_status=l::recognize_budgeted_command(c,0,end,f.outer);if(f.outer_status!=g::status::matched)return;
    auto parent=f.outer.outer.wrapper;if(f.wrong_parent)parent=c.owner().grammarlet(parent.owner,parent.index).parent;
    f.inner_status=l::recognize_search_literal(c,f.outer.budget_range,parent,f.inner);return;}
  if(ckit::equal(c.text(c.token_at(0)),ckit::literal("prior")))return;
  for(size_t i=0;i<f.extra;++i)c.read({},0x66616e6f75740000ULL+i);
  ckit::region_handle prior{};for(size_t i=0;i<c.owner().region_count();++i){const auto at=c.owner().region(i).handle;
    if(at==c.subject().handle)break;prior=at;}
  const g::input_binding inputs[]{{c.subject().handle,true},{prior,bool(prior)}};
  f.inner_status=g::apply(l::budgeted_command_semantics(l::merger_walk_fanout_kind),{inputs,2,{},leaf,&f,3},c,d);
}
uint32_t install(ckit::graph& graph,fixture& f,const char* source){uint32_t id{};
  CHECK(graph.valid() && graph.add_rule({0x66616e6f75746772ULL,rule,&f},&id)==ckit::result::ok);
  CHECK(graph.set_source(ckit::literal(source))==ckit::result::ok);return id;}
void commit(ckit::graph& graph,uint32_t id,ckit::region_handle at){ckit::delta d;
  CHECK(graph.prepare(id,at,d)==ckit::result::ok && graph.commit(d)==ckit::result::ok);}
ckit::fact_value value(){ckit::fact_value v{};for(size_t i=0;i<16;++i)v.words[i]=100+i;
  v.words[0]=51;v.words[5]=10;v.words[15]=1;return v;}
void publish(ckit::graph& graph,ckit::region_handle at,ckit::fact_value const& v){
  CHECK(graph.publish_fact(at,l::syntax_key,v,ckit::fact_domain::syntax)==ckit::result::ok);}
void shape(){const bool wrongs[]{false,true};for(bool wrong:wrongs){fixture f{};f.wrong_parent=wrong;ckit::graph graph{options()};
    const auto id=install(graph,f,"merger_walk_fanout(m,1,2,3,4,5,6,search(7,8,9,10));");const auto at=graph.region(0).handle;commit(graph,id,at);
    CHECK(f.outer_status==g::status::matched && f.outer.kind==51 && f.outer.candidates==(uint64_t{1}<<50) && f.outer.outer.count==8);
    CHECK(f.outer.name.begin==2 && f.outer.name.end==3 && f.outer.budget_range.begin==16 && f.outer.budget_range.end==26);
    CHECK(f.inner_status==(wrong?g::status::native_error:g::status::matched));
    if(!wrong){const auto outer=graph.grammarlet(at,f.outer.outer.wrapper.index),inner=graph.grammarlet(at,f.inner.inner.wrapper.index);
      CHECK(outer.first_token==1 && outer.token_count==26 && inner.first_token==17 && inner.token_count==9 && inner.parent==outer.handle && f.inner.inner.count==4);
      for(size_t i=0;i<4;++i)CHECK(f.inner.expressions[i].begin==18+2*i && f.inner.expressions[i].end==19+2*i);}
    CHECK(!graph.fact(at,l::syntax_key).present && !graph.fact(at,l::command_key).present);}
  CHECK(strlen(l::budgeted_command_signature(51))==108 && strlen(l::budgeted_command_signature(51))+1<=112);
  CHECK(!strcmp(l::budgeted_command_signature(),l::budgeted_command_signature(49)));
  CHECK(&l::budgeted_command_semantics()==&l::budgeted_command_semantics(49));
  CHECK(&l::budgeted_command_semantics(51)!=&l::budgeted_command_semantics(49) && &l::budgeted_command_semantics(51)!=&l::budgeted_command_semantics(50));
  const uint8_t words[]{6,7,8,9,10,11,12,3,4,13};
  const l::budgeted_guard guards[]{l::budgeted_guard::none,l::budgeted_guard::none,l::budgeted_guard::none,l::budgeted_guard::count,
    l::budgeted_guard::radius,l::budgeted_guard::cap,l::budgeted_guard::steps,l::budgeted_guard::none,l::budgeted_guard::none,l::budgeted_guard::moves};
  for(size_t i=0;i<10;++i){const auto r=l::budgeted_numeric_rule(51,i);CHECK(r.word==words[i] && r.guard==guards[i]);}
}
void dependencies(size_t workers){fixture f{};f.meaning=true;ckit::graph graph{options()};const auto id=install(graph,f,"prior; use;");
  const auto at=find(graph,"use"),prior=find(graph,"prior");publish(graph,at,value());commit(graph,id,at);CHECK(f.inner_status==g::status::blocked && !f.calls);
  ckit::delta pending;CHECK(graph.prepare(id,at,pending)==ckit::result::ok);
  CHECK(graph.publish_fact(prior,l::command_key,{})==ckit::result::ok && graph.commit(pending)==ckit::result::stale);
  CHECK(graph.run(workers).status==ckit::result::ok && graph.fact(at,l::command_key).value.words[14]==23 && graph.fact(at,l::command_key).value.words[13]==113);
  ckit::delta old;CHECK(graph.prepare(id,at,old)==ckit::result::ok);ckit::fact_value changed{};changed.words[14]=31;
  CHECK(graph.publish_fact(prior,l::command_key,changed)==ckit::result::ok && graph.commit(old)==ckit::result::stale && !graph.fact(at,l::command_key).present);
  CHECK(graph.run(workers).status==ckit::result::ok && graph.fact(at,l::command_key).value.words[14]==54);
  const auto calls=graph.counters().rule_calls;CHECK(graph.run(workers).status==ckit::result::ok && graph.counters().rule_calls==calls);
  CHECK(graph.erase_fact(prior,l::command_key)==ckit::result::ok);commit(graph,id,at);CHECK(f.inner_status==g::status::blocked);
  CHECK(graph.publish_fact(prior,l::command_key,{})==ckit::result::ok && graph.run(workers).status==ckit::result::ok && graph.fact(at,l::command_key).present);
}
void exact_meaning(){const uint64_t bad[][2]{{0,49},{0,50},{5,9},{5,11},{15,0},{15,2}};
  for(auto const& item:bad){fixture f{};f.meaning=true;ckit::graph graph{options()};const auto id=install(graph,f,"use;");const auto at=find(graph,"use");
    auto v=value();v.words[item[0]]=item[1];publish(graph,at,v);commit(graph,id,at);CHECK(f.inner_status==g::status::no_match && !f.calls && !graph.fact(at,l::command_key).present);}
  for(size_t extra=22;extra<=23;++extra){fixture f{};f.meaning=true;f.extra=extra;ckit::graph graph{options()};const auto id=install(graph,f,"prior; use;");
    const auto at=find(graph,"use");publish(graph,at,value());CHECK(graph.publish_fact(find(graph,"prior"),l::command_key,{})==ckit::result::ok);
    ckit::delta d;const auto expected=extra==22?ckit::result::ok:ckit::result::exhausted;
    CHECK(graph.prepare(id,at,d)==expected && graph.commit(d)==expected && f.calls==1 && graph.fact(at,l::command_key).present==(extra==22));}
}
}
int main(){shape();dependencies(1);dependencies(4);exact_meaning();puts("fanout actual nested grammar, free word13, independent meaning and dependencies checked");}
