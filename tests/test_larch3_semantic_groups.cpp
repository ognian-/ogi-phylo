// Unit facts below are explicitly injected helper inputs, not a replacement
// parser or CLI fixture. Every semantic application uses the ACTUAL compiled
// consumer composition helper with real ckit contexts/deltas/dependencies.
#include "../src/larch3_grammar.hpp"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

namespace {
namespace grammar = ckit::grammar;
namespace language = ogi_phylo::larch3::grammar_detail;
constexpr uint64_t stable_key = 0x735461626c650001ULL;
constexpr uint64_t read_key = 0x7352656164000000ULL;
constexpr uint64_t output_key = 0x7350726566690000ULL;

[[noreturn]] void failed(const char* expression, int line) noexcept {
  fprintf(stderr, "resident semantic groups:%d: %s\n", line, expression);
  abort();
}
#define CHECK(expression) do { if (!(expression)) failed(#expression, __LINE__); } while (false)

ckit::fact_value number(uint64_t value) noexcept {
  ckit::fact_value out{}; out.words[0] = value; return out;
}
ckit::fact_value syntax(uint64_t kind, uint64_t count) noexcept {
  auto out = number(kind); out.words[15] = count; return out;
}
bool named(ckit::context& context, const char* name) noexcept {
  return ckit::equal(context.text(context.token_at(0)), ckit::literal(name));
}
ckit::region_handle find(const ckit::graph& graph, const char* name) noexcept {
  for (size_t i = 0; i < graph.region_count(); ++i) {
    auto owner = graph.region(i).handle;
    if (ckit::equal(graph.token_text(graph.region_token(owner, 0)), ckit::literal(name))) return owner;
  }
  return {};
}
ckit::region_handle predecessor(const ckit::context& context) noexcept {
  ckit::region_handle previous{};
  for (size_t i = 0; i < context.owner().region_count(); ++i) {
    const auto owner = context.owner().region(i).handle;
    if (owner == context.subject().handle) return previous;
    previous = owner;
  }
  CHECK(false); return {};
}
struct fixture {
  uint64_t calls[16]{}, native_calls[16]{}, selected_action[16]{};
  grammar::status outcomes[16]{};
  grammar::native_result native_mode{grammar::native_result::ready};
  size_t extra_reads{}, prefill_outputs{}, action_count{22};
  bool invalid_optional_owner{};
  bool objects{}, parse_objects{}, named_graphs{}, parse_named_graphs{}, controls{}, parse_controls{};
  language::object_command_syntax parsed[16]{};
  language::named_graph_command_syntax named_parsed[16]{};
};

grammar::native_result leaf(ckit::context& context, void* opaque, uint16_t action,
    const ckit::fact_value* inputs, size_t count, ckit::fact_value& output,
    ckit::diagnostic& diagnostic) noexcept {
  auto& state = *static_cast<fixture*>(opaque);
  const auto slot = context.subject().handle.slot;
  CHECK(slot < 16 && action < 22 && count == 2 && inputs);
  ++state.native_calls[slot]; state.selected_action[slot] = action;
  // A zero-valued present predecessor is accepted support, not unknown. These
  // values only exercise the compiled leaf contract; no native publication.
  output.words[12] = inputs[1].words[0];
  output.words[13] = action;
  output.words[14] = inputs[1].words[14] + 7;
  if (state.native_mode == grammar::native_result::error)
    memcpy(diagnostic.message, "selected group leaf error", 26);
  return state.native_mode;
}
void semantic_rule(ckit::context& context, ckit::delta& output, void* opaque) noexcept {
  auto& state = *static_cast<fixture*>(opaque);
  const auto owner = context.subject().handle;
  CHECK(owner.slot < 16); ++state.calls[owner.slot];
  if (state.parse_objects || state.parse_named_graphs || state.parse_controls) {
    size_t begin{}, end = context.token_count();
    while (begin < end && context.token_at(begin).kind == ckit::token_kind::newline) ++begin;
    while (end > begin && context.token_at(end-1).kind == ckit::token_kind::newline) --end;
    if (end > begin && ckit::equal(context.text(context.token_at(end-1)), ckit::literal(";"))) --end;
    state.outcomes[owner.slot] = state.parse_controls
      ? language::recognize_control_command(context, begin, end, state.parsed[owner.slot])
      : state.parse_named_graphs
      ? language::recognize_named_graph_command(context, begin, end, state.named_parsed[owner.slot])
      : language::recognize_object_command(context, begin, end, state.parsed[owner.slot]);
    return;
  }
  if (named(context, "predecessor")) return;
  if (named(context, "stable")) { CHECK(output.emit(stable_key, number(91))); return; }
  for (size_t i = 0; i < state.extra_reads; ++i) context.read({}, read_key + i);
  for (size_t i = 0; i < state.prefill_outputs; ++i) CHECK(output.emit(output_key + i, number(i)));
  const auto previous = predecessor(context);
  grammar::input_binding inputs[]{ {owner, true}, {previous, bool(previous)} };
  if (state.invalid_optional_owner) inputs[1] = {owner, false};
  const grammar::semantic_bindings bindings{
    inputs, 2, {}, leaf, &state, state.action_count
  };
  state.outcomes[owner.slot] = state.controls
    ? grammar::apply(language::control_command_semantics(), bindings, context, output)
    : state.named_graphs
    ? grammar::apply(language::name_list_command_semantics(), bindings, context, output)
    : state.objects ? grammar::apply(language::object_command_semantics(), bindings, context, output)
    : language::apply_resident_command_semantics(bindings, context, output);
}
ckit::options options() noexcept {
  ckit::options out{};
  out.budget.source_bytes = 4096; out.budget.regions = 16;
  out.budget.tokens = 256; out.budget.facts = 256; out.budget.rules = 2;
  return out;
}
uint32_t install(ckit::graph& graph, fixture& state, const char* source) noexcept {
  uint32_t rule{};
  CHECK(graph.valid() && graph.add_rule({0x73656d67726f7570ULL, semantic_rule, &state}, &rule) == ckit::result::ok);
  CHECK(graph.set_source(ckit::literal(source)) == ckit::result::ok);
  return rule;
}
void publish_syntax(ckit::graph& graph, ckit::region_handle owner, uint64_t kind, uint64_t count) noexcept {
  CHECK(owner && graph.publish_fact(owner, language::syntax_key, syntax(kind, count), ckit::fact_domain::syntax) == ckit::result::ok);
}
void commit(ckit::graph& graph, uint32_t rule, ckit::region_handle owner) noexcept {
  ckit::delta prepared;
  CHECK(graph.prepare(rule, owner, prepared) == ckit::result::ok);
  CHECK(graph.commit(prepared) == ckit::result::ok);
}
void absent(const ckit::graph& graph, ckit::region_handle owner) noexcept {
  CHECK(!graph.fact(owner, language::command_key).present);
  CHECK(graph.inspect(owner).candidates == __UINT64_MAX__);
}

void all_authored_clauses() noexcept {
  struct example { uint64_t kind, count, action; };
  constexpr example cases[]{
    {26,3,0}, {27,3,1}, {27,4,1}, {27,5,1}, {28,3,2}, {28,4,2}, {28,5,2},
    {29,3,3}, {30,3,4}, {30,4,4}, {30,5,4},
    {31,2,5}, {32,2,6}, {33,2,7}, {34,1,8}, {35,2,9}, {36,2,10}, {37,2,11}, {38,2,12}, {39,2,13}, {40,2,14}, {41,2,15}, {42,2,16}, {43,2,17}, {44,1,18}, {45,1,19}, {46,1,20}
  };
  for (const auto& expected : cases) {
    fixture state{}; ckit::graph graph{options()};
    const auto rule = install(graph, state, "use;"); const auto owner = find(graph, "use");
    publish_syntax(graph, owner, expected.kind, expected.count); commit(graph, rule, owner);
    const auto result = graph.fact(owner, language::command_key);
    CHECK(state.outcomes[owner.slot] == grammar::status::matched && state.native_calls[owner.slot] == 1);
    CHECK(state.selected_action[owner.slot] == expected.action && result.present && result.domain == ckit::fact_domain::semantic);
    CHECK(result.value.words[0] == expected.kind && result.value.words[15] == expected.count && result.value.words[13] == expected.action);
    CHECK(graph.counters().live_facts == 2); // one syntax input, ONE command output
  }
}

uint64_t parallel_chain(size_t workers) noexcept {
  fixture state{}; ckit::graph graph{options()}; install(graph, state, "context; builder; stable;");
  const auto context = find(graph, "context"), builder = find(graph, "builder"), stable = find(graph, "stable");
  publish_syntax(graph, context, 26, 3); publish_syntax(graph, builder, 36, 2);
  CHECK(graph.run(workers).status == ckit::result::ok);
  CHECK(state.outcomes[context.slot] == grammar::status::matched && state.outcomes[builder.slot] == grammar::status::matched);
  CHECK(state.native_calls[context.slot] == 1 && state.selected_action[context.slot] == 0);
  CHECK(state.native_calls[builder.slot] == 1 && state.selected_action[builder.slot] == 10);
  const auto a = graph.fact(context, language::command_key), b = graph.fact(builder, language::command_key);
  CHECK(a.present && b.present && a.value.words[14] == 7 && b.value.words[14] == 14 && b.value.words[12] == 26);
  const auto calls = graph.counters().rule_calls, version = b.version;
  CHECK(graph.run(workers).status == ckit::result::ok && graph.counters().rule_calls == calls);
  CHECK(graph.fact(builder, language::command_key).version == version && graph.fact(stable, stable_key).present);
  return a.value.words[13] + b.value.words[13] + b.value.words[14];
}

void dependency_versions(size_t workers, uint64_t kind = 36) noexcept {
  fixture state{}; ckit::graph graph{options()};
  const auto rule = install(graph, state, "predecessor; builder(one); stable;");
  const auto prior = find(graph, "predecessor"), owner = find(graph, "builder"), stable = find(graph, "stable");
  publish_syntax(graph, owner, kind, kind == 44 || kind == 45 || kind == 46 ? 1 : 2); commit(graph, rule, owner);
  CHECK(state.outcomes[owner.slot] == grammar::status::blocked && !state.native_calls[owner.slot]); absent(graph, owner);
  ckit::delta missing;
  CHECK(graph.prepare(rule, owner, missing) == ckit::result::ok);
  CHECK(graph.publish_fact(prior, language::command_key, {}) == ckit::result::ok);
  CHECK(graph.commit(missing) == ckit::result::stale); // absence was a real read
  commit(graph, rule, owner);
  CHECK(state.outcomes[owner.slot] == grammar::status::matched && state.native_calls[owner.slot] == 1);
  CHECK(state.selected_action[owner.slot] == (kind == 46 ? 20 : kind == 45 ? 19 : kind == 44 ? 18 : kind == 43 ? 17 : kind == 42 ? 16 : kind == 41 ? 15 : kind == 40 ? 14 : kind == 39 ? 13 : kind == 38 ? 12 : kind == 37 ? 11 : 10));
  CHECK(graph.fact(owner, language::command_key).value.words[14] == 7); // present ZERO
  ckit::delta negative;
  CHECK(graph.prepare(rule, owner, negative) == ckit::result::ok);
  auto positive = number(21); positive.words[14] = 40;
  CHECK(graph.publish_fact(prior, language::command_key, positive) == ckit::result::ok);
  CHECK(graph.commit(negative) == ckit::result::stale); absent(graph, owner);
  commit(graph, rule, owner);
  CHECK(graph.fact(owner, language::command_key).value.words[14] == 47);
  ckit::delta prepared_positive;
  CHECK(graph.prepare(rule, owner, prepared_positive) == ckit::result::ok);
  CHECK(graph.erase_fact(prior, language::command_key) == ckit::result::ok);
  CHECK(graph.commit(prepared_positive) == ckit::result::stale); absent(graph, owner);
  CHECK(graph.publish_fact(prior, language::command_key, {}) == ckit::result::ok);
  CHECK(graph.run(workers).status == ckit::result::ok);
  const auto stable_version = graph.fact(stable, stable_key).version;
  const auto stable_content = graph.inspect(stable).content_version, stable_calls = state.calls[stable.slot];
  CHECK(stable_version && graph.fact(owner, language::command_key).present);
  ckit::delta source_prepared;
  CHECK(graph.prepare(rule, owner, source_prepared) == ckit::result::ok);
  const auto spelling = graph.region_token(owner, 2).source;
  CHECK(graph.replace(spelling.begin, spelling.end-spelling.begin, ckit::literal("two")) == ckit::result::ok);
  CHECK(graph.commit(source_prepared) == ckit::result::stale);
  const auto edited = find(graph, "builder"); publish_syntax(graph, edited, kind, kind == 44 || kind == 45 || kind == 46 ? 1 : 2);
  CHECK(graph.run(workers).status == ckit::result::ok && graph.fact(edited, language::command_key).present);
  CHECK(graph.contains(stable) && graph.inspect(stable).content_version == stable_content);
  CHECK(graph.fact(stable, stable_key).version == stable_version && state.calls[stable.slot] == stable_calls);
  const auto calls = graph.counters().rule_calls, command_version = graph.fact(edited, language::command_key).version;
  CHECK(graph.publish_fact(prior, language::command_key, {}) == ckit::result::ok);
  CHECK(graph.run(workers).status == ckit::result::ok && graph.counters().rule_calls == calls);
  CHECK(graph.fact(edited, language::command_key).version == command_version);
}

void no_fallthrough_and_atomicity() noexcept {
  constexpr grammar::native_result modes[]{grammar::native_result::blocked, grammar::native_result::error};
  constexpr uint64_t kinds[]{26,36,37,38,39,40,41,42,43,44,45,46};
  for (auto mode : modes) {
    for (uint64_t kind : kinds) {
      fixture state{}; state.native_mode = mode; ckit::graph graph{options()};
      const auto rule = install(graph, state, "use;"); const auto owner = find(graph, "use");
      publish_syntax(graph, owner, kind, kind == 26 ? 3 : kind == 44 || kind == 45 || kind == 46 ? 1 : 2); commit(graph, rule, owner);
      CHECK(state.native_calls[owner.slot] == 1 && state.selected_action[owner.slot] == (kind == 26 ? 0 : kind == 36 ? 10 : kind == 37 ? 11 : kind == 38 ? 12 : kind == 39 ? 13 : kind == 40 ? 14 : kind == 41 ? 15 : kind == 42 ? 16 : kind == 43 ? 17 : kind == 44 ? 18 : kind == 45 ? 19 : 20));
      CHECK(state.outcomes[owner.slot] == (mode == grammar::native_result::blocked ? grammar::status::blocked : grammar::status::native_error));
      CHECK(graph.inspect(owner).state == (mode == grammar::native_result::blocked ? ckit::availability::blocked : ckit::availability::error));
      absent(graph, owner);
    }
  }
  for (unsigned variant = 0; variant < 15; ++variant) {
    fixture state{}; ckit::graph graph{options()}; const auto rule = install(graph, state, "use;");
    const auto owner = find(graph, "use");
    publish_syntax(graph, owner, variant == 0 ? 99 : 36, variant == 1 ? 3 : 2);
    if (variant == 2) state.action_count = 10; // group2 preflight rejects absent action10
    if (variant == 3) state.invalid_optional_owner = true;
    if (variant == 4) state.prefill_outputs = ckit::delta::max_outputs;
    if (variant == 5) state.action_count = 11; // the new action11 is also required
    if (variant == 6) state.action_count = 12; // minimum sampling requires action12
    if (variant == 7) state.action_count = 13; // fused minimum SPR requires action13
    if (variant == 8) state.action_count = 14; // radius-best requires action14
    if (variant == 9) state.action_count = 15; // descent requires action15
    if (variant == 10) state.action_count = 16; // feedback requires action16
    if (variant == 11) state.action_count = 17; // collection requires action17
    if (variant == 12) state.action_count = 18; // retained collection requires action18
    if (variant == 13) state.action_count = 19; // nonworsening collection requires action19
    if (variant == 14) state.action_count = 20; // evolving neutral walk requires action20
    commit(graph, rule, owner); absent(graph, owner);
    const auto expected = variant < 2 ? grammar::status::no_match : variant == 4 ? grammar::status::exhausted : grammar::status::invalid;
    CHECK(state.outcomes[owner.slot] == expected && state.native_calls[owner.slot] == (variant == 4 ? 1 : 0));
    for (size_t i = 0; i < state.prefill_outputs; ++i) CHECK(graph.fact(owner, output_key + i).present);
    CHECK(graph.counters().live_facts == 1 + state.prefill_outputs);
  }
}

void exact_two_read_budget(bool objects = false, bool named_graphs = false, bool controls = false) noexcept {
  constexpr size_t counts[]{22,23};
  for (size_t extras : counts) {
    fixture state{}; state.objects = objects; state.named_graphs = named_graphs; state.controls = controls;
    state.extra_reads = extras; ckit::graph graph{options()};
    const auto rule = install(graph, state, "predecessor; builder;");
    const auto prior = find(graph, "predecessor"), owner = find(graph, "builder");
    publish_syntax(graph, owner, controls ? 3 : named_graphs ? 47 : objects ? 1 : 36, controls ? 0 : objects ? 1 : 2);
    CHECK(graph.publish_fact(prior, language::command_key, {}) == ckit::result::ok);
    ckit::delta prepared;
    CHECK(graph.prepare(rule, owner, prepared) == (extras == 22 ? ckit::result::ok : ckit::result::exhausted));
    CHECK(state.outcomes[owner.slot] == grammar::status::matched && state.native_calls[owner.slot] == 1);
    const auto result = graph.commit(prepared);
    CHECK(result == (extras == 22 ? ckit::result::ok : ckit::result::exhausted));
    CHECK(graph.fact(owner, language::command_key).present == (extras == 22));
  }
}

// These helper inputs deliberately isolate independently authored clause policy;
// the public CLI tests separately prove the actual syntax->semantic pipeline.
void object_clauses() noexcept {
  struct example { uint64_t kind, tag; uint16_t action; };
  constexpr example cases[]{
    {1,1,2}, {1,2,3}, {14,1,4}, {14,2,5}, {2,0,0}, {12,0,0},
    {19,1,1}, {19,2,1}, {19,3,1}, {19,4,1}
  };
  for (const auto& expected : cases) {
    fixture state{}; state.objects = true; state.action_count = 6;
    ckit::graph graph{options()}; const auto rule = install(graph, state, "use;");
    const auto owner = find(graph, "use");
    publish_syntax(graph, owner, expected.kind, expected.tag); commit(graph, rule, owner);
    const auto out = graph.fact(owner, language::command_key);
    CHECK(state.outcomes[owner.slot] == grammar::status::matched && out.present);
    CHECK(state.native_calls[owner.slot] == 1 && state.selected_action[owner.slot] == expected.action);
    CHECK(out.value.words[0] == expected.kind && out.value.words[15] == expected.tag);
    CHECK(out.value.words[13] == expected.action && out.value.words[14] == 7);
  }
  constexpr example rejected[]{ {1,0,0}, {1,3,0}, {14,0,0}, {14,3,0},
    {19,0,0}, {19,5,0}, {5,1,0} };
  for (const auto& input : rejected) {
    fixture state{}; state.objects = true; state.action_count = 6;
    ckit::graph graph{options()}; const auto rule = install(graph, state, "use;");
    const auto owner = find(graph, "use");
    publish_syntax(graph, owner, input.kind, input.tag); commit(graph, rule, owner);
    CHECK(state.outcomes[owner.slot] == grammar::status::no_match && !state.native_calls[owner.slot]);
    absent(graph, owner);
  }
}

void object_dependencies(size_t workers, bool named_graphs = false, bool controls = false, uint64_t named_kind = 47) noexcept {
  fixture state{}; state.objects = !named_graphs && !controls; state.named_graphs = named_graphs; state.controls = controls;
  state.action_count = controls ? 9 : named_graphs ? 7 : 6;
  ckit::graph graph{options()}; const auto rule = install(graph, state, "predecessor; use; stable;");
  const auto prior = find(graph, "predecessor"), owner = find(graph, "use");
  commit(graph, rule, owner); // own syntax is genuinely unknown
  CHECK(state.outcomes[owner.slot] == grammar::status::blocked && !state.native_calls[owner.slot]);
  publish_syntax(graph, owner, controls ? 9 : named_graphs ? named_kind : 1, controls ? 0 : named_graphs ? 2 : 1); commit(graph, rule, owner);
  CHECK(state.outcomes[owner.slot] == grammar::status::blocked && !state.native_calls[owner.slot]);
  ckit::delta pending;
  CHECK(graph.prepare(rule, owner, pending) == ckit::result::ok);
  CHECK(graph.publish_fact(prior, language::command_key, {}) == ckit::result::ok);
  CHECK(graph.commit(pending) == ckit::result::stale);
  commit(graph, rule, owner);
  CHECK(state.outcomes[owner.slot] == grammar::status::matched && state.native_calls[owner.slot] == 1);
  CHECK(graph.fact(owner, language::command_key).value.words[14] == 7); // present zero is support
  ckit::delta old;
  CHECK(graph.prepare(rule, owner, old) == ckit::result::ok);
  auto changed = number(91); changed.words[14] = 40;
  CHECK(graph.publish_fact(prior, language::command_key, changed) == ckit::result::ok);
  CHECK(graph.commit(old) == ckit::result::stale); absent(graph, owner);
  CHECK(graph.run(workers).status == ckit::result::ok);
  CHECK(graph.fact(owner, language::command_key).value.words[14] == 47);
  const auto runs = graph.counters().rule_calls;
  CHECK(graph.run(workers).status == ckit::result::ok && graph.counters().rule_calls == runs);
  CHECK(graph.erase_fact(prior, language::command_key) == ckit::result::ok);
  commit(graph, rule, owner);
  CHECK(state.outcomes[owner.slot] == grammar::status::blocked); absent(graph, owner);
  CHECK(graph.publish_fact(prior, language::command_key, {}) == ckit::result::ok);
  CHECK(graph.run(workers).status == ckit::result::ok && graph.fact(owner, language::command_key).present);
  constexpr grammar::native_result modes[]{grammar::native_result::blocked, grammar::native_result::error};
  for (auto mode : modes) {
    state.native_mode = mode;
    CHECK(graph.erase_fact(owner, language::command_key) == ckit::result::ok);
    commit(graph, rule, owner); absent(graph, owner);
    CHECK(state.outcomes[owner.slot] == (mode == grammar::native_result::blocked
      ? grammar::status::blocked : grammar::status::native_error));
  }
}

void object_productions() noexcept {
  struct example { const char* source; uint64_t kind, names; language::object_path path; };
  constexpr example cases[]{
    {"load(a,\"file.pb\");",1,1,language::object_path::quoted},
    {"load(a,path);",1,1,language::object_path::named},
    {"save(a,\"file.pb\");",14,1,language::object_path::quoted},
    {"save(a,path);",14,1,language::object_path::named},
    {"stats(a);",2,1,language::object_path::none},
    {"drop(a);",12,1,language::object_path::none},
    {"validate(a);",19,1,language::object_path::none},
    {"validate(a,b);",19,2,language::object_path::none},
    {"validate(a,b,c);",19,3,language::object_path::none},
    {"validate(\na,\nb,\nc,\nd\n);",19,4,language::object_path::none}
  };
  for (const auto& expected : cases) {
    fixture state{}; state.parse_objects = true; ckit::graph graph{options()};
    const auto rule = install(graph, state, expected.source); const auto owner = graph.region(0).handle;
    commit(graph, rule, owner); const auto& parsed = state.parsed[owner.slot];
    CHECK(state.outcomes[owner.slot] == grammar::status::matched && parsed.kind == expected.kind);
    CHECK(parsed.name_count == expected.names && parsed.path_form == expected.path);
    CHECK(parsed.candidates == (uint64_t{1} << (expected.kind-1)));
    for (size_t i = 0; i < expected.names; ++i) {
      CHECK(parsed.names[i].end == parsed.names[i].begin+1);
      const auto spelling = graph.token_text(graph.region_token(owner, parsed.names[i].begin));
      CHECK(spelling.size == 1 && spelling.data[0] == char('a'+i));
    }
    if (expected.path != language::object_path::none) CHECK(parsed.path.end == parsed.path.begin+1);
    CHECK(!graph.fact(owner, language::command_key).present && !state.native_calls[owner.slot]);
  }
  struct malformed { const char* source; uint64_t begin{}, end{}; };
  constexpr malformed invalid[]{ {"load(a,17);"},{"load(17,\"p\");"},{"save(a,\"p\",b);"},
    {"stats(a,b);"},{"stats a;"},{"drop();"},{"validate(a,b,c,d,e);"},{"validate(1);"},
    {"stats(a b);",6,9}, {"load(a+b,\"p\");",5,8}, {"load(a,\"p\" extra);",7,16} };
  for (const auto& input : invalid) {
    fixture state{}; state.parse_objects = true; ckit::graph graph{options()};
    const auto rule = install(graph, state, input.source); const auto owner = graph.region(0).handle;
    commit(graph, rule, owner);
    CHECK(state.outcomes[owner.slot] == grammar::status::native_error && state.parsed[owner.slot].kind);
    CHECK(!state.native_calls[owner.slot] && !graph.fact(owner, language::syntax_key).present);
    if (input.end) CHECK(state.parsed[owner.slot].problem.begin == input.begin && state.parsed[owner.slot].problem.end == input.end);
  }
  fixture unrelated{}; unrelated.parse_objects = true; ckit::graph graph{options()};
  const auto rule = install(graph, unrelated, "merge(out,a,b);"); const auto owner = graph.region(0).handle;
  commit(graph, rule, owner); CHECK(unrelated.outcomes[owner.slot] == grammar::status::no_match);
}

void named_graph_clauses() noexcept {
  constexpr uint64_t kinds[]{15,16,47,48};
  for (uint64_t kind : kinds) for (uint64_t count = 2; count <= 5; ++count) {
    fixture state{}; state.named_graphs = true; state.action_count = 7;
    ckit::graph graph{options()}; const auto rule = install(graph, state, "use;");
    const auto owner = find(graph, "use"); publish_syntax(graph, owner, kind, count); commit(graph, rule, owner);
    const auto out = graph.fact(owner, language::command_key);
    CHECK(state.outcomes[owner.slot] == grammar::status::matched && out.present);
    CHECK(state.native_calls[owner.slot] == 1 && state.selected_action[owner.slot] == (kind == 15 ? 6 : 1));
    CHECK(out.value.words[0] == kind && out.value.words[15] == count && out.value.words[14] == 7);
  }
  constexpr uint64_t bad[][2]{{15,1},{15,6},{16,0},{16,6},{47,1},{47,6},{48,1},{48,6},{1,2}};
  for (const auto& input : bad) {
    fixture state{}; state.named_graphs = true; state.action_count = 7;
    ckit::graph graph{options()}; const auto rule = install(graph, state, "use;");
    const auto owner = find(graph, "use"); publish_syntax(graph, owner, input[0], input[1]); commit(graph, rule, owner);
    CHECK(state.outcomes[owner.slot] == grammar::status::no_match && !state.native_calls[owner.slot]); absent(graph, owner);
  }
}

void named_graph_productions() noexcept {
  struct example { const char* source; uint64_t kind, names; };
  constexpr example cases[]{
    {"merge(a,b);",16,2},{"merge(a,b,c);",16,3},{"merge(a,b,c,d);",16,4},{"merge(a,b,c,d,e);",16,5},
    {"fitch(a,b);",15,2},{"fitch(a,b,c);",15,3},{"fitch(a,b,c,d);",15,4},{"fitch(\na,b,\nc,d,e\n);",15,5},
    {"merge_prepared(a,b);",47,2},{"merge_prepared(a,b,c);",47,3},
    {"merge_prepared(a,b,c,d);",47,4},{"merge_prepared(a,b,c,d,e);",47,5},
    {"merger_add_prepared(a,b);",48,2},{"merger_add_prepared(a,b,c);",48,3},
    {"merger_add_prepared(a,b,c,d);",48,4},{"merger_add_prepared(a,b,c,d,e);",48,5}
  };
  for (const auto& expected : cases) {
    fixture state{}; state.parse_named_graphs = true; ckit::graph graph{options()};
    const auto rule = install(graph, state, expected.source); const auto owner = graph.region(0).handle;
    commit(graph, rule, owner); const auto& parsed = state.named_parsed[owner.slot];
    CHECK(state.outcomes[owner.slot] == grammar::status::matched && parsed.kind == expected.kind);
    CHECK(parsed.name_count == expected.names && parsed.candidates == (uint64_t{1} << (expected.kind-1)));
    for (size_t i = 0; i < expected.names; ++i) {
      CHECK(parsed.names[i].end == parsed.names[i].begin+1);
      const auto spelling = graph.token_text(graph.region_token(owner, parsed.names[i].begin));
      CHECK(spelling.size == 1 && spelling.data[0] == char('a'+i));
    }
    CHECK(!graph.fact(owner, language::syntax_key).present && !graph.fact(owner, language::command_key).present);
  }
  struct malformed { const char* source; uint64_t begin{}, end{}; };
  constexpr malformed bad[]{ {"merge(a);"},{"merge(a,b,c,d,e,f);"},{"fitch(a,1);"},
    {"merge_prepared(a,b,);"},{"merge_prepared(a,b)(c);"},
    {"merger_add_prepared(a);"},{"merger_add_prepared(a,b,c,d,e,f);"},{"merger_add_prepared(a,1);"},
    {"merge(a+b,c);",6,9},{"fitch(a,b c);",8,11},{"merge_prepared(a,b,(c));",19,22} };
  for (const auto& input : bad) {
    fixture state{}; state.parse_named_graphs = true; ckit::graph graph{options()};
    const auto rule = install(graph, state, input.source); const auto owner = graph.region(0).handle;
    commit(graph, rule, owner); const auto& parsed = state.named_parsed[owner.slot];
    CHECK(state.outcomes[owner.slot] == grammar::status::native_error && parsed.kind);
    if (input.end) CHECK(parsed.problem.begin == input.begin && parsed.problem.end == input.end);
    CHECK(!graph.fact(owner, language::syntax_key).present && !graph.fact(owner, language::command_key).present);
  }
  fixture unrelated{}; unrelated.parse_named_graphs = true; ckit::graph graph{options()};
  const auto rule = install(graph, unrelated, "stats(a);"); const auto owner = graph.region(0).handle;
  commit(graph, rule, owner); CHECK(unrelated.outcomes[owner.slot] == grammar::status::no_match);
}

void control_clauses() noexcept {
  struct example { uint64_t kind; uint16_t action; };
  constexpr example cases[]{{3,8},{4,8},{13,8},{7,0},{8,0},{11,0},{9,7}};
  for (const auto& expected : cases) {
    fixture state{}; state.controls = true; state.action_count = 9;
    ckit::graph graph{options()}; const auto rule = install(graph, state, "use;");
    const auto owner = find(graph, "use"); publish_syntax(graph, owner, expected.kind, 0); commit(graph, rule, owner);
    const auto out = graph.fact(owner, language::command_key);
    CHECK(state.outcomes[owner.slot] == grammar::status::matched && out.present);
    CHECK(state.native_calls[owner.slot] == 1 && state.selected_action[owner.slot] == expected.action);
    CHECK(out.value.words[0] == expected.kind && !out.value.words[15] && out.value.words[14] == 7);
  }
  constexpr uint64_t rejected[][2]{{3,1},{9,2},{5,0},{48,0}};
  for (const auto& input : rejected) {
    fixture state{}; state.controls = true; state.action_count = 9;
    ckit::graph graph{options()}; const auto rule = install(graph, state, "use;");
    const auto owner = find(graph, "use"); publish_syntax(graph, owner, input[0], input[1]); commit(graph, rule, owner);
    CHECK(state.outcomes[owner.slot] == grammar::status::no_match && !state.native_calls[owner.slot]); absent(graph, owner);
  }
  fixture missing{}; missing.controls = true; missing.action_count = 8;
  ckit::graph graph{options()}; const auto rule = install(graph, missing, "use;"); const auto owner = find(graph, "use");
  publish_syntax(graph, owner, 3, 0); commit(graph, rule, owner);
  CHECK(missing.outcomes[owner.slot] == grammar::status::invalid && !missing.native_calls[owner.slot]); absent(graph, owner);
}

void control_productions() noexcept {
  struct example { const char* source; uint64_t kind, names; };
  constexpr example cases[]{
    {"help;",3,0},{"help();",3,0},{"quit;",4,0},{"quit();",4,0},
    {"objects;",13,0},{"objects();",13,0},{"advance(a);",7,1},{"inspect(a);",8,1},
    {"retire(a);",11,1},{"finish(\na,\nb\n);",9,2}
  };
  for (const auto& expected : cases) {
    fixture state{}; state.parse_controls = true; ckit::graph graph{options()};
    const auto rule = install(graph, state, expected.source); const auto owner = graph.region(0).handle;
    commit(graph, rule, owner); const auto& parsed = state.parsed[owner.slot];
    CHECK(state.outcomes[owner.slot] == grammar::status::matched && parsed.kind == expected.kind);
    CHECK(parsed.name_count == expected.names && parsed.path_form == language::object_path::none);
    CHECK(parsed.candidates == (uint64_t{1} << (expected.kind-1)));
    for (size_t i = 0; i < expected.names; ++i) {
      CHECK(parsed.names[i].end == parsed.names[i].begin+1);
      const auto text = graph.token_text(graph.region_token(owner, parsed.names[i].begin));
      CHECK(text.size == 1 && text.data[0] == char('a'+i));
    }
    CHECK(!graph.fact(owner, language::syntax_key).present && !graph.fact(owner, language::command_key).present);
  }
  struct malformed { const char* source; uint64_t begin{}, end{}; };
  constexpr malformed invalid[]{
    {"help(a);"},{"quit(());"},{"objects(a);"},{"advance();"},{"inspect(a,b);"},
    {"retire(1);"},{"finish(a);"},{"finish(a,b,c);"},
    {"advance(a b);",8,11},{"finish(a+b,c);",7,10},{"finish(a,(b));",9,12}
  };
  for (const auto& input : invalid) {
    fixture state{}; state.parse_controls = true; ckit::graph graph{options()};
    const auto rule = install(graph, state, input.source); const auto owner = graph.region(0).handle;
    commit(graph, rule, owner); const auto& parsed = state.parsed[owner.slot];
    CHECK(state.outcomes[owner.slot] == grammar::status::native_error && parsed.kind);
    if (input.end) CHECK(parsed.problem.begin == input.begin && parsed.problem.end == input.end);
    CHECK(!state.native_calls[owner.slot] && !graph.fact(owner, language::syntax_key).present);
  }
  fixture unrelated{}; unrelated.parse_controls = true; ckit::graph graph{options()};
  const auto rule = install(graph, unrelated, "merge(out,a);"); const auto owner = graph.region(0).handle;
  commit(graph, rule, owner); CHECK(unrelated.outcomes[owner.slot] == grammar::status::no_match);
}
} // namespace

