#include <ogi_phylo/larch3.hpp>
#include <ckit/core.hpp>

namespace ogi_phylo::larch3 {
namespace {
bool valid_name(const char* name) noexcept {
  if (!name || !*name) return false;
  const auto letter = [](unsigned char c) { return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || c == '_'; };
  if (!letter(static_cast<unsigned char>(*name))) return false;
  size_t size{};
  for (; name[size]; ++size)
    if (size >= 63 || (!letter(static_cast<unsigned char>(name[size])) && !(name[size] >= '0' && name[size] <= '9'))) return false;
  return true;
}
}

workspace::workspace(memory_budget& memory, workspace_options options) noexcept : memory_{&memory}, options_{options} {}
workspace::~workspace() { clear(); }
void workspace::clear() noexcept {
  for (auto& object : objects_) {
    if (object.value) { object.value->~graph(); memory_->deallocate(object.value); object.value = nullptr; }
    object.name[0] = 0;
    // A saturated slot is never reused, so generation wrap cannot resurrect it.
    if (object.generation != __UINT64_MAX__) ++object.generation;
  }
}
uint64_t workspace::object_count() const noexcept {
  uint64_t count{}; for (const auto& object : objects_) if (object.value) ++count; return count;
}
bool workspace::lookup(const char* name, object_handle& result, error& err) const noexcept {
  if (!valid_name(name)) return fail(err, errc::malformed, 0, "invalid object name (identifier, at most 63 bytes)");
  for (uint32_t i = 0; i < 16; ++i) if (objects_[i].value && !strcmp(objects_[i].name, name)) {
    result = {i, objects_[i].generation}; return true;
  }
  return fail(err, errc::invalid_graph, 0, "unknown workspace object");
}
bool workspace::load(const char* name, const char* path, object_handle& result, error& err) noexcept {
  if (!valid_name(name)) return fail(err, errc::malformed, 0, "invalid object name (identifier, at most 63 bytes)");
  if (!path || !*path || !strcmp(path, "-")) return fail(err, errc::malformed, 0, "load requires a nonempty file path (stdin belongs to the REPL)");
  if (options_.workers < 1 || options_.workers > 64) return fail(err, errc::resource_limit, 0, "invalid loader worker count");
  uint32_t slot = 16;
  for (uint32_t i = 0; i < 16; ++i) {
    if (objects_[i].value && !strcmp(objects_[i].name, name)) return fail(err, errc::invalid_graph, 0, "object name is occupied; replacement is not supported");
    if (!objects_[i].value && objects_[i].generation != __UINT64_MAX__ && slot == 16) slot = i;
  }
  if (slot == 16) return fail(err, errc::resource_limit, 0, "workspace object limit (16) reached");
  if (loads_ == __UINT64_MAX__) return fail(err, errc::overflow, 0, "workspace load counter exhausted");
  input_source input;
  if (!input.open(path, options_.input, *memory_, err)) return false;
  auto* allocation = memory_->allocate(sizeof(graph), err);
  if (!allocation) return false;
  auto* value = ::new (allocation) graph{};
  load_options options{.memory=memory_, .storage=options_.storage, .workers=options_.workers,
                       .max_nodes=options_.max_nodes, .max_edges=options_.max_edges};
  if (!load_native(input.view(), options, *value, err) || !finalize_graph(*value, options, err)) {
    value->~graph(); memory_->deallocate(value); return false;
  }
  auto& object = objects_[slot];
  memcpy(object.name, name, strlen(name) + 1); object.value = value; object.load_number = ++loads_;
  result = {slot, object.generation}; return true;
}
bool workspace::inspect(object_handle handle, object_stats& result, error& err) noexcept {
  if (handle.slot >= 16 || !objects_[handle.slot].value || objects_[handle.slot].generation != handle.generation)
    return fail(err, errc::invalid_graph, 0, "invalid or stale workspace handle");
  const auto& object = objects_[handle.slot]; const auto& value = *object.value;
  result = {handle, value.nodes.size(), value.edges.size(), value.mutations.size(), memory_->current(), object.load_number};
  ++inspections_; return true;
}

namespace {
constexpr uint64_t syntax_key = 0x6c61726368330001ULL, command_key = 0x6c61726368330002ULL;
enum class command_kind : uint64_t { load = 1, stats, help, quit };
bool text_is(ckit::text_view text, const char* expected) noexcept { return ckit::equal(text, ckit::literal(expected)); }
bool decode_path(ckit::text_view text, char* destination, error& err) noexcept {
  if (text.size < 2 || text.data[0] != '"' || text.data[text.size - 1] != '"')
    return fail(err, errc::malformed, 0, "path must be a quoted string");
  size_t count{};
  for (size_t i = 1; i + 1 < text.size; ++i) {
    unsigned char c = static_cast<unsigned char>(text.data[i]);
    if (c == '\\') {
      if (++i + 1 >= text.size) return fail(err, errc::malformed, i, "unfinished path escape");
      c = static_cast<unsigned char>(text.data[i]);
      if (c == 'n') c = '\n';
      else if (c == 't') c = '\t';
      else if (c != '\\' && c != '"') return fail(err, errc::malformed, i, "path escape must be backslash, quote, n or t");
    }
    if (!c) return fail(err, errc::malformed, i, "NUL is not allowed in paths");
    if (count == 4095) return fail(err, errc::resource_limit, i, "path exceeds 4095 bytes");
    if (destination) destination[count] = char(c);
    ++count;
  }
  if (!count) return fail(err, errc::malformed, 0, "path must not be empty");
  if (destination) destination[count] = 0;
  return true;
}
void recognize_command(ckit::context& context, ckit::delta& delta, void*) noexcept {
  // Syntax is refined per shared coarse grammarlet, never by a private
  // whole-stream parser. The semantic rule observes this fact separately.
  ckit::token tokens[12]{}; size_t count{};
  for (size_t i = 0; i < context.token_count(); ++i) {
    const auto token = context.token_at(i);
    if (token.kind == ckit::token_kind::newline || text_is(context.text(token), ";")) continue;
    if (count == 12) { delta.fail("too many tokens in command", token.source); return; }
    tokens[count++] = token;
  }
  if (!count) { delta.complete(); return; }
  const auto verb = context.text(tokens[0]); command_kind kind{};
  if (text_is(verb, "load")) kind = command_kind::load;
  else if (text_is(verb, "stats")) kind = command_kind::stats;
  else if (text_is(verb, "help")) kind = command_kind::help;
  else if (text_is(verb, "quit")) kind = command_kind::quit;
  else { delta.fail("unknown command (load, stats, help, quit)", tokens[0].source); return; }
  delta.narrow(uint64_t{1} << (uint64_t(kind) - 1));
  const auto at = [&](size_t i, const char* expected) { return i < count && text_is(context.text(tokens[i]), expected); };
  const bool has_name = kind == command_kind::load || kind == command_kind::stats;
  if (has_name) {
    const auto expected = kind == command_kind::load ? 6u : 4u;
    if (count != expected || !at(1, "(") || tokens[2].kind != ckit::token_kind::identifier || !at(count - 1, ")") ||
        (kind == command_kind::load && (!at(3, ",") || tokens[4].kind != ckit::token_kind::quoted))) {
      delta.fail(kind == command_kind::load ? "expected load(NAME, \"PATH\")" : "expected stats(NAME)", context.subject().source); return;
    }
  } else if (count != 1 && !(count == 3 && at(1, "(") && at(2, ")"))) {
    delta.fail("help and quit take no arguments", context.subject().source); return;
  }
  ckit::fact_value syntax{}; syntax.words[0] = uint64_t(kind);
  const auto origin = context.subject().source.begin;
  if (has_name) { syntax.words[1] = tokens[2].source.begin - origin; syntax.words[2] = tokens[2].source.end - origin; }
  if (kind == command_kind::load) { syntax.words[3] = tokens[4].source.begin - origin; syntax.words[4] = tokens[4].source.end - origin; }
  if (!delta.emit(syntax_key, syntax, ckit::fact_domain::syntax)) delta.fail("command syntax output limit");
}
void resolve_command(ckit::context& context, ckit::delta& delta, void*) noexcept {
  const auto syntax = context.read(syntax_key);
  if (!syntax.present) { delta.block(); return; }
  const auto& value = syntax.value; const auto source = context.bytes();
  const auto kind = command_kind(value.words[0]);
  if (kind == command_kind::load || kind == command_kind::stats) {
    const auto begin = value.words[1], end = value.words[2];
    if (begin > end || end > source.size || end - begin > 63) { delta.fail("object name exceeds 63 bytes"); return; }
    char name[64]{}; memcpy(name, source.data + begin, size_t(end - begin));
    if (!valid_name(name)) { delta.fail("invalid object identifier", {context.subject().source.begin + size_t(begin), context.subject().source.begin + size_t(end)}); return; }
  }
  if (kind == command_kind::load) {
    const auto begin = value.words[3], end = value.words[4]; error err{};
    if (begin > end || end > source.size || !decode_path({source.data + begin, size_t(end - begin)}, nullptr, err)) {
      delta.fail(err.message[0] ? err.message : "invalid path span", {context.subject().source.begin + size_t(begin), context.subject().source.begin + size_t(end)}); return;
    }
  }
  if (!delta.emit(command_key, value, ckit::fact_domain::semantic)) delta.fail("command semantic output limit");
}
ckit::options core_options(frontend_options options) noexcept {
  ckit::options result{}; result.mode = ckit::coarse_mode::commands; result.initial_candidates = 15;
  result.budget.source_bytes = size_t(options.max_source_bytes);
  result.budget.regions = options.max_commands; result.budget.memory_bytes = size_t(options.memory_bytes);
  result.budget.facts = size_t(options.max_commands) * 2;
  result.budget.rules = 2;
  return result;
}
bool core_success(ckit::result status, error& err) noexcept {
  return status == ckit::result::ok || fail(err, status == ckit::result::exhausted ? errc::resource_limit : errc::malformed, 0, ckit::result_name(status));
}
}

struct command_frontend::implementation {
  ckit::graph graph;
  uint64_t committed{};
  size_t next_region{};
  parse_status status{parse_status::need_input};
  bool begun{}, consumed{}, failed{}, quit{};
  error failure{};
  char diagnostic[112]{};
  explicit implementation(frontend_options options) noexcept : graph{core_options(options)} {}
};
command_frontend::command_frontend(memory_budget& memory, frontend_options options) noexcept : memory_{&memory}, options_{options} {}
command_frontend::~command_frontend() {
  if (impl_) { impl_->~implementation(); memory_->deallocate(impl_); }
}
bool command_frontend::begin(byte_view source, error& err) noexcept {
  if (impl_) { impl_->status = parse_status::invalid; impl_->begun = false; }
  if (!options_.max_source_bytes || options_.max_source_bytes > __SIZE_MAX__ || !options_.memory_bytes ||
      options_.memory_bytes > __SIZE_MAX__ || !options_.max_commands || options_.max_commands > 65536)
    return fail(err, errc::resource_limit, 0, "invalid explicit parser limits");
  if (source.size > options_.max_source_bytes || (source.size && !source.data)) return fail(err, errc::resource_limit, 0, "command source exceeds submission cap");
  if (!impl_) {
    auto* allocation = memory_->allocate(sizeof(implementation), err); if (!allocation) return false;
    impl_ = ::new (allocation) implementation{options_};
    if (!impl_->graph.valid()) {
      impl_->~implementation(); memory_->deallocate(impl_); impl_ = nullptr;
      return fail(err, errc::resource_limit, 0, "ckit parser allocation failed");
    }
    if (!core_success(impl_->graph.add_rule({1, recognize_command, nullptr, ckit::kind_mask(ckit::region_kind::command)}), err) ||
        !core_success(impl_->graph.add_rule({2, resolve_command, nullptr, ckit::kind_mask(ckit::region_kind::command)}), err)) {
      impl_->~implementation(); memory_->deallocate(impl_); impl_ = nullptr;
      return false;
    }
  }
  if (!core_success(impl_->graph.set_source({reinterpret_cast<const char*>(source.data), source.size}), err)) return false;
  impl_->committed = 0; impl_->next_region = 0; impl_->begun = true; impl_->consumed = impl_->failed = impl_->quit = false;
  impl_->status = parse_status::need_input; impl_->failure = {}; return true;
}
bool command_frontend::append(byte_view suffix, error& err) noexcept {
  if (!impl_ || !impl_->begun || impl_->consumed) return fail(err, errc::malformed, 0, "append requires an unconsumed submission");
  impl_->status = parse_status::invalid;
  impl_->begun = false;
  if (suffix.size && !suffix.data) return fail(err, errc::malformed, 0, "invalid append bytes");
  if (suffix.size > options_.max_source_bytes - impl_->graph.source().size) return fail(err, errc::resource_limit, 0, "command source exceeds submission cap");
  impl_->status = parse_status::need_input;
  if (!core_success(impl_->graph.append({reinterpret_cast<const char*>(suffix.data), suffix.size}), err)) return false;
  impl_->begun = true;
  return true;
}
parse_status command_frontend::refine(uint32_t workers, error& err) noexcept {
  if (!impl_ || !impl_->begun) { fail(err, errc::malformed, 0, "no command submission"); return parse_status::invalid; }
  if (workers != 1 && workers != 4) { fail(err, errc::resource_limit, 0, "refinement supports one or four workers"); return impl_->status = parse_status::invalid; }
  const auto report = impl_->graph.run(workers);
  if (!core_success(report.status, err)) return impl_->status = parse_status::invalid;
  auto status = parse_status::ready;
  for (size_t i = 0; i < impl_->graph.region_count(); ++i) {
    const auto region = impl_->graph.region(i);
    if (region.state == ckit::availability::error) {
      const auto diagnostic = impl_->graph.region_diagnostic(region.handle);
      memcpy(impl_->diagnostic, diagnostic.message, sizeof(impl_->diagnostic));
      impl_->diagnostic[sizeof(impl_->diagnostic) - 1] = 0;
      fail(err, errc::malformed, region.source.begin,
           impl_->diagnostic[0] ? impl_->diagnostic : "invalid command syntax or arguments");
      return impl_->status = parse_status::invalid;
    }
    if (region.state == ckit::availability::need_input) status = parse_status::need_input;
    else if (!impl_->graph.fact(region.handle, command_key).present) {
      // Separator-only input is a no-op; genuine missing semantic output is not.
      bool meaningful{};
      for (size_t j = 0; j < region.token_count; ++j) {
        const auto token = impl_->graph.region_token(region.handle, j);
        if (token.kind != ckit::token_kind::newline && !text_is(impl_->graph.token_text(token), ";")) meaningful = true;
      }
      if (meaningful) { fail(err, errc::malformed, region.source.begin, "command refinement did not complete"); return impl_->status = parse_status::invalid; }
    }
  }
  return impl_->status = status;
}
bool command_frontend::dispatch(workspace& workspace, FILE* output, dispatch_result& result, error& err) noexcept {
  result = {};
  if (!impl_ || impl_->status != parse_status::ready) return fail(err, errc::malformed, 0, "only complete valid submissions may execute");
  result = {impl_->committed, impl_->quit};
  if (impl_->failed) { err = impl_->failure; return false; }
  impl_->consumed = true;
  auto failed = [&]() { impl_->failed = true; impl_->failure = err; result = {impl_->committed, impl_->quit}; return false; };
  while (impl_->next_region < impl_->graph.region_count() && !impl_->quit) {
    const auto region = impl_->graph.region(impl_->next_region++);
    const auto source = impl_->graph.bytes(region.handle);
    const auto fact = impl_->graph.fact(region.handle, command_key); if (!fact.present) continue;
    const auto& value = fact.value; const auto kind = command_kind(value.words[0]);
    char name[64]{}; char path[4096]{};
    if (kind == command_kind::load || kind == command_kind::stats) memcpy(name, source.data + value.words[1], size_t(value.words[2] - value.words[1]));
    object_handle handle{}; object_stats stats{}; int written{};
    if (kind == command_kind::load) {
      if (!decode_path({source.data + value.words[3], size_t(value.words[4] - value.words[3])}, path, err) || !workspace.load(name, path, handle, err)) return failed();
      ++impl_->committed;
      if (output) written = fprintf(output, "loaded %s handle=%u:%llu loads=%llu\n", name, handle.slot, (unsigned long long)handle.generation, (unsigned long long)workspace.load_count());
    } else if (kind == command_kind::stats) {
      if (!workspace.lookup(name, handle, err) || !workspace.inspect(handle, stats, err)) return failed();
      ++impl_->committed;
      if (output) written = fprintf(output, "stats %s handle=%u:%llu nodes=%llu edges=%llu mutations=%llu workspace_owned_bytes=%llu load=%llu\n", name,
        handle.slot, (unsigned long long)handle.generation, (unsigned long long)stats.nodes, (unsigned long long)stats.edges,
        (unsigned long long)stats.mutations, (unsigned long long)stats.owned_bytes, (unsigned long long)stats.load_number);
    } else if (kind == command_kind::help) {
      ++impl_->committed;
      if (output) written = fprintf(output, "load(NAME, \"PATH\"); stats(NAME); help; quit;\nNames are identifiers. Loads retain native DAGs; occupied names are rejected.\n");
    } else { ++impl_->committed; impl_->quit = true; }
    if (written < 0) { fail(err, errc::io, 0, "command output failed after committed operation"); return failed(); }
  }
  result = {impl_->committed, impl_->quit}; return true;
}
frontend_metrics command_frontend::metrics() const noexcept {
  if (!impl_) return {};
  const auto counts = impl_->graph.counters();
  return {impl_->graph.source().size, impl_->graph.region_count(), counts.rule_calls, counts.live_bytes, counts.peak_bytes,
          counts.reused_regions, counts.invalidated_regions};
}

bool run_stream(FILE* input, FILE* output, FILE* diagnostics, bool interactive, workspace& workspace,
                command_frontend& frontend, uint32_t workers, error& err) noexcept {
  uint64_t total_committed{}; bool pending{}, continuation{}; char chunk[4096]{};
  auto failed = [&]() {
    if (diagnostics) fprintf(diagnostics, "larch3: stopped after committed_commands=%llu; %s (offset %llu)\n",
      (unsigned long long)total_committed, err.message, (unsigned long long)err.offset);
    return false;
  };
  auto rejected = [&](errc code, uint64_t offset, const char* message) {
    fail(err, code, offset, message); return failed();
  };
  if (!input) return rejected(errc::io, 0, "missing command input stream");
  for (;;) {
    if (!pending && !frontend.begin({}, err)) return failed();
    if (interactive && output) { if (fprintf(output, continuation ? "... " : "larch3> ") < 0 || fflush(output)) return rejected(errc::io, 0, "prompt output failed"); }
    size_t size{}; bool newline{}, eof{};
    while (size != sizeof(chunk)) {
      const int c = fgetc(input);
      if (c == EOF) { eof = true; break; }
      chunk[size++] = char(c); if (c == '\n') { newline = true; break; }
    }
    if (ferror(input)) return rejected(errc::io, 0, "command stream read failed");
    if (!size && eof && !pending) return true;
    if (size && !frontend.append({reinterpret_cast<const uint8_t*>(chunk), size, 0}, err)) return failed();
    pending = pending || size;
    if (!newline && !eof) continue;
    // A physical EOF also ends an otherwise complete command lacking its last
    // newline. An open quote/delimiter remains NeedInput after this terminator.
    if (eof) {
      constexpr uint8_t terminator = '\n';
      if (!frontend.append({&terminator, 1, 0}, err)) return failed();
    }
    const auto status = frontend.refine(workers, err);
    if (status == parse_status::need_input) {
      if (eof) return rejected(errc::malformed, frontend.metrics().source_bytes, "EOF in incomplete command");
      continuation = true; continue;
    }
    dispatch_result result{};
    const bool okay = status == parse_status::ready && frontend.dispatch(workspace, output, result, err);
    total_committed += result.committed_commands;
    if (!okay) {
      failed();
      if (!interactive) return false;
    }
    if (result.quit || eof) return okay;
    pending = false; continuation = false;
  }
}

}  // namespace ogi_phylo::larch3
