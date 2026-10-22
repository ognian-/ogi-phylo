// Real compiled private syntax/meaning; command/CLI tests own typed science.
#include "../src/larch3_grammar.hpp"
#include <ogi_phylo/larch3.hpp>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

namespace {
namespace g=ckit::grammar;
namespace l=ogi_phylo::larch3::grammar_detail;
#define CHECK(v) do { if (!(v)) { fprintf(stderr,"weighted grammar:%d: %s\n",__LINE__,#v); abort(); } } while (false)
static_assert(g::max_atoms==64 && 54<=g::max_atoms && 36<=g::max_atoms && 54+36>g::max_atoms);
static_assert(sizeof(ckit::fact_value{}.words)/sizeof(uint64_t)==16 && ckit::delta::max_reads==24);
struct fixture {
  enum class mode { syntax,wrong_parent,top_level,meaning } operation{mode::syntax};
  l::budgeted_command_syntax outer{};
  l::budget_literal_syntax budget{};
  l::fanout_literal_syntax search{};
  l::anneal_literal_syntax anneal{};
  g::status outer_status{},inner_status{};
  g::native_result result{g::native_result::ready};
  uint64_t target{53},calls{},seen_temperature{};
  size_t bindings{5},extra_reads{};
};
ckit::options options() {
  ckit::options o{}; o.budget.source_bytes=4096; o.budget.regions=16;
  o.budget.tokens=256; o.budget.facts=128; o.budget.rules=1; return o;
}
ckit::region_handle find(const ckit::graph& graph,const char* text) {
  for (size_t i=0;i<graph.region_count();++i) {
    const auto at=graph.region(i).handle;
    if (ckit::equal(graph.token_text(graph.region_token(at,0)),ckit::literal(text))) return at;
  }
  return {};
}
g::native_result leaf(ckit::context&,void* opaque,uint16_t action,const ckit::fact_value* inputs,
                     size_t count,ckit::fact_value& output,ckit::diagnostic& error) noexcept {
  auto& f=*static_cast<fixture*>(opaque); CHECK(inputs && count==2 && action==f.target-49);
  ++f.calls; f.seen_temperature=inputs[0].words[5]; output.words[14]=inputs[1].words[14]+37;
  if (f.result==g::native_result::error) memcpy(error.message,"weighted selected leaf",23);
  return f.result;
}
void rule(ckit::context& c,ckit::delta& d,void* opaque) noexcept {
  auto& f=*static_cast<fixture*>(opaque);
  if (f.operation!=fixture::mode::meaning) {
    size_t end=c.token_count(); while (end && c.token_at(end-1).kind==ckit::token_kind::newline) --end;
    if (end && ckit::equal(c.text(c.token_at(end-1)),ckit::literal(";"))) --end;
    f.outer_status=l::recognize_budgeted_command(c,0,end,f.outer);
    if (f.outer_status!=g::status::matched) return;
    auto parent=f.outer.outer.wrapper;
    if (f.operation==fixture::mode::wrong_parent) parent=c.owner().grammarlet(parent.owner,parent.index).parent;
    if (f.operation==fixture::mode::top_level) {
      l::original_arguments ignored{};
      f.inner_status=l::compose_original_arguments(c,f.outer.budget_range.begin,f.outer.budget_range.end,ignored);
    } else if (f.outer.kind<=50) f.inner_status=l::recognize_budget_literal(c,f.outer.budget_range,parent,f.budget);
    else if (f.outer.kind<=52) f.inner_status=l::recognize_search_literal(c,f.outer.budget_range,parent,f.search);
    else f.inner_status=l::recognize_anneal_literal(c,f.outer.budget_range,parent,f.anneal);
    return;
  }
  if (ckit::equal(c.text(c.token_at(0)),ckit::literal("prior"))) return;
  for (size_t i=0;i<f.extra_reads;++i) c.read({},0x7765696768740000ULL+i);
  ckit::region_handle previous{};
  for (size_t i=0;i<c.owner().region_count();++i) {
    const auto at=c.owner().region(i).handle; if (at==c.subject().handle) break; previous=at;
  }
  const g::input_binding inputs[]{{c.subject().handle,true},{previous,bool(previous)}};
  f.inner_status=g::apply(l::budgeted_command_semantics(f.target),{inputs,2,{},leaf,&f,f.bindings},c,d);
}
uint32_t install(ckit::graph& graph,fixture& f,const char* source) {
  uint32_t id{}; CHECK(graph.valid() && graph.add_rule({0x7765696768746772ULL,rule,&f},&id)==ckit::result::ok);
  CHECK(graph.set_source(ckit::literal(source))==ckit::result::ok); return id;
}
void commit(ckit::graph& graph,uint32_t id,ckit::region_handle at) {
  ckit::delta d; CHECK(graph.prepare(id,at,d)==ckit::result::ok && graph.commit(d)==ckit::result::ok);
}
ckit::fact_value value(uint64_t kind=53,uint64_t temperature=1500) {
  ckit::fact_value out{}; for (size_t i=0;i<16;++i) out.words[i]=100+i;
  out.words[0]=kind; out.words[5]=kind==53?temperature:kind<=50?9:10; out.words[15]=1; return out;
}
void publish(ckit::graph& graph,ckit::region_handle at,const ckit::fact_value& v) {
  CHECK(graph.publish_fact(at,l::syntax_key,v,ckit::fact_domain::syntax)==ckit::result::ok);
}
const char* weighted="merger_walk_weighted(m,1,2,3,4,5,6,anneal(7,8,9,10,11));";
void groups_and_ranges() {
  const char* commands[]{"merger_walk_budgeted(m,1,2,3,4,5,6,budget(7,8,9));",
    "merger_walk_checkpoints(m,1,2,3,4,5,6,budget(7,8,9));",
    "merger_walk_fanout(m,1,2,3,4,5,6,search(7,8,9,10));",
    "merger_walk_checkpoints_fanout(m,1,2,3,4,5,6,search(7,8,9,10));",weighted};
  for (size_t i=0;i<5;++i) {
    fixture f{}; ckit::graph graph{options()}; const auto id=install(graph,f,commands[i]); const auto at=graph.region(0).handle;
    commit(graph,id,at);
    CHECK(f.outer_status==g::status::matched && f.inner_status==g::status::matched && f.outer.kind==49+i &&
      f.outer.candidates==(uint64_t{1}<<(48+i)) && f.outer.outer.count==8 && f.outer.name.begin==2 && f.outer.name.end==3);
    for (size_t j=0;j<6;++j) CHECK(f.outer.expressions[j].begin==4+2*j && f.outer.expressions[j].end==5+2*j);
    if (i==4) {
      const auto outer=graph.grammarlet(at,f.outer.outer.wrapper.index),inner=graph.grammarlet(at,f.anneal.inner.wrapper.index);
      CHECK(outer.closed && outer.first_token==1 && outer.token_count==28 && inner.closed && inner.first_token==17 &&
        inner.token_count==11 && inner.parent==outer.handle && f.anneal.inner.count==5 &&
        f.outer.budget_range.begin==16 && f.outer.budget_range.end==28);
      for (size_t j=0;j<5;++j) CHECK(f.anneal.expressions[j].begin==18+2*j && f.anneal.expressions[j].end==19+2*j);
    }
  }
  CHECK(strlen(l::budgeted_command_signature(53))==106 && strlen(l::budgeted_command_signature(53))+1<=112);
  CHECK(&l::budgeted_command_semantics(53)!=&l::budgeted_command_semantics(52));
  const auto& description=l::budgeted_command_semantics(53);
  CHECK(description.input_count==2 && description.count==1 && description.clauses[0].native_action==4 && description.output_key==l::command_key);
  const uint8_t words[]{6,7,8,9,10,11,12,3,4,5,13};
  const l::budgeted_guard guards[]{l::budgeted_guard::none,l::budgeted_guard::none,l::budgeted_guard::none,
    l::budgeted_guard::count,l::budgeted_guard::radius,l::budgeted_guard::cap,l::budgeted_guard::steps,
    l::budgeted_guard::none,l::budgeted_guard::none,l::budgeted_guard::none,l::budgeted_guard::cooling};
  for (size_t i=0;i<11;++i) { const auto r=l::budgeted_numeric_rule(53,i); CHECK(r.word==words[i] && r.guard==guards[i]); }
  const fixture::mode wrongs[]{fixture::mode::wrong_parent,fixture::mode::top_level};
  for (auto wrong:wrongs) { fixture f{}; f.operation=wrong; ckit::graph graph{options()}; const auto id=install(graph,f,weighted);
    commit(graph,id,graph.region(0).handle); CHECK(f.outer_status==g::status::matched && f.inner_status==g::status::native_error); }
}
void staged_syntax() {
  struct example { const char* source; g::status outer,inner; };
  const example cases[]{
    {"merger_walk_weighted(m,1+,2,3,4,5,6,anneal(7,8,9,10,11));",g::status::matched,g::status::matched},
    {"merger_walk_weighted(m,1,2,3,4,5,6,anneal(7,8,9,(10+\n1),11));",g::status::matched,g::status::matched},
    {"merger_walk_weighted(m,1,2,3,4,5,6,anneal(7,8,9,10));",g::status::matched,g::status::native_error},
    {"merger_walk_weighted(m,1,2,3,4,5,6,anneal(7,8,9,10,11)(x));",g::status::matched,g::status::native_error},
    {"merger_walk_weighted(m,1,2,3,4,5,anneal(7,8,9,10,11));",g::status::native_error,{}},
    {"merger_walk_weighted((m),1,2,3,4,5,6,anneal(7,8,9,10,11));",g::status::native_error,{}},
    {"unrelated(m,1);",g::status::no_match,{}}
  };
  for (const auto& item:cases) { fixture f{}; ckit::graph graph{options()}; const auto id=install(graph,f,item.source);
    commit(graph,id,graph.region(0).handle); CHECK(f.outer_status==item.outer);
    if (item.outer==g::status::matched) CHECK(f.inner_status==item.inner); }
}
void meanings() {
  constexpr uint64_t temperatures[]{0,11,1500,__UINT64_MAX__};
  for (auto temperature:temperatures) {
    fixture f{}; f.operation=fixture::mode::meaning; ckit::graph graph{options()}; const auto id=install(graph,f,"use;");
    const auto at=find(graph,"use"); const auto v=value(53,temperature); publish(graph,at,v); commit(graph,id,at);
    const auto output=graph.fact(at,l::command_key); CHECK(output.present && f.calls==1 && f.seen_temperature==temperature);
    for (size_t i=0;i<16;++i) CHECK(output.value.words[i]==(i==14?37:v.words[i]));
  }
  // Old layouts KEEP count-at5, unlike the new TEMP_MILLI slot.
  for (uint64_t kind=49;kind<=52;++kind) for (unsigned valid=0;valid<2;++valid) {
    fixture f{}; f.operation=fixture::mode::meaning; f.target=kind; ckit::graph graph{options()}; const auto id=install(graph,f,"use;");
    const auto at=find(graph,"use"); auto v=value(kind); if (!valid) v.words[5]=1500;
    publish(graph,at,v); commit(graph,id,at); CHECK(f.inner_status==(valid?g::status::matched:g::status::no_match) && f.calls==valid);
  }
  const uint64_t bad[][2]{{0,52},{0,54},{15,0},{15,2}};
  for (const auto& item:bad) { fixture f{}; f.operation=fixture::mode::meaning; ckit::graph graph{options()};
    const auto id=install(graph,f,"use;"); const auto at=find(graph,"use"); auto v=value(); v.words[item[0]]=item[1];
    publish(graph,at,v); commit(graph,id,at); CHECK(f.inner_status==g::status::no_match && !f.calls); }
  for (size_t bindings=4;bindings<=5;++bindings) { fixture f{}; f.operation=fixture::mode::meaning; f.bindings=bindings;
    ckit::graph graph{options()}; const auto id=install(graph,f,"use;"); const auto at=find(graph,"use"); publish(graph,at,value()); commit(graph,id,at);
    CHECK(f.inner_status==(bindings==4?g::status::invalid:g::status::matched) && f.calls==(bindings==5)); }
}
void dependencies(uint32_t workers) {
  fixture f{}; f.operation=fixture::mode::meaning; ckit::graph graph{options()}; const auto id=install(graph,f,"prior; use;");
  const auto prior=find(graph,"prior"),at=find(graph,"use"); publish(graph,at,value()); commit(graph,id,at);
  CHECK(f.inner_status==g::status::blocked && !f.calls); ckit::delta stale;
  CHECK(graph.prepare(id,at,stale)==ckit::result::ok && graph.publish_fact(prior,l::command_key,{})==ckit::result::ok && graph.commit(stale)==ckit::result::stale);
  CHECK(graph.run(workers).status==ckit::result::ok && graph.fact(at,l::command_key).value.words[14]==37);
  CHECK(graph.prepare(id,at,stale)==ckit::result::ok); ckit::fact_value changed{}; changed.words[14]=10;
  CHECK(graph.publish_fact(prior,l::command_key,changed)==ckit::result::ok && graph.commit(stale)==ckit::result::stale && !graph.fact(at,l::command_key).present);
  CHECK(graph.run(workers).status==ckit::result::ok && graph.fact(at,l::command_key).value.words[14]==47);
  const auto calls=graph.counters().rule_calls; CHECK(graph.run(workers).status==ckit::result::ok && graph.counters().rule_calls==calls);
  CHECK(graph.erase_fact(prior,l::command_key)==ckit::result::ok); commit(graph,id,at); CHECK(f.inner_status==g::status::blocked);
  CHECK(graph.publish_fact(prior,l::command_key,{})==ckit::result::ok && graph.run(workers).status==ckit::result::ok);
  CHECK(graph.prepare(id,at,stale)==ckit::result::ok && graph.replace(7,3,ckit::literal("next"))==ckit::result::ok &&
    !graph.contains(at) && graph.commit(stale)==ckit::result::stale && !graph.fact(find(graph,"next"),l::command_key).present);
  const g::native_result failures[]{g::native_result::blocked,g::native_result::error};
  for (auto result:failures) { fixture q{}; q.operation=fixture::mode::meaning; q.result=result; ckit::graph other{options()};
    const auto rule_id=install(other,q,"use;"); const auto owner=find(other,"use"); publish(other,owner,value()); commit(other,rule_id,owner);
    CHECK(q.calls==1 && q.inner_status==(result==g::native_result::blocked?g::status::blocked:g::status::native_error) && !other.fact(owner,l::command_key).present); }
  for (size_t reads=22;reads<=23;++reads) { fixture q{}; q.operation=fixture::mode::meaning; q.extra_reads=reads;
    ckit::graph other{options()}; const auto rule_id=install(other,q,"prior; use;"); const auto owner=find(other,"use"); publish(other,owner,value());
    CHECK(other.publish_fact(find(other,"prior"),l::command_key,{})==ckit::result::ok); ckit::delta d;
    const auto expected=reads==22?ckit::result::ok:ckit::result::exhausted;
    CHECK(other.prepare(rule_id,owner,d)==expected && other.commit(d)==expected && q.calls==1 && other.fact(owner,l::command_key).present==(reads==22)); }
}
void frontend(uint32_t workers) {
  const char* ready="const unit=500; const heat=unit*3; const cool=1000*1000; merger_walk_weighted(m,1+1,2*2,3-3,1,3,64,anneal(1,1,1,heat,cool));";
  ogi_phylo::memory_budget memory{uint64_t{16}<<20}; ogi_phylo::error error{};
  { ogi_phylo::larch3::command_frontend front{memory};
    const auto text=[](const char* s) { return ogi_phylo::byte_view{reinterpret_cast<const uint8_t*>(s),strlen(s)}; };
    CHECK(front.begin(text(ready),error) && front.refine(workers,error)==ogi_phylo::larch3::parse_status::ready);
    const auto runs=front.metrics().rule_runs; CHECK(front.refine(workers,error)==ogi_phylo::larch3::parse_status::ready && front.metrics().rule_runs==runs);
    const char* bad[]{
      "merger_walk_weighted(m,1+,2,3,1,3,anneal(1,1,1,0,1000000));",
      "merger_walk_weighted(m,1+,2,3,1,3,64,anneal(1,1,1,0));",
      "merger_walk_weighted(m,18446744073709551615+1,2,3,1,3,64,anneal(1,1,1,0));"};
    const char* diagnostics[]{l::budgeted_command_signature(53),"expected unsigned integer or parenthesized expression",l::anneal_literal_signature()};
    for (size_t i=0;i<3;++i) CHECK(front.begin(text(bad[i]),error) && front.refine(workers,error)==ogi_phylo::larch3::parse_status::invalid && !strcmp(error.message,diagnostics[i]));
    CHECK(front.begin(text("merger_walk_weighted(m,1,2,3,1,3,64,anneal(1,1,1,0,1000001));"),error) &&
      front.refine(workers,error)==ogi_phylo::larch3::parse_status::invalid);
  }
  CHECK(!memory.current());
}
} // namespace
int main() { groups_and_ranges(); staged_syntax(); meanings(); dependencies(1); dependencies(4); frontend(1); frontend(4);
  puts("weighted eleven-role grammar, TEMP word5, anneal parent and fact16/read24 checked"); }
