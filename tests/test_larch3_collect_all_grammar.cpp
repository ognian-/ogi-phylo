// Actual private syntax/meaning and real frontend refinement, not native science.
#include "../src/larch3_grammar.hpp"
#include <ogi_phylo/larch3.hpp>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

namespace {
namespace g = ckit::grammar;
namespace l = ogi_phylo::larch3::grammar_detail;
#define CHECK(v) do { if (!(v)) { fprintf(stderr,"ALL grammar:%d: %s\n",__LINE__,#v); abort(); } } while (false)
static_assert(g::max_alternatives == 16 && g::max_atoms == 64 && g::max_captures == 8);
static_assert(sizeof(ckit::fact_value{}.words) / sizeof(uint64_t) == 16 && ckit::delta::max_reads == 24);

struct fixture {
  bool meaning{};
  l::resident_command_syntax syntax{};
  l::original_arguments arguments{};
  g::status outcome{}, composed{};
  g::native_result result{g::native_result::ready};
  size_t bindings{23}, extra_reads{};
  uint16_t expected_action{21};
  uint64_t calls{};
};
ckit::options options() {
  ckit::options o{};
  o.budget.source_bytes = 4096; o.budget.regions = 16; o.budget.tokens = 256;
  o.budget.facts = 128; o.budget.rules = 1; return o;
}
ckit::region_handle find(const ckit::graph& graph, const char* name) {
  for (size_t i = 0; i < graph.region_count(); ++i) {
    const auto owner = graph.region(i).handle;
    if (ckit::equal(graph.token_text(graph.region_token(owner,0)),ckit::literal(name))) return owner;
  }
  return {};
}
g::native_result leaf(ckit::context&, void* opaque, uint16_t action,
    const ckit::fact_value* inputs, size_t count, ckit::fact_value& output,
    ckit::diagnostic& diagnostic) noexcept {
  auto& f = *static_cast<fixture*>(opaque);
  CHECK(inputs && count == 2 && action == f.expected_action);
  ++f.calls; output.words[14] = inputs[1].words[14] + 19;
  if (f.result == g::native_result::error) memcpy(diagnostic.message,"ALL selected leaf",18);
  return f.result;
}
void rule(ckit::context& c, ckit::delta& d, void* opaque) noexcept {
  auto& f = *static_cast<fixture*>(opaque);
  if (!f.meaning) {
    size_t end = c.token_count();
    while (end && c.token_at(end-1).kind == ckit::token_kind::newline) --end;
    if (end && ckit::equal(c.text(c.token_at(end-1)),ckit::literal(";"))) --end;
    f.outcome = l::recognize_resident_command(c,0,end,f.syntax);
    if (f.outcome == g::status::matched && f.syntax.kind == 54)
      f.composed = l::compose_original_arguments(c,0,end,f.arguments);
    return;
  }
  if (ckit::equal(c.text(c.token_at(0)),ckit::literal("prior"))) return;
  for (size_t i = 0; i < f.extra_reads; ++i) c.read({},0x616c6c6772000000ULL+i);
  ckit::region_handle previous{};
  for (size_t i = 0; i < c.owner().region_count(); ++i) {
    const auto at = c.owner().region(i).handle;
    if (at == c.subject().handle) break;
    previous = at;
  }
  const g::input_binding inputs[]{{c.subject().handle,true},{previous,bool(previous)}};
  f.outcome = l::apply_resident_command_semantics({inputs,2,{},leaf,&f,f.bindings},c,d);
}
uint32_t install(ckit::graph& graph, fixture& f, const char* source) {
  uint32_t id{};
  CHECK(graph.valid() && graph.add_rule({0x616c6c6772616d00ULL,rule,&f},&id) == ckit::result::ok);
  CHECK(graph.set_source(ckit::literal(source)) == ckit::result::ok); return id;
}
void commit(ckit::graph& graph, uint32_t id, ckit::region_handle owner) {
  ckit::delta d;
  CHECK(graph.prepare(id,owner,d) == ckit::result::ok && graph.commit(d) == ckit::result::ok);
}
ckit::fact_value value(uint64_t kind = 54, uint64_t names = 1) {
  ckit::fact_value v{};
  for (size_t i = 0; i < 16; ++i) v.words[i] = 100+i;
  v.words[0] = kind; v.words[5] = 5; v.words[15] = names; return v;
}
void publish(ckit::graph& graph, ckit::region_handle owner, const ckit::fact_value& v) {
  CHECK(graph.publish_fact(owner,l::syntax_key,v,ckit::fact_domain::syntax) == ckit::result::ok);
}

void original_ranges() {
  fixture f{}; ckit::graph graph{options()};
  const auto id = install(graph,f,"merger_collect_all(grow,(1+\n2)*3,start+1,2*(3-1),1+2,(7*4));");
  const auto owner = graph.region(0).handle; commit(graph,id,owner);
  CHECK(f.outcome == g::status::matched && f.composed == g::status::matched &&
    f.syntax.kind == 54 && f.syntax.candidates == (uint64_t{1} << 53) &&
    f.syntax.name_count == 1 && f.syntax.edge_count == 5 && f.arguments.count == 6);
  CHECK(f.syntax.names[0].present && f.syntax.names[0].begin == 2 && f.syntax.names[0].end == 3);
  const size_t begins[]{4,13,17,25,29}, ends[]{12,16,24,28,34};
  for (size_t i = 0; i < 5; ++i) {
    const auto range = f.syntax.source_edges[i];
    CHECK(range.present && range.begin == begins[i] && range.end == ends[i] &&
      range.begin == f.arguments.ranges[i+1].begin && range.end == f.arguments.ranges[i+1].end);
  }
  const auto outer = graph.grammarlet(owner,f.arguments.wrapper.index);
  CHECK(outer.handle == f.arguments.wrapper && outer.handle.owner == owner && outer.closed &&
    outer.first_token == 1 && outer.token_count == 34 && outer.parent &&
    graph.grammarlet(owner,outer.parent.index).kind == ckit::grammarlet_kind::region);
  CHECK(graph.region_token(owner,7).kind == ckit::token_kind::newline &&
    !graph.fact(owner,l::syntax_key).present && !graph.fact(owner,l::command_key).present);
  CHECK(strlen(l::resident_command_signature(54)) == 63 && strlen(l::resident_command_signature(54))+1 == 64);

  struct example { const char* source; g::status expected; };
  const example cases[]{
    {"merger_collect_all(m,1+,0,1,3,28);",g::status::matched}, // coarse roles do not fold/check expressions
    {"merger_collect_all(m,1,0,1,3);",g::status::native_error},
    {"merger_collect_all(m,1,0,1,3,28,9);",g::status::native_error},
    {"merger_collect_all(m,1,,1,3,28);",g::status::native_error},
    {"merger_collect_all((m),1,0,1,3,28);",g::status::native_error},
    {"merger_collect_all(m,1,0,1,3,28)(tail);",g::status::native_error},
    {"other(m,1,0,1,3,28);",g::status::no_match},
    {"merger_collect(m,1,0,1,3,28,4);",g::status::matched},
    {"merger_collect(m,1+0,0,1,3,28,4);",g::status::native_error}
  };
  for (const auto& item : cases) {
    fixture q{}; ckit::graph other{options()}; const auto r = install(other,q,item.source);
    commit(other,r,other.region(0).handle); CHECK(q.outcome == item.expected);
  }
}

void group_composition() {
  struct old { uint64_t kind,names; uint16_t action; };
  const old controls[]{{26,3,0},{36,2,10},{44,1,18},{45,1,19},{46,1,20},{54,1,21}};
  for (const auto& item : controls) {
    fixture f{}; f.meaning = true; f.expected_action = item.action;
    ckit::graph graph{options()}; const auto id = install(graph,f,"use;"); const auto owner = find(graph,"use");
    auto v = value(item.kind,item.names); if (item.kind != 54) v.words[5] = 999;
    publish(graph,owner,v); commit(graph,id,owner);
    const auto output = graph.fact(owner,l::command_key);
    CHECK(f.outcome == g::status::matched && f.calls == 1 && output.present && graph.counters().live_facts == 2);
    for (size_t i = 0; i < 16; ++i) CHECK(output.value.words[i] == (i == 14 ? 19 : v.words[i]));
  }
  const uint64_t invalid[][2]{{0,55},{5,0},{5,4},{5,6},{15,0},{15,2}};
  for (const auto& change : invalid) {
    fixture f{}; f.meaning = true; ckit::graph graph{options()}; const auto id = install(graph,f,"use;");
    const auto owner = find(graph,"use"); auto v = value(); v.words[change[0]] = change[1];
    publish(graph,owner,v); commit(graph,id,owner);
    CHECK(f.outcome == g::status::no_match && !f.calls && !graph.fact(owner,l::command_key).present);
  }
  fixture short_binding{}; short_binding.meaning = true; short_binding.bindings = 21;
  ckit::graph graph{options()}; const auto id = install(graph,short_binding,"use;"); const auto owner = find(graph,"use");
  publish(graph,owner,value()); commit(graph,id,owner);
  CHECK(short_binding.outcome == g::status::invalid && !short_binding.calls && !graph.fact(owner,l::command_key).present);
  const g::native_result failures[]{g::native_result::blocked,g::native_result::error};
  for (const auto& item : controls) for (auto failure : failures) {
    fixture f{}; f.meaning = true; f.expected_action = item.action; f.result = failure;
    ckit::graph other{options()}; const auto r = install(other,f,"use;"); const auto at = find(other,"use");
    publish(other,at,value(item.kind,item.names)); commit(other,r,at);
    CHECK(f.calls == 1 && f.outcome == (failure == g::native_result::blocked ? g::status::blocked : g::status::native_error) &&
      !other.fact(at,l::command_key).present); // selected-group failures never fall through
  }
}

void dependencies(uint32_t workers) {
  fixture f{}; f.meaning = true; ckit::graph graph{options()}; const auto id = install(graph,f,"prior; use;");
  const auto prior = find(graph,"prior"), owner = find(graph,"use"); publish(graph,owner,value()); commit(graph,id,owner);
  CHECK(f.outcome == g::status::blocked && !f.calls);
  ckit::delta stale; CHECK(graph.prepare(id,owner,stale) == ckit::result::ok);
  CHECK(graph.publish_fact(prior,l::command_key,{}) == ckit::result::ok && graph.commit(stale) == ckit::result::stale);
  CHECK(graph.run(workers).status == ckit::result::ok && graph.fact(owner,l::command_key).value.words[14] == 19);
  CHECK(graph.prepare(id,owner,stale) == ckit::result::ok);
  ckit::fact_value changed{}; changed.words[14] = 4;
  CHECK(graph.publish_fact(prior,l::command_key,changed) == ckit::result::ok && graph.commit(stale) == ckit::result::stale &&
    !graph.fact(owner,l::command_key).present);
  CHECK(graph.run(workers).status == ckit::result::ok && graph.fact(owner,l::command_key).value.words[14] == 23);
  const auto calls = graph.counters().rule_calls;
  CHECK(graph.run(workers).status == ckit::result::ok && graph.counters().rule_calls == calls);
  CHECK(graph.erase_fact(prior,l::command_key) == ckit::result::ok); commit(graph,id,owner);
  CHECK(f.outcome == g::status::blocked);
  CHECK(graph.publish_fact(prior,l::command_key,{}) == ckit::result::ok && graph.run(workers).status == ckit::result::ok);
  CHECK(graph.prepare(id,owner,stale) == ckit::result::ok && graph.replace(7,3,ckit::literal("next")) == ckit::result::ok &&
    !graph.contains(owner) && graph.commit(stale) == ckit::result::stale);
  const auto edited = find(graph,"next"); publish(graph,edited,value());
  CHECK(graph.run(workers).status == ckit::result::ok && graph.fact(edited,l::command_key).value.words[14] == 19);
  for (size_t reads = 22; reads <= 23; ++reads) {
    fixture q{}; q.meaning = true; q.extra_reads = reads; ckit::graph other{options()};
    const auto r = install(other,q,"prior; use;"); const auto at = find(other,"use"); publish(other,at,value());
    CHECK(other.publish_fact(find(other,"prior"),l::command_key,{}) == ckit::result::ok);
    ckit::delta d; const auto expected = reads == 22 ? ckit::result::ok : ckit::result::exhausted;
    CHECK(other.prepare(r,at,d) == expected && other.commit(d) == expected && q.calls == 1 &&
      other.fact(at,l::command_key).present == (reads == 22));
  }
}

ogi_phylo::byte_view text(const char* source) {
  return {reinterpret_cast<const uint8_t*>(source),strlen(source)};
}
void frontend(uint32_t workers) {
  using namespace ogi_phylo;
  memory_budget memory{uint64_t{16} << 20}; error error{};
  {
    larch3::command_frontend front{memory};
    CHECK(front.begin(text("const z=0; const one=z+1; merger_collect_all(m,(2000-21),z,one*2,one+2,(7*4));"),error) &&
      front.refine(workers,error) == larch3::parse_status::ready);
    const auto runs = front.metrics().rule_runs;
    CHECK(front.refine(workers,error) == larch3::parse_status::ready && front.metrics().rule_runs == runs);
    CHECK(front.begin(text("const z=(0+"),error) && front.refine(workers,error) == larch3::parse_status::need_input);
    CHECK(front.append(text("0); merger_collect_all(m,z,z,1,3,28);"),error) && front.refine(workers,error) == larch3::parse_status::ready);
    char chain[2048]{}; size_t used{};
    for (unsigned i = 0; i < 22; ++i) {
      const int count = i ? snprintf(chain+used,sizeof(chain)-used,"const c%02u=c%02u+1; ",i,i-1)
                          : snprintf(chain+used,sizeof(chain)-used,"const c00=1; ");
      CHECK(count > 0 && size_t(count) < sizeof(chain)-used); used += size_t(count);
    }
    CHECK(snprintf(chain+used,sizeof(chain)-used,
      "help; merger_collect_all(m,c00+c00,c00-c00,c00,c00+2,c00*28);") > 0);
    // Own syntax + nonconstant predecessor + all22 constant records =24 reads;
    // using the oldest constant in all five roles must reuse those dependencies.
    CHECK(front.begin(text(chain),error) && front.refine(workers,error) == larch3::parse_status::ready);
    // New submission has no inherited numeric bindings, despite identical names.
    CHECK(front.begin(text("merger_collect_all(m,z,0,1,3,28);"),error) && front.refine(workers,error) == larch3::parse_status::invalid &&
      strstr(error.message,"unknown constant name"));
    struct bad { const char* source; const char* diagnostic; };
    const bad cases[]{
      {"merger_collect_all(m,18446744073709551615+1,0,1,3);",l::resident_command_signature(54)},
      {"merger_collect_all(m,18446744073709551615+1,0,1,3,1+);","expected unsigned integer"},
      {"merger_collect_all(m,18446744073709551615+1,0,1,3,28);","addition overflow"},
      {"merger_collect_all(m,0,0,0,1-2,28);","COUNT must be 1..4"},
      {"merger_collect_all(m,0,18446744073709551615,2,3,28);","START + COUNT - 1"},
      {"merger_collect_all(m,0,0,1,0,1-2);","RADIUS must be positive"},
      {"merger_collect_all(m,0,0,1,3,0);","PAIR_CAP must be positive"},
      {"merger_collect_all(m,0,0,1,3,18446744073709551615);","ALL collection history/journal plan"}
    };
    for (const auto& item : cases) CHECK(front.begin(text(item.source),error) &&
      front.refine(workers,error) == larch3::parse_status::invalid && strstr(error.message,item.diagnostic));
    char name[65]{}, source[256]{}; memset(name,'a',64);
    snprintf(source,sizeof(source),"merger_collect_all(%s,18446744073709551615+1,0,1,3,28);",name);
    CHECK(front.begin(text(source),error) && front.refine(workers,error) == larch3::parse_status::invalid &&
      !strcmp(error.message,"object name exceeds 63 bytes")); // name check before any fold
    snprintf(source,sizeof(source),"merger_collect_all(%s,18446744073709551615+1,0,1,3,1+);",name);
    CHECK(front.begin(text(source),error) && front.refine(workers,error) == larch3::parse_status::invalid &&
      strstr(error.message,"expected unsigned integer")); // all five NO-FOLD checks precede names
  }
  CHECK(!memory.current());
}
} // namespace
int main() {
  original_ranges(); group_composition(); dependencies(1); dependencies(4); frontend(1); frontend(4);
  puts("ALL original five expression roles, third semantic group, fact16/read24 and edit reuse checked");
}
