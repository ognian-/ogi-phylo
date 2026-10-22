// Private grammar contracts; public command tests separately exercise folding,
// workspace dispatch and scientific results. No invented inner semantic fact.
#include "../src/larch3_grammar.hpp"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
namespace {
namespace g=ckit::grammar;
namespace l=ogi_phylo::larch3::grammar_detail;
#define CHECK(v) do { if (!(v)) { fprintf(stderr,"checkpoint grammar:%d: %s\n",__LINE__,#v); abort(); } } while(false)
struct fixture {
  bool meaning{},wrong_parent{};
  uint64_t kind{l::merger_walk_checkpoints_kind},calls{};
  size_t extra_reads{};
  g::status outer_status{},inner_status{};
  l::budgeted_command_syntax outer{};
  l::budget_literal_syntax inner{};
};
ckit::options options() { ckit::options o{}; o.budget.source_bytes=4096;o.budget.regions=16;
  o.budget.tokens=256;o.budget.facts=128;o.budget.rules=1;return o; }
ckit::region_handle find(ckit::graph const& graph,const char* text) {
  for(size_t i=0;i<graph.region_count();++i) { const auto at=graph.region(i).handle;
    if(ckit::equal(graph.token_text(graph.region_token(at,0)),ckit::literal(text)))return at; }
  return {};
}
g::native_result leaf(ckit::context&,void* state,uint16_t action,
    ckit::fact_value const* inputs,size_t count,ckit::fact_value& output,ckit::diagnostic&) noexcept {
  auto& f=*static_cast<fixture*>(state);CHECK(inputs && count==2);
  CHECK(action==(f.kind==l::merger_walk_checkpoints_kind?1:0));
  ++f.calls;output.words[14]=inputs[1].words[14]+23;return g::native_result::ready;
}
void rule(ckit::context& c,ckit::delta& d,void* state) noexcept {
  auto& f=*static_cast<fixture*>(state);
  if(!f.meaning) {
    size_t end=c.token_count();while(end && c.token_at(end-1).kind==ckit::token_kind::newline)--end;
    if(end && ckit::equal(c.text(c.token_at(end-1)),ckit::literal(";")))--end;
    f.outer_status=l::recognize_budgeted_command(c,0,end,f.outer);
    if(f.outer_status!=g::status::matched)return;
    auto parent=f.outer.outer.wrapper;
    if(f.wrong_parent)parent=c.owner().grammarlet(parent.owner,parent.index).parent;
    f.inner_status=l::recognize_budget_literal(c,f.outer.budget_range,parent,f.inner);return;
  }
  if(ckit::equal(c.text(c.token_at(0)),ckit::literal("prior")))return;
  for(size_t i=0;i<f.extra_reads;++i)c.read({},0x636865636b000000ULL+i);
  ckit::region_handle prior{};for(size_t i=0;i<c.owner().region_count();++i) {
    const auto at=c.owner().region(i).handle;if(at==c.subject().handle)break;prior=at; }
  const g::input_binding inputs[]{{c.subject().handle,true},{prior,bool(prior)}};
  f.inner_status=g::apply(l::budgeted_command_semantics(f.kind),{inputs,2,{},leaf,&f,2},c,d);
}
uint32_t install(ckit::graph& graph,fixture& f,const char* text) { uint32_t id{};
  CHECK(graph.valid() && graph.add_rule({0x636865636b677261ULL,rule,&f},&id)==ckit::result::ok);
  CHECK(graph.set_source(ckit::literal(text))==ckit::result::ok);return id; }
void commit(ckit::graph& graph,uint32_t id,ckit::region_handle at) { ckit::delta d;
  CHECK(graph.prepare(id,at,d)==ckit::result::ok && graph.commit(d)==ckit::result::ok); }
ckit::fact_value syntax(uint64_t kind) { ckit::fact_value v{};v.words[0]=kind;v.words[5]=9;v.words[15]=1;return v; }
void publish(ckit::graph& graph,ckit::region_handle at,uint64_t kind) {
  CHECK(graph.publish_fact(at,l::syntax_key,syntax(kind),ckit::fact_domain::syntax)==ckit::result::ok); }
void ownership() {
  const char* text="merger_walk_checkpoints(m,1,2,3,4,5,6,budget(7,8,9));";
  const bool parents[]{false,true};
  for(bool wrong:parents) { fixture f{};f.wrong_parent=wrong;ckit::graph graph{options()};
    const auto id=install(graph,f,text);const auto at=graph.region(0).handle;commit(graph,id,at);
    CHECK(f.outer_status==g::status::matched && f.outer.kind==50 && f.outer.candidates==(uint64_t{1}<<49));
    CHECK(f.outer.outer.count==8 && f.outer.name.begin==2 && f.outer.name.end==3 &&
      f.outer.budget_range.begin==16 && f.outer.budget_range.end==24);
    CHECK(f.inner_status==(wrong?g::status::native_error:g::status::matched));
    if(!wrong) { const auto outer=graph.grammarlet(at,f.outer.outer.wrapper.index);
      const auto inner=graph.grammarlet(at,f.inner.inner.wrapper.index);
      CHECK(outer.first_token==1 && outer.token_count==24 && inner.first_token==17 && inner.token_count==7 && inner.parent==outer.handle);
      CHECK(f.inner.inner.count==3 && f.inner.expressions[0].begin==18 && f.inner.expressions[2].end==23); }
    CHECK(!graph.fact(at,l::syntax_key).present && !graph.fact(at,l::command_key).present);
  }
  CHECK(!strcmp(l::budgeted_command_signature(),l::budgeted_command_signature(l::merger_walk_budgeted_kind)));
  CHECK(&l::budgeted_command_semantics()==&l::budgeted_command_semantics(l::merger_walk_budgeted_kind));
  CHECK(&l::budgeted_command_semantics()!=&l::budgeted_command_semantics(l::merger_walk_checkpoints_kind));
}
void dependencies(size_t workers) { fixture f{};f.meaning=true;ckit::graph graph{options()};
  const auto id=install(graph,f,"prior; use;");const auto prior=find(graph,"prior"),at=find(graph,"use");
  publish(graph,at,50);commit(graph,id,at);CHECK(f.inner_status==g::status::blocked && !f.calls);
  ckit::delta pending;CHECK(graph.prepare(id,at,pending)==ckit::result::ok);
  CHECK(graph.publish_fact(prior,l::command_key,{})==ckit::result::ok && graph.commit(pending)==ckit::result::stale);
  CHECK(graph.run(workers).status==ckit::result::ok && graph.fact(at,l::command_key).value.words[14]==23);
  ckit::delta old;CHECK(graph.prepare(id,at,old)==ckit::result::ok);ckit::fact_value changed{};changed.words[14]=31;
  CHECK(graph.publish_fact(prior,l::command_key,changed)==ckit::result::ok && graph.commit(old)==ckit::result::stale && !graph.fact(at,l::command_key).present);
  CHECK(graph.run(workers).status==ckit::result::ok && graph.fact(at,l::command_key).value.words[14]==54);
  const auto calls=graph.counters().rule_calls;CHECK(graph.run(workers).status==ckit::result::ok && graph.counters().rule_calls==calls);
  CHECK(graph.erase_fact(prior,l::command_key)==ckit::result::ok);commit(graph,id,at);CHECK(f.inner_status==g::status::blocked);
  CHECK(graph.publish_fact(prior,l::command_key,{})==ckit::result::ok && graph.run(workers).status==ckit::result::ok && graph.fact(at,l::command_key).present);
}
void exact_meaning() {
  const uint64_t invalid[][2]{{0,49},{0,51},{5,8},{5,10},{15,0},{15,2}};
  for(auto const& row:invalid) { fixture f{};f.meaning=true;ckit::graph graph{options()};const auto id=install(graph,f,"use;");
    const auto at=find(graph,"use");auto v=syntax(50);v.words[row[0]]=row[1];
    CHECK(graph.publish_fact(at,l::syntax_key,v,ckit::fact_domain::syntax)==ckit::result::ok);commit(graph,id,at);
    CHECK(f.inner_status==g::status::no_match && !f.calls && !graph.fact(at,l::command_key).present); }
  for(size_t extra=22;extra<=23;++extra) { fixture f{};f.meaning=true;f.extra_reads=extra;ckit::graph graph{options()};
    const auto id=install(graph,f,"prior; use;");const auto at=find(graph,"use");publish(graph,at,50);
    CHECK(graph.publish_fact(find(graph,"prior"),l::command_key,{})==ckit::result::ok);ckit::delta d;
    const auto expected=extra==22?ckit::result::ok:ckit::result::exhausted;
    CHECK(graph.prepare(id,at,d)==expected && graph.commit(d)==expected && f.calls==1);
    CHECK(graph.fact(at,l::command_key).present==(extra==22)); }
}
}
int main() { ownership();dependencies(1);dependencies(4);exact_meaning();puts("checkpoint grammar ownership, exact independent meaning and real dependencies checked"); }
