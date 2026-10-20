#include <ogi_phylo/larch3.hpp>
#include <ogi_phylo/save_native.hpp>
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

namespace {
constexpr uint64_t syntax_key = 0x6c61726368330001ULL, command_key = 0x6c61726368330002ULL;
enum class command_kind : uint64_t { load = 1, stats, help, quit, sample, begin, advance, inspect, finish, clades, retire, drop, objects, save, fitch, merge, sample_batch };
// Facts are pointer-free and all spans are region-relative. Syntax records
// numeric token indices; the separate semantic rule turns them into values.
constexpr size_t numeric_count_word = 5, numeric_word = 6, path_begin_word = 13, path_end_word = 14;
// Name-list commands reuse the ordinary numeric words for up-to-five span
// pairs. Their count fits the last word; all other fact layouts stay put.
constexpr size_t list_name_count_word = 15;
bool name_list(command_kind kind) noexcept { return kind == command_kind::fitch || kind == command_kind::merge; }
struct command_shape { const char* signature; uint8_t arguments, names, numbers; bool path; };
command_shape shape(command_kind kind) noexcept {
  switch (kind) {
    case command_kind::load: return {"expected load(NAME, \"PATH\")", 2, 1, 0, true};
    case command_kind::stats: return {"expected stats(NAME)", 1, 1, 0, false};
    case command_kind::sample: return {"expected sample(TREE, DAG, SEED, ID)", 4, 2, 2, false};
    case command_kind::sample_batch: return {"expected sample_batch(PREFIX, DAG, SEED, START, COUNT)", 5, 2, 3, false};
    case command_kind::begin: return {"expected begin(RUN, TREE, R0, R1, R2, R3, WAVES, TRIALS, SEED)", 9, 2, 7, false};
    case command_kind::advance: return {"expected advance(RUN)", 1, 1, 0, false};
    case command_kind::inspect: return {"expected inspect(RUN)", 1, 1, 0, false};
    case command_kind::finish: return {"expected finish(RESULT, RUN)", 2, 2, 0, false};
    case command_kind::clades: return {"expected clades(TREE, CURSOR, MIN_LEAVES, MAX_LEAVES, SCAN, LIMIT)", 6, 1, 5, false};
    case command_kind::retire: return {"expected retire(RUN)", 1, 1, 0, false};
    case command_kind::drop: return {"expected drop(NAME)", 1, 1, 0, false};
    case command_kind::objects: return {"objects takes no arguments", 0, 0, 0, false};
    case command_kind::save: return {"expected save(NAME, \"PATH\")", 2, 1, 0, true};
    case command_kind::fitch: return {"expected fitch(PREFIX, TREE0[, TREE1[, TREE2[, TREE3]]])", 2, 2, 0, false};
    case command_kind::merge: return {"expected merge(OUT, INPUT0[, INPUT1[, INPUT2[, INPUT3]]])", 2, 2, 0, false};
    default: return {"help and quit take no arguments", 0, 0, 0, false};
  }
}
bool text_is(ckit::text_view text, const char* expected) noexcept { return ckit::equal(text, ckit::literal(expected)); }
bool unsigned_decimal(ckit::text_view text, uint64_t& value) noexcept {
  if (!text.size) return false;
  value = 0;
  for (size_t i = 0; i < text.size; ++i) {
    const auto c = static_cast<unsigned char>(text.data[i]);
    if (c < '0' || c > '9' || value > (__UINT64_MAX__ - uint64_t(c - '0')) / 10) return false;
    value = value * 10 + uint64_t(c - '0');
  }
  return true;
}
bool decode_path(ckit::text_view text, char* destination, error& err, bool allow_dash=true) noexcept {
  if (text.size < 2 || text.data[0] != '"' || text.data[text.size - 1] != '"')
    return fail(err, errc::malformed, 0, "path must be a quoted string");
  size_t count{}; unsigned char first{};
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
    if (!count) first=c;
    if (destination) destination[count] = char(c);
    ++count;
  }
  if (!count) return fail(err, errc::malformed, 0, "path must not be empty");
  if (!allow_dash && count==1 && first=='-') return fail(err, errc::malformed, 0, "save requires a file path, not '-'");
  if (destination) destination[count] = 0;
  return true;
}
void recognize_command(ckit::context& context, ckit::delta& delta, void*) noexcept {
  // Syntax is refined per shared coarse grammarlet, never by a private
  // whole-stream parser. The semantic rule observes this fact separately.
  ckit::token tokens[24]{}; size_t token_indices[24]{}; size_t count{};
  for (size_t i = 0; i < context.token_count(); ++i) {
    const auto token = context.token_at(i);
    if (token.kind == ckit::token_kind::newline) continue;
    if (text_is(context.text(token), ";")) {
      bool trailing = true;
      for (size_t j = i + 1; j < context.token_count(); ++j)
        if (context.token_at(j).kind != ckit::token_kind::newline) { trailing = false; break; }
      // Only the command's actual final separator is ignorable. A nested
      // semicolon is punctuation and must fail the command's argument grammar.
      if (trailing) continue;
    }
    if (count == 24) { delta.fail("too many tokens in command", token.source); return; }
    token_indices[count] = i;
    tokens[count++] = token;
  }
  if (!count) { delta.complete(); return; }
  const auto verb = context.text(tokens[0]); command_kind kind{};
  if (text_is(verb, "load")) kind = command_kind::load;
  else if (text_is(verb, "stats")) kind = command_kind::stats;
  else if (text_is(verb, "help")) kind = command_kind::help;
  else if (text_is(verb, "quit")) kind = command_kind::quit;
  else if (text_is(verb, "sample")) kind = command_kind::sample;
  else if (text_is(verb, "sample_batch")) kind = command_kind::sample_batch;
  else if (text_is(verb, "begin")) kind = command_kind::begin;
  else if (text_is(verb, "advance")) kind = command_kind::advance;
  else if (text_is(verb, "inspect")) kind = command_kind::inspect;
  else if (text_is(verb, "finish")) kind = command_kind::finish;
  else if (text_is(verb, "clades")) kind = command_kind::clades;
  else if (text_is(verb, "retire")) kind = command_kind::retire;
  else if (text_is(verb, "drop")) kind = command_kind::drop;
  else if (text_is(verb, "objects")) kind = command_kind::objects;
  else if (text_is(verb, "save")) kind = command_kind::save;
  else if (text_is(verb, "fitch")) kind = command_kind::fitch;
  else if (text_is(verb, "merge")) kind = command_kind::merge;
  else { delta.fail("unknown command (try help)", tokens[0].source); return; }
  delta.narrow(uint64_t{1} << (uint64_t(kind) - 1));
  const auto at = [&](size_t i, const char* expected) { return i < count && text_is(context.text(tokens[i]), expected); };
  auto expected = shape(kind);
  if (name_list(kind) && count >= 6 && count <= 12 && !(count % 2))
    expected.arguments = expected.names = uint8_t((count - 2) / 2);
  if (expected.arguments) {
    bool valid = count == size_t(expected.arguments) * 2 + 2 && at(1, "(") && at(count - 1, ")");
    for (size_t i = 0; valid && i < expected.arguments; ++i) {
      const auto index = 2 + i * 2;
      const auto required = i < expected.names ? ckit::token_kind::identifier :
                            expected.path ? ckit::token_kind::quoted : ckit::token_kind::integer;
      valid = tokens[index].kind == required && (i + 1 == expected.arguments || at(index + 1, ","));
    }
    if (!valid) { delta.fail(expected.signature, context.subject().source); return; }
  } else if (count != 1 && !(count == 3 && at(1, "(") && at(2, ")"))) {
    delta.fail(expected.signature, context.subject().source); return;
  }
  ckit::fact_value syntax{}; syntax.words[0] = uint64_t(kind);
  const auto origin = context.subject().source.begin;
  for (size_t i = 0; i < expected.names; ++i) {
    syntax.words[1 + i * 2] = tokens[2 + i * 2].source.begin - origin;
    syntax.words[2 + i * 2] = tokens[2 + i * 2].source.end - origin;
  }
  if (name_list(kind)) syntax.words[list_name_count_word] = expected.names;
  else syntax.words[numeric_count_word] = expected.numbers;
  for (size_t i = 0; i < expected.numbers; ++i)
    syntax.words[numeric_word + i] = token_indices[2 + (expected.names + i) * 2];
  if (expected.path) {
    syntax.words[path_begin_word] = tokens[4].source.begin - origin;
    syntax.words[path_end_word] = tokens[4].source.end - origin;
  }
  if (!delta.emit(syntax_key, syntax, ckit::fact_domain::syntax)) delta.fail("command syntax output limit");
}
void resolve_command(ckit::context& context, ckit::delta& delta, void*) noexcept {
  const auto syntax = context.read(syntax_key);
  if (!syntax.present) { delta.block(); return; }
  auto value = syntax.value; const auto source = context.bytes();
  const auto kind = command_kind(value.words[0]);
  auto expected = shape(kind);
  if (name_list(kind)) expected.arguments = expected.names = uint8_t(value.words[list_name_count_word]);
  for (size_t i = 0; i < expected.names; ++i) {
    const auto begin = value.words[1 + i * 2], end = value.words[2 + i * 2];
    if (begin > end || end > source.size || end - begin > 63) { delta.fail("object name exceeds 63 bytes"); return; }
    char name[64]{}; memcpy(name, source.data + begin, size_t(end - begin));
    if (!valid_name(name)) { delta.fail("invalid object identifier", {context.subject().source.begin + size_t(begin), context.subject().source.begin + size_t(end)}); return; }
    if ((kind == command_kind::fitch || kind == command_kind::sample_batch) && !i && end - begin > 61) {
      delta.fail("PREFIX exceeds 61 bytes", {context.subject().source.begin + size_t(begin), context.subject().source.begin + size_t(end)}); return;
    }
  }
  if (expected.path) {
    const auto begin = value.words[path_begin_word], end = value.words[path_end_word]; error err{};
    if (begin > end || end > source.size || !decode_path({source.data + begin, size_t(end - begin)}, nullptr, err, kind!=command_kind::save)) {
      delta.fail(err.message[0] ? err.message : "invalid path span", {context.subject().source.begin + size_t(begin), context.subject().source.begin + size_t(end)}); return;
    }
  }
  for (size_t i = 0; i < expected.numbers; ++i) {
    const auto token = context.token_at(size_t(value.words[numeric_word + i]));
    uint64_t number{};
    if (!unsigned_decimal(context.text(token), number)) {
      delta.fail("integer must be unsigned decimal within uint64 range", token.source); return;
    }
    value.words[numeric_word + i] = number;
    if (kind == command_kind::begin && ((i == 4 && (number < 1 || number > 4)) || (i == 5 && (number < 1 || number > 8)))) {
      delta.fail(i == 4 ? "WAVES must be 1..4" : "TRIALS must be 1..8", token.source); return;
    }
    if (kind == command_kind::clades) {
      const char* problem{};
      if (i == 1 && number < 2) problem = "MIN_LEAVES must be at least 2";
      else if (i == 2 && number < value.words[numeric_word + 1]) problem = "MAX_LEAVES must be at least MIN_LEAVES";
      else if (i == 3 && !number) problem = "SCAN must be positive";
      else if (i == 4 && (!number || number > 64)) problem = "LIMIT must be 1..64";
      if (problem) { delta.fail(problem, token.source); return; }
    }
    if (kind == command_kind::sample_batch && i == 2) {
      if (number < 1 || number > 4) { delta.fail("COUNT must be 1..4", token.source); return; }
      if (value.words[numeric_word + 1] > __UINT64_MAX__ - (number - 1)) {
        delta.fail("START + COUNT - 1 exceeds uint64 range", token.source); return;
      }
    }
  }
  if (!delta.emit(command_key, value, ckit::fact_domain::semantic)) delta.fail("command semantic output limit");
}
ckit::options core_options(frontend_options options) noexcept {
  ckit::options result{}; result.mode = ckit::coarse_mode::commands; result.initial_candidates = 131071;
  result.budget.source_bytes = size_t(options.max_source_bytes);
  result.budget.regions = options.max_commands; result.budget.memory_bytes = size_t(options.memory_bytes);
  result.budget.facts = size_t(options.max_commands) * 2;
  result.budget.rules = 2;
  return result;
}
bool core_success(ckit::result status, error& err) noexcept {
  return status == ckit::result::ok || fail(err, status == ckit::result::exhausted ? errc::resource_limit : errc::malformed, 0, ckit::result_name(status));
}
const char* phase_name(run_phase phase) noexcept {
  switch (phase) {
    case run_phase::ready: return "ready";
    case run_phase::active: return "active";
    case run_phase::exhausted: return "exhausted";
    case run_phase::failed: return "failed";
    case run_phase::finalized: return "finalized";
  }
  return "invalid";
}
const char* kind_name(object_kind kind) noexcept {
  switch (kind) {
    case object_kind::loaded_dag: return "loaded_dag";
    case object_kind::sampled_tree: return "sampled_tree";
    case object_kind::merged_result: return "merged_result";
    case object_kind::fitch_tree: return "fitch_tree";
  }
  return "invalid";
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
      fail(err, errc::malformed, diagnostic.source.begin,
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
    char names[5][64]{}; char path[4096]{};
    auto expected = shape(kind);
    if (name_list(kind)) expected.arguments = expected.names = uint8_t(value.words[list_name_count_word]);
    for (size_t i = 0; i < expected.names; ++i)
      memcpy(names[i], source.data + value.words[1 + i * 2], size_t(value.words[2 + i * 2] - value.words[1 + i * 2]));
    const auto* numbers = value.words + numeric_word;
    object_handle handle{}, source_handle{}; object_stats stats{}; run_handle run{}; run_stats run_stats{}; int written{};
    if (kind == command_kind::load) {
      if (!decode_path({source.data + value.words[path_begin_word], size_t(value.words[path_end_word] - value.words[path_begin_word])}, path, err) ||
          !workspace.load(names[0], path, handle, err)) return failed();
      ++impl_->committed;
      if (output) written = fprintf(output, "loaded %s handle=%u:%llu loads=%llu\n", names[0], handle.slot, (unsigned long long)handle.generation, (unsigned long long)workspace.load_count());
    } else if (kind == command_kind::stats) {
      if (!workspace.lookup(names[0], handle, err) || !workspace.inspect(handle, stats, err)) return failed();
      ++impl_->committed;
      if (output) written = fprintf(output, "stats %s handle=%u:%llu nodes=%llu edges=%llu mutations=%llu workspace_owned_bytes=%llu load=%llu kind=%u reserved_bytes=%llu\n", names[0],
        handle.slot, (unsigned long long)handle.generation, (unsigned long long)stats.nodes, (unsigned long long)stats.edges,
        (unsigned long long)stats.mutations, (unsigned long long)stats.owned_bytes, (unsigned long long)stats.load_number,
        unsigned(stats.kind), (unsigned long long)workspace.reserved_bytes());
    } else if (kind == command_kind::sample) {
      if (!workspace.lookup(names[1], source_handle, err) || !workspace.sample(names[0], source_handle, numbers[0], numbers[1], handle, err)) return failed();
      ++impl_->committed;
      if (output) written = fprintf(output, "sampled %s source=%s handle=%u:%llu seed=%llu id=%llu loads=%llu\n", names[0], names[1],
        handle.slot, (unsigned long long)handle.generation, (unsigned long long)numbers[0], (unsigned long long)numbers[1],
        (unsigned long long)workspace.load_count());
    } else if (kind == command_kind::sample_batch) {
      object_handle outputs[4]{}; resident_sample_report report{};
      if (!workspace.lookup(names[1], source_handle, err) ||
          !workspace.sample_trees(names[0], source_handle, numbers[0], numbers[1], size_t(numbers[2]), outputs, report, err)) return failed();
      ++impl_->committed; // All independently owned trees precede the one response boundary.
      if (output) {
        const auto& batch = report.batch; const auto& control = report.controller;
        written = fprintf(output,
          "sample_batch %s source=%u:%llu seed=%llu start=%llu count=%llu published=%llu reserved_bytes=%llu source_prepared=%u cancelled=%u workers_requested=%u workers_used=%u submitted=%llu succeeded=%llu failed=%llu cancelled_jobs=%llu native_aggregate_reserved_bytes=%llu native_owned_live_bytes=%llu native_owned_peak_upper_bound_bytes=%llu native_scratch_peak_upper_bound_bytes=%llu native_allocations=%llu native_tracked_copy_bytes=%llu native_planned_bytes=%llu native_reserved_bytes=%llu native_metadata_bytes=%llu native_index_bytes=%llu native_virtual_bytes=%llu source_prepare_ns=%llu batch_prepare_ns=%llu batch_ns=%llu total_ns=%llu controller_limit_bytes=%llu controller_current_bytes=%llu controller_peak_bytes=%llu controller_scratch_peak_bytes=%llu controller_allocations=%llu controller_tracked_copy_bytes=%llu\n",
          names[0], report.source.slot, (unsigned long long)report.source.generation,
          (unsigned long long)report.seed, (unsigned long long)report.start, (unsigned long long)report.count,
          (unsigned long long)report.published, (unsigned long long)report.reserved_bytes,
          unsigned(report.source_prepared), unsigned(report.cancelled), batch.workers_requested, batch.workers_used,
          (unsigned long long)batch.submitted, (unsigned long long)batch.succeeded, (unsigned long long)batch.failed,
          (unsigned long long)batch.cancelled, (unsigned long long)batch.aggregate_reserved_bytes,
          (unsigned long long)batch.owned_live_bytes, (unsigned long long)batch.owned_peak_upper_bound_bytes,
          (unsigned long long)batch.scratch_peak_upper_bound_bytes, (unsigned long long)batch.allocation_count,
          (unsigned long long)batch.tracked_copy_bytes, (unsigned long long)batch.planned_bytes,
          (unsigned long long)batch.reserved_bytes, (unsigned long long)batch.metadata_bytes,
          (unsigned long long)batch.index_bytes, (unsigned long long)batch.virtual_bytes,
          (unsigned long long)report.source_prepare_ns, (unsigned long long)batch.prepare_ns,
          (unsigned long long)batch.batch_ns, (unsigned long long)report.total_ns,
          (unsigned long long)control.limit_bytes, (unsigned long long)control.current_bytes,
          (unsigned long long)control.peak_bytes, (unsigned long long)control.scratch_peak_bytes,
          (unsigned long long)control.allocations, (unsigned long long)control.tracked_copy_bytes);
        const auto prefix_size = strlen(names[0]); // Semantic fact guarantees 1..61 bytes.
        for (size_t i = 0; written >= 0 && i < report.count; ++i) {
          char destination[64]{}; memcpy(destination, names[0], prefix_size);
          destination[prefix_size] = '_'; destination[prefix_size + 1] = char('0' + i); destination[prefix_size + 2] = 0;
          const auto& job = report.jobs[i]; const auto& sample = job.sampling;
          const auto& validation = job.validation; const auto& budget = job.output;
          written = fprintf(output,
            "sample_job %s id=%llu handle=%u:%llu status=%u problem=%u problem_offset=%llu selected_nodes=%llu selected_edges=%llu selected_mutations=%llu selected_alleles=%llu clades=%llu choice_groups=%llu rng_draws=%llu source_edges_examined=%llu selection_signature=%llu workspace_bytes=%llu payload_copied_bytes=%llu plan_ns=%llu emit_ns=%llu genome_ns=%llu finalize_ns=%llu sampling_ns=%llu validation_nodes=%llu validation_edges=%llu validation_clades=%llu validation_leaves=%llu semantics_ns=%llu embedding_ns=%llu validation_ns=%llu output_limit_bytes=%llu output_current_bytes=%llu output_peak_bytes=%llu output_scratch_peak_bytes=%llu output_allocations=%llu output_tracked_copy_bytes=%llu\n",
            destination, (unsigned long long)job.id, outputs[i].slot, (unsigned long long)outputs[i].generation,
            unsigned(job.status), unsigned(job.problem), (unsigned long long)job.problem_offset,
            (unsigned long long)sample.selected_nodes, (unsigned long long)sample.selected_edges,
            (unsigned long long)sample.selected_mutations, (unsigned long long)sample.selected_alleles,
            (unsigned long long)sample.clades, (unsigned long long)sample.choice_groups,
            (unsigned long long)sample.rng_draws, (unsigned long long)sample.source_edges_examined,
            (unsigned long long)sample.selection_signature, (unsigned long long)sample.workspace_bytes,
            (unsigned long long)sample.payload_copied_bytes, (unsigned long long)sample.plan_ns,
            (unsigned long long)sample.emit_ns, (unsigned long long)sample.genome_ns,
            (unsigned long long)sample.finalize_ns, (unsigned long long)sample.total_ns,
            (unsigned long long)validation.nodes, (unsigned long long)validation.edges,
            (unsigned long long)validation.clades, (unsigned long long)validation.leaves,
            (unsigned long long)validation.semantics_ns, (unsigned long long)validation.embedding_ns,
            (unsigned long long)validation.total_ns, (unsigned long long)budget.limit_bytes,
            (unsigned long long)budget.current_bytes, (unsigned long long)budget.peak_bytes,
            (unsigned long long)budget.scratch_peak_bytes, (unsigned long long)budget.allocations,
            (unsigned long long)budget.tracked_copy_bytes);
        }
      }
    } else if (kind == command_kind::fitch) {
      resident_fitch_request requests[4]{}; object_handle outputs[4]{}; resident_fitch_report report{};
      char destinations[4][64]{}; const auto count = size_t(expected.names - 1);
      const auto prefix_size = strlen(names[0]); // Semantic fact guarantees 1..61 bytes.
      for (size_t i = 0; i < count; ++i) {
        memcpy(destinations[i], names[0], prefix_size);
        destinations[i][prefix_size] = '_';
        destinations[i][prefix_size + 1] = char('0' + i); // At most four inputs.
        destinations[i][prefix_size + 2] = 0;
        requests[i].destination = destinations[i];
        if (!workspace.lookup(names[i + 1], requests[i].source, err)) return failed();
      }
      if (!workspace.fitch_trees(requests, count, outputs, report, err)) return failed();
      // The workspace publishes the entire verified batch before this single
      // command commits. Response failure never removes those independent owners.
      ++impl_->committed;
      if (output) {
        const auto& batch = report.batch; const auto& control = report.controller;
        written = fprintf(output,
          "fitch %s count=%llu initialized_sources=%llu published=%llu reserved_bytes=%llu submitted=%llu succeeded=%llu failed=%llu cancelled=%llu workers_requested=%u workers_used=%u peak_active_job_lifetimes=%llu initialization_ns=%llu batch_ns=%llu controller_limit_bytes=%llu controller_current_bytes=%llu controller_peak_bytes=%llu controller_scratch_peak_bytes=%llu controller_allocations=%llu controller_tracked_copy_bytes=%llu\n",
          names[0], (unsigned long long)report.count, (unsigned long long)report.initialized_sources,
          (unsigned long long)report.published, (unsigned long long)report.reserved_bytes,
          (unsigned long long)batch.submitted, (unsigned long long)batch.succeeded, (unsigned long long)batch.failed,
          (unsigned long long)batch.cancelled, batch.workers_requested, batch.workers_used,
          (unsigned long long)batch.peak_active_job_lifetimes, (unsigned long long)report.initialization_ns,
          (unsigned long long)batch.batch_ns, (unsigned long long)control.limit_bytes,
          (unsigned long long)control.current_bytes, (unsigned long long)control.peak_bytes,
          (unsigned long long)control.scratch_peak_bytes, (unsigned long long)control.allocations,
          (unsigned long long)control.tracked_copy_bytes);
        for (size_t i = 0; written >= 0 && i < count; ++i) {
          const auto& job = report.jobs[i]; const auto& score = job.reassignment;
          const auto& validation = job.validation; const auto& budget = job.output;
          written = fprintf(output,
            "fitch_job %s source=%u:%llu handle=%u:%llu status=%u nodes=%llu edges=%llu leaves=%llu active_sites=%llu source_score=%llu source_ua_score=%llu score=%llu ua_score=%llu mutations=%llu alleles=%llu tiles=%llu dp_passes=%llu node_site_cells=%llu edge_site_cells=%llu leaf_lookups=%llu workspace_bytes=%llu payload_copied_bytes=%llu reassignment_ns=%llu validation_score=%llu validation_ua_score=%llu validation_node_site_cells=%llu validation_edge_site_cells=%llu validation_ns=%llu output_limit_bytes=%llu output_current_bytes=%llu output_peak_bytes=%llu output_scratch_peak_bytes=%llu output_allocations=%llu output_tracked_copy_bytes=%llu\n",
            destinations[i], job.source.slot, (unsigned long long)job.source.generation,
            outputs[i].slot, (unsigned long long)outputs[i].generation, unsigned(job.status),
            (unsigned long long)score.nodes, (unsigned long long)score.edges, (unsigned long long)score.leaves,
            (unsigned long long)score.active_sites, (unsigned long long)score.source_score,
            (unsigned long long)score.source_ua_score, (unsigned long long)score.score, (unsigned long long)score.ua_score,
            (unsigned long long)score.mutations, (unsigned long long)score.alleles, (unsigned long long)score.tiles,
            (unsigned long long)score.dp_passes, (unsigned long long)score.node_site_cells,
            (unsigned long long)score.edge_site_cells, (unsigned long long)score.leaf_lookups,
            (unsigned long long)score.workspace_bytes, (unsigned long long)score.payload_copied_bytes,
            (unsigned long long)score.total_ns, (unsigned long long)validation.score,
            (unsigned long long)validation.ua_score, (unsigned long long)validation.node_site_cells,
            (unsigned long long)validation.edge_site_cells, (unsigned long long)validation.total_ns,
            (unsigned long long)budget.limit_bytes, (unsigned long long)budget.current_bytes,
            (unsigned long long)budget.peak_bytes, (unsigned long long)budget.scratch_peak_bytes,
            (unsigned long long)budget.allocations, (unsigned long long)budget.tracked_copy_bytes);
        }
      }
    } else if (kind == command_kind::merge) {
      object_handle sources[4]{}; resident_merge_report report{};
      const auto count = size_t(expected.names - 1);
      for (size_t i = 0; i < count; ++i)
        if (!workspace.lookup(names[i + 1], sources[i], err)) return failed();
      if (!workspace.merge_graphs(names[0], sources, count, handle, report, err)) return failed();
      ++impl_->committed; // One fully owned result is published before response output.
      if (output) {
        const auto& merge = report.merge; const auto& merger = report.merger; const auto& budget = report.output;
        written = fprintf(output,
          "merged %s handle=%u:%llu count=%llu added=%llu published=%llu output_nodes=%llu output_edges=%llu output_mutations=%llu output_alleles=%llu reserved_bytes=%llu workers_requested=%u workers_used=%u snapshot_attempted=%u snapshot_complete=%u validated=%u cancelled=%u graphs_added=%llu source_nodes=%llu source_edges=%llu duplicate_nodes=%llu duplicate_edges=%llu add_calls=%llu add_successes=%llu add_failures=%llu projection_edges=%llu projection_mutations=%llu projection_alleles=%llu projection_shared_updates=%llu alternative_scanned_edges=%llu alternative_checks=%llu snapshot_clade_assignments=%llu validated_nodes=%llu validated_edges=%llu initialize_ns=%llu add_attempt_ns=%llu snapshot_ns=%llu validation_ns=%llu total_ns=%llu merger_limit_bytes=%llu merger_current_bytes=%llu merger_peak_bytes=%llu merger_scratch_peak_bytes=%llu merger_allocations=%llu merger_tracked_copy_bytes=%llu output_limit_bytes=%llu output_current_bytes=%llu output_peak_bytes=%llu output_scratch_peak_bytes=%llu output_allocations=%llu output_tracked_copy_bytes=%llu\n",
          names[0], handle.slot, (unsigned long long)handle.generation, (unsigned long long)report.count,
          (unsigned long long)report.added, (unsigned long long)report.published,
          (unsigned long long)report.output_nodes, (unsigned long long)report.output_edges,
          (unsigned long long)report.output_mutations, (unsigned long long)report.output_alleles, (unsigned long long)report.reserved_bytes,
          report.workers_requested, report.workers_used, unsigned(report.snapshot_attempted), unsigned(report.snapshot_complete),
          unsigned(report.validated), unsigned(report.cancelled), (unsigned long long)merge.graphs_added,
          (unsigned long long)merge.source_nodes, (unsigned long long)merge.source_edges,
          (unsigned long long)merge.duplicate_nodes, (unsigned long long)merge.duplicate_edges,
          (unsigned long long)merge.add_calls, (unsigned long long)merge.add_successes, (unsigned long long)merge.add_failures,
          (unsigned long long)merge.add_projection_work.edges, (unsigned long long)merge.add_projection_work.mutation_records,
          (unsigned long long)merge.add_projection_work.allele_values, (unsigned long long)merge.add_projection_work.shared_updates,
          (unsigned long long)merge.add_alternative_scanned_edges, (unsigned long long)merge.add_alternative_checks,
          (unsigned long long)merge.snapshot_clade_assignments, (unsigned long long)report.validation.nodes_checked,
          (unsigned long long)report.validation.edges_checked, (unsigned long long)report.initialize_ns,
          (unsigned long long)merge.add_attempt_ns, (unsigned long long)merge.snapshot_ns, (unsigned long long)report.validation_ns,
          (unsigned long long)report.total_ns, (unsigned long long)merger.limit_bytes, (unsigned long long)merger.current_bytes,
          (unsigned long long)merger.peak_bytes, (unsigned long long)merger.scratch_peak_bytes,
          (unsigned long long)merger.allocations, (unsigned long long)merger.tracked_copy_bytes,
          (unsigned long long)budget.limit_bytes, (unsigned long long)budget.current_bytes,
          (unsigned long long)budget.peak_bytes, (unsigned long long)budget.scratch_peak_bytes,
          (unsigned long long)budget.allocations, (unsigned long long)budget.tracked_copy_bytes);
        for (size_t i = 0; written >= 0 && i < count; ++i) {
          const auto& input = report.inputs[i];
          written = fprintf(output,
            "merge_input %s index=%u source=%u:%llu attempted=%u added=%u problem=%u problem_offset=%llu add_ns=%llu\n",
            names[0], unsigned(i), input.source.slot, (unsigned long long)input.source.generation,
            unsigned(input.attempted), unsigned(input.added), unsigned(input.problem),
            (unsigned long long)input.problem_offset, (unsigned long long)input.add_ns);
        }
      }
    } else if (kind == command_kind::begin) {
      if (!workspace.lookup(names[1], source_handle, err) ||
          !workspace.begin_run(names[0], source_handle, numbers, 4, numbers[4], numbers[5], numbers[6], run, err)) return failed();
      ++impl_->committed;
      if (output) written = fprintf(output, "begun %s source=%s generation=%llu waves=%llu trials_per_anchor_wave=%llu seed=%llu reserved_bytes=%llu\n",
        names[0], names[1], (unsigned long long)run.generation, (unsigned long long)numbers[4], (unsigned long long)numbers[5],
        (unsigned long long)numbers[6], (unsigned long long)workspace.reserved_bytes());
    } else if (kind == command_kind::advance) {
      if (!workspace.lookup_run(names[0], run, err) || !workspace.advance(run, err)) return failed();
      ++impl_->committed;
      if (output) written = fprintf(output, "advanced %s generation=%llu\n", names[0], (unsigned long long)run.generation);
    } else if (kind == command_kind::inspect) {
      if (!workspace.lookup_run(names[0], run, err) || !workspace.inspect(run, run_stats, err)) return failed();
      ++impl_->committed;
      if (output) written = fprintf(output,
        "inspect %s generation=%llu source_generation=%llu phase=%s planned_waves=%llu attempted_waves=%llu completed_waves=%llu planned_trials=%llu completed_trials=%llu queries=%llu accepted=%llu ties=%llu worse=%llu exhausted=%llu planned_publications=%llu requested_publications=%llu committed_publications=%llu last_wave_committed=%llu failed_jobs=%llu cancelled_jobs=%llu problem=%u problem_offset=%llu owned_bytes=%llu owned_peak_upper_bound_bytes=%llu reserved_bytes=%llu\n",
        names[0], (unsigned long long)run.generation, (unsigned long long)run_stats.generation, phase_name(run_stats.phase),
        (unsigned long long)run_stats.planned_waves, (unsigned long long)run_stats.attempted_waves, (unsigned long long)run_stats.completed_waves,
        (unsigned long long)run_stats.planned_trials, (unsigned long long)run_stats.completed_trials, (unsigned long long)run_stats.query_count,
        (unsigned long long)run_stats.accepted, (unsigned long long)run_stats.ties, (unsigned long long)run_stats.worse, (unsigned long long)run_stats.exhausted,
        (unsigned long long)run_stats.planned_publications, (unsigned long long)run_stats.requested_publications, (unsigned long long)run_stats.committed_publications,
        (unsigned long long)run_stats.last_wave_committed, (unsigned long long)run_stats.failed_jobs, (unsigned long long)run_stats.cancelled_jobs,
        unsigned(run_stats.problem), (unsigned long long)run_stats.problem_offset, (unsigned long long)run_stats.owned_bytes,
        (unsigned long long)run_stats.owned_peak_upper_bound_bytes, (unsigned long long)run_stats.reserved_bytes);
    } else if (kind == command_kind::finish) {
      if (!workspace.lookup_run(names[1], run, err) || !workspace.finish(names[0], run, handle, err)) return failed();
      ++impl_->committed;
      if (output) written = fprintf(output, "finished %s run=%s generation=%llu handle=%u:%llu\n", names[0], names[1],
        (unsigned long long)run.generation, handle.slot, (unsigned long long)handle.generation);
    } else if (kind == command_kind::clades) {
      clade_row rows[64]{}; clade_page page{};
      const clade_query query{numbers[0], numbers[1], numbers[2], numbers[3], numbers[4]};
      if (!workspace.lookup(names[0], source_handle, err) || !workspace.inventory(source_handle, query, rows, 64, page, err)) return failed();
      ++impl_->committed;
      if (output) {
        written = fprintf(output,
          "clades %s handle=%u:%llu cursor=%llu min_leaves=%llu max_leaves=%llu scan=%llu limit=%llu source_nodes=%llu source_edges=%llu prepared_nodes=%llu prepared_edges=%llu examined=%llu rows=%llu next_cursor=%llu done=%u reused_atlas=%u index_bytes=%llu prepare_ns=%llu scan_ns=%llu\n",
          names[0], page.source.slot, (unsigned long long)page.source.generation, (unsigned long long)query.cursor,
          (unsigned long long)query.min_leaves, (unsigned long long)query.max_leaves, (unsigned long long)query.scan_nodes,
          (unsigned long long)query.limit, (unsigned long long)page.source_nodes, (unsigned long long)page.source_edges,
          (unsigned long long)page.prepared_nodes, (unsigned long long)page.prepared_edges, (unsigned long long)page.examined,
          (unsigned long long)page.row_count, (unsigned long long)page.next_cursor, unsigned(page.done), unsigned(page.reused_atlas),
          (unsigned long long)page.index_bytes, (unsigned long long)page.prepare_ns, (unsigned long long)page.scan_ns);
        for (uint64_t i = 0; written >= 0 && i < page.row_count; ++i) {
          const auto& row = rows[i];
          written = fprintf(output,
            "clade %s node=%llu source_id=%lld parent=%llu edge=%llu preorder_begin=%llu preorder_end=%llu subtree_nodes=%llu subtree_leaves=%llu fragment_nodes=%llu\n",
            names[0], (unsigned long long)row.node, (long long)row.source_id, (unsigned long long)row.parent,
            (unsigned long long)row.edge, (unsigned long long)row.preorder_begin, (unsigned long long)row.preorder_end,
            (unsigned long long)row.subtree_nodes, (unsigned long long)row.subtree_leaves, (unsigned long long)row.fragment_nodes);
        }
      }
    } else if (kind == command_kind::retire) {
      if (!workspace.lookup_run(names[0], run, err) || !workspace.retire_run(run, err)) return failed();
      ++impl_->committed;
      if (output) written = fprintf(output, "retired %s generation=%llu retained_graphs=%llu loads=%llu workspace_owned_bytes=%llu reserved_bytes=%llu\n",
        names[0], (unsigned long long)run.generation, (unsigned long long)workspace.object_count(),
        (unsigned long long)workspace.load_count(), (unsigned long long)workspace.owned_bytes(), (unsigned long long)workspace.reserved_bytes());
    } else if (kind == command_kind::drop) {
      if (!workspace.lookup(names[0], handle, err) || !workspace.drop_graph(handle, err)) return failed();
      ++impl_->committed;
      // Only the copied handle survives deletion. Do not inspect/dereference
      // the retired graph to produce an output record.
      if (output) written = fprintf(output, "dropped %s handle=%u:%llu retained_graphs=%llu loads=%llu workspace_owned_bytes=%llu reserved_bytes=%llu\n",
        names[0], handle.slot, (unsigned long long)handle.generation, (unsigned long long)workspace.object_count(),
        (unsigned long long)workspace.load_count(), (unsigned long long)workspace.owned_bytes(), (unsigned long long)workspace.reserved_bytes());
    } else if (kind == command_kind::save) {
      memory_budget writer{uint64_t{128} << 10}; native_save_metrics metrics{};
      if (!decode_path({source.data + value.words[path_begin_word], size_t(value.words[path_end_word] - value.words[path_begin_word])}, path, err, false) ||
          !workspace.lookup(names[0], handle, err) || !workspace.save_graph(handle, path, writer, err, metrics)) {
        char cause[80]{}; snprintf(cause,sizeof(cause),"%s",err.message);
        snprintf(impl_->diagnostic,sizeof(impl_->diagnostic),"save failed: %.54s; any newly created output may be partial",cause);
        err.message=impl_->diagnostic; return failed();
      }
      ++impl_->committed;
      if (output) written = fprintf(output,
        "saved %s handle=%u:%llu nodes=%llu edges=%llu mutations=%llu alleles=%llu encoded_bytes=%llu bytes_written=%llu write_calls=%llu buffer_bytes=%llu scratch_charge_bytes=%llu allocations=%llu tracked_copy_bytes=%llu total_ns=%llu\n",
        names[0], handle.slot, (unsigned long long)handle.generation, (unsigned long long)metrics.nodes,
        (unsigned long long)metrics.edges, (unsigned long long)metrics.mutations, (unsigned long long)metrics.alleles,
        (unsigned long long)metrics.encoded_bytes, (unsigned long long)metrics.bytes_written, (unsigned long long)metrics.write_calls,
        (unsigned long long)metrics.buffer_bytes, (unsigned long long)metrics.scratch_charge_bytes, (unsigned long long)metrics.allocations,
        (unsigned long long)metrics.tracked_copy_bytes, (unsigned long long)metrics.total_ns);
    } else if (kind == command_kind::objects) {
      workspace_snapshot snapshot{};
      if (!workspace.list_objects(snapshot, err)) return failed();
      ++impl_->committed;
      if (output) {
        written = fprintf(output,
          "objects graphs=%llu has_run=%u main_owned_bytes=%llu main_reserved_bytes=%llu private_owned_bytes=%llu private_reserved_bytes=%llu run_owned_bytes=%llu run_reserved_bytes=%llu owned_bytes=%llu reserved_bytes=%llu aggregate_limit_bytes=%llu loads=%llu inspections=%llu\n",
          (unsigned long long)snapshot.graph_count, unsigned(snapshot.has_run), (unsigned long long)snapshot.main_owned_bytes,
          (unsigned long long)snapshot.main_reserved_bytes, (unsigned long long)snapshot.private_owned_bytes,
          (unsigned long long)snapshot.private_reserved_bytes, (unsigned long long)snapshot.run_owned_bytes,
          (unsigned long long)snapshot.run_reserved_bytes, (unsigned long long)snapshot.owned_bytes,
          (unsigned long long)snapshot.reserved_bytes, (unsigned long long)snapshot.aggregate_limit_bytes,
          (unsigned long long)snapshot.load_count, (unsigned long long)snapshot.inspection_count);
        for (uint64_t i = 0; written >= 0 && i < snapshot.graph_count; ++i) {
          const auto& row = snapshot.graphs[i];
          if (row.private_budget) written = fprintf(output,
            "object %s handle=%u:%llu kind=%s nodes=%llu edges=%llu mutations=%llu load=%llu budget=private private_owned_bytes=%llu private_reserved_bytes=%llu\n",
            row.name, row.handle.slot, (unsigned long long)row.handle.generation, kind_name(row.kind),
            (unsigned long long)row.nodes, (unsigned long long)row.edges, (unsigned long long)row.mutations,
            (unsigned long long)row.load_number, (unsigned long long)row.private_owned_bytes, (unsigned long long)row.private_reserved_bytes);
          else written = fprintf(output,
            "object %s handle=%u:%llu kind=%s nodes=%llu edges=%llu mutations=%llu load=%llu budget=main\n",
            row.name, row.handle.slot, (unsigned long long)row.handle.generation, kind_name(row.kind),
            (unsigned long long)row.nodes, (unsigned long long)row.edges, (unsigned long long)row.mutations, (unsigned long long)row.load_number);
        }
        if (written >= 0 && snapshot.has_run) {
          const auto& row = snapshot.run;
          written = fprintf(output, "run %s generation=%llu phase=%s source=%u:%llu\n", row.name,
            (unsigned long long)row.handle.generation, phase_name(row.phase), row.source.slot, (unsigned long long)row.source.generation);
        }
      }
    } else if (kind == command_kind::help) {
      ++impl_->committed;
      if (output) written = fprintf(output,
        "load(NAME, \"PATH\"); save(NAME, \"PATH\"); stats(NAME); sample(TREE, DAG, SEED, ID);\n"
        "sample_batch(PREFIX, DAG, SEED, START, COUNT);\n"
        "fitch(PREFIX, TREE0[, TREE1[, TREE2[, TREE3]]]);\n"
        "merge(OUT, INPUT0[, INPUT1[, INPUT2[, INPUT3]]]);\n"
        "begin(RUN, TREE, R0, R1, R2, R3, WAVES, TRIALS, SEED); advance(RUN); inspect(RUN); finish(RESULT, RUN); help; quit;\n"
        "clades(TREE, CURSOR, MIN_LEAVES, MAX_LEAVES, SCAN, LIMIT); retire(RUN); drop(NAME); objects;\n"
        "Names are identifiers; integers are unsigned decimal. WAVES=1..4, TRIALS=1..8.\n"
        "Clades use sampled-runtime cursors, MIN_LEAVES>=2, MAX_LEAVES>=MIN_LEAVES, SCAN>0, LIMIT=1..64.\n"
        "Sampling publishes owned trees. Search uses four sampled-runtime roots, one active run, all-wave publication.\n"
        "Sample batches publish PREFIX_0.._3 together from one prepared source; COUNT=1..4, PREFIX<=61.\n"
        "Logical IDs START..START+COUNT-1 are checked; each verified tree owns a private output budget.\n"
        "Fitch publishes PREFIX_0.._3 together from 1..4 sampled/Fitch trees; PREFIX is at most 61 bytes.\n"
        "Each verified output owns a private output budget; independent jobs use workers, not one tree's DP.\n"
        "Merge ingests 1..4 ordered compatible reference-UA graphs serially into one new owned merged_result.\n"
        "Repeated inputs add current-projection multiplicity, not archival ancestry. Failed merge publishes nothing.\n"
        "Finish finalizes a successful prefix; retirement discards private work without creating a result. Occupied names are rejected.\n"
        "Drop releases one graph/name without cascading; a retained run's source is protected until retire.\n"
        "Objects lists copied graph/run metadata and workspace accounting once without advancing or inspecting.\n"
        "Save exclusively creates a new projected native PB with a dedicated 128 KiB writer limit; failures may leave a new partial file.\n");
    } else { ++impl_->committed; impl_->quit = true; }
    // Flush at the effect boundary: a buffered write error must report the
    // already committed command, not silently surface after later effects.
    if (output && (written < 0 || fflush(output))) {
      fail(err, errc::io, 0, "command output failed after committed operation"); return failed();
    }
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