int main() {
  all_authored_clauses();
  CHECK(parallel_chain(1) == parallel_chain(4));
  dependency_versions(1); dependency_versions(4);
  dependency_versions(1,37); dependency_versions(4,37);
  dependency_versions(1,38); dependency_versions(4,38);
  dependency_versions(1,39); dependency_versions(4,39);
  dependency_versions(1,40); dependency_versions(4,40);
  dependency_versions(1,41); dependency_versions(4,41);
  dependency_versions(1,42); dependency_versions(4,42);
  dependency_versions(1,43); dependency_versions(4,43);
  dependency_versions(1,44); dependency_versions(4,44);
  dependency_versions(1,45); dependency_versions(4,45);
  dependency_versions(1,46); dependency_versions(4,46);
  no_fallthrough_and_atomicity(); exact_two_read_budget();
  object_clauses(); object_dependencies(1); object_dependencies(4); object_productions(); exact_two_read_budget(true);
  named_graph_clauses(); named_graph_productions(); object_dependencies(1,true); object_dependencies(4,true); exact_two_read_budget(false,true);
  object_dependencies(1,true,false,48); object_dependencies(4,true,false,48);
  control_clauses(); control_productions(); object_dependencies(1,false,true); object_dependencies(4,false,true); exact_two_read_budget(false,false,true);
  puts("resident semantic groups: actual helper selection/dependencies/atomicity/read-budget tests passed");
}
