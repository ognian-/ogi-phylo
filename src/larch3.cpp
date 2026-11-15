#include <ogi_phylo/larch3.hpp>
#include <ogi_phylo/larch3_rs_refinement.hpp>
#include <ogi_phylo/save_native.hpp>
#include <ogi_phylo/radius_spr.hpp>
#include <ogi_phylo/radius_spr_descent.hpp>
#include <ogi_phylo/radius_spr_collect.hpp>
#include <ogi_phylo/radius_spr_walk.hpp>
#include <ckit/core.hpp>
#include <ckit/artifact.hpp>
#include <ogi/parse_decimal_u64.hpp>
#include "larch3_grammar.hpp"
#include "rs_conditional_chart_internal.hpp"
#include "larch3_walk_response.hpp"
#include "larch3_checkpoint_response.hpp"
#include "larch3_fanout_response.hpp"
#include "larch3_checkpoint_fanout_response.hpp"
#include "larch3_weighted_response.hpp"
#include "larch3_collect_all_response.hpp"
#include "larch3_collect_rounds_response.hpp"
#include "larch3_trim_response.hpp"
#include "larch3_automatic_response.hpp"
#include "larch3_subdags_prepared_response.hpp"
#include "larch3_resume_response.hpp"

namespace ogi_phylo::larch3 {
namespace {
const char* normalization_name(rs_normalization value) noexcept {
  switch(value){
    case rs_normalization::lexical_left_comb:return "lexical_left_comb";
    case rs_normalization::input_order_left_comb:return "input_order_left_comb";
    case rs_normalization::explicit_binary:return "explicit_binary";
  }
  return "unknown";
}
const char* resolution_name(rs_resolution value) noexcept {
  switch(value){
    case rs_resolution::native_multiway:return "native_multiway";
    case rs_resolution::canonical_left_comb:return "canonical_left_comb";
    case rs_resolution::fixed_binary:return "fixed_binary";
  }
  return "unknown";
}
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
constexpr uint64_t syntax_key = grammar_detail::syntax_key, command_key = grammar_detail::command_key;
enum class command_kind : uint64_t { empty = 0, load = 1, stats, help, quit, sample, begin, advance, inspect, finish, clades, retire, drop, objects, save, fitch, merge, sample_batch, spr, validate, extract, constant, extract_many, merge_clade, merge_clades, merge_clades_into, merge_fragment, merge_fragments, merge_fragments_final, merge_subdag, merge_subdags_final, merger_begin, merger_stage, merger_publish, merger_retire, merger_publish_prepared, merger_add, merger_stage_fragment, sample_min_many, spr_min_many, spr_min_best_many, spr_min_descent_many, spr_min_feedback, spr_min_collect, merger_collect, merger_collect_neutral, merger_walk_neutral, merge_prepared, merger_add_prepared, merger_walk_budgeted, merger_walk_checkpoints, merger_walk_fanout, merger_walk_checkpoints_fanout, merger_walk_weighted, merger_collect_all, merger_collect_all_rounds, merger_publish_trimmed, merger_optimize, merge_subdags_final_prepared, merger_optimize_begin, merger_optimize_step, merger_optimize_status, merger_optimize_drift_begin, merger_optimize_random, merger_optimize_random_begin };
static_assert(uint64_t(command_kind::load) == grammar_detail::load_kind);
static_assert(uint64_t(command_kind::stats) == grammar_detail::stats_kind);
static_assert(uint64_t(command_kind::drop) == grammar_detail::drop_kind);
static_assert(uint64_t(command_kind::save) == grammar_detail::save_kind);
static_assert(uint64_t(command_kind::validate) == grammar_detail::validate_kind);
static_assert(uint64_t(command_kind::fitch) == grammar_detail::fitch_kind);
static_assert(uint64_t(command_kind::merge) == grammar_detail::merge_kind);
static_assert(uint64_t(command_kind::merge_prepared) == grammar_detail::merge_prepared_kind);
static_assert(uint64_t(command_kind::merger_add_prepared) == grammar_detail::merger_add_prepared_kind);
static_assert(uint64_t(command_kind::sample) == grammar_detail::sample_kind);
static_assert(uint64_t(command_kind::sample_batch) == grammar_detail::sample_batch_kind);
static_assert(uint64_t(command_kind::extract) == grammar_detail::extract_kind);
static_assert(uint64_t(command_kind::extract_many) == grammar_detail::extract_many_kind);
static_assert(uint64_t(command_kind::spr) == grammar_detail::spr_kind);
static_assert(uint64_t(command_kind::begin) == grammar_detail::begin_kind);
static_assert(uint64_t(command_kind::clades) == grammar_detail::clades_kind);
static_assert(uint64_t(command_kind::merge_clade) == grammar_detail::merge_clade_kind);
static_assert(uint64_t(command_kind::merge_clades) == grammar_detail::merge_clades_kind);
static_assert(uint64_t(command_kind::merge_clades_into) == grammar_detail::merge_clades_into_kind);
static_assert(uint64_t(command_kind::help) == grammar_detail::help_kind);
static_assert(uint64_t(command_kind::quit) == grammar_detail::quit_kind);
static_assert(uint64_t(command_kind::advance) == grammar_detail::advance_kind);
static_assert(uint64_t(command_kind::inspect) == grammar_detail::inspect_kind);
static_assert(uint64_t(command_kind::finish) == grammar_detail::finish_kind);
static_assert(uint64_t(command_kind::retire) == grammar_detail::retire_kind);
static_assert(uint64_t(command_kind::objects) == grammar_detail::objects_kind);
static_assert(uint64_t(command_kind::constant) == grammar_detail::constant_kind);
static_assert(uint64_t(command_kind::merge_fragment) == grammar_detail::merge_fragment_kind);
static_assert(uint64_t(command_kind::merge_fragments) == grammar_detail::merge_fragments_kind);
static_assert(uint64_t(command_kind::merge_fragments_final) == grammar_detail::merge_fragments_final_kind);
static_assert(uint64_t(command_kind::merge_subdag) == grammar_detail::merge_subdag_kind);
static_assert(uint64_t(command_kind::merge_subdags_final) == grammar_detail::merge_subdags_final_kind);
static_assert(uint64_t(command_kind::merger_begin) == grammar_detail::merger_begin_kind);
static_assert(uint64_t(command_kind::merger_stage) == grammar_detail::merger_stage_kind);
static_assert(uint64_t(command_kind::merger_publish) == grammar_detail::merger_publish_kind);
static_assert(uint64_t(command_kind::merger_retire) == grammar_detail::merger_retire_kind);
static_assert(uint64_t(command_kind::merger_publish_prepared) == grammar_detail::merger_publish_prepared_kind);
static_assert(uint64_t(command_kind::merger_add) == grammar_detail::merger_add_kind);
static_assert(uint64_t(command_kind::merger_stage_fragment) == grammar_detail::merger_stage_fragment_kind);
static_assert(uint64_t(command_kind::sample_min_many) == grammar_detail::sample_min_many_kind);
static_assert(uint64_t(command_kind::spr_min_many) == grammar_detail::spr_min_many_kind);
static_assert(uint64_t(command_kind::spr_min_best_many) == grammar_detail::spr_min_best_many_kind);
static_assert(uint64_t(command_kind::spr_min_descent_many) == grammar_detail::spr_min_descent_many_kind);
static_assert(uint64_t(command_kind::spr_min_feedback) == grammar_detail::spr_min_feedback_kind);
static_assert(uint64_t(command_kind::spr_min_collect) == grammar_detail::spr_min_collect_kind);
static_assert(uint64_t(command_kind::merger_collect) == grammar_detail::merger_collect_kind);
static_assert(uint64_t(command_kind::merger_collect_neutral) == grammar_detail::merger_collect_neutral_kind);
static_assert(uint64_t(command_kind::merger_walk_neutral) == grammar_detail::merger_walk_neutral_kind);
static_assert(uint64_t(command_kind::merger_walk_budgeted) == grammar_detail::merger_walk_budgeted_kind);
static_assert(uint64_t(command_kind::merger_walk_checkpoints) == grammar_detail::merger_walk_checkpoints_kind);
static_assert(uint64_t(command_kind::merger_walk_fanout) == grammar_detail::merger_walk_fanout_kind);
static_assert(uint64_t(command_kind::merger_walk_checkpoints_fanout) == grammar_detail::merger_walk_checkpoints_fanout_kind);
static_assert(uint64_t(command_kind::merger_walk_weighted) == grammar_detail::merger_walk_weighted_kind);
static_assert(uint64_t(command_kind::merger_collect_all) == grammar_detail::merger_collect_all_kind);
static_assert(uint64_t(command_kind::merger_collect_all_rounds) == grammar_detail::merger_collect_all_rounds_kind);
static_assert(uint64_t(command_kind::merger_publish_trimmed) == grammar_detail::merger_publish_trimmed_kind);
static_assert(uint64_t(command_kind::merger_optimize) == grammar_detail::merger_optimize_kind);
static_assert(uint64_t(command_kind::merge_subdags_final_prepared) == grammar_detail::merge_subdags_final_prepared_kind);
static_assert(uint64_t(command_kind::merger_optimize_begin) == grammar_detail::merger_optimize_begin_kind);
static_assert(uint64_t(command_kind::merger_optimize_drift_begin) == grammar_detail::merger_optimize_drift_begin_kind);
static_assert(uint64_t(command_kind::merger_optimize_step) == grammar_detail::merger_optimize_step_kind);
static_assert(uint64_t(command_kind::merger_optimize_status) == grammar_detail::merger_optimize_status_kind);
static_assert(uint64_t(command_kind::merger_optimize_random) == grammar_detail::merger_optimize_random_kind);
static_assert(uint64_t(command_kind::merger_optimize_random_begin) == grammar_detail::merger_optimize_random_begin_kind);
// Facts are pointer-free and all spans are region-relative. Syntax records
// packed numeric token ranges; the separate semantic rule turns them into values.
constexpr size_t numeric_count_word = 5, numeric_word = 6, path_begin_word = 3, path_end_word = 4;
// The independently described kind53 instead owns word5 as TEMP_MILLI.
// Ordinary path commands have one name, leaving words3/4 free. The typed
// two-name path action uses words9/10/11 instead. Word14 forwards the
// nearest constant owner, or links a constant record to its prior constant.
constexpr size_t environment_word = 14;
// Constants and ordinary one-name path commands use this tagged layout. A path
// borrows its original quoted literal by full owner generation, never by pointer.
constexpr size_t path_owner_word = 7, constant_type_word = 15;
constexpr size_t save_format_word = 8;
enum class constant_type : uint64_t { number = 0, path = 1, path_name = 2 };
static_assert(uint64_t(grammar_detail::object_path::quoted) == uint64_t(constant_type::path));
static_assert(uint64_t(grammar_detail::object_path::named) == uint64_t(constant_type::path_name));
struct constant_value {
  constant_type type{};
  uint64_t number{}, begin{}, end{}, owner{};
};
struct constant_binding_record {
  ckit::span name{};
  uint64_t preceding{};
  constant_value constant{};
};
bool decode_constant_binding(const ckit::fact_value& fact,constant_binding_record& output) noexcept {
  if(command_kind(fact.words[0])!=command_kind::constant)return false;
  // Shape/role transport only. The selected consumer still checks the current
  // source span, matched value type and full-generation path origin anchors.
  const constant_binding_record staged{{fact.words[1],fact.words[2]},fact.words[environment_word],
    {constant_type(fact.words[constant_type_word]),fact.words[numeric_word],fact.words[path_begin_word],
      fact.words[path_end_word],fact.words[path_owner_word]}};
  output=staged;return true;
}
constexpr ckit::artifact_descriptor<constant_binding_record> constant_binding{
  command_key,ckit::fact_domain::semantic,decode_constant_binding};
// Own syntax + immediate semantic predecessor + the complete constant chain.
// context.read deduplicates repeated names/expressions without a binding table.
constexpr size_t maximum_constants = ckit::delta::max_reads - 2;
// Wide-name commands reuse the ordinary numeric words for up-to-five span
// pairs. Their count fits the last word; all other fact layouts stay put.
// Optimizer begins reuse ready word15 for COUNT after validating their fixed
// one-NAME syntax role; syntax and other session kinds retain1.
constexpr size_t list_name_count_word = 15;
bool name_list(command_kind kind) noexcept { return kind == command_kind::fitch || kind == command_kind::merge || kind == command_kind::validate || kind == command_kind::merge_prepared; }
bool merger_command(command_kind kind) noexcept {
  return (kind >= command_kind::merger_begin && kind <= command_kind::merger_stage_fragment) ||
    kind == command_kind::merger_collect || kind == command_kind::merger_collect_neutral ||
    kind == command_kind::merger_walk_neutral || kind == command_kind::merger_add_prepared ||
    kind == command_kind::merger_walk_budgeted || kind == command_kind::merger_walk_checkpoints ||
    kind == command_kind::merger_walk_fanout || kind == command_kind::merger_walk_checkpoints_fanout ||
    kind == command_kind::merger_walk_weighted || kind == command_kind::merger_collect_all ||
    kind == command_kind::merger_collect_all_rounds || kind == command_kind::merger_publish_trimmed;
}
bool wide_names(command_kind kind) noexcept { return name_list(kind) || kind == command_kind::spr || kind == command_kind::merge_clades || kind == command_kind::merge_clades_into || kind == command_kind::merge_fragment || kind == command_kind::merge_fragments || kind == command_kind::merge_fragments_final || kind == command_kind::merge_subdag || kind == command_kind::merge_subdags_final || kind == command_kind::merge_subdags_final_prepared || merger_command(kind); }
size_t first_number_word(command_kind kind) noexcept {
  return kind == command_kind::spr || kind == command_kind::merge_clades || kind == command_kind::merge_clades_into || kind == command_kind::merge_subdags_final || kind == command_kind::merge_subdags_final_prepared ? 11
    : kind == command_kind::merge_clade || kind == command_kind::merge_subdag || kind == command_kind::merger_stage ? 7 : numeric_word;
}
struct command_shape { const char* signature; uint8_t arguments, names, numbers; bool path; };
command_shape shape(command_kind kind) noexcept {
  switch (kind) {
    case command_kind::load: return {"expected load(NAME, \"PATH\")", 2, 1, 0, true};
    case command_kind::stats: return {"expected stats(NAME)", 1, 1, 0, false};
    case command_kind::sample: return {"expected sample(TREE, DAG, SEED, ID)", 4, 2, 2, false};
    case command_kind::sample_batch: return {"expected sample_batch(PREFIX, DAG, SEED, START, COUNT)", 5, 2, 3, false};
    case command_kind::sample_min_many: return {"expected sample_min_many(PREFIX, SOURCE, SEED, START, COUNT)", 5, 2, 3, false};
    case command_kind::spr_min_many: return {"expected spr_min_many(PREFIX, SOURCE, SAMPLE_SEED, SPR_SEED, START, COUNT, TRIALS)", 7, 2, 5, false};
    case command_kind::spr_min_best_many: return {"expected spr_min_best_many(PREFIX, SOURCE, SAMPLE_SEED, START, COUNT, RADIUS, PAIR_CAP)", 7, 2, 5, false};
    case command_kind::spr_min_descent_many: return {"expected spr_min_descent_many(PREFIX, SOURCE, SAMPLE_SEED, START, COUNT, RADIUS, PAIR_CAP, MAX_EPOCHS)", 8, 2, 6, false};
    case command_kind::spr_min_feedback: return {"expected spr_min_feedback(DEST, BASE, SAMPLE_SEED, COUNT, RADIUS, PAIR_CAP, MAX_EPOCHS, ROUNDS)", 8, 2, 6, false};
    case command_kind::spr_min_collect: return {"expected spr_min_collect(DEST, BASE, SEED, COUNT, RADIUS, PAIR_CAP, MAX_MOVES, ROUNDS)", 8, 2, 6, false};
    case command_kind::merger_collect: return {"expected merger_collect(BUILDER, SEED, START, COUNT, RADIUS, PAIR_CAP, MAX_MOVES)", 7, 1, 6, false};
    case command_kind::merger_collect_neutral: return {"expected merger_collect_neutral(BUILDER, SEED, START, COUNT, RADIUS, PAIR_CAP, MAX_MOVES)", 7, 1, 6, false};
    case command_kind::merger_collect_all: return {grammar_detail::resident_command_signature(grammar_detail::merger_collect_all_kind), 6, 1, 5, false};
    case command_kind::merger_collect_all_rounds: return {grammar_detail::resident_command_signature(grammar_detail::merger_collect_all_rounds_kind), 8, 1, 7, false};
    case command_kind::merger_walk_neutral: return {"expected merger_walk_neutral(M,SAMPLE_SEED,MOVE_SEED,START,COUNT,RADIUS,PAIR_CAP,MAX_STEPS)", 8, 1, 7, false};
    case command_kind::merger_walk_budgeted: return {grammar_detail::budgeted_command_signature(), 8, 1, 9, false};
    case command_kind::merger_walk_checkpoints: return {grammar_detail::budgeted_command_signature(grammar_detail::merger_walk_checkpoints_kind), 8, 1, 9, false};
    case command_kind::merger_walk_fanout: return {grammar_detail::budgeted_command_signature(grammar_detail::merger_walk_fanout_kind), 8, 1, 10, false};
    case command_kind::merger_walk_checkpoints_fanout: return {grammar_detail::budgeted_command_signature(grammar_detail::merger_walk_checkpoints_fanout_kind), 8, 1, 10, false};
    case command_kind::merger_walk_weighted: return {grammar_detail::budgeted_command_signature(grammar_detail::merger_walk_weighted_kind), 8, 1, 11, false};
    case command_kind::spr: return {"expected spr(PREFIX, SEED, START, TRIALS, TREE0[, TREE1[, TREE2[, TREE3]]])", 5, 2, 3, false};
    case command_kind::begin: return {"expected begin(RUN, TREE, R0, R1, R2, R3, WAVES, TRIALS, SEED)", 9, 2, 7, false};
    case command_kind::advance: return {"expected advance(RUN)", 1, 1, 0, false};
    case command_kind::inspect: return {"expected inspect(RUN)", 1, 1, 0, false};
    case command_kind::finish: return {"expected finish(RESULT, RUN)", 2, 2, 0, false};
    case command_kind::clades: return {"expected clades(TREE, CURSOR, MIN_LEAVES, MAX_LEAVES, SCAN, LIMIT)", 6, 1, 5, false};
    case command_kind::retire: return {"expected retire(RUN)", 1, 1, 0, false};
    case command_kind::drop: return {"expected drop(NAME)", 1, 1, 0, false};
    case command_kind::objects: return {"objects takes no arguments", 0, 0, 0, false};
    case command_kind::save: return {"expected save(NAME, \"PATH\") or save(NAME, \"PATH\", newick)", 2, 1, 0, true};
    case command_kind::fitch: return {"expected fitch(PREFIX, TREE0[, TREE1[, TREE2[, TREE3]]])", 2, 2, 0, false};
    case command_kind::merge: return {"expected merge(OUT, INPUT0[, INPUT1[, INPUT2[, INPUT3]]])", 2, 2, 0, false};
    case command_kind::merge_prepared: return {"expected merge_prepared(OUT, INPUT0[, INPUT1[, INPUT2[, INPUT3]]])", 2, 2, 0, false};
    case command_kind::merger_add_prepared: return {"expected merger_add_prepared(M, INPUT0[, INPUT1[, INPUT2[, INPUT3]]])", 2, 2, 0, false};
    case command_kind::validate: return {"expected validate(NAME0[, NAME1[, NAME2[, NAME3]]])", 1, 1, 0, false};
    case command_kind::extract: return {"expected extract(DEST, TREE, NODE)", 3, 2, 1, false};
    case command_kind::extract_many: return {"expected extract_many(PREFIX, TREE, NODE0[, NODE1[, NODE2[, NODE3]]])", 3, 2, 1, false};
    case command_kind::merge_clade: return {"expected merge_clade(DEST, PARENT, NODE, FRAGMENT)", 4, 3, 1, false};
    case command_kind::merge_clades: return {"expected merge_clades(DEST, PARENT, NODE0, FRAGMENT0[, NODE1, FRAGMENT1[, NODE2, FRAGMENT2]])", 4, 3, 1, false};
    case command_kind::merge_clades_into: return {"expected merge_clades_into(DEST, BASE, PARENT, NODE0, FRAGMENT0[, NODE1, FRAGMENT1])", 5, 4, 1, false};
    case command_kind::merge_subdag: return {"expected merge_subdag(DEST, BASE, DONOR, SOURCE_EDGE)", 4, 3, 1, false};
    case command_kind::merge_subdags_final: return {"expected merge_subdags_final(DEST, BASE, DONOR0, EDGE0[, DONOR1, EDGE1[, DONOR2, EDGE2]])", 4, 3, 1, false};
    case command_kind::merge_subdags_final_prepared: return {grammar_detail::prepared_subdags_command_signature(),4,3,1,false};
    case command_kind::merger_begin: return {"expected merger_begin(BUILDER, BASE)", 2, 2, 0, false};
    case command_kind::merger_stage: return {"expected merger_stage(BUILDER, DONOR, EDGE)", 3, 2, 1, false};
    case command_kind::merger_publish: return {"expected merger_publish(DEST, BUILDER)", 2, 2, 0, false};
    case command_kind::merger_retire: return {"expected merger_retire(BUILDER)", 1, 1, 0, false};
    case command_kind::merger_publish_prepared: return {"expected merger_publish_prepared(DEST, BUILDER)", 2, 2, 0, false};
    case command_kind::merger_publish_trimmed: return {grammar_detail::resident_command_signature(grammar_detail::merger_publish_trimmed_kind),3,2,1,false};
    case command_kind::merger_optimize: return {grammar_detail::optimize_command_signature(),6,1,10,false};
    case command_kind::merger_optimize_random: return {grammar_detail::optimize_random_command_signature(),6,1,9,false};
    case command_kind::merger_optimize_random_begin: return {grammar_detail::optimize_random_command_signature(uint64_t(kind)),6,1,9,false};
    case command_kind::merger_optimize_begin: return {grammar_detail::optimize_session_command_signature(uint64_t(kind)),6,1,10,false};
    case command_kind::merger_optimize_drift_begin: return {grammar_detail::optimize_session_command_signature(uint64_t(kind)),7,1,16,false};
    case command_kind::merger_optimize_step: return {grammar_detail::optimize_session_command_signature(uint64_t(kind)),2,1,1,false};
    case command_kind::merger_optimize_status: return {grammar_detail::optimize_session_command_signature(uint64_t(kind)),1,1,0,false};
    case command_kind::merger_add: return {"expected merger_add(BUILDER, SOURCE)", 2, 2, 0, false};
    case command_kind::merger_stage_fragment: return {"expected merger_stage_fragment(BUILDER, SOURCE)", 2, 2, 0, false};
    case command_kind::constant: return {"expected const NAME = EXPR", 0, 1, 1, false};
    default: return {"help and quit take no arguments", 0, 0, 0, false};
  }
}
bool text_is(ckit::text_view text, const char* expected) noexcept { return ckit::equal(text, ckit::literal(expected)); }
bool unsigned_decimal(ckit::text_view text, uint64_t& value) noexcept {
  return ogi::parse_decimal_u64(ogi::string_view{text.data, text.size}, value);
}
struct raw_token_range { size_t begin{}, end{}; };
// Native arithmetic/name/path leaves stage only a diagnostic or blocked state.
// They cannot emit/narrow a delta. Consumer orchestration forwards staged
// diagnostics; described semantic groups own publication after native leaves.
struct semantic_diagnostics {
  ckit::diagnostic problem{};
  bool blocked{}, failed{};
  void block() noexcept { blocked = true; }
  void fail(const char* message, ckit::span source = {}) noexcept {
    failed = true; problem.source = source;
    snprintf(problem.message, sizeof(problem.message), "%s", message);
  }
};
struct forward_diagnostics {
  semantic_diagnostics& source;
  ckit::delta& target;
  ~forward_diagnostics() noexcept {
    if (source.failed) target.fail(source.problem.message, source.problem.source, source.problem.origin);
    else if (source.blocked) target.block();
  }
};
size_t next_meaningful(ckit::context& context, size_t begin, size_t end) noexcept {
  while (begin < end && context.token_at(begin).kind == ckit::token_kind::newline) ++begin;
  return begin;
}
size_t meaningful_end(ckit::context& context, size_t begin, size_t end) noexcept {
  while (end > begin && context.token_at(end - 1).kind == ckit::token_kind::newline) --end;
  return end;
}
bool punctuation(ckit::context& context, size_t index, const char* spelling) noexcept {
  const auto token = context.token_at(index);
  return token.kind == ckit::token_kind::punctuation && text_is(context.text(token), spelling);
}
ckit::span range_source(ckit::context& context, raw_token_range range) noexcept {
  return {context.token_at(range.begin).source.begin, context.token_at(range.end - 1).source.end};
}
uint64_t pack_owner(ckit::region_handle owner) noexcept {
  return owner ? uint64_t(owner.slot) | (uint64_t(owner.generation) << 32) : 0;
}
ckit::region_handle unpack_owner(uint64_t packed) noexcept {
  return packed ? ckit::region_handle{uint32_t(packed), uint32_t(packed >> 32)} : ckit::region_handle{};
}
bool preceding_environment(ckit::context& context, ckit::delta& delta, uint64_t& environment) noexcept {
  ckit::region_handle previous{};
  const auto subject = context.subject().handle;
  for (size_t i = 0; i < context.owner().region_count(); ++i) {
    const auto current = context.owner().region(i).handle;
    if (current == subject) {
      environment = 0;
      if (!previous) return true;
      // A PRESENT predecessor semantic fact certifies its whole valid prefix.
      // Aggregate availability cannot distinguish producer completion here.
      const auto preceding = context.read(previous, command_key);
      if (!preceding.present) { delta.block(); return false; }
      environment = command_kind(preceding.value.words[0]) == command_kind::constant
        ? pack_owner(previous) : preceding.value.words[environment_word];
      return true;
    }
    previous = current;
  }
  delta.fail("command owner is not in source order", context.subject().source); return false;
}
bool find_constant(ckit::context& context, semantic_diagnostics& delta, uint64_t environment,
                   ckit::text_view name, bool scan_all, bool& found, constant_value& value, size_t& visited) noexcept {
  found = false; visited = 0;
  while (environment) {
    if (visited == maximum_constants) {
      delta.fail("constant environment exceeds 22 declarations", context.subject().source); return false;
    }
    const auto owner = unpack_owner(environment);
    ckit::artifact_observation<constant_binding_record> record{};
    const auto status=ckit::read_artifact(context,owner,constant_binding,record);
    if (status==ckit::artifact_read_status::absent) { delta.block(); return false; }
    if (status!=ckit::artifact_read_status::decoded) {
      delta.fail("invalid constant environment record", context.subject().source); return false;
    }
    ++visited;
    // Source bytes are inspected ONLY after the versioned semantic read.
    const auto bytes = context.owner().bytes(owner);
    const auto begin = record.value.name.begin, end = record.value.name.end;
    if (begin > end || end > bytes.size || end - begin > 63) {
      delta.fail("invalid constant name anchor", context.subject().source); return false;
    }
    if (ckit::equal(name, {bytes.data + size_t(begin), size_t(end - begin)})) {
      const auto type = record.value.constant.type;
      if (type != constant_type::number && type != constant_type::path) {
        delta.fail("invalid constant type", context.subject().source); return false;
      }
      found = true;
      value = record.value.constant;
      if (!scan_all) return true;
    }
    environment = record.value.preceding;
  }
  return true;
}
bool named_constant(ckit::context& context, semantic_diagnostics& delta, uint64_t environment,
                    ckit::text_view name, ckit::span use, constant_value& value) noexcept {
  if (name.size > 63) { delta.fail("constant name exceeds 63 bytes", use); return false; }
  bool found{}; size_t visited{};
  if (!find_constant(context, delta, environment, name, false, found, value, visited)) return false;
  if (!found) { delta.fail("unknown constant name (only earlier declarations are visible)", use); return false; }
  return true;
}
bool anchored_path(ckit::context& context, semantic_diagnostics& delta, const constant_value& value,
                   ckit::span use, ckit::text_view& text) noexcept {
  const auto owner = unpack_owner(value.owner);
  if (!owner) { delta.fail("invalid path literal owner", use); return false; }
  if (!(owner == context.subject().handle)) {
    // The flattened origin is another owner in the SAME <=22-declaration
    // chain. This read therefore fits own syntax + predecessor +22 constants,
    // even when lookup stopped at a newer alias; repeated reads deduplicate.
    ckit::artifact_observation<constant_binding_record> origin{};
    const auto status=ckit::read_artifact(context,owner,constant_binding,origin);
    if (status==ckit::artifact_read_status::absent) { delta.block(); return false; }
    if (status!=ckit::artifact_read_status::decoded ||
        origin.value.constant.type != constant_type::path ||
        origin.value.constant.owner != value.owner ||
        origin.value.constant.begin != value.begin || origin.value.constant.end != value.end) {
      delta.fail("invalid path literal anchor", use); return false;
    }
  }
  // Direct current literals already depend on their own syntax. Reading their
  // not-yet-produced semantic fact here would incorrectly block on itself.
  const auto bytes = owner == context.subject().handle ? context.bytes() : context.owner().bytes(owner);
  if (value.begin > value.end || value.end > bytes.size) {
    delta.fail("invalid path literal span", use); return false;
  }
  text = {bytes.data + size_t(value.begin), size_t(value.end - value.begin)};
  return true;
}
// The same described binary grammar serves TWO pure refinement stages. Syntax
// mode performs no literal conversion, binding reads, arithmetic or folding;
// semantic mode executes checked native leaves in the described grouping.
struct numeric_expression {
  ckit::context& context;
  semantic_diagnostics& delta;
  raw_token_range range;
  bool evaluate{};
  uint64_t environment{};
  size_t raw[32]{}, count{};
  ckit::grammar::binary_budget budget{};

  ckit::span here(size_t cursor, size_t end) const noexcept {
    return cursor < end ? context.token_at(raw[cursor]).source : range_source(context, range);
  }
  static ckit::grammar::token_view token_at(void const* opaque, size_t ordinal) noexcept {
    auto const& expression = *static_cast<numeric_expression const*>(opaque);
    const auto token = expression.context.token_at(expression.raw[ordinal]);
    return {token.kind, expression.context.text(token)};
  }
  static ckit::grammar::status leaf(void* opaque,uint16_t action,uint32_t,
      ckit::grammar::token_range head,uint64_t,uint64_t,uint64_t& value) noexcept {
    auto& expression = *static_cast<numeric_expression*>(opaque);
    if(!head.present||head.begin>=head.end||head.end>expression.count||head.end-head.begin!=1)
      return ckit::grammar::status::invalid;
    const auto token=expression.context.token_at(expression.raw[head.begin]);
    value=0;
    switch(grammar_detail::numeric_leaf_action(action)){
      case grammar_detail::numeric_leaf_action::integer:
        if(expression.evaluate&&!unsigned_decimal(expression.context.text(token),value)){
          expression.delta.fail("integer must be unsigned decimal within uint64 range",token.source);
          return ckit::grammar::status::native_error;
        }
        return ckit::grammar::status::matched;
      case grammar_detail::numeric_leaf_action::name: {
        if(!expression.evaluate)return ckit::grammar::status::matched;
        constant_value constant{};
        if(!named_constant(expression.context,expression.delta,expression.environment,
                           expression.context.text(token),token.source,constant))
          return expression.delta.blocked?ckit::grammar::status::blocked:ckit::grammar::status::native_error;
        if(constant.type!=constant_type::number){
          expression.delta.fail("numeric expression requires a uint64 constant",token.source);
          return ckit::grammar::status::native_error;
        }
        value=constant.number;return ckit::grammar::status::matched;
      }
    }
    return ckit::grammar::status::invalid;
  }
  static void diagnose(void* opaque,ckit::grammar::expression_diagnostic const& problem) noexcept {
    auto& expression=*static_cast<numeric_expression*>(opaque);
    if(expression.delta.failed||expression.delta.blocked)return;
    const char* message{};
    auto source=expression.here(problem.cursor,problem.end);
    switch(problem.problem){
      case ckit::grammar::expression_problem::operand:
        message="expected unsigned integer or parenthesized expression";break;
      case ckit::grammar::expression_problem::closing:
        message="expected ')' in numeric expression";break;
      case ckit::grammar::expression_problem::group_depth:
        message="numeric expression exceeds parenthesis depth 8";
        source=expression.here(problem.head.begin,expression.count);break;
      default:
        message=problem.outcome==ckit::grammar::status::exhausted?
          "numeric expression grammar budget exhausted":"invalid numeric expression grammar";break;
    }
    expression.delta.fail(message,source);
  }
  static ckit::grammar::status reduce(void* opaque, uint16_t action, uint32_t,
      ckit::grammar::token_range operation, uint64_t left, uint64_t right, uint64_t& value) noexcept {
    auto& expression = *static_cast<numeric_expression*>(opaque);
    if (!expression.evaluate) { value = 0; return ckit::grammar::status::matched; }
    const auto source = expression.context.token_at(expression.raw[operation.begin]).source;
    const char* failure{};
    switch (grammar_detail::arithmetic_action(action)) {
      case grammar_detail::arithmetic_action::add:
        if (!checked_add(left, right, value)) failure = "uint64 addition overflow";
        break;
      case grammar_detail::arithmetic_action::subtract:
        if (left < right) failure = "uint64 subtraction underflow";
        else value = left - right;
        break;
      case grammar_detail::arithmetic_action::multiply:
        if (!checked_mul(left, right, value)) failure = "uint64 multiplication overflow";
        break;
      default: return ckit::grammar::status::invalid;
    }
    if (!failure) return ckit::grammar::status::matched;
    expression.delta.fail(failure, source);
    return ckit::grammar::status::native_error;
  }
  bool expression(size_t& cursor, size_t end, uint64_t& value) noexcept {
    const ckit::grammar::token_stream stream{this, count, token_at};
    ckit::grammar::expression_callbacks callbacks{};
    callbacks.leaf=leaf;callbacks.reduce=reduce;callbacks.diagnose=diagnose;
    callbacks.user=this;callbacks.leaf_action_count=2;callbacks.binary_action_count=3;
    const auto result = ckit::grammar::parse_expression(grammar_detail::numeric_syntax(),
      grammar_detail::numeric_semantics(),grammar_detail::numeric_operands(),
      grammar_detail::numeric_operand_semantics(),stream,cursor,end,value,callbacks,budget,8);
    if (result == ckit::grammar::status::matched) return true;
    if (result == ckit::grammar::status::blocked) delta.block();
    if (!delta.failed && !delta.blocked) {
      const auto* message = result == ckit::grammar::status::need_input
        ? "expected unsigned integer or parenthesized expression"
        : result == ckit::grammar::status::exhausted
          ? "numeric expression grammar budget exhausted" : "invalid numeric expression grammar";
      delta.fail(message, here(cursor, end));
    }
    return false;
  }
  bool read(uint64_t& value) noexcept {
    if (range.begin >= range.end || range.end > context.token_count()) {
      delta.fail("invalid numeric expression token range", context.subject().source); return false;
    }
    for (size_t i = range.begin; i < range.end; ++i) {
      if (context.token_at(i).kind == ckit::token_kind::newline) continue;
      if (count == 32) {
        delta.fail("numeric expression exceeds 32 tokens", context.token_at(i).source); return false;
      }
      raw[count++] = i;
    }
    size_t cursor{};
    if (!expression(cursor, count, value)) return false;
    if (cursor != count) { delta.fail("unexpected token in numeric expression", here(cursor, count)); return false; }
    return true;
  }
};
// Same quoted escapes as path literals, without the unrelated path-size cap.
// The optional fallible output belongs to the frontend's existing budget.
bool decode_part_name(ckit::text_view text,buffer<uint8_t>* output,error& err) noexcept {
  if(text.size<2||text.data[0]!='"'||text.data[text.size-1]!='"')
    return fail(err,errc::malformed,0,"RS part name must be a quoted string");
  size_t count{};
  for(size_t i=1;i+1<text.size;++i){
    auto c=uint8_t(text.data[i]);
    if(c=='\\'){
      if(++i+1>=text.size)return fail(err,errc::malformed,i,"unfinished RS part name escape");
      c=uint8_t(text.data[i]);
      if(c=='n')c='\n';else if(c=='t')c='\t';
      else if(c!='\\'&&c!='"')return fail(err,errc::malformed,i,"RS part name escape must be backslash, quote, n or t");
    }
    if(!c)return fail(err,errc::malformed,i,"NUL is not allowed in RS part name literals");
    if(output&&!output->push(c,err))return false;
    ++count;
  }
  return count||fail(err,errc::malformed,0,"RS part name must not be empty");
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
// PLAN is decoded under the existing quoted-string escape vocabulary. Every
// possible escaped byte (backslash, quote, newline or tab) is outside this
// ASCII grammar, so rejection here is equivalent to decoding then validating.
bool conditional_plan_literal(ckit::text_view text,
    buffer<detail::conditional_preorder_spec>* rows,error& err) noexcept {
  if(text.size<2||text.data[0]!='"'||text.data[text.size-1]!='"')
    return fail(err,errc::malformed,0,"conditional PLAN must be a quoted string");
  const auto end=text.size-1;size_t at=1;
  for(size_t i=1;i<end;++i){const auto c=uint8_t(text.data[i]);
    if(c<32||c>=127||c=='\\')return fail(err,errc::malformed,i,"conditional PLAN requires ASCII spaces and M:/O: decimal rows");}
  const auto spaces=[&]() noexcept {while(at<end&&text.data[at]==' ')++at;};
  spaces();if(at==end)return true;
  for(;;){
    const auto role=text.data[at]=='M'?rs_conditional_port_role::mandatory:rs_conditional_port_role::optional;
    if(text.data[at]!='M'&&text.data[at]!='O')return fail(err,errc::malformed,at,"conditional PLAN row requires M or O");
    ++at;spaces();if(at==end||text.data[at]!=':')return fail(err,errc::malformed,at,"conditional PLAN row requires ':'");
    ++at;spaces();const auto first=at;uint64_t value{};
    while(at<end&&text.data[at]>='0'&&text.data[at]<='9'){
      const auto digit=uint64_t(text.data[at]-'0');
      if(value>(__UINT64_MAX__-digit)/10)return fail(err,errc::overflow,at,"conditional PLAN ordinal exceeds uint64");
      value=value*10+digit;++at;
    }
    if(at==first)return fail(err,errc::malformed,at,"conditional PLAN row requires decimal digits");
    if(rows&&!rows->push({value,role},err))return false;
    spaces();if(at==end)return true;
    if(text.data[at]!=',')return fail(err,errc::malformed,at,"conditional PLAN rows require ','");
    ++at;spaces();if(at==end)return fail(err,errc::malformed,at,"conditional PLAN has a trailing comma");
  }
}

// The authored scaffold descriptor contains source coordinates, never native
// topology keys. Semantics validates the same bounded grammar without owners;
// invocation fills typed buffers that survive only through the workspace call.
bool local_scaffold_literal(ckit::text_view text,rs_scaffold_nni_spec& spec,
    rs_scaffold_nni_limits& limits,buffer<uint64_t>* atoms,buffer<uint64_t>* required,
    buffer<rs_conditional_port_spec>* plan,error& err) noexcept {
  spec={};limits={};
  if(text.size<2||text.data[0]!='"'||text.data[text.size-1]!='"')
    return fail(err,errc::malformed,0,"scaffold SPEC must be quoted");
  size_t at=1;const auto end=text.size-1;
  for(size_t i=at;i<end;++i){const auto c=uint8_t(text.data[i]);
    if(c<32||c>=127||c=='\\')return fail(err,errc::malformed,i,"scaffold SPEC requires unescaped ASCII fields");}
  const auto spaces=[&]() noexcept {while(at<end&&text.data[at]==' ')++at;};
  const auto number=[&](uint64_t& value) noexcept {
    spaces();const auto first=at;value=0;
    while(at<end&&text.data[at]>='0'&&text.data[at]<='9'){
      const auto digit=uint64_t(text.data[at]-'0');
      if(value>(__UINT64_MAX__-digit)/10)return fail(err,errc::overflow,at,"scaffold SPEC integer exceeds uint64");
      value=value*10+digit;++at;
    }
    if(at==first)return fail(err,errc::malformed,at,"scaffold SPEC requires decimal coordinates");
    spaces();return true;
  };
  constexpr const char* keys[]{"envelope","atoms","required","plan","atomcap","neighborhoods","candidates","retain","work"};
  uint64_t seen{},plan_count{};spaces();
  while(at<end){
    const auto first=at;while(at<end&&((text.data[at]>='a'&&text.data[at]<='z')||text.data[at]=='_'))++at;
    const auto length=at-first;spaces();unsigned field=9;
    for(unsigned i=0;i<9;++i)if(strlen(keys[i])==length&&!memcmp(text.data+first,keys[i],length)){field=i;break;}
    if(field==9||seen&(uint64_t{1}<<field))return fail(err,errc::malformed,first,"unknown or repeated scaffold SPEC field");
    seen|=uint64_t{1}<<field;
    if(at==end||text.data[at++]!='=')return fail(err,errc::malformed,at,"scaffold SPEC field needs '='");
    spaces();
    if(field==1||field==2||field==3){
      const bool empty=at==end||text.data[at]==';';
      if(empty&&field!=2)return fail(err,errc::malformed,at,"scaffold atoms and PLAN must not be empty");
      while(at<end&&text.data[at]!=';'){
        rs_conditional_port_role role{};
        if(field==3){
          if(text.data[at]!='M'&&text.data[at]!='O')return fail(err,errc::malformed,at,"scaffold PLAN requires M: or O: rows");
          role=text.data[at++]=='M'?rs_conditional_port_role::mandatory:rs_conditional_port_role::optional;spaces();
          if(at==end||text.data[at++]!=':')return fail(err,errc::malformed,at,"scaffold PLAN row needs ':'");
        }
        uint64_t value{};if(!number(value))return false;
        if(field==1){if(spec.atom_count==__SIZE_MAX__)return fail(err,errc::overflow,at,"scaffold atom count exceeds size_t");
          ++spec.atom_count;
          if(atoms&&!atoms->push(value,err))return false;
        }else if(field==2){if(++spec.required_count>100000)return fail(err,errc::resource_limit,at,"scaffold required span exceeds100000");
          if(required&&!required->push(value,err))return false;
        }else{if(++plan_count>100000)return fail(err,errc::resource_limit,at,"scaffold PLAN exceeds100000 rows");
          if(plan&&!plan->push({value,role},err))return false;}
        if(at==end||text.data[at]==';')break;
        if(text.data[at++]!=',')return fail(err,errc::malformed,at,"scaffold list requires ','");
        spaces();if(at==end||text.data[at]==';')return fail(err,errc::malformed,at,"scaffold list has trailing comma");
      }
    }else{
      uint64_t value{};if(!number(value))return false;
      switch(field){
        case 0:spec.envelope=value;break;
        case 4:limits.max_atoms=value;break;
        case 5:limits.max_neighborhoods=value;break;
        case 6:limits.max_candidates=value;break;
        case 7:limits.retain=value;break;
        case 8:limits.kernel.work.max_work=value;break;
      }
    }
    spaces();if(at==end)break;
    if(text.data[at++]!=';')return fail(err,errc::malformed,at,"scaffold fields require ';'");
    spaces();if(at==end)return fail(err,errc::malformed,at,"scaffold SPEC has trailing semicolon");
  }
  if(seen!=511||spec.atom_count<2||limits.max_atoms<2||spec.atom_count>limits.max_atoms||
     !limits.max_neighborhoods||limits.max_neighborhoods>64||!limits.max_candidates||limits.max_candidates>1000000||
     !limits.retain||limits.retain>8||!limits.kernel.work.max_work||limits.kernel.work.max_work>600000000000ULL)
    return fail(err,errc::malformed,at,"scaffold SPEC needs all explicit fields within finite atom/search bounds");
  spec.atoms=atoms?atoms->data():nullptr;spec.required=required?required->data():nullptr;
  return true;
}

// Choice coordinates only. Native refinement rebinds the complete word to its
// current owner and validates the exact global key; this parser reads no keys.
bool local_refinement_literal(ckit::text_view text,rs_local_refinement_seed& output,
    buffer<rs_conditional_chart_choice>* word,error& err,bool quoted=true,
    rs_local_prepared_start* declared=nullptr) noexcept {
  if(quoted&&(text.size<2||text.data[0]!='"'||text.data[text.size-1]!='"'))
    return fail(err,errc::malformed,0,"RS refinement CHOICE must be a quoted string");
  size_t at=quoted?1:0;const auto end=quoted?text.size-1:text.size;rs_local_refinement_seed seed{};
  for(size_t i=at;i<end;++i){const auto c=uint8_t(text.data[i]);
    if(c<32||c>=127||c=='\\')return fail(err,errc::malformed,i,"RS refinement CHOICE requires ASCII decimal coordinates");}
  const auto spaces=[&]() noexcept {while(at<end&&text.data[at]==' ')++at;};
  const auto keyword=[&](const char* value,size_t length) noexcept {
    if(end-at<length||memcmp(text.data+at,value,length))return false;
    at+=length;return true;
  };
  const auto decimal=[&](uint64_t& value) noexcept {
    spaces();const auto first=at;value=0;
    while(at<end&&text.data[at]>='0'&&text.data[at]<='9'){
      const auto digit=uint64_t(text.data[at]-'0');
      if(value>(__UINT64_MAX__-digit)/10)return fail(err,errc::overflow,at,"RS refinement coordinate exceeds uint64");
      value=value*10+digit;++at;
    }
    return at!=first||fail(err,errc::malformed,at,"RS refinement coordinate requires decimal digits");
  };
  const auto colon=[&]() noexcept {
    spaces();if(at==end||text.data[at]!=':')return fail(err,errc::malformed,at,"RS refinement coordinates require ':'");
    ++at;return true;
  };
  spaces();
  if(keyword("independent",11)){
    seed.kind=rs_local_refinement_seed_kind::independent;
    if(!colon()||!decimal(seed.generator_seed))return false;
  }else if(keyword("perturbed",9)){
    seed.kind=rs_local_refinement_seed_kind::perturbed;
    if(!colon()||!decimal(seed.generator_seed)||!colon()||!decimal(seed.generator_depth)||!seed.generator_depth||seed.generator_depth>64)
      return err.code!=errc::none?false:fail(err,errc::malformed,at,"RS perturbed start depth must be1..64");
  }else if(declared&&keyword("terminal",8)){
    seed.kind=rs_local_refinement_seed_kind::prepared_terminal;*declared={};declared->kind=seed.kind;
    if(!colon()||!decimal(declared->terminal_attempt)||!colon()||!decimal(declared->terminal_index))return false;
    if(!declared->terminal_attempt||declared->terminal_index>=8)
      return fail(err,errc::malformed,at,"RS prepared terminal requires positive ATTEMPT and index0..7");
  }else if(keyword("current",7))seed.kind=rs_local_refinement_seed_kind::current;
  else if(keyword("last",4))seed.kind=rs_local_refinement_seed_kind::last;
  else if(keyword("retained",8)){
    seed.kind=rs_local_refinement_seed_kind::root_selector;
    if(!colon()||!decimal(seed.root_selector))return false;
  }else if(at<end&&text.data[at]>='0'&&text.data[at]<='9'){
    seed.kind=rs_local_refinement_seed_kind::complete_word;
    for(;;){rs_conditional_chart_choice choice{};
      if(!decimal(choice.port)||!colon()||!decimal(choice.partition)||!colon()||
         !decimal(choice.left)||!colon()||!decimal(choice.right))return false;
      if(word&&!word->push(choice,err))return false;
      ++seed.word_count;spaces();if(at==end)break;
      if(text.data[at]!=';')return fail(err,errc::malformed,at,"RS refinement choice rows require ';'");
      ++at;
    }
    seed.word=word?word->data():nullptr;
  }else return fail(err,errc::malformed,at,"RS refinement CHOICE requires current, retained:K, choice rows, last, independent:SEED or perturbed:SEED:DEPTH");
  spaces();if(at!=end)return fail(err,errc::malformed,at,"unexpected text in RS refinement CHOICE");
  if(declared&&seed.kind!=rs_local_refinement_seed_kind::prepared_terminal)
    *declared={seed.kind,seed.generator_seed,seed.generator_depth};
  output=seed;return true;
}
bool local_prepared_starts(ckit::text_view text,rs_local_prepared_start* output,size_t& count,error& err) noexcept {
  count=0;
  if(text.size<2||text.data[0]!='"'||text.data[text.size-1]!='"')
    return fail(err,errc::malformed,0,"RS prepared STARTS must be a quoted string");
  const auto end=text.size-1;size_t first=1;
  while(first<end){
    auto last=first;while(last<end&&text.data[last]!=';')++last;
    if(count==8)return fail(err,errc::resource_limit,count,"RS prepared STARTS exceeds eight declarations");
    rs_local_refinement_seed seed{};rs_local_prepared_start declared{};
    if(!local_refinement_literal({text.data+first,last-first},seed,nullptr,err,false,&declared))return false;
    if(seed.kind!=rs_local_refinement_seed_kind::current&&seed.kind!=rs_local_refinement_seed_kind::independent&&
       seed.kind!=rs_local_refinement_seed_kind::perturbed&&seed.kind!=rs_local_refinement_seed_kind::prepared_terminal)
      return fail(err,errc::malformed,first,"RS prepared STARTS requires current, independent:SEED, perturbed:SEED:DEPTH or terminal:ATTEMPT:K");
    if(output)output[count]=declared;
    ++count;if(last==end)return true;first=last+1;
  }
  return fail(err,errc::malformed,first,"RS prepared STARTS requires nonempty declarations without a trailing ';'");
}

bool decode_owned_path(const ckit::graph& graph, const ckit::fact_value& value,
                       char* destination, error& err, bool allow_dash = true) noexcept {
  const auto owner = unpack_owner(value.words[path_owner_word]);
  if (!owner || !graph.contains(owner)) return fail(err, errc::malformed, 0, "invalid path literal owner");
  const auto bytes = graph.bytes(owner);
  const auto begin = value.words[path_begin_word], end = value.words[path_end_word];
  if (begin > end || end > bytes.size) return fail(err, errc::malformed, 0, "invalid path literal span");
  return decode_path({bytes.data + size_t(begin), size_t(end - begin)}, destination, err, allow_dash);
}
bool apply_optimizer_scoring(const ckit::graph& graph,ckit::region_handle owner,uint64_t kind,
    automatic_round_options& operation,error& err,size_t position) noexcept {
  const auto policy=graph.fact(owner,grammar_detail::optimize_scoring_policy_key);
  if (!policy.present) return true;
  const auto& p=policy.value;
  const auto execution=graph.fact(owner,grammar_detail::optimize_execution_policy_key);
  const bool reference=execution.present &&
    execution.value.words[5]==uint64_t(automatic_move_policy::reference_weighted_best);
  bool valid=p.words[0]==kind && p.words[1]<=uint64_t(__INT32_MAX__) && p.words[2]<=uint64_t(__INT32_MAX__) &&
    (!p.words[2] || p.words[3]) && execution.present;
  for (size_t i=4;i<16;++i) valid=valid && !p.words[i];
  if (operation.move_policy==automatic_move_policy::all_profitable) valid=valid && p.words[1]==1 && !p.words[2];
  if (!valid) return fail(err,errc::malformed,position,"optimizer scoring policy refinement did not complete");
  operation.explicit_scoring=true; auto& scoring=operation.radii.scoring;
  scoring.parsimony_coefficient=int32_t(p.words[1]); scoring.novelty_coefficient=int32_t(p.words[2]);
  scoring.cost_policy=reference ? weighted_cost_policy::reference_nodes : weighted_cost_policy::explicit_coefficients;
  scoring.delta_ceiling=reference && p.words[2] ? 0 : -1;
  scoring.all_scored=false; scoring.query_bytes=p.words[3];
  return true;
}
bool apply_optimizer_execution(const ckit::graph& graph,ckit::region_handle owner,uint64_t kind,
    size_t count,automatic_round_options& operation,error& err,size_t position) noexcept {
  const auto policy=graph.fact(owner,grammar_detail::optimize_execution_policy_key);
  if (!policy.present) return true;
  const auto& p=policy.value;
  bool valid=p.words[0]==kind && p.words[1]>=1 && p.words[1]<=64 && p.words[2]>=1 && p.words[2]<=4;
  const bool exhaustive=p.words[5]==uint64_t(automatic_move_policy::exhaustive_weighted);
  const bool reference=p.words[5]==uint64_t(automatic_move_policy::reference_weighted_best);
  valid=valid && (!p.words[5] || (operation.move_policy==automatic_move_policy::weighted_best && operation.explicit_scoring &&
    ((exhaustive && operation.radii.scoring.novelty_coefficient>0) ||
     (reference && operation.radii.scoring.cost_policy==weighted_cost_policy::reference_nodes))));
  valid=valid && (!p.words[6] || (kind==grammar_detail::merger_optimize_begin_kind &&
    operation.move_policy!=automatic_move_policy::all_profitable && p.words[6]<=weighted_move_capacity));
  const bool routing=p.words[7]==1;
  valid=valid && (routing ? ((kind==grammar_detail::merger_optimize_begin_kind ||
    kind==grammar_detail::merger_optimize_drift_begin_kind) && p.words[9]<=1 &&
    (operation.selection.switch_after!=__UINT64_MAX__ || !p.words[8]))
    : (!p.words[7]&&!p.words[8]&&!p.words[9]));
  for (size_t i=10;i<16;++i) valid=valid && !p.words[i];
  uint64_t bytes{};
  if (p.words[2]>1) valid=valid && count>=1 && count<=4 &&
    p.words[3] && p.words[4] && checked_add(p.words[3],p.words[4],bytes) && checked_mul(bytes,p.words[2],bytes);
  if (!valid) return fail(err,errc::malformed,position,"optimizer execution policy refinement did not complete");
  if (exhaustive) operation.move_policy=automatic_move_policy::exhaustive_weighted;
  else if (reference) operation.move_policy=automatic_move_policy::reference_weighted_best;
  operation.explicit_scan_lanes=true; auto& scoring=operation.radii.scoring;
  scoring.scan_lanes=p.words[1]; scoring.evaluation_lanes=p.words[2];
  scoring.evaluation_work_bytes=p.words[3]; scoring.evaluation_output_bytes=p.words[4];
  if (p.words[6]) scoring.max_moves=p.words[6];
  if(routing){
    if(operation.selection.switch_after!=__UINT64_MAX__)operation.selection.switch_after=p.words[8];
    operation.radii.refresh_whole=bool(p.words[9]);
  }
  return true;
}
void recognize_command(ckit::context& context, ckit::delta& delta, void*) noexcept {
  semantic_diagnostics diagnostics{};
  forward_diagnostics forward{diagnostics, delta};
  const auto execution_syntax = [&](const grammar_detail::optimize_rounds_syntax& rounds) noexcept {
    if (!rounds.execution_range.present) return true;
    grammar_detail::optimize_execution_syntax execution{};
    const auto status=grammar_detail::recognize_optimize_execution(context,rounds.execution_range,rounds.inner.wrapper,execution);
    if (status!=ckit::grammar::status::matched) {
      delta.fail(status==ckit::grammar::status::native_error ? grammar_detail::optimize_execution_signature()
        : "optimizer execution grammar configuration failure",execution.problem); return false;
    }
    for (const auto& expression:execution.expressions) {
      const raw_token_range range{expression.begin,expression.end}; uint64_t unused{};
      if (!numeric_expression{context,diagnostics,range,false}.read(unused)) return false;
    }
    if (execution.scoring_range.present) {
      grammar_detail::optimize_scoring_syntax scoring{};
      const auto status=grammar_detail::recognize_optimize_scoring(context,execution.scoring_range,execution.inner.wrapper,scoring);
      if (status!=ckit::grammar::status::matched) {
        delta.fail(status==ckit::grammar::status::native_error ? grammar_detail::optimize_scoring_signature()
          : "optimizer scoring grammar configuration failure",scoring.problem); return false;
      }
      for (const auto& expression:scoring.expressions) {
        const raw_token_range range{expression.begin,expression.end}; uint64_t unused{};
        if (!numeric_expression{context,diagnostics,range,false}.read(unused)) return false;
      }
    }
    if(execution.routing_range.present){
      grammar_detail::optimize_routing_syntax routing{};
      const auto status=grammar_detail::recognize_optimize_routing(context,execution.routing_range,execution.inner.wrapper,routing);
      if(status!=ckit::grammar::status::matched){
        delta.fail(status==ckit::grammar::status::native_error ? grammar_detail::optimize_routing_signature()
          : "optimizer routing grammar configuration failure",routing.problem);return false;
      }
      for(const auto& expression:routing.expressions){
        const raw_token_range range{expression.begin,expression.end};uint64_t unused{};
        if(!numeric_expression{context,diagnostics,range,false}.read(unused))return false;
      }
    }
    return true;
  };
  // Syntax is refined per shared coarse grammarlet, never by a private
  // whole-stream parser. The semantic rule observes this fact separately.
  const auto begin = next_meaningful(context, 0, context.token_count());
  auto end = meaningful_end(context, begin, context.token_count());
  // Only the real final command separator is ignorable; nested ';' stays in
  // its argument and must fail. Preserve all raw indices, including newlines.
  if (end > begin && punctuation(context, end - 1, ";")) end = meaningful_end(context, begin, end - 1);
  if (begin == end) {
    if (!delta.emit(syntax_key, {}, ckit::fact_domain::syntax)) delta.fail("command syntax output limit");
    return;
  }
  grammar_detail::prepared_subdags_command_syntax prepared_subdags{};
  const auto prepared_status=grammar_detail::recognize_prepared_subdags_command(context,begin,end,prepared_subdags);
  if (prepared_status!=ckit::grammar::status::no_match) {
    if (prepared_status!=ckit::grammar::status::matched) {
      delta.fail(prepared_status==ckit::grammar::status::native_error
        ? grammar_detail::prepared_subdags_command_signature() : "prepared subdag syntax grammar configuration failure",prepared_subdags.problem);
      return;
    }
    ckit::fact_value syntax{}; syntax.words[0]=grammar_detail::merge_subdags_final_prepared_kind;
    // Certify EVERY original EDGE before any identifier admission or fold.
    for (size_t i=0;i<prepared_subdags.edge_count;++i) {
      const auto capture=prepared_subdags.source_edges[i];
      const raw_token_range range{capture.begin,capture.end}; uint64_t unused{};
      if (!numeric_expression{context,diagnostics,range,false}.read(unused)) return;
      if (range.begin>__UINT32_MAX__ || range.end>__UINT32_MAX__) {
        delta.fail("numeric expression token range exceeds uint32",range_source(context,range)); return;
      }
      syntax.words[grammar_detail::source_edges_word+i]=uint64_t(range.begin)|(uint64_t(range.end)<<32);
    }
    const auto origin=context.subject().source.begin;
    for (size_t i=0;i<prepared_subdags.name_count;++i) {
      const auto range=prepared_subdags.names[i];
      syntax.words[1+2*i]=context.token_at(range.begin).source.begin-origin;
      syntax.words[2+2*i]=context.token_at(range.end-1).source.end-origin;
    }
    syntax.words[list_name_count_word]=prepared_subdags.name_count;
    delta.narrow(prepared_subdags.candidates);
    if (!delta.emit(syntax_key,syntax,ckit::fact_domain::syntax)) delta.fail("command syntax output limit");
    return;
  }
  grammar_detail::optimize_random_command_syntax random_optimizer{};
  const auto random_status=grammar_detail::recognize_optimize_random_command(context,begin,end,random_optimizer);
  if (random_status!=ckit::grammar::status::no_match) {
    if (random_status!=ckit::grammar::status::matched) {
      delta.fail(random_status==ckit::grammar::status::native_error
        ? grammar_detail::optimize_random_command_signature(random_optimizer.kind) : "random optimizer syntax grammar configuration failure",
        random_optimizer.problem); return;
    }
    ckit::fact_value syntax{}; syntax.words[0]=random_optimizer.kind;
    const auto capture_number=[&](ckit::grammar::token_range capture,size_t number) noexcept {
      const raw_token_range range{capture.begin,capture.end}; uint64_t unused{};
      if (!numeric_expression{context,diagnostics,range,false}.read(unused)) return false;
      if (range.begin>__UINT32_MAX__ || range.end>__UINT32_MAX__) {
        delta.fail("numeric expression token range exceeds uint32",range_source(context,range)); return false;
      }
      syntax.words[grammar_detail::optimize_random_numeric_rule(number).word]=
        uint64_t(range.begin)|(uint64_t(range.end)<<32); return true;
    };
    for (size_t i=0;i<3;++i) if (!capture_number(random_optimizer.expressions[i],i)) return;
    grammar_detail::optimize_sampling_syntax sampling{};
    auto status=grammar_detail::recognize_optimize_sampling(context,random_optimizer.sampling_range,random_optimizer.outer.wrapper,sampling);
    if (status!=ckit::grammar::status::matched) {
      delta.fail(status==ckit::grammar::status::native_error ? grammar_detail::optimize_sampling_signature()
        : "random optimizer sampling grammar configuration failure",sampling.problem); return;
    }
    for (size_t i=0;i<2;++i) if (!capture_number(sampling.expressions[i],3+i)) return;
    grammar_detail::optimize_random_syntax policy{};
    status=grammar_detail::recognize_optimize_random(context,random_optimizer.random_range,random_optimizer.outer.wrapper,policy);
    if (status!=ckit::grammar::status::matched) {
      delta.fail(status==ckit::grammar::status::native_error ? grammar_detail::optimize_random_signature(random_optimizer.kind)
        : "random optimizer policy grammar configuration failure",policy.problem); return;
    }
    for (size_t i=0;i<4;++i) if (!capture_number(policy.expressions[i],5+i)) return;
    const auto origin=context.subject().source.begin;
    syntax.words[1]=context.token_at(random_optimizer.name.begin).source.begin-origin;
    syntax.words[2]=context.token_at(random_optimizer.name.end-1).source.end-origin;
    syntax.words[13]=uint64_t(sampling.mode); syntax.words[list_name_count_word]=1;
    delta.narrow(random_optimizer.candidates);
    if (!delta.emit(syntax_key,syntax,ckit::fact_domain::syntax)) delta.fail("command syntax output limit");
    return;
  }
  grammar_detail::optimize_session_command_syntax session{};
  const auto session_status=grammar_detail::recognize_optimize_session_command(context,begin,end,session);
  if (session_status!=ckit::grammar::status::no_match) {
    if (session_status!=ckit::grammar::status::matched) {
      delta.fail(session_status==ckit::grammar::status::native_error
        ? grammar_detail::optimize_session_command_signature(session.kind)
        : "optimizer session syntax grammar configuration failure",session.problem); return;
    }
    ckit::fact_value syntax{}; syntax.words[0]=session.kind;
    const auto capture_number=[&](ckit::grammar::token_range capture,size_t number) noexcept {
      const raw_token_range range{capture.begin,capture.end}; uint64_t unused{};
      if (!numeric_expression{context,diagnostics,range,false}.read(unused)) return false;
      if (range.begin>__UINT32_MAX__ || range.end>__UINT32_MAX__) {
        delta.fail("numeric expression token range exceeds uint32",range_source(context,range)); return false;
      }
      const auto word=session.kind==grammar_detail::merger_optimize_step_kind ? numeric_word
        : grammar_detail::optimize_session_numeric_rule(number).word;
      syntax.words[word]=uint64_t(range.begin)|(uint64_t(range.end)<<32); return true;
    };
    const bool drift_begin=session.kind==grammar_detail::merger_optimize_drift_begin_kind;
    const size_t outer=(session.kind==grammar_detail::merger_optimize_begin_kind || drift_begin) ? 3
      : session.kind==grammar_detail::merger_optimize_step_kind ? 1 : 0;
    for (size_t i=0;i<outer;++i) if (!capture_number(session.expressions[i],i)) return;
    if (session.kind==grammar_detail::merger_optimize_begin_kind || drift_begin) {
      grammar_detail::optimize_sampling_syntax sampling{};
      auto status=grammar_detail::recognize_optimize_sampling(context,session.sampling_range,session.outer.wrapper,sampling);
      if (status!=ckit::grammar::status::matched) {
        delta.fail(status==ckit::grammar::status::native_error ? grammar_detail::optimize_sampling_signature()
          : "optimizer sampling grammar configuration failure",sampling.problem); return;
      }
      for (size_t i=0;i<2;++i) if (!capture_number(sampling.expressions[i],3+i)) return;
      grammar_detail::optimize_rounds_syntax rounds{};
      status=grammar_detail::recognize_optimize_rounds(context,session.rounds_range,session.outer.wrapper,rounds,
        session.kind==grammar_detail::merger_optimize_begin_kind);
      if (status!=ckit::grammar::status::matched) {
        delta.fail(status==ckit::grammar::status::native_error ? grammar_detail::optimize_session_rounds_signature()
          : "optimizer rounds grammar configuration failure",rounds.problem); return;
      }
      for (size_t i=0;i<5;++i) if (!capture_number(rounds.expressions[i],5+i)) return;
      if (!execution_syntax(rounds)) return;
      if (rounds.ranked_k_range.present) {
        const raw_token_range range{rounds.ranked_k_range.begin,rounds.ranked_k_range.end}; uint64_t unused{};
        if (!numeric_expression{context,diagnostics,range,false}.read(unused)) return;
      }
      syntax.words[13]=uint64_t(sampling.mode) |
        (rounds.move_policy==grammar_detail::optimize_move_policy::all_profitable ? grammar_detail::optimize_move_policy_bit : 0);
      if (drift_begin) {
        grammar_detail::optimize_drift_syntax drift{};
        status=grammar_detail::recognize_optimize_drift(context,session.drift_range,session.outer.wrapper,drift);
        if (status!=ckit::grammar::status::matched) {
          delta.fail(status==ckit::grammar::status::native_error ? grammar_detail::optimize_drift_signature()
            : "optimizer drift grammar configuration failure",drift.problem); return;
        }
        for (size_t i=0;i<6;++i) {
          const auto capture=drift.expressions[i]; const raw_token_range range{capture.begin,capture.end}; uint64_t unused{};
          if (!numeric_expression{context,diagnostics,range,false}.read(unused)) return;
        }
        if (drift.fanout_range.present) {
          grammar_detail::optimize_drift_fanout_syntax fanout{};
          status=grammar_detail::recognize_optimize_drift_fanout(context,drift.fanout_range,drift.inner.wrapper,fanout);
          if (status!=ckit::grammar::status::matched) {
            delta.fail(status==ckit::grammar::status::native_error ? grammar_detail::optimize_drift_fanout_signature()
              : "optimizer drift fanout grammar configuration failure",fanout.problem); return;
          }
          for (const auto& capture:fanout.expressions) {
            const raw_token_range range{capture.begin,capture.end}; uint64_t unused{};
            if (!numeric_expression{context,diagnostics,range,false}.read(unused)) return;
          }
          if(fanout.scan_range.present){grammar_detail::optimize_drift_scan_syntax scan{};
            status=grammar_detail::recognize_optimize_drift_scan(context,fanout.scan_range,fanout.inner.wrapper,scan);
            if(status!=ckit::grammar::status::matched){
              delta.fail(status==ckit::grammar::status::native_error?grammar_detail::optimize_drift_scan_signature()
                :"optimizer scan grammar configuration failure",scan.problem);return;}
            const raw_token_range range{scan.packet_pairs.begin,scan.packet_pairs.end};uint64_t unused{};
            if(!numeric_expression{context,diagnostics,range,false}.read(unused))return;
          }
        }
        if (session.drift_range.begin>__UINT32_MAX__ || session.drift_range.end>__UINT32_MAX__) {
          delta.fail("drift token range exceeds uint32",drift.problem); return;
        }
        // This word has no environment until semantic predecessor binding.
        syntax.words[environment_word]=uint64_t(session.drift_range.begin)|(uint64_t(session.drift_range.end)<<32);
      }
      if (session.count_range.present) {
        const raw_token_range range{session.count_range.begin,session.count_range.end}; uint64_t unused{};
        if (!numeric_expression{context,diagnostics,range,false}.read(unused)) return;
      }
    }
    const auto origin=context.subject().source.begin;
    syntax.words[1]=context.token_at(session.name.begin).source.begin-origin;
    syntax.words[2]=context.token_at(session.name.end-1).source.end-origin;
    syntax.words[list_name_count_word]=1;
    delta.narrow(session.candidates);
    if (!delta.emit(syntax_key,syntax,ckit::fact_domain::syntax)) delta.fail("command syntax output limit");
    return;
  }
  grammar_detail::optimize_command_syntax optimizer{};
  const auto optimize_status=grammar_detail::recognize_optimize_command(context,begin,end,optimizer);
  if (optimize_status!=ckit::grammar::status::no_match) {
    if (optimize_status!=ckit::grammar::status::matched) {
      delta.fail(optimize_status==ckit::grammar::status::native_error
        ? grammar_detail::optimize_command_signature() : "optimizer syntax grammar configuration failure",optimizer.problem); return;
    }
    ckit::fact_value syntax{}; syntax.words[0]=grammar_detail::merger_optimize_kind;
    const auto capture_number=[&](ckit::grammar::token_range capture,size_t number) noexcept {
      const raw_token_range range{capture.begin,capture.end}; uint64_t unused{};
      if (!numeric_expression{context,diagnostics,range,false}.read(unused)) return false;
      if (range.begin>__UINT32_MAX__ || range.end>__UINT32_MAX__) {
        delta.fail("numeric expression token range exceeds uint32",range_source(context,range)); return false;
      }
      syntax.words[grammar_detail::optimize_numeric_rule(number).word]=uint64_t(range.begin)|(uint64_t(range.end)<<32);
      return true;
    };
    for (size_t i=0;i<3;++i) if (!capture_number(optimizer.expressions[i],i)) return;
    grammar_detail::optimize_sampling_syntax sampling{};
    auto status=grammar_detail::recognize_optimize_sampling(context,optimizer.sampling_range,optimizer.outer.wrapper,sampling);
    if (status!=ckit::grammar::status::matched) {
      delta.fail(status==ckit::grammar::status::native_error ? grammar_detail::optimize_sampling_signature()
        : "optimizer sampling grammar configuration failure",sampling.problem); return;
    }
    for (size_t i=0;i<2;++i) if (!capture_number(sampling.expressions[i],3+i)) return;
    grammar_detail::optimize_rounds_syntax rounds{};
    status=grammar_detail::recognize_optimize_rounds(context,optimizer.rounds_range,optimizer.outer.wrapper,rounds);
    if (status!=ckit::grammar::status::matched) {
      delta.fail(status==ckit::grammar::status::native_error ? grammar_detail::optimize_rounds_signature()
        : "optimizer rounds grammar configuration failure",rounds.problem); return;
    }
    for (size_t i=0;i<5;++i) if (!capture_number(rounds.expressions[i],5+i)) return;
    if (!execution_syntax(rounds)) return;
    const auto origin=context.subject().source.begin;
    syntax.words[1]=context.token_at(optimizer.name.begin).source.begin-origin;
    syntax.words[2]=context.token_at(optimizer.name.end-1).source.end-origin;
    syntax.words[13]=uint64_t(sampling.mode) |
      (rounds.move_policy==grammar_detail::optimize_move_policy::all_profitable ? grammar_detail::optimize_move_policy_bit : 0);
    syntax.words[list_name_count_word]=1;
    delta.narrow(optimizer.candidates);
    if (!delta.emit(syntax_key,syntax,ckit::fact_domain::syntax)) delta.fail("command syntax output limit");
    return;
  }
  grammar_detail::budgeted_command_syntax budgeted{};
  const auto budgeted_status = grammar_detail::recognize_budgeted_command(context,begin,end,budgeted);
  if (budgeted_status != ckit::grammar::status::no_match) {
    if (budgeted_status != ckit::grammar::status::matched) {
      delta.fail(budgeted_status == ckit::grammar::status::native_error
        ? grammar_detail::budgeted_command_signature(budgeted.kind)
        : "budgeted command syntax grammar configuration failure",budgeted.problem); return;
    }
    ckit::fact_value syntax{}; syntax.words[0] = budgeted.kind;
    const auto name = context.token_at(budgeted.name.begin);
    syntax.words[1] = name.source.begin-context.subject().source.begin;
    syntax.words[2] = name.source.end-context.subject().source.begin;
    const auto capture_number = [&](ckit::grammar::token_range capture, size_t number) noexcept {
      const raw_token_range range{capture.begin,capture.end}; uint64_t unused{};
      if (!numeric_expression{context,diagnostics,range,false}.read(unused)) return false;
      if (range.begin > __UINT32_MAX__ || range.end > __UINT32_MAX__) {
        delta.fail("numeric expression token range exceeds uint32",range_source(context,range)); return false;
      }
      syntax.words[grammar_detail::budgeted_numeric_rule(budgeted.kind,number).word] =
        uint64_t(range.begin) | (uint64_t(range.end)<<32);
      return true;
    };
    // A later malformed nested literal must not mask earlier numeric syntax.
    for (size_t i = 0; i < 6; ++i)
      if (!capture_number(budgeted.expressions[i],i)) return;
    if (budgeted.kind == grammar_detail::merger_walk_weighted_kind) {
      grammar_detail::anneal_literal_syntax literal{};
      const auto literal_status = grammar_detail::recognize_anneal_literal(context,
        budgeted.budget_range,budgeted.outer.wrapper,literal);
      if (literal_status != ckit::grammar::status::matched) {
        delta.fail(literal_status == ckit::grammar::status::native_error
          ? grammar_detail::anneal_literal_signature()
          : "anneal literal syntax grammar configuration failure",literal.problem); return;
      }
      for (size_t i = 0; i < 5; ++i)
        if (!capture_number(literal.expressions[i],6+i)) return;
      // This fixed eleven-role kind uses word5 for TEMP_MILLI, not a count.
    } else if (budgeted.kind == grammar_detail::merger_walk_fanout_kind ||
        budgeted.kind == grammar_detail::merger_walk_checkpoints_fanout_kind) {
      grammar_detail::fanout_literal_syntax literal{};
      const auto literal_status = grammar_detail::recognize_search_literal(context,
        budgeted.budget_range,budgeted.outer.wrapper,literal);
      if (literal_status != ckit::grammar::status::matched) {
        delta.fail(literal_status == ckit::grammar::status::native_error
          ? grammar_detail::search_literal_signature()
          : "search literal syntax grammar configuration failure",literal.problem); return;
      }
      for (size_t i = 0; i < 4; ++i)
        if (!capture_number(literal.expressions[i],6+i)) return;
      syntax.words[numeric_count_word] = 10;
    } else {
      grammar_detail::budget_literal_syntax literal{};
      const auto literal_status = grammar_detail::recognize_budget_literal(context,
        budgeted.budget_range,budgeted.outer.wrapper,literal);
      if (literal_status != ckit::grammar::status::matched) {
        delta.fail(literal_status == ckit::grammar::status::native_error
          ? grammar_detail::budget_literal_signature()
          : "budget literal syntax grammar configuration failure",literal.problem); return;
      }
      for (size_t i = 0; i < 3; ++i)
        if (!capture_number(literal.expressions[i],6+i)) return;
      syntax.words[numeric_count_word] = 9;
    }
    syntax.words[list_name_count_word] = 1;
    delta.narrow(budgeted.candidates);
    if (!delta.emit(syntax_key,syntax,ckit::fact_domain::syntax)) delta.fail("command syntax output limit");
    return;
  }
  grammar_detail::remaining_command_syntax remaining{};
  const auto remaining_status = grammar_detail::recognize_remaining_command(context,begin,end,remaining);
  if (remaining_status != ckit::grammar::status::no_match) {
    const auto signature = grammar_detail::remaining_command_signature(remaining.kind);
    if (remaining_status != ckit::grammar::status::matched) {
      delta.fail(remaining_status == ckit::grammar::status::native_error ? signature
        : "remaining command syntax grammar configuration failure",remaining.problem); return;
    }
    ckit::fact_value syntax{}; syntax.words[0] = remaining.kind;
    size_t number{};
    // Grammar-authored ORIGINAL role order controls syntax first faults. A
    // staged later NAME error cannot suppress an earlier malformed expression.
    for (size_t argument = 0; argument < remaining.arguments.count; ++argument) {
      if (argument == remaining.first_bad_name) { delta.fail(signature,remaining.problem); return; }
      if (remaining.roles[argument] != grammar_detail::command_role::number) continue;
      const auto capture = remaining.expressions[number];
      const raw_token_range range{capture.begin,capture.end};
      uint64_t unused{};
      if (!numeric_expression{context,diagnostics,range,false}.read(unused)) return;
      if (range.begin > __UINT32_MAX__ || range.end > __UINT32_MAX__) {
        delta.fail("numeric expression token range exceeds uint32",range_source(context,range)); return;
      }
      syntax.words[remaining.number_word+number++] = uint64_t(range.begin) | (uint64_t(range.end)<<32);
    }
    const auto origin = context.subject().source.begin;
    for (size_t i = 0; i < remaining.name_count; ++i) {
      const auto token = context.token_at(remaining.names[i].begin);
      syntax.words[1+2*i] = token.source.begin-origin; syntax.words[2+2*i] = token.source.end-origin;
    }
    if (remaining.count_word != ckit::grammar::no_input)
      syntax.words[remaining.count_word] = remaining.count_word == list_name_count_word ? remaining.name_count : remaining.number_count;
    delta.narrow(remaining.candidates);
    if (!delta.emit(syntax_key,syntax,ckit::fact_domain::syntax)) delta.fail("command syntax output limit");
    return;
  }
  grammar_detail::rs_sampled_search_syntax search{};
  const auto search_status=grammar_detail::recognize_rs_sampled_search_command(context,begin,end,search);
  if(search_status!=ckit::grammar::status::no_match){
    if(search_status!=ckit::grammar::status::matched){
      delta.fail(grammar_detail::expression_command_signature(grammar_detail::stats_kind,
        search.continued?grammar_detail::object_query::rs_sampled_search_continue:
          grammar_detail::object_query::rs_sampled_search),search.problem);return;
    }
    ckit::fact_value syntax{};syntax.words[0]=grammar_detail::stats_kind;
    syntax.words[grammar_detail::object_query_word]=uint64_t(search.continued?
      grammar_detail::object_query::rs_sampled_search_continue:grammar_detail::object_query::rs_sampled_search);
    const size_t number_count=search.continued?1:5;
    syntax.words[grammar_detail::sampled_search_count_word]=number_count;
    const auto origin=context.subject().source.begin;
    for(size_t i=0;i<2;++i){const auto token=context.token_at(search.names[i].begin);
      syntax.words[1+2*i]=token.source.begin-origin;syntax.words[2+2*i]=token.source.end-origin;}
    for(size_t i=0;i<number_count;++i){
      const auto capture=search.expressions[i];const raw_token_range range{capture.begin,capture.end};uint64_t unused{};
      if(!numeric_expression{context,diagnostics,range,false}.read(unused))return;
      if(capture.begin>__UINT32_MAX__||capture.end>__UINT32_MAX__){
        delta.fail("numeric expression token range exceeds uint32",range_source(context,range));return;
      }
      syntax.words[grammar_detail::sampled_search_numeric_word+i]=uint64_t(capture.begin)|(uint64_t(capture.end)<<32);
    }
    delta.narrow(search.candidates);
    if(!delta.emit(syntax_key,syntax,ckit::fact_domain::syntax))delta.fail("command syntax output limit");
    return;
  }
  grammar_detail::rs_chart_fanout_syntax fanout{};
  const auto fanout_status=grammar_detail::recognize_rs_chart_fanout_command(context,begin,end,fanout);
  if(fanout_status!=ckit::grammar::status::no_match){
    if(fanout_status!=ckit::grammar::status::matched){
      delta.fail(grammar_detail::expression_command_signature(grammar_detail::stats_kind,
        grammar_detail::object_query::rs_chart_prefix_fanout),fanout.problem);return;
    }
    ckit::fact_value syntax{};syntax.words[0]=grammar_detail::stats_kind;
    syntax.words[grammar_detail::object_query_word]=uint64_t(grammar_detail::object_query::rs_chart_prefix_fanout);
    syntax.words[grammar_detail::sampled_search_count_word]=5;
    const auto origin=context.subject().source.begin;
    for(size_t i=0;i<2;++i){const auto token=context.token_at(fanout.names[i].begin);
      syntax.words[1+2*i]=token.source.begin-origin;syntax.words[2+2*i]=token.source.end-origin;}
    for(size_t i=0;i<5;++i){
      const auto capture=fanout.expressions[i];const raw_token_range range{capture.begin,capture.end};uint64_t unused{};
      if(!numeric_expression{context,diagnostics,range,false}.read(unused))return;
      if(capture.begin>__UINT32_MAX__||capture.end>__UINT32_MAX__){
        delta.fail("numeric expression token range exceeds uint32",range_source(context,range));return;
      }
      syntax.words[grammar_detail::sampled_search_numeric_word+i]=uint64_t(capture.begin)|(uint64_t(capture.end)<<32);
    }
    delta.narrow(fanout.candidates);
    if(!delta.emit(syntax_key,syntax,ckit::fact_domain::syntax))delta.fail("command syntax output limit");
    return;
  }
  grammar_detail::conditional_chart_syntax conditional{};
  const auto conditional_status=grammar_detail::recognize_conditional_chart_command(context,begin,end,conditional);
  if(conditional_status!=ckit::grammar::status::no_match){
    if(conditional_status!=ckit::grammar::status::matched){
      delta.fail(grammar_detail::conditional_chart_command_signature(conditional.query),conditional.problem);return;
    }
    ckit::fact_value syntax{};syntax.words[0]=grammar_detail::stats_kind;
    syntax.words[grammar_detail::object_query_word]=uint64_t(conditional.query);syntax.words[numeric_count_word]=conditional.numbers;
    const auto origin=context.subject().source.begin;
    for(size_t i=0;i<conditional.names;++i){const auto token=context.token_at(conditional.name_ranges[i].begin);
      syntax.words[1+2*i]=token.source.begin-origin;syntax.words[2+2*i]=token.source.end-origin;}
    for(size_t i=0;i<conditional.numbers;++i){const auto capture=conditional.expressions[i];
      const raw_token_range range{capture.begin,capture.end};uint64_t unused{};
      if(!numeric_expression{context,diagnostics,range,false}.read(unused))return;
      if(capture.begin>__UINT32_MAX__||capture.end>__UINT32_MAX__){delta.fail("numeric expression token range exceeds uint32",range_source(context,range));return;}
      syntax.words[numeric_word+i]=uint64_t(capture.begin)|(uint64_t(capture.end)<<32);
    }
    for(size_t i=0;i<conditional.strings;++i){const auto token=context.token_at(conditional.literals[i].begin);
      const auto form=token.kind==ckit::token_kind::quoted?grammar_detail::object_path::quoted:grammar_detail::object_path::named;
      syntax.words[8]|=uint64_t(form)<<(2*i);
      syntax.words[9+2*i]=token.source.begin-origin;syntax.words[10+2*i]=token.source.end-origin;}
    delta.narrow(uint64_t{1}<<(grammar_detail::stats_kind-1));
    if(!delta.emit(syntax_key,syntax,ckit::fact_domain::syntax))delta.fail("command syntax output limit");
    return;
  }
  grammar_detail::local_domain_syntax local_domain{};
  const auto local_domain_status=grammar_detail::recognize_local_domain_command(context,begin,end,local_domain);
  if(local_domain_status!=ckit::grammar::status::no_match){
    if(local_domain_status!=ckit::grammar::status::matched){
      delta.fail(grammar_detail::local_domain_command_signature(local_domain.query),local_domain.problem);return;
    }
    const auto policy=grammar_detail::local_domain_command_policy(local_domain.query);
    ckit::fact_value syntax{};syntax.words[0]=grammar_detail::stats_kind;
    syntax.words[grammar_detail::object_query_word]=uint64_t(local_domain.query);
    syntax.words[numeric_count_word]=policy.numbers;const auto origin=context.subject().source.begin;
    for(size_t i=0;i<policy.names;++i){const auto token=context.token_at(local_domain.name_ranges[i].begin);
      if(local_domain.query==grammar_detail::object_query::rs_local_domain_large_experiment_from_fold||
         grammar_detail::local_scaffold_query(local_domain.query)){
        const auto offset=token.source.begin-origin,length=token.source.end-token.source.begin;
        if(offset>__UINT32_MAX__||length>__UINT32_MAX__){
          delta.fail("experiment object name extent exceeds uint32",token.source);return;}
        syntax.words[1+i]=uint64_t(offset)|(uint64_t(length)<<32);
      }else{syntax.words[1+2*i]=token.source.begin-origin;syntax.words[2+2*i]=token.source.end-origin;}}
    for(size_t i=0;i<policy.numbers;++i){const auto capture=local_domain.expressions[i];
      const raw_token_range range{capture.begin,capture.end};uint64_t unused{};
      if(!numeric_expression{context,diagnostics,range,false}.read(unused))return;
      if(capture.begin>__UINT32_MAX__||capture.end>__UINT32_MAX__){
        delta.fail("numeric expression token range exceeds uint32",range_source(context,range));return;}
      syntax.words[numeric_word+i]=uint64_t(capture.begin)|(uint64_t(capture.end)<<32);
    }
    if(local_domain.query==grammar_detail::object_query::rs_local_domain_fork||
        local_domain.query==grammar_detail::object_query::rs_local_domain_refine||
        grammar_detail::local_preparation_query(local_domain.query)){
      const auto token=context.token_at(local_domain.literal.begin);
      const auto offset=token.source.begin-origin,length=token.source.end-token.source.begin;
      if(token.kind!=ckit::token_kind::quoted||offset>__UINT32_MAX__||length>__UINT32_MAX__){
        delta.fail("local refinement quoted literal extent exceeds uint32",token.source);return;}
      syntax.words[3]=uint64_t(offset)|(uint64_t(length)<<32);
    }else if(grammar_detail::local_experiment_query(local_domain.query)){
      const ckit::grammar::token_range literals[]{local_domain.literal,local_domain.experiment_plan};
      for(size_t i=0;i<policy.strings;++i){const auto token=context.token_at(literals[i].begin);
        const auto offset=token.source.begin-origin,length=token.source.end-token.source.begin;
        if(token.kind!=ckit::token_kind::quoted||offset>__UINT32_MAX__||length>__UINT32_MAX__){
          delta.fail("experiment quoted literal extent exceeds uint32",token.source);return;}
        syntax.words[3+i]=uint64_t(offset)|(uint64_t(length)<<32);
      }
    }else if(policy.strings){const auto token=context.token_at(local_domain.literal.begin);
      syntax.words[8]=uint64_t(token.kind==ckit::token_kind::quoted?
        grammar_detail::object_path::quoted:grammar_detail::object_path::named);
      syntax.words[9]=token.source.begin-origin;syntax.words[10]=token.source.end-origin;}
    delta.narrow(uint64_t{1}<<(grammar_detail::stats_kind-1));
    if(!delta.emit(syntax_key,syntax,ckit::fact_domain::syntax))delta.fail("command syntax output limit");
    return;
  }
  grammar_detail::rs_locus_trajectory_whole_syntax whole_locus{};
  const auto whole_locus_status=grammar_detail::recognize_rs_locus_trajectory_whole_command(context,begin,end,whole_locus);
  if(whole_locus_status!=ckit::grammar::status::no_match){
    if(whole_locus_status!=ckit::grammar::status::matched){
      delta.fail(grammar_detail::object_command_signature(grammar_detail::stats_kind,
        grammar_detail::object_query::rs_locus_trajectory_whole),whole_locus.problem);return;
    }
    ckit::fact_value syntax{};syntax.words[0]=grammar_detail::stats_kind;
    syntax.words[grammar_detail::object_query_word]=uint64_t(grammar_detail::object_query::rs_locus_trajectory_whole);
    syntax.words[grammar_detail::sampled_search_count_word]=6;const auto origin=context.subject().source.begin;
    for(size_t i=0;i<2;++i){const auto token=context.token_at(whole_locus.names[i].begin);
      syntax.words[1+2*i]=token.source.begin-origin;syntax.words[2+2*i]=token.source.end-origin;}
    for(size_t i=0;i<6;++i){
      const auto capture=whole_locus.expressions[i];const raw_token_range range{capture.begin,capture.end};uint64_t unused{};
      if(!numeric_expression{context,diagnostics,range,false}.read(unused))return;
      if(capture.begin>__UINT32_MAX__||capture.end>__UINT32_MAX__){
        delta.fail("numeric expression token range exceeds uint32",range_source(context,range));return;
      }
      syntax.words[grammar_detail::sampled_search_numeric_word+i]=uint64_t(capture.begin)|(uint64_t(capture.end)<<32);
    }
    delta.narrow(whole_locus.candidates);
    if(!delta.emit(syntax_key,syntax,ckit::fact_domain::syntax))delta.fail("command syntax output limit");
    return;
  }
  grammar_detail::rs_chart_parallel_begin_syntax chart_parallel{};
  const auto chart_parallel_status=grammar_detail::recognize_rs_chart_parallel_begin(context,begin,end,chart_parallel);
  if(chart_parallel_status!=ckit::grammar::status::no_match){
    if(chart_parallel_status!=ckit::grammar::status::matched){
      delta.fail(grammar_detail::expression_command_signature(grammar_detail::stats_kind,
        grammar_detail::object_query::rs_chart_begin_parallel),chart_parallel.problem);return;
    }
    ckit::fact_value syntax{};syntax.words[0]=grammar_detail::stats_kind;
    syntax.words[grammar_detail::object_query_word]=uint64_t(grammar_detail::object_query::rs_chart_begin_parallel);
    syntax.words[grammar_detail::sampled_search_count_word]=5;const auto origin=context.subject().source.begin;
    for(size_t i=0;i<2;++i){const auto token=context.token_at(chart_parallel.names[i].begin);
      syntax.words[1+2*i]=token.source.begin-origin;syntax.words[2+2*i]=token.source.end-origin;}
    for(size_t i=0;i<5;++i){
      const auto capture=chart_parallel.expressions[i];const raw_token_range range{capture.begin,capture.end};uint64_t unused{};
      if(!numeric_expression{context,diagnostics,range,false}.read(unused))return;
      if(capture.begin>__UINT32_MAX__||capture.end>__UINT32_MAX__){
        delta.fail("numeric expression token range exceeds uint32",range_source(context,range));return;
      }
      syntax.words[grammar_detail::sampled_search_numeric_word+i]=uint64_t(capture.begin)|(uint64_t(capture.end)<<32);
    }
    delta.narrow(chart_parallel.candidates);
    if(!delta.emit(syntax_key,syntax,ckit::fact_domain::syntax))delta.fail("command syntax output limit");
    return;
  }
  grammar_detail::rs_part_bank_accumulate_syntax accumulation{};
  const auto accumulation_status=grammar_detail::recognize_rs_part_bank_accumulate_command(context,begin,end,accumulation);
  if(accumulation_status!=ckit::grammar::status::no_match){
    if(accumulation_status!=ckit::grammar::status::matched){
      delta.fail(grammar_detail::expression_command_signature(grammar_detail::stats_kind,
        accumulation.preserving?grammar_detail::object_query::rs_part_bank_accumulate_preserving:
          grammar_detail::object_query::rs_part_bank_accumulate),accumulation.problem);return;
    }
    ckit::fact_value syntax{};syntax.words[0]=grammar_detail::stats_kind;
    syntax.words[grammar_detail::object_query_word]=uint64_t(accumulation.preserving?
      grammar_detail::object_query::rs_part_bank_accumulate_preserving:grammar_detail::object_query::rs_part_bank_accumulate);
    syntax.words[grammar_detail::sampled_search_count_word]=5;
    const auto origin=context.subject().source.begin;const auto token=context.token_at(accumulation.name.begin);
    syntax.words[1]=token.source.begin-origin;syntax.words[2]=token.source.end-origin;
    for(size_t i=0;i<5;++i){
      const auto capture=accumulation.expressions[i];const raw_token_range range{capture.begin,capture.end};uint64_t unused{};
      if(!numeric_expression{context,diagnostics,range,false}.read(unused))return;
      if(capture.begin>__UINT32_MAX__||capture.end>__UINT32_MAX__){
        delta.fail("numeric expression token range exceeds uint32",range_source(context,range));return;
      }
      syntax.words[grammar_detail::sampled_search_numeric_word+i]=uint64_t(capture.begin)|(uint64_t(capture.end)<<32);
    }
    delta.narrow(accumulation.candidates);
    if(!delta.emit(syntax_key,syntax,ckit::fact_domain::syntax))delta.fail("command syntax output limit");
    return;
  }
  grammar_detail::expression_command_syntax expression{};
  grammar_detail::rs_locus_expression_tail local_tail{};
  ckit::grammar::token_range expression_names[5]{};
  const auto expression_status = grammar_detail::recognize_expression_command(context,begin,end,expression,expression_names,5,&local_tail);
  if (expression_status != ckit::grammar::status::no_match) {
    if (expression_status != ckit::grammar::status::matched) {
      delta.fail(expression_status == ckit::grammar::status::native_error
        ? grammar_detail::expression_command_signature(expression.kind,expression.query)
        : "expression command syntax grammar configuration failure",expression.problem);
      return;
    }
    ckit::fact_value syntax{}; syntax.words[0] = expression.kind;
    if(expression.kind==grammar_detail::stats_kind)syntax.words[grammar_detail::object_query_word]=uint64_t(expression.query);
    const auto origin = context.subject().source.begin;
    for (size_t i = 0; i < expression.name_count; ++i) {
      const auto token = context.token_at(expression_names[i].begin);
      syntax.words[1+2*i] = token.source.begin-origin;
      syntax.words[2+2*i] = token.source.end-origin;
    }
    syntax.words[expression.count_word] = expression.number_count;
    for (size_t i = 0; i < expression.number_count; ++i) {
      const auto capture = i<4?expression.expressions[i]:local_tail.fifth;
      raw_token_range range{capture.begin,capture.end};
      if((expression.query==grammar_detail::object_query::rs_part_bank_add_pair&&i==1)||
          (expression.query==grammar_detail::object_query::rs_locus_spr&&!i)){
        error err{};
        if(capture.end!=capture.begin+1||!decode_part_name(context.text(context.token_at(capture.begin)),nullptr,err)){
          delta.fail(err.message?err.message:expression.query==grammar_detail::object_query::rs_locus_spr?
            "RS local SPR requires a quoted anchor name":"RS part bank pair add requires a quoted descendant name",range_source(context,range));return;
        }
        syntax.words[expression.number_word+i]=uint64_t(capture.begin)|(uint64_t(capture.end)<<32);
        continue;
      }
      if((!i||grammar_detail::rs_part_bank_triple_query(expression.query))&&grammar_detail::rs_part_query(expression.query)&&
          expression.query!=grammar_detail::object_query::rs_part_bank_add_pair&&expression.query!=grammar_detail::object_query::rs_locus_spr){
        grammar_detail::part_anchor_syntax anchor{};
        const auto status=grammar_detail::recognize_part_anchor(context,capture,expression.arguments.wrapper,anchor);
        if((grammar_detail::rs_locus_round_query(expression.query)||grammar_detail::rs_locus_search_query(expression.query)||grammar_detail::rs_part_bank_begin_query(expression.query)||expression.query==grammar_detail::object_query::rs_part_bank_pair||expression.query==grammar_detail::object_query::rs_part_bank_pair_bnb||expression.query==grammar_detail::object_query::rs_part_bank_pair_bnb_cached||expression.query==grammar_detail::object_query::rs_part_bank_pair_bnb_cached_early||grammar_detail::rs_part_bank_triple_query(expression.query))&&status==ckit::grammar::status::no_match){
          delta.fail(grammar_detail::part_anchor_signature(),range_source(context,range));return;
        }
        if(status!=ckit::grammar::status::no_match){
          if(status!=ckit::grammar::status::matched){delta.fail(grammar_detail::part_anchor_signature(),anchor.problem);return;}
          range={anchor.leaves.begin,anchor.leaves.end};
        }
      }
      uint64_t unused{};
      if (!numeric_expression{context,diagnostics,range,false}.read(unused)) return;
      if (capture.begin > __UINT32_MAX__ || capture.end > __UINT32_MAX__) {
        delta.fail("numeric expression token range exceeds uint32",range_source(context,range)); return;
      }
      // Retain the original outer argument. Meaning rechecks the authored
      // clade wrapper and its actual parent before folding its numeric leaf.
      syntax.words[expression.number_word+i] = uint64_t(capture.begin) | (uint64_t(capture.end)<<32);
    }
    delta.narrow(expression.candidates);
    if (!delta.emit(syntax_key,syntax,ckit::fact_domain::syntax)) delta.fail("command syntax output limit");
    return;
  }
  grammar_detail::named_graph_command_syntax named{};
  const auto named_status = grammar_detail::recognize_named_graph_command(context,begin,end,named);
  if (named_status != ckit::grammar::status::no_match) {
    if (named_status != ckit::grammar::status::matched) {
      delta.fail(named_status == ckit::grammar::status::native_error
        ? grammar_detail::named_graph_command_signature(named.kind)
        : "named graph command syntax grammar configuration failure",named.problem);
      return;
    }
    ckit::fact_value syntax{};
    syntax.words[0] = named.kind;
    syntax.words[list_name_count_word] = named.name_count;
    const auto origin = context.subject().source.begin;
    for (size_t i = 0; i < named.name_count; ++i) {
      const auto token = context.token_at(named.names[i].begin);
      syntax.words[1+2*i] = token.source.begin-origin;
      syntax.words[2+2*i] = token.source.end-origin;
    }
    delta.narrow(named.candidates);
    if (!delta.emit(syntax_key,syntax,ckit::fact_domain::syntax)) delta.fail("command syntax output limit");
    return;
  }
  grammar_detail::text_import_syntax imported{};
  const auto import_status=grammar_detail::recognize_text_import_command(context,begin,end,imported);
  if(import_status!=ckit::grammar::status::no_match){
    if(import_status!=ckit::grammar::status::matched){
      delta.fail(import_status==ckit::grammar::status::native_error?grammar_detail::text_import_signature(imported.mode):
        "text import syntax grammar configuration failure",imported.problem);return;}
    ckit::fact_value syntax{};syntax.words[0]=grammar_detail::load_kind;
    syntax.words[15]=uint64_t(imported.mode);const auto origin=context.subject().source.begin;
    const auto names=imported.mode==grammar_detail::text_import_mode::vcf?2u:1u;
    const auto strings=imported.mode==grammar_detail::text_import_mode::vcf?2u:3u;
    for(unsigned i=0;i<names;++i){const auto token=context.token_at(imported.names[i].begin);
      syntax.words[1+2*i]=token.source.begin-origin;syntax.words[2+2*i]=token.source.end-origin;}
    for(unsigned i=0;i<strings;++i){const auto token=context.token_at(imported.strings[i].begin);const auto word=5+3*i;
      syntax.words[word]=token.source.begin-origin;syntax.words[word+1]=token.source.end-origin;
      syntax.words[word+2]=uint64_t(token.kind==ckit::token_kind::quoted?constant_type::path:constant_type::path_name);}
    delta.narrow(uint64_t{1}<<(grammar_detail::load_kind-1));
    if(!delta.emit(syntax_key,syntax,ckit::fact_domain::syntax))delta.fail("text import syntax output limit");
    return;
  }
  grammar_detail::object_command_syntax object{};
  auto object_status = grammar_detail::recognize_control_command(context,begin,end,object);
  const bool control = object_status != ckit::grammar::status::no_match;
  if (!control) object_status = grammar_detail::recognize_object_command(context,begin,end,object);
  if (object_status != ckit::grammar::status::no_match) {
    if (object_status != ckit::grammar::status::matched) {
      delta.fail(object_status == ckit::grammar::status::native_error
        ? control ? grammar_detail::control_command_signature(object.kind)
                  : object.operation_work.present ? object.query==grammar_detail::object_query::rs_score?
                      "expected rs_score(NAME, WORK)":object.query==grammar_detail::object_query::rs_part_bank_checkpoint?
                      "expected rs_part_bank_checkpoint(BANK, PATH, WORK)":grammar_detail::object_command_signature(object.kind,object.query)
                  : grammar_detail::object_command_signature(object.kind,object.query)
        : "object command syntax grammar configuration failure", object.problem);
      return;
    }
    ckit::fact_value syntax{};
    syntax.words[0] = object.kind;
    if(object.kind==grammar_detail::stats_kind)syntax.words[grammar_detail::object_query_word]=uint64_t(object.query);
    const auto origin = context.subject().source.begin;
    for (size_t i = 0; i < object.name_count; ++i) {
      const auto token = context.token_at(object.names[i].begin);
      syntax.words[1 + 2 * i] = token.source.begin - origin;
      syntax.words[2 + 2 * i] = token.source.end - origin;
    }
    if (object.kind == grammar_detail::validate_kind || object.query==grammar_detail::object_query::rs_union)
      syntax.words[list_name_count_word] = object.name_count;
    if (object.kind == grammar_detail::save_kind)
      syntax.words[save_format_word] = uint64_t(object.format);
    if (object.path_form != grammar_detail::object_path::none) {
      const auto token = context.token_at(object.path.begin);
      syntax.words[object.path_word] = token.source.begin - origin;
      syntax.words[object.path_word+1] = token.source.end - origin;
      syntax.words[constant_type_word] = uint64_t(object.path_form);
      if (object.path_form == grammar_detail::object_path::quoted)
        syntax.words[object.path_owner_word] = pack_owner(context.subject().handle);
    }
    if(object.operation_work.present){
      const raw_token_range range{object.operation_work.begin,object.operation_work.end};uint64_t unused{};
      if(!numeric_expression{context,diagnostics,range,false}.read(unused))return;
      if(range.begin>__UINT32_MAX__||range.end>__UINT32_MAX__){
        delta.fail("numeric expression token range exceeds uint32",range_source(context,range));return;
      }
      syntax.words[numeric_count_word]=1;
      syntax.words[numeric_word]=uint64_t(range.begin)|(uint64_t(range.end)<<32);
    }
    delta.narrow(object.candidates);
    if (!delta.emit(syntax_key, syntax, ckit::fact_domain::syntax)) delta.fail("command syntax output limit");
    return;
  }
  grammar_detail::resident_command_syntax described{};
  const auto recognized = grammar_detail::recognize_resident_command(context, begin, end, described);
  if (recognized != ckit::grammar::status::no_match) {
    if (recognized != ckit::grammar::status::matched) {
      delta.fail(recognized == ckit::grammar::status::native_error
        ? grammar_detail::resident_command_signature(described.kind,described.record_operation)
        : "resident command syntax grammar configuration failure",
        described.kind == grammar_detail::merger_collect_all_kind || described.kind == grammar_detail::merger_collect_all_rounds_kind ||
          described.kind == grammar_detail::merger_publish_trimmed_kind
          ? described.problem : context.subject().source);
      return;
    }
    ckit::fact_value syntax{};
    syntax.words[0] = described.kind;
    const auto origin = context.subject().source.begin;
    for (size_t i = 0; i < described.name_count; ++i) {
      const auto token = context.token_at(described.names[i].begin);
      syntax.words[1 + 2 * i] = token.source.begin - origin;
      syntax.words[2 + 2 * i] = token.source.end - origin;
    }
    syntax.words[list_name_count_word] = described.name_count;
    if (described.kind == grammar_detail::sample_min_many_kind || described.kind == grammar_detail::merger_publish_trimmed_kind)
      syntax.words[grammar_detail::record_objective_word] = described.record_operation;
    // These bounded literal layouts have numeric count at5; old wide-name spans
    // occupy that word and must never be overwritten by a common assignment.
    if (grammar_detail::reference_rf_operation(described.record_operation)) syntax.words[grammar_detail::rf_numeric_count_word] = described.edge_count;
    else if (command_kind(described.kind) == command_kind::sample_min_many ||
        command_kind(described.kind) == command_kind::spr_min_many ||
        command_kind(described.kind) == command_kind::spr_min_best_many ||
        command_kind(described.kind) == command_kind::spr_min_descent_many ||
        command_kind(described.kind) == command_kind::spr_min_feedback ||
        command_kind(described.kind) == command_kind::spr_min_collect ||
        command_kind(described.kind) == command_kind::merger_collect ||
        command_kind(described.kind) == command_kind::merger_collect_neutral ||
        command_kind(described.kind) == command_kind::merger_collect_all ||
        command_kind(described.kind) == command_kind::merger_collect_all_rounds ||
        command_kind(described.kind) == command_kind::merger_publish_trimmed ||
        command_kind(described.kind) == command_kind::merger_walk_neutral)
      syntax.words[numeric_count_word] = described.edge_count;
    for (size_t i = 0; i < described.edge_count; ++i) {
      const auto edge = described.source_edges[i];
      if (described.kind == grammar_detail::merger_collect_all_kind || described.kind == grammar_detail::merger_collect_all_rounds_kind ||
          described.kind == grammar_detail::merger_publish_trimmed_kind) {
        const raw_token_range range{edge.begin,edge.end}; uint64_t unused{};
        // Certify ALL numeric syntaxes before name/fold semantics. This
        // stage cannot resolve constants or perform overflowing arithmetic.
        if (!numeric_expression{context,diagnostics,range,false}.read(unused)) return;
      }
      if (edge.begin > __UINT32_MAX__ || edge.end > __UINT32_MAX__) {
        delta.fail("SOURCE_EDGE token range exceeds uint32", context.subject().source); return;
      }
      syntax.words[(grammar_detail::reference_rf_operation(described.record_operation) ? grammar_detail::rf_numeric_word : first_number_word(command_kind(described.kind))) + i] = uint64_t(edge.begin)
        | (uint64_t(edge.end) << 32);
    }
    delta.narrow(described.candidates);
    if (!delta.emit(syntax_key, syntax, ckit::fact_domain::syntax)) delta.fail("command syntax output limit");
    return;
  }
  const auto verb_token = context.token_at(begin);
  const auto verb = context.text(verb_token);
  if (text_is(verb, "const")) {
    grammar_detail::constant_syntax parsed{};
    if (!grammar_detail::recognize_constant(context, delta, begin, end, parsed)) return;
    const auto name = context.token_at(parsed.name_begin);
    const raw_token_range expression{parsed.initializer_begin, parsed.initializer_end};
    ckit::fact_value syntax{};
    syntax.words[0] = uint64_t(command_kind::constant);
    syntax.words[1] = name.source.begin - context.subject().source.begin;
    syntax.words[2] = name.source.end - context.subject().source.begin;
    syntax.words[grammar_detail::initializer_word] = uint64_t(parsed.kind);
    const auto first = context.token_at(expression.begin);
    if (parsed.kind == grammar_detail::initializer::quoted_path) {
      syntax.words[path_begin_word] = first.source.begin - context.subject().source.begin;
      syntax.words[path_end_word] = first.source.end - context.subject().source.begin;
      syntax.words[path_owner_word] = pack_owner(context.subject().handle);
      syntax.words[constant_type_word] = uint64_t(constant_type::path);
    } else {
      uint64_t unused{};
      if (parsed.kind == grammar_detail::initializer::numeric &&
          !numeric_expression{context, diagnostics, expression, false}.read(unused)) return;
      if (expression.begin > __UINT32_MAX__ || expression.end > __UINT32_MAX__) {
        delta.fail("numeric expression token range exceeds uint32", range_source(context, expression)); return;
      }
      syntax.words[numeric_count_word] = 1;
      syntax.words[numeric_word] = uint64_t(expression.begin) | (uint64_t(expression.end) << 32);
    }
    if (!delta.emit(syntax_key, syntax, ckit::fact_domain::syntax)) delta.fail("command syntax output limit");
    return;
  }
  delta.fail("unknown command (try help)",verb_token.source);
}
struct predecessor_semantic_input { ckit::region_handle predecessor{}; };
struct expression_semantic_input {
  ckit::region_handle predecessor{};
  ckit::fact_value anchor{};
  bool anchor_ready{};
};
struct optimize_semantic_input {
  ckit::region_handle predecessor{};
  ckit::fact_value execution{};
  bool execution_ready{};
  ckit::fact_value scoring{};
  bool scoring_ready{};
};
ckit::grammar::native_result prepare_object_command(ckit::context& context,
    void* opaque, uint16_t action, const ckit::fact_value* inputs, size_t count,
    ckit::fact_value& value, ckit::diagnostic& problem) noexcept {
  using native_result = ckit::grammar::native_result;
  using object_action = grammar_detail::object_action;
  semantic_diagnostics diagnostics{};
  const auto failed = [&]() noexcept {
    problem = diagnostics.problem;
    return diagnostics.blocked && !diagnostics.failed ? native_result::blocked : native_result::error;
  };
  if (!opaque || !inputs || count != 2 || action > uint16_t(object_action::two_names_output_named)) {
    diagnostics.fail("invalid object command native grammar binding", context.subject().source);
    return failed();
  }
  const auto predecessor = static_cast<predecessor_semantic_input*>(opaque)->predecessor;
  const auto environment = !predecessor ? 0
    : command_kind(inputs[1].words[0]) == command_kind::constant
      ? pack_owner(predecessor) : inputs[1].words[environment_word];
  value.words[environment_word] = environment;
  const auto mode = object_action(action);
  const bool two_path=mode==object_action::two_names_output_quoted||mode==object_action::two_names_output_named;
  if (mode == object_action::zero_names) return native_result::ready;
  const bool list = mode == object_action::name_list || mode == object_action::prefixed_name_list;
  const auto names = list ? value.words[list_name_count_word] : mode == object_action::fixed_two_names || mode==object_action::import_vcf || two_path ? 2 : 1;
  if (!names || names > 5) {
    diagnostics.fail("invalid object command name count", context.subject().source); return failed();
  }
  const auto source = context.bytes();
  for (size_t i = 0; i < size_t(names); ++i) {
    const auto begin = value.words[1 + 2 * i], end = value.words[2 + 2 * i];
    if (begin > end || end > source.size || end - begin > 63) {
      diagnostics.fail("object name exceeds 63 bytes"); return failed();
    }
    char name[64]{}; memcpy(name, source.data + size_t(begin), size_t(end - begin));
    if (!valid_name(name)) {
      diagnostics.fail("invalid object identifier", {context.subject().source.begin + size_t(begin),
        context.subject().source.begin + size_t(end)}); return failed();
    }
    if (mode == object_action::prefixed_name_list && !i && end-begin > 61) {
      diagnostics.fail("PREFIX exceeds 61 bytes", {context.subject().source.begin+size_t(begin),
        context.subject().source.begin+size_t(end)}); return failed();
    }
  }
  if(mode==object_action::import_fasta||mode==object_action::import_vcf){
    const auto strings=mode==object_action::import_fasta?3u:2u;
    for(unsigned i=0;i<strings;++i){const auto word=5+3*i;const auto begin=value.words[word],end=value.words[word+1];
      const ckit::span use{context.subject().source.begin+size_t(begin),context.subject().source.begin+size_t(end)};
      if(begin>end||end>source.size){diagnostics.fail("invalid text import string span",use);return failed();}
      constant_value path{};const auto form=constant_type(value.words[word+2]);
      if(form==constant_type::path_name){
        if(!named_constant(context,diagnostics,environment,{source.data+size_t(begin),size_t(end-begin)},use,path))return failed();
        if(path.type!=constant_type::path){diagnostics.fail("text import string requires a path constant",use);return failed();}
      }else if(form==constant_type::path)path={constant_type::path,0,begin,end,pack_owner(context.subject().handle)};
      else {diagnostics.fail("invalid text import string tag",use);return failed();}
      ckit::text_view text{};error err{};
      if(!anchored_path(context,diagnostics,path,use,text))return failed();
      if(!decode_path(text,nullptr,err)){diagnostics.fail(err.message,use);return failed();}
      value.words[word]=path.begin;value.words[word+1]=path.end;value.words[word+2]=path.owner;
    }
    return native_result::ready;
  }
  if(mode==object_action::one_name&&value.words[0]==grammar_detail::stats_kind&&
      value.words[grammar_detail::object_query_word]==uint64_t(grammar_detail::object_query::rs_score)&&
      value.words[numeric_count_word]==1){
    const auto packed=value.words[numeric_word];
    const raw_token_range range{uint32_t(packed),uint32_t(packed>>32)};uint64_t work{};
    if(!numeric_expression{context,diagnostics,range,true,environment}.read(work))return failed();
    value.words[numeric_word]=work;
  }
  if (mode == object_action::one_name || mode == object_action::fixed_two_names || list)
    return native_result::ready;
  const auto begin_word=two_path?9u:unsigned(path_begin_word),owner_word=two_path?11u:unsigned(path_owner_word);
  const auto begin = value.words[begin_word], end = value.words[begin_word+1];
  const ckit::span use{context.subject().source.begin + size_t(begin),
                       context.subject().source.begin + size_t(end)};
  if (begin > end || end > source.size) {
    diagnostics.fail("invalid path span", use); return failed();
  }
  constant_value path{};
  if (mode == object_action::input_named || mode == object_action::output_named || mode==object_action::two_names_output_named) {
    if (!named_constant(context, diagnostics, environment,
          {source.data + size_t(begin), size_t(end - begin)}, use, path)) return failed();
    if (path.type != constant_type::path) {
      diagnostics.fail("path argument requires a path constant", use); return failed();
    }
  } else path = {constant_type::path,0,begin,end,value.words[owner_word]};
  ckit::text_view text{}; error err{};
  if (!anchored_path(context, diagnostics, path, use, text)) return failed();
  const bool allow_dash = mode == object_action::input_quoted || mode == object_action::input_named;
  if (!decode_path(text, nullptr, err, allow_dash)) {
    diagnostics.fail(err.message, use); return failed();
  }
  value.words[begin_word] = path.begin;
  value.words[begin_word+1] = path.end;
  value.words[owner_word] = path.owner;
  value.words[constant_type_word] = uint64_t(constant_type::path);
  if(value.words[0]==grammar_detail::stats_kind&&
      (value.words[grammar_detail::object_query_word]==uint64_t(grammar_detail::object_query::rs_part_bank_checkpoint)||
       value.words[grammar_detail::object_query_word]==uint64_t(grammar_detail::object_query::rs_locus_search_checkpoint)||
       value.words[grammar_detail::object_query_word]==uint64_t(grammar_detail::object_query::rs_locus_search_restore))&&value.words[numeric_count_word]==1){
    const auto packed=value.words[numeric_word];
    const raw_token_range range{uint32_t(packed),uint32_t(packed>>32)};uint64_t work{};
    if(!numeric_expression{context,diagnostics,range,true,environment}.read(work))return failed();
    value.words[numeric_word]=work;
  }else value.words[numeric_count_word] = value.words[numeric_word] = 0;
  return native_result::ready;
}
void resolve_object_command(ckit::context& context, ckit::delta& delta,
    ckit::grammar::semantic_description const& semantics) noexcept {
  predecessor_semantic_input native{};
  bool located{};
  for (size_t i = 0; i < context.owner().region_count(); ++i) {
    const auto owner = context.owner().region(i).handle;
    if (owner == context.subject().handle) { located = true; break; }
    native.predecessor = owner;
  }
  if (!located) { delta.fail("command owner is not in source order", context.subject().source); return; }
  const ckit::grammar::input_binding inputs[]{
    {context.subject().handle,true}, {native.predecessor,bool(native.predecessor)}
  };
  const ckit::grammar::semantic_bindings bindings{
    inputs,2,{},prepare_object_command,&native,uint16_t(grammar_detail::object_action::two_names_output_named)+1
  };
  const auto result = ckit::grammar::apply(semantics,bindings,context,delta);
  if (result != ckit::grammar::status::matched && result != ckit::grammar::status::blocked &&
      result != ckit::grammar::status::native_error)
    delta.fail("object command semantic grammar configuration failure", context.subject().source);
}
ckit::grammar::native_result prepare_expression_command(ckit::context& context,
    void* opaque, uint16_t action, const ckit::fact_value* inputs, size_t count,
    ckit::fact_value& value, ckit::diagnostic& problem) noexcept {
  using native_result = ckit::grammar::native_result;
  using expression_action = grammar_detail::expression_action;
  semantic_diagnostics diagnostics{};
  const auto failed = [&]() noexcept {
    problem = diagnostics.problem;
    return diagnostics.blocked && !diagnostics.failed ? native_result::blocked : native_result::error;
  };
  if (!opaque || !inputs || count != 2 || action > uint16_t(expression_action::locus_parallel_names)) {
    diagnostics.fail("invalid expression command native grammar binding",context.subject().source); return failed();
  }
  const auto mode = expression_action(action);
  const auto policy=grammar_detail::expression_command_policy(mode);
  const auto number_count=value.words[policy.count_word];
  const bool local_spr=value.words[0]==grammar_detail::stats_kind&&
    value.words[grammar_detail::object_query_word]==uint64_t(grammar_detail::object_query::rs_locus_spr);
  const bool local_search=value.words[0]==grammar_detail::stats_kind&&
    (grammar_detail::rs_locus_search_query(grammar_detail::object_query(value.words[grammar_detail::object_query_word]))||
     grammar_detail::rs_locus_round_query(grammar_detail::object_query(value.words[grammar_detail::object_query_word])));
  const bool bank_names=mode==expression_action::bank_two_names||mode==expression_action::bank_one_name;
  const bool whole_locus=value.words[0]==grammar_detail::stats_kind&&mode==expression_action::plain_names&&
    value.words[grammar_detail::object_query_word]==uint64_t(grammar_detail::object_query::rs_locus_trajectory_whole);
  const bool local_seven=value.words[0]==grammar_detail::stats_kind&&
    ((mode==expression_action::plain_names&&value.words[grammar_detail::object_query_word]==uint64_t(grammar_detail::object_query::rs_local_domain_begin))||
     (mode==expression_action::plain_names&&value.words[grammar_detail::object_query_word]==uint64_t(grammar_detail::object_query::rs_local_domain_enrich))||
     (mode==expression_action::one_name&&value.words[grammar_detail::object_query_word]==uint64_t(grammar_detail::object_query::rs_local_domain_enrich_part))||
     ((mode==expression_action::one_name||mode==expression_action::plain_names)&&
      grammar_detail::local_experiment_query(grammar_detail::object_query(value.words[grammar_detail::object_query_word]))));
  const bool local_six=value.words[0]==grammar_detail::stats_kind&&mode==expression_action::one_name&&
    (grammar_detail::local_preparation_query(grammar_detail::object_query(value.words[grammar_detail::object_query_word]))||
     value.words[grammar_detail::object_query_word]==uint64_t(grammar_detail::object_query::rs_local_domain_continue));
  const bool local_five=value.words[0]==grammar_detail::stats_kind&&
    ((local_spr&&number_count==5)||(local_search&&mode==expression_action::locus_parallel_names)||
     (mode==expression_action::plain_names&&
      (value.words[grammar_detail::object_query_word]==uint64_t(grammar_detail::object_query::rs_sampled_search)||
       value.words[grammar_detail::object_query_word]==uint64_t(grammar_detail::object_query::rs_chart_prefix_fanout)||
       value.words[grammar_detail::object_query_word]==uint64_t(grammar_detail::object_query::rs_chart_begin_parallel)))||
     (mode==expression_action::one_name&&
       (value.words[grammar_detail::object_query_word]==uint64_t(grammar_detail::object_query::rs_part_bank_accumulate)||
        value.words[grammar_detail::object_query_word]==uint64_t(grammar_detail::object_query::rs_part_bank_accumulate_preserving)||
        value.words[grammar_detail::object_query_word]==uint64_t(grammar_detail::object_query::rs_local_domain_refine)||
        value.words[grammar_detail::object_query_word]==uint64_t(grammar_detail::object_query::rs_conditional_chart_accumulation_begin))));
  if((bank_names?number_count!=0:!number_count)||number_count>(local_seven?7u:(whole_locus||local_six)?6u:local_five?5u:4u)||
      (local_five&&number_count!=5)||((whole_locus||local_six)&&number_count!=6)||(local_seven&&number_count!=7)){
    diagnostics.fail("invalid expression command native grammar binding",context.subject().source); return failed();
  }
  auto& native=*static_cast<expression_semantic_input*>(opaque);
  const auto predecessor = native.predecessor;
  const auto environment = !predecessor ? 0
    : command_kind(inputs[1].words[0]) == command_kind::constant
      ? pack_owner(predecessor) : inputs[1].words[environment_word];
  value.words[environment_word] = environment;
  const auto source = context.bytes();
  for (size_t i = 0; i < policy.names; ++i) {
    const auto range=grammar_detail::local_domain_name_span(
      value.words[0]==grammar_detail::stats_kind?grammar_detail::object_query(value.words[grammar_detail::object_query_word]):
        grammar_detail::object_query::inventory,value,i);
    const auto begin=range.begin,end=range.end;
    if (begin > end || end > source.size || end-begin > 63) {
      diagnostics.fail("object name exceeds 63 bytes"); return failed();
    }
    const ckit::span use{context.subject().source.begin+size_t(begin),context.subject().source.begin+size_t(end)};
    char name[64]{}; memcpy(name,source.data+size_t(begin),size_t(end-begin));
    if (!valid_name(name)) { diagnostics.fail("invalid object identifier",use); return failed(); }
    if (policy.prefix && !i && end-begin > 61) {
      diagnostics.fail("PREFIX exceeds 61 bytes",use); return failed();
    }
  }
  for (size_t i = 0; i < size_t(number_count); ++i) {
    const auto packed = value.words[policy.number_word+i];
    raw_token_range range{size_t(uint32_t(packed)),size_t(uint32_t(packed>>32))};
    if(value.words[0]==grammar_detail::stats_kind&&
        ((grammar_detail::object_query(value.words[grammar_detail::object_query_word])==grammar_detail::object_query::rs_part_bank_add_pair&&i==1)||
         (local_spr&&!i))){
      error err{};
      if(range.end!=range.begin+1||range.end>context.token_count()){
        diagnostics.fail(local_spr?"RS local SPR requires a quoted anchor name":"RS part bank pair add requires a quoted descendant name",context.subject().source);return failed();
      }
      const auto token=context.token_at(range.begin);
      if(!decode_part_name(context.text(token),nullptr,err)){diagnostics.fail(err.message,token.source);return failed();}
      native.anchor.words[0]=value.words[0];native.anchor.words[1]=value.words[grammar_detail::object_query_word];
      native.anchor.words[2]=token.source.begin-context.subject().source.begin;
      native.anchor.words[3]=token.source.end-context.subject().source.begin;
      native.anchor.words[4]=pack_owner(context.subject().handle);native.anchor_ready=true;
      value.words[15]=1;value.words[policy.number_word+i]=0;
      if(!local_spr)value.words[policy.count_word]=1;
      continue;
    }
    if((!i||grammar_detail::rs_part_bank_triple_query(grammar_detail::object_query(value.words[grammar_detail::object_query_word])))&&
        value.words[0]==grammar_detail::stats_kind&&
        grammar_detail::object_query(value.words[grammar_detail::object_query_word])!=grammar_detail::object_query::rs_part_bank_add_pair&&!local_spr&&
        grammar_detail::rs_part_query(grammar_detail::object_query(value.words[grammar_detail::object_query_word]))){
      auto begin=next_meaningful(context,0,context.token_count());
      auto end=meaningful_end(context,begin,context.token_count());
      if(end>begin&&punctuation(context,end-1,";"))end=meaningful_end(context,begin,end-1);
      grammar_detail::expression_command_syntax original{};grammar_detail::rs_locus_expression_tail local_tail{};
      ckit::grammar::token_range names[5]{};
      const auto status=grammar_detail::recognize_expression_command(context,begin,end,original,names,5,&local_tail);
      if(status!=ckit::grammar::status::matched||original.query!=grammar_detail::object_query(value.words[grammar_detail::object_query_word])||
          original.number_count<=i||original.expressions[i].begin!=range.begin||original.expressions[i].end!=range.end){
        diagnostics.fail("invalid RS part original selector range",context.subject().source);return failed();
      }
      grammar_detail::part_anchor_syntax anchor{};
      const auto selected=grammar_detail::recognize_part_anchor(context,original.expressions[i],original.arguments.wrapper,anchor);
      if((grammar_detail::rs_locus_round_query(original.query)||grammar_detail::rs_locus_search_query(original.query)||grammar_detail::rs_part_bank_begin_query(original.query)||original.query==grammar_detail::object_query::rs_part_bank_pair||original.query==grammar_detail::object_query::rs_part_bank_pair_bnb||original.query==grammar_detail::object_query::rs_part_bank_pair_bnb_cached||original.query==grammar_detail::object_query::rs_part_bank_pair_bnb_cached_early||grammar_detail::rs_part_bank_triple_query(original.query))&&selected==ckit::grammar::status::no_match){
        diagnostics.fail(grammar_detail::part_anchor_signature(),range_source(context,range));return failed();
      }
      if(selected!=ckit::grammar::status::no_match){
        if(selected!=ckit::grammar::status::matched){diagnostics.fail(grammar_detail::part_anchor_signature(),anchor.problem);return failed();}
        const auto token=context.token_at(anchor.name.begin);error err{};
        if(!decode_part_name(context.text(token),nullptr,err)){diagnostics.fail(err.message,token.source);return failed();}
        native.anchor.words[0]=value.words[0];native.anchor.words[1]=value.words[grammar_detail::object_query_word];
        const auto word=i?5u:2u;
        if(i&&(!native.anchor_ready||value.words[15]!=1||native.anchor.words[4]!=pack_owner(context.subject().handle))){
          diagnostics.fail("RS part triple first anchor refinement did not complete",context.subject().source);return failed();
        }
        native.anchor.words[word]=token.source.begin-context.subject().source.begin;
        native.anchor.words[word+1]=token.source.end-context.subject().source.begin;
        native.anchor.words[4]=pack_owner(context.subject().handle);native.anchor_ready=true;
        value.words[15]=i?2:1;
        range={anchor.leaves.begin,anchor.leaves.end};
      }
    }
    uint64_t number{};
    if (!numeric_expression{context,diagnostics,range,true,environment}.read(number)) return failed();
    value.words[policy.number_word+i] = number;
    if(local_spr)if(const auto message=grammar_detail::rs_locus_spr_number_error(i,number)){
      diagnostics.fail(message,range_source(context,range));return failed();
    }
    if(local_search)if(const auto message=grammar_detail::rs_locus_search_number_error(i,number)){
      diagnostics.fail(message,range_source(context,range));return failed();
    }
    if(value.words[0]==grammar_detail::stats_kind&&value.words[grammar_detail::object_query_word]==
        uint64_t(grammar_detail::object_query::rs_locus_trajectory))
      if(const auto message=grammar_detail::rs_locus_trajectory_number_error(i,number)){
        diagnostics.fail(message,range_source(context,range));return failed();
      }
    if(whole_locus){
      if(const auto message=grammar_detail::rs_locus_trajectory_whole_number_error(i,number)){
        diagnostics.fail(message,range_source(context,range));return failed();
      }
      if(i==2&&value.words[policy.number_word+1]>number){
        diagnostics.fail("RS whole-locus MIN exceeds MAX",range_source(context,range));return failed();
      }
    }
    if(value.words[0]==grammar_detail::stats_kind)
      if(const auto message=grammar_detail::rs_chart_parallel_number_error(
           grammar_detail::object_query(value.words[grammar_detail::object_query_word]),i,number)) {
        diagnostics.fail(message,range_source(context,range));return failed();
      }
    if (mode == expression_action::sample_batch && i == 2) {
      const auto use = range_source(context,range);
      if (number < 1 || number > 4) { diagnostics.fail("COUNT must be 1..4",use); return failed(); }
      if (value.words[policy.number_word+1] > __UINT64_MAX__-(number-1)) {
        diagnostics.fail("START + COUNT - 1 exceeds uint64 range",use); return failed();
      }
    }
  }
  if(local_spr){
    for(size_t i=0;i+1<size_t(number_count);++i)value.words[policy.number_word+i]=value.words[policy.number_word+i+1];
    value.words[policy.number_word+size_t(number_count)-1]=0;value.words[policy.count_word]=number_count-1;
  }
  if(value.words[0]==grammar_detail::stats_kind)
    if(const auto message=grammar_detail::rs_chart_builder_numbers_error(
        grammar_detail::object_query(value.words[grammar_detail::object_query_word]),
        value.words+policy.number_word,size_t(number_count))) {
      diagnostics.fail(message,context.subject().source);return failed();
    }
  return native_result::ready;
}
ckit::grammar::native_result prepare_conditional_chart_command(ckit::context& context,void* opaque,
    uint16_t action,const ckit::fact_value* inputs,size_t count,ckit::fact_value& value,ckit::diagnostic& problem) noexcept {
  using result=ckit::grammar::native_result;using a=grammar_detail::expression_action;
  const auto query=grammar_detail::object_query(value.words[grammar_detail::object_query_word]);
  const auto policy=grammar_detail::conditional_chart_command_policy(query);
  if(!policy.names||action>=19||size_t(query)-size_t(grammar_detail::object_query::rs_conditional_chart_builder_begin)!=action){
    semantic_diagnostics diagnostics{};diagnostics.fail("invalid conditional chart native grammar binding",context.subject().source);
    problem=diagnostics.problem;return result::error;
  }
  const auto mode=policy.numbers?(policy.names==2?a::plain_names:a::one_name):
    (policy.names==2?a::bank_two_names:a::bank_one_name);
  const auto prepared=prepare_expression_command(context,opaque,uint16_t(mode),inputs,count,value,problem);
  if(prepared!=result::ready)return prepared;
  semantic_diagnostics diagnostics{};
  const auto failed=[&]() noexcept {
    problem=diagnostics.problem;
    return diagnostics.blocked&&!diagnostics.failed?result::blocked:result::error;
  };
  const auto bytes=context.bytes();
  const auto reject=[&](const char* message,ckit::span source) noexcept {
    diagnostics.fail(message,source);return failed();
  };
  if(query==grammar_detail::object_query::rs_conditional_chart_accumulation_begin){
    if(!value.words[7]||value.words[7]>64||!value.words[8]||value.words[8]>value.words[9])
      return reject("conditional accumulation needs draws1..64 and a positive ordered sampling band",context.subject().source);
    // This no-string layout owns words6..10. Word8 is a folded numeric
    // argument, never the text-form tag belonging to the string commands.
    return result::ready;
  }
  if(policy.plan&&(!value.words[6]||value.words[6]>value.words[7]))
    return reject("conditional chart band must be positive and ordered",context.subject().source);
  if(query==grammar_detail::object_query::rs_conditional_chart_advance_parallel&&(!value.words[7]||value.words[7]>64))
    return reject("conditional chart workers must be in 1..64",context.subject().source);
  const auto forms=value.words[8];
  if(forms>>(2*policy.strings))return reject("invalid conditional chart string forms",context.subject().source);
  value.words[8]=value.words[15]=0;
  for(size_t i=0;i<policy.strings;++i){const auto begin=value.words[9+2*i],end=value.words[10+2*i];
    if(begin>end||end>bytes.size)return reject("conditional chart literal range is invalid",context.subject().source);
    const ckit::span use{context.subject().source.begin+size_t(begin),context.subject().source.begin+size_t(end)};
    constant_value literal{};const auto form=grammar_detail::object_path((forms>>(2*i))&3);
    if(form==grammar_detail::object_path::named){
      if(!named_constant(context,diagnostics,value.words[environment_word],
          {bytes.data+size_t(begin),size_t(end-begin)},use,literal))return failed();
      if(literal.type!=constant_type::path)return reject("conditional chart string requires a path constant",use);
    }else if(form==grammar_detail::object_path::quoted)
      literal={constant_type::path,0,begin,end,pack_owner(context.subject().handle)};
    else return reject("invalid conditional chart string form",use);
    ckit::text_view text{};error err{};
    if(!anchored_path(context,diagnostics,literal,use,text))return failed();
    const bool valid=policy.plan&&!i?conditional_plan_literal(text,nullptr,err):decode_path(text,nullptr,err,false);
    if(!valid)return reject(err.message,use);
    value.words[9+2*i]=literal.begin;value.words[10+2*i]=literal.end;value.words[i?15:8]=literal.owner;
  }
  return result::ready;
}
void resolve_conditional_chart_command(ckit::context& context,ckit::delta& delta,
    grammar_detail::object_query query) noexcept {
  expression_semantic_input native{};bool found{};
  for(size_t i=0;i<context.owner().region_count();++i){const auto owner=context.owner().region(i).handle;
    if(owner==context.subject().handle){found=true;break;}native.predecessor=owner;}
  if(!found){delta.fail("command owner is not in source order",context.subject().source);return;}
  const ckit::grammar::input_binding inputs[]{{context.subject().handle,true},{native.predecessor,bool(native.predecessor)}};
  const ckit::grammar::semantic_bindings bindings{inputs,2,{},prepare_conditional_chart_command,&native,19};
  const auto result=ckit::grammar::apply(grammar_detail::conditional_chart_semantics(query),bindings,context,delta);
  if(result!=ckit::grammar::status::matched&&result!=ckit::grammar::status::blocked&&result!=ckit::grammar::status::native_error)
    delta.fail("conditional chart semantic grammar configuration failure",context.subject().source);
}
ckit::grammar::native_result prepare_local_domain_command(ckit::context& context,void* opaque,
    uint16_t action,const ckit::fact_value* inputs,size_t count,ckit::fact_value& value,ckit::diagnostic& problem) noexcept {
  using result=ckit::grammar::native_result;using a=grammar_detail::expression_action;
  const auto query=grammar_detail::object_query(value.words[grammar_detail::object_query_word]);
  const auto policy=grammar_detail::local_domain_command_policy(query);
  const bool experiment=grammar_detail::local_experiment_query(query);
  const bool continued=grammar_detail::local_continued_query(query);
  const bool enrichment=grammar_detail::local_enrichment_query(query);
  const bool refinement=query>=grammar_detail::object_query::rs_local_domain_fork&&
    query<=grammar_detail::object_query::rs_local_refine_prepared_status;
  if(!policy.names||(experiment?action!=0:enrichment?
      (action>=4||size_t(query)-size_t(grammar_detail::object_query::rs_local_domain_enrich_begin)!=action):continued?
      action!=(query==grammar_detail::object_query::rs_local_domain_continue?0u:
        query==grammar_detail::object_query::rs_local_prepare_first?1u:
        query==grammar_detail::object_query::rs_local_refine_next_cuts?2u:
        query==grammar_detail::object_query::rs_local_domain_enrich?3u:4u):refinement?
      (action>=8||size_t(query)-size_t(grammar_detail::object_query::rs_local_domain_fork)!=action):
      (action>=8||size_t(query)-size_t(grammar_detail::object_query::rs_local_domain_begin)!=action))){
    semantic_diagnostics diagnostics{};diagnostics.fail("invalid local domain native grammar binding",context.subject().source);
    problem=diagnostics.problem;return result::error;
  }
  const auto mode=policy.numbers?(policy.names==2?a::plain_names:a::one_name):
    (policy.names==2?a::bank_two_names:a::bank_one_name);
  const auto prepared=prepare_expression_command(context,opaque,uint16_t(mode),inputs,count,value,problem);
  if(prepared!=result::ready)return prepared;
  semantic_diagnostics diagnostics{};
  const auto failed=[&]() noexcept {problem=diagnostics.problem;
    return diagnostics.blocked&&!diagnostics.failed?result::blocked:result::error;};
  for(size_t i=0;i<policy.numbers;++i)
    if(const auto message=grammar_detail::local_domain_number_error(query,i,value.words[numeric_word+i])){
      diagnostics.fail(message,context.subject().source);return failed();}
  if(const auto message=grammar_detail::local_domain_numbers_error(query,value.words+numeric_word,policy.numbers)){
    diagnostics.fail(message,context.subject().source);return failed();}
  if((refinement||continued)&&policy.strings){
    const auto bytes=context.bytes();const auto packed=value.words[3];
    const auto begin=uint64_t(uint32_t(packed)),length=uint64_t(uint32_t(packed>>32));uint64_t end{};
    if(!checked_add(begin,length,end)||end>bytes.size){
      diagnostics.fail("local refinement quoted literal range is invalid",context.subject().source);return failed();}
    const ckit::text_view text{bytes.data+size_t(begin),size_t(length)};error err{};rs_local_refinement_seed seed{};
    size_t starts{};
    const bool valid=query==grammar_detail::object_query::rs_local_domain_fork?
      decode_path(text,nullptr,err,false):grammar_detail::local_preparation_query(query)?
      local_prepared_starts(text,nullptr,starts,err):local_refinement_literal(text,seed,nullptr,err);
    if(!valid){diagnostics.fail(err.message,context.subject().source);return failed();}
    if(query==grammar_detail::object_query::rs_local_domain_refine&&value.words[numeric_word+1]==__UINT64_MAX__&&
        seed.kind!=rs_local_refinement_seed_kind::last){
      diagnostics.fail("RS refinement automatic PORT requires last CHOICE",context.subject().source);return failed();}
    value.words[15]=pack_owner(context.subject().handle);
  }else if(experiment){
    const auto bytes=context.bytes();
    for(size_t i=0;i<policy.strings;++i){const auto packed=value.words[3+i];
      const auto begin=uint64_t(uint32_t(packed)),length=uint64_t(uint32_t(packed>>32));uint64_t end{};
      if(!checked_add(begin,length,end)||end>bytes.size){diagnostics.fail("experiment quoted literal range is invalid",context.subject().source);return failed();}
      const ckit::text_view text{bytes.data+size_t(begin),size_t(length)};error err{};
      rs_scaffold_nni_spec scaffold_spec{};rs_scaffold_nni_limits scaffold_limits{};
      const bool valid=grammar_detail::local_scaffold_query(query)?
        local_scaffold_literal(text,scaffold_spec,scaffold_limits,nullptr,nullptr,nullptr,err):
        i||query==grammar_detail::object_query::rs_local_domain_large_experiment_from_fold?
          conditional_plan_literal(text,nullptr,err):decode_path(text,nullptr,err,false);
      if(!valid){diagnostics.fail(err.message,context.subject().source);return failed();}
    }
    value.words[15]=pack_owner(context.subject().handle);
  }else if(policy.strings){const auto bytes=context.bytes();const auto begin=value.words[9],end=value.words[10];
    if(begin>end||end>bytes.size){diagnostics.fail("local domain path range is invalid",context.subject().source);return failed();}
    const ckit::span use{context.subject().source.begin+size_t(begin),context.subject().source.begin+size_t(end)};
    constant_value literal{};const auto form=grammar_detail::object_path(value.words[8]);
    if(form==grammar_detail::object_path::named){
      if(!named_constant(context,diagnostics,value.words[environment_word],{bytes.data+size_t(begin),size_t(end-begin)},use,literal))return failed();
      if(literal.type!=constant_type::path){diagnostics.fail("local domain path requires a path constant",use);return failed();}
    }else if(form==grammar_detail::object_path::quoted)literal={constant_type::path,0,begin,end,pack_owner(context.subject().handle)};
    else{diagnostics.fail("invalid local domain path form",use);return failed();}
    ckit::text_view text{};error err{};
    if(!anchored_path(context,diagnostics,literal,use,text))return failed();
    if(!decode_path(text,nullptr,err,false)){diagnostics.fail(err.message,use);return failed();}
    value.words[8]=literal.owner;value.words[9]=literal.begin;value.words[10]=literal.end;
  }
  return result::ready;
}
void resolve_local_domain_command(ckit::context& context,ckit::delta& delta) noexcept {
  expression_semantic_input native{};bool found{};
  for(size_t i=0;i<context.owner().region_count();++i){const auto owner=context.owner().region(i).handle;
    if(owner==context.subject().handle){found=true;break;}native.predecessor=owner;}
  if(!found){delta.fail("command owner is not in source order",context.subject().source);return;}
  const ckit::grammar::input_binding inputs[]{{context.subject().handle,true},{native.predecessor,bool(native.predecessor)}};
  const auto fact=context.owner().fact(context.subject().handle,syntax_key);
  const bool continued=fact.present&&grammar_detail::local_continued_query(grammar_detail::object_query(fact.value.words[grammar_detail::object_query_word]));
  const bool enrichment=fact.present&&grammar_detail::local_enrichment_query(grammar_detail::object_query(fact.value.words[grammar_detail::object_query_word]));
  const bool experiment=fact.present&&grammar_detail::local_experiment_query(grammar_detail::object_query(fact.value.words[grammar_detail::object_query_word]));
  const bool refinement=fact.present&&fact.value.words[grammar_detail::object_query_word]>=uint64_t(grammar_detail::object_query::rs_local_domain_fork)&&
    fact.value.words[grammar_detail::object_query_word]<=uint64_t(grammar_detail::object_query::rs_local_refine_prepared_status);
  const ckit::grammar::semantic_bindings bindings{inputs,2,{},prepare_local_domain_command,&native,enrichment?4u:continued?5u:experiment?1u:8u};
  const auto& semantics=enrichment?grammar_detail::local_enrichment_semantics():continued?grammar_detail::local_continued_semantics():experiment?grammar_detail::local_experiment_semantics():
    refinement?grammar_detail::local_refinement_semantics():grammar_detail::local_domain_semantics();
  const auto status=ckit::grammar::apply(semantics,bindings,context,delta);
  if(status!=ckit::grammar::status::matched&&status!=ckit::grammar::status::blocked&&status!=ckit::grammar::status::native_error)
    delta.fail("local domain semantic grammar configuration failure",context.subject().source);
}

void resolve_expression_command(ckit::context& context, ckit::delta& delta,
    ckit::grammar::semantic_description const& semantics=grammar_detail::expression_command_semantics()) noexcept {
  expression_semantic_input native{};
  bool located{};
  for (size_t i = 0; i < context.owner().region_count(); ++i) {
    const auto owner = context.owner().region(i).handle;
    if (owner == context.subject().handle) { located = true; break; }
    native.predecessor = owner;
  }
  if (!located) { delta.fail("command owner is not in source order",context.subject().source); return; }
  const ckit::grammar::input_binding inputs[]{
    {context.subject().handle,true},{native.predecessor,bool(native.predecessor)}
  };
  const ckit::grammar::semantic_bindings bindings{inputs,2,{},prepare_expression_command,&native,
    uint16_t(grammar_detail::expression_action::locus_parallel_names)+1};
  const auto result = ckit::grammar::apply(semantics,bindings,context,delta);
  if(result==ckit::grammar::status::matched&&native.anchor_ready&&
      !delta.emit(grammar_detail::part_anchor_key,native.anchor,ckit::fact_domain::semantic))
    delta.fail("RS part anchor semantic output limit",context.subject().source);
  if (result != ckit::grammar::status::matched && result != ckit::grammar::status::blocked &&
      result != ckit::grammar::status::native_error)
    delta.fail("expression command semantic grammar configuration failure",context.subject().source);
}
ckit::grammar::native_result prepare_prepared_subdags_command(ckit::context& context,
    void* opaque,uint16_t action,const ckit::fact_value* inputs,size_t count,
    ckit::fact_value& value,ckit::diagnostic& problem) noexcept {
  using native_result=ckit::grammar::native_result;
  semantic_diagnostics diagnostics{};
  const auto failed=[&]() noexcept {
    problem=diagnostics.problem;
    return diagnostics.blocked && !diagnostics.failed ? native_result::blocked : native_result::error;
  };
  const auto names=value.words[list_name_count_word];
  if (!opaque || !inputs || count!=2 || action ||
      value.words[0]!=grammar_detail::merge_subdags_final_prepared_kind || names<3 || names>5) {
    diagnostics.fail("invalid prepared subdag native grammar binding",context.subject().source); return failed();
  }
  const auto predecessor=static_cast<predecessor_semantic_input*>(opaque)->predecessor;
  const auto environment=!predecessor ? 0 : command_kind(inputs[1].words[0])==command_kind::constant
    ? pack_owner(predecessor) : inputs[1].words[environment_word];
  value.words[environment_word]=environment;
  const auto source=context.bytes();
  // Word5 is D0's NAME anchor; no numeric-count metadata exists in this layout.
  for (size_t i=0;i<names;++i) {
    const auto begin=value.words[1+2*i],end=value.words[2+2*i];
    if (begin>end || end>source.size || end-begin>63) {
      diagnostics.fail("object name exceeds 63 bytes",context.subject().source); return failed();
    }
    const ckit::span use{context.subject().source.begin+size_t(begin),context.subject().source.begin+size_t(end)};
    char name[64]{}; memcpy(name,source.data+size_t(begin),size_t(end-begin));
    if (!valid_name(name)) { diagnostics.fail("invalid object identifier",use); return failed(); }
  }
  for (size_t i=0;i<names-2;++i) {
    const auto packed=value.words[grammar_detail::source_edges_word+i];
    const raw_token_range range{size_t(uint32_t(packed)),size_t(uint32_t(packed>>32))}; uint64_t number{};
    if (!numeric_expression{context,diagnostics,range,true,environment}.read(number)) return failed();
    value.words[grammar_detail::source_edges_word+i]=number;
  }
  return native_result::ready;
}
void resolve_prepared_subdags_command(ckit::context& context,ckit::delta& delta) noexcept {
  predecessor_semantic_input native{}; bool located{};
  for (size_t i=0;i<context.owner().region_count();++i) {
    const auto owner=context.owner().region(i).handle;
    if (owner==context.subject().handle) { located=true; break; }
    native.predecessor=owner;
  }
  if (!located) { delta.fail("command owner is not in source order",context.subject().source); return; }
  const ckit::grammar::input_binding inputs[]{{context.subject().handle,true},{native.predecessor,bool(native.predecessor)}};
  const ckit::grammar::semantic_bindings bindings{inputs,2,{},prepare_prepared_subdags_command,&native,1};
  const auto status=ckit::grammar::apply(grammar_detail::prepared_subdags_command_semantics(),bindings,context,delta);
  if (status!=ckit::grammar::status::matched && status!=ckit::grammar::status::blocked &&
      status!=ckit::grammar::status::native_error)
    delta.fail("prepared subdag semantic grammar configuration failure",context.subject().source);
}
bool saved_k_plan(const ckit::fact_value& command,uint64_t k,uint64_t count,
    semantic_diagnostics& diagnostics,ckit::span use) noexcept {
  uint64_t history{},edges{},cells{},candidates{},ranks{},bytes{},progress{};
  if (!checked_mul(command.words[4],2,history) || !checked_add(history,k,history) ||
      !checked_mul(history,command.words[3],history) || !checked_mul(history,4,edges) ||
      edges>uint64_t(__INT64_MAX__) || history>__SIZE_MAX__/(2*sizeof(uint64_t)) ||
      !checked_mul(count,command.words[4],cells) ||
      !checked_mul(cells,sizeof(radius_spr_candidate),candidates) || !checked_mul(cells,sizeof(radius_spr_rank),ranks) ||
      !checked_add(candidates,ranks,bytes) || bytes>__SIZE_MAX__) {
    diagnostics.fail("optimizer K history/journal plan exceeds supported range",use); return false;
  }
  // Begin executes one iteration. TOTAL reserves identities, not a TOTAL-sized
  // progress advance; each later chunk checks its actual prior counters itself.
  if (!checked_add(k,1,progress) || !checked_mul(progress,command.words[3],progress) ||
      !checked_mul(progress,count,progress)) {
    diagnostics.fail("optimizer K progress plan exceeds uint64",use); return false;
  }
  return true;
}
ckit::grammar::native_result prepare_optimizer_execution(ckit::context& context,
    optimize_semantic_input& native,const ckit::fact_value& command,ckit::diagnostic& problem,
    ckit::grammar::token_range* trailing_count=nullptr) noexcept {
  using native_result=ckit::grammar::native_result;
  semantic_diagnostics diagnostics{};
  const auto failed=[&]() noexcept {
    problem=diagnostics.problem;
    return diagnostics.blocked && !diagnostics.failed ? native_result::blocked : native_result::error;
  };
  native.execution={}; native.execution_ready=false; native.scoring={}; native.scoring_ready=false;
  if (trailing_count) *trailing_count={};
  auto begin=next_meaningful(context,0,context.token_count());
  auto end=meaningful_end(context,begin,context.token_count());
  if (end>begin && punctuation(context,end-1,";")) end=meaningful_end(context,begin,end-1);
  ckit::grammar::token_range range{}; ckit::grammarlet_handle parent{}; uint64_t kind{};
  if (command.words[0]==grammar_detail::merger_optimize_kind) {
    grammar_detail::optimize_command_syntax syntax{};
    if (grammar_detail::recognize_optimize_command(context,begin,end,syntax)!=ckit::grammar::status::matched) {
      diagnostics.fail("invalid optimizer execution original range",context.subject().source); return failed();
    }
    range=syntax.rounds_range; parent=syntax.outer.wrapper; kind=grammar_detail::merger_optimize_kind;
  } else {
    grammar_detail::optimize_session_command_syntax syntax{};
    if (grammar_detail::recognize_optimize_session_command(context,begin,end,syntax)!=ckit::grammar::status::matched ||
        (syntax.kind!=grammar_detail::merger_optimize_begin_kind && syntax.kind!=grammar_detail::merger_optimize_drift_begin_kind)) {
      diagnostics.fail("invalid optimizer execution original range",context.subject().source); return failed();
    }
    range=syntax.rounds_range; parent=syntax.outer.wrapper; kind=syntax.kind;
    // Drift's base callback shares this helper but must leave COUNT until its
    // own six numeric roles have folded.
    if (trailing_count && syntax.kind==grammar_detail::merger_optimize_begin_kind)
      *trailing_count=syntax.count_range;
  }
  grammar_detail::optimize_rounds_syntax rounds{};
  if (grammar_detail::recognize_optimize_rounds(context,range,parent,rounds,
      kind==grammar_detail::merger_optimize_begin_kind)!=ckit::grammar::status::matched) {
    diagnostics.fail("invalid optimizer execution rounds range",context.subject().source); return failed();
  }
  const bool exhaustive=rounds.move_policy==grammar_detail::optimize_move_policy::exhaustive_weighted;
  const bool reference=rounds.move_policy==grammar_detail::optimize_move_policy::reference_weighted_best;
  if (!rounds.execution_range.present) {
    if (exhaustive || reference) {
      diagnostics.fail(reference ? "reference_weighted_best requires execution and scoring"
                                 : "exhaustive_weighted requires execution and scoring",rounds.problem); return failed();
    }
    return native_result::ready;
  }
  grammar_detail::optimize_execution_syntax execution{};
  if (grammar_detail::recognize_optimize_execution(context,rounds.execution_range,rounds.inner.wrapper,execution)!=ckit::grammar::status::matched) {
    diagnostics.fail(grammar_detail::optimize_execution_signature(),execution.problem); return failed();
  }
  ckit::fact_value policy{}; policy.words[0]=kind;
  if (exhaustive) policy.words[5]=uint64_t(automatic_move_policy::exhaustive_weighted);
  else if (reference) policy.words[5]=uint64_t(automatic_move_policy::reference_weighted_best);
  for (size_t i=0;i<4;++i) {
    const auto rule=grammar_detail::optimize_execution_numeric_rule(i);
    const raw_token_range range{execution.expressions[i].begin,execution.expressions[i].end}; uint64_t number{};
    if (!numeric_expression{context,diagnostics,range,true,command.words[environment_word]}.read(number)) return failed();
    const auto use=range_source(context,range); policy.words[rule.word]=number;
    if (number<rule.minimum || number>rule.maximum) { diagnostics.fail(rule.message,use); return failed(); }
    if (i>=2 && policy.words[2]>1 && !number) {
      diagnostics.fail(i==2 ? "WORK must be positive when B > 1" : "OUTPUT must be positive when B > 1",use); return failed();
    }
    if (i==3 && policy.words[2]>1) {
      uint64_t bytes{};
      if (!checked_add(policy.words[3],number,bytes) || !checked_mul(bytes,policy.words[2],bytes)) {
        diagnostics.fail("candidate wave LIMIT plan exceeds uint64",use); return failed();
      }
    }
  }
  if ((exhaustive || reference) && !execution.scoring_range.present) {
    diagnostics.fail(reference ? "reference_weighted_best requires scoring"
                               : "exhaustive_weighted requires scoring",execution.problem); return failed();
  }
  if (execution.scoring_range.present) {
    grammar_detail::optimize_scoring_syntax scoring{};
    if (grammar_detail::recognize_optimize_scoring(context,execution.scoring_range,execution.inner.wrapper,scoring)!=ckit::grammar::status::matched) {
      diagnostics.fail(grammar_detail::optimize_scoring_signature(),scoring.problem); return failed();
    }
    ckit::fact_value score{}; score.words[0]=kind;
    for (size_t i=0;i<3;++i) {
      const auto rule=grammar_detail::optimize_scoring_numeric_rule(i);
      const raw_token_range range{scoring.expressions[i].begin,scoring.expressions[i].end}; uint64_t number{};
      if (!numeric_expression{context,diagnostics,range,true,command.words[environment_word]}.read(number)) return failed();
      const auto use=range_source(context,range); score.words[rule.word]=number;
      if (number<rule.minimum || number>rule.maximum) { diagnostics.fail(rule.message,use); return failed(); }
      if (rounds.move_policy==grammar_detail::optimize_move_policy::all_profitable &&
          ((i==0 && number!=1) || (i==1 && number!=0))) {
        diagnostics.fail("ALL requires PC1 and NC0",use); return failed();
      }
      if (i==1 && exhaustive && !number) {
        diagnostics.fail("NC must be positive for exhaustive_weighted",use); return failed();
      }
      if (i==2 && score.words[2] && !number) {
        diagnostics.fail("QUERY must be positive when NC > 0",use); return failed();
      }
    }
    native.scoring=score; native.scoring_ready=true;
  }
  if(execution.routing_range.present){
    grammar_detail::optimize_routing_syntax routing{};
    if(grammar_detail::recognize_optimize_routing(context,execution.routing_range,execution.inner.wrapper,routing)!=ckit::grammar::status::matched){
      diagnostics.fail(grammar_detail::optimize_routing_signature(),routing.problem);return failed();
    }
    if(kind!=grammar_detail::merger_optimize_begin_kind && kind!=grammar_detail::merger_optimize_drift_begin_kind){
      diagnostics.fail("routing requires saved optimizer begin",routing.problem);return failed();
    }
    policy.words[7]=1;
    for(size_t i=0;i<2;++i){
      const auto rule=grammar_detail::optimize_routing_numeric_rule(i);
      const raw_token_range range{routing.expressions[i].begin,routing.expressions[i].end};uint64_t number{};
      if(!numeric_expression{context,diagnostics,range,true,command.words[environment_word]}.read(number))return failed();
      const auto use=range_source(context,range);
      if(number<rule.minimum || number>rule.maximum){diagnostics.fail(rule.message,use);return failed();}
      if(!i && !command.words[8] && number){diagnostics.fail("SWITCH_AFTER must be 0 when MIN_LEAVES is 0",use);return failed();}
      policy.words[rule.word]=number;
    }
  }
  if (rounds.ranked_k_range.present) {
    const auto rule=grammar_detail::optimize_session_k_numeric_rule();
    const raw_token_range range{rounds.ranked_k_range.begin,rounds.ranked_k_range.end}; uint64_t number{};
    if (!numeric_expression{context,diagnostics,range,true,command.words[environment_word]}.read(number)) return failed();
    const auto use=range_source(context,range);
    if (number<rule.minimum || number>rule.maximum) { diagnostics.fail(rule.message,use); return failed(); }
    if (rounds.move_policy==grammar_detail::optimize_move_policy::all_profitable) {
      diagnostics.fail("ALL does not accept a ranked K override",use); return failed();
    }
    if (!saved_k_plan(command,number,1,diagnostics,use)) return failed();
    policy.words[rule.word]=number;
  }
  native.execution=policy; native.execution_ready=true; return native_result::ready;
}
ckit::grammar::native_result prepare_optimize_session_command(ckit::context& context,
    void* opaque,uint16_t action,const ckit::fact_value* inputs,size_t count,
    ckit::fact_value& value,ckit::diagnostic& problem) noexcept {
  using native_result=ckit::grammar::native_result;
  semantic_diagnostics diagnostics{};
  const auto failed=[&]() noexcept {
    problem=diagnostics.problem;
    return diagnostics.blocked && !diagnostics.failed ? native_result::blocked : native_result::error;
  };
  const auto kind=value.words[0];
  const bool begin=kind==grammar_detail::merger_optimize_begin_kind;
  const auto sampling=grammar_detail::optimize_sampling_value(value.words[13]);
  const bool all_moves=grammar_detail::optimize_move_value(value.words[13])==grammar_detail::optimize_move_policy::all_profitable;
  if (!opaque || !inputs || count!=2 || action>2 || value.words[list_name_count_word]!=1 ||
      (action==0 ? !begin || uint64_t(sampling)>uint64_t(grammar_detail::optimize_sampling_mode::minimum_ua_free_uniform)
                        : action==1 ? kind!=grammar_detail::merger_optimize_step_kind
                                                        : kind!=grammar_detail::merger_optimize_status_kind)) {
    diagnostics.fail("invalid optimizer session native grammar binding",context.subject().source); return failed();
  }
  auto& native=*static_cast<optimize_semantic_input*>(opaque);
  const auto predecessor=native.predecessor;
  const auto environment=!predecessor ? 0 : command_kind(inputs[1].words[0])==command_kind::constant
    ? pack_owner(predecessor) : inputs[1].words[environment_word];
  value.words[environment_word]=environment;
  const auto source=context.bytes(); const auto first=value.words[1],last=value.words[2];
  if (first>last || last>source.size || last-first>63) {
    diagnostics.fail("object name exceeds 63 bytes",context.subject().source); return failed();
  }
  char name[64]{}; memcpy(name,source.data+size_t(first),size_t(last-first));
  if (!valid_name(name)) {
    diagnostics.fail("invalid object identifier",{context.subject().source.begin+size_t(first),context.subject().source.begin+size_t(last)});
    return failed();
  }
  const size_t numbers=begin ? 10 : action==1 ? 1 : 0;
  for (size_t i=0;i<numbers;++i) {
    const auto rule=begin ? grammar_detail::optimize_session_numeric_rule(i)
      : grammar_detail::optimize_number_rule{uint8_t(numeric_word),1,4,"CHUNK must be 1..4"};
    const auto packed=value.words[rule.word];
    const raw_token_range range{size_t(uint32_t(packed)),size_t(uint32_t(packed>>32))}; uint64_t number{};
    if (!numeric_expression{context,diagnostics,range,true,environment}.read(number)) return failed();
    value.words[rule.word]=number; const auto use=range_source(context,range);
    if (number<rule.minimum || number>rule.maximum) { diagnostics.fail(rule.message,use); return failed(); }
    if (!begin) continue;
    if (i==2 && number==1) {
      diagnostics.fail("MIN_LEAVES must be 0 or at least 2",use); return failed();
    }
    if (i==7) {
      uint64_t identities{},last_id{};
      if (!checked_mul(number,value.words[11],identities) || !checked_add(value.words[7],identities-1,last_id)) {
        diagnostics.fail("START + TOTAL * STAGES - 1 exceeds uint64",use); return failed();
      }
    }
    if (i==8) {
      uint64_t history{},edges{},candidates{},ranks{},bytes{};
      if (!checked_mul(number,2,history) || (!all_moves && !checked_add(history,1,history)) ||
          !checked_mul(history,value.words[3],history) || !checked_mul(history,4,edges) ||
          edges>uint64_t(__INT64_MAX__) || history>__SIZE_MAX__/(2*sizeof(uint64_t)) ||
          !checked_mul(number,sizeof(radius_spr_candidate),candidates) ||
          !checked_mul(number,sizeof(radius_spr_rank),ranks) ||
          !checked_add(candidates,ranks,bytes) || bytes>__SIZE_MAX__) {
        diagnostics.fail("optimizer candidate/history plan exceeds supported range",use); return failed();
      }
    }
    if (i==9 && (value.words[8] ? number<value.words[8] : number!=0)) {
      diagnostics.fail("MIN/MAX must be 0/0 or 2 <= MIN <= MAX",use); return failed();
    }
  }
  if (!begin) return native_result::ready;
  ckit::grammar::token_range trailing_count{};
  const auto execution=prepare_optimizer_execution(context,native,value,problem,&trailing_count);
  if (execution!=native_result::ready || !trailing_count.present) return execution;
  // The coarse syntax/meaning retains one NAME. COUNT is source-last and
  // folds only after the existing base and execution/scoring expressions.
  const auto rule=grammar_detail::optimize_session_count_numeric_rule();
  const raw_token_range range{trailing_count.begin,trailing_count.end}; uint64_t number{};
  if (!numeric_expression{context,diagnostics,range,true,environment}.read(number)) return failed();
  const auto use=range_source(context,range);
  if (number<rule.minimum || number>rule.maximum) { diagnostics.fail(rule.message,use); return failed(); }
  uint64_t identities{},last_id{};
  if (!checked_mul(value.words[11],value.words[3],identities) || !checked_mul(identities,number,identities) ||
      !checked_add(value.words[7],identities-1,last_id)) {
    diagnostics.fail("START + TOTAL * STAGES * COUNT - 1 exceeds uint64",use); return failed();
  }
  value.words[rule.word]=number;
  if (native.execution.words[6] && !saved_k_plan(value,native.execution.words[6],number,diagnostics,use)) return failed();
  return native_result::ready;
}
void resolve_optimize_session_command(ckit::context& context,ckit::delta& delta) noexcept {
  optimize_semantic_input native{}; bool located{};
  for (size_t i=0;i<context.owner().region_count();++i) {
    const auto owner=context.owner().region(i).handle;
    if (owner==context.subject().handle) { located=true; break; }
    native.predecessor=owner;
  }
  if (!located) { delta.fail("command owner is not in source order",context.subject().source); return; }
  const ckit::grammar::input_binding inputs[]{{context.subject().handle,true},{native.predecessor,bool(native.predecessor)}};
  const ckit::grammar::semantic_bindings bindings{inputs,2,{},prepare_optimize_session_command,&native,3};
  const auto status=ckit::grammar::apply(grammar_detail::optimize_session_command_semantics(),bindings,context,delta);
  if (status==ckit::grammar::status::matched && native.execution_ready &&
      !delta.emit(grammar_detail::optimize_execution_policy_key,native.execution,ckit::fact_domain::semantic))
    delta.fail("optimizer execution policy output limit",context.subject().source);
  if (status==ckit::grammar::status::matched && native.scoring_ready &&
      !delta.emit(grammar_detail::optimize_scoring_policy_key,native.scoring,ckit::fact_domain::semantic))
    delta.fail("optimizer scoring policy output limit",context.subject().source);
  if (status!=ckit::grammar::status::matched && status!=ckit::grammar::status::blocked &&
      status!=ckit::grammar::status::native_error)
    delta.fail("optimizer session semantic grammar configuration failure",context.subject().source);
}
struct optimize_drift_semantic_input {
  optimize_semantic_input predecessor{};
  ckit::fact_value policy{};
  bool ready{};
};
bool drift_fanout_plan(const ckit::fact_value& command,const ckit::fact_value& policy,uint64_t count,
    semantic_diagnostics& diagnostics,ckit::span use) noexcept {
  uint64_t slots{},edges{},cells{},candidates{},steps{},ranks{},bytes{};
  const bool parallel=policy.words[11]>1;slots=1;
  const auto capacity=policy.words[14]?policy.words[14]:command.words[4];
  if ((!parallel&&!checked_add(command.words[4],1,slots)) || !checked_mul(slots,policy.words[3],slots) ||
      (!parallel&&(!checked_add(slots,command.words[4],slots)||!checked_add(slots,policy.words[10],slots))) ||
      !checked_mul(slots,4,edges) || edges>uint64_t(__INT64_MAX__) || slots>__SIZE_MAX__/(2*sizeof(uint64_t)) ||
      !checked_mul(count,capacity,cells) || !checked_mul(cells,sizeof(radius_spr_candidate),candidates) ||
      !checked_mul(count,policy.words[3],cells) || !checked_mul(cells,sizeof(radius_spr_walk_step),steps) ||
      !checked_mul(count,policy.words[10],cells) || !checked_mul(cells,sizeof(radius_spr_rank),ranks) ||
      !checked_add(candidates,steps,bytes) || !checked_add(bytes,ranks,bytes) ||
      (policy.words[2]==uint64_t(grammar_detail::optimize_drift_emission::checkpoints) &&
        !checked_add(bytes,4*sizeof(resident_walk_checkpoint_level_report),bytes)) || bytes>__SIZE_MAX__) {
    diagnostics.fail("drift fanout K history/journal plan exceeds supported range",use); return false;
  }
  const auto normal_k=grammar_detail::optimize_move_value(command.words[13])==grammar_detail::optimize_move_policy::all_profitable
    ? command.words[4] : 1;
  uint64_t normal{},drifting{},maximum{};
  const auto endpoint_count=policy.words[2]==uint64_t(grammar_detail::optimize_drift_emission::checkpoints) ? policy.words[3] : 1;
  if (!checked_add(normal_k,1,normal) || !checked_mul(normal,command.words[3],normal) ||
      !checked_add(endpoint_count,policy.words[10],drifting) || !checked_add(drifting,1,drifting) ||
      !checked_mul(drifting,policy.words[8],drifting) || !checked_add(normal,drifting,maximum) ||
      !checked_mul(maximum,count,maximum)) {
    diagnostics.fail("drift fanout progress plan exceeds uint64",use); return false;
  }
  return true;
}
ckit::grammar::native_result prepare_optimize_drift_command(ckit::context& context,
    void* opaque,uint16_t action,const ckit::fact_value* inputs,size_t count,
    ckit::fact_value& value,ckit::diagnostic& problem) noexcept {
  using native_result=ckit::grammar::native_result;
  if (!opaque || action || value.words[0]!=grammar_detail::merger_optimize_drift_begin_kind)
    return native_result::error;
  auto& native=*static_cast<optimize_drift_semantic_input*>(opaque);
  const auto packed=value.words[environment_word];
  // Reuse the old NAME and ten base-number leaves with its unchanged meaning.
  value.words[0]=grammar_detail::merger_optimize_begin_kind;
  const auto base=prepare_optimize_session_command(context,&native.predecessor,0,inputs,count,value,problem);
  value.words[0]=grammar_detail::merger_optimize_drift_begin_kind;
  if (base!=native_result::ready) return base;
  semantic_diagnostics diagnostics{};
  const auto failed=[&]() noexcept {
    problem=diagnostics.problem;
    return diagnostics.blocked && !diagnostics.failed ? native_result::blocked : native_result::error;
  };
  const auto mode=grammar_detail::optimize_sampling_value(value.words[13]);
  if (mode!=grammar_detail::optimize_sampling_mode::minimum &&
      mode!=grammar_detail::optimize_sampling_mode::minimum_uniform &&
      mode!=grammar_detail::optimize_sampling_mode::minimum_ua_free &&
      mode!=grammar_detail::optimize_sampling_mode::minimum_ua_free_uniform) {
    diagnostics.fail("automatic drift requires minimum or minimum_uniform sampling",context.subject().source); return failed();
  }
  auto begin=next_meaningful(context,0,context.token_count());
  auto end=meaningful_end(context,begin,context.token_count());
  if (end>begin && punctuation(context,end-1,";")) end=meaningful_end(context,begin,end-1);
  grammar_detail::optimize_session_command_syntax session{};
  auto status=grammar_detail::recognize_optimize_session_command(context,begin,end,session);
  const ckit::grammar::token_range range{size_t(uint32_t(packed)),size_t(uint32_t(packed>>32)),true};
  if (status!=ckit::grammar::status::matched || session.kind!=value.words[0] ||
      session.drift_range.begin!=range.begin || session.drift_range.end!=range.end) {
    diagnostics.fail("invalid optimizer drift original range",context.subject().source); return failed();
  }
  grammar_detail::optimize_drift_syntax drift{};
  status=grammar_detail::recognize_optimize_drift(context,range,session.outer.wrapper,drift);
  if (status!=ckit::grammar::status::matched) {
    diagnostics.fail(grammar_detail::optimize_drift_signature(),drift.problem); return failed();
  }
  ckit::fact_value policy{}; policy.words[0]=value.words[0];
  policy.words[1]=uint64_t(drift.selection); policy.words[2]=uint64_t(drift.emission);
  policy.words[9]=uint64_t(drift.mode);
  ckit::span anchors[6]{};
  for (size_t i=0;i<6;++i) {
    const auto rule=grammar_detail::optimize_drift_numeric_rule(i,drift.emission);
    const raw_token_range number{drift.expressions[i].begin,drift.expressions[i].end}; uint64_t folded{};
    if (!numeric_expression{context,diagnostics,number,true,value.words[environment_word]}.read(folded)) return failed();
    policy.words[rule.word]=folded; anchors[i]=range_source(context,number);
    if (folded<rule.minimum || folded>rule.maximum) { diagnostics.fail(rule.message,anchors[i]); return failed(); }
  }
  uint64_t window{},identities{},last_id{},slots{},edges{};
  if (!checked_add(value.words[3],policy.words[8],window) ||
      !checked_mul(value.words[11],window,identities) || !checked_add(value.words[7],identities-1,last_id)) {
    diagnostics.fail("START + TOTAL * (STAGES + ATTEMPTS) - 1 exceeds uint64",anchors[5]); return failed();
  }
  if (drift.fanout_range.present) {
    grammar_detail::optimize_drift_fanout_syntax fanout{};
    if (grammar_detail::recognize_optimize_drift_fanout(context,drift.fanout_range,drift.inner.wrapper,fanout)!=ckit::grammar::status::matched) {
      diagnostics.fail(grammar_detail::optimize_drift_fanout_signature(),fanout.problem); return failed();
    }
    for (size_t i=0;i<4;++i) {
      const auto rule=grammar_detail::optimize_drift_fanout_numeric_rule(i);
      const raw_token_range range{fanout.expressions[i].begin,fanout.expressions[i].end}; uint64_t number{};
      if (!numeric_expression{context,diagnostics,range,true,value.words[environment_word]}.read(number)) return failed();
      const auto use=range_source(context,range); policy.words[rule.word]=number;
      if (number<rule.minimum || number>rule.maximum) { diagnostics.fail(rule.message,use); return failed(); }
      if (i>=2 && policy.words[11]>1 && !number) {
        diagnostics.fail(i==2 ? "fanout WORK must be positive when B > 1" : "fanout OUTPUT must be positive when B > 1",use); return failed();
      }
      if (i==3 && policy.words[11]>1) {
        uint64_t bytes{};
        if (!checked_add(policy.words[12],number,bytes) || !checked_mul(bytes,policy.words[11],bytes)) {
          diagnostics.fail("fanout lane LIMIT plan exceeds uint64",use); return failed();
        }
      }
    }
    if(fanout.scan_range.present){grammar_detail::optimize_drift_scan_syntax scan{};
      if(grammar_detail::recognize_optimize_drift_scan(context,fanout.scan_range,fanout.inner.wrapper,scan)!=ckit::grammar::status::matched){
        diagnostics.fail(grammar_detail::optimize_drift_scan_signature(),scan.problem);return failed();}
      const auto rule=grammar_detail::optimize_drift_fanout_numeric_rule(4);
      const raw_token_range range{scan.packet_pairs.begin,scan.packet_pairs.end};uint64_t number{};
      if(!numeric_expression{context,diagnostics,range,true,value.words[environment_word]}.read(number))return failed();
      const auto use=range_source(context,range);policy.words[rule.word]=number;policy.words[15]=uint64_t(scan.sources);
      if((number||policy.words[15])&&policy.words[11]==1){diagnostics.fail("scan opt-ins require B2..4",use);return failed();}
      if(number&&drift.selection!=grammar_detail::optimize_drift_selection::uniform){
        diagnostics.fail("bounded scan packets require uniform WALK",use);return failed();}
    }
    const raw_token_range k_range{fanout.expressions[0].begin,fanout.expressions[0].end};
    if(!drift_fanout_plan(value,policy,1,diagnostics,range_source(context,k_range)))return failed();
  }
  const bool parallel=policy.words[11]>1;slots=1;
  if((!parallel&&!checked_add(value.words[4],1,slots))||!checked_mul(slots,policy.words[3],slots)||
      (drift.mode==grammar_detail::optimize_drift_mode::walk_fanout&&!parallel&&
        (!checked_add(slots,value.words[4],slots)||!checked_add(slots,1,slots)))||
      !checked_mul(slots,4,edges)||edges>uint64_t(__INT64_MAX__)||slots>__SIZE_MAX__/(2*sizeof(uint64_t))){
    diagnostics.fail("drift walk/fanout history exceeds supported range",anchors[5]);return failed();}
  if (session.count_range.present) {
    const auto rule=grammar_detail::optimize_session_count_numeric_rule();
    const raw_token_range number{session.count_range.begin,session.count_range.end}; uint64_t folded{};
    if (!numeric_expression{context,diagnostics,number,true,value.words[environment_word]}.read(folded)) return failed();
    const auto use=range_source(context,number);
    if (folded<rule.minimum || folded>rule.maximum) { diagnostics.fail(rule.message,use); return failed(); }
    if (!checked_mul(value.words[11],window,identities) || !checked_mul(identities,folded,identities) ||
        !checked_add(value.words[7],identities-1,last_id)) {
      diagnostics.fail("START + TOTAL * (STAGES + ATTEMPTS) * COUNT - 1 exceeds uint64",use); return failed();
    }
    value.words[rule.word]=folded;
    if (policy.words[10] && !drift_fanout_plan(value,policy,folded,diagnostics,use)) return failed();
  }
  native.policy=policy; native.ready=true; return native_result::ready;
}
void resolve_optimize_drift_command(ckit::context& context,ckit::delta& delta) noexcept {
  optimize_drift_semantic_input native{}; bool located{};
  for (size_t i=0;i<context.owner().region_count();++i) {
    const auto owner=context.owner().region(i).handle;
    if (owner==context.subject().handle) { located=true; break; }
    native.predecessor.predecessor=owner;
  }
  if (!located) { delta.fail("command owner is not in source order",context.subject().source); return; }
  const ckit::grammar::input_binding inputs[]{{context.subject().handle,true},
    {native.predecessor.predecessor,bool(native.predecessor.predecessor)}};
  const ckit::grammar::semantic_bindings bindings{inputs,2,{},prepare_optimize_drift_command,&native,1};
  const auto status=ckit::grammar::apply(grammar_detail::optimize_drift_command_semantics(),bindings,context,delta);
  if (status==ckit::grammar::status::matched) {
    if (!native.ready || !delta.emit(grammar_detail::optimize_drift_policy_key,native.policy,ckit::fact_domain::semantic))
      delta.fail("optimizer drift policy output limit",context.subject().source);
    if (native.predecessor.execution_ready &&
        !delta.emit(grammar_detail::optimize_execution_policy_key,native.predecessor.execution,ckit::fact_domain::semantic))
      delta.fail("optimizer execution policy output limit",context.subject().source);
    if (native.predecessor.scoring_ready &&
        !delta.emit(grammar_detail::optimize_scoring_policy_key,native.predecessor.scoring,ckit::fact_domain::semantic))
      delta.fail("optimizer scoring policy output limit",context.subject().source);
  } else if (status!=ckit::grammar::status::blocked && status!=ckit::grammar::status::native_error)
    delta.fail("optimizer drift semantic grammar configuration failure",context.subject().source);
}
ckit::grammar::native_result prepare_optimize_random_command(ckit::context& context,
    void* opaque,uint16_t action,const ckit::fact_value* inputs,size_t count,
    ckit::fact_value& value,ckit::diagnostic& problem) noexcept {
  using native_result=ckit::grammar::native_result;
  semantic_diagnostics diagnostics{};
  const auto failed=[&]() noexcept {
    problem=diagnostics.problem;
    return diagnostics.blocked && !diagnostics.failed ? native_result::blocked : native_result::error;
  };
  const bool cursor_begin=action==1;
  if (!opaque || !inputs || count!=2 || action>1 ||
      value.words[0]!=(cursor_begin ? grammar_detail::merger_optimize_random_begin_kind : grammar_detail::merger_optimize_random_kind) ||
      value.words[13]>uint64_t(grammar_detail::optimize_sampling_mode::minimum_ua_free_uniform) ||
      value.words[5] || value.words[list_name_count_word]!=1) {
    diagnostics.fail("invalid random optimizer native grammar binding",context.subject().source); return failed();
  }
  const auto predecessor=static_cast<predecessor_semantic_input*>(opaque)->predecessor;
  const auto environment=!predecessor ? 0 : command_kind(inputs[1].words[0])==command_kind::constant
    ? pack_owner(predecessor) : inputs[1].words[environment_word];
  value.words[environment_word]=environment;
  const auto source=context.bytes(); const auto begin=value.words[1],end=value.words[2];
  if (begin>end || end>source.size || end-begin>63) {
    diagnostics.fail("object name exceeds 63 bytes",context.subject().source); return failed();
  }
  char name[64]{}; memcpy(name,source.data+size_t(begin),size_t(end-begin));
  if (!valid_name(name)) {
    diagnostics.fail("invalid object identifier",{context.subject().source.begin+size_t(begin),context.subject().source.begin+size_t(end)});
    return failed();
  }
  for (size_t i=0;i<9;++i) {
    const auto rule=cursor_begin ? grammar_detail::optimize_random_begin_numeric_rule(i) : grammar_detail::optimize_random_numeric_rule(i);
    const auto packed=value.words[rule.word];
    const raw_token_range range{size_t(uint32_t(packed)),size_t(uint32_t(packed>>32))}; uint64_t number{};
    if (!numeric_expression{context,diagnostics,range,true,environment}.read(number)) return failed();
    value.words[rule.word]=number; const auto use=range_source(context,range);
    if (number<rule.minimum || number>rule.maximum) { diagnostics.fail(rule.message,use); return failed(); }
    if (i==7) {
      uint64_t stride{},identities{},last{};
      if (!checked_add(number,1,stride) || !checked_mul(stride,value.words[11],identities) ||
          !checked_add(value.words[8],identities-1,last)) {
        diagnostics.fail(cursor_begin ? "START + TOTAL * (ALTERNATIVES + 1) - 1 exceeds uint64"
          : "START + ITERATIONS * (ALTERNATIVES + 1) - 1 exceeds uint64",use); return failed();
      }
    }
    if (cursor_begin && i==8) {
      uint64_t attempts{};
      if (!checked_mul(value.words[11],number,attempts)) {
        diagnostics.fail("TOTAL * TOTAL_ATTEMPTS exceeds uint64",use); return failed();
      }
    }
  }
  return native_result::ready;
}
void resolve_optimize_random_command(ckit::context& context,ckit::delta& delta) noexcept {
  predecessor_semantic_input native{}; bool located{};
  for (size_t i=0;i<context.owner().region_count();++i) {
    const auto owner=context.owner().region(i).handle;
    if (owner==context.subject().handle) { located=true; break; }
    native.predecessor=owner;
  }
  if (!located) { delta.fail("command owner is not in source order",context.subject().source); return; }
  const ckit::grammar::input_binding inputs[]{{context.subject().handle,true},{native.predecessor,bool(native.predecessor)}};
  const ckit::grammar::semantic_bindings bindings{inputs,2,{},prepare_optimize_random_command,&native,2};
  const auto syntax=context.read(syntax_key);
  const bool begin=syntax.value.words[0]==grammar_detail::merger_optimize_random_begin_kind;
  const auto& meaning=begin ? grammar_detail::optimize_random_begin_command_semantics() : grammar_detail::optimize_random_command_semantics();
  const auto status=ckit::grammar::apply(meaning,bindings,context,delta);
  if (status!=ckit::grammar::status::matched && status!=ckit::grammar::status::blocked &&
      status!=ckit::grammar::status::native_error)
    delta.fail("random optimizer semantic grammar configuration failure",context.subject().source);
}
ckit::grammar::native_result prepare_optimize_command(ckit::context& context,
    void* opaque,uint16_t action,const ckit::fact_value* inputs,size_t count,
    ckit::fact_value& value,ckit::diagnostic& problem) noexcept {
  using native_result=ckit::grammar::native_result;
  semantic_diagnostics diagnostics{};
  const auto failed=[&]() noexcept {
    problem=diagnostics.problem;
    return diagnostics.blocked && !diagnostics.failed ? native_result::blocked : native_result::error;
  };
  if (!opaque || !inputs || count!=2 || action || value.words[0]!=grammar_detail::merger_optimize_kind ||
      uint64_t(grammar_detail::optimize_sampling_value(value.words[13]))>uint64_t(grammar_detail::optimize_sampling_mode::minimum_ua_free_uniform) ||
      value.words[list_name_count_word]!=1) {
    diagnostics.fail("invalid optimizer native grammar binding",context.subject().source); return failed();
  }
  auto& native=*static_cast<optimize_semantic_input*>(opaque);
  const auto predecessor=native.predecessor;
  const auto environment=!predecessor ? 0 : command_kind(inputs[1].words[0])==command_kind::constant
    ? pack_owner(predecessor) : inputs[1].words[environment_word];
  value.words[environment_word]=environment;
  const auto source=context.bytes(); const auto begin=value.words[1],end=value.words[2];
  if (begin>end || end>source.size || end-begin>63) {
    diagnostics.fail("object name exceeds 63 bytes",context.subject().source); return failed();
  }
  char name[64]{}; memcpy(name,source.data+size_t(begin),size_t(end-begin));
  if (!valid_name(name)) {
    diagnostics.fail("invalid object identifier",{context.subject().source.begin+size_t(begin),context.subject().source.begin+size_t(end)});
    return failed();
  }
  for (size_t i=0;i<10;++i) {
    const auto rule=grammar_detail::optimize_numeric_rule(i,grammar_detail::optimize_move_value(value.words[13]));
    const auto packed=value.words[rule.word];
    const raw_token_range range{size_t(uint32_t(packed)),size_t(uint32_t(packed>>32))}; uint64_t number{};
    if (!numeric_expression{context,diagnostics,range,true,environment}.read(number)) return failed();
    value.words[rule.word]=number;
    const auto use=range_source(context,range);
    if (number<rule.minimum || number>rule.maximum) { diagnostics.fail(rule.message,use); return failed(); }
    if (i==2 && value.words[7]>__UINT64_MAX__-(number-1)) {
      diagnostics.fail("START + COUNT - 1 exceeds uint64 range",use); return failed();
    }
    if (i==7) {
      uint64_t block{},identities{},last{};
      if (!checked_mul(number,value.words[8],block) || !checked_mul(block,value.words[11],identities) ||
          !checked_add(value.words[7],identities-1,last)) {
        diagnostics.fail("START + ITERATIONS * STAGES * COUNT - 1 exceeds uint64",use); return failed();
      }
    }
    if (i==8) {
      uint64_t history{},cells{},candidates{},ranks{},bytes{};
      if (!checked_mul(number,2,history) || history>uint64_t(__INT64_MAX__)/4 ||
          history>__SIZE_MAX__/(2*sizeof(uint64_t)) || !checked_mul(value.words[8],number,cells) ||
          !checked_mul(cells,sizeof(radius_spr_candidate),candidates) ||
          !checked_mul(cells,sizeof(radius_spr_rank),ranks) ||
          !checked_add(candidates,ranks,bytes) || bytes>__SIZE_MAX__) {
        diagnostics.fail("optimizer candidate/journal plan exceeds supported range",use); return failed();
      }
    }
    if (i==9) {
      uint64_t history{},edges{};
      if (!checked_mul(value.words[4],2,history) || !checked_add(history,number,history) ||
          !checked_mul(history,value.words[3],history) || !checked_mul(history,4,edges) ||
          edges>uint64_t(__INT64_MAX__) || history>__SIZE_MAX__/(2*sizeof(uint64_t))) {
        diagnostics.fail("optimizer stable history exceeds supported range",use); return failed();
      }
    }
  }
  return prepare_optimizer_execution(context,native,value,problem);
}
void resolve_optimize_command(ckit::context& context,ckit::delta& delta) noexcept {
  optimize_semantic_input native{}; bool located{};
  for (size_t i=0;i<context.owner().region_count();++i) {
    const auto owner=context.owner().region(i).handle;
    if (owner==context.subject().handle) { located=true; break; }
    native.predecessor=owner;
  }
  if (!located) { delta.fail("command owner is not in source order",context.subject().source); return; }
  const ckit::grammar::input_binding inputs[]{{context.subject().handle,true},{native.predecessor,bool(native.predecessor)}};
  const ckit::grammar::semantic_bindings bindings{inputs,2,{},prepare_optimize_command,&native,1};
  const auto status=ckit::grammar::apply(grammar_detail::optimize_command_semantics(),bindings,context,delta);
  if (status==ckit::grammar::status::matched && native.execution_ready &&
      !delta.emit(grammar_detail::optimize_execution_policy_key,native.execution,ckit::fact_domain::semantic))
    delta.fail("optimizer execution policy output limit",context.subject().source);
  if (status==ckit::grammar::status::matched && native.scoring_ready &&
      !delta.emit(grammar_detail::optimize_scoring_policy_key,native.scoring,ckit::fact_domain::semantic))
    delta.fail("optimizer scoring policy output limit",context.subject().source);
  if (status!=ckit::grammar::status::matched && status!=ckit::grammar::status::blocked &&
      status!=ckit::grammar::status::native_error)
    delta.fail("optimizer semantic grammar configuration failure",context.subject().source);
}
ckit::grammar::native_result prepare_budgeted_command(ckit::context& context,
    void* opaque, uint16_t action, const ckit::fact_value* inputs, size_t count,
    ckit::fact_value& value, ckit::diagnostic& problem) noexcept {
  using native_result = ckit::grammar::native_result;
  semantic_diagnostics diagnostics{};
  const auto failed = [&]() noexcept {
    problem = diagnostics.problem;
    return diagnostics.blocked && !diagnostics.failed ? native_result::blocked : native_result::error;
  };
  const bool weighted = value.words[0] == grammar_detail::merger_walk_weighted_kind;
  const size_t numbers = weighted ? 11 : action == 2 || action == 3 ? 10 : 9;
  if (!opaque || !inputs || count != 2 || action > 4 || weighted != (action == 4) ||
      (!weighted && value.words[numeric_count_word] != numbers) || value.words[list_name_count_word] != 1) {
    diagnostics.fail("invalid budgeted command native grammar binding",context.subject().source); return failed();
  }
  const auto predecessor = static_cast<predecessor_semantic_input*>(opaque)->predecessor;
  const auto environment = !predecessor ? 0
    : command_kind(inputs[1].words[0]) == command_kind::constant
      ? pack_owner(predecessor) : inputs[1].words[environment_word];
  value.words[environment_word] = environment;
  const auto source = context.bytes();
  const auto begin = value.words[1], end = value.words[2];
  const ckit::span name_use{context.subject().source.begin+size_t(begin),context.subject().source.begin+size_t(end)};
  if (begin > end || end > source.size || end-begin > 63) {
    diagnostics.fail("object name exceeds 63 bytes",name_use); return failed();
  }
  char name[64]{}; memcpy(name,source.data+size_t(begin),size_t(end-begin));
  if (!valid_name(name)) { diagnostics.fail("invalid object identifier",name_use); return failed(); }
  ckit::span anchors[11]{};
  for (size_t i = 0; i < numbers; ++i) {
    const auto rule = grammar_detail::budgeted_numeric_rule(value.words[0],i);
    const auto packed = value.words[rule.word];
    const raw_token_range range{size_t(uint32_t(packed)),size_t(uint32_t(packed>>32))};
    uint64_t number{};
    if (!numeric_expression{context,diagnostics,range,true,environment}.read(number)) return failed();
    value.words[rule.word] = number; anchors[i] = range_source(context,range);
    switch (rule.guard) {
      case grammar_detail::budgeted_guard::none: break;
      case grammar_detail::budgeted_guard::count:
        if (number < 1 || number > 4) { diagnostics.fail("COUNT must be 1..4",anchors[i]); return failed(); }
        if (value.words[numeric_word+2] > __UINT64_MAX__-(number-1)) {
          diagnostics.fail("START + COUNT - 1 exceeds uint64 range",anchors[i]); return failed();
        }
        break;
      case grammar_detail::budgeted_guard::radius:
        if (!number) { diagnostics.fail("RADIUS must be positive",anchors[i]); return failed(); }
        break;
      case grammar_detail::budgeted_guard::cap:
        if (!number) { diagnostics.fail("PAIR_CAP must be positive",anchors[i]); return failed(); }
        break;
      case grammar_detail::budgeted_guard::steps:
        if (number < 1 || number > final_walk_step_capacity) { diagnostics.fail("MAX_STEPS must be 1..64",anchors[i]); return failed(); }
        break;
      case grammar_detail::budgeted_guard::checkpoint_steps:
        if (number < 1 || number > 4) { diagnostics.fail("MAX_STEPS must be 1..4",anchors[i]); return failed(); }
        break;
      case grammar_detail::budgeted_guard::moves:
        if (number < 1 || number > radius_spr_rank_capacity) { diagnostics.fail("MAX_MOVES must be 1..50",anchors[i]); return failed(); }
        break;
      case grammar_detail::budgeted_guard::cooling:
        if (number > 1000000) { diagnostics.fail("COOL_PPM must be 0..1000000",anchors[i]); return failed(); }
        break;
    }
  }
  const auto jobs = value.words[numeric_word+3], cap = value.words[numeric_word+5];
  const auto steps = value.words[numeric_word+6];
  if (cap == __UINT64_MAX__ || cap > __SIZE_MAX__/sizeof(radius_spr_candidate)/jobs) {
    diagnostics.fail("PAIR_CAP + 1 or candidate span exceeds supported range",anchors[5]); return failed();
  }
  if (steps > __SIZE_MAX__/sizeof(radius_spr_walk_step)/jobs ||
      steps > (uint64_t(__INT64_MAX__)/4)/(cap+1) ||
      steps > (__SIZE_MAX__/(2*sizeof(uint64_t)))/(cap+1)) {
    diagnostics.fail("MAX_STEPS journal/history span exceeds supported range",anchors[6]); return failed();
  }
  const auto candidate_bytes = cap*jobs*sizeof(radius_spr_candidate);
  const auto step_bytes = steps*jobs*sizeof(radius_spr_walk_step);
  if (candidate_bytes > __SIZE_MAX__-step_bytes) {
    diagnostics.fail("combined candidate/step journal span exceeds supported range",anchors[6]); return failed();
  }
  if (action == 1 && candidate_bytes+step_bytes >
      __SIZE_MAX__-sizeof(resident_walk_checkpoint_level_report[4])) {
    diagnostics.fail("checkpoint journal/copied-report plan overflows",anchors[6]); return failed();
  }
  if (action == 2 || action == 3) {
    const auto moves = value.words[13];
    const auto history = steps*(cap+1);
    const auto history_limit = uint64_t(__INT64_MAX__)/4;
    const auto map_limit = __SIZE_MAX__/(2*sizeof(uint64_t));
    if (cap > history_limit-history || moves > history_limit-history-cap ||
        cap > map_limit-history || moves > map_limit-history-cap) {
      diagnostics.fail("walk/fanout total history span exceeds supported range",anchors[9]); return failed();
    }
    if (moves > __SIZE_MAX__/sizeof(radius_spr_rank)/jobs ||
        moves*jobs*sizeof(radius_spr_rank) > __SIZE_MAX__-candidate_bytes-step_bytes) {
      diagnostics.fail("combined candidate/step/rank journal span exceeds supported range",anchors[9]); return failed();
    }
    if (action == 3 && candidate_bytes+step_bytes+moves*jobs*sizeof(radius_spr_rank) >
        __SIZE_MAX__-sizeof(resident_walk_checkpoint_level_report[4])) {
      diagnostics.fail("checkpoint journal/copied-report plan overflows",anchors[9]); return failed();
    }
  }
  return native_result::ready;
}
void resolve_budgeted_command(ckit::context& context, ckit::delta& delta, uint64_t kind) noexcept {
  predecessor_semantic_input native{};
  bool located{};
  for (size_t i = 0; i < context.owner().region_count(); ++i) {
    const auto owner = context.owner().region(i).handle;
    if (owner == context.subject().handle) { located = true; break; }
    native.predecessor = owner;
  }
  if (!located) { delta.fail("command owner is not in source order",context.subject().source); return; }
  const ckit::grammar::input_binding inputs[]{
    {context.subject().handle,true},{native.predecessor,bool(native.predecessor)}
  };
  const ckit::grammar::semantic_bindings bindings{inputs,2,{},prepare_budgeted_command,&native,5};
  const auto result = ckit::grammar::apply(grammar_detail::budgeted_command_semantics(kind),bindings,context,delta);
  if (result != ckit::grammar::status::matched && result != ckit::grammar::status::blocked &&
      result != ckit::grammar::status::native_error)
    delta.fail("budgeted command semantic grammar configuration failure",context.subject().source);
}
ckit::grammar::native_result prepare_remaining_command(ckit::context& context,
    void* opaque, uint16_t action, const ckit::fact_value* inputs, size_t count,
    ckit::fact_value& value, ckit::diagnostic& problem) noexcept {
  using native_result = ckit::grammar::native_result;
  semantic_diagnostics diagnostics{};
  const auto failed = [&]() noexcept {
    problem = diagnostics.problem;
    return diagnostics.blocked && !diagnostics.failed ? native_result::blocked : native_result::error;
  };
  if (!opaque || !inputs || count != 2 || action > uint16_t(grammar_detail::remaining_action::merge_clades_into)) {
    diagnostics.fail("invalid remaining command native grammar binding",context.subject().source); return failed();
  }
  const auto policy = grammar_detail::remaining_command_policy(action);
  const auto names = policy.names ? uint64_t(policy.names) : value.words[list_name_count_word];
  const auto numbers = policy.numbers ? uint64_t(policy.numbers) : names-policy.numbers_from_names;
  if (!names || names > 5 || !numbers || numbers > 7 || names < policy.numbers_from_names) {
    diagnostics.fail("invalid remaining command semantic layout",context.subject().source); return failed();
  }
  const auto predecessor = static_cast<predecessor_semantic_input*>(opaque)->predecessor;
  const auto environment = !predecessor ? 0
    : command_kind(inputs[1].words[0]) == command_kind::constant
      ? pack_owner(predecessor) : inputs[1].words[environment_word];
  value.words[environment_word] = environment;
  const auto source = context.bytes();
  // Meaning checks ALL names first; this deliberately differs from original-
  // argument-order lexical/NO-FOLD syntax checks above.
  for (size_t i = 0; i < size_t(names); ++i) {
    const auto begin = value.words[1+2*i], end = value.words[2+2*i];
    if (begin > end || end > source.size || end-begin > 63) {
      diagnostics.fail("object name exceeds 63 bytes"); return failed();
    }
    const ckit::span use{context.subject().source.begin+size_t(begin),context.subject().source.begin+size_t(end)};
    char name[64]{}; memcpy(name,source.data+size_t(begin),size_t(end-begin));
    if (!valid_name(name)) { diagnostics.fail("invalid object identifier",use); return failed(); }
    if (policy.prefix && !i && end-begin > 61) { diagnostics.fail("PREFIX exceeds 61 bytes",use); return failed(); }
  }
  for (size_t i = 0; i < size_t(numbers); ++i) {
    const auto packed = value.words[policy.number_word+i];
    const raw_token_range range{size_t(uint32_t(packed)),size_t(uint32_t(packed>>32))};
    uint64_t number{};
    if (!numeric_expression{context,diagnostics,range,true,environment}.read(number)) return failed();
    value.words[policy.number_word+i] = number;
    const auto constraint = grammar_detail::remaining_numeric_constraint(action,i);
    bool rejected{};
    switch (constraint.kind) {
      case grammar_detail::remaining_guard::none: break;
      case grammar_detail::remaining_guard::range:
        rejected = number < constraint.minimum || number > constraint.maximum; break;
      case grammar_detail::remaining_guard::at_least_prior:
        rejected = number < value.words[policy.number_word+constraint.prior]; break;
      case grammar_detail::remaining_guard::start_names:
        rejected = number > __UINT64_MAX__-(names-constraint.prior); break;
    }
    if (rejected) { diagnostics.fail(constraint.message,range_source(context,range)); return failed(); }
  }
  return native_result::ready;
}
void resolve_remaining_command(ckit::context& context, ckit::delta& delta) noexcept {
  predecessor_semantic_input native{};
  bool located{};
  for (size_t i = 0; i < context.owner().region_count(); ++i) {
    const auto owner = context.owner().region(i).handle;
    if (owner == context.subject().handle) { located = true; break; }
    native.predecessor = owner;
  }
  if (!located) { delta.fail("command owner is not in source order",context.subject().source); return; }
  const ckit::grammar::input_binding inputs[]{
    {context.subject().handle,true},{native.predecessor,bool(native.predecessor)}
  };
  const ckit::grammar::semantic_bindings bindings{inputs,2,{},prepare_remaining_command,&native,6};
  const auto result = ckit::grammar::apply(grammar_detail::remaining_command_semantics(),bindings,context,delta);
  if (result != ckit::grammar::status::matched && result != ckit::grammar::status::blocked &&
      result != ckit::grammar::status::native_error)
    delta.fail("remaining command semantic grammar configuration failure",context.subject().source);
}
ckit::grammar::native_result prepare_constant(ckit::context& context, void* opaque,
    uint16_t action, const ckit::fact_value* inputs, size_t count,
    ckit::fact_value& value, ckit::diagnostic& problem) noexcept {
  using native_result = ckit::grammar::native_result;
  semantic_diagnostics diagnostics{};
  const auto failed = [&]() noexcept {
    problem = diagnostics.problem;
    return diagnostics.blocked && !diagnostics.failed ? native_result::blocked : native_result::error;
  };
  if (!opaque || !inputs || count != 2 || action > 2) {
    diagnostics.fail("invalid constant native grammar binding", context.subject().source);
    return failed();
  }
  const auto predecessor = static_cast<predecessor_semantic_input*>(opaque)->predecessor;
  const uint64_t environment = !predecessor ? 0
    : command_kind(inputs[1].words[0]) == command_kind::constant
      ? pack_owner(predecessor) : inputs[1].words[environment_word];
  value.words[environment_word] = environment;
  value.words[grammar_detail::initializer_word] = 0;
  const auto source = context.bytes();
  const auto begin = value.words[1], end = value.words[2];
  const ckit::span definition{context.subject().source.begin + size_t(begin),
                              context.subject().source.begin + size_t(end)};
  if (begin > end || end > source.size || end - begin > 63) {
    diagnostics.fail("constant name exceeds 63 bytes", definition); return failed();
  }
  char copied_name[64]{}; memcpy(copied_name, source.data + size_t(begin), size_t(end - begin));
  if (!valid_name(copied_name)) {
    diagnostics.fail("invalid object identifier", definition); return failed();
  }
  const ckit::text_view name{source.data + size_t(begin), size_t(end - begin)};
  bool duplicate{}; constant_value ignored{}; size_t declarations{};
  if (!find_constant(context, diagnostics, environment, name, true, duplicate, ignored, declarations)) return failed();
  if (duplicate) { diagnostics.fail("duplicate constant name", definition); return failed(); }
  if (declarations == maximum_constants) {
    diagnostics.fail("submission exceeds 22 constant declarations", definition); return failed();
  }
  constant_value path{}; ckit::span path_use{}; bool has_path{};
  if (action == 0) {
    has_path = true;
    path = {constant_type::path, 0, value.words[path_begin_word],
            value.words[path_end_word], value.words[path_owner_word]};
    path_use = {context.subject().source.begin + size_t(path.begin),
                context.subject().source.begin + size_t(path.end)};
  } else {
    const auto packed = value.words[numeric_word];
    const raw_token_range range{size_t(uint32_t(packed)), size_t(uint32_t(packed >> 32))};
    if (action == 1) {
      // The semantic grammar selected inferred alias type, not uint64 coercion.
      const auto first = context.token_at(range.begin);
      constant_value alias{};
      if (!named_constant(context, diagnostics, environment, context.text(first), first.source, alias)) return failed();
      if (alias.type == constant_type::number) value.words[numeric_word] = alias.number;
      else { has_path = true; path = alias; path_use = first.source; }
    } else {
      uint64_t number{};
      if (!numeric_expression{context, diagnostics, range, true, environment}.read(number)) return failed();
      value.words[numeric_word] = number;
    }
  }
  if (has_path) {
    ckit::text_view text{}; error err{};
    if (!anchored_path(context, diagnostics, path, path_use, text)) return failed();
    if (!decode_path(text, nullptr, err)) { diagnostics.fail(err.message, path_use); return failed(); }
    value.words[path_begin_word] = path.begin;
    value.words[path_end_word] = path.end;
    value.words[path_owner_word] = path.owner;
    value.words[constant_type_word] = uint64_t(constant_type::path);
    value.words[numeric_count_word] = value.words[numeric_word] = 0;
  }
  return native_result::ready;
}
void resolve_constant(ckit::context& context, ckit::delta& delta) noexcept {
  predecessor_semantic_input native{};
  bool located{};
  for (size_t i = 0; i < context.owner().region_count(); ++i) {
    const auto owner = context.owner().region(i).handle;
    if (owner == context.subject().handle) { located = true; break; }
    native.predecessor = owner;
  }
  if (!located) { delta.fail("command owner is not in source order", context.subject().source); return; }
  const ckit::grammar::input_binding inputs[]{
    {context.subject().handle, true}, {native.predecessor, bool(native.predecessor)}
  };
  const ckit::grammar::semantic_bindings bindings{
    inputs, 2, {}, prepare_constant, &native, 3
  };
  const auto status = ckit::grammar::apply(grammar_detail::constant_semantics(), bindings, context, delta);
  if (status != ckit::grammar::status::matched && status != ckit::grammar::status::blocked &&
      status != ckit::grammar::status::native_error)
    delta.fail("constant semantic grammar configuration failure", context.subject().source);
}
ckit::grammar::native_result prepare_resident_command(ckit::context& context,
    void* opaque, uint16_t action, const ckit::fact_value* inputs, size_t count,
    ckit::fact_value& value, ckit::diagnostic& problem) noexcept {
  using native_result = ckit::grammar::native_result;
  const auto fail_names = [&](const char* message, ckit::span source) noexcept {
    problem.source = source;
    snprintf(problem.message, sizeof(problem.message), "%s", message);
    return native_result::error;
  };
  const auto names = value.words[list_name_count_word];
  if (!opaque || !inputs || count != 2 || action > 32 || names < 1 || names > 5 ||
      ((action == 21) != (value.words[0] == grammar_detail::merger_collect_all_kind)) ||
      ((action == 22) != (value.words[0] == grammar_detail::merger_collect_all_rounds_kind)) ||
      ((action == 23 || action == 24 || action == 26 || action == 28 || action == 29 || action == 30 || action == 31 || action == 32) != (value.words[0] == grammar_detail::merger_publish_trimmed_kind)) ||
      ((action == 12 || action == 23 || action == 24) && value.words[grammar_detail::record_objective_word] > 1))
    return fail_names("invalid resident command native grammar binding", context.subject().source);
  const auto predecessor = static_cast<predecessor_semantic_input*>(opaque)->predecessor;
  value.words[environment_word] = !predecessor ? 0
    : command_kind(inputs[1].words[0]) == command_kind::constant
      ? pack_owner(predecessor) : inputs[1].words[environment_word];
  const auto source = context.bytes();
  for (size_t i = 0; i < size_t(names); ++i) {
    const auto begin = value.words[1 + 2 * i], end = value.words[2 + 2 * i];
    if (begin > end || end > source.size || end - begin > 63)
      return fail_names("object name exceeds 63 bytes", context.subject().source);
    char name[64]{};
    memcpy(name, source.data + size_t(begin), size_t(end - begin));
    if (!valid_name(name)) return fail_names("invalid object identifier",
      {context.subject().source.begin + size_t(begin), context.subject().source.begin + size_t(end)});
    if ((action == 12 || action == 13 || action == 14 || action == 15 || action == 25 || action == 27) && !i && end - begin > 61)
      return fail_names("PREFIX exceeds 61 bytes",
        {context.subject().source.begin + size_t(begin), context.subject().source.begin + size_t(end)});
  }
  if (action == 3 || action == 4 || action == 6) {
    const bool plural = action == 4;
    const size_t edges = plural ? size_t(names - 2) : 1;
    const auto word = plural ? grammar_detail::source_edges_word : grammar_detail::source_edge_word;
    for (size_t i = 0; i < edges; ++i) {
      const auto packed = value.words[word + i];
      const auto begin = size_t(uint32_t(packed)), end = size_t(uint32_t(packed >> 32));
      if (begin >= context.token_count() || end != begin + 1)
        return fail_names(action == 3 ? "invalid SOURCE_EDGE literal token range" : "invalid EDGE literal token range", context.subject().source);
      const auto token = context.token_at(begin);
      uint64_t edge{};
      if (token.kind != ckit::token_kind::integer || !unsigned_decimal(context.text(token), edge))
        return fail_names(action == 3 ? "SOURCE_EDGE must be one decimal uint64 literal" : "EDGE must be one decimal uint64 literal", token.source);
      value.words[word + i] = edge;
    }
  }
  if (action == 12 || action == 13 || action == 14 || action == 15 || action == 25) {
    const bool spr = action == 13;
    const bool best = action == 14;
    const bool descent = action == 15;
    const size_t numbers = descent ? 6 : spr || best ? 5 : 3;
    const size_t start_index = spr ? 2 : 1, count_index = spr ? 3 : 2;
    const size_t number_word = action == 25 ? grammar_detail::rf_numeric_word : numeric_word;
    if (value.words[action == 25 ? grammar_detail::rf_numeric_count_word : numeric_count_word] != numbers)
      return fail_names("invalid minimum sampling numeric layout", context.subject().source);
    ckit::span count_source{}, trials_source{}, radius_source{}, epochs_source{};
    const char* literal_errors[]{"SEED must be one decimal uint64 literal",
      "START must be one decimal uint64 literal", "COUNT must be one decimal uint64 literal"};
    const char* spr_literal_errors[]{"SAMPLE_SEED must be one decimal uint64 literal",
      "SPR_SEED must be one decimal uint64 literal", "START must be one decimal uint64 literal",
      "COUNT must be one decimal uint64 literal", "TRIALS must be one decimal uint64 literal"};
    const char* best_literal_errors[]{"SAMPLE_SEED must be one decimal uint64 literal",
      "START must be one decimal uint64 literal", "COUNT must be one decimal uint64 literal",
      "RADIUS must be one decimal uint64 literal", "PAIR_CAP must be one decimal uint64 literal"};
    const char* descent_literal_errors[]{"SAMPLE_SEED must be one decimal uint64 literal",
      "START must be one decimal uint64 literal", "COUNT must be one decimal uint64 literal",
      "RADIUS must be one decimal uint64 literal", "PAIR_CAP must be one decimal uint64 literal",
      "MAX_EPOCHS must be one decimal uint64 literal"};
    for (size_t i = 0; i < numbers; ++i) {
      const auto packed = value.words[number_word + i];
      const auto begin = size_t(uint32_t(packed)), end = size_t(uint32_t(packed >> 32));
      if (begin >= context.token_count() || end != begin + 1)
        return fail_names("invalid minimum sampling literal token range", context.subject().source);
      const auto token = context.token_at(begin);
      uint64_t number{};
      if (token.kind != ckit::token_kind::integer || !unsigned_decimal(context.text(token), number))
        return fail_names(descent ? descent_literal_errors[i] : best ? best_literal_errors[i] : spr ? spr_literal_errors[i] : literal_errors[i], token.source);
      value.words[number_word + i] = number;
      if (i == count_index) count_source = token.source;
      if ((spr || best || descent) && i == 4) trials_source = token.source;
      if ((best || descent) && i == 3) radius_source = token.source;
      if (descent && i == 5) epochs_source = token.source;
    }
    const auto count = value.words[number_word + count_index];
    if (count < 1 || count > 4) return fail_names("COUNT must be 1..4", count_source);
    if (value.words[number_word + start_index] > __UINT64_MAX__ - (count - 1))
      return fail_names("START + COUNT - 1 exceeds uint64 range", count_source);
    if (spr && (value.words[number_word + 4] < 1 || value.words[number_word + 4] > 8))
      return fail_names("TRIALS must be 1..8", trials_source);
    if ((best || descent) && !value.words[number_word + 3]) return fail_names("RADIUS must be positive", radius_source);
    if ((best || descent) && !value.words[number_word + 4]) return fail_names("PAIR_CAP must be positive", trials_source);
    if (descent && !value.words[number_word + 5]) return fail_names("MAX_EPOCHS must be positive", epochs_source);
    if (best) {
      const auto cap = value.words[number_word + 4];
      // Only cap-alone arithmetic belongs to syntax staging. Selected working
      // node/edge slot sums are checked once real minimum views exist.
      if (cap == __UINT64_MAX__ || cap > __SIZE_MAX__ / sizeof(radius_spr_candidate) / count ||
          cap + 1 > uint64_t(__INT64_MAX__) / 4 ||
          cap + 1 > __SIZE_MAX__ / (2 * sizeof(uint64_t)))
        return fail_names("PAIR_CAP + 1 or candidate/slot span exceeds supported range", trials_source);
    }
    if (descent) {
      const auto cap = value.words[number_word + 4], epochs = value.words[number_word + 5];
      // Full history is retained across epochs; journals are ONE reused pair
      // span plus one copied report per epoch. Real initial slots are resident facts.
      if (cap == __UINT64_MAX__ || cap > __SIZE_MAX__ / sizeof(radius_spr_candidate) / count)
        return fail_names("PAIR_CAP + 1 or candidate span exceeds supported range", trials_source);
      if (epochs > __SIZE_MAX__ / sizeof(radius_spr_report) / count ||
          epochs > (uint64_t(__INT64_MAX__) / 4) / (cap + 1) ||
          epochs > (__SIZE_MAX__ / (2 * sizeof(uint64_t))) / (cap + 1))
        return fail_names("MAX_EPOCHS journal/history span exceeds supported range", epochs_source);
      const auto candidate_bytes = cap * count * sizeof(radius_spr_candidate);
      const auto epoch_bytes = epochs * count * sizeof(radius_spr_report);
      if (candidate_bytes > __SIZE_MAX__ - epoch_bytes)
        return fail_names("combined candidate/epoch journal span exceeds supported range", epochs_source);
    }
  }
  if (action == 16) {
    if (value.words[numeric_count_word] != 6)
      return fail_names("invalid minimum feedback numeric layout", context.subject().source);
    ckit::span anchors[6]{};
    const char* messages[]{"SAMPLE_SEED must be one decimal uint64 literal",
      "COUNT must be one decimal uint64 literal", "RADIUS must be one decimal uint64 literal",
      "PAIR_CAP must be one decimal uint64 literal", "MAX_EPOCHS must be one decimal uint64 literal",
      "ROUNDS must be one decimal uint64 literal"};
    for (size_t i = 0; i < 6; ++i) {
      const auto packed = value.words[numeric_word + i];
      const auto begin = size_t(uint32_t(packed)), end = size_t(uint32_t(packed >> 32));
      if (begin >= context.token_count() || end != begin + 1)
        return fail_names("invalid minimum feedback literal token range", context.subject().source);
      const auto token = context.token_at(begin); uint64_t number{};
      if (token.kind != ckit::token_kind::integer || !unsigned_decimal(context.text(token), number))
        return fail_names(messages[i], token.source);
      value.words[numeric_word + i] = number; anchors[i] = token.source;
    }
    const auto count = value.words[numeric_word + 1], radius = value.words[numeric_word + 2];
    const auto cap = value.words[numeric_word + 3], epochs = value.words[numeric_word + 4];
    const auto rounds = value.words[numeric_word + 5];
    if (count < 1 || count > 4) return fail_names("COUNT must be 1..4", anchors[1]);
    if (!radius) return fail_names("RADIUS must be positive", anchors[2]);
    if (!cap) return fail_names("PAIR_CAP must be positive", anchors[3]);
    if (!epochs) return fail_names("MAX_EPOCHS must be positive", anchors[4]);
    if (rounds < 1 || rounds > 2) return fail_names("ROUNDS must be 1..2", anchors[5]);
    if (rounds > __UINT64_MAX__ / count)
      return fail_names("round * COUNT + row exceeds uint64 range", anchors[5]);
    // Owners retire each round: plan the full per-round history and both
    // reused journals, never multiply their live storage by ROUNDS.
    if (cap == __UINT64_MAX__ || cap > __SIZE_MAX__ / sizeof(radius_spr_candidate) / count)
      return fail_names("PAIR_CAP + 1 or candidate span exceeds supported range", anchors[3]);
    if (epochs > __SIZE_MAX__ / sizeof(radius_spr_report) / count ||
        epochs > (uint64_t(__INT64_MAX__) / 4) / (cap + 1) ||
        epochs > (__SIZE_MAX__ / (2 * sizeof(uint64_t))) / (cap + 1))
      return fail_names("MAX_EPOCHS journal/history span exceeds supported range", anchors[4]);
    const auto candidates = cap * count * sizeof(radius_spr_candidate);
    const auto epoch_reports = epochs * count * sizeof(radius_spr_report);
    if (candidates > __SIZE_MAX__ - epoch_reports)
      return fail_names("combined candidate/epoch journal span exceeds supported range", anchors[4]);
  }
  if (action == 17) {
    if (value.words[numeric_count_word] != 6)
      return fail_names("invalid minimum collect numeric layout", context.subject().source);
    ckit::span anchors[6]{};
    const char* messages[]{"SEED must be one decimal uint64 literal",
      "COUNT must be one decimal uint64 literal", "RADIUS must be one decimal uint64 literal",
      "PAIR_CAP must be one decimal uint64 literal", "MAX_MOVES must be one decimal uint64 literal",
      "ROUNDS must be one decimal uint64 literal"};
    for (size_t i = 0; i < 6; ++i) {
      const auto packed = value.words[numeric_word + i];
      const auto begin = size_t(uint32_t(packed)), end = size_t(uint32_t(packed >> 32));
      if (begin >= context.token_count() || end != begin + 1)
        return fail_names("invalid minimum collect literal token range", context.subject().source);
      const auto token = context.token_at(begin); uint64_t number{};
      if (token.kind != ckit::token_kind::integer || !unsigned_decimal(context.text(token), number))
        return fail_names(messages[i], token.source);
      value.words[numeric_word + i] = number; anchors[i] = token.source;
    }
    const auto count = value.words[numeric_word + 1], radius = value.words[numeric_word + 2];
    const auto cap = value.words[numeric_word + 3], moves = value.words[numeric_word + 4];
    const auto rounds = value.words[numeric_word + 5];
    if (count < 1 || count > 4) return fail_names("COUNT must be 1..4", anchors[1]);
    if (!radius) return fail_names("RADIUS must be positive", anchors[2]);
    if (!cap) return fail_names("PAIR_CAP must be positive", anchors[3]);
    if (moves < 1 || moves > 4) return fail_names("MAX_MOVES must be 1..4", anchors[4]);
    if (rounds < 1 || rounds > 2) return fail_names("ROUNDS must be 1..2", anchors[5]);
    if (rounds > __UINT64_MAX__ / count)
      return fail_names("round * COUNT + row exceeds uint64 range", anchors[5]);
    if (cap > __UINT64_MAX__ - moves ||
        cap > __SIZE_MAX__ / sizeof(radius_spr_candidate) / count ||
        moves > __SIZE_MAX__ / sizeof(radius_spr_rank) / count)
      return fail_names("PAIR_CAP + MAX_MOVES or journal span exceeds supported range", anchors[3]);
    const auto history = cap + moves;
    if (history > uint64_t(__INT64_MAX__) / 4 || history > __SIZE_MAX__ / (2 * sizeof(uint64_t)))
      return fail_names("PAIR_CAP + MAX_MOVES history exceeds supported range", anchors[3]);
    const auto candidates = cap * count * sizeof(radius_spr_candidate);
    const auto ranks = moves * count * sizeof(radius_spr_rank);
    if (candidates > __SIZE_MAX__ - ranks)
      return fail_names("combined candidate/rank journal span exceeds supported range", anchors[3]);
  }
  if (action == 18 || action == 19) {
    if (value.words[numeric_count_word] != 6)
      return fail_names("invalid retained collect numeric layout", context.subject().source);
    ckit::span anchors[6]{};
    const char* messages[]{"SEED must be one decimal uint64 literal",
      "START must be one decimal uint64 literal", "COUNT must be one decimal uint64 literal",
      "RADIUS must be one decimal uint64 literal", "PAIR_CAP must be one decimal uint64 literal",
      "MAX_MOVES must be one decimal uint64 literal"};
    for (size_t i = 0; i < 6; ++i) {
      const auto packed = value.words[numeric_word + i];
      const auto begin = size_t(uint32_t(packed)), end = size_t(uint32_t(packed >> 32));
      if (begin >= context.token_count() || end != begin + 1)
        return fail_names("invalid retained collect literal token range", context.subject().source);
      const auto token = context.token_at(begin); uint64_t number{};
      if (token.kind != ckit::token_kind::integer || !unsigned_decimal(context.text(token), number))
        return fail_names(messages[i], token.source);
      value.words[numeric_word + i] = number; anchors[i] = token.source;
    }
    const auto start = value.words[numeric_word + 1], count = value.words[numeric_word + 2];
    const auto radius = value.words[numeric_word + 3], cap = value.words[numeric_word + 4];
    const auto moves = value.words[numeric_word + 5];
    if (count < 1 || count > 4) return fail_names("COUNT must be 1..4", anchors[2]);
    if (start > __UINT64_MAX__ - (count - 1))
      return fail_names("START + COUNT - 1 exceeds uint64 range", anchors[2]);
    if (!radius) return fail_names("RADIUS must be positive", anchors[3]);
    if (!cap) return fail_names("PAIR_CAP must be positive", anchors[4]);
    if (moves < 1 || moves > 4) return fail_names("MAX_MOVES must be 1..4", anchors[5]);
    if (cap > __UINT64_MAX__ - moves ||
        cap > __SIZE_MAX__ / sizeof(radius_spr_candidate) / count ||
        moves > __SIZE_MAX__ / sizeof(radius_spr_rank) / count)
      return fail_names("PAIR_CAP + MAX_MOVES or journal span exceeds supported range", anchors[4]);
    const auto history = cap + moves;
    if (history > uint64_t(__INT64_MAX__) / 4 || history > __SIZE_MAX__ / (2 * sizeof(uint64_t)))
      return fail_names("PAIR_CAP + MAX_MOVES history exceeds supported range", anchors[4]);
    const auto candidates = cap * count * sizeof(radius_spr_candidate);
    const auto ranks = moves * count * sizeof(radius_spr_rank);
    if (candidates > __SIZE_MAX__ - ranks)
      return fail_names("combined candidate/rank journal span exceeds supported range", anchors[4]);
  }
  if (action == 20) {
    if (value.words[numeric_count_word] != 7)
      return fail_names("invalid retained walk numeric layout", context.subject().source);
    ckit::span anchors[7]{};
    const char* messages[]{"SAMPLE_SEED must be one decimal uint64 literal",
      "MOVE_SEED must be one decimal uint64 literal", "START must be one decimal uint64 literal",
      "COUNT must be one decimal uint64 literal", "RADIUS must be one decimal uint64 literal",
      "PAIR_CAP must be one decimal uint64 literal", "MAX_STEPS must be one decimal uint64 literal"};
    for (size_t i = 0; i < 7; ++i) {
      const auto packed = value.words[numeric_word + i];
      const auto begin = size_t(uint32_t(packed)), end = size_t(uint32_t(packed >> 32));
      if (begin >= context.token_count() || end != begin + 1)
        return fail_names("invalid retained walk literal token range", context.subject().source);
      const auto token = context.token_at(begin); uint64_t number{};
      if (token.kind != ckit::token_kind::integer || !unsigned_decimal(context.text(token), number))
        return fail_names(messages[i], token.source);
      value.words[numeric_word + i] = number; anchors[i] = token.source;
    }
    const auto start = value.words[numeric_word + 2], count = value.words[numeric_word + 3];
    const auto radius = value.words[numeric_word + 4], cap = value.words[numeric_word + 5];
    const auto steps = value.words[numeric_word + 6];
    if (count < 1 || count > 4) return fail_names("COUNT must be 1..4", anchors[3]);
    if (start > __UINT64_MAX__ - (count - 1))
      return fail_names("START + COUNT - 1 exceeds uint64 range", anchors[3]);
    if (!radius) return fail_names("RADIUS must be positive", anchors[4]);
    if (!cap) return fail_names("PAIR_CAP must be positive", anchors[5]);
    if (steps < 1 || steps > final_walk_step_capacity) return fail_names("MAX_STEPS must be 1..64", anchors[6]);
    // A reused full candidate journal and copied per-step records have separate
    // live spans. Stable history grows at every scan, not just committed moves.
    if (cap == __UINT64_MAX__ || cap > __SIZE_MAX__ / sizeof(radius_spr_candidate) / count)
      return fail_names("PAIR_CAP + 1 or candidate span exceeds supported range", anchors[5]);
    if (steps > __SIZE_MAX__ / sizeof(radius_spr_walk_step) / count ||
        steps > (uint64_t(__INT64_MAX__) / 4) / (cap + 1) ||
        steps > (__SIZE_MAX__ / (2 * sizeof(uint64_t))) / (cap + 1))
      return fail_names("MAX_STEPS journal/history span exceeds supported range", anchors[6]);
    const auto candidates = cap * count * sizeof(radius_spr_candidate);
    const auto reports = steps * count * sizeof(radius_spr_walk_step);
    if (candidates > __SIZE_MAX__ - reports)
      return fail_names("combined candidate/step journal span exceeds supported range", anchors[6]);
  }
  if (action == 21 || action == 22) {
    const size_t numbers = action == 22 ? 7 : 5;
    if (names != 1 || value.words[numeric_count_word] != numbers)
      return fail_names("invalid ALL collection numeric layout",context.subject().source);
    semantic_diagnostics diagnostics{};
    ckit::span anchors[7]{};
    for (size_t i = 0; i < numbers; ++i) {
      const auto packed = value.words[numeric_word+i];
      const raw_token_range range{size_t(uint32_t(packed)),size_t(uint32_t(packed>>32))};
      uint64_t number{};
      if (!numeric_expression{context,diagnostics,range,true,value.words[environment_word]}.read(number)) {
        problem = diagnostics.problem;
        return diagnostics.blocked && !diagnostics.failed ? native_result::blocked : native_result::error;
      }
      value.words[numeric_word+i] = number; anchors[i] = range_source(context,range);
      if (i == 2) {
        if (number < 1 || number > 4) return fail_names("COUNT must be 1..4",anchors[i]);
        if (value.words[numeric_word+1] > __UINT64_MAX__-(number-1))
          return fail_names("START + COUNT - 1 exceeds uint64 range",anchors[i]);
      }
      if (i == 3 && !number) return fail_names("RADIUS must be positive",anchors[i]);
      if (i == 4 && !number) return fail_names("PAIR_CAP must be positive",anchors[i]);
      if (i == 4) {
        const auto count_rows = value.words[numeric_word+2], cap = number;
        uint64_t history{}, cells{}, candidates{}, ranks{}, bytes{};
        if (!checked_mul(cap,2,history) || history > uint64_t(__INT64_MAX__)/4 ||
            history > __SIZE_MAX__/(2*sizeof(uint64_t)) ||
            !checked_mul(count_rows,cap,cells) ||
            !checked_mul(cells,sizeof(radius_spr_candidate),candidates) ||
            !checked_mul(cells,sizeof(radius_spr_rank),ranks) ||
            !checked_add(candidates,ranks,bytes) || bytes > __SIZE_MAX__)
          return fail_names("ALL collection history/journal plan exceeds supported range",anchors[i]);
      }
      if (i == 5) {
        if (number < 1 || number > 4) return fail_names("ROUNDS must be 1..4",anchors[i]);
        uint64_t logical_count{}, last_id{};
        if (!checked_mul(value.words[numeric_word+2],number,logical_count) ||
            !checked_add(value.words[numeric_word+1],logical_count-1,last_id))
          return fail_names("START + ROUNDS * COUNT - 1 exceeds uint64 range",anchors[i]);
      }
      if (i == 6 && (number < 1 || number > 4)) return fail_names("PATIENCE must be 1..4",anchors[i]);
    }
  }
  if (action == 23) {
    if (names != 2 || value.words[numeric_count_word] != 1)
      return fail_names("invalid trimmed publication numeric layout",context.subject().source);
    const auto packed = value.words[numeric_word];
    const raw_token_range range{size_t(uint32_t(packed)),size_t(uint32_t(packed>>32))};
    semantic_diagnostics diagnostics{}; uint64_t bytes{};
    if (!numeric_expression{context,diagnostics,range,true,value.words[environment_word]}.read(bytes)) {
      problem = diagnostics.problem;
      return diagnostics.blocked && !diagnostics.failed ? native_result::blocked : native_result::error;
    }
    if (!bytes) return fail_names("SOURCE_BYTES must be positive",range_source(context,range));
    value.words[numeric_word] = bytes;
  }
  if (action == 24 && (names != 2 || value.words[numeric_count_word] ||
      value.words[grammar_detail::record_objective_word] != 1))
    return fail_names("invalid maximum trim command layout",context.subject().source);
  if ((action == 25 || action == 26) && (names != 3 || value.words[grammar_detail::record_objective_word] < 2 ||
      value.words[grammar_detail::record_objective_word] > 3))
    return fail_names("invalid separate-reference RF command layout",context.subject().source);
  if(action==27){
    const auto numbers=value.words[numeric_count_word];
    if(names!=2||value.words[grammar_detail::record_objective_word]!=4||(numbers!=4&&numbers!=5))
      return fail_names("invalid diverse sampling command layout",context.subject().source);
    ckit::span anchors[5]{};const char* messages[]{"SEED must be one decimal uint64 literal","START must be one decimal uint64 literal",
      "POOL must be one decimal uint64 literal","COUNT must be one decimal uint64 literal","KEEP must be one decimal uint64 literal"};
    for(size_t i=0;i<size_t(numbers);++i){const auto packed=value.words[numeric_word+i];
      const auto begin=size_t(uint32_t(packed)),end=size_t(uint32_t(packed>>32));uint64_t number{};
      if(begin>=context.token_count()||end!=begin+1)return fail_names("invalid diverse literal token range",context.subject().source);
      const auto token=context.token_at(begin);if(token.kind!=ckit::token_kind::integer||!unsigned_decimal(context.text(token),number))
        return fail_names(messages[i],token.source);
      value.words[numeric_word+i]=number;anchors[i]=token.source;
    }
    const auto pool=value.words[numeric_word+2],requested=value.words[numeric_word+3];
    if(requested<1||requested>4)return fail_names("COUNT must be 1..4",anchors[3]);
    if(pool<requested)return fail_names("POOL must be at least COUNT",anchors[2]);
    if(value.words[numeric_word+1]>__UINT64_MAX__-(pool-1))return fail_names("START + POOL - 1 exceeds uint64 range",anchors[2]);
    if(numbers==5&&value.words[numeric_word+4]<requested)return fail_names("KEEP must be at least COUNT",anchors[4]);
    if(numbers==4)value.words[numeric_word+4]=0;
  }
  if((action==28||action==29)&&(names!=(action==28?1u:2u)||value.words[numeric_count_word]||
      value.words[grammar_detail::record_objective_word]!=(action==28?4u:5u)))
    return fail_names("invalid global edge penalty command layout",context.subject().source);
  if(action==30){
    if(names!=1||value.words[numeric_count_word]!=2||value.words[grammar_detail::record_objective_word]!=6)
      return fail_names("invalid score histogram command layout",context.subject().source);
    const char* messages[]{"SUPPORT must be one decimal uint64 literal","WORK must be one decimal uint64 literal"};
    for(size_t i=0;i<2;++i){const auto packed=value.words[numeric_word+i];
      const auto begin=size_t(uint32_t(packed)),end=size_t(uint32_t(packed>>32));uint64_t number{};
      if(begin>=context.token_count()||end!=begin+1)return fail_names(messages[i],context.subject().source);
      const auto token=context.token_at(begin);
      if(token.kind!=ckit::token_kind::integer||!unsigned_decimal(context.text(token),number))return fail_names(messages[i],token.source);
      if(!number)return fail_names(i?"WORK must be positive":"SUPPORT must be positive",token.source);
      if(!i&&number>__SIZE_MAX__/sizeof(record_score_count))return fail_names("SUPPORT row span exceeds supported range",token.source);
      value.words[numeric_word+i]=number;
    }
  }
  if(action==32){
    const auto numbers=value.words[numeric_count_word];
    if(names!=2||(numbers!=6&&numbers!=7)||value.words[grammar_detail::record_objective_word]!=8)
      return fail_names("invalid grouped SPR checkpoint layout",context.subject().source);
    const char* messages[]{"RADIUS must be one decimal uint64 literal","CAP must be one decimal uint64 literal",
      "PACKET must be one decimal uint64 literal","PACKETS must be one decimal uint64 literal",
      "COMMITS must be one decimal uint64 literal","ROWS must be one decimal uint64 literal","MS must be one decimal uint64 literal"};
    const char* positive[]{"RADIUS must be positive","CAP must be positive","PACKET must be positive"};
    ckit::span packets_source{};
    for(size_t i=0;i<size_t(numbers);++i){const auto packed=value.words[numeric_word+i];
      const auto begin=size_t(uint32_t(packed)),end=size_t(uint32_t(packed>>32));uint64_t number{};
      if(begin>=context.token_count()||end!=begin+1)return fail_names(messages[i],context.subject().source);
      const auto token=context.token_at(begin);
      if(token.kind!=ckit::token_kind::integer||!unsigned_decimal(context.text(token),number))return fail_names(messages[i],token.source);
      if(i<3&&!number)return fail_names(positive[i],token.source);
      if(i==3)packets_source=token.source;
      if(i==2&&number>__SIZE_MAX__/sizeof(radius_spr_candidate))return fail_names("PACKET span exceeds supported range",token.source);
      if(i==4&&!number)return fail_names("COMMITS must be positive",token.source);
      if(i==4&&number==__UINT64_MAX__)return fail_names("COMMITS exceeds supported growth plan",token.source);
      if(i==5&&number>fitch_support_cache_capacity)return fail_names("ROWS must be 0..16",token.source);
      if(i==6&&!checked_mul(number,1000000,number))return fail_names("MS exceeds supported nanosecond duration",token.source);
      value.words[numeric_word+i]=number;
    }
    if(numbers==6)value.words[numeric_word+6]=0;
    if(!value.words[numeric_word+3]&&!value.words[numeric_word+6])return fail_names("PACKETS must be positive unless MS is positive",packets_source);
  }
  if(action==31){
    const auto numbers=value.words[numeric_count_word];
    if(names!=2||(numbers!=4&&numbers!=5&&numbers!=6)||value.words[grammar_detail::record_objective_word]!=7)
      return fail_names("invalid SPR checkpoint command layout",context.subject().source);
    const char* messages[]{"RADIUS must be one decimal uint64 literal","CAP must be one decimal uint64 literal",
      "PACKET must be one decimal uint64 literal","PACKETS must be one decimal uint64 literal","ROWS must be one decimal uint64 literal",
      "MS must be one decimal uint64 literal"};
    const char* positive[]{"RADIUS must be positive","CAP must be positive","PACKET must be positive","PACKETS must be positive"};
    ckit::span packets_source{};
    for(size_t i=0;i<size_t(numbers);++i){const auto packed=value.words[numeric_word+i];
      const auto begin=size_t(uint32_t(packed)),end=size_t(uint32_t(packed>>32));uint64_t number{};
      if(begin>=context.token_count()||end!=begin+1)return fail_names(messages[i],context.subject().source);
      const auto token=context.token_at(begin);
      if(token.kind!=ckit::token_kind::integer||!unsigned_decimal(context.text(token),number))return fail_names(messages[i],token.source);
      if((i<3||(i==3&&numbers<6))&&!number)return fail_names(positive[i],token.source);
      if(i==3)packets_source=token.source;
      if(i==2&&number>__SIZE_MAX__/sizeof(radius_spr_candidate))return fail_names("PACKET span exceeds supported range",token.source);
      if(i==4&&number>fitch_support_cache_capacity)return fail_names("ROWS must be 0..16",token.source);
      if(i==5&&!checked_mul(number,1000000,number))return fail_names("MS exceeds supported nanosecond duration",token.source);
      value.words[numeric_word+i]=number;
    }
    if(numbers==4)value.words[numeric_word+4]=0;
    if(numbers<6)value.words[numeric_word+5]=0;
    if(!value.words[numeric_word+3]&&!value.words[numeric_word+5])return fail_names("PACKETS must be positive unless MS is positive",packets_source);
  }
  return native_result::ready;
}
void resolve_resident_command(ckit::context& context, ckit::delta& delta) noexcept {
  predecessor_semantic_input native{};
  bool located{};
  for (size_t i = 0; i < context.owner().region_count(); ++i) {
    const auto owner = context.owner().region(i).handle;
    if (owner == context.subject().handle) { located = true; break; }
    native.predecessor = owner;
  }
  if (!located) { delta.fail("command owner is not in source order", context.subject().source); return; }
  const ckit::grammar::input_binding inputs[]{
    {context.subject().handle, true}, {native.predecessor, bool(native.predecessor)}
  };
  const ckit::grammar::semantic_bindings bindings{
    inputs, 2, {}, prepare_resident_command, &native, 33
  };
  const auto status = grammar_detail::apply_resident_command_semantics(bindings, context, delta);
  if (status != ckit::grammar::status::matched && status != ckit::grammar::status::blocked &&
      status != ckit::grammar::status::native_error)
    delta.fail("resident command semantic grammar configuration failure", context.subject().source);
}
void resolve_command(ckit::context& context, ckit::delta& delta, void*) noexcept {
  const auto syntax = context.read(syntax_key);
  if (!syntax.present) { delta.block(); return; }
  auto value = syntax.value;
  const auto kind = command_kind(value.words[0]);
  if (kind == command_kind::constant) { resolve_constant(context, delta); return; }
  if (kind == command_kind::merge_subdags_final_prepared) { resolve_prepared_subdags_command(context,delta); return; }
  if (kind == command_kind::merger_optimize) { resolve_optimize_command(context,delta); return; }
  if (kind == command_kind::merger_optimize_random || kind == command_kind::merger_optimize_random_begin) {
    resolve_optimize_random_command(context,delta); return;
  }
  if (kind == command_kind::merger_optimize_drift_begin) { resolve_optimize_drift_command(context,delta); return; }
  if (kind == command_kind::merger_optimize_begin || kind == command_kind::merger_optimize_step ||
      kind == command_kind::merger_optimize_status) { resolve_optimize_session_command(context,delta); return; }
  if (kind == command_kind::merger_walk_budgeted || kind == command_kind::merger_walk_checkpoints ||
      kind == command_kind::merger_walk_fanout || kind == command_kind::merger_walk_checkpoints_fanout ||
      kind == command_kind::merger_walk_weighted) {
    resolve_budgeted_command(context,delta,uint64_t(kind)); return;
  }
  if (kind == command_kind::spr || kind == command_kind::begin || kind == command_kind::clades ||
      kind == command_kind::merge_clade || kind == command_kind::merge_clades || kind == command_kind::merge_clades_into) {
    resolve_remaining_command(context,delta); return;
  }
  if (kind == command_kind::sample || kind == command_kind::sample_batch ||
      kind == command_kind::extract || kind == command_kind::extract_many) {
    resolve_expression_command(context,delta); return;
  }
  if(kind==command_kind::stats&&value.words[grammar_detail::object_query_word]==uint64_t(grammar_detail::object_query::rs_sampled_search)){
    resolve_expression_command(context,delta,grammar_detail::rs_sampled_search_semantics());return;
  }
  if(kind==command_kind::stats&&value.words[grammar_detail::object_query_word]==uint64_t(grammar_detail::object_query::rs_sampled_search_continue)){
    resolve_expression_command(context,delta,grammar_detail::rs_sampled_search_continue_semantics());return;
  }
  if(kind==command_kind::stats&&value.words[grammar_detail::object_query_word]==uint64_t(grammar_detail::object_query::rs_locus_spr)){
    resolve_expression_command(context,delta,grammar_detail::rs_locus_spr_semantics());return;
  }
  if(kind==command_kind::stats&&grammar_detail::local_domain_query(grammar_detail::object_query(value.words[grammar_detail::object_query_word]))){
    resolve_local_domain_command(context,delta);return;
  }
  if(kind==command_kind::stats&&(value.words[grammar_detail::object_query_word]==uint64_t(grammar_detail::object_query::rs_locus_trajectory)||
      value.words[grammar_detail::object_query_word]==uint64_t(grammar_detail::object_query::rs_part_bank_carrier))){
    resolve_expression_command(context,delta,grammar_detail::rs_locus_trajectory_semantics());return;
  }
  if(kind==command_kind::stats&&value.words[grammar_detail::object_query_word]==uint64_t(grammar_detail::object_query::rs_locus_trajectory_whole)){
    resolve_expression_command(context,delta,grammar_detail::rs_locus_trajectory_whole_semantics());return;
  }
  if(kind==command_kind::stats&&(grammar_detail::rs_locus_search_query(grammar_detail::object_query(value.words[grammar_detail::object_query_word]))||
      grammar_detail::rs_locus_round_query(grammar_detail::object_query(value.words[grammar_detail::object_query_word])))){
    resolve_expression_command(context,delta,grammar_detail::rs_locus_search_semantics());return;
  }
  if(kind==command_kind::stats&&value.words[grammar_detail::object_query_word]==uint64_t(grammar_detail::object_query::rs_scaffold_bounds)){
    resolve_expression_command(context,delta,grammar_detail::rs_scaffold_semantics());return;
  }
  if(kind==command_kind::stats&&value.words[grammar_detail::object_query_word]==uint64_t(grammar_detail::object_query::rs_scaffold_optimize)){
    resolve_expression_command(context,delta,grammar_detail::rs_scaffold_optimize_semantics());return;
  }
  if(kind==command_kind::stats&&value.words[grammar_detail::object_query_word]==uint64_t(grammar_detail::object_query::rs_scaffold_optimize_bnb)){
    resolve_expression_command(context,delta,grammar_detail::rs_scaffold_optimize_bnb_semantics());return;
  }
  if(kind==command_kind::stats&&value.words[grammar_detail::object_query_word]==uint64_t(grammar_detail::object_query::rs_chart_bounds)){
    resolve_expression_command(context,delta,grammar_detail::rs_chart_semantics());return;
  }
  if(kind==command_kind::stats&&value.words[grammar_detail::object_query_word]==uint64_t(grammar_detail::object_query::rs_chart_prefix_bounds)){
    resolve_expression_command(context,delta,grammar_detail::rs_chart_prefix_semantics());return;
  }
  if(kind==command_kind::stats&&value.words[grammar_detail::object_query_word]==uint64_t(grammar_detail::object_query::rs_chart_optimize)){
    resolve_expression_command(context,delta,grammar_detail::rs_chart_optimize_semantics());return;
  }
  if(kind==command_kind::stats&&value.words[grammar_detail::object_query_word]==uint64_t(grammar_detail::object_query::rs_part_bank_add_chart)){
    resolve_expression_command(context,delta,grammar_detail::rs_part_bank_chart_add_semantics());return;
  }
  if(kind==command_kind::stats&&value.words[grammar_detail::object_query_word]==uint64_t(grammar_detail::object_query::rs_part_bank_accumulate)){
    resolve_expression_command(context,delta,grammar_detail::rs_part_bank_accumulate_semantics());return;
  }
  if(kind==command_kind::stats&&value.words[grammar_detail::object_query_word]==uint64_t(grammar_detail::object_query::rs_part_bank_accumulate_preserving)){
    resolve_expression_command(context,delta,grammar_detail::rs_part_bank_preserving_semantics());return;
  }
  if(kind==command_kind::stats&&value.words[grammar_detail::object_query_word]==uint64_t(grammar_detail::object_query::rs_part_bank_accumulation_begin)){
    resolve_expression_command(context,delta,grammar_detail::rs_part_bank_stream_begin_semantics());return;
  }
  if(kind==command_kind::stats&&value.words[grammar_detail::object_query_word]==uint64_t(grammar_detail::object_query::rs_part_bank_accumulation_next)){
    resolve_expression_command(context,delta,grammar_detail::rs_part_bank_stream_next_semantics());return;
  }
  if(kind==command_kind::stats&&value.words[grammar_detail::object_query_word]==uint64_t(grammar_detail::object_query::rs_part_bank_accumulation_status)){
    resolve_expression_command(context,delta,grammar_detail::rs_part_bank_stream_status_semantics());return;
  }
  if(kind==command_kind::stats&&value.words[grammar_detail::object_query_word]==uint64_t(grammar_detail::object_query::rs_chart_prefix_fanout)){
    resolve_expression_command(context,delta,grammar_detail::rs_chart_fanout_semantics());return;
  }
  if(kind==command_kind::stats&&value.words[grammar_detail::object_query_word]==uint64_t(grammar_detail::object_query::rs_sampled_round)){
    resolve_expression_command(context,delta,grammar_detail::rs_sampled_round_semantics());return;
  }
  if(kind==command_kind::stats&&grammar_detail::rs_part_bank_query(grammar_detail::object_query(value.words[grammar_detail::object_query_word]))){
    const auto query=grammar_detail::object_query(value.words[grammar_detail::object_query_word]);
    resolve_expression_command(context,delta,grammar_detail::rs_part_bank_triple_query(query)?
      grammar_detail::rs_part_bank_triple_semantics():grammar_detail::rs_part_bank_semantics());return;
  }
  if(kind==command_kind::stats&&grammar_detail::conditional_chart_query(grammar_detail::object_query(value.words[grammar_detail::object_query_word]))){
    resolve_conditional_chart_command(context,delta,grammar_detail::object_query(value.words[grammar_detail::object_query_word]));return;
  }
  if(kind==command_kind::stats&&value.words[grammar_detail::object_query_word]>=uint64_t(grammar_detail::object_query::rs_chart_builder_begin)&&
      value.words[grammar_detail::object_query_word]<=uint64_t(grammar_detail::object_query::rs_chart_builder_search)){
    resolve_expression_command(context,delta,grammar_detail::rs_chart_builder_semantics());return;
  }
  if(kind==command_kind::stats&&(value.words[grammar_detail::object_query_word]==uint64_t(grammar_detail::object_query::rs_chart_builder_checkpoint)||
      value.words[grammar_detail::object_query_word]==uint64_t(grammar_detail::object_query::rs_chart_builder_restore))){
    resolve_object_command(context,delta,grammar_detail::rs_chart_builder_file_semantics());return;
  }
  if(kind==command_kind::stats&&(value.words[grammar_detail::object_query_word]==uint64_t(grammar_detail::object_query::rs_chart_begin_parallel)||
      value.words[grammar_detail::object_query_word]==uint64_t(grammar_detail::object_query::rs_chart_advance_parallel)||
      value.words[grammar_detail::object_query_word]==uint64_t(grammar_detail::object_query::rs_spr_advance_parallel)||
      value.words[grammar_detail::object_query_word]==uint64_t(grammar_detail::object_query::rs_descent_advance_parallel))){
    resolve_expression_command(context,delta,grammar_detail::rs_chart_parallel_semantics());return;
  }
  if(kind==command_kind::stats&&value.words[grammar_detail::object_query_word]>=uint64_t(grammar_detail::object_query::rs_locus_search_advance)&&
      value.words[grammar_detail::object_query_word]<=uint64_t(grammar_detail::object_query::rs_locus_search_drop)){
    resolve_expression_command(context,delta,grammar_detail::rs_local_spr_session_semantics());return;
  }
  if(kind==command_kind::stats&&((value.words[grammar_detail::object_query_word]>=uint64_t(grammar_detail::object_query::rs_spr_begin)&&
      value.words[grammar_detail::object_query_word]<=uint64_t(grammar_detail::object_query::rs_spr_drop))||
      (value.words[grammar_detail::object_query_word]>=uint64_t(grammar_detail::object_query::rs_descent_begin)&&
       value.words[grammar_detail::object_query_word]<=uint64_t(grammar_detail::object_query::rs_descent_drop))||
      (value.words[grammar_detail::object_query_word]>=uint64_t(grammar_detail::object_query::rs_chart_begin)&&
       value.words[grammar_detail::object_query_word]<=uint64_t(grammar_detail::object_query::rs_chart_drop)))){
    resolve_expression_command(context,delta,grammar_detail::rs_spr_session_semantics());return;
  }
  if(kind==command_kind::stats&&(value.words[grammar_detail::object_query_word]==uint64_t(grammar_detail::object_query::rs_context)||
      value.words[grammar_detail::object_query_word]==uint64_t(grammar_detail::object_query::rs_context_envelopes)||
      value.words[grammar_detail::object_query_word]==uint64_t(grammar_detail::object_query::rs_context_optimize)||
      value.words[grammar_detail::object_query_word]==uint64_t(grammar_detail::object_query::rs_spr_descent)||
      value.words[grammar_detail::object_query_word]==uint64_t(grammar_detail::object_query::rs_spr_descent_reuse)||
      value.words[grammar_detail::object_query_word]==uint64_t(grammar_detail::object_query::rs_part_display)||
      value.words[grammar_detail::object_query_word]==uint64_t(grammar_detail::object_query::rs_part_joint)||
      value.words[grammar_detail::object_query_word]==uint64_t(grammar_detail::object_query::rs_part_bnb)||
      value.words[grammar_detail::object_query_word]==uint64_t(grammar_detail::object_query::rs_part_bnb_cached)||
      value.words[grammar_detail::object_query_word]==uint64_t(grammar_detail::object_query::rs_part_bnb_cached_early)||
      value.words[grammar_detail::object_query_word]==uint64_t(grammar_detail::object_query::rs_part_joint3)||
      value.words[grammar_detail::object_query_word]==uint64_t(grammar_detail::object_query::rs_part_bnb_cached_early3)||
      value.words[grammar_detail::object_query_word]==uint64_t(grammar_detail::object_query::rs_part_bnb3)||
      value.words[grammar_detail::object_query_word]==uint64_t(grammar_detail::object_query::rs_part_bnb_cached3))){
    resolve_expression_command(context,delta,grammar_detail::rs_context_semantics());return;
  }
  if (kind == command_kind::help || kind == command_kind::quit || kind == command_kind::objects ||
      kind == command_kind::advance || kind == command_kind::inspect || kind == command_kind::retire ||
      kind == command_kind::finish) {
    resolve_object_command(context,delta,grammar_detail::control_command_semantics()); return;
  }
  if (kind == command_kind::load || kind == command_kind::stats || kind == command_kind::save ||
      kind == command_kind::drop || kind == command_kind::validate) {
    const auto selector=value.words[15];
    const auto imported=kind==command_kind::load&&(selector==uint64_t(grammar_detail::text_import_mode::fasta_newick)||
      selector==uint64_t(grammar_detail::text_import_mode::vcf));
    const auto rs=kind==command_kind::stats&&value.words[grammar_detail::object_query_word];
    const auto score_work=rs&&value.words[grammar_detail::object_query_word]==
      uint64_t(grammar_detail::object_query::rs_score)&&value.words[numeric_count_word]==1;
    const auto bank_file=kind==command_kind::stats&&
      (value.words[grammar_detail::object_query_word]==uint64_t(grammar_detail::object_query::rs_part_bank_checkpoint)||
       value.words[grammar_detail::object_query_word]==uint64_t(grammar_detail::object_query::rs_part_bank_checkpoint_continuation)||
       value.words[grammar_detail::object_query_word]==uint64_t(grammar_detail::object_query::rs_part_bank_checkpoint_accumulation)||
       value.words[grammar_detail::object_query_word]==uint64_t(grammar_detail::object_query::rs_part_bank_restore));
    const auto bank_checkpoint_work=bank_file&&value.words[grammar_detail::object_query_word]==
      uint64_t(grammar_detail::object_query::rs_part_bank_checkpoint)&&value.words[numeric_count_word]==1;
    const auto search_file=kind==command_kind::stats&&
      (value.words[grammar_detail::object_query_word]==uint64_t(grammar_detail::object_query::rs_checkpoint_continuation)||
       value.words[grammar_detail::object_query_word]==uint64_t(grammar_detail::object_query::rs_search_restore));
    const auto spr_file=kind==command_kind::stats&&
      (value.words[grammar_detail::object_query_word]==uint64_t(grammar_detail::object_query::rs_spr_checkpoint)||
       value.words[grammar_detail::object_query_word]==uint64_t(grammar_detail::object_query::rs_spr_restore)||
       value.words[grammar_detail::object_query_word]==uint64_t(grammar_detail::object_query::rs_descent_checkpoint)||
       value.words[grammar_detail::object_query_word]==uint64_t(grammar_detail::object_query::rs_descent_restore)||
       value.words[grammar_detail::object_query_word]==uint64_t(grammar_detail::object_query::rs_chart_checkpoint)||
       value.words[grammar_detail::object_query_word]==uint64_t(grammar_detail::object_query::rs_chart_restore));
    const auto local_search_file=kind==command_kind::stats&&
      (value.words[grammar_detail::object_query_word]==uint64_t(grammar_detail::object_query::rs_locus_search_checkpoint)||
       value.words[grammar_detail::object_query_word]==uint64_t(grammar_detail::object_query::rs_locus_search_restore));
    resolve_object_command(context,delta,imported?grammar_detail::text_import_semantics():
      bank_file?(bank_checkpoint_work?grammar_detail::rs_part_bank_checkpoint_work_semantics():grammar_detail::rs_part_bank_file_semantics()):
      search_file?grammar_detail::rs_search_file_semantics():
      spr_file?grammar_detail::rs_spr_file_semantics():local_search_file?grammar_detail::rs_local_spr_file_semantics():
      score_work?grammar_detail::rs_score_work_semantics():
      rs?grammar_detail::rs_command_semantics():grammar_detail::object_command_semantics()); return;
  }
  if (kind == command_kind::merge || kind == command_kind::fitch || kind == command_kind::merge_prepared ||
      kind == command_kind::merger_add_prepared) {
    resolve_object_command(context,delta,grammar_detail::name_list_command_semantics()); return;
  }
  if (kind == command_kind::merge_fragment || kind == command_kind::merge_fragments || kind == command_kind::merge_fragments_final || kind == command_kind::merge_subdag || kind == command_kind::merge_subdags_final || merger_command(kind) || kind == command_kind::sample_min_many || kind == command_kind::spr_min_many || kind == command_kind::spr_min_best_many || kind == command_kind::spr_min_descent_many || kind == command_kind::spr_min_feedback || kind == command_kind::spr_min_collect) { resolve_resident_command(context, delta); return; }
  uint64_t environment{};
  if (!preceding_environment(context, delta, environment)) return;
  value.words[environment_word] = environment;
  if (kind == command_kind::empty) {
    if (!delta.emit(command_key, value, ckit::fact_domain::semantic)) delta.fail("command semantic output limit");
    return;
  }
  delta.fail("unknown command semantic grammar kind",context.subject().source);
}
ckit::options core_options(frontend_options options) noexcept {
  ckit::options result{}; result.mode = ckit::coarse_mode::commands;
  // Kinds1..64 occupy the existing uint64 mask. Private constant kind21
  // is the sole excluded bit; kind64 uses bit63 without increasing capacity.
  result.initial_candidates = __UINT64_MAX__ & ~(uint64_t{1} << (grammar_detail::constant_kind-1));
  result.budget.source_bytes = size_t(options.max_source_bytes);
  result.budget.regions = options.max_commands; result.budget.memory_bytes = size_t(options.memory_bytes);
  result.budget.facts = size_t(options.max_commands) * 3;
  result.budget.rules = 2;
  return result;
}
bool core_success(ckit::result status, error& err) noexcept {
  return status == ckit::result::ok || fail(err, status == ckit::result::exhausted ? errc::resource_limit : errc::malformed, 0, ckit::result_name(status));
}
// Bounded copied reports keep response keys beside their scalar values, with
// no state ledger and no writes after an error.
struct response_number { const char* key; uint64_t value; };
bool response_numbers(FILE* output, const response_number* fields, size_t count, bool newline = true) noexcept {
  for (size_t i = 0; i < count; ++i)
    if (fprintf(output, " %s=%llu", fields[i].key, (unsigned long long)fields[i].value) < 0) return false;
  return !newline || fputc('\n', output) != EOF;
}
bool part_bank_append_response(FILE* output,const rs_part_family_append_metrics& append) noexcept {
  const response_number fields[]{
    {"append_attempted",append.attempted},{"append_completed",append.completed},
    {"append_work",append.work},{"append_compatibility_work",append.compatibility_work},
    {"append_classification_work",append.classification_work},{"append_metadata_copy_bytes",append.metadata_copy_bytes},
    {"append_sources_before",append.sources_before},{"append_sources_after",append.sources_after},
    {"append_new_options",append.new_options},{"append_new_partitions",append.new_partitions},
    {"append_context_rows_reused",append.context_rows_reused},{"family_reused",append.family_reused},
    {"context_reused",append.context_reused},{"seed_reused",append.seed_reused},{"append_cancelled",append.cancelled}
  };
  return response_numbers(output,fields,sizeof fields/sizeof *fields,false);
}
bool spr_execution_response(FILE* output,const char* prefix,const rs_spr_execution_metrics& runtime) noexcept {
  const response_number fields[]{
    {"attempted",runtime.attempted},{"prepared",runtime.prepared},{"completed",runtime.completed},
    {"cancelled",runtime.cancelled},{"serial_fallback",runtime.serial_fallback},
    {"workers_requested",runtime.workers_requested},{"workers_used",runtime.workers_used},{"lanes_peak",runtime.lanes_peak},
    {"parallel_tiles",runtime.parallel_tiles},{"serial_tiles",runtime.serial_tiles},{"serial_tail_tiles",runtime.serial_tail_tiles},
    {"submitted",runtime.submitted},{"succeeded",runtime.succeeded},{"failed",runtime.failed},
    {"peak_active_jobs",runtime.peak_active_jobs},{"planning_work",runtime.planning_work},{"kernel_work",runtime.kernel_work},
    {"reduction_work",runtime.reduction_work},{"scratch_peak_bytes",runtime.scratch_peak_bytes},
    {"runtime_control_bytes",runtime.runtime_control_bytes},{"runtime_stack_bytes",runtime.runtime_stack_bytes},
    {"joins",runtime.joins},{"drains",runtime.drains},{"joined",runtime.joined},{"drained",runtime.drained},{"total_ns",runtime.total_ns}
  };
  return fprintf(output,"%s",prefix)>=0&&response_numbers(output,fields,sizeof fields/sizeof *fields);
}
bool part_bank_response_rows(FILE* output,const workspace& owner,const rs_part_bank_stats& bank) noexcept {
  for(uint64_t p=0;p<bank.family.partition_count;++p){
    rs_part_partition_metrics row{};error err{};
    if(!owner.inspect_rs_part_bank_partition(bank.handle,p,row,err))return false;
    if(fprintf(output," partition%llu_left_leaves=%llu partition%llu_right_leaves=%llu"
        " partition%llu_left_options=%llu partition%llu_right_options=%llu"
        " partition%llu_derivation_offset=%llu partition%llu_derivations=%llu",
        (unsigned long long)p,(unsigned long long)row.slot_leaves[0],
        (unsigned long long)p,(unsigned long long)row.slot_leaves[1],
        (unsigned long long)p,(unsigned long long)row.slot_options[0],
        (unsigned long long)p,(unsigned long long)row.slot_options[1],
        (unsigned long long)p,(unsigned long long)row.derivation_offset,
        (unsigned long long)p,(unsigned long long)row.derivations)<0)return false;
  }
  return true;
}
bool part_bank_response_status(FILE* output,const workspace& owner,const rs_part_bank_stats& bank,bool newline=false,uint64_t reservation=__UINT64_MAX__) noexcept {
  const auto& family=bank.family;const auto& controller=bank.controller;
  const response_number fields[]{
    {"bank_generation",bank.handle.generation},{"bank_version",bank.version},{"donor_count",bank.donor_count},
    {"cursor_available",bank.cursor_available},{"next_rng_state",bank.next_rng_state},{"lineage_rounds",bank.lineage_rounds},
    {"anchor_cut",bank.anchor_cut},{"part_leaves",family.part_leaves},{"partition_count",family.partition_count},
    {"left_leaves",family.slot_leaves[0]},{"right_leaves",family.slot_leaves[1]},
    {"left_options",family.slot_options[0]},{"right_options",family.slot_options[1]},{"derivations",family.derivations},
    {"classes",family.classes},{"sites",family.sites},{"logical_leaves",family.logical_leaves},
    {"seed_total",family.seed_score},{"seed_ua",family.seed_ua_score},{"prepared",family.prepared},
    {"sources_checked",family.sources_checked},{"pinned_sources",family.pinned_sources},
    {"controller_limit_bytes",controller.limit_bytes},{"controller_current_bytes",controller.current_bytes},
    {"controller_peak_bytes",controller.peak_bytes},{"controller_scratch_peak_bytes",controller.scratch_peak_bytes},
    {"controller_allocations",controller.allocations},{"controller_tracked_copy_bytes",controller.tracked_copy_bytes},
    {"owned_bytes",bank.owned_bytes},{"reserved_bytes",reservation==__UINT64_MAX__?bank.reserved_bytes:reservation}
  };
  return fprintf(output," topology_mode=%s",bank.mode==rs_part_bank_mode::partitioned?"partitioned":"strict")>=0&&
    response_numbers(output,fields,sizeof(fields)/sizeof(*fields),false)&&part_bank_response_rows(output,owner,bank)&&
    (!newline||fputc('\n',output)!=EOF);
}
bool part_bank_response_file_budget(FILE* output,const resident_sample_budget& budget,const char* name) noexcept {
  return fprintf(output," %s_limit_bytes=%llu %s_current_bytes=%llu %s_peak_bytes=%llu %s_scratch_peak_bytes=%llu %s_allocations=%llu %s_tracked_copy_bytes=%llu",
    name,(unsigned long long)budget.limit_bytes,name,(unsigned long long)budget.current_bytes,
    name,(unsigned long long)budget.peak_bytes,name,(unsigned long long)budget.scratch_peak_bytes,
    name,(unsigned long long)budget.allocations,name,(unsigned long long)budget.tracked_copy_bytes)>=0;
}
template<class Report> bool part_bank_response_file(FILE* output,const workspace& owner,const Report& report) noexcept {
  const response_number fields[]{
    {"before_version",report.before.version},{"work",report.work},{"max_work",report.max_work},
    {"max_output_bytes",report.max_output_bytes},{"mapped_bytes",report.mapped_bytes},{"wire_bytes",report.wire_bytes},
    {"wire_version",report.wire_version},
    {"loader_work_metered",0},{"loader_midcall_cancellation",0},
    {"attempted",report.attempted},{"completed",report.completed},{"published",report.published},
    {"cancelled",report.cancelled},{"total_ns",report.total_ns}
  };
  return part_bank_response_status(output,owner,report.after,false,report.reserved_bytes)&&
    response_numbers(output,fields,sizeof(fields)/sizeof(*fields),false);
}
template<class Report> bool part_bank_response_accumulation_file(FILE* output,const Report& report) noexcept {
  const auto& stream=report.accumulation_stream;
  const response_number fields[]{
    {"accumulation_configured",stream.configured},{"accumulation_current",report.accumulation_current},
    {"accumulation_next_rng_state",stream.next_rng_state},{"accumulation_draws",stream.draws},
    {"accumulation_min_leaves",stream.min_leaves},{"accumulation_max_leaves",stream.max_leaves},
    {"accumulation_basis_version",stream.basis_version},{"accumulation_copy_bytes",report.accumulation_copy_bytes}
  };
  return response_numbers(output,fields,sizeof(fields)/sizeof(*fields),false);
}
bool part_bank_chart_add_response(FILE* output,const char* name,const resident_rs_part_bank_chart_add_report& report) noexcept {
  const auto& inspection=report.inspection;const auto& family=report.preparation;
  if(fprintf(output,"rs_part_bank_add_chart %s status=complete scope=same_carrier_declared_common_clade_band source_policy=ordered_whole_contributors bound_authority=none carrier_normalization=%s incoming_normalization=%s",name,
      normalization_name(report.normalization),normalization_name(report.incoming_normalization))<0)return false;
  const response_number fields[]{
    {"min_leaves",report.min_leaves},{"max_leaves",report.max_leaves},
    {"before_version",report.before.version},{"after_version",report.after.version},
    {"before_donors",report.before.donor_count},{"after_donors",report.after.donor_count},
    {"before_anchor",report.before.anchor_cut},{"after_anchor",report.after.anchor_cut},
    {"before_primary_derivations",report.before.family.derivations},{"after_primary_derivations",report.after.family.derivations},
    {"before_cursor_available",report.before.cursor_available},{"after_cursor_available",report.after.cursor_available},
    {"before_next_rng_state",report.before.next_rng_state},{"after_next_rng_state",report.after.next_rng_state},
    {"before_lineage_rounds",report.before.lineage_rounds},{"after_lineage_rounds",report.after.lineage_rounds},
    {"source_added",report.source_added},{"whole_duplicate",report.whole_duplicate},{"primary_changed",report.primary_changed},
    {"attempted",report.attempted},{"completed",report.completed},{"published",report.published},{"cancelled",report.cancelled},
    {"inspection_completed",inspection.completed},{"admissible",inspection.admissible},
    {"observations_compatible",inspection.observations_compatible},{"selection_completed",inspection.selection_completed},
    {"preservation_completed",inspection.preservation_completed},{"compatibility_checks",inspection.compatibility_checks},
    {"incompatible_source",inspection.incompatible_source},{"source_maps",inspection.source_maps},{"mapped_nodes",inspection.mapped_nodes},
    {"candidates",inspection.candidates},{"common_ports",inspection.common_ports},{"preserved_ports",inspection.preserved_ports},
    {"missing_cut",inspection.missing_cut},{"inspection_whole_duplicate",inspection.whole_duplicate},{"duplicate_source",inspection.duplicate_source},
    {"source_count",inspection.source_count},{"classes",inspection.classes},{"sites",inspection.sites},{"logical_leaves",inspection.logical_leaves},
    {"work",report.work},{"control_work",report.control_work},{"inspection_work",report.inspection_work},{"stage_work",report.stage_work},
    {"inspection_control_work",inspection.control_work},{"compatibility_work",inspection.compatibility_work},
    {"map_work",inspection.map_work},{"selection_work",inspection.selection_work},
    {"preservation_work",inspection.preservation_work},{"duplicate_work",inspection.duplicate_work},
    {"inspection_source_copy_bytes",inspection.source_copy_bytes},{"input_copy_bytes",report.input_copy_bytes},
    {"report_copy_bytes",report.report_copy_bytes},{"preparation_source_copy_bytes",family.source_copy_bytes},
    {"preparation_work_subset",report.append.attempted?report.append.work:family.work},
    {"preparation_origin_work",family.work},{"preparation_origin_context_work",family.context_work},
    {"preparation_origin_seed_work",family.seed_verification.work},
    {"primary_prepared",family.prepared},{"primary_seed_verified",family.seed_verified},
    {"primary_seed_total",family.seed_verification.score},{"primary_seed_ua",family.seed_verification.ua_score},
    {"max_work",report.max_work},{"max_classes",report.max_classes},{"tile_classes",report.tile_classes},
    {"reserved_bytes",report.reserved_bytes},{"total_ns",report.total_ns}
  };
  return response_numbers(output,fields,sizeof(fields)/sizeof(*fields),false)&&
    part_bank_append_response(output,report.append)&&
    part_bank_response_file_budget(output,report.controller,"controller")&&
    part_bank_response_file_budget(output,report.query,"query")&&fputc('\n',output)!=EOF;
}
const char* accumulation_stop_name(rs_part_bank_accumulate_stop stop) noexcept {
  switch(stop){
    case rs_part_bank_accumulate_stop::none:return "none";
    case rs_part_bank_accumulate_stop::locus_limit:return "locus_limit";
    case rs_part_bank_accumulate_stop::no_eligible:return "no_eligible";
    case rs_part_bank_accumulate_stop::resource_limit:return "resource_limit";
    case rs_part_bank_accumulate_stop::cancelled:return "cancelled";
    case rs_part_bank_accumulate_stop::invalid:return "invalid";
  }
  return "invalid";
}
bool part_bank_accumulate_response(FILE* output,const char* name,
    const resident_rs_part_bank_accumulate_report& report,const rs_part_bank_accumulate_trace& trace,
    const resident_rs_part_bank_preserving_report* preserving=nullptr,const rs_part_bank_preserving_trace* preserving_trace=nullptr,
    const char* command_override=nullptr) noexcept {
  const char* status=report.completed?"complete":report.status==rs_status::incomplete?"incomplete":
    report.status==rs_status::unsupported?"unsupported":"invalid";
  const char* command=command_override?command_override:preserving?"rs_part_bank_accumulate_preserving":"rs_part_bank_accumulate";
  if(fprintf(output,"%s %s status=%s stop=%s scope=fixed_carrier_same_band_sampled_accumulation bound_authority=none",
      command,name,status,accumulation_stop_name(report.stop))<0)return false;
  const response_number fields[]{
    {"min_leaves",report.min_leaves},{"max_leaves",report.max_leaves},{"max_loci",report.max_loci},{"draws_per_locus",report.draws_per_locus},
    {"requested_proposals",report.requested_proposals},{"requested_proposals_available",report.requested_proposals_available},
    {"before_version",report.before.version},{"after_version",report.after.version},
    {"before_donors",report.before.donor_count},{"after_donors",report.after.donor_count},
    {"before_anchor",report.before.anchor_cut},{"after_anchor",report.after.anchor_cut},
    {"before_primary_derivations",report.before.family.derivations},{"after_primary_derivations",report.after.family.derivations},
    {"before_cursor_available",report.before.cursor_available},{"after_cursor_available",report.after.cursor_available},
    {"before_cursor_next_rng",report.before.next_rng_state},{"after_cursor_next_rng",report.after.next_rng_state},
    {"before_lineage_rounds",report.before.lineage_rounds},{"after_lineage_rounds",report.after.lineage_rounds},
    {"loci_attempted",report.loci_attempted},{"loci_completed",report.loci_completed},{"draws_attempted",report.draws_attempted},
    {"proposals_completed",report.proposals_completed},{"materialized",report.materialized},{"admissible",report.admissible},
    {"rejected",report.rejected},{"duplicates",report.duplicates},{"sources_staged",report.sources_staged},
    {"sources_published",report.sources_published},{"primary_changes",report.primary_changes},
    {"source_added",report.source_added},{"primary_changed",report.primary_changed},
    {"initial_rng_state",report.initial_rng_state},{"attempted_rng_state",report.attempted_rng_state},
    {"next_rng_state",report.next_rng_state},{"next_rng_available",report.next_rng_available},{"rng_draws",report.rng_draws},
    {"attempted",report.attempted},{"completed",report.completed},{"published",report.published},
    {"no_eligible_loci",report.no_eligible_loci},{"cancelled",report.cancelled},
    {"work",preserving?preserving->work:report.work},{"control_work",report.control_work},{"selection_work",report.selection_work},
    {"proposal_work",report.proposal_work},{"inspection_work",report.inspection_work},{"stage_work",report.stage_work},
    {"append_work",report.append_work},{"append_copy_bytes",report.append_copy_bytes},
    {"family_reuses",report.family_reuses},{"context_reuses",report.context_reuses},{"seed_reuses",report.seed_reuses},
    {"context_rows_reused",report.context_rows_reused},
    {"new_primary_options",report.new_primary_options},{"new_primary_partitions",report.new_primary_partitions},
    {"last_selection_work",report.selection.work},{"last_proposal_work",report.proposal.work},
    {"last_inspection_work",report.inspection.work},
    {"last_preparation_work",report.append.attempted?report.append.work:report.preparation.work},
    {"last_preparation_origin_work",report.preparation.work},{"last_append_work",report.append.work},
    {"last_append_family_reused",report.append.family_reused},{"last_append_context_reused",report.append.context_reused},
    {"last_append_seed_reused",report.append.seed_reused},
    {"input_copy_bytes",report.input_copy_bytes},{"report_copy_bytes",report.report_copy_bytes},
    {"trace_copy_bytes",preserving?preserving->trace_copy_bytes:report.trace_copy_bytes},
    {"trace_capacity_bytes",preserving?preserving->trace_capacity_bytes:report.trace_capacity_bytes},
    {"trace_charge_bytes",preserving?preserving->trace_charge_bytes:report.trace_charge_bytes},
    {"locus_rows",trace.loci.size()},{"proposal_rows",trace.proposals.size()},{"trace_completed",trace.completed},
    {"proposal_output_peak_sum",report.proposal_output_peak_sum},{"proposal_output_copy_bytes",report.proposal_output_copy_bytes},
    {"proposal_output_allocations",report.proposal_output_allocations},
    {"max_work",report.max_work},{"max_classes",report.max_classes},{"tile_classes",report.tile_classes},
    {"reserved_bytes",report.reserved_bytes},{"total_ns",report.total_ns}
  };
  if(!response_numbers(output,fields,sizeof(fields)/sizeof(*fields),false)||
      !part_bank_response_file_budget(output,report.controller,"controller")||
      !part_bank_response_file_budget(output,report.query,"query"))return false;
  if(preserving){
    const auto& common=preserving->common;const auto& index=preserving->protection;const auto& last=preserving->proposal;
    if(fprintf(output," proposal_law=uniform_preferred_child_preserving_pairs protected_primary_policy=%s",
        report.before.mode==rs_part_bank_mode::strict?"anchor_and_children":"anchor")<0)return false;
    const response_number extra[]{
      {"accumulation_work_subset",report.work},{"collection_work",preserving->collection_work},{"protection_work",preserving->protection_work},
      {"extra_copy_bytes",preserving->extra_copy_bytes},{"no_preserving_proposals",preserving->no_preserving_proposals},
      {"collection_control_work_subset",common.control_work},{"collection_compatibility_work_subset",common.compatibility_work},
      {"collection_map_work_subset",common.map_work},{"collection_selection_work_subset",common.selection_work},
      {"collection_source_copy_bytes",common.source_copy_bytes},{"collection_external_sources",common.source_count},
      {"collection_compatibility_checks",common.compatibility_checks},{"collection_source_maps",common.source_maps},
      {"collection_mapped_nodes",common.mapped_nodes},{"collection_candidates",common.candidates},{"common_ports",common.common_ports},
      {"collection_classes",common.classes},{"collection_sites",common.sites},{"collection_logical_leaves",common.logical_leaves},
      {"collection_observations_compatible",common.observations_compatible},{"collection_completed",common.completed},
      {"protection_nodes",index.nodes},{"protected_requested",index.protected_requested},{"protected_unique",index.protected_unique},
      {"protection_topology_work_subset",index.topology_work},{"protection_validation_work_subset",index.validation_work},
      {"protection_euler_work_subset",index.euler_work},{"protection_source_copy_bytes",index.source_copy_bytes},
      {"protection_pinned",index.pinned},{"protection_completed",index.completed},
      {"last_raw0",last.proposal.eligible_moves[0]},{"last_raw1",last.proposal.eligible_moves[1]},
      {"last_preserving0",last.preserving_moves[0]},{"last_preserving1",last.preserving_moves[1]},
      {"last_raw_ordinal",last.proposal.selected_ordinal},{"last_preserving_ordinal",last.selected_preserving_ordinal},
      {"last_count_work_subset",last.count_work},{"last_select_work_subset",last.select_work},{"last_filter_work_subset",last.filter_work},
      {"last_preserving_source_copy_bytes",last.source_copy_bytes},{"last_tested_pairs",last.tested_pairs},{"last_accepted_pairs",last.accepted_pairs},
      {"last_raw_counts_completed",last.raw_counts_completed},{"last_counts_completed",last.counts_completed},
      {"last_raw_empty",last.raw_empty},{"last_no_preserving_pair",last.no_preserving_pair},{"last_generation_completed",last.completed},
      {"accumulation_trace_copy_bytes_subset",report.trace_copy_bytes},{"preserving_trace_copy_bytes_subset",preserving->preserving_trace_copy_bytes},
      {"preserving_rows",preserving_trace?preserving_trace->preserving.size():0}
    };
    if(!response_numbers(output,extra,sizeof(extra)/sizeof(*extra),false))return false;
  }
  if(fputc('\n',output)==EOF)return false;
  for(const auto& row:trace.loci){
    if(fprintf(output,"%s_locus %s",command,name)<0)return false;
    const response_number values[]{
      {"ordinal",row.ordinal},{"eligible_loci",row.eligible_loci},{"selected_ordinal",row.selected_ordinal},{"cut",row.cut},
      {"part_leaves",row.part_leaves},{"child0_leaves",row.child_leaves[0]},{"child1_leaves",row.child_leaves[1]},
      {"initial_rng_state",row.initial_rng_state},{"final_rng_state",row.final_rng_state},{"rng_draws",row.rng_draws},
      {"selection_work",row.selection_work},{"first_proposal",row.first_proposal},
      {"proposals_attempted",row.proposals_attempted},{"proposals_completed",row.proposals_completed},
      {"attempted",row.attempted},{"completed",row.completed},{"selected",row.selected},
      {"no_eligible",row.no_eligible},{"cancelled",row.cancelled}
    };
    if(!response_numbers(output,values,sizeof(values)/sizeof(*values)))return false;
  }
  for(const auto& row:trace.proposals){
    if(fprintf(output,"%s_proposal %s",command,name)<0)return false;
    const response_number values[]{
      {"locus",row.locus},{"draw",row.draw},{"slot",row.slot},{"ordinal",row.ordinal},{"cut",row.cut},{"target",row.target},
      {"initial_rng_state",row.initial_rng_state},{"final_rng_state",row.final_rng_state},{"rng_draws",row.rng_draws},
      {"generation_work",row.generation_work},{"inspection_work",row.inspection_work},{"stage_work",row.stage_work},
      {"common_ports",row.common_ports},{"preserved_ports",row.preserved_ports},{"missing_cut",row.missing_cut},
      {"attempted",row.attempted},{"materialized",row.materialized},{"inspection_completed",row.inspection_completed},
      {"observations_compatible",row.observations_compatible},{"admissible",row.admissible},{"rejected",row.rejected},
      {"whole_duplicate",row.whole_duplicate},{"staged",row.staged},{"primary_changed",row.primary_changed},
      {"no_eligible",row.no_eligible},{"completed",row.completed},{"cancelled",row.cancelled}
    };
    if(!response_numbers(output,values,sizeof(values)/sizeof(*values),false)||
       !part_bank_append_response(output,row.append)||fputc('\n',output)==EOF)return false;
  }
  if(preserving_trace)for(const auto& row:preserving_trace->preserving){
    if(fprintf(output,"%s_domain %s",command,name)<0)return false;
    const response_number values[]{
      {"proposal_index",row.proposal_index},{"raw0",row.raw_moves[0]},{"raw1",row.raw_moves[1]},
      {"preserving0",row.preserving_moves[0]},{"preserving1",row.preserving_moves[1]},
      {"raw_ordinal",row.selected_raw_ordinal},{"preserving_ordinal",row.selected_preserving_ordinal},
      {"count_work_subset",row.count_work},{"select_work_subset",row.select_work},{"filter_work_subset",row.filter_work},
      {"source_copy_bytes",row.source_copy_bytes},{"tested_pairs",row.tested_pairs},{"accepted_pairs",row.accepted_pairs},
      {"attempted",row.attempted},{"raw_counts_completed",row.raw_counts_completed},{"counts_completed",row.counts_completed},
      {"raw_empty",row.raw_empty},{"no_preserving_pair",row.no_preserving_pair},
      {"generation_completed",row.completed},{"generation_cancelled",row.cancelled}
    };
    if(!response_numbers(output,values,sizeof(values)/sizeof(*values)))return false;
  }
  return true;
}
const char* accumulation_stream_stop_name(rs_part_bank_stream_stop stop) noexcept {
  switch(stop){
    case rs_part_bank_stream_stop::none:return "none";
    case rs_part_bank_stream_stop::initialized:return "initialized";
    case rs_part_bank_stream_stop::locus_limit:return "locus_limit";
    case rs_part_bank_stream_stop::no_eligible:return "no_eligible";
    case rs_part_bank_stream_stop::unconfigured:return "unconfigured";
    case rs_part_bank_stream_stop::stale:return "stale";
    case rs_part_bank_stream_stop::resource_limit:return "resource_limit";
    case rs_part_bank_stream_stop::cancelled:return "cancelled";
    case rs_part_bank_stream_stop::invalid:return "invalid";
  }
  return "invalid";
}
bool part_bank_stream_response(FILE* output,const char* name,const resident_rs_part_bank_accumulation_stream_report& report,
    const rs_part_bank_preserving_trace* trace=nullptr) noexcept {
  const auto& before=report.before;const auto& after=report.after;const auto& batch=report.accumulation.accumulation;
  const char* command=report.continued?"rs_part_bank_accumulation_next":"rs_part_bank_accumulation_begin";
  const char* status=report.completed?"complete":report.status==rs_status::incomplete?"incomplete":
    report.status==rs_status::unsupported?"unsupported":"invalid";
  if(fprintf(output,"%s %s status=%s stop=%s scope=resident_preserving_accumulation_stream checkpoint=resident_only bound_authority=none",
      command,name,status,accumulation_stream_stop_name(report.stop))<0)return false;
  const response_number fields[]{
    {"continued",report.continued},{"attempted",report.attempted},{"completed",report.completed},
    {"cancelled",report.cancelled},{"stream_committed",report.stream_committed},
    {"before_stream_configured",before.configured},{"before_stream_current",report.before_current},
    {"before_stream_rng",before.next_rng_state},{"before_stream_draws",before.draws},
    {"before_stream_min_leaves",before.min_leaves},{"before_stream_max_leaves",before.max_leaves},
    {"before_stream_basis_version",before.basis_version},
    {"after_stream_configured",after.configured},{"after_stream_current",report.after_current},
    {"after_stream_rng",after.next_rng_state},{"after_stream_draws",after.draws},
    {"after_stream_min_leaves",after.min_leaves},{"after_stream_max_leaves",after.max_leaves},
    {"after_stream_basis_version",after.basis_version},
    {"batch_delegated",bool(batch.bank.owner)},{"source_added",batch.source_added},{"source_published",batch.published},
    {"primary_changed",batch.primary_changed},{"work",report.work},{"control_work",report.control_work},
    {"batch_work_subset",report.accumulation.work},{"cursor_copy_bytes",report.cursor_copy_bytes},
    {"max_work",report.max_work},{"reserved_bytes",report.reserved_bytes},{"total_ns",report.total_ns}
  };
  if(!response_numbers(output,fields,sizeof(fields)/sizeof(*fields)))return false;
  return !trace||!batch.bank.owner||part_bank_accumulate_response(output,name,batch,trace->accumulation,
    &report.accumulation,trace,"rs_part_bank_accumulation_next_batch");
}
bool part_bank_response_update(FILE* output,const workspace& owner,const resident_rs_part_bank_report& report,bool newline=true) noexcept {
  const auto& family=report.preparation;const auto& query=report.query;
  const response_number fields[]{
    {"before_version",report.before.version},{"completed",report.completed},{"published",report.published},
    {"changed",report.changed},{"work",report.work},{"selector_work",report.selector_work},
    {"family_work",report.append.attempted?report.append.work:family.work},
    {"family_context_work",report.append.attempted?0:family.context_work},
    {"family_compatibility_work",report.append.attempted?report.append.compatibility_work:family.compatibility_work},
    {"family_dedup_work",report.append.attempted?report.append.classification_work:family.dedup_work},
    {"source_copy_bytes",report.append.attempted?report.append.metadata_copy_bytes:family.source_copy_bytes},
    {"family_origin_work",family.work},{"family_origin_context_work",family.context_work},
    {"family_origin_seed_work",family.seed_verification.work},
    {"query_limit_bytes",query.limit_bytes},{"query_current_bytes",query.current_bytes},{"query_peak_bytes",query.peak_bytes},
    {"query_scratch_peak_bytes",query.scratch_peak_bytes},{"query_allocations",query.allocations},
    {"query_tracked_copy_bytes",query.tracked_copy_bytes},{"max_work",report.max_work},
    {"max_classes",report.max_classes},{"tile_classes",report.tile_classes},{"total_ns",report.total_ns}
  };
  return part_bank_response_status(output,owner,report.after,false,report.reserved_bytes)&&
    response_numbers(output,fields,sizeof(fields)/sizeof(*fields),false)&&part_bank_append_response(output,report.append)&&
    (!newline||fputc('\n',output)!=EOF);
}
bool part_bank_response_pair_add(FILE* output,const workspace& owner,const resident_rs_part_bank_pair_add_report& report) noexcept {
  const auto& before=report.secondary_before;const auto& after=report.secondary_after;
  const response_number fields[]{
    {"primary_before_derivations",report.primary.before.family.derivations},
    {"primary_after_derivations",report.primary.after.family.derivations},
    {"secondary_cut",report.secondary_cut},{"secondary_selector_work",report.secondary_selector_work},
    {"secondary_before_derivations",before.derivations},{"secondary_after_derivations",after.derivations},
    {"secondary_before_partition_count",before.partition_count},{"secondary_after_partition_count",after.partition_count},
    {"secondary_before_left_options",before.slot_options[0]},{"secondary_before_right_options",before.slot_options[1]},
    {"secondary_after_left_options",after.slot_options[0]},{"secondary_after_right_options",after.slot_options[1]},
    {"secondary_before_sources_checked",before.sources_checked},{"secondary_after_sources_checked",after.sources_checked},
    {"secondary_before_pinned_sources",before.pinned_sources},{"secondary_after_pinned_sources",after.pinned_sources},
    {"secondary_before_work",before.work},{"secondary_after_work",after.work},
    {"secondary_before_seed_work",before.seed_verification.work},{"secondary_after_seed_work",after.seed_verification.work},
    {"secondary_before_seed_total",before.seed_score},{"secondary_after_seed_total",after.seed_score},
    {"secondary_before_seed_ua",before.seed_ua_score},{"secondary_after_seed_ua",after.seed_ua_score},
    {"secondary_before_seed_verified",before.seed_verified},{"secondary_after_seed_verified",after.seed_verified},
    {"secondary_before_prepared",before.prepared},{"secondary_after_prepared",after.prepared}
  };
  return part_bank_response_update(output,owner,report.primary,false)&&response_numbers(output,fields,sizeof(fields)/sizeof(*fields));
}
bool part_round_response_proposal(FILE* output,const rs_part_round_proposal& row,uint64_t i) noexcept {
  const char* const labels[]{"slot","ordinal","cut","target","initial_rng_state","final_rng_state","rng_draws","total","ua","work","retained",
    "objective_reused","objective_source","objective_match_work","fresh_score_work","family_stage_work","family_stage_skipped"};
  const uint64_t values[]{row.slot,row.ordinal,row.cut,row.target,row.initial_rng_state,row.final_rng_state,row.rng_draws,
    row.score,row.ua_score,row.work,uint64_t(row.retained),uint64_t(row.objective_reused),row.objective_source,row.objective_match_work,row.fresh_score_work,
    row.family_stage_work,uint64_t(row.family_stage_skipped)};
  for(size_t j=0;j<sizeof(values)/sizeof(*values);++j)
    if(fprintf(output," proposal%llu_%s=%llu",static_cast<unsigned long long>(i),labels[j],static_cast<unsigned long long>(values[j]))<0)return false;
  return true;
}
const char* round_seed_authority_name(rs_round_seed_authority authority) noexcept {
  switch(authority){
    case rs_round_seed_authority::fresh:return "fresh";
    case rs_round_seed_authority::search_initial:return "search_initial";
    case rs_round_seed_authority::search_previous_final:return "search_previous_final";
  }
  return "invalid";
}
bool part_bank_response_round(FILE* output,const workspace& owner,const resident_rs_part_bank_round_report& report) noexcept {
  const auto& search=report.optimization;
  const response_number fields[]{
    {"before_version",report.before.version},{"before_derivations",report.before.family.derivations},
    {"continued",report.continued},
    {"before_anchor_cut",report.before.anchor_cut},{"seed",report.seed},{"initial_rng_state",report.initial_rng_state},
    {"final_rng_state",report.final_rng_state},{"rng_draws",report.rng_draws},{"draws_requested",report.draws_requested},
    {"draws_attempted",report.draws_attempted},{"proposals_completed",report.proposals_completed},
    {"proposals_retained",report.proposals_retained},{"duplicates",report.duplicates},
    {"proposals_objective_reused",report.proposals_objective_reused},{"proposals_fresh_scored",report.proposals_fresh_scored},
    {"family_stages_skipped",report.family_stages_skipped},
    {"proposal_objective_match_work",report.proposal_objective_match_work},{"proposal_fresh_score_work",report.proposal_fresh_score_work},
    {"proposal_better",report.better},{"proposal_ties",report.ties},{"proposal_worse",report.worse},
    {"eligible_left_moves",report.eligible_moves[0]},{"eligible_right_moves",report.eligible_moves[1]},
    {"round_seed_total",report.seed_total},{"round_seed_ua",report.seed_ua},
    {"round_seed_verified",report.seed_verified},{"round_seed_fresh_verified",report.seed_verification.completed},
    {"total",report.final_verification.score},{"ua",report.final_verification.ua_score},
    {"verified_total",report.final_verification.score},{"verified_ua",report.final_verification.ua_score},
    {"selected_partition",search.selected_partition},{"selected_derivation",search.selected_derivation},
    {"bnb",search.bnb},{"bounds",search.bounds},{"pruned_prefixes",search.pruned_prefixes},
    {"covered_derivations",search.covered_derivations},{"candidates_scored",search.candidates_scored},
    {"scoped_optimal",search.optimal},{"no_eligible_proposals",report.no_eligible},{"enriched",report.enriched},
    {"adopted",report.adopted},{"context_rebuilt",report.context_rebuilt},{"completed",report.completed},{"published",report.published},
    {"work",report.work},{"seed_work",report.seed_work},{"seed_validation_work",report.seed_validation_work},
    {"proposal_work",report.proposal_work},
    {"enrichment_work",report.enrichment_work},{"probe_work",report.probe_work},{"rebase_work",report.rebase_work},
    {"final_work",report.final_work},{"control_work",report.control_work},
    {"proposal_output_reserved_bytes",report.proposal_output_reserved_bytes},{"proposal_output_peak_sum",report.proposal_output_peak_sum},
    {"proposal_output_copy_bytes",report.proposal_output_copy_bytes},{"proposal_output_allocations",report.proposal_output_allocations},
    {"output_limit_bytes",report.output.limit_bytes},{"output_current_bytes",report.output.current_bytes},
    {"output_peak_bytes",report.output.peak_bytes},{"output_tracked_copy_bytes",report.output.tracked_copy_bytes},
    {"query_limit_bytes",report.query.limit_bytes},{"query_current_bytes",report.query.current_bytes},
    {"query_peak_bytes",report.query.peak_bytes},{"query_scratch_peak_bytes",report.query.scratch_peak_bytes},
    {"query_allocations",report.query.allocations},{"query_tracked_copy_bytes",report.query.tracked_copy_bytes},
    {"max_work",report.max_work},{"max_classes",report.max_classes},{"tile_classes",report.tile_classes},{"total_ns",report.total_ns}
  };
  if(!part_bank_response_status(output,owner,report.after,false,report.reserved_bytes)||
      !response_numbers(output,fields,sizeof(fields)/sizeof(*fields),false)||
      fprintf(output," round_seed_authority=%s",round_seed_authority_name(report.seed_authority))<0)return false;
  for(uint64_t i=0;i<report.proposals_completed;++i)if(!part_round_response_proposal(output,report.proposals[i],i))return false;
  return fputc('\n',output)!=EOF;
}
bool scaffold_trace_response(FILE* output,const char* name,const rs_scaffold_trace& trace) noexcept {
  for(const auto& part:trace.parts){
    if(fprintf(output,"rs_scaffold_part %s scope=fixed_scaffold_domain",name)<0)return false;
    const response_number fields[]{
      {"index",part.ordinal},{"carrier_cut",part.requested.cut},{"part_leaves",part.part_leaves},
      {"partition_begin",part.partition_begin},{"partition_count",part.partition_count},{"derivations",part.derivations},
      {"requested_partition",part.requested.partition},{"requested_left",part.requested.left},{"requested_right",part.requested.right},
      {"returned_partition",part.returned_partition},{"returned_left",part.returned_left},{"returned_right",part.returned_right}
    };
    if(!response_numbers(output,fields,sizeof(fields)/sizeof(*fields)))return false;
  }
  for(const auto& partition:trace.partitions){
    if(fprintf(output,"rs_scaffold_partition %s scope=fixed_scaffold_domain",name)<0)return false;
    const response_number fields[]{
      {"part",partition.part},{"index",partition.partition},{"left_leaves",partition.slot_leaves[0]},{"right_leaves",partition.slot_leaves[1]},
      {"left_options",partition.slot_options[0]},{"right_options",partition.slot_options[1]},
      {"derivation_offset",partition.derivation_offset},{"derivations",partition.derivations}
    };
    if(!response_numbers(output,fields,sizeof(fields)/sizeof(*fields)))return false;
  }
  return true;
}
bool scaffold_response(FILE* output,const char* name,const resident_rs_scaffold_report& report,const rs_scaffold_trace& trace) noexcept {
  if(!scaffold_trace_response(output,name,trace))return false;
  const auto& bounds=report.bounds;
  if(fprintf(output,"rs_scaffold_bounds %s status=%s outcome=%s scope=fixed_scaffold_closed_part_grammars carve=resolved_current_maximal_left_to_right tuple_policy=identity carrier_normalization=%s output_normalization=%s handle=%u:%llu",name,
      bounds.completed?"complete":"incomplete",bounds.completed?"complete":"retained_incomplete",normalization_name(report.normalization),normalization_name(report.output_normalization),
      report.result.slot,static_cast<unsigned long long>(report.result.generation))<0)return false;
  const bool interval=bounds.lower_bound_available&&bounds.witness_verified;
  const response_number fields[]{
    {"before_version",report.before.version},{"after_version",report.after.version},{"bank_donors",report.before.donor_count},
    {"min_leaves",report.min_leaves},{"max_leaves",report.max_leaves},{"parts",report.parts},
    {"carve_completed",report.carve_completed},{"carve_visited_forms",report.carve_visited_forms},{"carve_copy_bytes",report.carve_copy_bytes},
    {"no_ports",report.no_ports},{"source_count",bounds.source_count},{"sources_checked",bounds.sources_checked},{"pinned_sources",bounds.pinned_sources},
    {"parts_completed",bounds.parts_completed},{"classes",bounds.classes},{"sites",bounds.sites},{"logical_leaves",bounds.logical_leaves},
    {"partitions",bounds.partitions},{"slot_options",bounds.slot_options},{"derivations",bounds.derivations},{"count_available",bounds.count_available},
    {"compiled_nodes",bounds.compiled_nodes},{"compiled_partitions",bounds.compiled_partitions},
    {"compiled_slots",bounds.compiled_slots},{"compiled_alternatives",bounds.compiled_alternatives},
    {"lower_bound",bounds.lower_bound},{"upper_bound",bounds.upper_bound},{"fixed_total",bounds.fixed_total},
    {"interval_available",interval},{"gap",interval?bounds.upper_bound-bounds.lower_bound:0},
    {"total",bounds.upper_bound},{"ua",bounds.verification.ua_score},{"returned_verified",bounds.verification.completed},
    {"seed_total",bounds.seed_verification.score},{"seed_ua",bounds.seed_verification.ua_score},{"seed_verified",bounds.seed_verification.completed},
    {"selected_fresh_total",bounds.selected_verification.score},{"selected_fresh_ua",bounds.selected_verification.ua_score},
    {"selected_fresh_verified",bounds.selected_verification.completed},
    {"domain_complete",bounds.domain_complete},{"lower_bound_available",bounds.lower_bound_available},{"fixed_complete",bounds.fixed_complete},
    {"requested_identity",bounds.requested_identity},{"requested_complete",bounds.requested_complete},{"returned_identity",bounds.returned_identity},
    {"witness_verified",bounds.witness_verified},{"completed",bounds.completed},{"equal_bounds",bounds.equal_bounds},
    {"retained",report.retained},{"published",report.published},{"cancelled",report.cancelled},{"stop_error_code",uint64_t(report.stop_error.code)},
    {"work",report.work},{"carve_work",report.carve_work},{"control_work",report.control_work},{"kernel_work",report.kernel_work},
    {"binding_work",bounds.binding_work},{"compile_work",bounds.compile_work},{"seed_work",bounds.seed_work},
    {"envelope_work",bounds.envelope_work},{"fixed_work",bounds.fixed_work},{"selected_work",bounds.selected_work},
    {"kernel_control_work",bounds.control_work},{"verification_work_subset",bounds.verification_work},
    {"envelope_tiles",bounds.envelope_tiles},{"envelope_classes_completed",bounds.envelope_classes_completed},
    {"envelope_node_class_cells",bounds.envelope_node_class_cells},{"fixed_tiles",bounds.fixed_tiles},
    {"fixed_classes_completed",bounds.fixed_classes_completed},{"fixed_node_class_cells",bounds.fixed_node_class_cells},
    {"max_tile_classes",bounds.max_tile_classes},{"source_copy_bytes",bounds.source_copy_bytes},
    {"materialized_nodes",bounds.materialized_nodes},{"materialized_clade_members",bounds.materialized_clade_members},
    {"topology_copy_bytes",bounds.topology_copy_bytes},{"trace_copy_bytes",bounds.trace_copy_bytes},
    {"trace_capacity_bytes",bounds.trace_capacity_bytes},{"trace_charge_bytes",bounds.trace_charge_bytes},{"trace_completed",trace.completed},
    {"max_work",report.max_work},{"max_classes",report.max_classes},{"tile_classes",report.tile_classes},
    {"reserved_bytes",report.reserved_bytes},{"total_ns",report.total_ns}
  };
  return response_numbers(output,fields,sizeof(fields)/sizeof(*fields),false)&&
    part_bank_response_file_budget(output,report.controller,"controller")&&
    part_bank_response_file_budget(output,report.query,"query")&&
    part_bank_response_file_budget(output,report.output,"output")&&fputc('\n',output)!=EOF;
}
bool builder_fields(FILE* output,const rs_chart_builder_metrics& b) noexcept {
  const response_number fields[]{
    {"version",b.version},
    {"donors",b.donors},
    {"ports",b.ports},
    {"partitions",b.partitions},
    {"options",b.options},
    {"compiled_nodes",b.compiled_nodes},
    {"compiled_partitions",b.compiled_partitions},
    {"compiled_slots",b.compiled_slots},
    {"compiled_alternatives",b.compiled_alternatives},
    {"domain_current_bytes",b.domain_current_bytes},
    {"domain_peak_bytes",b.domain_peak_bytes},
    {"ready",b.ready},
  };
  return response_numbers(output,fields,sizeof(fields)/sizeof(*fields),false);
}
bool builder_update_response(FILE* output,const char* verb,const char* name,const rs_chart_builder_update_metrics& u) noexcept {
  if(fprintf(output,"%s %s",verb,name)<0||!builder_fields(output,u.after))return false;
  const response_number fields[]{
    {"before_version",u.before.version},
    {"work",u.work},
    {"compatibility_work",u.compatibility_work},
    {"index_work",u.index_work},
    {"selection_work",u.selection_work},
    {"delta_work",u.delta_work},
    {"family_work",u.family_work},
    {"compile_work",u.compile_work},
    {"control_work",u.control_work},
    {"copied_bytes",u.copied_bytes},
    {"growth_copied_bytes",u.growth_copied_bytes},
    {"changed_ports",u.changed_ports},
    {"rebuilt_ports",u.rebuilt_ports},
    {"reused_ports",u.reused_ports},
    {"rebuilt_families",u.rebuilt_families},
    {"reused_families",u.reused_families},
    {"new_source_maps",u.new_source_maps},
    {"reused_source_maps",u.reused_source_maps},
    {"compiled_nodes_new",u.compiled_nodes_new},
    {"compiled_nodes_shared",u.compiled_nodes_shared},
    {"attempted",u.attempted},
    {"completed",u.completed},
    {"changed",u.changed},
    {"source_added",u.source_added},
    {"whole_duplicate",u.whole_duplicate},
    {"domain_grew",u.domain_grew},
    {"root_rebuilt",u.root_rebuilt},
    {"cancelled",u.cancelled},
  };
  return response_numbers(output,fields,sizeof(fields)/sizeof(*fields));
}
bool builder_persistence_response(FILE* output,const char* verb,const char* name,const rs_chart_builder_persistence_metrics& p) noexcept {
  if(fprintf(output,"%s %s",verb,name)<0||!builder_fields(output,p.builder))return false;
  const response_number fields[]{
    {"work",p.work},
    {"io_work",p.io_work},
    {"identity_work",p.identity_work},
    {"structure_work",p.structure_work},
    {"rebuild_work",p.rebuild_work},
    {"bytes",p.bytes},
    {"mapped_bytes",p.mapped_bytes},
    {"copy_bytes",p.copy_bytes},
    {"io_peak_bytes",p.io_peak_bytes},
    {"attempted",p.attempted},
    {"completed",p.completed},
    {"published",p.published},
    {"restored",p.restored},
    {"integrity_checked",p.integrity_checked},
    {"snapshot_matched",p.snapshot_matched},
    {"cancelled",p.cancelled},
  };
  return response_numbers(output,fields,sizeof(fields)/sizeof(*fields));
}
bool builder_status_response(FILE* output,const char* name,workspace& w,rs_chart_builder_handle h,
    const rs_chart_builder_metrics& b,error& err) noexcept {
  if(fprintf(output,"rs_chart_builder_status %s",name)<0||!builder_fields(output,b)||fputc('\n',output)==EOF)return false;
  for(uint64_t i=0;i<b.ports;++i){
    rs_chart_builder_port_metrics p{};if(!w.inspect_rs_chart_builder_port(h,i,p,err))return false;
    if(fprintf(output,"rs_chart_builder_port %s",name)<0)return false;
    const response_number fields[]{
      {"ordinal",p.ordinal},
      {"carrier_cut",p.carrier_cut},
      {"parent",p.parent},
      {"depth",p.depth},
      {"leaves",p.leaves},
      {"partitions",p.partitions},
      {"options",p.options},
      {"derivations",p.derivations},
      {"family_revision",p.family_revision},
      {"compiled_revision",p.compiled_revision},
    };
    if(!response_numbers(output,fields,sizeof(fields)/sizeof(*fields)))return false;
  }
  return true;
}
bool builder_search_response(FILE* output,const char* name,const resident_rs_chart_builder_search_report& r) noexcept {
  if(fprintf(output,"rs_chart_builder_search %s",name)<0)return false;
  const response_number domain[]{
    {"version",r.version},{"projection_work",r.projection_work},
    {"projection_copy_bytes",r.projection_copy_bytes},{"shared_domain_bytes",r.shared_domain_bytes}
  };
  if(!response_numbers(output,domain,sizeof(domain)/sizeof(*domain),false))return false;
  const auto& s=r.session.progress;
  const auto phase=s.phase==rs_chart_session_phase::paused?"paused":s.phase==rs_chart_session_phase::complete?"complete":
    s.phase==rs_chart_session_phase::stopped?"stopped":s.phase==rs_chart_session_phase::finished?"finished":"unavailable";
  if(fprintf(output," phase=%s",phase)<0)return false;
  const response_number fields[]{
    {"work",s.work},{"prefixes_completed",s.prefixes_completed},{"next_depth",s.next_depth},
    {"next_ordinal",s.next_ordinal},{"retained_budget",s.retained_budget},
    {"total",s.search.upper_bound},{"ua",s.search.verification.ua_score}
  };
  return response_numbers(output,fields,sizeof(fields)/sizeof(*fields));
}
bool chart_response(FILE* output,const char* name,const resident_rs_chart_report& report,const rs_chart_trace& trace) noexcept {
  for(const auto& part:trace.domain.parts){
    if(fprintf(output,"rs_chart_part %s scope=laminar_common_closed_chart",name)<0)return false;
    const response_number fields[]{
      {"index",part.ordinal},{"carrier_cut",part.requested.cut},{"part_leaves",part.part_leaves},
      {"partition_begin",part.partition_begin},{"partition_count",part.partition_count},{"derivations",part.derivations},
      {"requested_partition",part.requested.partition},{"requested_left",part.requested.left},{"requested_right",part.requested.right},
      {"returned_partition",part.returned_partition},{"returned_left",part.returned_left},{"returned_right",part.returned_right}
    };
    if(!response_numbers(output,fields,sizeof(fields)/sizeof(*fields)))return false;
  }
  for(const auto& part:trace.domain.partitions){
    if(fprintf(output,"rs_chart_partition %s scope=laminar_common_closed_chart",name)<0)return false;
    const response_number fields[]{
      {"part",part.part},{"index",part.partition},{"left_leaves",part.slot_leaves[0]},{"right_leaves",part.slot_leaves[1]},
      {"left_options",part.slot_options[0]},{"right_options",part.slot_options[1]},
      {"derivation_offset",part.derivation_offset},{"derivations",part.derivations}
    };
    if(!response_numbers(output,fields,sizeof(fields)/sizeof(*fields)))return false;
  }
  for(const auto& row:trace.hierarchy){
    if(fprintf(output,"rs_chart_hierarchy %s scope=laminar_common_closed_chart",name)<0)return false;
    const response_number fields[]{
      {"index",row.ordinal},{"parent",row.parent},{"depth",row.depth},{"compiled_node",row.compiled_node}
    };
    if(!response_numbers(output,fields,sizeof(fields)/sizeof(*fields)))return false;
  }
  const auto& chart=report.chart;const auto& bounds=chart.bounds;
  if(fprintf(output,"rs_chart_bounds %s status=%s outcome=%s scope=laminar_common_closed_chart selection=all_current_common_proper_left_to_right tuple_policy=identity derivation_count=raw_source_option_product carrier_normalization=%s output_normalization=%s handle=%u:%llu",name,
      bounds.completed?"complete":"incomplete",bounds.completed?"complete":"retained_incomplete",
      normalization_name(report.normalization),normalization_name(report.output_normalization),report.result.slot,
      static_cast<unsigned long long>(report.result.generation))<0)return false;
  const bool interval=bounds.lower_bound_available&&bounds.witness_verified;
  const response_number fields[]{
    {"before_version",report.before.version},{"after_version",report.after.version},{"bank_donors",report.before.donor_count},
    {"min_leaves",report.min_leaves},{"max_leaves",report.max_leaves},{"selected_by_band",chart.selected_by_band},
    {"selection_completed",chart.selection_completed},{"candidates",chart.candidates},{"common_ports",chart.common_ports},{"excluded_ports",chart.excluded_ports},
    {"parts",bounds.part_count},{"parts_completed",bounds.parts_completed},{"maximal_ports",chart.maximal_ports},
    {"nested_ports",chart.nested_ports},{"max_depth",chart.max_depth},{"covered_leaves",chart.covered_leaves},{"outside_leaves",chart.outside_leaves},
    {"source_count",bounds.source_count},{"sources_checked",bounds.sources_checked},{"pinned_sources",bounds.pinned_sources},
    {"carrier_nodes",chart.carrier_nodes},{"source_maps",chart.source_maps},{"source_map_nodes",chart.source_map_nodes},{"source_map_matches",chart.source_map_matches},
    {"classes",bounds.classes},{"sites",bounds.sites},{"logical_leaves",bounds.logical_leaves},
    {"partitions",bounds.partitions},{"slot_options",bounds.slot_options},{"derivations",bounds.derivations},{"count_available",bounds.count_available},
    {"unique_whole_count",chart.unique_whole_count},{"unique_whole_count_available",chart.unique_whole_count_available},
    {"compiled_nodes",bounds.compiled_nodes},{"compiled_partitions",bounds.compiled_partitions},
    {"compiled_slots",bounds.compiled_slots},{"compiled_alternatives",bounds.compiled_alternatives},
    {"context_nodes",chart.context_nodes},{"child_references",chart.child_references},
    {"lower_bound",bounds.lower_bound},{"upper_bound",bounds.upper_bound},{"fixed_total",bounds.fixed_total},
    {"interval_available",interval},{"gap",interval?bounds.upper_bound-bounds.lower_bound:0},
    {"total",bounds.upper_bound},{"ua",bounds.verification.ua_score},{"returned_verified",bounds.verification.completed},
    {"seed_total",bounds.seed_verification.score},{"seed_ua",bounds.seed_verification.ua_score},{"seed_verified",bounds.seed_verification.completed},
    {"selected_fresh_total",bounds.selected_verification.score},{"selected_fresh_ua",bounds.selected_verification.ua_score},
    {"selected_fresh_verified",bounds.selected_verification.completed},
    {"domain_complete",bounds.domain_complete},{"lower_bound_available",bounds.lower_bound_available},{"fixed_complete",bounds.fixed_complete},
    {"requested_identity",bounds.requested_identity},{"requested_complete",bounds.requested_complete},{"returned_identity",bounds.returned_identity},
    {"witness_verified",bounds.witness_verified},{"completed",bounds.completed},{"equal_bounds",bounds.equal_bounds},
    {"retained",report.retained},{"published",report.published},{"cancelled",report.cancelled},{"stop_error_code",uint64_t(report.stop_error.code)},
    {"work",report.work},{"control_work",report.control_work},{"kernel_work",report.kernel_work},{"selection_work",chart.selection_work},
    {"selection_compatibility_work_subset",chart.selection_compatibility_work},{"bounds_work",bounds.work},
    {"binding_work",bounds.binding_work},{"compile_work",bounds.compile_work},{"hierarchy_work_subset",chart.hierarchy_work},{"source_map_work_subset",chart.source_map_work},
    {"seed_work",bounds.seed_work},{"envelope_work",bounds.envelope_work},{"fixed_work",bounds.fixed_work},{"selected_work",bounds.selected_work},
    {"kernel_control_work",bounds.control_work},{"verification_work_subset",bounds.verification_work},
    {"envelope_tiles",bounds.envelope_tiles},{"envelope_classes_completed",bounds.envelope_classes_completed},{"envelope_node_class_cells",bounds.envelope_node_class_cells},
    {"fixed_tiles",bounds.fixed_tiles},{"fixed_classes_completed",bounds.fixed_classes_completed},{"fixed_node_class_cells",bounds.fixed_node_class_cells},
    {"max_tile_classes",bounds.max_tile_classes},{"source_copy_bytes",chart.source_copy_bytes},{"selection_copy_bytes_subset",chart.selection_copy_bytes},
    {"report_copy_bytes",report.report_copy_bytes},{"input_copy_bytes",report.input_copy_bytes},
    {"materialized_nodes",bounds.materialized_nodes},{"materialized_clade_members",bounds.materialized_clade_members},{"topology_copy_bytes",bounds.topology_copy_bytes},
    {"trace_copy_bytes",chart.trace_copy_bytes},{"domain_trace_copy_bytes_subset",bounds.trace_copy_bytes},
    {"hierarchy_trace_copy_bytes_subset",trace.hierarchy_copy_bytes},{"trace_capacity_bytes",chart.trace_capacity_bytes},
    {"trace_charge_bytes",chart.trace_charge_bytes},{"trace_completed",trace.completed},
    {"max_work",report.max_work},{"max_classes",report.max_classes},{"tile_classes",report.tile_classes},{"reserved_bytes",report.reserved_bytes},{"total_ns",report.total_ns}
  };
  return response_numbers(output,fields,sizeof(fields)/sizeof(*fields),false)&&
    part_bank_response_file_budget(output,report.controller,"controller")&&
    part_bank_response_file_budget(output,report.query,"query")&&
    part_bank_response_file_budget(output,report.output,"output")&&fputc('\n',output)!=EOF;
}
bool chart_prefix_response(FILE* output,const char* name,const resident_rs_chart_prefix_report& report,
    const rs_chart_prefix_trace& trace) noexcept {
  for(const auto& part:trace.initial.domain.parts){
    if(fprintf(output,"rs_chart_prefix_part %s scope=global_initial_chart",name)<0)return false;
    const response_number fields[]{
      {"index",part.ordinal},{"carrier_cut",part.requested.cut},{"part_leaves",part.part_leaves},
      {"partition_begin",part.partition_begin},{"partition_count",part.partition_count},{"derivations",part.derivations},
      {"requested_partition",part.requested.partition},{"requested_left",part.requested.left},{"requested_right",part.requested.right},
      {"returned_partition",part.returned_partition},{"returned_left",part.returned_left},{"returned_right",part.returned_right}
    };
    if(!response_numbers(output,fields,sizeof(fields)/sizeof(*fields)))return false;
  }
  for(const auto& part:trace.initial.domain.partitions){
    if(fprintf(output,"rs_chart_prefix_partition %s scope=global_initial_chart",name)<0)return false;
    const response_number fields[]{
      {"part",part.part},{"index",part.partition},{"left_leaves",part.slot_leaves[0]},{"right_leaves",part.slot_leaves[1]},
      {"left_options",part.slot_options[0]},{"right_options",part.slot_options[1]},
      {"derivation_offset",part.derivation_offset},{"derivations",part.derivations}
    };
    if(!response_numbers(output,fields,sizeof(fields)/sizeof(*fields)))return false;
  }
  for(const auto& row:trace.initial.hierarchy){
    if(fprintf(output,"rs_chart_prefix_hierarchy %s scope=global_initial_chart",name)<0)return false;
    const response_number fields[]{
      {"index",row.ordinal},{"parent",row.parent},{"depth",row.depth},{"compiled_node",row.compiled_node}
    };
    if(!response_numbers(output,fields,sizeof(fields)/sizeof(*fields)))return false;
  }
  for(const auto& row:trace.assigned){
    if(fprintf(output,"rs_chart_prefix_assignment %s scope=queried_raw_prefix",name)<0)return false;
    const response_number fields[]{
      {"index",row.ordinal},{"carrier_cut",row.cut},{"partition",row.partition},{"left",row.left},{"right",row.right}
    };
    if(!response_numbers(output,fields,sizeof(fields)/sizeof(*fields)))return false;
  }
  const auto& prefix=report.prefix;const auto& initial=prefix.initial;const auto& bounds=initial.bounds;
  const char* origin=!prefix.prefix_lower_bound_available?"unavailable":prefix.reused_initial_bound?"initial_root":"prefix_dp";
  if(fprintf(output,"rs_chart_prefix_bounds %s status=%s outcome=%s scope=laminar_common_closed_chart bound_scope=assigned_port_prefix_full_classes returned_scope=global_identity prefix_input=ranked_u64 bound_origin=%s selection=all_current_common_proper_left_to_right derivation_count=raw_source_option_product carrier_normalization=%s output_normalization=%s handle=%u:%llu",name,
      prefix.completed?"complete":"incomplete",prefix.completed?"complete":"retained_incomplete",origin,
      normalization_name(report.normalization),normalization_name(report.output_normalization),report.result.slot,
      static_cast<unsigned long long>(report.result.generation))<0)return false;
  const response_number fields[]{
    {"before_version",report.before.version},{"after_version",report.after.version},{"bank_donors",report.before.donor_count},
    {"min_leaves",report.min_leaves},{"max_leaves",report.max_leaves},{"prefix_count",prefix.prefix_count},
    {"prefix_ordinal",prefix.prefix_ordinal},{"prefix_ordinal_available",prefix.prefix_ordinal_available},{"ranked",prefix.ranked},
    {"prefix_validated",prefix.prefix_validated},{"complete_assignment",prefix.complete_assignment},
    {"suffix_derivations",prefix.suffix_derivations},{"suffix_count_available",prefix.suffix_count_available},
    {"prefix_lower_bound",prefix.prefix_lower_bound},{"prefix_lower_bound_available",prefix.prefix_lower_bound_available},
    {"prefix_refuted",prefix.prefix_refuted},{"returned_prefix_witness",prefix.returned_prefix_witness},
    {"reused_initial_bound",prefix.reused_initial_bound},{"prefix_completed",prefix.completed},
    {"global_upper_bound",prefix.global_upper_bound},{"global_ua",prefix.global_ua_score},
    {"global_witness_verified",prefix.witness_verified},{"total",prefix.global_upper_bound},{"ua",prefix.global_ua_score},
    {"returned_verified",bounds.verification.completed},{"initial_lower_bound",bounds.lower_bound},
    {"initial_lower_bound_available",bounds.lower_bound_available},{"initial_upper_bound",bounds.upper_bound},
    {"initial_fixed_total",bounds.fixed_total},{"initial_completed",bounds.completed},{"initial_equal_bounds",bounds.equal_bounds},
    {"initial_requested_identity",bounds.requested_identity},{"initial_requested_complete",bounds.requested_complete},
    {"initial_returned_identity",bounds.returned_identity},{"initial_witness_verified",bounds.witness_verified},
    {"seed_total",bounds.seed_verification.score},{"seed_ua",bounds.seed_verification.ua_score},{"seed_verified",bounds.seed_verification.completed},
    {"selected_fresh_total",bounds.selected_verification.score},{"selected_fresh_ua",bounds.selected_verification.ua_score},
    {"selected_fresh_verified",bounds.selected_verification.completed},
    {"selected_by_band",initial.selected_by_band},{"selection_completed",initial.selection_completed},
    {"candidates",initial.candidates},{"common_ports",initial.common_ports},{"excluded_ports",initial.excluded_ports},
    {"parts",bounds.part_count},{"parts_completed",bounds.parts_completed},{"maximal_ports",initial.maximal_ports},
    {"nested_ports",initial.nested_ports},{"max_depth",initial.max_depth},
    {"covered_leaves",initial.covered_leaves},{"outside_leaves",initial.outside_leaves},
    {"source_count",bounds.source_count},{"sources_checked",bounds.sources_checked},{"pinned_sources",bounds.pinned_sources},
    {"carrier_nodes",initial.carrier_nodes},{"source_maps",initial.source_maps},{"source_map_nodes",initial.source_map_nodes},
    {"source_map_matches",initial.source_map_matches},{"classes",bounds.classes},{"sites",bounds.sites},{"logical_leaves",bounds.logical_leaves},
    {"partitions",bounds.partitions},{"slot_options",bounds.slot_options},{"derivations",bounds.derivations},{"count_available",bounds.count_available},
    {"unique_whole_count",initial.unique_whole_count},{"unique_whole_count_available",initial.unique_whole_count_available},
    {"compiled_nodes",bounds.compiled_nodes},{"compiled_partitions",bounds.compiled_partitions},
    {"compiled_slots",bounds.compiled_slots},{"compiled_alternatives",bounds.compiled_alternatives},
    {"context_nodes",initial.context_nodes},{"child_references",initial.child_references},{"domain_complete",bounds.domain_complete},
    {"retained",report.retained},{"published",report.published},{"cancelled",report.cancelled},{"stop_error_code",uint64_t(report.stop_error.code)},
    {"work",report.work},{"control_work",report.control_work},{"kernel_work",report.kernel_work},{"initial_work",initial.work},
    {"prefix_setup_work",prefix.setup_work},{"prefix_work",prefix.prefix_work},{"prefix_control_work",prefix.control_work},
    {"initial_selection_work",initial.selection_work},{"initial_bounds_work",bounds.work},
    {"initial_selection_compatibility_work_subset",initial.selection_compatibility_work},
    {"initial_binding_work",bounds.binding_work},{"initial_compile_work",bounds.compile_work},
    {"initial_hierarchy_work_subset",initial.hierarchy_work},{"initial_source_map_work_subset",initial.source_map_work},
    {"initial_seed_work",bounds.seed_work},{"initial_envelope_work",bounds.envelope_work},{"initial_fixed_work",bounds.fixed_work},
    {"initial_selected_work",bounds.selected_work},{"initial_control_work",bounds.control_work},{"verification_work_subset",bounds.verification_work},
    {"initial_envelope_tiles",bounds.envelope_tiles},{"initial_envelope_classes_completed",bounds.envelope_classes_completed},
    {"initial_envelope_node_class_cells",bounds.envelope_node_class_cells},
    {"initial_fixed_tiles",bounds.fixed_tiles},{"initial_fixed_classes_completed",bounds.fixed_classes_completed},
    {"initial_fixed_node_class_cells",bounds.fixed_node_class_cells},{"max_tile_classes",bounds.max_tile_classes},
    {"prefix_tiles",prefix.tiles},{"prefix_classes_completed",prefix.classes_completed},{"prefix_node_class_cells",prefix.node_class_cells},
    {"source_copy_bytes",prefix.source_copy_bytes},{"initial_source_copy_bytes_subset",initial.source_copy_bytes},
    {"extra_copy_bytes_subset",prefix.extra_copy_bytes},{"report_copy_bytes",report.report_copy_bytes},{"input_copy_bytes",report.input_copy_bytes},
    {"materialized_nodes",bounds.materialized_nodes},{"materialized_clade_members",bounds.materialized_clade_members},{"topology_copy_bytes",bounds.topology_copy_bytes},
    {"trace_copy_bytes",prefix.trace_copy_bytes},{"initial_trace_copy_bytes_subset",initial.trace_copy_bytes},
    {"assigned_trace_copy_bytes_subset",trace.assigned_copy_bytes},{"trace_capacity_bytes",prefix.trace_capacity_bytes},
    {"trace_charge_bytes",prefix.trace_charge_bytes},{"initial_trace_completed",trace.initial.completed},{"trace_completed",trace.completed},
    {"max_work",report.max_work},{"max_classes",report.max_classes},{"tile_classes",report.tile_classes},{"reserved_bytes",report.reserved_bytes},{"total_ns",report.total_ns}
  };
  return response_numbers(output,fields,sizeof(fields)/sizeof(*fields),false)&&
    part_bank_response_file_budget(output,report.controller,"controller")&&
    part_bank_response_file_budget(output,report.query,"query")&&
    part_bank_response_file_budget(output,report.output,"output")&&fputc('\n',output)!=EOF;
}
const char* chart_optimize_stop_name(rs_chart_optimize_stop stop) noexcept {
  switch(stop){
    case rs_chart_optimize_stop::none:return "none";
    case rs_chart_optimize_stop::root_bound:return "root_bound";
    case rs_chart_optimize_stop::exhausted:return "exhausted";
    case rs_chart_optimize_stop::prefix_limit:return "prefix_limit";
    case rs_chart_optimize_stop::witness_limit:return "witness_limit";
    case rs_chart_optimize_stop::resource_limit:return "resource_limit";
    case rs_chart_optimize_stop::cancelled:return "cancelled";
    case rs_chart_optimize_stop::invalid:return "invalid";
  }
  return "none";
}
bool conditional_builder_fields(FILE* output,const rs_conditional_chart_metrics& m,bool persistence=false) noexcept {
  const response_number fields[]{
    {"version",m.owner.version},
    {"donors",m.owner.donors},
    {"ports",m.owner.ports},
    {"mandatory_ports",m.mandatory_ports},
    {"optional_ports",m.optional_ports},
    {"partitions",m.owner.partitions},
    {"options",m.owner.options},
    {"compiled_nodes",m.owner.compiled_nodes},
    {"compiled_partitions",m.owner.compiled_partitions},
    {"compiled_slots",m.owner.compiled_slots},
    {"compiled_alternatives",m.owner.compiled_alternatives},
    {"active_words_available",m.active_words_available},
    {"active_words",m.active_words_available?m.active_words:0},
    {"domain_current_bytes",m.owner.domain_current_bytes},
    {persistence?"builder_domain_peak_bytes":"domain_peak_bytes",m.owner.domain_peak_bytes},
    {"ready",m.owner.ready},
  };
  return response_numbers(output,fields,sizeof(fields)/sizeof(*fields),false);
}
bool conditional_update_response(FILE* output,const char* verb,const char* name,const rs_conditional_chart_update_metrics& c) noexcept {
  const auto& u=c.update;
  const rs_conditional_chart_metrics m{u.after,c.mandatory_ports,c.optional_ports,c.after_active_words,c.after_active_words_available};
  if(fprintf(output,"%s %s",verb,name)<0||!conditional_builder_fields(output,m))return false;
  const response_number fields[]{
    {"before_version",u.before.version},
    {"work",u.work},
    {"compatibility_work",u.compatibility_work},
    {"index_work",u.index_work},
    {"selection_work",u.selection_work},
    {"delta_work",u.delta_work},
    {"family_work",u.family_work},
    {"compile_work",u.compile_work},
    {"control_work",u.control_work},
    {"normalization_work",c.normalization_work},
    {"copied_bytes",u.copied_bytes},
    {"growth_copied_bytes",u.growth_copied_bytes},
    {"changed_ports",u.changed_ports},
    {"rebuilt_ports",u.rebuilt_ports},
    {"reused_ports",u.reused_ports},
    {"rebuilt_families",u.rebuilt_families},
    {"reused_families",u.reused_families},
    {"new_source_maps",u.new_source_maps},
    {"reused_source_maps",u.reused_source_maps},
    {"compiled_nodes_new",u.compiled_nodes_new},
    {"compiled_nodes_shared",u.compiled_nodes_shared},
    {"candidate_contexts",c.candidate_contexts},
    {"canonical_contexts",c.canonical_contexts},
    {"before_active_words_available",c.before_active_words_available},
    {"before_active_words",c.before_active_words_available?c.before_active_words:0},
    {"after_active_words_available",c.after_active_words_available},
    {"after_active_words",c.after_active_words_available?c.after_active_words:0},
    {"attempted",u.attempted},
    {"completed",u.completed},
    {"changed",u.changed},
    {"source_added",u.source_added},
    {"whole_duplicate",u.whole_duplicate},
    {"domain_grew",u.domain_grew},
    {"root_rebuilt",u.root_rebuilt},
    {"cancelled",u.cancelled},
  };
  return response_numbers(output,fields,sizeof(fields)/sizeof(*fields));
}
bool conditional_builder_status_response(FILE* output,const char* name,workspace& w,rs_conditional_chart_builder_handle h,
    const rs_conditional_chart_metrics& m,error& err) noexcept {
  if(fprintf(output,"rs_conditional_chart_builder_status %s",name)<0||!conditional_builder_fields(output,m)||fputc('\n',output)==EOF)return false;
  for(uint64_t i=0;i<m.owner.ports;++i){rs_conditional_port_metrics p{};
    if(!w.inspect_rs_conditional_chart_builder_port(h,i,p,err)||fprintf(output,"rs_conditional_chart_port %s",name)<0)return false;
  const response_number first[]{
    {"ordinal",p.ordinal},
    {"carrier_preorder",p.carrier_preorder},
    {"carrier_cut",p.carrier_cut},
  };
    if(!response_numbers(output,first,sizeof(first)/sizeof(*first),false)||fprintf(output," role=%s",p.role==rs_conditional_port_role::mandatory?"mandatory":"optional")<0)return false;
  const response_number last[]{
    {"parent",p.parent},
    {"depth",p.depth},
    {"leaves",p.leaves},
    {"partitions",p.partitions},
    {"local_selectors",p.local_selectors},
    {"active_words_available",p.active_words_available},
    {"active_words",p.active_words_available?p.active_words:0},
    {"family_revision",p.family_revision},
    {"compiled_revision",p.compiled_revision},
  };
    if(!response_numbers(output,last,sizeof(last)/sizeof(*last)))return false;
  }
  return true;
}
const char* conditional_status_name(rs_status status) noexcept {
  switch(status){case rs_status::unavailable:return "unavailable";case rs_status::ready:return "ready";
    case rs_status::complete:return "complete";case rs_status::incomplete:return "incomplete";
    case rs_status::invalid:return "invalid";case rs_status::unsupported:return "unsupported";}
  return "unavailable";
}
const char* conditional_error_name(errc code) noexcept {
  switch(code){case errc::none:return "none";case errc::io:return "io";case errc::malformed:return "malformed";
    case errc::overflow:return "overflow";case errc::resource_limit:return "resource_limit";
    case errc::unsupported:return "unsupported";case errc::invalid_graph:return "invalid_graph";}
  return "invalid_graph";
}
bool local_domain_fields(FILE* output,const rs_local_domain_metrics& m,bool qualify_memory=false) noexcept {
  const response_number fields[]{
    {"revision",m.revision},{"leaves",m.leaves},{"sites",m.sites},{"classes",m.classes},
    {"ports",m.ports},{"partitions",m.partitions},{"contexts",m.contexts},
    {"logical_local_entries",m.logical_local_entries},{"legacy_donors",m.legacy_donors},
    {"carrier_handles",m.carrier_handles},{"whole_backings",m.whole_backings},
    {"loci",m.loci},{"moves",m.moves},{"starts",m.starts},{"adoptions",m.adoptions},
    {"next_rng",m.next_rng},{"total",m.score},{"ua",m.ua},{"new_contexts",m.new_contexts},
    {"changed_parts",m.changed_parts},{"no_change",m.no_change},{"outside_changed_rows",m.outside_projections},
    {"retired_ports",m.retired_ports},{"retired_contexts",m.retired_contexts},
    {"W_limit",m.allowances.work_limit},{"W_spent",m.allowances.work_spent},
    {"P_limit",m.allowances.persistence_limit},{"P_spent",m.allowances.persistence_spent},
    {"work",m.work},{"copy_bytes",m.copy_bytes},
    {qualify_memory?"summary_domain_current_bytes":"domain_current_bytes",m.domain_current_bytes},
    {qualify_memory?"summary_domain_peak_bytes":"domain_peak_bytes",m.domain_peak_bytes},
    {qualify_memory?"summary_controller_current_bytes":"controller_current_bytes",m.controller_current_bytes},
    {"ready",m.ready},{"completed",m.completed},{"retained",m.retained},{"boundary_published",m.published},{"cancelled",m.cancelled}
  };
  return response_numbers(output,fields,sizeof(fields)/sizeof(*fields),false);
}
const char* local_query_outcome_name(rs_scaffold_outcome outcome) noexcept {
  return outcome==rs_scaffold_outcome::complete?"complete":
    outcome==rs_scaffold_outcome::retained_incomplete?"retained_incomplete":"unavailable";
}
bool local_query_summary_response(FILE* output,const char* name,const rs_local_query_summary& summary) noexcept {
  const auto& last=summary.last;
  if(fprintf(output,"rs_local_domain_query_summary %s last_outcome=%s last_stop=%s",name,
      local_query_outcome_name(last.outcome),chart_optimize_stop_name(last.stop))<0)return false;
  const response_number fields[]{
    {"query_attempts",summary.attempts},{"query_finished",summary.finished},{"query_failures",summary.failures},
    {"query_adoptions",summary.adoptions},{"query_work",summary.work},{"last_present",summary.attempts!=0},
    {"last_ordinal",last.ordinal},{"last_input_revision",last.input_revision},{"last_result_revision",last.result_revision},
    {"last_loci",last.loci},{"last_before_W",last.before_work},{"last_after_W",last.after_work},{"last_work",last.work},
    {"last_before_total",last.before_total},{"last_before_ua",last.before_ua},
    {"last_after_total",last.after_total},{"last_after_ua",last.after_ua},
    {"last_candidate_total",last.candidate_total},{"last_candidate_ua",last.candidate_ua},
    {"last_rank_available",last.rank_available},{"last_rank",last.rank_available?last.rank:0},
    {"last_rank_revision",last.input_revision},{"last_verified",last.verified},
    {"last_search_completed",last.search_completed},{"last_optimal",last.optimal},
    {"last_adopted",last.adopted},{"last_cancelled",last.cancelled}
  };
  return response_numbers(output,fields,sizeof(fields)/sizeof(*fields));
}
bool local_batch_response(FILE* output,const rs_local_spr_batch_metrics& b) noexcept {
  const response_number fields[]{{"batch_requested",b.requested},{"batch_max_cuts_used",b.max_cuts_used},
    {"batches_started",b.batches_started},{"batches_completed",b.batches_completed},
    {"batch_freezes",b.freezes},{"batch_cut_replays",b.cut_replays},{"batch_target_rows",b.target_rows},
    {"batch_copy_bytes",b.copy_bytes},{"batch_metadata_capacity_bytes",b.metadata_capacity_bytes},
    {"batch_subtotal_capacity_bytes",b.subtotal_capacity_bytes},{"batch_outside_capacity_bytes",b.outside_capacity_bytes}};
  return response_numbers(output,fields,sizeof(fields)/sizeof(*fields),false);
}
bool local_continuation_record_response(FILE* output,const char* name,
    const rs_local_continuation_metrics& metrics) noexcept {
  const auto& r=metrics.admission;
  if(fprintf(output,"rs_local_domain_continuation %s",name)<0)return false;
  const response_number fields[]{
    {"present",r.present},{"revision",r.revision},{"query_ordinal",r.query_ordinal},
    {"joint_trials",r.joint_trials},{"old_ceiling",r.old_ceiling},{"new_ceiling",r.new_ceiling},
    {"before_W",r.before_work},{"after_W",r.after_work},{"work",r.work}};
  return response_numbers(output,fields,sizeof(fields)/sizeof(*fields));
}
bool local_domain_response(FILE* output,const char* verb,const char* name,workspace& owner,
    const resident_rs_local_domain_report& report,error& err,bool rows=true) noexcept {
  const auto& m=report.domain;
  const auto* status=m.outcome==rs_local_spr_outcome::complete?"complete":
    m.outcome==rs_local_spr_outcome::retained_incomplete?"retained_incomplete":"unavailable";
  if(fprintf(output,"%s %s status=%s local_authority=structural_contextual whole_authority=%s stop_error=%s",
      verb,name,status,m.ready?"current_fresh_verified":"unavailable",conditional_error_name(m.stop_error.code))<0||!local_domain_fields(output,m))return false;
  const response_number tail[]{{"handle",report.handle.generation},{"reserved_bytes",report.reserved_bytes},
    {"source_preparation_work",report.source_preparation_work},{"total_ns",report.total_ns},{"workspace_published",report.published}};
  if(!response_numbers(output,tail,sizeof(tail)/sizeof(*tail)))return false;
  if(rows&&report.handle.owner){
    rs_locus_trajectory_limits policy{};rs_local_experiment_geometry geometry{};
    if(!owner.inspect_rs_local_domain_policy(report.handle,policy,geometry,err)||
       fprintf(output,"rs_local_domain_policy %s kind=%s",name,
         policy.experiment==rs_locus_experiment_kind::scaffold?"scaffold":policy.experiment==rs_locus_experiment_kind::continued_large?"continued_large":
         policy.experiment==rs_locus_experiment_kind::large?"large":policy.experiment==rs_locus_experiment_kind::moderate?"moderate":"legacy")<0)return false;
    const response_number fields[]{{"min_leaves",policy.whole.min_leaves},{"max_leaves",policy.whole.max_leaves},
      {"max_loci",policy.max_loci},{"starts",policy.search.starts},{"sweeps",policy.search.max_sweeps},
      {"perturbations",policy.search.perturbations},{"cut_batch",policy.search.local.cut_batch},
      {"max_nodes",policy.search.local.max_nodes},{"local_nodes_bound",geometry.local_nodes},
      {"raw_moves_bound",geometry.raw_moves},{"per_locus_trials_bound",geometry.per_locus_trials},
      {"cumulative_trials",geometry.cumulative_trials},{"maximum_history_members",geometry.maximum_history_members}};
    if(!response_numbers(output,fields,sizeof(fields)/sizeof(*fields)))return false;
    if(policy.experiment==rs_locus_experiment_kind::continued_large){
      resident_rs_local_continuation_report continuation{};
      if(!owner.inspect_rs_local_continuation(report.handle,continuation,err)||
         !local_continuation_record_response(output,name,continuation.continuation))return false;
    }
  }
  if(!strcmp(verb,"rs_local_domain_experiment")||!strcmp(verb,"rs_local_domain_large_experiment")||
      !strcmp(verb,"rs_local_domain_large_experiment_from_fold")||!strcmp(verb,"rs_local_domain_scaffold")||
      !strcmp(verb,"rs_local_domain_scaffold_spr")){
    if(fprintf(output,"%s_bootstrap %s",verb,name)<0)return false;
    const response_number fields[]{{"input_opened",report.experiment_input_opened},{"loaded",report.experiment_loaded},
      {"finalized",report.experiment_finalized},{"persistence_work",report.experiment_persistence_work},
      {"from_fold",report.experiment_from_fold},{"replaced_owner",report.experiment_replaced_owner},
      {"source_backings",report.experiment_source_backings},{"source_providers",report.experiment_source_providers},
      {"plan_work",report.experiment_plan_work},{"copy_bytes",report.experiment_copy_bytes},
      {"native_clade_repair_work",report.native_clade_repair_work},{"native_clade_repair_limit",report.native_clade_repair_limit},
      {"preparation_work",report.experiment_preparation.work},{"verification_work",report.experiment_verification.work},
      {"verification_completed",report.experiment_verification.completed},
      {"total",report.experiment_verification.score},{"ua",report.experiment_verification.ua_score}};
    if(!response_numbers(output,fields,sizeof(fields)/sizeof(*fields),false))return false;
    const char* roles[]{"writer","reload_graph","reload_fold","query","io"};
    for(unsigned i=0;i<5;++i)if(!part_bank_response_file_budget(output,report.experiment_temporary[i],roles[i]))return false;
    if(fprintf(output," query_reservation_additive=0\n")<0)return false;
  }
  if(!rows||!report.handle.owner)return true;
  for(uint64_t i=0;i<m.loci;++i){rs_local_locus_metrics row{};
    if(!owner.inspect_rs_local_domain_locus(report.handle,i,row,err)||fprintf(output,"rs_local_domain_locus %s",name)<0)return false;
    const response_number fields[]{{"ordinal",i},{"initial_rng",row.initial_rng},{"next_rng",row.next_rng},
      {"moves",row.moves},{"starts",row.starts},{"new_contexts",row.new_contexts},{"changed_parts",row.changed_parts},
      {"adopted",row.adopted},{"outside_changed",row.outside_changed},{"no_change",row.no_change},
      {"detail_available",row.detail_available},{"committed",row.committed}};
    if(!response_numbers(output,fields,sizeof(fields)/sizeof(*fields),false))return false;
    if(row.detail_available){
      const response_number detailed[]{{"total",row.score},{"ua",row.ua},{"selected_cut",row.selection.selected_cut},
        {"starts_attempted",row.search.starts_attempted},{"starts_finished",row.search.starts_finished},
        {"start_duplicates",row.search.start_duplicates},{"endpoint_duplicates",row.search.endpoint_duplicates},
        {"requested_workers",row.search.execution.workers_requested},{"used_workers",row.search.execution.workers_used}};
      if(!response_numbers(output,detailed,sizeof(detailed)/sizeof(*detailed),false)||!local_batch_response(output,row.search.batch))return false;
    }
    // Exact member arrays are the durable identity, independent of form IDs.
    if(fputs(" members=",output)==EOF)return false;
    for(uint64_t n=0;n<row.member_count;++n){uint64_t member{};
      if(!owner.inspect_rs_local_domain_locus_member(report.handle,i,n,member,err)||
         fprintf(output,n?",%llu":"%llu",static_cast<unsigned long long>(member))<0)return false;
    }
    if(fputc('\n',output)==EOF)return false;
    for(uint64_t p=0;p<row.changed_parts;++p){uint64_t count{};
      if(!owner.rs_local_domain_changed_member_count(report.handle,i,p,count,err)||
         fprintf(output,"rs_local_domain_changed_part %s locus=%llu part=%llu members=",name,
           static_cast<unsigned long long>(i),static_cast<unsigned long long>(p))<0)return false;
      for(uint64_t n=0;n<count;++n){uint64_t member{};
        if(!owner.inspect_rs_local_domain_changed_member(report.handle,i,p,n,member,err)||
           fprintf(output,n?",%llu":"%llu",static_cast<unsigned long long>(member))<0)return false;}
      if(fputc('\n',output)==EOF)return false;
    }
  }
  return true;
}
bool local_domain_persistence_response(FILE* output,const char* verb,const char* name,
    const resident_rs_local_persistence_report& report) noexcept {
  const auto& p=report.persistence;
  if(fprintf(output,"%s %s",verb,name)<0||!local_domain_fields(output,p.domain))return false;
  const response_number fields[]{{"persistence_work",p.work},{"bytes",p.bytes},{"identity_work",p.identity_work},
    {"value_work",p.value_work},{"epoch_work",p.epoch_work},{"rebuild_work",p.rebuild_work},{"persistence_copy_bytes",p.copy_bytes},
    {"extra_P",report.extra_persistence_work},{"archive_completed",p.completed},{"archive_published",p.published},{"restored",p.restored},
    {"temporary_created",p.temporary_created},{"temporary_cleaned",p.temporary_cleaned},{"archive_cancelled",p.cancelled},
    {"reserved_bytes",report.common.reserved_bytes},{"total_ns",report.common.total_ns}};
  return response_numbers(output,fields,sizeof(fields)/sizeof(*fields));
}
const char* local_refinement_outcome_name(rs_local_refinement_outcome value) noexcept {
  switch(value){case rs_local_refinement_outcome::unavailable:return "unavailable";
    case rs_local_refinement_outcome::complete:return "complete";
    case rs_local_refinement_outcome::retained_incomplete:return "retained_incomplete";}
  return "unavailable";
}
const char* local_refinement_stop_name(rs_local_refinement_stop value) noexcept {
  switch(value){case rs_local_refinement_stop::none:return "none";
    case rs_local_refinement_stop::nni_plateau:return "nni_plateau";
    case rs_local_refinement_stop::spr_plateau:return "spr_plateau";
    case rs_local_refinement_stop::no_eligible:return "no_eligible";
    case rs_local_refinement_stop::neighborhood_limit:return "neighborhood_limit";
    case rs_local_refinement_stop::spr_limit:return "spr_limit";
    case rs_local_refinement_stop::trial_limit:return "trial_limit";
    case rs_local_refinement_stop::work_limit:return "work_limit";
    case rs_local_refinement_stop::key_limit:return "key_limit";
    case rs_local_refinement_stop::cancelled:return "cancelled";
    case rs_local_refinement_stop::invalid:return "invalid";}
  return "invalid";
}
const char* local_refinement_seed_name(rs_local_refinement_seed_kind value) noexcept {
  switch(value){case rs_local_refinement_seed_kind::current:return "current";
    case rs_local_refinement_seed_kind::root_selector:return "root_selector";
    case rs_local_refinement_seed_kind::complete_word:return "complete_word";
    case rs_local_refinement_seed_kind::last:return "last";
    case rs_local_refinement_seed_kind::independent:return "independent";
    case rs_local_refinement_seed_kind::perturbed:return "perturbed";
    case rs_local_refinement_seed_kind::prepared_terminal:return "prepared_terminal";}
  return "current";
}
bool local_domain_budget_fields(FILE* output,const resident_rs_local_domain_report& report) noexcept {
  static constexpr const char* roles[]{"controller","domain","observations","context","local_owner","scratch","primary","alternate"};
  for(size_t i=0;i<8;++i)if(!part_bank_response_file_budget(output,report.budgets[i],roles[i]))return false;
  return true;
}
bool local_enrichment_response(FILE* output,const char* verb,const char* name,
    const rs_local_enrichment_summary& s,const resident_rs_local_enrichment_report* r) noexcept {
  static constexpr const char* stops[]{"none","complete","no_addition","round_limit","objective_limit","work_limit",
    "retention_limit","incomplete","cancelled","invalid"};
  const auto stop=uint64_t(s.stop);if(stop>=sizeof(stops)/sizeof(*stops))return false;
  if(fprintf(output,"%s %s enrichment_stop=%s",verb,name,stops[stop])<0)return false;
  const response_number fields[]{
    {"enrichment_bound",s.bound},{"enrichment_attempts",s.attempts},{"enrichment_finished",s.finished},
    {"enrichment_failures",s.failures},{"enrichment_work",s.work},{"ordinary_objectives",s.ordinary_objectives},
    {"ordinary_cells",s.ordinary_cells},{"conditional_context_objectives",s.context_objectives},
    {"captured",s.captured},{"admitted",s.admitted},{"new_contexts",s.new_contexts},
    {"last_port",s.last_port},{"input_revision",s.input_revision},{"result_revision",s.result_revision},
    {"max_rounds",s.policy.max_rounds},{"max_objectives",s.policy.max_objectives},
    {"max_cells",s.policy.max_cells},{"max_retained",s.policy.max_retained}};
  if(!response_numbers(output,fields,sizeof(fields)/sizeof(*fields)))return false;
  if(!r)return true;
  const auto& p=r->enrichment;
  if(fprintf(output,"%s_call %s",verb,name)<0)return false;
  const response_number call[]{
    {"attempted",p.attempted},{"finished",p.finished},{"published",p.published},{"cancelled",p.cancelled},{"stale",p.stale},
    {"work",p.work},{"bridge_work",p.bridge_work},{"capture_work",p.capture_work},{"context_work",p.context_work},
    {"staging_work",p.staging_work},{"compile_work",p.compile_work},{"control_work",p.control_work},{"copy_bytes",p.copy_bytes},
    {"preparation_work",p.preparation_work},{"observation_work",p.observation_work},{"context_prepare_work",p.context_prepare_work},
    {"preparation_copy_bytes",p.preparation_copy_bytes},{"preparation_current_bytes",p.preparation_current_bytes},
    {"preparation_peak_bytes",p.preparation_peak_bytes},{"prepared_contexts",p.prepared_contexts},
    {"preparation_ready",p.preparation_ready},{"preparation_reused",p.preparation_reused},{"context_reused",p.context_reused},
    {"preparation_ns",p.preparation_ns},{"bridge_ns",p.bridge_ns},{"capture_ns",p.capture_ns},
    {"context_ns",p.context_ns},{"staging_ns",p.staging_ns},{"compile_ns",p.compile_ns},
    {"ordinary_baseline_scored",p.ordinary.baseline_scored},{"ordinary_pairs",p.ordinary.pairs},
    {"ordinary_baseline_objective",p.ordinary.index.serial_baseline_objective},
    {"ordinary_trial_objectives",p.ordinary.index.sparse_trial_objectives},
    {"ordinary_scored_pairs",p.ordinary.scored_pairs},{"ordinary_complete",p.ordinary.complete},
    {"ordinary_incomplete",p.ordinary.incomplete},{"ordinary_baseline_total",p.ordinary.baseline_score},
    {"ordinary_sparse_seed_sites",p.ordinary.index.sparse_seed_sites},{"ordinary_sparse_row_sites",p.ordinary.index.sparse_row_sites},
    {"ordinary_baseline_node_cells",p.ordinary.index.baseline_node_site_cells},
    {"ordinary_baseline_edge_cells",p.ordinary.index.baseline_edge_site_cells},
    {"ordinary_query_node_cells",p.ordinary.index.node_site_cells},{"ordinary_query_edge_cells",p.ordinary.index.edge_site_cells},
    {"call_captured",p.captured},{"duplicates",p.duplicates},{"call_admitted",p.admitted},{"call_new_contexts",p.new_contexts},
    {"call_context_objectives",p.context_objectives}};
  return response_numbers(output,call,sizeof(call)/sizeof(*call));
}
bool local_rich_sweep_response(FILE* output,const char* name,rs_scaffold_outcome outcome,
    const resident_rs_local_rich_sweep_report& report,const error& problem) noexcept {
  const auto& m=report.sweep;const auto& common=report.common;
  static constexpr const char* stops[]{"none","one_away_optimal","sweep_limit","candidate_limit","work_limit","cancelled","invalid"};
  const auto stop=uint64_t(m.stop);if(stop>=sizeof(stops)/sizeof(*stops))return false;
  if(fprintf(output,"rs_local_domain_sweep %s scope=frozen_input_pool_one_away pool_selectors=original_prefix outcome=%s stop=%s stop_error=%s",
      name,local_query_outcome_name(outcome),stops[stop],conditional_error_name(problem.code))<0)return false;
  const response_number fields[]{
    {"revision",common.domain.revision},
    {"input_generation",m.input_generation},{"input_revision",m.input_revision},
    {"stop_error_offset",problem.offset},{"attempted",m.attempted},{"prepared",m.prepared},{"completed",m.completed},
    {"pool_per_port",m.pool_per_port},{"max_sweeps",report.max_sweeps},{"max_candidates",report.max_candidates},
    {"max_work",report.max_work},{"max_classes",report.max_classes},{"tile_classes",report.tile_classes},
    {"one_away_optimal",m.one_away_optimal},{"pools_truncated",m.pools_truncated},{"adopted",m.adopted},
    {"adoption_unsupported",m.adoption_unsupported},
    {"retained",m.retained},{"cancelled",m.cancelled},{"stale",m.stale},{"ports",m.ports},{"pool_choices",m.pool_choices},
    {"pool_truncated_ports",m.pool_truncated_ports},{"sweeps_attempted",m.sweeps_attempted},{"sweeps_completed",m.sweeps_completed},
    {"port_visits",m.port_visits},{"candidates_scored",m.candidates_scored},{"strict_candidates",m.strict_candidates},
    {"strict_verified",m.strict_verified},{"improvements",m.improvements},{"classes",m.classes},{"sites",m.sites},
    {"logical_leaves",m.logical_leaves},{"before_total",m.before_total},{"before_ua",m.before_ua},{"total",m.score},{"ua",m.ua},
    {"work",m.work},{"prepare_work",m.prepare_work},{"selection_work",m.selection_work},{"score_work",m.score_work},
    {"verification_work",m.verification_work},{"adoption_work",m.adoption_work},{"control_work",m.control_work},{"copy_bytes",m.copy_bytes},
    {"prepare_ns",m.prepare_ns},{"selection_ns",m.selection_ns},{"score_ns",m.score_ns},
    {"verification_ns",m.verification_ns},{"adoption_ns",m.adoption_ns},
    {"seed_completed",m.seed.completed},{"seed_total",m.seed.score},{"seed_ua",m.seed.ua_score},{"seed_work",m.seed.work},
    {"adoption_finished",m.adoption.finished},{"adoption_published",m.adoption.published},{"adoption_query_work",m.adoption.work},
    {"adoption_whole_verified",m.adoption.final.completed},{"adoption_whole_total",m.adoption.final.score},{"adoption_whole_ua",m.adoption.final.ua_score},
    {"handle",common.handle.generation},{"reserved_bytes",common.reserved_bytes},{"total_ns",common.total_ns}};
  if(!response_numbers(output,fields,sizeof(fields)/sizeof(*fields),false)||!local_domain_budget_fields(output,common)||fputc('\n',output)==EOF)return false;
  if(fprintf(output,"rs_local_domain_sweep_domain %s",name)<0||!local_domain_fields(output,common.domain,true)||fputc('\n',output)==EOF)return false;
  const auto& c=m.compact;
  if(fprintf(output,"rs_local_domain_sweep_compact %s",name)<0)return false;
  const response_number compact[]{
    {"requested",c.requested},{"plan_ready",c.plan_ready},{"responses_ready",c.responses_ready},
    {"fixed_roots",c.fixed_roots},{"transfer_paths",c.transfer_paths},{"fixed_nodes",c.fixed_nodes},{"unary_nodes",c.unary_nodes},
    {"live_nodes",c.live_nodes},{"live_arcs",c.live_arcs},{"classes",c.classes},{"compile_work",c.compile_work},
    {"prepare_work",c.prepare_work},{"selection_work",c.selection_work},{"evaluation_work",c.evaluation_work},
    {"fixed_node_class_cells",c.fixed_node_class_cells},{"basis_node_class_cells",c.basis_node_class_cells},
    {"live_node_class_cells",c.live_node_class_cells},{"cache_payload_bytes",c.cache_payload_bytes},
    {"cache_capacity_bytes",c.cache_capacity_bytes},{"cache_charge_bytes",c.cache_charge_bytes},{"copy_bytes",c.copy_bytes}};
  return response_numbers(output,compact,sizeof(compact)/sizeof(*compact));
}
bool local_refinement_summary_response(FILE* output,const char* name,const rs_local_refinement_summary& summary) noexcept {
  const auto& last=summary.last;
  if(fprintf(output,"rs_local_domain_refine_summary %s last_outcome=%s last_stop=%s last_error=%s last_seed_kind=%s",
      name,local_refinement_outcome_name(last.outcome),local_refinement_stop_name(last.stop),
      conditional_error_name(last.error_code),local_refinement_seed_name(last.seed_kind))<0)return false;
  const response_number fields[]{
    {"refinement_attempts",summary.attempts},{"refinement_finished",summary.finished},
    {"refinement_failures",summary.failures},{"refinement_adoptions",summary.adoptions},{"refinement_work",summary.work},
    {"refinement_nni_attempted",summary.nni_attempted},{"refinement_nni_completed",summary.nni_completed},
    {"refinement_spr_attempted",summary.spr_attempted},{"refinement_spr_completed",summary.spr_completed},
    {"refinement_candidates_scored",summary.candidates_scored},{"refinement_accepted_steps",summary.accepted_steps},
    {"refinement_new_contexts",summary.new_contexts},{"refinement_retired_ports",summary.retired_ports},
    {"refinement_retired_contexts",summary.retired_contexts},{"last_present",summary.attempts!=0},
    {"last_ordinal",last.ordinal},{"last_input_revision",last.input_revision},{"last_result_revision",last.result_revision},
    {"last_part",last.part},{"last_before_W",last.before_work},{"last_after_W",last.after_work},{"last_work",last.work},
    {"last_before_total",last.before_total},{"last_before_ua",last.before_ua},
    {"last_seed_total",last.seed_total},{"last_seed_ua",last.seed_ua},
    {"last_endpoint_total",last.endpoint_total},{"last_endpoint_ua",last.endpoint_ua},
    {"last_after_total",last.after_total},{"last_after_ua",last.after_ua},
    {"last_nni_attempted",last.nni_attempted},{"last_nni_completed",last.nni_completed},
    {"last_spr_attempted",last.spr_attempted},{"last_spr_completed",last.spr_completed},
    {"last_candidates_scored",last.candidates_scored},{"last_accepted_nni",last.accepted_nni},{"last_accepted_spr",last.accepted_spr},
    {"last_selected_endpoints",last.selected_endpoints},{"last_new_contexts",last.new_contexts},
    {"last_retired_ports",last.retired_ports},{"last_retired_contexts",last.retired_contexts},
    {"last_seed_identity",last.seed_identity},{"last_finished",last.finished},{"last_adopted",last.adopted},
    {"last_cancelled",last.cancelled},{"last_nni_plateau",last.nni_plateau},{"last_spr_plateau",last.spr_plateau},
    {"last_seed_ready",last.seed_ready},{"last_prefix_ready",last.prefix_ready},{"last_prefix_completed",last.prefix_completed},
    {"last_member_count",last.member_count},{"last_choice_count",last.choice_count},
    {"last_endpoint_choice_count",last.endpoint_choice_count},{"last_seed_key_words",last.seed_key_words},
    {"last_endpoint_key_words",last.endpoint_key_words},
    {"refinement_generator_attempts",summary.generator_attempts},{"refinement_constructions",summary.constructions},
    {"refinement_duplicate_starts",summary.duplicate_starts},{"refinement_generator_draws",summary.generator_draws},
    {"refinement_generator_edits",summary.generator_edits},{"refinement_seed_evaluations",summary.seed_evaluations},
    {"last_generator_seed",last.generator_seed},{"last_generator_next_rng",last.generator_next_rng},
    {"last_generator_depth",last.generator_depth},{"last_generator_draws",last.generator_draws},{"last_generator_edits",last.generator_edits},
    {"last_constructions",last.constructions},{"last_duplicate_starts",last.duplicate_starts},
    {"last_seed_evaluations",last.seed_evaluations},{"last_required_groups",last.required_groups},
    {"last_structural_retention",last.structural_retention}
  };
  return response_numbers(output,fields,sizeof(fields)/sizeof(*fields));
}
bool local_refinement_response(FILE* output,const char* name,rs_local_refinement_outcome outcome,
    const resident_rs_local_refinement_report& report,const rs_local_refinement_summary& summary,
    const error& problem) noexcept {
  const auto& m=report.refinement;const auto& common=report.common;
  if(fprintf(output,"rs_local_domain_refine %s refinement_outcome=%s stop_error=%s",name,
      local_refinement_outcome_name(outcome),conditional_error_name(problem.code))<0||
      !local_domain_fields(output,common.domain,true))return false;
  const response_number fields[]{
    {"stop_error_offset",problem.offset},{"refinement_attempted",m.attempted},{"refinement_finished",m.finished},
    {"refinement_adopted",m.adopted},{"refinement_retained",m.retained},{"refinement_published",m.published},
    {"refinement_cancelled",m.cancelled},{"refinement_stale",m.stale},{"refinement_work",m.work},
    {"refinement_copy_bytes",m.copy_bytes},{"refinement_preparation_work",m.preparation_work},
    {"refinement_search_work",m.search_work},{"refinement_staging_work",m.staging_work},
    {"refinement_verification_work",m.verification_work},{"refinement_control_work",m.control_work},
    {"refinement_node_class_cells",m.node_class_cells},{"refinement_edge_class_cells",m.edge_class_cells},
    {"refinement_active_classes",m.active_classes},{"refinement_invariant_classes",m.invariant_classes},{"refinement_tiles",m.tiles},
    {"source_work",m.source.work},{"source_total",m.source.score},{"source_ua",m.source.ua_score},{"source_completed",m.source.completed},
    {"winner_work",m.winner.work},{"winner_total",m.winner.score},{"winner_ua",m.winner.ua_score},{"winner_completed",m.winner.completed},
    {"round_work",m.round.work},{"round_total",m.round.score},{"round_ua",m.round.ua_score},{"round_completed",m.round.completed},
    {"final_work",m.final.work},{"final_total",m.final.score},{"final_ua",m.final.ua_score},{"final_completed",m.final.completed},
    {"handle",common.handle.generation},{"reserved_bytes",common.reserved_bytes},{"total_ns",common.total_ns}
  };
  return response_numbers(output,fields,sizeof(fields)/sizeof(*fields),false)&&
    local_domain_budget_fields(output,common)&&fputc('\n',output)!=EOF&&
    local_refinement_summary_response(output,name,summary);
}
bool local_refinement_status_response(FILE* output,const char* name,const resident_rs_local_domain_report& common,
    const rs_local_refinement_summary& summary) noexcept {
  if(fprintf(output,"rs_local_domain_refine_status %s history=aggregate_and_LAST",name)<0||
      !local_domain_fields(output,common.domain,true))return false;
  const response_number fields[]{{"handle",common.handle.generation},{"reserved_bytes",common.reserved_bytes},
    {"total_ns",common.total_ns}};
  return response_numbers(output,fields,sizeof(fields)/sizeof(*fields),false)&&
    local_domain_budget_fields(output,common)&&fputc('\n',output)!=EOF&&
    local_refinement_summary_response(output,name,summary);
}
bool local_continuation_response(FILE* output,const char* name,
    const resident_rs_local_continuation_report& report,const error& problem) noexcept {
  const auto& m=report.continuation;const auto& common=report.common;
  if(fprintf(output,"rs_local_domain_continue %s stop_error=%s",name,conditional_error_name(problem.code))<0||
      !local_domain_fields(output,common.domain,true))return false;
  const response_number fields[]{{"stop_error_offset",problem.offset},{"continuation_work",m.work},
    {"continuation_copy_bytes",m.copy_bytes},{"continuation_attempted",m.attempted},
    {"continuation_published",m.published},{"continuation_stale",m.stale},
    {"handle",common.handle.generation},{"reserved_bytes",common.reserved_bytes},{"total_ns",common.total_ns}};
  return response_numbers(output,fields,sizeof(fields)/sizeof(*fields),false)&&
    local_domain_budget_fields(output,common)&&fputc('\n',output)!=EOF&&
    local_continuation_record_response(output,name,m);
}
bool local_prepared_response(FILE* output,const char* verb,const char* name,
    const resident_rs_local_prepared_report& report,const error& problem,
    rs_local_refinement_outcome outcome) noexcept {
  const auto& m=report.prepared;const auto& common=report.common;const auto& s=m.summary;const auto& last=s.last;
  if(fprintf(output,"%s %s outcome=%s stop_error=%s spr_scope=live_session_totals spr_accounting=diagnostic_subset"
      " spr_target_rows_unit=target_class_leases spr_capacity_scope=payload spr_outside_plane=H"
      " spr_scratch_peak_scope=provider_lifetime",verb,name,local_refinement_outcome_name(outcome),
      conditional_error_name(problem.code))<0||!local_domain_fields(output,common.domain,true))return false;
  const response_number fields[]{
    {"stop_error_offset",problem.offset},{"prepared_open",m.open},{"prepared_attempted",m.attempted},
    {"prepared_completed",m.completed},{"prepared_published",m.published},{"prepared_adopted",m.adopted},
    {"prepared_cancelled",m.cancelled},{"prepared_stale",m.stale},{"prepared_next_spr",m.next_spr},
    {"prepared_work",m.work},{"prepared_preparation_work",m.preparation_work},{"prepared_search_work",m.search_work},
    {"prepared_staging_work",m.staging_work},{"prepared_verification_work",m.verification_work},
    {"prepared_control_work",m.control_work},{"prepared_copy_bytes",m.copy_bytes},
    {"prepared_starts",m.starts},{"prepared_starts_started",m.starts_started},{"prepared_starts_completed",m.starts_completed},
    {"prepared_active_start",m.active_start},{"prepared_candidates_scored",m.candidates_scored},
    {"prepared_seed_evaluations",m.seed_evaluations},{"prepared_accepted_nni",m.accepted_nni},
    {"prepared_accepted_spr",m.accepted_spr},{"prepared_retained",m.retained},
    {"prepared_spr_improving_prefixes",m.spr_improving_prefixes},
    {"terminal_attempt",m.terminal_attempt},{"terminal_part",m.terminal_part},{"terminal_count",m.terminal_count},
    {"prepared_node_class_cells",m.node_class_cells},{"prepared_edge_class_cells",m.edge_class_cells},
    {"prepared_active_classes",m.active_classes},{"prepared_invariant_classes",m.invariant_classes},{"prepared_tiles",m.tiles},
    {"spr_attempted",m.spr.attempted},{"spr_scan_work",m.spr.work},{"spr_candidates_scored",m.spr.candidates_scored},
    {"spr_cuts_completed",m.spr.cuts_completed},{"spr_tiles",m.spr.tiles},{"spr_frozen_cells",m.spr.frozen_cells},
    {"spr_neighborhood",m.spr.neighborhood},{"spr_next_cut",m.spr.next_cut},
    {"spr_neighborhood_cuts",m.spr.neighborhood_cuts},{"spr_advances",m.spr.advances},
    {"spr_pending",m.spr.pending},{"spr_yielded",m.spr.yielded},
    {"spr_patched_cells",m.spr.patched_cells},{"spr_reused_rows",m.spr.reused_rows},
    {"spr_scratch_entry_bytes",m.spr.scratch_entry_bytes},{"spr_scratch_return_bytes",m.spr.scratch_return_bytes},
    {"spr_scratch_peak_bytes",m.spr.scratch_peak_bytes},{"spr_batch_requested",m.spr.batch.requested},
    {"spr_batch_max_cuts_used",m.spr.batch.max_cuts_used},{"spr_batches_started",m.spr.batch.batches_started},
    {"spr_batches_completed",m.spr.batch.batches_completed},{"spr_batch_freezes",m.spr.batch.freezes},
    {"spr_batch_cut_replays",m.spr.batch.cut_replays},{"spr_batch_target_class_leases",m.spr.batch.target_rows},
    {"spr_batch_copy_bytes",m.spr.batch.copy_bytes},{"spr_batch_metadata_capacity_bytes",m.spr.batch.metadata_capacity_bytes},
    {"spr_batch_subtotal_capacity_bytes",m.spr.batch.subtotal_capacity_bytes},
    {"spr_batch_outside_capacity_bytes",m.spr.batch.outside_capacity_bytes},
    {"context_work",m.context.work},{"context_prepared",m.context.prepared},{"context_cut",m.context.cut},
    {"context_parent",m.context.parent},{"context_part_leaves",m.context.part_leaves},{"context_classes",m.context.classes},
    {"context_sites",m.context.sites},
    {"local_preparation_work",m.preparation.work},{"local_prepared",m.preparation.prepared},
    {"source_work",m.source.work},{"source_total",m.source.score},{"source_ua",m.source.ua_score},{"source_completed",m.source.completed},
    {"winner_work",m.winner.work},{"winner_total",m.winner.score},{"winner_ua",m.winner.ua_score},{"winner_completed",m.winner.completed},
    {"round_work",m.round.work},{"round_total",m.round.score},{"round_ua",m.round.ua_score},{"round_completed",m.round.completed},
    {"final_work",m.final.work},{"final_total",m.final.score},{"final_ua",m.final.ua_score},{"final_completed",m.final.completed},
    {"prepared_attempts",s.attempts},{"prepared_finished",s.finished},{"prepared_failures",s.failures},{"prepared_discards",s.discards},
    {"prepared_adoptions",s.adoptions},{"prepared_total_work",s.work},{"prepared_total_candidates_scored",s.candidates_scored},
    {"prepared_total_seed_evaluations",s.seed_evaluations},{"prepared_total_starts_started",s.starts_started},
    {"prepared_total_starts_completed",s.starts_completed},{"prepared_total_accepted_nni",s.accepted_nni},
    {"prepared_total_accepted_spr",s.accepted_spr},{"prepared_total_retained",s.retained},
    {"prepared_total_spr_improving_prefixes",s.spr_improving_prefixes},
    {"last_ordinal",last.ordinal},{"last_input_revision",last.input_revision},{"last_result_revision",last.result_revision},
    {"last_part",last.part},{"last_before_W",last.before_work},{"last_after_W",last.after_work},{"last_work",last.work},
    {"last_before_total",last.before_total},{"last_before_ua",last.before_ua},{"last_after_total",last.after_total},{"last_after_ua",last.after_ua},
    {"last_starts",last.starts},{"last_starts_started",last.starts_started},{"last_starts_completed",last.starts_completed},
    {"last_candidates_scored",last.candidates_scored},{"last_seed_evaluations",last.seed_evaluations},
    {"last_accepted_nni",last.accepted_nni},{"last_accepted_spr",last.accepted_spr},{"last_retained",last.retained},
    {"last_spr_improving_prefixes",last.spr_improving_prefixes},{"last_spr_policy",uint64_t(last.spr_policy)},
    {"last_new_contexts",last.new_contexts},{"last_retired_ports",last.retired_ports},{"last_retired_contexts",last.retired_contexts},
    {"last_max_neighborhoods",last.max_neighborhoods},{"last_max_spr_escapes",last.max_spr_escapes},{"last_retain_limit",last.retain_limit},
    {"last_published",last.published},{"last_adopted",last.adopted},{"last_cancelled",last.cancelled},{"last_discarded",last.discarded},
    {"last_error",uint64_t(last.error_code)},{"handle",common.handle.generation},{"reserved_bytes",common.reserved_bytes},{"total_ns",common.total_ns}
  };
  if(!response_numbers(output,fields,sizeof(fields)/sizeof(*fields),false)||!local_domain_budget_fields(output,common)||fputc('\n',output)==EOF)return false;
  for(size_t i=0;i<m.starts&&i<8;++i){const auto& r=m.start[i];
    if(fprintf(output,"rs_local_refine_prepared_start %s seed_kind=%s stop=%s",name,
        local_refinement_seed_name(r.seed_kind),local_refinement_stop_name(r.stop))<0)return false;
    const response_number start[]{
      {"start",i},{"seed",r.generator_seed},{"depth",r.generator_depth},{"next_rng",r.generator_next_rng},
      {"draws",r.generator_draws},{"generator_edits",r.generator_edits},{"constructions",r.constructions},
      {"duplicates",r.duplicate_starts},{"required_groups",r.required_groups},{"seed_evaluations",r.seed_evaluations},
      {"seed_total",r.seed_total},{"seed_ua",r.seed_ua},{"endpoint_total",r.endpoint_total},{"endpoint_ua",r.endpoint_ua},
      {"nni_attempted",r.nni_attempted},{"nni_completed",r.nni_completed},{"spr_attempted",r.spr_attempted},
      {"spr_completed",r.spr_completed},{"candidates_scored",r.candidates_scored},{"accepted_nni",r.accepted_nni},
      {"spr_improving_prefixes",r.spr_improving_prefixes},
      {"accepted_spr",r.accepted_spr},{"selected_endpoints",r.selected_endpoints},{"seed_ready",r.seed_ready},
      {"prefix_ready",r.prefix_ready},{"prefix_completed",r.prefix_completed},{"finished",r.finished}
    };
    if(!response_numbers(output,start,sizeof(start)/sizeof(*start)))return false;
  }
  for(size_t i=0;i<m.terminal_count&&i<8;++i){const auto& r=m.terminal[i];
    if(fprintf(output,"rs_local_refine_terminal %s seed_kind=%s stop=%s authority=historical_structure",name,
        local_refinement_seed_name(r.seed_kind),local_refinement_stop_name(r.stop))<0)return false;
    const response_number fields[]{{"attempt",m.terminal_attempt},{"part",m.terminal_part},{"index",i},
      {"declaration",r.declaration},{"seed_identity",r.seed_identity},{"generator_seed",r.generator_seed},
      {"generator_depth",r.generator_depth},{"generator_next_rng",r.generator_next_rng},
      {"generator_draws",r.generator_draws},{"generator_edits",r.generator_edits},
      {"members",r.members},{"key_words",r.key_words},{"historical_total",r.total},{"historical_ua",r.ua}};
    if(!response_numbers(output,fields,sizeof(fields)/sizeof(*fields)))return false;
  }
  return true;
}
bool local_fork_response(FILE* output,const char* name,const resident_rs_local_fork_report& report,const error& problem) noexcept {
  const auto& common=report.common.common;const auto& p=report.common.persistence;
  const auto& f=report.fork;const auto& lineage=f.lineage;
  if(fprintf(output,"rs_local_domain_fork %s stop_error=%s",name,conditional_error_name(problem.code))<0||
      !local_domain_fields(output,p.domain,true))return false;
  const response_number fields[]{
    {"stop_error_offset",problem.offset},{"persistence_work",p.work},{"bytes",p.bytes},{"identity_work",p.identity_work},
    {"value_work",p.value_work},{"epoch_work",p.epoch_work},{"rebuild_work",p.rebuild_work},{"persistence_copy_bytes",p.copy_bytes},
    {"extra_P",report.common.extra_persistence_work},{"archive_completed",p.completed},{"archive_published",p.published},
    {"restored",p.restored},{"temporary_created",p.temporary_created},{"temporary_cleaned",p.temporary_cleaned},
    {"archive_cancelled",p.cancelled},{"fork_published",f.published},{"fork_inherited_actual_trials",f.inherited_actual_trials},
    {"parent_archive_bytes",lineage.parent_archive_bytes},{"parent_archive_checksum64",lineage.parent_archive_checksum64},
    {"parent_W_limit",lineage.parent_work_limit},{"parent_W_spent",lineage.parent_work_spent},
    {"parent_P_limit",lineage.parent_persistence_limit},{"parent_P_spent",lineage.parent_persistence_spent},
    {"parent_revision",lineage.parent_revision},{"parent_rng",lineage.parent_rng},
    {"parent_loci",lineage.parent_loci},{"parent_entries",lineage.parent_entries},
    {"fork_extra_parent_work",lineage.extra_parent_work},{"fork_added_work",lineage.added_work},
    {"fork_import_work",lineage.import_work},{"parent_actual_trials",lineage.parent_actual_trials},
    {"handle",common.handle.generation},{"reserved_bytes",common.reserved_bytes},{"total_ns",common.total_ns}
  };
  if(!response_numbers(output,fields,sizeof(fields)/sizeof(*fields),false)||!local_domain_budget_fields(output,common))return false;
  static constexpr const char* roles[]{"writer","reload_graph","reload_fold","native_query","io"};
  for(size_t i=0;i<5;++i)if(!part_bank_response_file_budget(output,report.common.temporary[i],roles[i]))return false;
  return fprintf(output," native_query_reservation_additive=0\n")>=0;
}
bool local_pattern_response(FILE* output,const rs_local_spr_pattern_metrics& p) noexcept {
  const response_number fields[]{
    {"pattern_classes",p.classes},{"pattern_active_classes",p.active_classes},
    {"pattern_invariant_classes",p.invariant_classes},{"pattern_constant_total",p.constant_total},
    {"pattern_classification_work",p.classification_work},{"pattern_mask_reads",p.mask_reads},
    {"pattern_copy_bytes",p.copy_bytes},{"pattern_capacity_bytes",p.capacity_bytes},
    {"pattern_numeric_tile_classes",p.numeric_tile_classes},{"pattern_enabled",p.enabled},
    {"pattern_prepared",p.prepared},{"pattern_reused",p.reused},{"pattern_cancelled",p.cancelled}
  };
  return response_numbers(output,fields,sizeof(fields)/sizeof(*fields),false);
}
bool local_spr_response(FILE* output,const char* name,const resident_rs_locus_spr_report& report) noexcept {
  const auto& r=report.optimization;const auto& p=report.preparation;
  const char* status=r.outcome==rs_local_spr_outcome::complete?"complete":"retained_incomplete";
  if(fprintf(output,"rs_locus_spr %s status=%s scope=fixed_context_local_spr_neighborhood stop_error=%s handle=%u:%llu",
      name,status,conditional_error_name(r.stop_error.code),report.result.slot,
      static_cast<unsigned long long>(report.result.generation))<0)return false;
  const response_number fields[]{
    {"anchor_cut",report.anchor_cut},{"anchor_leaves",report.anchor_leaves},{"slot",report.slot},
    {"part_cut",report.part_cut},{"part_leaves",report.part_leaves},{"local_nodes",p.nodes},
    {"classes",p.classes},{"sites",p.sites},{"cuts",p.cuts},{"moves",p.moves},
    {"cuts_completed",r.cuts_completed},{"moves_scored",r.moves_scored},{"max_trials",report.max_trials},
    {"selected_cut",r.selected.cut},{"selected_target",r.selected.target},
    {"baseline_total",report.context.baseline_total},{"baseline_ua",report.context.baseline_ua},
    {"identity_total",report.context.identity_total},{"total",r.score},{"ua",r.ua_score},
    {"seed_verified",r.seed_verification.completed},{"verification_completed",r.verification.completed},
    {"prepared",r.prepared},{"retained",r.retained},{"retained_is_seed",r.retained_is_seed},
    {"completed",r.completed},{"improved",r.improved},{"no_eligible",r.no_eligible},
    {"tiles",r.tiles},{"frozen_cells",r.frozen_cells},{"patched_cells",r.patched_cells},{"reused_rows",r.reused_rows},
    {"materialized_nodes",r.materialized_nodes},{"topology_copy_bytes",r.topology_copy_bytes},
    {"preparation_copy_bytes",p.copy_bytes},{"prepared_scratch_bytes",p.scratch_bytes},
    {"search_pattern_reused",r.patterns.reused},
    {"work",report.work},{"selector_work",report.selector_work},{"context_work",report.context_work},
    {"preparation_work",report.preparation_work},{"sweep_work",report.sweep_work},
    {"seed_work",r.seed_work},{"search_work",r.search_work},{"emit_work",r.emit_work},{"verification_work",r.verification_work},
    {"max_work",report.max_work},{"max_classes",report.max_classes},{"tile_classes",report.tile_classes},
    {"prepared_tile_classes",p.tile_classes},{"reserved_bytes",report.reserved_bytes},
    {"published",report.published},{"cancelled",report.cancelled},{"total_ns",report.total_ns}
  };
  return response_numbers(output,fields,sizeof(fields)/sizeof(*fields),false)&&
    local_batch_response(output,r.batch)&&
    local_pattern_response(output,p.patterns)&&
    part_bank_response_file_budget(output,report.context_owner,"context_owner")&&
    part_bank_response_file_budget(output,report.owner,"local_owner")&&
    part_bank_response_file_budget(output,report.scratch,"scratch")&&
    part_bank_response_file_budget(output,report.output,"output")&&fputc('\n',output)!=EOF&&
    (r.execution.workers_requested<=1||
     (fprintf(output,"rs_locus_spr_runtime %s scope=local_pattern_columns",name)>=0&&
      spr_execution_response(output,"",r.execution)&&fputc('\n',output)!=EOF));
}
const char* local_search_stop_name(rs_local_spr_search_stop stop) noexcept {
  switch(stop){
    case rs_local_spr_search_stop::none:return "none";
    case rs_local_spr_search_stop::sweep_limit:return "sweep_limit";
    case rs_local_spr_search_stop::trial_limit:return "trial_limit";
    case rs_local_spr_search_stop::key_limit:return "key_limit";
    case rs_local_spr_search_stop::donor_limit:return "donor_limit";
    case rs_local_spr_search_stop::resource_limit:return "resource_limit";
    case rs_local_spr_search_stop::cancelled:return "cancelled";
    case rs_local_spr_search_stop::invalid:return "invalid";
  }
  return "invalid";
}
const char* local_session_phase_name(rs_local_spr_session_phase phase) noexcept {
  switch(phase){
    case rs_local_spr_session_phase::paused:return "paused";
    case rs_local_spr_session_phase::complete:return "complete";
    case rs_local_spr_session_phase::stopped:return "stopped";
    case rs_local_spr_session_phase::finished:return "finished";
    case rs_local_spr_session_phase::invalid:return "invalid";
    default:return "unavailable";
  }
}
bool local_session_response(FILE* output,const char* command,const char* name,
    const resident_rs_local_spr_session_report& report) noexcept {
  const auto& p=report.progress;const auto& s=p.search;
  if(fprintf(output,"%s %s phase=%s status=%s scope=fixed_context_complete_start_boundaries stop=%s",
      command,name,local_session_phase_name(p.phase),s.completed?"complete":"incomplete",local_search_stop_name(s.stop))<0)return false;
  const response_number fields[]{
    {"session",report.session.generation},{"source_slot",report.source.slot},{"source_generation",report.source.generation},
    {"source_current",report.source_current},{"detached",p.phase!=rs_local_spr_session_phase::unavailable},
    {"starts_attempted",s.starts_attempted},{"starts_finished",s.starts_finished},{"max_starts",p.limits.starts},
    {"start_duplicates",s.start_duplicates},{"endpoint_duplicates",s.endpoint_duplicates},{"keys",s.keys},{"donors",s.donors},
    {"best_donor",s.best_donor},{"moves_scored",s.moves_scored},{"strict_steps",s.strict_steps},
    {"initial_rng_state",s.initial_rng_state},{"attempted_rng_state",s.attempted_rng_state},{"next_rng_state",s.next_rng_state},{"rng_draws",s.rng_draws},
    {"total",s.score},{"ua",s.ua_score},{"retained",s.retained},{"retained_is_seed",s.retained_is_seed},
    {"completed",s.completed},{"improved",s.improved},{"no_eligible",s.no_eligible},{"cancelled",s.cancelled},
    {"initialization_work",report.initialization_work},{"setup_work",p.setup_work},{"clone_work",p.clone_work},{"search_work",s.work},
    {"seed_work",s.seed_work},{"start_work",s.start_work},{"sweep_work",s.sweep_work},{"key_work",s.key_work},{"publication_work",s.publication_work},
    {"max_work",p.limits.local.kernel.work.max_work},{"tile_classes",p.limits.local.kernel.tile_classes},
    {"copy_bytes",p.copy_bytes},{"advances",p.advances},{"published",report.published},
    {"role_snapshot_before_retirement",!strcmp(command,"rs_locus_search_drop")},
    {"reserved_bytes",report.reserved_bytes},{"total_ns",report.total_ns}
  };
  return response_numbers(output,fields,sizeof(fields)/sizeof(*fields),false)&&
    local_batch_response(output,s.batch)&&
    local_pattern_response(output,p.preparation.patterns)&&
    part_bank_response_file_budget(output,report.observations,"observations")&&
    part_bank_response_file_budget(output,report.context_owner,"context_owner")&&
    part_bank_response_file_budget(output,report.owner,"local_owner")&&
    part_bank_response_file_budget(output,report.scratch,"scratch")&&
    part_bank_response_file_budget(output,report.control,"control")&&
    part_bank_response_file_budget(output,report.output,"output")&&fputc('\n',output)!=EOF;
}
bool local_search_response(FILE* output,const char* name,const resident_rs_locus_search_report& report,
    const resident_rs_locus_round_report* round=nullptr,bool protected_mode=false) noexcept {
  const auto& r=report.optimization;const auto& p=report.preparation;const auto& l=report.limits;
  const auto* command=protected_mode?"rs_locus_round_protected":round?"rs_locus_round":"rs_locus_search";
  const auto* scope=protected_mode?"fixed_context_protected_local_multistart_round":
    round?"fixed_context_local_multistart_round":"fixed_context_local_multistart";
  if(fprintf(output,"%s %s status=%s scope=%s stop=%s stop_error=%s handle=%u:%llu",
      command,name,r.outcome==rs_local_spr_outcome::complete?"complete":"retained_incomplete",scope,local_search_stop_name(r.stop),
      conditional_error_name(r.stop_error.code),report.result.slot,(unsigned long long)report.result.generation)<0)return false;
  const response_number fields[]{
    {"anchor_cut",report.anchor_cut},{"anchor_leaves",report.anchor_leaves},{"slot",report.slot},
    {"part_cut",report.part_cut},{"part_leaves",report.part_leaves},{"local_nodes",p.nodes},
    {"classes",p.classes},{"sites",p.sites},{"moves",p.moves},{"starts",l.starts},{"max_sweeps",l.max_sweeps},
    {"perturbations",l.perturbations},{"max_keys",l.max_keys},{"max_donors",l.max_donors},
    {"max_nodes",l.local.max_nodes},{"max_moves",l.local.max_moves},{"max_trials",l.local.max_trials},
    {"max_work",l.local.kernel.work.max_work},{"max_classes",l.local.kernel.max_classes},
    {"tile_classes",l.local.kernel.tile_classes},{"prepared_tile_classes",p.tile_classes},
    {"baseline_total",report.context.baseline_total},{"baseline_ua",report.context.baseline_ua},
    {"identity_total",report.context.identity_total},{"total",r.score},{"ua",r.ua_score},
    {"seed_verified",r.seed_verification.completed},{"prepared",r.prepared},{"retained",r.retained},
    {"retained_is_seed",r.retained_is_seed},{"completed",r.completed},{"improved",r.improved},{"no_eligible",r.no_eligible},
    {"initial_rng_state",report.initial_rng_state},{"attempted_rng_state",report.attempted_rng_state},{"next_rng_state",report.next_rng_state},
    {"rng_draws",r.rng_draws},{"starts_attempted",r.starts_attempted},{"starts_finished",r.starts_finished},
    {"start_duplicates",r.start_duplicates},{"endpoint_duplicates",r.endpoint_duplicates},
    {"sweeps_attempted",r.sweeps_attempted},{"sweeps_completed",r.sweeps_completed},{"strict_steps",r.strict_steps},
    {"plateaus",r.plateaus},{"moves_scored",r.moves_scored},{"keys",r.keys},{"key_bytes",r.key_bytes},
    {"key_peak_bytes",r.key_peak_bytes},{"visited_duplicates",r.visited_duplicates},{"donors",r.donors},{"best_donor",r.best_donor},
    {"endpoint_materializations",r.endpoint_materializations},{"endpoint_verifications",r.endpoint_verifications},
    {"topology_rebuilds",r.topology_rebuilds},{"topology_work",r.topology_work},{"copy_bytes",r.copy_bytes},
    {"tiles",r.tiles},{"frozen_cells",r.frozen_cells},{"patched_cells",r.patched_cells},{"reused_rows",r.reused_rows},
    {"work",round?round->work:report.work},{"selector_work",report.selector_work},{"context_work",report.context_work},
    {"preparation_work",report.preparation_work},{"search_work",report.search_work},{"bank_work",report.bank_work},{"builder_work",report.builder_work},
    {"local_work",r.work},{"seed_work",r.seed_work},{"start_work",r.start_work},{"sweep_work",r.sweep_work},
    {"key_work",r.key_work},{"publication_work",r.publication_work},
    {"search_pattern_reused",r.patterns.reused},
    {"bank_before_version",report.before.version},{"bank_after_version",report.after.version},
    {"bank_before_donors",report.before.donor_count},{"bank_after_donors",report.after.donor_count},
    {"builder_before_version",report.update.update.before.version},{"builder_after_version",report.update.update.after.version},
    {"donors_staged",report.donors_staged},{"donors_published",report.donors_published},{"whole_duplicates",report.whole_duplicates},
    {"reserved_bytes",report.reserved_bytes},{"published",report.published},{"domains_committed",report.domains_committed},
    {"cancelled",report.cancelled},{"total_ns",report.total_ns}
  };
  if(!response_numbers(output,fields,sizeof(fields)/sizeof(*fields),false)||
     !local_batch_response(output,r.batch)||
     !local_pattern_response(output,p.patterns)||
     !part_bank_response_file_budget(output,report.context_owner,"context_owner")||
     !part_bank_response_file_budget(output,report.owner,"local_owner")||
     !part_bank_response_file_budget(output,report.scratch,"scratch")||
     !part_bank_response_file_budget(output,report.control,"control")||
     !part_bank_response_file_budget(output,report.output,"output")||
     !part_bank_response_file_budget(output,report.bank_controller,"bank_controller")||
     !part_bank_response_file_budget(output,report.domain,"domain")||
     !part_bank_response_file_budget(output,report.query,"query"))return false;
  if(round){
    const response_number fields[]{
      {"search_command_work",report.work},{"mapping_work",round->mapping_work},{"rebase_work",round->rebase_work},
      {"builder_refresh_work",round->builder_refresh_work},{"final_work",round->final_work},
      {"rebased_cut",round->rebased_cut},{"marked_ports",round->marked_ports},{"logical_sources_added",round->logical_sources_added},
      {"adopted",round->adopted},{"context_rebuilt",round->context_rebuilt},{"plan_remapped",round->plan_remapped},
      {"old_carrier_retained",round->old_carrier_retained},{"rebase_prepared",round->rebase_preparation.prepared},
      {"rebased_identity_total",round->rebase_preparation.context.identity_total},
      {"rebased_baseline_ua",round->rebase_preparation.context.baseline_ua},
      {"builder_refresh_completed",round->builder_refresh.update.completed},
      {"final_verified",round->final_verification.completed},{"final_total",round->final_verification.score},
      {"final_ua",round->final_verification.ua_score}
    };
    if(!response_numbers(output,fields,sizeof(fields)/sizeof(*fields),false))return false;
  }
  if(protected_mode){
    const auto& protection=r.protection;
    const response_number fields[]{
      {"protection_requested",protection.requested},{"protection_unique",protection.unique},
      {"protection_relevant",protection.relevant},{"protection_trivial",protection.trivial},
      {"protection_initial_raw_moves",protection.initial_raw_moves},
      {"protection_initial_eligible_moves",protection.initial_eligible_moves},
      {"protection_current_raw_moves",protection.current_raw_moves},
      {"protection_current_eligible_moves",protection.current_eligible_moves},
      {"protection_rebuilds",protection.rebuilds},{"protection_pair_tests",protection.pair_tests},
      {"protection_excluded_pairs",protection.excluded_pairs},{"protection_work",protection.work},
      {"protection_binding_work",protection.binding_work},{"protection_index_work",protection.index_work},
      {"protection_count_work",protection.count_work},{"protection_copy_bytes",protection.copy_bytes},
      {"protection_capacity_bytes",protection.capacity_bytes},{"protection_enabled",protection.enabled},
      {"protection_bound",protection.bound},{"protection_counts_complete",protection.counts_complete},
      {"protection_raw_empty",protection.raw_empty},{"protection_no_eligible",protection.no_eligible},
      {"protection_cancelled",protection.cancelled}
    };
    if(!response_numbers(output,fields,sizeof(fields)/sizeof(*fields),false))return false;
  }
  if(fputc('\n',output)==EOF)return false;
  for(uint64_t i=0;i<r.starts_attempted;++i){
    const auto& s=r.start[size_t(i)];
    if(fprintf(output,"%s_start %s stop=%s",command,name,local_search_stop_name(s.stop))<0)return false;
    const response_number row[]{
      {"ordinal",s.ordinal},{"duplicate_of",s.duplicate_of},{"initial_rng_state",s.initial_rng_state},
      {"attempted_rng_state",s.attempted_rng_state},{"next_rng_state",s.next_rng_state},{"rng_draws",s.rng_draws},
      {"perturbations",s.perturbations},{"sweeps",s.sweeps},{"moves_scored",s.moves_scored},{"strict_steps",s.strict_steps},
      {"contextual_total",s.contextual_total},{"total",s.score},{"ua",s.ua_score},{"donor",s.donor},
      {"attempted",s.attempted},{"start_duplicate",s.start_duplicate},{"endpoint_duplicate",s.endpoint_duplicate},
      {"verified",s.verified},{"completed",s.completed},{"plateau",s.plateau},{"no_eligible",s.no_eligible}
    };
    if(!response_numbers(output,row,sizeof(row)/sizeof(*row),false)||fputc('\n',output)==EOF)return false;
  }
  return r.execution.workers_requested<=1||
    (fprintf(output,"%s_runtime %s scope=local_pattern_columns",command,name)>=0&&
     spr_execution_response(output,"",r.execution)&&fputc('\n',output)!=EOF);
}
const char* locus_trajectory_outcome_name(rs_local_spr_outcome outcome) noexcept {
  switch(outcome){
    case rs_local_spr_outcome::complete:return "complete";
    case rs_local_spr_outcome::retained_incomplete:return "retained_incomplete";
    case rs_local_spr_outcome::unavailable:return "unavailable";
  }
  return "unavailable";
}
const char* locus_trajectory_stop_name(rs_locus_trajectory_stop stop) noexcept {
  switch(stop){
    case rs_locus_trajectory_stop::none:return "none";
    case rs_locus_trajectory_stop::no_eligible:return "no_eligible";
    case rs_locus_trajectory_stop::locus_limit:return "locus_limit";
    case rs_locus_trajectory_stop::trial_limit:return "trial_limit";
    case rs_locus_trajectory_stop::donor_limit:return "donor_limit";
    case rs_locus_trajectory_stop::source_limit:return "source_limit";
    case rs_locus_trajectory_stop::work_limit:return "work_limit";
    case rs_locus_trajectory_stop::local_limit:return "local_limit";
    case rs_locus_trajectory_stop::cancelled:return "cancelled";
    case rs_locus_trajectory_stop::invalid:return "invalid";
    case rs_locus_trajectory_stop::final_verification:return "final_verification";
  }
  return "invalid";
}
bool locus_trajectory_response(FILE* output,const char* name,const resident_rs_locus_trajectory_report& r) noexcept {
  const auto& l=r.limits.search;
  const bool whole=r.limits.domain==rs_locus_search_domain::whole_locus;
  const char* command=whole?"rs_locus_trajectory_whole":"rs_locus_trajectory";
  if(fprintf(output,"%s %s status=%s scope=%s stop=%s stop_error=%s handle=%u:%llu",
      command,name,locus_trajectory_outcome_name(r.outcome),whole?"mandatory_protected_whole_loci":"protected_selected_loci",
      locus_trajectory_stop_name(r.stop),conditional_error_name(r.stop_error.code),
      r.result.slot,static_cast<unsigned long long>(r.result.generation))<0)return false;
  if(whole){
    const response_number policy[]{
      {"whole_min_leaves",r.limits.whole.min_leaves},{"whole_max_leaves",r.limits.whole.max_leaves},
      {"retain_per_locus",r.limits.whole.retain_per_locus},{"temporary_max_donors",l.max_donors},
      {"owned_local_endpoints",r.limits.endpoint_storage==rs_locus_endpoint_storage::owned_local},
      {"workers_requested",l.local.workers}
    };
    if(!response_numbers(output,policy,sizeof(policy)/sizeof(*policy),false))return false;
  }
  const response_number fields[]{
    {"stop_error_offset",r.stop_error.offset},{"requested_loci",r.limits.max_loci},{"starts",l.starts},
    {"max_sweeps",l.max_sweeps},{"perturbations",l.perturbations},{"max_keys",l.max_keys},{"max_donors",l.max_donors},
    {"factor_invariant_patterns",l.local.factor_invariant_patterns},
    {"max_nodes",l.local.max_nodes},{"max_moves",l.local.max_moves},{"max_trials",l.local.max_trials},
    {"max_work",l.local.kernel.work.max_work},{"max_classes",l.local.kernel.max_classes},{"tile_classes",l.local.kernel.tile_classes},
    {"total",r.score},{"ua",r.ua_score},{"seed_verified",r.seed_verification.completed},
    {"seed_total",r.seed_verification.score},{"seed_ua",r.seed_verification.ua_score},
    {"final_verified",r.final_verification.completed},{"final_total",r.final_verification.score},{"final_ua",r.final_verification.ua_score},
    {"work",r.work},{"seed_work",r.seed_work},{"index_work",r.index_work},{"selector_work",r.selector_work},
    {"locus_work",r.locus_work},{"final_work",r.final_work},{"publication_work",r.publication_work},{"final_reserve",r.final_reserve},
    {"loci_attempted",r.loci_attempted},{"loci_committed",r.loci_committed},{"loci_completed",r.loci_completed},{"loci_published",r.loci_published},
    {"moves_scored",r.moves_scored},{"donors_staged",r.donors_staged},{"donors_published",r.donors_published},
    {"adoptions_staged",r.adoptions_staged},{"adoptions_published",r.adoptions_published},
    {"seed_reuses",r.seed_reuses},{"context_reuses",r.context_reuses},{"index_rebuilds",r.index_rebuilds},
    {"bank_before_version",r.before.version},{"bank_after_version",r.after.version},
    {"bank_before_donors",r.before.donor_count},{"bank_after_donors",r.after.donor_count},
    {"initial_rng_state",r.initial_rng_state},{"attempted_rng_state",r.attempted_rng_state},
    {"private_rng_state",r.private_rng_state},{"next_rng_state",r.next_rng_state},
    {"attempted",r.attempted},{"published",r.published},{"domains_committed",r.domains_committed},
    {"requested_prefix_completed",r.requested_prefix_completed},{"no_eligible",r.no_eligible},{"cancelled",r.cancelled},
    {"reserved_bytes",r.reserved_bytes},{"total_ns",r.total_ns}
  };
  if(!response_numbers(output,fields,sizeof(fields)/sizeof(*fields),false)||
     !part_bank_response_file_budget(output,r.index,"index")||
     !part_bank_response_file_budget(output,r.context_owner,"context_owner")||
     !part_bank_response_file_budget(output,r.owner,"local_owner")||
     !part_bank_response_file_budget(output,r.scratch,"scratch")||
     !part_bank_response_file_budget(output,r.control,"control")||
     !part_bank_response_file_budget(output,r.query,"query")||
     !part_bank_response_file_budget(output,r.output,"output")||
     !part_bank_response_file_budget(output,r.bank_controller,"bank_controller")||
     !part_bank_response_file_budget(output,r.domain,"domain")||fputc('\n',output)==EOF)return false;
  if(r.loci_attempted>sizeof(r.locus)/sizeof(*r.locus))return false;
  for(size_t i=0;i<size_t(r.loci_attempted);++i){
    const auto& s=r.locus[i];const auto& selected=s.selection;
    if(fprintf(output,"%s_locus %s status=%s local_stop=%s",command,name,
        locus_trajectory_outcome_name(s.outcome),local_search_stop_name(s.local_stop))<0)return false;
    if(whole){
      const response_number local[]{
        {"starts_attempted",s.starts_attempted},{"start_duplicates",s.start_duplicates},
        {"endpoint_duplicates",s.endpoint_duplicates},{"strict_steps",s.strict_steps},
        {"local_endpoints",s.local_endpoints},{"retained_endpoints",s.retained_endpoints},
        {"discarded_endpoints",s.discarded_endpoints},{"remaining_loci",selected.remaining_loci},
        {"excluded_used_loci",selected.excluded_used_loci},{"whole_locus",selected.whole_locus},
        {"max_whole_leaves",selected.max_whole_leaves},{"max_whole_nodes",selected.max_whole_nodes},
        {"marked_ports_before",s.marked_ports_before},{"marked_ports_after",s.marked_ports_after},
        {"optional_ports_retired",s.optional_ports_retired}
      };
      if(!response_numbers(output,local,sizeof(local)/sizeof(*local),false))return false;
    }
    const response_number row[]{
      {"ordinal",s.ordinal},{"canonical_ordinal",selected.selected_ordinal},{"anchor_cut",selected.selected_cut},
      {"anchor_min_leaf",s.anchor_min_leaf},{"slot",s.slot},{"anchor_leaves",selected.part_leaves},
      {"child0_leaves",selected.child_leaves[0]},{"child1_leaves",selected.child_leaves[1]},
      {"eligible_loci",selected.eligible_loci},{"raw_eligible_loci",selected.raw_eligible_loci},
      {"metadata_excluded_loci",selected.metadata_excluded_loci},{"admitted_slots",selected.admitted_slots},
      {"metadata_excluded_slots",selected.metadata_excluded_slots},{"max_child_leaves",selected.max_child_leaves},
      {"max_child_nodes",selected.max_child_nodes},{"selection_prepared",selected.prepared},{"selection_completed",selected.completed},
      {"selection_work",selected.work},{"selection_rng_draws",selected.rng_draws},
      {"bank_before_version",s.bank_before},{"bank_after_version",s.bank_after},
      {"builder_before_version",s.builder_before},{"builder_after_version",s.builder_after},
      {"work",s.work},{"index_work",s.index_work},{"round_work",s.round_work},{"context_work",s.context_work},
      {"preparation_work",s.preparation_work},{"search_work",s.search_work},{"bank_work",s.bank_work},{"builder_work",s.builder_work},
      {"mapping_work",s.mapping_work},{"rebase_work",s.rebase_work},{"refresh_work",s.refresh_work},{"verification_work",s.verification_work},
      {"initial_rng_state",s.initial_rng_state},{"attempted_rng_state",s.attempted_rng_state},{"next_rng_state",s.next_rng_state},
      {"moves_scored",s.moves_scored},{"starts_finished",s.starts_finished},{"donors_staged",s.donors_staged},
      {"logical_sources_added",s.logical_sources_added},{"total",s.score},{"ua",s.ua_score},
      {"attempted",s.attempted},{"committed",s.committed},{"completed",s.completed},{"adopted",s.adopted},
      {"seed_reused",s.seed_reused},{"context_reused",s.context_reused},{"no_eligible",s.no_eligible}
    };
    if(!response_numbers(output,row,sizeof(row)/sizeof(*row),false)||
       !local_pattern_response(output,s.patterns)||fputc('\n',output)==EOF)return false;
    if(l.local.workers>1&&
       (fprintf(output,"%s_runtime %s ordinal=%llu scope=local_pattern_columns",command,name,
          static_cast<unsigned long long>(s.ordinal))<0||
        !spr_execution_response(output,"",s.execution)||fputc('\n',output)==EOF))return false;
  }
  return true;
}
bool conditional_session_fields(FILE* output,const rs_conditional_chart_session_metrics& s,
    const resident_rs_conditional_session_report* initial=nullptr,bool persistence=false) noexcept {
  const auto& r=s.search;
  if(fprintf(output," version=%llu",(unsigned long long)s.version)<0)return false;
  if(initial){const response_number fields[]{{"projection_work",initial->projection_work},
      {"projection_copy_bytes",initial->projection_copy_bytes},{"shared_domain_bytes",initial->shared_domain_bytes}};
    if(!response_numbers(output,fields,3,false))return false;}
  const char* phase=s.phase==rs_chart_session_phase::paused?"paused":s.phase==rs_chart_session_phase::complete?"complete":
    s.phase==rs_chart_session_phase::stopped?"stopped":s.phase==rs_chart_session_phase::finished?"finished":"unavailable";
  const char* outcome=r.outcome==rs_scaffold_outcome::complete?"complete":r.outcome==rs_scaffold_outcome::retained_incomplete?"retained_incomplete":"unavailable";
  if(fprintf(output," phase=%s status=%s outcome=%s stop=%s stop_error=%s",phase,conditional_status_name(r.status),outcome,
       chart_optimize_stop_name(r.stop),conditional_error_name(r.stop_error.code))<0)return false;
  const response_number fields[]{
    {"stop_error_offset",r.stop_error.offset},
    {persistence?"session_work":"work",s.work},
    {"advances",s.advances},
    {"prefixes_completed",s.prefixes_completed},
    {"next_port",s.next_port==__UINT64_MAX__?0:s.next_port},
    {"next_local_selector",s.next_port==__UINT64_MAX__?0:s.next_local_selector},
    {"next_rank_available",s.next_rank_available},
    {"next_rank",s.next_rank_available?s.next_rank:0},
    {"active_words_available",s.active_words_available},
    {"active_words",s.active_words_available?s.active_words:0},
    {"lower_bound_available",r.lower_bound_available},
    {"lower_bound",r.lower_bound_available?r.lower_bound:0},
    {"selected_rank_available",r.selected_derivation_available},
    {"selected_rank",r.selected_derivation_available?r.selected_derivation:0},
    {"total",r.upper_bound},
    {"ua",r.verification.ua_score},
    {"retained_budget",s.retained_budget},
    {persistence?"session_completed":"completed",r.completed},
    {"optimal",r.optimal},
    {"improved",r.improved},
    {persistence?"session_cancelled":"cancelled",r.cancelled},
    {"last_prefix_present",s.last_prefix.present},
  };
  return response_numbers(output,fields,sizeof(fields)/sizeof(*fields),false);
}
bool local_query_response(FILE* output,const char* name,rs_scaffold_outcome outcome,
    const resident_rs_local_query_report& report,const error& problem) noexcept {
  const auto& m=report.query;const auto& common=report.common;
  if(fprintf(output,"rs_local_domain_query %s outcome=%s stop_error=%s secondary_funding_role=context secondary_reservation_additive=0",
      name,local_query_outcome_name(outcome),conditional_error_name(problem.code))<0||
      !local_domain_fields(output,common.domain,true))return false;
  const response_number fields[]{
    {"stop_error_offset",problem.offset},{"query_attempted",m.attempted},{"query_finished",m.finished},
    {"query_adopted",m.adopted},{"query_retained",m.retained},{"query_published",m.published},
    {"query_cancelled",m.cancelled},{"query_stale",m.stale},{"query_work",m.work},{"query_copy_bytes",m.copy_bytes},
    {"query_prefix_limit",m.search.search.max_prefixes},{"query_extra_witness_limit",m.search.search.max_extra_witnesses},
    {"query_search_work",m.search_work},{"query_transfer_work",m.transfer_work},{"query_identity_work",m.identity_work},
    {"query_rebase_work",m.rebase_work},{"query_compile_work",m.compile_work},{"query_inventory_work",m.inventory_work},
    {"query_verification_work",m.verification_work},{"query_control_work",m.control_work},
    {"query_retired_ports",m.retired_ports},{"query_retired_contexts",m.retired_contexts},
    {"secondary_drained",m.secondary.current==0},{"handle",common.handle.generation},
    {"reserved_bytes",common.reserved_bytes},{"total_ns",common.total_ns}
  };
  if(!response_numbers(output,fields,sizeof(fields)/sizeof(*fields),false))return false;
  static constexpr const char* roles[]{"controller","domain","observations","context","local_owner","scratch","primary","alternate"};
  for(size_t i=0;i<8;++i)if(!part_bank_response_file_budget(output,common.budgets[i],roles[i]))return false;
  const resident_sample_budget secondary{m.secondary.limit,m.secondary.current,m.secondary.peak,
    m.secondary.scratch_peak,m.secondary.allocations,m.secondary.copy_bytes};
  if(!part_bank_response_file_budget(output,secondary,"secondary")||fputc('\n',output)==EOF)return false;
  if(fprintf(output,"rs_local_domain_query_search %s",name)<0||
     !conditional_session_fields(output,m.search,nullptr,true)||fputc('\n',output)==EOF)return false;
  const auto& search=m.search.search;const auto& pruning=search.pruning;
  if(fprintf(output,"rs_local_domain_query_pruning %s",name)<0)return false;
  const response_number bound_fields[]{
    {"requested",pruning.requested},{"baseline_ready",pruning.baseline_ready},{"baseline_fallback",pruning.fallback},
    {"baseline_capacity_bytes",pruning.capacity_bytes},{"baseline_charge_bytes",pruning.charge_bytes},
    {"baseline_copy_bytes",pruning.copy_bytes},{"baseline_classes",pruning.baseline_classes},
    {"baseline_capture_work",pruning.capture_work},{"baseline_lookup_work",pruning.lookup_work},{"baseline_lookups",pruning.lookups},
    {"prefix_dp_attempts",search.dp_attempts},{"full_prefix_bounds",search.bounds_completed},
    {"partial_sufficient_prunes",pruning.sufficient_prunes},{"pruned_prefixes",search.pruned_prefixes},
    {"exact_leaves",search.exact_leaves_completed},{"provisional_gains",search.provisional_gains},
    {"bound_tiles",search.bound_tiles},{"bound_class_visits",search.bound_classes_completed},
    {"bound_node_class_cells",search.bound_node_class_cells},
    {"last_bound_valid",pruning.last_valid},{"last_bound_exact",pruning.last_exact},{"last_bound_sufficient",pruning.last_sufficient},
    {"last_bound_classes",pruning.last_classes},{"last_bound_lower",pruning.last_valid?pruning.last_lower_bound:0},
    {"last_prefix_present",m.search.last_prefix.present},
    {"last_prefix_bound_exact",m.search.last_prefix.present&&m.search.last_prefix.bound_exact}
  };
  if(!response_numbers(output,bound_fields,sizeof(bound_fields)/sizeof(*bound_fields)))return false;
  const auto& compact=search.compact;
  if(fprintf(output,"rs_local_domain_query_compact %s",name)<0)return false;
  const response_number compact_fields[]{
    {"requested",compact.requested},{"plan_ready",compact.plan_ready},{"responses_ready",compact.responses_ready},
    {"classes",compact.classes},{"fixed_roots",compact.fixed_roots},{"transfer_paths",compact.transfer_paths},
    {"fixed_nodes",compact.fixed_nodes},{"unary_nodes",compact.unary_nodes},{"live_nodes",compact.live_nodes},{"live_arcs",compact.live_arcs},
    {"compile_work",compact.compile_work},{"prepare_work",compact.prepare_work},
    {"selection_work",compact.selection_work},{"evaluation_work",compact.evaluation_work},
    {"fixed_node_class_cells",compact.fixed_node_class_cells},{"basis_node_class_cells",compact.basis_node_class_cells},
    {"live_node_class_cells",compact.live_node_class_cells},{"encoding_work",compact.encoding_work},
    {"application_work",compact.application_work},{"encodes",compact.encodes},{"applications",compact.applications},
    {"response_reads",compact.response_reads},{"cache_payload_bytes",compact.cache_payload_bytes},
    {"cache_capacity_bytes",compact.cache_capacity_bytes},{"cache_charge_bytes",compact.cache_charge_bytes},
    {"geometry_capacity_bytes",compact.geometry_capacity_bytes},
    {"preparation_scratch_peak_bytes",compact.preparation_scratch_peak_bytes},
    {"live_plane_capacity_bytes",compact.live_plane_capacity_bytes},{"copy_bytes",compact.copy_bytes},
    {"reuse_dependency_arcs",compact.reuse_dependency_arcs},{"reuse_cached_operations",compact.reuse_cached_operations},
    {"reuse_classes",compact.reuse_classes},{"reuse_capacity_bytes",compact.reuse_capacity_bytes},{"reuse_charge_bytes",compact.reuse_charge_bytes},
    {"reuse_dirty_operations",compact.reuse_dirty_operations},{"reuse_dirty_arcs",compact.reuse_dirty_arcs},
    {"reuse_reads",compact.reuse_reads},{"reuse_writes",compact.reuse_writes},{"reuse_miss_tiles",compact.reuse_miss_tiles},
    {"reuse_committed_tiles",compact.reuse_committed_tiles},{"reuse_requested",compact.reuse_requested},
    {"reuse_ready",compact.reuse_ready},{"reuse_fallback",compact.reuse_fallback},{"reuse_withdrawn",compact.reuse_withdrawn}
  };
  if(!response_numbers(output,compact_fields,sizeof(compact_fields)/sizeof(*compact_fields)))return false;
  const rs_score_metrics* gates[]{&m.source,&m.winner,&m.round,&m.final};
  static constexpr const char* gate_names[]{"source","winner","round","final"};
  for(size_t i=0;i<4;++i){const auto& gate=*gates[i];
    if(fprintf(output,"rs_local_domain_query_gate %s gate=%s status=%s",name,gate_names[i],conditional_status_name(gate.status))<0)return false;
    const response_number values[]{{"work",gate.work},{"total",gate.score},{"ua",gate.ua_score},
      {"classes",gate.classes},{"sites",gate.sites},{"logical_leaves",gate.logical_leaves},{"completed",gate.completed}};
    if(!response_numbers(output,values,sizeof(values)/sizeof(*values)))return false;
  }
  return local_query_summary_response(output,name,m.summary);
}
bool conditional_prefix_response(FILE* output,const char* name,const rs_conditional_prefix_interval& p) noexcept {
  if(!p.present)return true;
  if(fprintf(output,"rs_conditional_chart_prefix %s",name)<0)return false;
  const response_number fields[]{{"depth",p.depth},{"interval_first_available",p.first_available},
    {"interval_first",p.first_available?p.first:0},{"interval_word_count_available",p.words_available},
    {"interval_word_count",p.words_available?p.words:0},{"lower_bound",p.lower_bound}};
  return response_numbers(output,fields,6);
}
bool conditional_persistence_fields(FILE* output,const rs_conditional_chart_persistence_metrics& p) noexcept {
  const response_number fields[]{
    {"work",p.work},
    {"io_work",p.io_work},
    {"identity_work",p.identity_work},
    {"structure_work",p.structure_work},
    {"rebuild_work",p.rebuild_work},
    {"verification_work",p.verification_work},
    {"bytes",p.bytes},
    {"mapped_bytes",p.mapped_bytes},
    {"copy_bytes",p.copy_bytes},
    {"io_peak_bytes",p.io_peak_bytes},
    {"domain_peak_bytes",p.domain_peak_bytes},
    {"query_peak_bytes",p.query_peak_bytes},
    {"attempted",p.attempted},
    {"completed",p.completed},
    {"published",p.published},
    {"restored",p.restored},
    {"integrity_checked",p.integrity_checked},
    {"snapshot_matched",p.snapshot_matched},
    {"cancelled",p.cancelled},
  };
  return response_numbers(output,fields,sizeof(fields)/sizeof(*fields),false);
}
bool conditional_persistence_response(FILE* output,const char* verb,const char* name,
    const rs_conditional_chart_persistence_metrics& p,bool builder) noexcept {
  if(fprintf(output,"%s %s",verb,name)<0)return false;
  if(builder?!conditional_builder_fields(output,p.builder,true):!conditional_session_fields(output,p.session,nullptr,true))return false;
  if(!conditional_persistence_fields(output,p)||fputc('\n',output)==EOF)return false;
  return builder||conditional_prefix_response(output,name,p.session.last_prefix);
}
const char* conditional_accumulation_stop_name(rs_conditional_accumulation_stop stop) noexcept {
  switch(stop){
    case rs_conditional_accumulation_stop::initialized:return "initialized";
    case rs_conditional_accumulation_stop::no_eligible:return "no_eligible";
    case rs_conditional_accumulation_stop::observed:return "observed";
    case rs_conditional_accumulation_stop::locus_limit:return "locus_limit";
    default:return "invalid";
  }
}
bool conditional_accumulation_response(FILE* output,const char* verb,const char* name,
    const resident_rs_conditional_accumulation_report& r,bool inspection=false) noexcept {
  const auto& info=r.after;const auto& s=info.stream;
  const auto* status=inspection?(!s.configured?"unconfigured":info.current?"ready":"stale"):conditional_accumulation_stop_name(r.stop);
  if(fprintf(output,"%s %s status=%s scope=sampled_mandatory_preserving_conditional mode=serial bound_authority=none",verb,name,status)<0)return false;
  const response_number fields[]{
    {"configured",s.configured},
    {"current",info.current},
    {"current_bank_version",info.current_bank_version},
    {"current_builder_version",info.current_builder_version},
    {"basis_bank_version",s.basis_bank_version},
    {"basis_builder_version",s.basis_builder_version},
    {"initial_rng_state",s.initial_rng_state},
    {"next_rng_state",s.next_rng_state},
    {"draws_per_locus",s.draws_per_locus},
    {"min_leaves",s.min_leaves},
    {"max_leaves",s.max_leaves},
    {"max_work",s.max_work},
    {"cumulative_work",s.work},
    {"max_classes",s.max_classes},
    {"tile_classes",s.tile_classes},
    {"max_sources",s.max_sources},
    {"max_options",s.max_options},
    {"max_derivations",s.max_derivations},
    {"batches_committed",s.batches_committed},
    {"loci_committed",s.loci_committed},
    {"proposals_committed",s.proposals_committed},
    {"sources_committed",s.sources_committed},
    {"requested_work",r.requested_work},
    {"effective_work",r.effective_work},
    {"requested_loci",r.requested_loci},
    {"loci_attempted",r.loci_attempted},
    {"loci_completed",r.loci_completed},
    {"proposals_attempted",r.proposals_attempted},
    {"proposals_completed",r.proposals_completed},
    {"materialized",r.materialized},
    {"whole_duplicates",r.whole_duplicates},
    {"no_preserving_pairs",r.no_preserving_pairs},
    {"sources_staged",r.sources_staged},
    {"sources_published",r.sources_published},
    {"changed_ports",r.update.update.changed_ports},
    {"rebuilt_ports",r.update.update.rebuilt_ports},
    {"compiled_nodes_new",r.update.update.compiled_nodes_new},
    {"compiled_nodes_shared",r.update.update.compiled_nodes_shared},
    {"work_delta",r.work},
    {"control_work",r.control_work},
    {"plan_work",r.plan_work},
    {"selection_work",r.selection_work},
    {"protection_work",r.protection_work},
    {"proposal_work",r.proposal_work},
    {"bank_work",r.bank_work},
    {"builder_work",r.builder_work},
    {"trace_work",r.trace_work},
    {"copied_bytes",r.copied_bytes},
    {"growth_copy_bytes",r.growth_copy_bytes},
    {"trace_copy_bytes",r.trace_copy_bytes},
    {"attempted_rng_state",r.attempted_rng_state},
    {"rng_draws",r.rng_draws},
    {"attempted",r.attempted},
    {"completed",r.completed},
    {"published",r.published},
    {"stream_committed",r.stream_committed},
    {"cancelled",r.cancelled},
    {"controller_current_bytes",r.controller.current_bytes},
    {"controller_peak_bytes",r.controller.peak_bytes},
    {"domain_current_bytes",r.domain.current_bytes},
    {"domain_peak_bytes",r.domain.peak_bytes},
    {"query_peak_bytes",r.query.peak_bytes},
    {"proposal_peak_bytes",r.proposal_peak_bytes},
    {"total_ns",r.total_ns}
  };
  return response_numbers(output,fields,sizeof(fields)/sizeof(*fields),false)&&fputc('\n',output)!=EOF;
}
bool conditional_accumulation_persistence_response(FILE* output,const char* verb,const char* name,
    const resident_rs_conditional_accumulation_persistence_report& r) noexcept {
  const auto& p=r.persistence.persistence;const auto& s=r.stream.stream;
  if(fprintf(output,"%s %s status=complete artifact=conditional_accumulation format=1 paired_bank=required",verb,name)<0)return false;
  const response_number fields[]{
    {"configured",s.configured},
    {"current",r.stream.current},
    {"bank_version",r.stream.current_bank_version},
    {"builder_version",r.stream.current_builder_version},
    {"next_rng_state",s.next_rng_state},
    {"stream_work",s.work},
    {"stream_max_work",s.max_work},
    {"bytes",p.bytes},
    {"work",p.work},
    {"io_work",p.io_work},
    {"identity_work",p.identity_work},
    {"structure_work",p.structure_work},
    {"rebuild_work",p.rebuild_work},
    {"verification_work",p.verification_work},
    {"published",p.published},
    {"restored",p.restored},
    {"integrity_checked",p.integrity_checked},
    {"snapshot_matched",p.snapshot_matched},
    {"temporary_created",p.temporary_created},
    {"temporary_cleaned",p.temporary_cleaned},
    {"mapped_bytes",p.mapped_bytes},
    {"copy_bytes",p.copy_bytes},
    {"io_peak_bytes",p.io_peak_bytes},
    {"domain_peak_bytes",p.domain_peak_bytes},
    {"query_peak_bytes",p.query_peak_bytes},
    {"total_ns",r.persistence.total_ns}
  };
  return response_numbers(output,fields,sizeof(fields)/sizeof(*fields),false)&&fputc('\n',output)!=EOF;
}
bool conditional_runtime_response(FILE* output,const char* name,const rs_chart_execution_metrics& runtime,bool passive) noexcept {
  if(fprintf(output,"rs_conditional_chart_parallel_runtime %s scope=same_prefix_class_tiles mode=%s",name,
       runtime.parallel_tiles?"parallel":passive?"passive":"serial")<0)return false;
  const response_number fields[]{
    {"workers_requested",runtime.workers_requested},
    {"workers_used",runtime.workers_used},
    {"lanes_peak",runtime.lanes_peak},
    {"parallel_tiles",runtime.parallel_tiles},
    {"serial_tiles",runtime.serial_tiles},
    {"serial_tail_tiles",runtime.serial_tail_tiles},
    {"submitted",runtime.submitted},
    {"succeeded",runtime.succeeded},
    {"failed",runtime.failed},
    {"peak_active_jobs",runtime.peak_active_jobs},
    {"planning_work",runtime.planning_work},
    {"kernel_work",runtime.kernel_work},
    {"reduction_work",runtime.reduction_work},
    {"scratch_peak_bytes",runtime.scratch_peak_bytes},
    {"runtime_control_bytes",runtime.runtime_control_bytes},
    {"runtime_stack_bytes",runtime.runtime_stack_bytes},
    {"joins",runtime.joins},
    {"drains",runtime.drains},
    {"attempted",runtime.attempted},
    {"prepared",runtime.prepared},
    {"completed",runtime.completed},
    {"cancelled",runtime.cancelled},
    {"serial_fallback",runtime.serial_fallback},
    {"joined",runtime.joined},
    {"drained",runtime.drained},
    {"total_ns",runtime.total_ns},
  };
  return response_numbers(output,fields,sizeof(fields)/sizeof(*fields));
}

bool chart_optimize_response(FILE* output,const char* name,const resident_rs_chart_optimize_report& report,
    const rs_chart_optimize_trace& trace) noexcept {
  for(const auto& part:trace.initial.domain.parts){
    if(fprintf(output,"rs_chart_optimize_part %s scope=global_initial_chart",name)<0)return false;
    const response_number fields[]{
      {"index",part.ordinal},{"carrier_cut",part.requested.cut},{"part_leaves",part.part_leaves},
      {"partition_begin",part.partition_begin},{"partition_count",part.partition_count},{"derivations",part.derivations},
      {"requested_partition",part.requested.partition},{"requested_left",part.requested.left},{"requested_right",part.requested.right},
      {"returned_partition",part.returned_partition},{"returned_left",part.returned_left},{"returned_right",part.returned_right}
    };
    if(!response_numbers(output,fields,sizeof(fields)/sizeof(*fields)))return false;
  }
  for(const auto& part:trace.initial.domain.partitions){
    if(fprintf(output,"rs_chart_optimize_partition %s scope=global_initial_chart",name)<0)return false;
    const response_number fields[]{
      {"part",part.part},{"index",part.partition},{"left_leaves",part.slot_leaves[0]},{"right_leaves",part.slot_leaves[1]},
      {"left_options",part.slot_options[0]},{"right_options",part.slot_options[1]},
      {"derivation_offset",part.derivation_offset},{"derivations",part.derivations}
    };
    if(!response_numbers(output,fields,sizeof(fields)/sizeof(*fields)))return false;
  }
  for(const auto& row:trace.initial.hierarchy){
    if(fprintf(output,"rs_chart_optimize_hierarchy %s scope=global_initial_chart",name)<0)return false;
    const response_number fields[]{
      {"index",row.ordinal},{"parent",row.parent},{"depth",row.depth},{"compiled_node",row.compiled_node}
    };
    if(!response_numbers(output,fields,sizeof(fields)/sizeof(*fields)))return false;
  }
  for(const auto& row:trace.prefixes){
    if(fprintf(output,"rs_chart_optimize_prefix %s scope=nonroot_raw_prefix",name)<0)return false;
    const response_number fields[]{
      {"depth",row.depth},{"parent_row",row.parent_row},{"ordinal",row.ordinal},{"partition",row.partition},{"left",row.left},{"right",row.right},
      {"prefix_ordinal",row.prefix_ordinal},{"prefix_ordinal_available",row.prefix_ordinal_available},
      {"lower_bound",row.lower_bound},{"lower_bound_available",row.lower_bound_available},{"upper_bound",row.upper_bound},
      {"dp_started",row.dp_started},{"completed",row.completed},{"pruned",row.pruned},{"exact",row.exact},{"cancelled",row.cancelled},
      {"work",row.work},{"restore_work",row.restore_work},{"bound_work",row.bound_work},{"tiles",row.tiles},
      {"classes_completed",row.classes_completed},{"node_class_cells",row.node_class_cells},{"source_copy_bytes",row.source_copy_bytes}
    };
    if(!response_numbers(output,fields,sizeof(fields)/sizeof(*fields),true))return false;
  }
  for(const auto& row:trace.selected){
    if(fprintf(output,"rs_chart_optimize_selected %s scope=retained_whole_raw_tuple",name)<0)return false;
    const response_number fields[]{{"index",row.ordinal},{"carrier_cut",row.cut},{"partition",row.partition},{"left",row.left},{"right",row.right}};
    if(!response_numbers(output,fields,sizeof(fields)/sizeof(*fields),true))return false;
  }
  const auto& search=report.optimization;const auto& initial=search.initial;const auto& bounds=initial.bounds;
  if(fprintf(output,"rs_chart_optimize %s status=%s outcome=%s stop=%s scope=laminar_common_closed_chart bound_scope=coherent_finite_grammar initial_bound_scope=class_relaxation traversal=lexicographic_raw_prefix_dfs pruning=complete_prefix_lb selection=all_current_common_proper_left_to_right derivation_count=raw_source_option_product carrier_normalization=%s output_normalization=%s handle=%u:%llu",name,
      search.completed?"complete":"incomplete",search.completed?"complete":"retained_incomplete",chart_optimize_stop_name(search.stop),
      normalization_name(report.normalization),normalization_name(report.output_normalization),report.result.slot,
      static_cast<unsigned long long>(report.result.generation))<0)return false;
  const response_number fields[]{
    {"before_version",report.before.version},{"after_version",report.after.version},{"bank_donors",report.before.donor_count},
    {"min_leaves",report.min_leaves},{"max_leaves",report.max_leaves},{"max_prefixes",search.max_prefixes},
    {"max_extra_witnesses",search.max_extra_witnesses},{"lower_bound",search.lower_bound},{"lower_bound_available",search.lower_bound_available},
    {"upper_bound",search.upper_bound},{"total",search.verification.score},{"ua",search.verification.ua_score},
    {"verified",search.verification.completed},{"witness_verified",search.witness_verified},{"returned_identity",search.returned_identity},
    {"completed",search.completed},{"optimal",search.optimal},{"improved",search.improved},
    {"improvements",search.improvements},{"initial_relaxed_lower_bound",bounds.lower_bound},{"initial_lower_bound_available",bounds.lower_bound_available},
    {"initial_upper_bound",bounds.upper_bound},{"initial_fixed_total",bounds.fixed_total},{"initial_completed",bounds.completed},
    {"initial_returned_identity",bounds.returned_identity},{"initial_requested_identity",bounds.requested_identity},{"initial_requested_complete",bounds.requested_complete},
    {"initial_witness_verified",bounds.witness_verified},{"seed_total",bounds.seed_verification.score},{"seed_ua",bounds.seed_verification.ua_score},
    {"seed_verified",bounds.seed_verification.completed},{"seed_emission_attempts",search.seed_emission_attempts},{"seed_emissions_completed",search.seed_emissions_completed},
    {"seed_score_attempts",search.seed_score_attempts},{"seed_scores_completed",search.seed_scores_completed},{"prefix_transactions",search.prefix_transactions},
    {"dp_attempts",search.dp_attempts},{"bounds_completed",search.bounds_completed},{"pruned_prefixes",search.pruned_prefixes},
    {"exact_leaves_completed",search.exact_leaves_completed},{"identity_skipped",search.identity_skipped},{"max_prefix_depth",search.max_prefix_depth},
    {"provisional_gains",search.provisional_gains},{"witness_attempts",search.witness_attempts},{"emission_attempts",search.emission_attempts},
    {"emissions_completed",search.emissions_completed},{"whole_score_attempts",search.whole_score_attempts},{"whole_scores_completed",search.whole_scores_completed},
    {"selected_derivation",search.selected_derivation},{"selected_derivation_available",search.selected_derivation_available},{"selected_by_band",initial.selected_by_band},
    {"selection_completed",initial.selection_completed},{"candidates",initial.candidates},{"common_ports",initial.common_ports},
    {"excluded_ports",initial.excluded_ports},{"parts",bounds.part_count},{"parts_completed",bounds.parts_completed},
    {"maximal_ports",initial.maximal_ports},{"nested_ports",initial.nested_ports},{"max_depth",initial.max_depth},
    {"covered_leaves",initial.covered_leaves},{"outside_leaves",initial.outside_leaves},{"source_count",bounds.source_count},
    {"sources_checked",bounds.sources_checked},{"pinned_sources",bounds.pinned_sources},{"carrier_nodes",initial.carrier_nodes},
    {"source_maps",initial.source_maps},{"source_map_nodes",initial.source_map_nodes},{"source_map_matches",initial.source_map_matches},
    {"classes",bounds.classes},{"sites",bounds.sites},{"logical_leaves",bounds.logical_leaves},
    {"partitions",bounds.partitions},{"slot_options",bounds.slot_options},{"derivations",bounds.derivations},
    {"count_available",bounds.count_available},{"unique_whole_count_available",initial.unique_whole_count_available},{"compiled_nodes",bounds.compiled_nodes},
    {"compiled_partitions",bounds.compiled_partitions},{"compiled_slots",bounds.compiled_slots},{"compiled_alternatives",bounds.compiled_alternatives},
    {"context_nodes",initial.context_nodes},{"child_references",initial.child_references},{"domain_complete",bounds.domain_complete},
    {"retained",report.retained},{"published",report.published},{"cancelled",report.cancelled},
    {"stop_error_code",uint64_t(report.stop_error.code)},{"work",report.work},{"control_work",report.control_work},
    {"kernel_work",report.kernel_work},{"initial_work",initial.work},{"search_setup_work",search.setup_work},
    {"search_control_work",search.control_work},{"restore_work",search.restore_work},{"bound_work",search.bound_work},
    {"witness_work",search.witness_work},{"verification_work_subset",search.verification_work},{"initial_selection_work",initial.selection_work},
    {"initial_selection_compatibility_work_subset",initial.selection_compatibility_work},{"initial_bounds_work",bounds.work},{"initial_binding_work",bounds.binding_work},
    {"initial_compile_work",bounds.compile_work},{"initial_source_map_work_subset",initial.source_map_work},{"initial_hierarchy_work_subset",initial.hierarchy_work},
    {"initial_seed_work",bounds.seed_work},{"initial_envelope_work",bounds.envelope_work},{"initial_fixed_work",bounds.fixed_work},
    {"initial_selected_work",bounds.selected_work},{"initial_control_work",bounds.control_work},{"initial_verification_work_subset",bounds.verification_work},
    {"initial_envelope_tiles",bounds.envelope_tiles},{"initial_envelope_classes_completed",bounds.envelope_classes_completed},{"initial_envelope_node_class_cells",bounds.envelope_node_class_cells},
    {"initial_fixed_tiles",bounds.fixed_tiles},{"initial_fixed_classes_completed",bounds.fixed_classes_completed},{"initial_fixed_node_class_cells",bounds.fixed_node_class_cells},
    {"max_tile_classes",bounds.max_tile_classes},{"bound_tiles",search.bound_tiles},{"bound_classes_completed",search.bound_classes_completed},
    {"bound_node_class_cells",search.bound_node_class_cells},{"source_copy_bytes",search.source_copy_bytes},{"initial_source_copy_bytes_subset",initial.source_copy_bytes},
    {"extra_copy_bytes_subset",search.extra_copy_bytes},{"report_copy_bytes",report.report_copy_bytes},{"input_copy_bytes",report.input_copy_bytes},
    {"materialized_nodes",search.materialized_nodes},{"materialized_clade_members",search.materialized_clade_members},{"topology_copy_bytes",search.topology_copy_bytes},
    {"prefix_trace_rows",search.prefix_trace_rows},{"trace_copy_bytes",search.trace_copy_bytes},{"initial_trace_copy_bytes_subset",trace.initial.copy_bytes},
    {"prefix_trace_copy_bytes_subset",trace.prefix_copy_bytes},{"selected_trace_copy_bytes_subset",trace.selected_copy_bytes},{"trace_capacity_bytes",search.trace_capacity_bytes},
    {"trace_charge_bytes",search.trace_charge_bytes},{"initial_trace_completed",trace.initial.completed},{"trace_completed",trace.completed},
    {"max_work",report.max_work},{"max_classes",report.max_classes},{"tile_classes",report.tile_classes},
    {"reserved_bytes",report.reserved_bytes},{"total_ns",report.total_ns}
  };
  return response_numbers(output,fields,sizeof(fields)/sizeof(*fields),false)&&
    part_bank_response_file_budget(output,report.controller,"controller")&&
    part_bank_response_file_budget(output,report.query,"query")&&
    part_bank_response_file_budget(output,report.output,"output")&&fputc('\n',output)!=EOF;
}
const char* chart_fanout_stop_name(rs_chart_fanout_stop stop) noexcept {
  switch(stop){
    case rs_chart_fanout_stop::none:return "none";
    case rs_chart_fanout_stop::children_complete:return "children_complete";
    case rs_chart_fanout_stop::terminal_prefix:return "terminal_prefix";
    case rs_chart_fanout_stop::child_limit:return "child_limit";
    case rs_chart_fanout_stop::resource_limit:return "resource_limit";
    case rs_chart_fanout_stop::cancelled:return "cancelled";
  }
  return "none";
}
bool chart_fanout_response(FILE* output,const char* name,const resident_rs_chart_fanout_report& report,
    const rs_chart_fanout_trace& trace) noexcept {
  for(const auto& part:trace.parent.initial.domain.parts){
    if(fprintf(output,"rs_chart_fanout_part %s scope=global_initial_chart",name)<0)return false;
    const response_number fields[]{
      {"index",part.ordinal},{"carrier_cut",part.requested.cut},{"part_leaves",part.part_leaves},
      {"partition_begin",part.partition_begin},{"partition_count",part.partition_count},{"derivations",part.derivations},
      {"requested_partition",part.requested.partition},{"requested_left",part.requested.left},{"requested_right",part.requested.right},
      {"returned_partition",part.returned_partition},{"returned_left",part.returned_left},{"returned_right",part.returned_right}
    };
    if(!response_numbers(output,fields,sizeof(fields)/sizeof(*fields)))return false;
  }
  for(const auto& part:trace.parent.initial.domain.partitions){
    if(fprintf(output,"rs_chart_fanout_partition %s scope=global_initial_chart",name)<0)return false;
    const response_number fields[]{
      {"part",part.part},{"index",part.partition},{"left_leaves",part.slot_leaves[0]},{"right_leaves",part.slot_leaves[1]},
      {"left_options",part.slot_options[0]},{"right_options",part.slot_options[1]},
      {"derivation_offset",part.derivation_offset},{"derivations",part.derivations}
    };
    if(!response_numbers(output,fields,sizeof(fields)/sizeof(*fields)))return false;
  }
  for(const auto& row:trace.parent.initial.hierarchy){
    if(fprintf(output,"rs_chart_fanout_hierarchy %s scope=global_initial_chart",name)<0)return false;
    const response_number fields[]{
      {"index",row.ordinal},{"parent",row.parent},{"depth",row.depth},{"compiled_node",row.compiled_node}
    };
    if(!response_numbers(output,fields,sizeof(fields)/sizeof(*fields)))return false;
  }
  for(const auto& row:trace.parent.assigned){
    if(fprintf(output,"rs_chart_fanout_assignment %s scope=ordinary_parent_prefix",name)<0)return false;
    const response_number fields[]{
      {"index",row.ordinal},{"carrier_cut",row.cut},{"partition",row.partition},{"left",row.left},{"right",row.right}
    };
    if(!response_numbers(output,fields,sizeof(fields)/sizeof(*fields)))return false;
  }
  for(const auto& row:trace.children){
    if(fprintf(output,"rs_chart_fanout_child %s scope=immediate_raw_child",name)<0)return false;
    const response_number fields[]{
      {"ordinal",row.ordinal},{"partition",row.partition},{"left",row.left},{"right",row.right},
      {"prefix_ordinal",row.prefix_ordinal},{"prefix_ordinal_available",row.prefix_ordinal_available},
      {"lower_bound",row.lower_bound},{"lower_bound_available",row.lower_bound_available},{"refuted",row.refuted},
      {"returned_prefix_witness",row.returned_prefix_witness},{"dp_started",row.dp_started},
      {"completed",row.completed},{"cancelled",row.cancelled},{"work",row.work},
      {"restore_work",row.restore_work},{"bound_work",row.bound_work},{"tiles",row.tiles},
      {"classes_completed",row.classes_completed},{"node_class_cells",row.node_class_cells},{"source_copy_bytes",row.source_copy_bytes}
    };
    if(!response_numbers(output,fields,sizeof(fields)/sizeof(*fields)))return false;
  }
  const auto& fanout=report.fanout;const auto& parent=fanout.parent;
  const auto& initial=parent.initial;const auto& bounds=initial.bounds;
  if(fprintf(output,"rs_chart_prefix_fanout %s status=%s outcome=%s stop=%s scope=laminar_common_closed_chart parent_scope=assigned_prefix split_scope=all_immediate_raw_children returned_scope=global_identity children_order=partition_left_right selection=all_current_common_proper_left_to_right derivation_count=raw_source_option_product carrier_normalization=%s output_normalization=%s handle=%u:%llu",name,
      fanout.completed?"complete":"incomplete",fanout.completed?"complete":"retained_incomplete",chart_fanout_stop_name(fanout.stop),
      normalization_name(report.normalization),normalization_name(report.output_normalization),report.result.slot,
      static_cast<unsigned long long>(report.result.generation))<0)return false;
  const response_number fields[]{
    {"before_version",report.before.version},{"after_version",report.after.version},{"bank_donors",report.before.donor_count},
    {"min_leaves",report.min_leaves},{"max_leaves",report.max_leaves},{"parent_count",parent.prefix_count},
    {"parent_ordinal",parent.prefix_ordinal},{"parent_ordinal_available",parent.prefix_ordinal_available},{"ranked",parent.ranked},
    {"parent_validated",parent.prefix_validated},{"parent_complete_assignment",parent.complete_assignment},
    {"parent_suffix_derivations",parent.suffix_derivations},{"parent_suffix_count_available",parent.suffix_count_available},
    {"parent_lower_bound",parent.prefix_lower_bound},{"parent_lower_bound_available",parent.prefix_lower_bound_available},
    {"parent_refuted",parent.prefix_refuted},{"returned_parent_witness",parent.returned_prefix_witness},
    {"parent_reused_initial_bound",parent.reused_initial_bound},{"parent_completed",parent.completed},
    {"max_children",fanout.max_children},{"next_port",fanout.next_port},{"children",fanout.children},
    {"children_count_available",fanout.children_count_available},{"child_transactions",fanout.child_transactions},
    {"dp_attempts",fanout.dp_attempts},{"children_completed",fanout.children_completed},{"children_refuted",fanout.children_refuted},
    {"terminal",fanout.terminal},{"split_lower_bound",fanout.split_lower_bound},
    {"split_lower_bound_available",fanout.split_lower_bound_available},{"split_refuted",fanout.split_refuted},{"completed",fanout.completed},
    {"global_upper_bound",fanout.global_upper_bound},{"global_ua",fanout.global_ua_score},
    {"global_witness_verified",fanout.witness_verified},{"total",fanout.global_upper_bound},{"ua",fanout.global_ua_score},
    {"returned_verified",bounds.verification.completed},{"initial_lower_bound",bounds.lower_bound},
    {"initial_lower_bound_available",bounds.lower_bound_available},{"initial_upper_bound",bounds.upper_bound},
    {"initial_fixed_total",bounds.fixed_total},{"initial_completed",bounds.completed},{"initial_equal_bounds",bounds.equal_bounds},
    {"initial_requested_identity",bounds.requested_identity},{"initial_requested_complete",bounds.requested_complete},
    {"initial_returned_identity",bounds.returned_identity},{"initial_witness_verified",bounds.witness_verified},
    {"seed_total",bounds.seed_verification.score},{"seed_ua",bounds.seed_verification.ua_score},{"seed_verified",bounds.seed_verification.completed},
    {"selected_fresh_total",bounds.selected_verification.score},{"selected_fresh_ua",bounds.selected_verification.ua_score},
    {"selected_fresh_verified",bounds.selected_verification.completed},
    {"selected_by_band",initial.selected_by_band},{"selection_completed",initial.selection_completed},
    {"candidates",initial.candidates},{"common_ports",initial.common_ports},{"excluded_ports",initial.excluded_ports},
    {"parts",bounds.part_count},{"parts_completed",bounds.parts_completed},{"maximal_ports",initial.maximal_ports},
    {"nested_ports",initial.nested_ports},{"max_depth",initial.max_depth},
    {"covered_leaves",initial.covered_leaves},{"outside_leaves",initial.outside_leaves},
    {"source_count",bounds.source_count},{"sources_checked",bounds.sources_checked},{"pinned_sources",bounds.pinned_sources},
    {"carrier_nodes",initial.carrier_nodes},{"source_maps",initial.source_maps},{"source_map_nodes",initial.source_map_nodes},
    {"source_map_matches",initial.source_map_matches},{"classes",bounds.classes},{"sites",bounds.sites},{"logical_leaves",bounds.logical_leaves},
    {"partitions",bounds.partitions},{"slot_options",bounds.slot_options},{"derivations",bounds.derivations},{"count_available",bounds.count_available},
    {"unique_whole_count",initial.unique_whole_count},{"unique_whole_count_available",initial.unique_whole_count_available},
    {"compiled_nodes",bounds.compiled_nodes},{"compiled_partitions",bounds.compiled_partitions},
    {"compiled_slots",bounds.compiled_slots},{"compiled_alternatives",bounds.compiled_alternatives},
    {"context_nodes",initial.context_nodes},{"child_references",initial.child_references},{"domain_complete",bounds.domain_complete},
    {"retained",report.retained},{"published",report.published},{"cancelled",report.cancelled},{"stop_error_code",uint64_t(report.stop_error.code)},
    {"work",report.work},{"control_work",report.control_work},{"kernel_work",report.kernel_work},{"parent_work",parent.work},
    {"fanout_setup_work",fanout.setup_work},{"fanout_control_work",fanout.control_work},
    {"child_work",fanout.child_work},{"child_restore_work",fanout.restore_work},{"child_bound_work",fanout.bound_work},
    {"child_tiles",fanout.tiles},{"child_classes_completed",fanout.classes_completed},{"child_node_class_cells",fanout.node_class_cells},
    {"initial_work",initial.work},{"parent_setup_work",parent.setup_work},{"parent_prefix_work",parent.prefix_work},{"parent_control_work",parent.control_work},
    {"initial_selection_work",initial.selection_work},{"initial_bounds_work",bounds.work},
    {"initial_selection_compatibility_work_subset",initial.selection_compatibility_work},
    {"initial_binding_work",bounds.binding_work},{"initial_compile_work",bounds.compile_work},
    {"initial_hierarchy_work_subset",initial.hierarchy_work},{"initial_source_map_work_subset",initial.source_map_work},
    {"initial_seed_work",bounds.seed_work},{"initial_envelope_work",bounds.envelope_work},{"initial_fixed_work",bounds.fixed_work},
    {"initial_selected_work",bounds.selected_work},{"initial_control_work",bounds.control_work},{"verification_work_subset",bounds.verification_work},
    {"initial_envelope_tiles",bounds.envelope_tiles},{"initial_envelope_classes_completed",bounds.envelope_classes_completed},
    {"initial_envelope_node_class_cells",bounds.envelope_node_class_cells},
    {"initial_fixed_tiles",bounds.fixed_tiles},{"initial_fixed_classes_completed",bounds.fixed_classes_completed},
    {"initial_fixed_node_class_cells",bounds.fixed_node_class_cells},{"max_tile_classes",bounds.max_tile_classes},
    {"parent_tiles",parent.tiles},{"parent_classes_completed",parent.classes_completed},{"parent_node_class_cells",parent.node_class_cells},
    {"source_copy_bytes",fanout.source_copy_bytes},{"parent_source_copy_bytes_subset",parent.source_copy_bytes},
    {"fanout_extra_copy_bytes_subset",fanout.extra_copy_bytes},{"initial_source_copy_bytes_subset",initial.source_copy_bytes},
    {"parent_extra_copy_bytes_subset",parent.extra_copy_bytes},{"report_copy_bytes",report.report_copy_bytes},{"input_copy_bytes",report.input_copy_bytes},
    {"materialized_nodes",bounds.materialized_nodes},{"materialized_clade_members",bounds.materialized_clade_members},{"topology_copy_bytes",bounds.topology_copy_bytes},
    {"child_trace_rows",fanout.child_trace_rows},{"trace_copy_bytes",fanout.trace_copy_bytes},
    {"parent_trace_copy_bytes_subset",parent.trace_copy_bytes},{"child_trace_copy_bytes_subset",trace.child_copy_bytes},
    {"trace_capacity_bytes",fanout.trace_capacity_bytes},{"trace_charge_bytes",fanout.trace_charge_bytes},
    {"initial_trace_completed",trace.parent.initial.completed},{"parent_trace_completed",trace.parent.completed},{"trace_completed",trace.completed},
    {"max_work",report.max_work},{"max_classes",report.max_classes},{"tile_classes",report.tile_classes},{"reserved_bytes",report.reserved_bytes},{"total_ns",report.total_ns}
  };
  return response_numbers(output,fields,sizeof(fields)/sizeof(*fields),false)&&
    part_bank_response_file_budget(output,report.controller,"controller")&&
    part_bank_response_file_budget(output,report.query,"query")&&
    part_bank_response_file_budget(output,report.output,"output")&&fputc('\n',output)!=EOF;
}
const char* scaffold_optimize_stop_name(rs_scaffold_optimize_stop stop) noexcept {
  switch(stop){
    case rs_scaffold_optimize_stop::none:return "none";
    case rs_scaffold_optimize_stop::root_bound:return "root_bound";
    case rs_scaffold_optimize_stop::exhausted:return "exhausted";
    case rs_scaffold_optimize_stop::witness_limit:return "witness_limit";
    case rs_scaffold_optimize_stop::resource_limit:return "resource_limit";
    case rs_scaffold_optimize_stop::cancelled:return "cancelled";
    case rs_scaffold_optimize_stop::invalid:return "invalid";
  }
  return "invalid";
}
bool scaffold_optimize_response(FILE* output,const char* name,const resident_rs_scaffold_optimize_report& report,
    const rs_scaffold_trace& trace) noexcept {
  if(!scaffold_trace_response(output,name,trace))return false;
  const auto& search=report.optimization;const auto& initial=search.initial;
  const bool prefix=search.mode==rs_scaffold_search_mode::prefix_bnb;
  if(prefix){
    for(size_t i=0;i<trace.prefixes.size();++i){
      const auto& row=trace.prefixes[i];
      if(fprintf(output,"rs_scaffold_prefix %s scope=whole_port_prefix_full_classes",name)<0)return false;
      const response_number fields[]{
        {"index",i},{"parent",row.parent},{"depth",row.depth},{"part",row.part},
        {"partition",row.partition},{"left",row.left},{"right",row.right},
        {"lower_bound",row.lower_bound},{"upper_bound",row.upper_bound},
        {"lower_bound_available",row.lower_bound_available},{"completed",row.completed},{"pruned",row.pruned},{"leaf",row.leaf},
        {"ordinal",row.ordinal},{"ordinal_available",row.ordinal_available},
        {"derivations",row.derivations},{"derivations_available",row.derivations_available},
        {"covered_derivations",row.covered_derivations},{"covered_count_available",row.covered_count_available},
        {"work",row.work},{"tiles",row.tiles},{"classes_completed",row.classes_completed},{"node_class_cells",row.node_class_cells}
      };
      if(!response_numbers(output,fields,sizeof(fields)/sizeof(*fields)))return false;
    }
    if(fprintf(output,"rs_scaffold_optimize_bnb %s status=%s outcome=%s stop=%s scope=fixed_scaffold_closed_part_grammars carve=resolved_current_maximal_left_to_right mode=prefix_bnb bound_scope=whole_port_prefix_full_classes reuse=fixed_option_root_profiles traversal=lexicographic_coherent_tuples pruning=whole_port_prefix carrier_normalization=%s output_normalization=%s handle=%u:%llu",name,
        search.completed?"complete":"incomplete",search.completed?"complete":"retained_incomplete",scaffold_optimize_stop_name(search.stop),
        normalization_name(report.normalization),normalization_name(report.output_normalization),report.result.slot,
        static_cast<unsigned long long>(report.result.generation))<0)return false;
  }else if(fprintf(output,"rs_scaffold_optimize %s status=%s outcome=%s stop=%s scope=fixed_scaffold_closed_part_grammars carve=resolved_current_maximal_left_to_right traversal=lexicographic_coherent_tuples pruning=root_bound_only carrier_normalization=%s output_normalization=%s handle=%u:%llu",name,
      search.completed?"complete":"incomplete",search.completed?"complete":"retained_incomplete",scaffold_optimize_stop_name(search.stop),
      normalization_name(report.normalization),normalization_name(report.output_normalization),report.result.slot,
      static_cast<unsigned long long>(report.result.generation))<0)return false;
  const bool interval=search.lower_bound_available&&search.witness_verified;
  const response_number fields[]{
    {"before_version",report.before.version},{"after_version",report.after.version},{"bank_donors",report.before.donor_count},
    {"min_leaves",report.min_leaves},{"max_leaves",report.max_leaves},{"max_extra_witnesses",report.max_extra_witnesses},
    {"parts",report.parts},{"no_ports",report.no_ports},{"carve_completed",report.carve_completed},
    {"carve_visited_forms",report.carve_visited_forms},{"carve_copy_bytes",report.carve_copy_bytes},{"report_copy_bytes",report.report_copy_bytes},
    {"source_count",initial.source_count},{"sources_checked",initial.sources_checked},{"pinned_sources",initial.pinned_sources},
    {"parts_completed",initial.parts_completed},{"classes",initial.classes},{"sites",initial.sites},{"logical_leaves",initial.logical_leaves},
    {"partitions",initial.partitions},{"slot_options",initial.slot_options},{"derivations",initial.derivations},{"count_available",initial.count_available},
    {"compiled_nodes",initial.compiled_nodes},{"compiled_partitions",initial.compiled_partitions},
    {"compiled_slots",initial.compiled_slots},{"compiled_alternatives",initial.compiled_alternatives},
    {"lower_bound",search.lower_bound},{"upper_bound",search.upper_bound},{"lower_bound_available",search.lower_bound_available},
    {"interval_available",interval},{"gap",interval?search.upper_bound-search.lower_bound:0},
    {"total",search.upper_bound},{"ua",search.verification.ua_score},{"returned_verified",search.verification.completed},
    {"initial_relaxed_lower_bound",initial.lower_bound},{"initial_relaxed_lower_bound_available",initial.lower_bound_available},
    {"initial_upper_bound",initial.upper_bound},{"initial_fixed_total",initial.fixed_total},
    {"initial_identity_total",initial.seed_verification.score},{"initial_identity_ua",initial.seed_verification.ua_score},
    {"initial_identity_verified",initial.seed_verification.completed},{"initial_completed",initial.completed},
    {"domain_complete",initial.domain_complete},{"returned_identity",search.returned_identity},{"witness_verified",search.witness_verified},
    {"completed",search.completed},{"optimal",search.optimal},{"improved",search.improved},{"improvements",search.improvements},
    {"visited_derivations",search.visited_derivations},{"visited_count_available",search.visited_count_available},
    {"selected_derivation",search.selected_derivation},{"selected_derivation_available",search.selected_derivation_available},
    {"root_pruned_derivations",search.root_pruned_derivations},{"root_pruned_count_available",search.root_pruned_count_available},
    {"fixed_attempts",search.fixed_attempts},{"fixed_completed",search.fixed_completed},
    {"provisional_gains",search.provisional_gains},{"witness_attempts",search.witness_attempts},
    {"emission_attempts",search.emission_attempts},{"emissions_completed",search.emissions_completed},
    {"whole_score_attempts",search.whole_score_attempts},{"whole_scores_completed",search.whole_scores_completed},
    {"seed_emission_attempts",search.seed_emission_attempts},{"seed_emissions_completed",search.seed_emissions_completed},
    {"seed_score_attempts",search.seed_score_attempts},{"seed_scores_completed",search.seed_scores_completed},
    {"retained",report.retained},{"published",report.published},{"cancelled",report.cancelled},{"stop_error_code",uint64_t(report.stop_error.code)},
    {"work",report.work},{"carve_work",report.carve_work},{"control_work",report.control_work},{"kernel_work",report.kernel_work},
    {"initial_work",initial.work},{"initial_binding_work",initial.binding_work},{"initial_compile_work",initial.compile_work},
    {"initial_seed_work",initial.seed_work},{"initial_envelope_work",initial.envelope_work},{"initial_fixed_work",initial.fixed_work},
    {"initial_selected_work",initial.selected_work},{"initial_control_work",initial.control_work},
    {"initial_verification_work_subset",initial.verification_work},
    {"setup_work",search.setup_work},{"kernel_control_work",search.control_work},{"fixed_work",search.fixed_work},
    {"witness_work",search.witness_work},{"verification_work_subset",search.verification_work},
    {"initial_envelope_tiles",initial.envelope_tiles},{"initial_envelope_classes_completed",initial.envelope_classes_completed},
    {"initial_envelope_node_class_cells",initial.envelope_node_class_cells},{"initial_fixed_tiles",initial.fixed_tiles},
    {"initial_fixed_classes_completed",initial.fixed_classes_completed},{"initial_fixed_node_class_cells",initial.fixed_node_class_cells},
    {"fixed_tiles",search.fixed_tiles},{"fixed_classes_completed",search.fixed_classes_completed},{"fixed_node_class_cells",search.fixed_node_class_cells},
    {"max_tile_classes",initial.max_tile_classes},{"source_copy_bytes",search.source_copy_bytes},
    {"materialized_nodes",search.materialized_nodes},{"materialized_clade_members",search.materialized_clade_members},
    {"topology_copy_bytes",search.topology_copy_bytes},{"trace_copy_bytes",search.trace_copy_bytes},
    {"trace_capacity_bytes",search.trace_capacity_bytes},{"trace_charge_bytes",search.trace_charge_bytes},{"trace_completed",trace.completed},
    {"max_work",report.max_work},{"max_classes",report.max_classes},{"tile_classes",report.tile_classes},
    {"reserved_bytes",report.reserved_bytes},{"total_ns",report.total_ns}
  };
  if(!response_numbers(output,fields,sizeof(fields)/sizeof(*fields),false))return false;
  if(prefix){
    const response_number prefix_fields[]{
      {"prefix_requested",search.prefix_requested},{"profile_ready",search.profile_ready},
      {"profile_options",search.profile_options},{"profile_rows",search.profile_rows},
      {"profile_payload_bytes",search.profile_payload_bytes},{"profile_capacity_bytes",search.profile_capacity_bytes},
      {"profile_charge_bytes",search.profile_charge_bytes},{"profile_work",search.profile_work},{"profile_tiles",search.profile_tiles},
      {"profile_classes_completed",search.profile_classes_completed},{"profile_node_class_cells",search.profile_node_class_cells},
      {"profile_messages_written",search.profile_messages_written},{"profile_reads",search.profile_reads},{"profile_copy_bytes_subset",search.profile_copy_bytes},
      {"bound_work",search.bound_work},{"bounds_attempted",search.bounds_attempted},{"bounds_completed",search.bounds_completed},
      {"bound_tiles",search.bound_tiles},{"bound_classes_completed",search.bound_classes_completed},{"bound_node_class_cells",search.bound_node_class_cells},
      {"pruned_prefixes",search.pruned_prefixes},{"prefix_pruned_derivations",search.prefix_pruned_derivations},
      {"prefix_pruned_count_available",search.prefix_pruned_count_available},{"max_prefix_depth",search.max_prefix_depth},
      {"prefix_trace_rows",search.prefix_trace_rows},{"prefix_trace_copy_bytes_subset",search.prefix_trace_copy_bytes}
    };
    if(!response_numbers(output,prefix_fields,sizeof(prefix_fields)/sizeof(*prefix_fields),false))return false;
  }
  return
    part_bank_response_file_budget(output,report.controller,"controller")&&
    part_bank_response_file_budget(output,report.query,"query")&&
    part_bank_response_file_budget(output,report.output,"output")&&fputc('\n',output)!=EOF;
}
const char* sampled_search_stop_name(rs_sampled_search_stop stop) noexcept {
  switch(stop){
    case rs_sampled_search_stop::none:return "none";
    case rs_sampled_search_stop::round_limit:return "round_limit";
    case rs_sampled_search_stop::resource_limit:return "resource_limit";
    case rs_sampled_search_stop::cancelled:return "cancelled";
    case rs_sampled_search_stop::no_eligible:return "no_eligible";
    case rs_sampled_search_stop::invalid:return "invalid";
  }
  return "invalid";
}
bool sampled_search_cursor_response(FILE* output,const rs_sampled_search_cursor& cursor,const char* prefix) noexcept {
  const char* labels[]{"available","next_rng_state","lineage_rounds","lineage_calls","lineage_work","draws",
    "min_leaves","max_leaves","max_work","max_classes","tile_classes","bnb","cache_right","bound_early_cut",
    "last_outcome","last_stop","declared_history"};
  const uint64_t values[]{cursor.available,cursor.next_rng_state,cursor.lineage_rounds,cursor.lineage_calls,cursor.lineage_work,
    cursor.draws,cursor.min_leaves,cursor.max_leaves,cursor.max_work,cursor.max_classes,cursor.tile_classes,cursor.bnb,
    cursor.cache_right,cursor.bound_early_cut,uint64_t(cursor.last_outcome),uint64_t(cursor.last_stop),cursor.declared_history};
  for(size_t i=0;i<sizeof(values)/sizeof(*values);++i)
    if(fprintf(output," %s%s=%llu",prefix,labels[i],static_cast<unsigned long long>(values[i]))<0)return false;
  return true;
}
bool sampled_search_response(FILE* output,const char* name,const resident_rs_sampled_search_report& report) noexcept {
  for(uint64_t index=0;index<report.rounds_attempted;++index){
    const auto& step=report.steps[index];const auto& locus=step.selection;
    if(fprintf(output,"rs_sampled_search_step %s index=%llu status=%s scope=private_current_locus published=0 round_seed_authority=%s",name,
        static_cast<unsigned long long>(index),step.no_eligible?"no_eligible":step.completed?"complete":"incomplete",
        round_seed_authority_name(step.round_seed_authority))<0)return false;
    const response_number fields[]{
      {"initial_rng_state",step.initial_rng_state},{"final_rng_state",step.final_rng_state},{"rng_draws",step.rng_draws},
      {"locus_initial_rng_state",locus.initial_rng_state},{"locus_final_rng_state",locus.final_rng_state},{"locus_rng_draws",locus.rng_draws},
      {"eligible_loci",locus.eligible_loci},{"selected_locus_ordinal",locus.selected_ordinal},{"selected_locus_form",locus.selected_cut},
      {"part_leaves",locus.part_leaves},{"left_leaves",locus.child_leaves[0]},{"right_leaves",locus.child_leaves[1]},
      {"classes",locus.classes},{"sites",locus.sites},{"logical_leaves",locus.logical_leaves},
      {"locus_completed",locus.completed},{"locus_selected",locus.selected},{"locus_scan_work",locus.scan_work},
      {"locus_draw_work",locus.draw_work},{"locus_select_work",locus.select_work},
      {"before_total",step.before_score},{"before_ua",step.before_ua_score},{"total",step.score},{"ua",step.ua_score},
      {"round_seed_total",step.round_seed_total},{"round_seed_ua",step.round_seed_ua},
      {"round_seed_verified",step.round_seed_verified},{"round_seed_fresh_verified",step.round_seed_fresh_verified},
      {"round_seed_work",step.round_seed_work},{"round_seed_validation_work",step.round_seed_validation_work},
      {"bank_version",step.bank_version},{"donor_count",step.donor_count},{"derivations",step.derivations},
      {"selected_partition",step.selected_partition},{"selected_derivation",step.selected_derivation},
      {"candidates_scored",step.candidates_scored},{"covered_derivations",step.covered_derivations},
      {"proposals_completed",step.proposals_completed},{"proposals_retained",step.proposals_retained},{"duplicates",step.duplicates},
      {"adopted",step.adopted},{"context_rebuilt",step.context_rebuilt},{"completed",step.completed},
      {"no_eligible_proposals",step.no_eligible_proposals},{"cancelled",step.cancelled},
      {"work",step.work},{"selection_work",step.selection_work},{"binding_work",step.binding_work},
      {"preparation_work",step.preparation_work},{"round_work",step.round_work},{"control_work",step.control_work}
    };
    if(!response_numbers(output,fields,sizeof(fields)/sizeof(*fields),false))return false;
    for(uint64_t i=0;i<step.proposals_completed;++i)if(!part_round_response_proposal(output,step.proposals[i],i))return false;
    if(!part_bank_response_file_budget(output,step.preparation_controller,"preparation_controller")||
        !part_bank_response_file_budget(output,step.preparation_query,"preparation_query")||
        !part_bank_response_file_budget(output,step.controller,"local_controller")||
        !part_bank_response_file_budget(output,step.query,"local_query")||
        !part_bank_response_file_budget(output,step.output,"local_output")||
        fprintf(output," budget_scope=private_attempt_before_bank_retirement\n")<0)return false;
  }
  const bool no_eligible=report.outcome==rs_sampled_search_outcome::no_eligible;
  if(fprintf(output,"rs_sampled_search %s status=%s outcome=%s stop=%s scope=bounded_current_locus_search handle=%u:%llu",name,
      no_eligible?"complete":"incomplete",no_eligible?"no_eligible":"retained_incomplete",sampled_search_stop_name(report.stop),
      report.result.slot,static_cast<unsigned long long>(report.result.generation))<0)return false;
  const response_number fields[]{
    {"seed",report.seed},{"max_rounds",report.max_rounds},{"draws_requested",report.draws_requested},
    {"min_leaves",report.min_leaves},{"max_leaves",report.max_leaves},
    {"rounds_attempted",report.rounds_attempted},{"rounds_completed",report.rounds_completed},{"improvements",report.improvements},
    {"local_banks_retired",report.local_banks_retired},{"trace_row_copy_bytes",report.trace_row_copy_bytes},{"report_bytes",sizeof(report)},
    {"seed_reuses",report.seed_reuses},{"seed_witness_copy_bytes",report.seed_witness_copy_bytes},
    {"continued",report.continued},{"cursor_copy_bytes",report.cursor_copy_bytes},
    {"initial_rng_state",report.initial_rng_state},{"committed_rng_state",report.committed_rng_state},{"attempted_rng_state",report.attempted_rng_state},
    {"rng_draws_completed",report.rng_draws_completed},{"rng_draws_attempted",report.rng_draws_attempted},
    {"seed_total",report.seed_verification.score},{"seed_ua",report.seed_verification.ua_score},{"seed_verified",report.seed_verification.completed},
    {"total",report.checkpoint_verification.score},{"ua",report.checkpoint_verification.ua_score},{"checkpoint_verified",report.checkpoint_verification.completed},
    {"classes",report.checkpoint_verification.classes},{"sites",report.checkpoint_verification.sites},{"logical_leaves",report.checkpoint_verification.logical_leaves},
    {"retained",report.retained},{"published",report.published},{"checkpoint_is_initial",report.checkpoint_is_initial},{"cancelled",report.cancelled},
    {"stop_error_code",uint64_t(report.stop_error.code)},
    {"work",report.work},{"seed_work",report.seed_work},{"selection_work",report.selection_work},{"binding_work",report.binding_work},
    {"preparation_work",report.preparation_work},{"round_work",report.round_work},{"control_work",report.control_work},
    {"max_work",report.max_work},{"max_classes",report.max_classes},{"tile_classes",report.tile_classes},
    {"reserved_bytes",report.reserved_bytes},{"total_ns",report.total_ns}
  };
  return response_numbers(output,fields,sizeof(fields)/sizeof(*fields),false)&&
    sampled_search_cursor_response(output,report.before_cursor,"before_cursor_")&&
    sampled_search_cursor_response(output,report.after_cursor,"after_cursor_")&&
    part_bank_response_file_budget(output,report.output,"output")&&fputc('\n',output)!=EOF;
}
bool sampled_round_response(FILE* output,const workspace& owner,const resident_rs_sampled_round_report& report) noexcept {
  const auto& locus=report.selection;
  const response_number fields[]{
    {"sampled_seed",report.seed},{"sampled_initial_rng_state",report.initial_rng_state},
    {"sampled_final_rng_state",report.final_rng_state},{"sampled_rng_draws",report.rng_draws},
    {"locus_min_leaves",locus.min_leaves},{"locus_max_leaves",locus.max_leaves},{"eligible_loci",locus.eligible_loci},
    {"selected_locus_ordinal",locus.selected_ordinal},{"selected_locus_form",locus.selected_cut},
    {"selected_locus_leaves",locus.part_leaves},{"selected_left_leaves",locus.child_leaves[0]},
    {"selected_right_leaves",locus.child_leaves[1]},{"locus_initial_rng_state",locus.initial_rng_state},
    {"locus_final_rng_state",locus.final_rng_state},{"locus_rng_draws",locus.rng_draws},
    {"locus_classes",locus.classes},{"locus_sites",locus.sites},{"locus_logical_leaves",locus.logical_leaves},
    {"locus_prepared",locus.prepared},{"locus_completed",locus.completed},{"locus_selected",locus.selected},
    {"no_eligible_loci",report.no_eligible},{"sampled_completed",report.completed},{"sampled_published",report.published},
    {"sampled_work",report.work},{"locus_work",report.selection_work},{"locus_scan_work",locus.scan_work},
    {"locus_draw_work",locus.draw_work},{"locus_select_work",locus.select_work},{"member_binding_work",report.binding_work},
    {"private_preparation_work",report.preparation_work},{"sampled_round_work",report.round_work},
    {"sampled_control_work",report.control_work},{"sampled_max_work",report.max_work},
    {"sampled_reserved_bytes",report.reserved_bytes},{"sampled_total_ns",report.total_ns}
  };
  if(!response_numbers(output,fields,sizeof(fields)/sizeof(*fields),false))return false;
  return report.published?part_bank_response_round(output,owner,report.round):fputc('\n',output)!=EOF;
}
bool part_bank_response_query(FILE* output,const workspace& owner,const resident_rs_part_bank_query_report& report) noexcept {
  const auto& joint=report.optimization;const auto& display=joint.final_display;const auto& family=report.family.family;
  const response_number fields[]{
    {"total",joint.score},{"ua",joint.ua_score},{"verified_total",display.verification.score},{"verified_ua",display.verification.ua_score},
    {"seed_verified",joint.identity_verifications==1},{"left_choice",joint.choices[0]},{"right_choice",joint.choices[1]},
    {"selected_derivation",joint.selected_derivation},{"bnb",joint.bnb},{"candidates_scored",joint.candidates_scored},
    {"selected_partition",joint.selected_partition},{"selected_partition_derivation",joint.selected_partition_derivation},
    {"partition_branches",joint.partition_branches},
    {"left_branches",joint.left_branches},{"right_branches",joint.right_branches},{"bounds",joint.bounds},
    {"pruned_prefixes",joint.pruned_prefixes},{"covered_derivations",joint.covered_derivations},
    {"cache_requested",joint.cache_requested},{"cache_prepared",joint.cache_prepared},{"right_cache_rows",joint.right_cache_rows},
    {"right_cache_payload_bytes",joint.right_cache_payload_bytes},{"right_cache_charge_bytes",joint.right_cache_charge_bytes},
    {"right_cache_work",joint.right_cache_work},{"right_cache_tiles",joint.right_cache_tiles},
    {"right_cache_node_class_cells",joint.right_cache_node_class_cells},{"right_topologies_prepared",joint.right_topologies_prepared},
    {"right_cache_options_completed",joint.right_cache_options_completed},{"right_cache_response_updates",joint.right_cache_response_updates},
    {"right_cache_partitions_prepared",joint.right_cache_partitions_prepared},
    {"right_cache_lookups",joint.right_cache_lookups},{"bound_early_cut_requested",joint.bound_early_cut_requested},
    {"bound_class_cells",joint.bound_class_cells},{"bound_tiles",joint.bound_tiles},{"bound_checks",joint.bound_checks},
    {"bound_early_cuts",joint.bound_early_cuts},{"bound_skipped_classes",joint.bound_skipped_classes},
    {"bound_skipped_tiles",joint.bound_skipped_tiles},{"bound_tail_lower_bound",joint.bound_tail_lower_bound},
    {"identity_verifications",joint.identity_verifications},{"incumbents_verified",joint.incumbents_verified},
    {"provisional_gains",joint.provisional_gains},{"temporary_restorations",joint.temporary_restorations},
    {"output_baseline_bytes",joint.output_baseline_bytes},{"selected_identity",joint.selected_identity},{"improved",joint.improved},
    {"prepared",joint.prepared},{"optimal",joint.optimal},{"materialized",display.materialized},{"verified",joint.verified},{"completed",joint.completed},
    {"family_prepared",family.prepared},{"context_identity_total",family.context.identity_total},
    {"context_baseline_total",family.context.baseline_total},{"context_baseline_ua",family.context.baseline_ua},
    {"context_classes_completed",family.context.classes_completed},{"work",report.work},{"optimization_work",joint.work},
    {"identity_work",joint.identity_work},{"score_work",joint.score_work},{"bound_work",joint.bound_work},
    {"incumbent_work",joint.incumbent_work},{"incumbent_score_work",joint.incumbent_score_work},
    {"incumbent_node_class_cells",joint.incumbent_node_class_cells},{"incumbent_materialized_nodes",joint.incumbent_materialized_nodes},
    {"incumbent_topology_copy_bytes",joint.incumbent_topology_copy_bytes},{"final_work",display.work},
    {"tiles",joint.tiles},{"max_tile_classes",joint.max_tile_classes},{"node_class_cells",joint.node_class_cells},
    {"verification_nodes",display.verification.nodes},{"verification_classes",display.verification.classes},
    {"verification_work",display.verification.work},{"verification_completed",display.verification.completed},
    {"materialized_nodes",display.materialized_nodes},{"materialized_clade_members",display.materialized_clade_members},
    {"topology_copy_bytes",display.topology_copy_bytes},{"max_work",report.max_work},{"max_classes",report.max_classes},
    {"tile_classes",report.tile_classes},{"output_limit_bytes",report.output.limit_bytes},
    {"output_current_bytes",report.output.current_bytes},{"output_peak_bytes",report.output.peak_bytes},
    {"output_allocations",report.output.allocations},{"output_tracked_copy_bytes",report.output.tracked_copy_bytes},
    {"query_limit_bytes",report.query.limit_bytes},{"query_current_bytes",report.query.current_bytes},
    {"query_peak_bytes",report.query.peak_bytes},{"query_scratch_peak_bytes",report.query.scratch_peak_bytes},
    {"query_allocations",report.query.allocations},{"query_tracked_copy_bytes",report.query.tracked_copy_bytes},
    {"published",report.published},{"total_ns",report.total_ns}
  };
  return part_bank_response_status(output,owner,report.family,false,report.reserved_bytes)&&response_numbers(output,fields,sizeof(fields)/sizeof(*fields));
}
bool part_bank_response_pair(FILE* output,const workspace& owner,const resident_rs_part_bank_pair_report& report,bool bnb=false,bool cached=false) noexcept {
  const auto& pair=report.optimization;const auto& bank=report.family;const auto& second=report.second_preparation;
  const response_number fields[]{
    {"bank_generation",bank.handle.generation},{"bank_version",bank.version},{"donor_count",bank.donor_count},
    {"a_cut",bank.anchor_cut},{"b_cut",report.second_cut},{"a_derivations",bank.family.derivations},
    {"b_derivations",second.derivations},{"a_partition_count",bank.family.partition_count},{"b_partition_count",second.partition_count},
    {"derivations",pair.derivations},{"classes",pair.classes},{"sites",pair.sites},{"logical_leaves",pair.logical_leaves},
    {"b_left_leaves",second.slot_leaves[0]},{"b_right_leaves",second.slot_leaves[1]},
    {"b_left_options",second.slot_options[0]},{"b_right_options",second.slot_options[1]},
    {"a_selected_partition",pair.selected[0].partition},{"b_selected_partition",pair.selected[1].partition},
    {"a_selected_derivation",pair.selected[0].derivation},{"b_selected_derivation",pair.selected[1].derivation},
    {"a_left_choice",pair.selected[0].left},{"a_right_choice",pair.selected[0].right},
    {"b_left_choice",pair.selected[1].left},{"b_right_choice",pair.selected[1].right},
    {"a_selected_left_leaves",pair.selected_row[0].slot_leaves[0]},{"a_selected_right_leaves",pair.selected_row[0].slot_leaves[1]},
    {"a_selected_left_options",pair.selected_row[0].slot_options[0]},{"a_selected_right_options",pair.selected_row[0].slot_options[1]},
    {"b_selected_left_leaves",pair.selected_row[1].slot_leaves[0]},{"b_selected_right_leaves",pair.selected_row[1].slot_leaves[1]},
    {"b_selected_left_options",pair.selected_row[1].slot_options[0]},{"b_selected_right_options",pair.selected_row[1].slot_options[1]},
    {"selected_derivation",pair.selected_derivation},{"total",pair.score},{"ua",pair.ua_score},
    {"verified_total",pair.verification.score},{"verified_ua",pair.verification.ua_score},{"baseline_total",pair.baseline_total},
    {"identity_total",pair.identity_verification.score},{"identity_ua",pair.identity_verification.ua_score},
    {"identity_verifications",pair.identity_verifications},{"candidates_scored",pair.candidates_scored},
    {"incumbents_verified",pair.incumbents_verified},{"temporary_restorations",pair.temporary_restorations},
    {"output_baseline_bytes",pair.output_baseline_bytes},{"selected_identity",pair.selected_identity},{"improved",pair.improved},
    {"seed_verified",pair.identity_verification.completed},{"prepared",pair.prepared},{"completed",pair.completed},
    {"optimal",pair.optimal},{"verified",pair.verified},{"verification_completed",pair.verification.completed},
    {"verification_nodes",pair.verification.nodes},{"verification_classes",pair.verification.classes},{"verification_work",pair.verification.work},
    {"identity_nodes",pair.identity_verification.nodes},{"identity_classes",pair.identity_verification.classes},
    {"materialized_nodes",pair.materialized_nodes},{"materialized_clade_members",pair.materialized_clade_members},
    {"topology_copy_bytes",pair.topology_copy_bytes},{"work",report.work},{"selector_work",report.selector_work},
    {"preparation_work",report.preparation_work},{"optimization_work",pair.work},{"identity_work",pair.identity_work},
    {"candidate_work",pair.candidate_work},{"final_work",pair.final_work},{"max_work",report.max_work},
    {"max_classes",report.max_classes},{"tile_classes",report.tile_classes},{"reserved_bytes",report.reserved_bytes},
    {"published",report.published},{"cancelled",report.cancelled},{"total_ns",report.total_ns}
  };
  if(!(fprintf(output," topology_mode=%s",bank.mode==rs_part_bank_mode::partitioned?"partitioned":"strict")>=0&&
    response_numbers(output,fields,sizeof(fields)/sizeof(*fields),false)&&part_bank_response_rows(output,owner,bank)&&
    part_bank_response_file_budget(output,report.controller,"controller")&&part_bank_response_file_budget(output,report.output,"output")&&
    part_bank_response_file_budget(output,report.query,"query")))return false;
  if(bnb){
    const auto& c=report.conditioned;
    const response_number conditioned_fields[]{
      {"conditioned_prefixes_started",c.prefixes_started},{"conditioned_prefixes_completed",c.prefixes_completed},
      {"conditioned_a_materializations",c.a_materializations},{"conditioned_b_rebuilds",c.b_rebuilds},
      {"conditioned_working_restorations",c.working_restorations},{"conditioned_a_work",c.a_work},
      {"conditioned_a_verification_work",c.a_verification_work},{"conditioned_b_selector_work",c.b_selector_work},
      {"conditioned_b_context_work",c.b_context_work},{"conditioned_b_context_binding_work",c.b_context_binding_work},
      {"conditioned_b_context_inside_reuses",c.b_context_inside_reuses},{"conditioned_b_context_reused_forms",c.b_context_reused_forms},
      {"conditioned_b_context_evaluated_forms",c.b_context_evaluated_forms},{"conditioned_b_context_reused_classes",c.b_context_reused_classes},
      {"conditioned_b_preparation_work",c.b_preparation_work},{"conditioned_b_preparation_seed_work",c.b_preparation_seed_work},
      {"conditioned_b_search_work",c.b_search_work},{"conditioned_b_search_identity_work",c.b_search_identity_work},
      {"conditioned_correspondence_work",c.correspondence_work},{"conditioned_b_preparation_seed_verifications",c.b_preparation_seed_verifications},
      {"conditioned_b_search_identity_verifications",c.b_search_identity_verifications},{"conditioned_b_incumbents_verified",c.b_incumbents_verified},
      {"conditioned_b_final_verifications",c.b_final_verifications},{"conditioned_bounds",c.bounds},
      {"conditioned_pruned_prefixes",c.pruned_prefixes},{"conditioned_covered_derivations",c.covered_derivations},
      {"conditioned_left_branches",c.left_branches},{"conditioned_right_branches",c.right_branches}
    };
    if(!response_numbers(output,conditioned_fields,sizeof(conditioned_fields)/sizeof(*conditioned_fields),false)||
       !part_bank_response_file_budget(output,report.working,"working"))return false;
    if(!cached){
      const response_number selection_fields[]{
        {"conditioned_b_selections_completed",c.b_selections_completed},{"conditioned_b_selections_verified",c.b_selections_verified}
      };
      if(!response_numbers(output,selection_fields,sizeof(selection_fields)/sizeof(*selection_fields),false))return false;
    }
    if(cached){
      const response_number cache_fields[]{
        {"conditioned_left_cache_dag_source_nodes",c.left_cache_dag_source_nodes},{"conditioned_left_cache_dag_unique_nodes",c.left_cache_dag_unique_nodes},
        {"conditioned_left_cache_dag_unique_edges",c.left_cache_dag_unique_edges},{"conditioned_left_cache_dag_intern_probes",c.left_cache_dag_intern_probes},
        {"conditioned_left_cache_dag_compile_work",c.left_cache_dag_compile_work},{"conditioned_left_cache_dag_batches_prepared",c.left_cache_dag_batches_prepared},
        {"conditioned_left_cache_entries",c.left_cache_entries},{"conditioned_left_cache_rows",c.left_cache_rows},
        {"conditioned_left_cache_payload_bytes",c.left_cache_payload_bytes},{"conditioned_left_cache_charge_bytes",c.left_cache_charge_bytes},
        {"conditioned_left_cache_work",c.left_cache_work},{"conditioned_left_cache_binding_work",c.left_cache_binding_work},
        {"conditioned_left_cache_tiles",c.left_cache_tiles},{"conditioned_left_cache_node_class_cells",c.left_cache_node_class_cells},
        {"conditioned_left_cache_topologies_prepared",c.left_cache_topologies_prepared},{"conditioned_left_cache_entries_prepared",c.left_cache_entries_prepared},
        {"conditioned_left_cache_hits",c.left_cache_hits},{"conditioned_left_cache_lookups",c.left_cache_lookups},
        {"conditioned_right_cache_rows",c.right_cache_rows},{"conditioned_right_cache_payload_bytes",c.right_cache_payload_bytes},
        {"conditioned_right_cache_charge_bytes",c.right_cache_charge_bytes},{"conditioned_right_cache_work",c.right_cache_work},
        {"conditioned_right_cache_tiles",c.right_cache_tiles},{"conditioned_right_cache_node_class_cells",c.right_cache_node_class_cells},
        {"conditioned_right_topologies_prepared",c.right_topologies_prepared},{"conditioned_right_cache_options_completed",c.right_cache_options_completed},
        {"conditioned_right_cache_response_updates",c.right_cache_response_updates},{"conditioned_right_cache_lookups",c.right_cache_lookups},
        {"conditioned_right_cache_partitions_prepared",c.right_cache_partitions_prepared},{"conditioned_right_cache_solvers_prepared",c.right_cache_solvers_prepared},
        {"conditioned_b_selections_completed",c.b_selections_completed},{"conditioned_b_selections_verified",c.b_selections_verified}
      };
      if(!response_numbers(output,cache_fields,sizeof(cache_fields)/sizeof(*cache_fields),false))return false;
    }
    if(c.bound_early_cut_requested){
      const response_number early_fields[]{
        {"conditioned_bound_early_cut_requested",c.bound_early_cut_requested},{"conditioned_bound_class_cells",c.bound_class_cells},
        {"conditioned_bound_tiles",c.bound_tiles},{"conditioned_bound_checks",c.bound_checks},
        {"conditioned_bound_early_cuts",c.bound_early_cuts},{"conditioned_bound_skipped_classes",c.bound_skipped_classes},
        {"conditioned_bound_skipped_tiles",c.bound_skipped_tiles},{"conditioned_bound_tail_lower_bound",c.bound_tail_lower_bound}
      };
      if(!response_numbers(output,early_fields,sizeof(early_fields)/sizeof(*early_fields),false))return false;
    }
  }
  return fputc('\n',output)!=EOF;
}
bool part_bank_response_triple(FILE* output,const workspace& owner,const resident_rs_part_bank_triple_report& report,bool newline=true) noexcept {
  const auto& triple=report.optimization;const auto& bank=report.family;
  const auto& second=report.second_preparation;const auto& third=report.third_preparation;
  const response_number fields[]{
    {"bank_generation",bank.handle.generation},{"bank_version",bank.version},{"donor_count",bank.donor_count},
    {"a_cut",bank.anchor_cut},{"b_cut",report.second_cut},{"a_derivations",bank.family.derivations},
    {"b_derivations",second.derivations},{"a_partition_count",bank.family.partition_count},{"b_partition_count",second.partition_count},
    {"derivations",triple.derivations},{"classes",triple.classes},{"sites",triple.sites},{"logical_leaves",triple.logical_leaves},
    {"b_left_leaves",second.slot_leaves[0]},{"b_right_leaves",second.slot_leaves[1]},
    {"b_left_options",second.slot_options[0]},{"b_right_options",second.slot_options[1]},
    {"a_selected_partition",triple.selected[0].partition},{"b_selected_partition",triple.selected[1].partition},
    {"a_selected_derivation",triple.selected[0].derivation},{"b_selected_derivation",triple.selected[1].derivation},
    {"a_left_choice",triple.selected[0].left},{"a_right_choice",triple.selected[0].right},
    {"b_left_choice",triple.selected[1].left},{"b_right_choice",triple.selected[1].right},
    {"a_selected_left_leaves",triple.selected_row[0].slot_leaves[0]},{"a_selected_right_leaves",triple.selected_row[0].slot_leaves[1]},
    {"a_selected_left_options",triple.selected_row[0].slot_options[0]},{"a_selected_right_options",triple.selected_row[0].slot_options[1]},
    {"b_selected_left_leaves",triple.selected_row[1].slot_leaves[0]},{"b_selected_right_leaves",triple.selected_row[1].slot_leaves[1]},
    {"b_selected_left_options",triple.selected_row[1].slot_options[0]},{"b_selected_right_options",triple.selected_row[1].slot_options[1]},
    {"selected_derivation",triple.selected_derivation},{"total",triple.score},{"ua",triple.ua_score},
    {"verified_total",triple.verification.score},{"verified_ua",triple.verification.ua_score},{"baseline_total",triple.baseline_total},
    {"identity_total",triple.identity_verification.score},{"identity_ua",triple.identity_verification.ua_score},
    {"identity_verifications",triple.identity_verifications},{"candidates_scored",triple.candidates_scored},
    {"incumbents_verified",triple.incumbents_verified},{"temporary_restorations",triple.temporary_restorations},
    {"output_baseline_bytes",triple.output_baseline_bytes},{"selected_identity",triple.selected_identity},{"improved",triple.improved},
    {"seed_verified",triple.identity_verification.completed},{"prepared",triple.prepared},{"completed",triple.completed},
    {"optimal",triple.optimal},{"verified",triple.verified},{"verification_completed",triple.verification.completed},
    {"verification_nodes",triple.verification.nodes},{"verification_classes",triple.verification.classes},{"verification_work",triple.verification.work},
    {"identity_nodes",triple.identity_verification.nodes},{"identity_classes",triple.identity_verification.classes},
    {"materialized_nodes",triple.materialized_nodes},{"materialized_clade_members",triple.materialized_clade_members},
    {"topology_copy_bytes",triple.topology_copy_bytes},{"work",report.work},{"selector_work",report.selector_work},
    {"preparation_work",report.preparation_work},{"optimization_work",triple.work},{"identity_work",triple.identity_work},
    {"candidate_work",triple.candidate_work},{"final_work",triple.final_work},{"max_work",report.max_work},
    {"max_classes",report.max_classes},{"tile_classes",report.tile_classes},{"reserved_bytes",report.reserved_bytes},
    {"published",report.published},{"cancelled",report.cancelled},{"total_ns",report.total_ns},
    {"c_cut",report.third_cut},{"c_derivations",third.derivations},{"c_partition_count",third.partition_count},
    {"c_left_leaves",third.slot_leaves[0]},{"c_right_leaves",third.slot_leaves[1]},
    {"c_left_options",third.slot_options[0]},{"c_right_options",third.slot_options[1]},
    {"c_selected_partition",triple.selected[2].partition},{"c_selected_derivation",triple.selected[2].derivation},
    {"c_left_choice",triple.selected[2].left},{"c_right_choice",triple.selected[2].right},
    {"c_selected_left_leaves",triple.selected_row[2].slot_leaves[0]},{"c_selected_right_leaves",triple.selected_row[2].slot_leaves[1]},
    {"c_selected_left_options",triple.selected_row[2].slot_options[0]},{"c_selected_right_options",triple.selected_row[2].slot_options[1]},
    {"b_part_leaves",second.part_leaves},{"c_part_leaves",third.part_leaves},
    {"b_preparation_work",second.work},{"c_preparation_work",third.work},
    {"b_preparation_seed_verified",second.seed_verified},{"c_preparation_seed_verified",third.seed_verified},
    {"b_preparation_seed_work",second.seed_verification.work},{"c_preparation_seed_work",third.seed_verification.work}
  };
  return fprintf(output," topology_mode=%s",bank.mode==rs_part_bank_mode::partitioned?"partitioned":"strict")>=0&&
    response_numbers(output,fields,sizeof(fields)/sizeof(*fields),false)&&part_bank_response_rows(output,owner,bank)&&
    part_bank_response_file_budget(output,report.controller,"controller")&&part_bank_response_file_budget(output,report.output,"output")&&
    part_bank_response_file_budget(output,report.query,"query")&&(!newline||fputc('\n',output)!=EOF);
}
bool part_bank_response_triple_bnb(FILE* output,const workspace& owner,const resident_rs_part_bank_triple_bnb_report& report) noexcept {
  if(!part_bank_response_triple(output,owner,report.base,false))return false;
  const auto& c=report.conditioned;
  const response_number fields[]{
    {"conditioned_prefixes_started",c.prefixes_started},{"conditioned_prefixes_completed",c.prefixes_completed},
    {"conditioned_ab_materializations",c.ab_materializations},{"conditioned_original_ab_reuses",c.original_ab_reuses},
    {"conditioned_working_restorations",c.working_restorations},{"conditioned_prefix_control_work",c.prefix_control_work},
    {"conditioned_ab_work",c.ab_work},{"conditioned_ab_verification_work",c.ab_verification_work},
    {"conditioned_c_selector_work",c.c_selector_work},{"conditioned_c_preparation_work",c.c_preparation_work},
    {"conditioned_c_preparation_seed_work",c.c_preparation_seed_work},{"conditioned_c_correspondence_work",c.c_correspondence_work},
    {"conditioned_c_search_work",c.c_search_work},{"conditioned_c_search_identity_work",c.c_search_identity_work},
    {"conditioned_c_rebuilds",c.c_rebuilds},{"conditioned_c_preparation_seed_verifications",c.c_preparation_seed_verifications},
    {"conditioned_c_search_identity_verifications",c.c_search_identity_verifications},{"conditioned_c_incumbents_verified",c.c_incumbents_verified},
    {"conditioned_c_incumbent_work",c.c_incumbent_work},{"conditioned_c_incumbent_score_work",c.c_incumbent_score_work},
    {"conditioned_c_incumbent_node_class_cells",c.c_incumbent_node_class_cells},{"conditioned_c_selections_completed",c.c_selections_completed},
    {"conditioned_c_selections_verified",c.c_selections_verified},{"conditioned_c_context_work",c.c_context_work},
    {"conditioned_c_context_binding_work",c.c_context_binding_work},{"conditioned_c_context_inside_reuses",c.c_context_inside_reuses},
    {"conditioned_c_context_reused_forms",c.c_context_reused_forms},{"conditioned_c_context_evaluated_forms",c.c_context_evaluated_forms},
    {"conditioned_c_context_reused_classes",c.c_context_reused_classes},{"conditioned_bounds",c.bounds},
    {"conditioned_pruned_prefixes",c.pruned_prefixes},{"conditioned_covered_derivations",c.covered_derivations},
    {"conditioned_left_branches",c.left_branches},{"conditioned_right_branches",c.right_branches}
  };
  return response_numbers(output,fields,sizeof(fields)/sizeof(*fields),false)&&
    part_bank_response_file_budget(output,report.working,"working")&&fputc('\n',output)!=EOF;
}
bool part_bank_response_triple_global(FILE* output,const workspace& owner,const resident_rs_part_bank_triple_global_report& report) noexcept {
  if(!part_bank_response_triple(output,owner,report.base,false))return false;
  const auto& g=report.global;
  const response_number fields[]{
    {"global_prefixes_started",g.prefixes_started},
    {"global_prefixes_completed",g.prefixes_completed},
    {"global_ab_materializations",g.ab_materializations},
    {"global_original_ab_reuses",g.original_ab_reuses},
    {"global_working_restorations",g.working_restorations},
    {"global_control_work",g.control_work},
    {"global_ab_work",g.ab_work},
    {"global_ab_verification_work",g.ab_verification_work},
    {"global_c_selector_work",g.c_selector_work},
    {"global_c_preparation_work",g.c_preparation_work},
    {"global_c_correspondence_work",g.c_correspondence_work},
    {"global_c_rebuilds",g.c_rebuilds},
    {"global_c_preparation_seed_verifications",g.c_preparation_seed_verifications},
    {"global_c_context_work",g.c_context_work},
    {"global_c_context_binding_work",g.c_context_binding_work},
    {"global_c_context_inside_reuses",g.c_context_inside_reuses},
    {"global_c_context_reused_forms",g.c_context_reused_forms},
    {"global_c_context_evaluated_forms",g.c_context_evaluated_forms},
    {"global_c_context_reused_classes",g.c_context_reused_classes},
    {"global_bound_work",g.bound_work},
    {"global_bounds",g.bounds},
    {"global_bound_tiles",g.bound_tiles},
    {"global_bound_node_class_cells",g.bound_node_class_cells},
    {"global_left_branches",g.left_branches},
    {"global_right_branches",g.right_branches},
    {"global_pruned_prefixes",g.pruned_prefixes},
    {"global_covered_derivations",g.covered_derivations},
    {"global_candidate_score_work",g.candidate_score_work},
    {"global_candidate_tiles",g.candidate_tiles},
    {"global_candidate_node_class_cells",g.candidate_node_class_cells},
    {"global_provisional_gains",g.provisional_gains},
    {"global_incumbent_work",g.incumbent_work},
    {"global_incumbent_score_work",g.incumbent_score_work},
    {"global_incumbent_node_class_cells",g.incumbent_node_class_cells},
    {"global_a_profile_fills",g.a_profile_fills},{"global_a_profile_hits",g.a_profile_hits},
    {"global_a_profile_capture_classes",g.a_profile_capture_classes},{"global_a_profile_replay_classes",g.a_profile_replay_classes},
    {"global_a_profile_work",g.a_profile_work},{"global_a_profile_peak_payload_bytes",g.a_profile_peak_payload_bytes},
    {"global_a_profile_peak_charge_bytes",g.a_profile_peak_charge_bytes},{"global_a_profile_retirements",g.a_profile_retirements},
    {"global_b_profile_fills",g.b_profile_fills},{"global_b_profile_hits",g.b_profile_hits},
    {"global_b_profile_capture_classes",g.b_profile_capture_classes},{"global_b_profile_replay_classes",g.b_profile_replay_classes},
    {"global_b_profile_work",g.b_profile_work},{"global_b_profile_peak_payload_bytes",g.b_profile_peak_payload_bytes},
    {"global_b_profile_peak_charge_bytes",g.b_profile_peak_charge_bytes},{"global_b_profile_retirements",g.b_profile_retirements}
  };
  return response_numbers(output,fields,sizeof(fields)/sizeof(*fields),false)&&
    part_bank_response_file_budget(output,report.working,"working")&&fputc('\n',output)!=EOF;
}
bool sample_response_summary(FILE* output, const char* label, const char* prefix,
    resident_sample_report const& report, bool newline = true) noexcept {
  const auto& batch = report.batch; const auto& control = report.controller;
  return fprintf(output,
    "%s %s source=%u:%llu seed=%llu start=%llu count=%llu published=%llu reserved_bytes=%llu source_prepared=%u cancelled=%u workers_requested=%u workers_used=%u submitted=%llu succeeded=%llu failed=%llu cancelled_jobs=%llu native_aggregate_reserved_bytes=%llu native_owned_live_bytes=%llu native_owned_peak_upper_bound_bytes=%llu native_scratch_peak_upper_bound_bytes=%llu native_allocations=%llu native_tracked_copy_bytes=%llu native_planned_bytes=%llu native_reserved_bytes=%llu native_metadata_bytes=%llu native_index_bytes=%llu native_virtual_bytes=%llu source_prepare_ns=%llu batch_prepare_ns=%llu batch_ns=%llu total_ns=%llu controller_limit_bytes=%llu controller_current_bytes=%llu controller_peak_bytes=%llu controller_scratch_peak_bytes=%llu controller_allocations=%llu controller_tracked_copy_bytes=%llu%s",
    label, prefix, report.source.slot, (unsigned long long)report.source.generation,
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
    (unsigned long long)control.allocations, (unsigned long long)control.tracked_copy_bytes,
    newline ? "\n" : "") >= 0;
}
bool sample_response_jobs(FILE* output, const char* label, const char* prefix,
    const object_handle* outputs, resident_sample_report const& report) noexcept {
  const auto prefix_size = strlen(prefix); // Semantic fact guarantees 1..61 bytes.
  for (size_t i = 0; i < report.count; ++i) {
    char destination[64]{}; memcpy(destination, prefix, prefix_size);
    destination[prefix_size] = '_'; destination[prefix_size + 1] = char('0' + i); destination[prefix_size + 2] = 0;
    const auto& job = report.jobs[i]; const auto& sample = job.sampling;
    const auto& validation = job.validation; const auto& budget = job.output;
    if (fprintf(output,
      "%s %s id=%llu handle=%u:%llu status=%u problem=%u problem_offset=%llu selected_nodes=%llu selected_edges=%llu selected_mutations=%llu selected_alleles=%llu clades=%llu choice_groups=%llu rng_draws=%llu source_edges_examined=%llu selection_signature=%llu workspace_bytes=%llu payload_copied_bytes=%llu plan_ns=%llu emit_ns=%llu genome_ns=%llu finalize_ns=%llu sampling_ns=%llu validation_nodes=%llu validation_edges=%llu validation_clades=%llu validation_leaves=%llu semantics_ns=%llu embedding_ns=%llu validation_ns=%llu output_limit_bytes=%llu output_current_bytes=%llu output_peak_bytes=%llu output_scratch_peak_bytes=%llu output_allocations=%llu output_tracked_copy_bytes=%llu\n",
      label, destination, (unsigned long long)job.id, outputs[i].slot, (unsigned long long)outputs[i].generation,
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
      (unsigned long long)budget.tracked_copy_bytes) < 0) return false;
  }
  return true;
}
bool sample_response_minimum(FILE* output, resident_minimum_sample_report const& report) noexcept {
  const auto& preparation = report.preparation;
  const response_number fields[]{
    {"minimum_attempted",preparation.attempted},{"minimum_prepared",preparation.prepared},
    {"minimum_cancelled",preparation.cancelled},{"minimum_source_nodes",preparation.source_nodes},
    {"minimum_source_edges",preparation.source_edges},{"minimum_mutations",preparation.minimum_mutations},
    {"minimum_dp_nodes",preparation.dp_nodes},{"minimum_dp_edges",preparation.dp_edges},
    {"minimum_dp_clades",preparation.dp_clades},{"minimum_payload_bytes",preparation.payload_bytes},
    {"minimum_validation_ns",preparation.validation_ns},{"minimum_dp_ns",preparation.dp_ns},
    {"minimum_total_ns",preparation.total_ns},{"minimum_budget_current_bytes",preparation.budget_current_bytes},
    {"minimum_budget_peak_bytes",preparation.budget_peak_bytes},{"minimum_problem",uint64_t(preparation.problem)},
    {"minimum_problem_offset",preparation.problem_offset},{"native_source_current_bytes",report.native_source_current_bytes},
    {"native_controller_current_bytes",report.native_controller_current_bytes}
  };
  return response_numbers(output, fields, sizeof(fields) / sizeof(*fields));
}
bool sample_response_maximum(FILE* output, resident_maximum_sample_report const& report) noexcept {
  const auto& p = report.preparation;
  const response_number fields[]{
    {"record_objective",uint64_t(p.objective)},{"maximum_attempted",p.attempted},{"maximum_prepared",p.prepared},
    {"maximum_cancelled",p.cancelled},{"maximum_mutations",p.optimal_mutations},
    {"maximum_mutations_including_ua",p.optimal_mutations_including_ua},{"maximum_trees",p.optimal_trees},
    {"root_policy",uint64_t(p.root_policy)},{"sampling_policy",uint64_t(p.policy)},
    {"maximum_source_nodes",p.source_nodes},{"maximum_source_edges",p.source_edges},
    {"maximum_dp_nodes",p.dp_nodes},{"maximum_dp_edges",p.dp_edges},{"maximum_dp_clades",p.dp_clades},
    {"maximum_payload_bytes",p.payload_bytes},{"maximum_count_payload_bytes",p.count_payload_bytes},
    {"maximum_count_mark_nodes",p.count_mark_nodes},{"maximum_count_mark_edges",p.count_mark_edges},
    {"maximum_count_nodes",p.count_nodes},{"maximum_count_edges",p.count_edges},{"maximum_count_clades",p.count_clades},
    {"maximum_validation_ns",p.validation_ns},{"maximum_dp_ns",p.dp_ns},{"maximum_count_ns",p.count_ns},
    {"maximum_total_ns",p.total_ns},{"maximum_budget_current_bytes",p.budget_current_bytes},
    {"maximum_budget_peak_bytes",p.budget_peak_bytes},{"maximum_problem",uint64_t(p.problem)},
    {"maximum_problem_offset",p.problem_offset},{"native_source_current_bytes",report.native_source_current_bytes},
    {"native_controller_current_bytes",report.native_controller_current_bytes}
  };
  return response_numbers(output,fields,sizeof(fields)/sizeof(*fields));
}
bool reference_rf_fields(FILE* output,object_handle reference,const rf_sampling_report& p) noexcept {
  const response_number fields[]{
    {"reference_slot",reference.slot},{"reference_generation",reference.generation},
    {"rf_separate_reference",p.separate_reference},{"rf_reference_nodes",p.reference_nodes},
    {"rf_reference_edges",p.reference_edges},{"rf_reference_trees",p.reference_trees},
    {"rf_represented_trees",p.represented_trees},{"rf_objective",uint64_t(p.objective)},
    {"rf_sampling_policy",uint64_t(p.policy)},{"rf_optimal_trees",p.optimal_trees},
    {"rf_attempted",p.attempted},{"rf_prepared",p.prepared},{"rf_cancelled",p.cancelled},
    {"rf_payload_bytes",p.payload_bytes},{"rf_count_payload_bytes",p.count_payload_bytes},
    {"rf_dp_nodes",p.dp_nodes},{"rf_dp_edges",p.dp_edges},{"rf_dp_clades",p.dp_clades},
    {"rf_count_nodes",p.count_nodes},{"rf_count_edges",p.count_edges},{"rf_count_clades",p.count_clades},
    {"rf_validation_ns",p.validation_ns},{"rf_preparation_ns",p.preparation_ns},{"rf_dp_ns",p.dp_ns},
    {"rf_count_ns",p.count_ns},{"rf_total_ns",p.total_ns},{"rf_budget_current_bytes",p.budget_current_bytes},
    {"rf_budget_peak_bytes",p.budget_peak_bytes},{"rf_problem",uint64_t(p.problem)},{"rf_problem_offset",p.problem_offset}
  };
  return response_numbers(output,fields,sizeof(fields)/sizeof(*fields),false) &&
    fprintf(output," strict_optimal_rf_sum=%lld rf_shift_sum=%lld rf_optimal_unshifted_sum=%lld\n",
      (long long)p.optimal_sum,(long long)p.shift_sum,(long long)p.optimal_unshifted_sum)>=0;
}
bool diverse_response(FILE* output,const char* prefix,const object_handle* handles,const resident_diverse_sample_report& r) noexcept {
  const auto& e=r.extraction;
  const response_number fields[]{
    {"source_slot",r.source.slot},{"source_generation",r.source.generation},{"seed",r.seed},{"start",r.start},
    {"pool_size",r.pool_size},{"count",r.count},{"keep_target",r.keep_target},{"effective_keep",e.effective_keep},
    {"attempted",r.attempted},{"completed",r.completed},{"cancelled",r.cancelled},{"published",r.published},
    {"sampled",e.sampled},{"unique_topologies",e.unique_topologies},{"duplicates",e.duplicates},{"retained",e.retained},
    {"selected",e.selected},{"completed_outputs",e.completed_outputs},{"shortfall",e.shortfall},{"cutoff_score",e.cutoff_score},
    {"stored_optimal_records",e.preparation.optimal_mutations},{"fitch_evaluations",e.fitch_evaluations},
    {"fitch_completed",e.fitch_completed},{"regenerations",e.regenerations},{"topology_comparisons",e.topology_comparisons},
    {"pair_evaluations",e.pair_evaluations},{"clade_records",e.clade_records},{"reserved_bytes",r.reserved_bytes},
    {"native_aggregate_reserved_bytes",e.aggregate_reserved_bytes},{"controller_current_bytes",e.controller.current_bytes},
    {"controller_peak_bytes",e.controller.peak_bytes},{"working_current_bytes",e.working.current_bytes},
    {"working_peak_bytes",e.working.peak_bytes},{"score_current_bytes",e.score.current_bytes},{"score_peak_bytes",e.score.peak_bytes},
    {"extraction_ns",e.total_ns},{"total_ns",r.total_ns}
  };
  if(fprintf(output,"sample_diverse_many %s",prefix)<0||!response_numbers(output,fields,sizeof(fields)/sizeof(*fields)))return false;
  for(size_t i=0;i<size_t(r.published);++i){const auto& j=r.jobs[i];
    const response_number fields[]{
      {"index",i},{"handle_slot",handles[i].slot},{"handle_generation",handles[i].generation},{"logical_id",j.logical_id},
      {"pool_index",j.pool_index},{"fitch_score",j.fitch_score},{"total_rf",j.total_rf},
      {"minimum_rf_to_selected",j.minimum_rf_to_selected},{"sum_rf_to_selected",j.sum_rf_to_selected},{"complete",j.complete},
      {"raw_selected_records",j.sampling.selected_mutations},{"assigned_score",j.reassignment.score},{"ua_score",j.reassignment.ua_score},
      {"nodes",j.reassignment.nodes},{"edges",j.reassignment.edges},{"output_current_bytes",j.output.current_bytes},
      {"output_peak_bytes",j.output.peak_bytes}
    };
    if(fprintf(output,"sample_diverse_job %s_%zu",prefix,i)<0||!response_numbers(output,fields,sizeof(fields)/sizeof(*fields)))return false;
  }
  return true;
}
struct penalty_row_output {FILE* file{};const char* label{};const char* name{};};
bool penalty_row(void* opaque,const resident_edge_penalty_row& row,error& err) noexcept {
  const auto& out=*static_cast<penalty_row_output*>(opaque);
  return fprintf(out.file,"%s %s edge_id=%llu source_id=%lld constrained_min=%llu penalty=%llu\n",out.label,out.name,
    (unsigned long long)row.edge_id,(long long)row.source_id,(unsigned long long)row.score.constrained_min,
    (unsigned long long)row.score.penalty)>=0||fail(err,errc::io,row.edge_id,"global edge penalty row write failed");
}
bool edge_penalty_response(FILE* output,const char* label,const char* name,const resident_edge_penalty_report& r) noexcept {
  const auto& a=r.analysis;
  const response_number fields[]{
    {"source_slot",r.source.slot},{"source_generation",r.source.generation},{"result_slot",r.result.slot},
    {"result_generation",r.result.generation},{"attempted",r.attempted},{"analyzed",r.analyzed},{"completed",r.completed},
    {"published",r.published},{"cancelled",r.cancelled},{"rows_emitted",r.rows_emitted},
    {"global_minimum",a.global_minimum},{"root_policy",uint64_t(a.root_policy)},{"source_nodes",a.source_nodes},
    {"source_edges",a.source_edges},{"zero_penalties",a.zero_penalties},{"nonzero_penalties",a.nonzero_penalties},
    {"maximum_penalty",a.maximum_penalty},{"above_nodes",a.above_nodes},{"above_clades",a.above_clades},
    {"edge_visits",a.edge_visits},{"relaxations",a.relaxations},{"table_payload_bytes",a.payload_bytes},
    {"query_workspace_bytes",a.workspace_bytes},{"weights_checked",r.projection.weights_checked},
    {"copied_payload_bytes",r.projection.copied_payload_bytes},{"genome_comparisons",r.projection.genome_comparisons},
    {"reserved_bytes",r.reserved_bytes},{"controller_current_bytes",r.controller.current_bytes},
    {"controller_peak_bytes",r.controller.peak_bytes},{"score_current_bytes",r.score.current_bytes},
    {"score_peak_bytes",r.score.peak_bytes},{"output_current_bytes",r.output.current_bytes},{"output_peak_bytes",r.output.peak_bytes},
    {"analysis_ns",a.total_ns},{"projection_ns",r.projection.total_ns},{"total_ns",r.total_ns}
  };
  return fprintf(output,"%s %s",label,name)>=0&&response_numbers(output,fields,sizeof(fields)/sizeof(*fields));
}
struct histogram_row_output {FILE* file{};const char* name{};};
bool histogram_row(void* opaque,const record_score_count& row,error& err) noexcept {
  const auto& out=*static_cast<histogram_row_output*>(opaque);
  return fprintf(out.file,"score_histogram_row %s score=%llu multiplicity=%llu\n",out.name,
    (unsigned long long)row.score,(unsigned long long)row.multiplicity)>=0||
    fail(err,errc::io,row.score,"score histogram row write failed");
}
bool histogram_response(FILE* output,const char* name,const resident_record_histogram_report& r) noexcept {
  const auto& a=r.analysis;
  const response_number fields[]{
    {"source_slot",r.source.slot},{"source_generation",r.source.generation},{"attempted",r.attempted},
    {"analyzed",r.analyzed},{"completed",r.completed},{"cancelled",r.cancelled},{"rows_emitted",r.rows_emitted},
    {"max_support",a.max_support},{"max_work",a.max_work},{"source_nodes",a.source_nodes},{"source_edges",a.source_edges},
    {"total_trees",a.total_trees},{"minimum_score",a.minimum_score},{"maximum_score",a.maximum_score},{"support",a.support},
    {"dp_nodes",a.dp_nodes},{"dp_clades",a.dp_clades},{"edge_visits",a.edge_visits},{"coefficient_visits",a.coefficient_visits},
    {"coefficient_products",a.coefficient_products},{"key_comparisons",a.key_comparisons},{"row_moves",a.row_moves},
    {"work_units",a.work_units},{"stored_terms",a.stored_terms},{"payload_bytes",a.payload_bytes},{"workspace_bytes",a.workspace_bytes},
    {"reserved_bytes",r.reserved_bytes},{"controller_current_bytes",r.controller.current_bytes},{"controller_peak_bytes",r.controller.peak_bytes},
    {"score_current_bytes",r.score.current_bytes},{"score_peak_bytes",r.score.peak_bytes},{"analysis_ns",a.total_ns},{"total_ns",r.total_ns}
  };
  return fprintf(output,"score_histogram %s",name)>=0&&response_numbers(output,fields,sizeof(fields)/sizeof(*fields));
}
bool spr_checkpoint_response(FILE* output,const char* name,const resident_spr_checkpoint_report& r) noexcept {
  const auto& c=r.checkpoint;const auto& s=r.scan.scan;const auto& p=r.packets;
  const auto& t=r.retained;const bool multi=r.operation.max_commits>1;
  const auto& initial=t.cohort.cache_preparation;const auto& maintenance=t.cohort.cache_maintenance;
  const response_number fields[]{
    {"source_slot",r.source.slot},{"source_generation",r.source.generation},{"result_slot",r.result.slot},
    {"result_generation",r.result.generation},{"radius",r.operation.radius},{"pair_cap",r.operation.pair_cap},
    {"packet_pairs",r.operation.packet_pairs},{"max_completed_packets",r.operation.max_completed_packets},
    {"max_scan_ns",r.operation.max_scan_ns},{"scan_elapsed_ns",multi?t.scan_elapsed_ns:c.scan_elapsed_ns},
    {"budget_exhausted",multi?t.budget_exhausted:c.budget_exhausted},{"max_commits",r.operation.max_commits},
    {"score_known",multi?t.score_known:s.baseline_scored},{"retained_scans",t.attempted_scans},
    {"committed_moves",multi?t.committed_moves:uint64_t(r.improved)},
    {"converged",multi?t.converged:c.neighborhood_complete&&!c.available},
    {"prefix_no_improvement",multi?t.prefix_no_improvement:c.prefix_limited&&!c.available&&!c.budget_exhausted},
    {"commit_limit_reached",multi?t.commit_limit_reached:r.improved},
    {"retained_counted_pairs",t.counted_pairs},{"retained_scored_pairs",t.scored_pairs},{"retained_invalid_pairs",t.invalid_pairs},
    {"retained_attempted_packets",t.attempted_packets},{"retained_completed_packets",t.completed_packets},
    {"retained_index_node_site_cells",t.index_node_site_cells},{"retained_index_edge_site_cells",t.index_edge_site_cells},
    {"retained_cache_builds",t.cohort.cache_builds},{"retained_cache_reuses",t.cohort.cache_reuses},
    {"retained_cache_promotions",t.cohort.cache_promotions},
    {"retained_initial_cache_rows",initial.support_cache_rows},
    {"retained_initial_cache_bytes",initial.support_cache_bytes},
    {"retained_initial_cache_build_cells",initial.support_cache_build_cells},
    {"retained_initial_cache_request_planned",initial.support_cache_request_planned},
    {"retained_initial_cache_plan_pairs",initial.support_cache_plan_pairs},
    {"retained_initial_cache_plan_weight",initial.support_cache_plan_weight},
    {"retained_initial_cache_prepare_ns",initial.prepare_ns},
    {"retained_initial_cache_plan_ns",initial.support_cache_plan_ns},
    {"retained_initial_cache_plan_bytes",initial.support_cache_plan_bytes},
    {"retained_initial_cache_plan_entries",initial.support_cache_plan_entries},
    {"retained_initial_cache_plan_ancestor_visits",initial.support_cache_plan_ancestor_visits},
    {"retained_cache_old_mask_bytes",maintenance.support_cache_old_mask_bytes},
    {"retained_cache_write_cells",maintenance.support_cache_write_cells},
    {"retained_cache_evicted_rows",maintenance.support_cache_evicted_rows},
    {"support_cache_rows_requested",r.operation.support_cache_rows},
    {"trial_scoring",uint64_t(r.operation.trial_scoring)},
    {"sparse_prepared",s.index.sparse_prepared},{"query_cancelled",s.index.query_cancelled},
    {"baseline_mask_bytes",s.index.baseline_mask_bytes},{"sparse_records",s.index.sparse_records},{"sparse_bytes",s.index.sparse_bytes},
    {"baseline_topology_ns",s.index.baseline_topology_ns},{"baseline_discovery_ns",s.index.baseline_discovery_ns},
    {"baseline_dp_lane_ns",s.index.baseline_dp_lane_ns},{"ancestor_visits",s.index.ancestor_visits},{"topology_edge_visits",s.index.topology_edge_visits},
    {"sparse_capture_cells",s.index.sparse_capture_cells},{"sparse_capture_ns",s.index.sparse_capture_ns},
    {"sparse_seed_sites",s.index.sparse_seed_sites},{"sparse_row_sites",s.index.sparse_row_sites},
    {"sparse_changed_masks",s.index.sparse_changed_masks},{"sparse_unchanged_masks",s.index.sparse_unchanged_masks},
    {"sparse_support_lookups",s.index.sparse_support_lookups},{"sparse_default_lookups",s.index.sparse_default_lookups},
    {"sparse_edge_deltas",s.index.sparse_edge_deltas},{"sparse_queue_pops",s.index.sparse_queue_pops},
    {"retained_initial_sparse_records",initial.sparse_records},{"retained_initial_sparse_bytes",initial.sparse_bytes},
    {"retained_sparse_rows_replaced",maintenance.sparse_rows_replaced},{"retained_sparse_records_written",maintenance.sparse_records_written},
    {"retained_sparse_seed_sites",t.sparse_queries.sparse_seed_sites},{"retained_sparse_row_sites",t.sparse_queries.sparse_row_sites},
    {"retained_sparse_changed_masks",t.sparse_queries.sparse_changed_masks},{"retained_sparse_unchanged_masks",t.sparse_queries.sparse_unchanged_masks},
    {"retained_sparse_edge_deltas",t.sparse_queries.sparse_edge_deltas},{"retained_sparse_queue_pops",t.sparse_queries.sparse_queue_pops},
    {"support_cache_rows",s.index.support_cache_rows},{"support_cache_bytes",s.index.support_cache_bytes},
    {"support_cache_build_cells",s.index.support_cache_build_cells},{"support_cache_query_cells",s.index.support_cache_query_cells},
    {"support_cache_delta_cells",s.index.support_cache_delta_cells},{"support_cache_copy_bytes",r.support_cache_copy_bytes},
    {"support_cache_request_planned",s.index.support_cache_request_planned},{"support_cache_plan_pairs",s.index.support_cache_plan_pairs},
    {"support_cache_plan_entries",s.index.support_cache_plan_entries},{"support_cache_plan_ancestor_visits",s.index.support_cache_plan_ancestor_visits},
    {"support_cache_plan_bytes",s.index.support_cache_plan_bytes},{"support_cache_plan_weight",s.index.support_cache_plan_weight},
    {"support_cache_plan_ns",s.index.support_cache_plan_ns},{"index_prepare_ns",s.index.prepare_ns},{"index_query_ns",s.index.query_ns},
    {"index_node_site_cells",s.index.node_site_cells},{"index_edge_site_cells",s.index.edge_site_cells},{"index_mask_bytes",s.index.mask_bytes},
    {"attempted",r.attempted},{"scanned",r.scanned},{"verified",r.verified},{"published",r.published},
    {"improved",r.improved},{"cancelled",r.cancelled},{"baseline_score",r.baseline_score},
    {"baseline_ua_score",r.baseline_ua_score},{"score",r.score},{"ua_score",r.ua_score},
    {"checkpoint_available",c.available},{"prefix_limited",c.prefix_limited},{"neighborhood_complete",c.neighborhood_complete},
    {"counted_pairs",c.counted_pairs},{"scored_pairs",c.scored_pairs},{"completed_packets",c.completed_packets},
    {"best_index",c.best.candidate_index},{"best_src",c.best.src},{"best_dst",c.best.dst},{"best_lca",c.best.lca},
    {"best_score",c.best.score},{"best_ua_score",c.best.ua_score},{"scan_complete",s.complete},{"scan_incomplete",s.incomplete},
    {"invalid_pairs",s.invalid_pairs},{"profitable_pairs",s.profitable_pairs},{"ties",s.ties},{"worse",s.worse},
    {"query_count",s.query_count},{"attempted_packets",p.attempted_packets},{"last_begin",p.last_begin},{"last_end",p.last_end},
    {"baseline_ns",s.baseline_ns},{"enumeration_ns",r.scan.enumeration_ns},{"scan_ns",s.scan_ns},{"rank_ns",s.rank_ns},
    {"query_ns",s.query_ns},{"retained_promotion_ns",t.cohort.promotion_ns},
    {"projection_ns",r.projection.total_ns},{"assignment_ns",r.assignment.total_ns},{"verification_ns",r.verification.total_ns},
    {"enumeration_complete",p.enumeration_complete},{"source_policy",uint64_t(r.scan.source_policy)},
    {"assigned_score",r.assignment.score},{"assigned_ua_score",r.assignment.ua_score},
    {"verified_score",r.verification.score},{"verified_ua_score",r.verification.ua_score},
    {"final_generation_lanes",r.parallel_generation.lanes},
    {"final_generation_completed",r.parallel_generation.completed},
    {"final_generation_ns",r.parallel_generation.total_ns},
    {"final_verification_lanes",r.parallel_verification.lanes},
    {"final_verification_completed",r.parallel_verification.completed},
    {"final_verification_ns",r.parallel_verification.total_ns},
    {"final_extra_score_lanes",r.extra_score_lanes},
    {"final_extra_scoring_current_bytes",r.extra_scoring.current_bytes},
    {"final_extra_scoring_peak_upper_bound_bytes",r.extra_scoring.peak_bytes},
    {"reserved_bytes",r.reserved_bytes},{"controller_current_bytes",r.controller.current_bytes},
    {"controller_peak_bytes",r.controller.peak_bytes},{"main_working_current_bytes",r.main_working.current_bytes},
    {"main_working_peak_bytes",r.main_working.peak_bytes},{"output_current_bytes",r.output.current_bytes},
    {"output_peak_bytes",r.output.peak_bytes},{"total_ns",r.total_ns}
  };
  if(fprintf(output,"spr_checkpoint %s",name)<0||!response_numbers(output,fields,sizeof(fields)/sizeof(*fields),false))return false;
  for(size_t i=0;i<4;++i)if(fprintf(output," lane%zu_working_current_bytes=%llu lane%zu_working_peak_bytes=%llu lane%zu_scoring_current_bytes=%llu lane%zu_scoring_peak_bytes=%llu",
      i,(unsigned long long)r.lane_working[i].current_bytes,i,(unsigned long long)r.lane_working[i].peak_bytes,
      i,(unsigned long long)r.lane_scoring[i].current_bytes,i,(unsigned long long)r.lane_scoring[i].peak_bytes)<0)return false;
  return fputc('\n',output)!=EOF;
}
template<class Report>
bool spr_response_minimum(FILE* output, Report const& report, object_handle source) noexcept {
  const auto& preparation = report.preparation; const auto& sampling = report.sampling;
  const response_number fields[]{
    {"source_slot",source.slot},{"source_generation",source.generation},{"sample_seed",report.sample_seed},
    {"minimum_attempted",preparation.attempted},{"minimum_prepared",preparation.prepared},
    {"minimum_cancelled",preparation.cancelled},{"minimum_source_nodes",preparation.source_nodes},
    {"minimum_source_edges",preparation.source_edges},{"minimum_mutations",preparation.minimum_mutations},
    {"minimum_dp_nodes",preparation.dp_nodes},{"minimum_dp_edges",preparation.dp_edges},
    {"minimum_dp_clades",preparation.dp_clades},{"minimum_payload_bytes",preparation.payload_bytes},
    {"minimum_validation_ns",preparation.validation_ns},{"minimum_dp_ns",preparation.dp_ns},
    {"minimum_total_ns",preparation.total_ns},{"minimum_budget_current_bytes",preparation.budget_current_bytes},
    {"minimum_budget_peak_bytes",preparation.budget_peak_bytes},{"minimum_problem",uint64_t(preparation.problem)},
    {"minimum_problem_offset",preparation.problem_offset},
    {"source_prepare_ns",report.source_prepare_ns},{"sampling_ns",report.sampling_ns},
    {"native_source_current_bytes",report.native_source_current_bytes},
    {"native_controller_current_bytes",report.native_controller_current_bytes},
    {"search_source_current_bytes",report.search_source_current_bytes},
    {"search_controller_current_bytes",report.search_controller_current_bytes},
    {"publication_source_current_bytes",report.publication_source_current_bytes},
    {"publication_controller_current_bytes",report.publication_controller_current_bytes},
    {"sampling_workers_requested",sampling.workers_requested},{"sampling_workers_used",sampling.workers_used},
    {"sampling_submitted",sampling.submitted},{"sampling_succeeded",sampling.succeeded},
    {"sampling_failed",sampling.failed},{"sampling_cancelled",sampling.cancelled},
    {"sampling_reserved_bytes",sampling.aggregate_reserved_bytes},{"sampling_owned_live_bytes",sampling.owned_live_bytes},
    {"sampling_owned_peak_upper_bound_bytes",sampling.owned_peak_upper_bound_bytes},
    {"sampling_scratch_peak_upper_bound_bytes",sampling.scratch_peak_upper_bound_bytes},
    {"sampling_allocations",sampling.allocation_count},{"sampling_tracked_copy_bytes",sampling.tracked_copy_bytes},
    {"sampling_planned_bytes",sampling.planned_bytes},{"sampling_runtime_reserved_bytes",sampling.reserved_bytes},
    {"sampling_metadata_bytes",sampling.metadata_bytes},{"sampling_index_bytes",sampling.index_bytes},
    {"sampling_virtual_bytes",sampling.virtual_bytes},{"sampling_prepare_ns",sampling.prepare_ns},
    {"sampling_batch_ns",sampling.batch_ns}
  };
  return response_numbers(output, fields, sizeof(fields) / sizeof(*fields));
}
template<class Report, class Jobs>
bool spr_response_views(FILE* output, const char* label, const char* prefix,
    Report const& report, Jobs const& jobs, size_t count) noexcept {
  for (size_t i = 0; i < count; ++i) {
    const auto& job = jobs[i]; const auto& view = report.views[i];
    const auto& selected = view.selection; const auto& validation = view.validation;
    const response_number fields[]{
      {"status",uint64_t(view.status)},{"problem",uint64_t(view.problem)},{"problem_offset",view.problem_offset},
      {"selected_nodes",selected.selected_nodes},{"selected_edges",selected.selected_edges},
      {"selected_mutations",selected.selected_mutations},{"selected_alleles",selected.selected_alleles},
      {"clades",selected.clades},{"choice_groups",selected.choice_groups},{"rng_draws",selected.rng_draws},
      {"source_edges_examined",selected.source_edges_examined},{"selection_signature",selected.selection_signature},
      {"workspace_bytes",selected.workspace_bytes},{"payload_copied_bytes",selected.payload_copied_bytes},
      {"plan_ns",selected.plan_ns},{"emit_ns",selected.emit_ns},{"genome_ns",selected.genome_ns},
      {"finalize_ns",selected.finalize_ns},{"sampling_ns",selected.total_ns},
      {"validation_nodes",validation.nodes},{"validation_edges",validation.edges},
      {"validation_clades",validation.clades},{"validation_leaves",validation.leaves},
      {"semantics_ns",validation.semantics_ns},{"embedding_ns",validation.embedding_ns},
      {"validation_ns",validation.total_ns},{"retained_bytes",view.retained_bytes}
    };
    if (fprintf(output,"%s %s_%u id=%llu source=%u:%llu",label,prefix,unsigned(i),
        (unsigned long long)job.id,job.source.slot,(unsigned long long)job.source.generation) < 0 ||
        !response_numbers(output,fields,sizeof(fields)/sizeof(*fields))) return false;
  }
  return true;
}
bool best_response(FILE* output, const char* prefix, const object_handle* outputs,
    resident_minimum_best_spr_report const& report) noexcept {
  const auto& runtime = report.runtime; const auto& search = report.search;
  const auto& publication = report.publication; const auto& control = report.controller;
  const response_number summary[]{
    {"start",report.start},{"count",report.count},{"radius",report.radius},{"pair_cap",report.pair_cap},
    {"published",report.published},{"reserved_bytes",report.reserved_bytes},{"cancelled",report.cancelled},
    {"runtime_workers_requested",runtime.workers_requested},{"runtime_workers_prepared",runtime.workers_used},
    {"runtime_queue_bytes",runtime.queue_bytes},{"runtime_stack_bytes",runtime.stack_bytes},{"runtime_frame_bytes",runtime.frame_bytes},
    {"runtime_scope_bytes",runtime.scope_bytes},{"runtime_control_bytes",runtime.control_bytes},
    {"runtime_aggregate_reserved_bytes",runtime.aggregate_reserved_bytes},{"runtime_owned_live_bytes",runtime.owned_live_bytes},
    {"runtime_owned_peak_upper_bound_bytes",runtime.owned_peak_upper_bound_bytes},{"runtime_allocations",runtime.allocation_count},
    {"runtime_tracked_copy_bytes",runtime.tracked_copy_bytes},{"runtime_planned_bytes",runtime.planned_bytes},
    {"runtime_reserved_bytes",runtime.reserved_bytes},{"runtime_metadata_bytes",runtime.metadata_bytes},
    {"runtime_index_bytes",runtime.index_bytes},{"runtime_virtual_bytes",runtime.virtual_bytes},{"runtime_prepare_ns",runtime.prepare_ns},
    {"search_started",search.started},{"search_workers_requested",search.workers_requested},{"search_workers_used",search.workers_used},
    {"search_submitted",search.submitted},{"search_succeeded",search.succeeded},{"search_failed",search.failed},{"search_cancelled",search.cancelled},
    {"search_reserved_bytes",search.aggregate_reserved_bytes},{"search_ns",search.total_ns},
    {"publication_started",publication.started},{"publication_workers_requested",publication.workers_requested},{"publication_workers_used",publication.workers_used},
    {"publication_submitted",publication.submitted},{"publication_succeeded",publication.succeeded},{"publication_failed",publication.failed},{"publication_cancelled",publication.cancelled},
    {"publication_reserved_bytes",publication.aggregate_reserved_bytes},{"publication_ns",publication.total_ns},
    {"prepare_ns",report.prepare_ns},{"total_ns",report.total_ns},{"controller_limit_bytes",control.limit_bytes},
    {"controller_current_bytes",control.current_bytes},{"controller_peak_bytes",control.peak_bytes},
    {"controller_scratch_peak_bytes",control.scratch_peak_bytes},{"controller_allocations",control.allocations},{"controller_tracked_copy_bytes",control.tracked_copy_bytes}
  };
  if (fprintf(output,"spr_min_best_many %s",prefix) < 0 ||
      !response_numbers(output,summary,sizeof(summary)/sizeof(*summary),false) ||
      !spr_response_minimum(output,report,report.jobs[0].source) ||
      !spr_response_views(output,"spr_min_best_view",prefix,report,report.jobs,report.count)) return false;
  for (size_t i = 0; i < report.count; ++i) {
    const auto& job = report.jobs[i]; const auto& scan = job.search; const auto& move = scan.move;
    const auto& working = job.working; const auto& compact = job.compact;
    const auto& assigned = job.reassignment; const auto& validation = job.validation;
    const auto& work_budget = job.working_budget; const auto& budget = job.output_budget;
    const response_number fields[]{
      {"initialized",job.initialized},{"status",uint64_t(job.status)},{"search_status",uint64_t(job.search_status)},
      {"publication_status",uint64_t(job.publication_status)},{"problem",uint64_t(job.problem)},{"problem_offset",job.problem_offset},
      {"scan_attempted",scan.attempted},{"complete",scan.complete},{"incomplete",scan.incomplete},
      {"selected",scan.selected},{"committed",scan.committed},{"cancelled",scan.cancelled},
      {"baseline_score",scan.baseline_score},{"baseline_ua_score",scan.baseline_ua_score},
      {"final_score",scan.score},{"final_ua_score",scan.ua_score},{"best_score",scan.best_score},
      {"best_ua_score",scan.best_ua_score},{"best_index",scan.best_index},
      {"winner_src",scan.src},{"winner_dst",scan.dst},{"winner_lca",scan.lca},
      {"pairs",scan.pairs},{"invalid_pairs",scan.invalid_pairs},{"scored_pairs",scan.scored_pairs},
      {"improving",scan.improving},{"ties",scan.ties},{"worse",scan.worse},{"query_count",scan.query_count},
      {"initial_nodes",scan.initial_nodes},{"initial_edges",scan.initial_edges},
      {"initial_node_slots",scan.initial_node_slots},{"initial_edge_slots",scan.initial_edge_slots},
      {"live_nodes",scan.live_nodes},{"live_edges",scan.live_edges},{"node_slots",scan.node_slots},{"edge_slots",scan.edge_slots},
      {"baseline_ns",scan.baseline_ns},{"scan_ns",scan.scan_ns},{"replay_ns",scan.replay_ns},
      {"topology_validation_ns",scan.validation_ns},{"query_ns",scan.query_ns},{"scan_total_ns",scan.total_ns},
      {"scan_allocations",scan.allocation_delta},{"scan_tracked_copy_bytes",scan.copy_delta},
      {"winner_old_parent",move.old_parent},{"winner_old_destination_parent",move.old_destination_parent},
      {"winner_new_parent",move.new_parent},{"winner_bridge_child",move.bridge_child},
      {"winner_removed_count",move.removed_count},{"winner_new_count",move.new_count},{"winner_suppressed",move.suppressed},
      {"winner_removed_edge0",move.removed_edges[0]},{"winner_removed_edge1",move.removed_edges[1]},
      {"winner_removed_edge2",move.removed_edges[2]},{"winner_removed_edge3",move.removed_edges[3]},
      {"winner_new_edge0",move.new_edges[0]},{"winner_new_edge1",move.new_edges[1]},
      {"winner_new_edge2",move.new_edges[2]},{"winner_new_edge3",move.new_edges[3]},
      {"working_attempted",working.attempted},{"working_applied",working.accepted},{"working_rejected",working.rejected},
      {"working_budget_failures",working.budget_failures},{"working_local_checks",working.local_checks},{"working_ancestor_steps",working.ancestor_steps},
      {"working_live_nodes",working.live_nodes},{"working_live_edges",working.live_edges},
      {"working_node_slots",working.node_slots},{"working_edge_slots",working.edge_slots},
      {"working_planned_additional_node_slots",working.planned_additional_node_slots},
      {"working_inventory_growths",working.inventory_growths},{"working_inventory_copied_bytes",working.inventory_copied_bytes},
      {"working_trial_started",working.trial_started},{"working_trial_committed",working.trial_committed},
      {"working_trial_rolled_back",working.trial_rolled_back},{"working_planned_bytes",working.planned_bytes},
      {"working_reserved_bytes",working.reserved_bytes},{"working_metadata_bytes",working.metadata_bytes},
      {"working_virtual_bytes",working.virtual_bytes},{"working_index_bytes",working.working_index_bytes},
      {"compact_nodes",compact.nodes},{"compact_edges",compact.edges},{"compact_mutations",compact.mutations},
      {"compact_remap_bytes",compact.remap_bytes},{"compact_payload_copied_bytes",compact.payload_copied_bytes},
      {"compact_count_edges",compact.count_edges},{"compact_write_edges",compact.write_edges},{"compact_ns",compact.total_ns},
      {"compact_strings",compact.strings},{"compact_samples",compact.samples},{"compact_annotations",compact.annotations},
      {"assigned_nodes",assigned.nodes},{"assigned_edges",assigned.edges},{"assigned_leaves",assigned.leaves},
      {"assigned_active_sites",assigned.active_sites},{"publication_source_score",assigned.source_score},
      {"publication_source_ua_score",assigned.source_ua_score},{"assigned_score",assigned.score},{"assigned_ua_score",assigned.ua_score},
      {"assigned_mutations",assigned.mutations},{"assigned_alleles",assigned.alleles},{"assigned_tiles",assigned.tiles},
      {"assigned_dp_passes",assigned.dp_passes},{"assigned_node_site_cells",assigned.node_site_cells},
      {"assigned_edge_site_cells",assigned.edge_site_cells},{"assigned_leaf_lookups",assigned.leaf_lookups},
      {"assigned_workspace_bytes",assigned.workspace_bytes},{"assigned_payload_copied_bytes",assigned.payload_copied_bytes},
      {"assigned_ns",assigned.total_ns},{"validation_nodes",validation.nodes},{"validation_edges",validation.edges},
      {"validation_leaves",validation.leaves},{"validation_active_sites",validation.active_sites},
      {"validation_score",validation.score},{"validation_ua_score",validation.ua_score},
      {"validation_node_site_cells",validation.node_site_cells},{"validation_edge_site_cells",validation.edge_site_cells},
      {"validation_ns",validation.total_ns},{"validation_tiles",validation.tiles},{"validation_workspace_bytes",validation.workspace_bytes},
      {"working_limit_bytes",work_budget.limit_bytes},{"working_current_bytes",work_budget.current_bytes},
      {"working_peak_bytes",work_budget.peak_bytes},{"working_scratch_peak_bytes",work_budget.scratch_peak_bytes},
      {"working_allocations",work_budget.allocations},{"working_tracked_copy_bytes",work_budget.tracked_copy_bytes},
      {"output_limit_bytes",budget.limit_bytes},{"output_current_bytes",budget.current_bytes},{"output_peak_bytes",budget.peak_bytes},
      {"output_scratch_peak_bytes",budget.scratch_peak_bytes},{"output_allocations",budget.allocations},{"output_tracked_copy_bytes",budget.tracked_copy_bytes},
      {"prepare_ns",job.prepare_ns},{"search_ns",job.search_ns},{"publication_ns",job.publication_ns}
    };
    if (fprintf(output,"spr_min_best_job %s_%u id=%llu source=%u:%llu handle=%u:%llu",prefix,unsigned(i),
        (unsigned long long)job.id,job.source.slot,(unsigned long long)job.source.generation,
        outputs[i].slot,(unsigned long long)outputs[i].generation) < 0 ||
        !response_numbers(output,fields,sizeof(fields)/sizeof(*fields),false) ||
        !write_radius_scoring_fields(output,"",scan.index,job.scoring_budget) || fputc('\n',output)==EOF) return false;
  }
  return true;
}
bool descent_response(FILE* output, const char* prefix, const object_handle* outputs,
    resident_minimum_descent_spr_report const& report) noexcept {
  const auto& runtime = report.runtime; const auto& search = report.search;
  const auto& publication = report.publication; const auto& control = report.controller;
  const response_number summary[]{
    {"start",report.start},{"count",report.count},{"radius",report.radius},{"pair_cap",report.pair_cap},
    {"max_epochs",report.max_epochs},{"published",report.published},{"reserved_bytes",report.reserved_bytes},{"cancelled",report.cancelled},
    {"runtime_workers_requested",runtime.workers_requested},{"runtime_workers_prepared",runtime.workers_used},
    {"runtime_queue_bytes",runtime.queue_bytes},{"runtime_stack_bytes",runtime.stack_bytes},{"runtime_frame_bytes",runtime.frame_bytes},
    {"runtime_scope_bytes",runtime.scope_bytes},{"runtime_control_bytes",runtime.control_bytes},
    {"runtime_aggregate_reserved_bytes",runtime.aggregate_reserved_bytes},{"runtime_owned_live_bytes",runtime.owned_live_bytes},
    {"runtime_owned_peak_upper_bound_bytes",runtime.owned_peak_upper_bound_bytes},{"runtime_allocations",runtime.allocation_count},
    {"runtime_tracked_copy_bytes",runtime.tracked_copy_bytes},{"runtime_planned_bytes",runtime.planned_bytes},
    {"runtime_reserved_bytes",runtime.reserved_bytes},{"runtime_metadata_bytes",runtime.metadata_bytes},
    {"runtime_index_bytes",runtime.index_bytes},{"runtime_virtual_bytes",runtime.virtual_bytes},{"runtime_prepare_ns",runtime.prepare_ns},
    {"search_started",search.started},{"search_workers_requested",search.workers_requested},{"search_workers_used",search.workers_used},
    {"search_submitted",search.submitted},{"search_succeeded",search.succeeded},{"search_failed",search.failed},{"search_cancelled",search.cancelled},
    {"search_reserved_bytes",search.aggregate_reserved_bytes},{"search_ns",search.total_ns},
    {"publication_started",publication.started},{"publication_workers_requested",publication.workers_requested},{"publication_workers_used",publication.workers_used},
    {"publication_submitted",publication.submitted},{"publication_succeeded",publication.succeeded},{"publication_failed",publication.failed},{"publication_cancelled",publication.cancelled},
    {"publication_reserved_bytes",publication.aggregate_reserved_bytes},{"publication_ns",publication.total_ns},
    {"prepare_ns",report.prepare_ns},{"total_ns",report.total_ns},{"controller_limit_bytes",control.limit_bytes},
    {"controller_current_bytes",control.current_bytes},{"controller_peak_bytes",control.peak_bytes},
    {"controller_scratch_peak_bytes",control.scratch_peak_bytes},{"controller_allocations",control.allocations},{"controller_tracked_copy_bytes",control.tracked_copy_bytes}
  };
  if (fprintf(output,"spr_min_descent_many %s",prefix) < 0 ||
      !response_numbers(output,summary,sizeof(summary)/sizeof(*summary),false) ||
      !spr_response_minimum(output,report,report.jobs[0].source) ||
      !spr_response_views(output,"spr_min_descent_view",prefix,report,report.jobs,report.count)) return false;
  for (size_t i = 0; i < report.count; ++i) {
    const auto& job = report.jobs[i]; const auto& descent = job.search;
    const auto& last = descent.last; const auto& move = last.move;
    const auto& working = job.working; const auto& compact = job.compact;
    const auto& assigned = job.reassignment; const auto& validation = job.validation;
    const auto& work_budget = job.working_budget; const auto& budget = job.output_budget;
    const response_number fields[]{
      {"initialized",job.initialized},{"status",uint64_t(job.status)},{"search_status",uint64_t(job.search_status)},
      {"publication_status",uint64_t(job.publication_status)},{"problem",uint64_t(job.problem)},{"problem_offset",job.problem_offset},
      {"descent_attempted",descent.attempted},{"converged",descent.converged},{"epoch_limit_reached",descent.epoch_limit_reached},
      {"cancelled",descent.cancelled},{"score_known",descent.score_known},
      {"attempted_epochs",descent.attempted_epochs},{"completed_epochs",descent.completed_epochs},{"committed_epochs",descent.committed_epochs},
      {"initial_score",descent.initial_score},{"initial_ua_score",descent.initial_ua_score},
      {"final_score",descent.score},{"final_ua_score",descent.ua_score},
      {"pairs",descent.pairs},{"invalid_pairs",descent.invalid_pairs},{"scored_pairs",descent.scored_pairs},
      {"improving",descent.improving},{"ties",descent.ties},{"worse",descent.worse},{"query_count",descent.query_count},
      {"initial_nodes",descent.initial_nodes},{"initial_edges",descent.initial_edges},
      {"initial_node_slots",descent.initial_node_slots},{"initial_edge_slots",descent.initial_edge_slots},
      {"live_nodes",descent.live_nodes},{"live_edges",descent.live_edges},{"node_slots",descent.node_slots},{"edge_slots",descent.edge_slots},
      {"baseline_ns",descent.baseline_ns},{"scan_ns",descent.scan_ns},{"replay_ns",descent.replay_ns},
      {"topology_validation_ns",descent.validation_ns},{"query_ns",descent.query_ns},{"descent_total_ns",descent.total_ns},
      {"descent_allocations",descent.allocation_delta},{"descent_tracked_copy_bytes",descent.copy_delta},
      {"last_attempted",last.attempted},{"last_baseline_scored",last.baseline_scored},
      {"last_complete",last.complete},{"last_incomplete",last.incomplete},{"last_selected",last.selected},
      {"last_committed",last.committed},{"last_cancelled",last.cancelled},
      {"last_baseline_score",last.baseline_score},{"last_baseline_ua_score",last.baseline_ua_score},
      {"last_score",last.score},{"last_ua_score",last.ua_score},{"last_best_score",last.best_score},
      {"last_best_ua_score",last.best_ua_score},{"last_best_index",last.best_index},
      {"last_src",last.src},{"last_dst",last.dst},{"last_lca",last.lca},
      {"last_pairs",last.pairs},{"last_invalid_pairs",last.invalid_pairs},{"last_scored_pairs",last.scored_pairs},
      {"last_improving",last.improving},{"last_ties",last.ties},{"last_worse",last.worse},{"last_query_count",last.query_count},
      {"last_initial_nodes",last.initial_nodes},{"last_initial_edges",last.initial_edges},
      {"last_initial_node_slots",last.initial_node_slots},{"last_initial_edge_slots",last.initial_edge_slots},
      {"last_live_nodes",last.live_nodes},{"last_live_edges",last.live_edges},{"last_node_slots",last.node_slots},{"last_edge_slots",last.edge_slots},
      {"last_baseline_ns",last.baseline_ns},{"last_scan_ns",last.scan_ns},{"last_replay_ns",last.replay_ns},
      {"last_topology_validation_ns",last.validation_ns},{"last_query_ns",last.query_ns},{"last_total_ns",last.total_ns},
      {"last_allocations",last.allocation_delta},{"last_tracked_copy_bytes",last.copy_delta},
      {"last_winner_old_parent",move.old_parent},{"last_winner_old_destination_parent",move.old_destination_parent},
      {"last_winner_new_parent",move.new_parent},{"last_winner_bridge_child",move.bridge_child},
      {"last_winner_removed_count",move.removed_count},{"last_winner_new_count",move.new_count},{"last_winner_suppressed",move.suppressed},
      {"last_winner_removed_edge0",move.removed_edges[0]},{"last_winner_removed_edge1",move.removed_edges[1]},
      {"last_winner_removed_edge2",move.removed_edges[2]},{"last_winner_removed_edge3",move.removed_edges[3]},
      {"last_winner_new_edge0",move.new_edges[0]},{"last_winner_new_edge1",move.new_edges[1]},
      {"last_winner_new_edge2",move.new_edges[2]},{"last_winner_new_edge3",move.new_edges[3]},
      {"working_attempted",working.attempted},{"working_applied",working.accepted},{"working_rejected",working.rejected},
      {"working_budget_failures",working.budget_failures},{"working_local_checks",working.local_checks},{"working_ancestor_steps",working.ancestor_steps},
      {"working_live_nodes",working.live_nodes},{"working_live_edges",working.live_edges},
      {"working_node_slots",working.node_slots},{"working_edge_slots",working.edge_slots},
      {"working_planned_additional_node_slots",working.planned_additional_node_slots},
      {"working_inventory_growths",working.inventory_growths},{"working_inventory_copied_bytes",working.inventory_copied_bytes},
      {"working_trial_started",working.trial_started},{"working_trial_committed",working.trial_committed},
      {"working_trial_rolled_back",working.trial_rolled_back},{"working_planned_bytes",working.planned_bytes},
      {"working_reserved_bytes",working.reserved_bytes},{"working_metadata_bytes",working.metadata_bytes},
      {"working_virtual_bytes",working.virtual_bytes},{"working_index_bytes",working.working_index_bytes},
      {"compact_nodes",compact.nodes},{"compact_edges",compact.edges},{"compact_mutations",compact.mutations},
      {"compact_remap_bytes",compact.remap_bytes},{"compact_payload_copied_bytes",compact.payload_copied_bytes},
      {"compact_count_edges",compact.count_edges},{"compact_write_edges",compact.write_edges},{"compact_ns",compact.total_ns},
      {"compact_strings",compact.strings},{"compact_samples",compact.samples},{"compact_annotations",compact.annotations},
      {"assigned_nodes",assigned.nodes},{"assigned_edges",assigned.edges},{"assigned_leaves",assigned.leaves},
      {"assigned_active_sites",assigned.active_sites},{"publication_source_score",assigned.source_score},
      {"publication_source_ua_score",assigned.source_ua_score},{"assigned_score",assigned.score},{"assigned_ua_score",assigned.ua_score},
      {"assigned_mutations",assigned.mutations},{"assigned_alleles",assigned.alleles},{"assigned_tiles",assigned.tiles},
      {"assigned_dp_passes",assigned.dp_passes},{"assigned_node_site_cells",assigned.node_site_cells},
      {"assigned_edge_site_cells",assigned.edge_site_cells},{"assigned_leaf_lookups",assigned.leaf_lookups},
      {"assigned_workspace_bytes",assigned.workspace_bytes},{"assigned_payload_copied_bytes",assigned.payload_copied_bytes},
      {"assigned_ns",assigned.total_ns},{"validation_nodes",validation.nodes},{"validation_edges",validation.edges},
      {"validation_leaves",validation.leaves},{"validation_active_sites",validation.active_sites},
      {"validation_score",validation.score},{"validation_ua_score",validation.ua_score},
      {"validation_node_site_cells",validation.node_site_cells},{"validation_edge_site_cells",validation.edge_site_cells},
      {"validation_ns",validation.total_ns},{"validation_tiles",validation.tiles},{"validation_workspace_bytes",validation.workspace_bytes},
      {"working_limit_bytes",work_budget.limit_bytes},{"working_current_bytes",work_budget.current_bytes},
      {"working_peak_bytes",work_budget.peak_bytes},{"working_scratch_peak_bytes",work_budget.scratch_peak_bytes},
      {"working_allocations",work_budget.allocations},{"working_tracked_copy_bytes",work_budget.tracked_copy_bytes},
      {"output_limit_bytes",budget.limit_bytes},{"output_current_bytes",budget.current_bytes},{"output_peak_bytes",budget.peak_bytes},
      {"output_scratch_peak_bytes",budget.scratch_peak_bytes},{"output_allocations",budget.allocations},{"output_tracked_copy_bytes",budget.tracked_copy_bytes},
      {"prepare_ns",job.prepare_ns},{"search_ns",job.search_ns},{"publication_ns",job.publication_ns}
    };
    if (fprintf(output,"spr_min_descent_job %s_%u id=%llu source=%u:%llu handle=%u:%llu",prefix,unsigned(i),
        (unsigned long long)job.id,job.source.slot,(unsigned long long)job.source.generation,
        outputs[i].slot,(unsigned long long)outputs[i].generation) < 0 ||
        !response_numbers(output,fields,sizeof(fields)/sizeof(*fields))) return false;
  }
  return true;
}
// Feedback copies private generations, not public candidate handles. Lifetime
// budgets appear only in the summary/final owner rows; round snapshots of those
// same counters are deliberately not repeated or presented as independent work.
bool feedback_prefixed(FILE* output, const char* prefix,
    const response_number* fields, size_t count) noexcept {
  for (size_t i = 0; i < count; ++i)
    if (fprintf(output," %s_%s=%llu",prefix,fields[i].key,(unsigned long long)fields[i].value) < 0) return false;
  return true;
}
bool feedback_budget(FILE* output, const char* prefix, resident_spr_budget const& budget) noexcept {
  const response_number fields[]{
    {"limit_bytes",budget.limit_bytes},{"current_bytes",budget.current_bytes},{"peak_bytes",budget.peak_bytes},
    {"scratch_peak_bytes",budget.scratch_peak_bytes},{"allocations",budget.allocations},{"tracked_copy_bytes",budget.tracked_copy_bytes}
  };
  return feedback_prefixed(output,prefix,fields,sizeof(fields)/sizeof(*fields));
}
bool feedback_snapshot(FILE* output, const char* prefix, resident_feedback_snapshot const& snapshot) noexcept {
  const auto& plan = snapshot.plan; const auto& validation = snapshot.validation;
  const response_number fields[]{
    {"attempted",snapshot.attempted},{"complete",snapshot.complete},{"validated",snapshot.validated},
    {"nodes",snapshot.nodes},{"edges",snapshot.edges},{"mutations",snapshot.mutations},{"alleles",snapshot.alleles},
    {"snapshot_ns",snapshot.snapshot_ns},{"validation_ns",snapshot.validation_ns},
    {"plan_attempted",plan.attempted},{"plan_hit",plan.hit},{"plan_built",plan.built},
    {"plan_invalidated",plan.invalidated},{"plan_valid",plan.valid},
    {"plan_source_nodes",plan.source_nodes},{"plan_source_edges",plan.source_edges},
    {"plan_active_edges",plan.active_edges},{"plan_mutations",plan.mutations},{"plan_bytes",plan.plan_bytes},
    {"plan_prepare_ns",plan.prepare_ns},{"plan_total_ns",plan.total_ns},{"plan_key_ns",plan.key_ns},
    {"plan_order_ns",plan.order_ns},{"plan_clade_ns",plan.clade_ns},{"plan_edge_sort_ns",plan.edge_sort_ns},
    {"plan_mutation_count_ns",plan.mutation_count_ns},{"plan_emit_ns",plan.emit_ns},
    {"plan_mutation_write_ns",plan.mutation_write_ns},{"plan_transfer_ns",plan.transfer_ns},
    {"plan_transfer_plan_ns",plan.transfer_plan_ns},{"plan_seed_check_ns",plan.seed_check_ns},
    {"plan_finalize_ns",plan.finalize_ns},{"plan_clade_assignments",plan.clade_assignments},
    {"plan_sort_calls",plan.sort_calls},{"plan_mutation_count_edges",plan.mutation_count_edges},
    {"plan_mutation_write_edges",plan.mutation_write_edges},{"plan_transfer_calls",plan.transfer_calls},
    {"plan_transfer_roots",plan.transfer_roots},{"plan_problem",uint64_t(plan.problem)},{"plan_problem_offset",plan.problem_offset},
    {"validation_tree_fast_path",validation.tree_fast_path},{"validated_nodes",validation.nodes_checked},
    {"validated_edges",validation.edges_checked},{"validation_leaf_set_nodes",validation.leaf_set_nodes},
    {"validation_leaf_set_index_bytes",validation.leaf_set_index_bytes},{"validation_leaf_union_visits",validation.leaf_union_visits},
    {"validation_leaf_multiway_calls",validation.leaf_multiway_calls},{"validation_leaf_multiway_operands",validation.leaf_multiway_operands},
    {"validation_leaf_multiway_node_visits",validation.leaf_multiway_node_visits},
    {"validation_leaf_multiway_new_branches",validation.leaf_multiway_new_branches},
    {"validation_leaf_multiway_workspace_bytes",validation.leaf_multiway_workspace_bytes},
    {"validation_genome_branch_visits",validation.genome_branch_visits},{"validation_genome_leaf_visits",validation.genome_leaf_visits},
    {"validation_genome_shared_subtrees_skipped",validation.genome_shared_subtrees_skipped},
    {"validation_genome_shared_entries_skipped",validation.genome_shared_entries_skipped}
  };
  return feedback_prefixed(output,prefix,fields,sizeof(fields)/sizeof(*fields));
}
bool feedback_batch(FILE* output, const char* prefix, sampling_spr_batch_metrics const& batch) noexcept {
  const response_number fields[]{
    {"started",batch.started},{"workers_requested",batch.workers_requested},{"workers_used",batch.workers_used},
    {"submitted",batch.submitted},{"succeeded",batch.succeeded},{"failed",batch.failed},{"cancelled",batch.cancelled},
    {"reserved_bytes",batch.aggregate_reserved_bytes},{"ns",batch.total_ns}
  };
  return feedback_prefixed(output,prefix,fields,sizeof(fields)/sizeof(*fields));
}
bool feedback_assignment(FILE* output, const char* prefix, resident_feedback_assignment const& assignment) noexcept {
  const response_number fields[]{
    {"status",uint64_t(assignment.status)},{"attempted",assignment.attempted},{"verified",assignment.verified},
    {"add_attempted",assignment.add_attempted},{"added",assignment.added},{"problem",uint64_t(assignment.problem)},
    {"problem_offset",assignment.problem_offset},{"score",assignment.score},{"ua_score",assignment.ua_score},
    {"compact_mutations",assignment.compact_mutations},{"nodes",assignment.nodes},{"edges",assignment.edges},
    {"mutations",assignment.mutations},{"alleles",assignment.alleles},
    {"assignment_ns",assignment.assignment_ns},{"add_ns",assignment.add_ns}
  };
  return feedback_prefixed(output,prefix,fields,sizeof(fields)/sizeof(*fields));
}
template<class Report>
bool feedback_summary(FILE* output, const char* label, const char* destination,
    Report const& report, const char* bound_name, uint64_t bound) noexcept {
  const auto& merge = report.merge;
  const response_number summary[]{
    {"source_slot",report.source.slot},{"source_generation",report.source.generation},
    {"result_slot",report.result.slot},{"result_generation",report.result.generation},
    {"sample_seed",report.sample_seed},{"count",report.count},{"radius",report.radius},{"pair_cap",report.pair_cap},
    {bound_name,bound},{"rounds",report.rounds},{"attempted_rounds",report.attempted_rounds},
    {"completed_rounds",report.completed_rounds},{"reserved_bytes",report.reserved_bytes},
    {"initialized",report.initialized},{"base_attempted",report.base_attempted},{"base_added",report.base_added},
    {"published",report.published},{"cancelled",report.cancelled},{"problem",uint64_t(report.problem)},
    {"problem_offset",report.problem_offset},{"initialize_ns",report.initialize_ns},{"base_add_ns",report.base_add_ns},{"total_ns",report.total_ns},
    {"graphs_added",merge.graphs_added},{"source_nodes",merge.source_nodes},{"source_edges",merge.source_edges},
    {"duplicate_nodes",merge.duplicate_nodes},{"duplicate_edges",merge.duplicate_edges},
    {"add_calls",merge.add_calls},{"add_successes",merge.add_successes},{"add_failures",merge.add_failures},
    {"add_attempt_ns",merge.add_attempt_ns},{"snapshot_calls",merge.snapshot_calls},{"snapshot_failures",merge.snapshot_failures},
    {"snapshot_clade_assignments",merge.snapshot_clade_assignments},{"snapshot_ns",merge.snapshot_ns},
    {"snapshot_transfer_calls",merge.snapshot_transfer_calls},{"snapshot_transfer_roots",merge.snapshot_transfer_roots},
    {"projection_edges",merge.add_projection_work.edges},{"projection_mutations",merge.add_projection_work.mutation_records},
    {"projection_alleles",merge.add_projection_work.allele_values},{"projection_shared_updates",merge.add_projection_work.shared_updates}
  };
  if (fprintf(output,"%s %s",label,destination) < 0 ||
      !response_numbers(output,summary,sizeof(summary)/sizeof(*summary),false) ||
      !feedback_snapshot(output,"initial",report.initial) ||
      !feedback_budget(output,"controller",report.controller) || !feedback_budget(output,"merger",report.merger) ||
      !feedback_budget(output,"output",report.output) || fputc('\n',output) == EOF) return false;
  return true;
}
bool feedback_view_fields(FILE* output, resident_minimum_spr_view_report const& view) noexcept {
  const auto& selected = view.selection; const auto& validation = view.validation;
  const response_number view_fields[]{
    {"status",uint64_t(view.status)},{"problem",uint64_t(view.problem)},{"problem_offset",view.problem_offset},
    {"selected_nodes",selected.selected_nodes},{"selected_edges",selected.selected_edges},
    {"selected_mutations",selected.selected_mutations},{"selected_alleles",selected.selected_alleles},
    {"clades",selected.clades},{"choice_groups",selected.choice_groups},{"rng_draws",selected.rng_draws},
    {"source_edges_examined",selected.source_edges_examined},{"selection_signature",selected.selection_signature},
    {"workspace_bytes",selected.workspace_bytes},{"payload_copied_bytes",selected.payload_copied_bytes},
    {"plan_ns",selected.plan_ns},{"emit_ns",selected.emit_ns},{"genome_ns",selected.genome_ns},
    {"finalize_ns",selected.finalize_ns},{"sampling_ns",selected.total_ns},
    {"validation_nodes",validation.nodes},{"validation_edges",validation.edges},{"validation_clades",validation.clades},
    {"validation_leaves",validation.leaves},{"semantics_ns",validation.semantics_ns},{"embedding_ns",validation.embedding_ns},
    {"validation_ns",validation.total_ns},{"retained_bytes",view.retained_bytes}
  };
  return response_numbers(output,view_fields,sizeof(view_fields)/sizeof(*view_fields));
}
bool feedback_view(FILE* output, const char* label, const char* destination,
    uint64_t round_index, uint64_t generation, size_t index, uint64_t id,
    resident_minimum_spr_view_report const& view) noexcept {
  const response_number coordinates[]{
    {"round",round_index},{"generation",generation},{"index",index},{"id",id}
  };
  return fprintf(output,"%s %s",label,destination) >= 0 &&
    response_numbers(output,coordinates,sizeof(coordinates)/sizeof(*coordinates),false) &&
    feedback_view_fields(output,view);
}
bool feedback_owners(FILE* output, const char* label, const char* destination,
    size_t count, const resident_spr_budget* working, const resident_spr_budget* assigned) noexcept {
  for (size_t i = 0; i < count; ++i) {
    if (fprintf(output,"%s %s index=%u",label,destination,unsigned(i)) < 0 ||
        !feedback_budget(output,"working",working[i]) || !feedback_budget(output,"assigned",assigned[i]) ||
        fputc('\n',output) == EOF) return false;
  }
  return true;
}
bool feedback_response(FILE* output, const char* destination,
    resident_minimum_feedback_report const& report) noexcept {
  if (!feedback_summary(output,"spr_min_feedback",destination,report,"max_epochs",report.max_epochs)) return false;
  for (size_t r = 0; r < report.rounds; ++r) {
    const auto& round = report.round[r]; const auto& phase = round.phase;
    const auto& preparation = phase.preparation; const auto& runtime = phase.runtime; const auto& sampling = phase.sampling;
    const response_number fields[]{
      {"round",round.round},{"generation",round.generation},{"start",phase.start},{"count",phase.count},
      {"attempted",round.attempted},{"completed",round.completed},{"phase_published",phase.published},
      {"baseline_added",round.baseline_added},{"endpoint_eligible",round.endpoint_eligible},{"endpoint_added",round.endpoint_added},
      {"round_total_ns",round.total_ns},{"phase_cancelled",phase.cancelled},{"phase_prepare_ns",phase.prepare_ns},{"phase_total_ns",phase.total_ns},
      {"minimum_attempted",preparation.attempted},{"minimum_prepared",preparation.prepared},{"minimum_cancelled",preparation.cancelled},
      {"minimum_source_nodes",preparation.source_nodes},{"minimum_source_edges",preparation.source_edges},
      {"minimum_mutations",preparation.minimum_mutations},{"minimum_dp_nodes",preparation.dp_nodes},
      {"minimum_dp_edges",preparation.dp_edges},{"minimum_dp_clades",preparation.dp_clades},{"minimum_payload_bytes",preparation.payload_bytes},
      {"minimum_validation_ns",preparation.validation_ns},{"minimum_dp_ns",preparation.dp_ns},{"minimum_total_ns",preparation.total_ns},
      {"minimum_budget_current_bytes",preparation.budget_current_bytes},{"minimum_budget_peak_bytes",preparation.budget_peak_bytes},
      {"minimum_problem",uint64_t(preparation.problem)},{"minimum_problem_offset",preparation.problem_offset},
      {"source_prepare_ns",phase.source_prepare_ns},{"sampling_ns",phase.sampling_ns},
      {"native_source_current_bytes",phase.native_source_current_bytes},{"native_controller_current_bytes",phase.native_controller_current_bytes},
      {"baseline_source_current_bytes",round.baseline_source_current_bytes},{"baseline_controller_current_bytes",round.baseline_controller_current_bytes},
      {"search_source_current_bytes",phase.search_source_current_bytes},{"search_controller_current_bytes",phase.search_controller_current_bytes},
      {"publication_source_current_bytes",phase.publication_source_current_bytes},{"publication_controller_current_bytes",phase.publication_controller_current_bytes},
      {"runtime_workers_requested",runtime.workers_requested},{"runtime_workers_prepared",runtime.workers_used},
      {"runtime_queue_bytes",runtime.queue_bytes},{"runtime_stack_bytes",runtime.stack_bytes},{"runtime_frame_bytes",runtime.frame_bytes},
      {"runtime_scope_bytes",runtime.scope_bytes},{"runtime_control_bytes",runtime.control_bytes},
      {"runtime_aggregate_reserved_bytes",runtime.aggregate_reserved_bytes},{"runtime_owned_live_bytes",runtime.owned_live_bytes},
      {"runtime_owned_peak_upper_bound_bytes",runtime.owned_peak_upper_bound_bytes},{"runtime_allocations",runtime.allocation_count},
      {"runtime_tracked_copy_bytes",runtime.tracked_copy_bytes},{"runtime_planned_bytes",runtime.planned_bytes},
      {"runtime_reserved_bytes",runtime.reserved_bytes},{"runtime_metadata_bytes",runtime.metadata_bytes},
      {"runtime_index_bytes",runtime.index_bytes},{"runtime_virtual_bytes",runtime.virtual_bytes},{"runtime_prepare_ns",runtime.prepare_ns},
      {"sampling_workers_requested",sampling.workers_requested},{"sampling_workers_used",sampling.workers_used},
      {"sampling_submitted",sampling.submitted},{"sampling_succeeded",sampling.succeeded},{"sampling_failed",sampling.failed},
      {"sampling_cancelled",sampling.cancelled},{"sampling_reserved_bytes",sampling.aggregate_reserved_bytes},
      {"sampling_owned_live_bytes",sampling.owned_live_bytes},{"sampling_owned_peak_upper_bound_bytes",sampling.owned_peak_upper_bound_bytes},
      {"sampling_scratch_peak_upper_bound_bytes",sampling.scratch_peak_upper_bound_bytes},{"sampling_allocations",sampling.allocation_count},
      {"sampling_tracked_copy_bytes",sampling.tracked_copy_bytes},{"sampling_planned_bytes",sampling.planned_bytes},
      {"sampling_runtime_reserved_bytes",sampling.reserved_bytes},{"sampling_metadata_bytes",sampling.metadata_bytes},
      {"sampling_index_bytes",sampling.index_bytes},{"sampling_virtual_bytes",sampling.virtual_bytes},
      {"sampling_prepare_ns",sampling.prepare_ns},{"sampling_batch_ns",sampling.batch_ns}
    };
    if (fprintf(output,"spr_feedback_round %s",destination) < 0 ||
        !response_numbers(output,fields,sizeof(fields)/sizeof(*fields),false) ||
        !feedback_batch(output,"baseline",round.baseline_batch) || !feedback_batch(output,"search",phase.search) ||
        !feedback_batch(output,"endpoint",phase.publication) || !feedback_snapshot(output,"snapshot",round.snapshot) ||
        fputc('\n',output) == EOF) return false;
    for (size_t i = 0; i < report.count; ++i)
      if (!feedback_view(output,"spr_feedback_view",destination,round.round,round.generation,i,phase.jobs[i].id,phase.views[i])) return false;
    for (size_t i = 0; i < report.count; ++i) {
      const auto& job = phase.jobs[i]; const auto& descent = job.search; const auto& last = descent.last; const auto& working = job.working;
      const response_number job_fields[]{
        {"round",round.round},{"generation",round.generation},{"index",i},{"id",job.id},
        {"initialized",job.initialized},{"status",uint64_t(job.status)},{"search_status",uint64_t(job.search_status)},
        {"publication_status",uint64_t(job.publication_status)},{"problem",uint64_t(job.problem)},{"problem_offset",job.problem_offset},
        {"descent_attempted",descent.attempted},{"converged",descent.converged},{"epoch_limit_reached",descent.epoch_limit_reached},
        {"cancelled",descent.cancelled},{"score_known",descent.score_known},{"attempted_epochs",descent.attempted_epochs},
        {"completed_epochs",descent.completed_epochs},{"committed_epochs",descent.committed_epochs},
        {"initial_score",descent.initial_score},{"initial_ua_score",descent.initial_ua_score},{"final_score",descent.score},{"final_ua_score",descent.ua_score},
        {"pairs",descent.pairs},{"invalid_pairs",descent.invalid_pairs},{"scored_pairs",descent.scored_pairs},
        {"improving",descent.improving},{"ties",descent.ties},{"worse",descent.worse},{"query_count",descent.query_count},
        {"initial_nodes",descent.initial_nodes},{"initial_edges",descent.initial_edges},
        {"initial_node_slots",descent.initial_node_slots},{"initial_edge_slots",descent.initial_edge_slots},
        {"live_nodes",descent.live_nodes},{"live_edges",descent.live_edges},{"node_slots",descent.node_slots},{"edge_slots",descent.edge_slots},
        {"baseline_ns",descent.baseline_ns},{"scan_ns",descent.scan_ns},{"replay_ns",descent.replay_ns},
        {"topology_validation_ns",descent.validation_ns},{"query_ns",descent.query_ns},{"descent_total_ns",descent.total_ns},
        {"descent_allocations",descent.allocation_delta},{"descent_tracked_copy_bytes",descent.copy_delta},
        {"last_attempted",last.attempted},{"last_baseline_scored",last.baseline_scored},{"last_complete",last.complete},
        {"last_incomplete",last.incomplete},{"last_selected",last.selected},{"last_committed",last.committed},{"last_cancelled",last.cancelled},
        {"last_baseline_score",last.baseline_score},{"last_baseline_ua_score",last.baseline_ua_score},
        {"last_score",last.score},{"last_ua_score",last.ua_score},{"last_best_score",last.best_score},{"last_best_ua_score",last.best_ua_score},
        {"last_best_index",last.best_index},{"last_src",last.src},{"last_dst",last.dst},{"last_lca",last.lca},
        {"last_pairs",last.pairs},{"last_invalid_pairs",last.invalid_pairs},{"last_scored_pairs",last.scored_pairs},
        {"last_improving",last.improving},{"last_ties",last.ties},{"last_worse",last.worse},{"last_query_count",last.query_count},
        {"working_attempted",working.attempted},{"working_applied",working.accepted},{"working_rejected",working.rejected},
        {"working_budget_failures",working.budget_failures},{"working_local_checks",working.local_checks},{"working_ancestor_steps",working.ancestor_steps},
        {"working_live_nodes",working.live_nodes},{"working_live_edges",working.live_edges},
        {"working_node_slots",working.node_slots},{"working_edge_slots",working.edge_slots},
        {"working_planned_additional_node_slots",working.planned_additional_node_slots},
        {"working_inventory_growths",working.inventory_growths},{"working_inventory_copied_bytes",working.inventory_copied_bytes},
        {"working_trial_started",working.trial_started},{"working_trial_committed",working.trial_committed},
        {"working_trial_rolled_back",working.trial_rolled_back},{"working_planned_bytes",working.planned_bytes},
        {"working_reserved_bytes",working.reserved_bytes},{"working_metadata_bytes",working.metadata_bytes},
        {"working_virtual_bytes",working.virtual_bytes},{"working_index_bytes",working.working_index_bytes},
        {"prepare_ns",job.prepare_ns},{"search_ns",job.search_ns},{"publication_ns",job.publication_ns}
      };
      if (fprintf(output,"spr_feedback_job %s",destination) < 0 ||
          !response_numbers(output,job_fields,sizeof(job_fields)/sizeof(*job_fields),false) ||
          !feedback_assignment(output,"baseline",round.baseline[i]) || !feedback_assignment(output,"endpoint",round.endpoint[i]) ||
          fputc('\n',output) == EOF) return false;
    }
  }
  return feedback_owners(output,"spr_feedback_owner",destination,report.count,report.working,report.assigned);
}
bool collect_phase_fields(FILE* output, resident_collect_phase_report const& phase,
    uint64_t baseline_source_current_bytes, uint64_t baseline_controller_current_bytes) noexcept {
  const auto& preparation = phase.preparation; const auto& runtime = phase.runtime; const auto& sampling = phase.sampling;
  const response_number fields[]{
    {"phase_cancelled",phase.cancelled},{"phase_prepare_ns",phase.prepare_ns},{"phase_total_ns",phase.total_ns},
    {"minimum_attempted",preparation.attempted},{"minimum_prepared",preparation.prepared},{"minimum_cancelled",preparation.cancelled},
    {"minimum_source_nodes",preparation.source_nodes},{"minimum_source_edges",preparation.source_edges},
    {"minimum_mutations",preparation.minimum_mutations},{"minimum_dp_nodes",preparation.dp_nodes},
    {"minimum_dp_edges",preparation.dp_edges},{"minimum_dp_clades",preparation.dp_clades},{"minimum_payload_bytes",preparation.payload_bytes},
    {"minimum_validation_ns",preparation.validation_ns},{"minimum_dp_ns",preparation.dp_ns},{"minimum_total_ns",preparation.total_ns},
    {"minimum_budget_current_bytes",preparation.budget_current_bytes},{"minimum_budget_peak_bytes",preparation.budget_peak_bytes},
    {"minimum_problem",uint64_t(preparation.problem)},{"minimum_problem_offset",preparation.problem_offset},
    {"source_prepare_ns",phase.source_prepare_ns},{"sampling_ns",phase.sampling_ns},
    {"native_source_current_bytes",phase.native_source_current_bytes},{"native_controller_current_bytes",phase.native_controller_current_bytes},
    {"baseline_source_current_bytes",baseline_source_current_bytes},{"baseline_controller_current_bytes",baseline_controller_current_bytes},
    {"search_source_current_bytes",phase.search_source_current_bytes},{"search_controller_current_bytes",phase.search_controller_current_bytes},
    {"runtime_workers_requested",runtime.workers_requested},{"runtime_workers_prepared",runtime.workers_used},
    {"runtime_queue_bytes",runtime.queue_bytes},{"runtime_stack_bytes",runtime.stack_bytes},{"runtime_frame_bytes",runtime.frame_bytes},
    {"runtime_scope_bytes",runtime.scope_bytes},{"runtime_control_bytes",runtime.control_bytes},
    {"runtime_aggregate_reserved_bytes",runtime.aggregate_reserved_bytes},{"runtime_owned_live_bytes",runtime.owned_live_bytes},
    {"runtime_owned_peak_upper_bound_bytes",runtime.owned_peak_upper_bound_bytes},{"runtime_allocations",runtime.allocation_count},
    {"runtime_tracked_copy_bytes",runtime.tracked_copy_bytes},{"runtime_planned_bytes",runtime.planned_bytes},
    {"runtime_reserved_bytes",runtime.reserved_bytes},{"runtime_metadata_bytes",runtime.metadata_bytes},
    {"runtime_index_bytes",runtime.index_bytes},{"runtime_virtual_bytes",runtime.virtual_bytes},{"runtime_prepare_ns",runtime.prepare_ns},
    {"sampling_workers_requested",sampling.workers_requested},{"sampling_workers_used",sampling.workers_used},
    {"sampling_submitted",sampling.submitted},{"sampling_succeeded",sampling.succeeded},{"sampling_failed",sampling.failed},
    {"sampling_cancelled",sampling.cancelled},{"sampling_reserved_bytes",sampling.aggregate_reserved_bytes},
    {"sampling_owned_live_bytes",sampling.owned_live_bytes},{"sampling_owned_peak_upper_bound_bytes",sampling.owned_peak_upper_bound_bytes},
    {"sampling_scratch_peak_upper_bound_bytes",sampling.scratch_peak_upper_bound_bytes},{"sampling_allocations",sampling.allocation_count},
    {"sampling_tracked_copy_bytes",sampling.tracked_copy_bytes},{"sampling_planned_bytes",sampling.planned_bytes},
    {"sampling_runtime_reserved_bytes",sampling.reserved_bytes},{"sampling_metadata_bytes",sampling.metadata_bytes},
    {"sampling_index_bytes",sampling.index_bytes},{"sampling_virtual_bytes",sampling.virtual_bytes},
    {"sampling_prepare_ns",sampling.prepare_ns},{"sampling_batch_ns",sampling.batch_ns}
  };
  return response_numbers(output,fields,sizeof(fields)/sizeof(*fields),false);
}
bool collect_job_fields(FILE* output, resident_collect_job_report const& job,
    resident_feedback_assignment const& baseline) noexcept {
  const auto& scan = job.search; const auto& working = job.working;
  const response_number job_fields[]{
    {"initialized",job.initialized},{"status",uint64_t(job.status)},{"search_status",uint64_t(job.search_status)},
    {"publication_status",uint64_t(job.publication_status)},{"problem",uint64_t(job.problem)},{"problem_offset",job.problem_offset},
    {"scan_attempted",scan.attempted},{"baseline_scored",scan.baseline_scored},{"complete",scan.complete},
    {"incomplete",scan.incomplete},{"cancelled",scan.cancelled},{"scan_baseline_score",scan.baseline_score},
    {"scan_baseline_ua_score",scan.baseline_ua_score},{"pairs",scan.pairs},{"invalid_pairs",scan.invalid_pairs},
    {"scored_pairs",scan.scored_pairs},{"profitable_pairs",scan.profitable_pairs},{"ties",scan.ties},{"worse",scan.worse},
    {"query_count",scan.query_count},{"ranked_moves",scan.ranked_moves},
    {"initial_nodes",scan.initial_nodes},{"initial_edges",scan.initial_edges},
    {"initial_node_slots",scan.initial_node_slots},{"initial_edge_slots",scan.initial_edge_slots},
    {"live_nodes",scan.live_nodes},{"live_edges",scan.live_edges},{"node_slots",scan.node_slots},{"edge_slots",scan.edge_slots},
    {"baseline_ns",scan.baseline_ns},{"scan_ns",scan.scan_ns},{"rank_ns",scan.rank_ns},{"query_ns",scan.query_ns},
    {"scan_total_ns",scan.total_ns},{"scan_allocations",scan.allocation_delta},{"scan_tracked_copy_bytes",scan.copy_delta},
    {"working_attempted",working.attempted},{"working_applied",working.accepted},{"working_rejected",working.rejected},
    {"working_budget_failures",working.budget_failures},{"working_local_checks",working.local_checks},{"working_ancestor_steps",working.ancestor_steps},
    {"working_live_nodes",working.live_nodes},{"working_live_edges",working.live_edges},
    {"working_node_slots",working.node_slots},{"working_edge_slots",working.edge_slots},
    {"working_planned_additional_node_slots",working.planned_additional_node_slots},
    {"working_inventory_growths",working.inventory_growths},{"working_inventory_copied_bytes",working.inventory_copied_bytes},
    {"working_trial_started",working.trial_started},{"working_trial_committed",working.trial_committed},
    {"working_trial_rolled_back",working.trial_rolled_back},{"working_planned_bytes",working.planned_bytes},
    {"working_reserved_bytes",working.reserved_bytes},{"working_metadata_bytes",working.metadata_bytes},
    {"working_virtual_bytes",working.virtual_bytes},{"working_index_bytes",working.working_index_bytes},
    {"prepare_ns",job.prepare_ns},{"search_ns",job.search_ns},{"last_publication_ns",job.publication_ns}
  };
  return response_numbers(output,job_fields,sizeof(job_fields)/sizeof(*job_fields),false) &&
    feedback_assignment(output,"baseline",baseline) &&
    write_radius_scoring_fields(output,"",scan.index,job.scoring_budget) && fputc('\n',output) != EOF;
}
bool collect_rank_fields(FILE* output, resident_collect_rank_report const& rank, size_t index) noexcept {
  const response_number rank_fields[]{
    {"rank",index},{"eligible",rank.eligible},{"added",rank.added},
    {"source_current_bytes",rank.source_current_bytes},{"controller_current_bytes",rank.controller_current_bytes}
  };
  return response_numbers(output,rank_fields,sizeof(rank_fields)/sizeof(*rank_fields),false) &&
    feedback_batch(output,"assignment",rank.batch) && fputc('\n',output) != EOF;
}
bool collect_move_fields(FILE* output, resident_collect_rank_job_report const& move) noexcept {
  const auto& selected = move.selected;
  const response_number move_fields[]{
    {"eligible",move.eligible},{"begun",move.begun},{"rolled_back",move.rolled_back},
    {"problem",uint64_t(move.problem)},{"problem_offset",move.problem_offset},
    {"candidate_index",selected.candidate_index},{"src",selected.src},{"dst",selected.dst},{"lca",selected.lca},
    {"score",selected.score},{"ua_score",selected.ua_score},{"begin_ns",move.begin_ns},{"rollback_ns",move.rollback_ns}
  };
  return response_numbers(output,move_fields,sizeof(move_fields)/sizeof(*move_fields),false) &&
    feedback_assignment(output,"assigned",move.assignment) && fputc('\n',output) != EOF;
}
bool collect_response(FILE* output, const char* destination,
    resident_minimum_collect_report const& report) noexcept {
  if (!feedback_summary(output,"spr_min_collect",destination,report,"max_moves",report.max_moves)) return false;
  for (size_t r = 0; r < report.rounds; ++r) {
    const auto& round = report.round[r]; const auto& phase = round.phase;
    const response_number fields[]{
      {"round",round.round},{"generation",round.generation},{"start",phase.start},{"count",phase.count},
      {"attempted",round.attempted},{"completed",round.completed},{"phase_published",phase.published},
      {"baseline_added",round.baseline_added},{"alternatives_added",round.alternatives_added},
      {"round_total_ns",round.total_ns}
    };
    if (fprintf(output,"spr_collect_round %s",destination) < 0 ||
        !response_numbers(output,fields,sizeof(fields)/sizeof(*fields),false) ||
        !collect_phase_fields(output,phase,round.baseline_source_current_bytes,round.baseline_controller_current_bytes) ||
        !feedback_batch(output,"baseline",round.baseline_batch) || !feedback_batch(output,"search",phase.search) ||
        !feedback_snapshot(output,"snapshot",round.snapshot) || fputc('\n',output) == EOF) return false;
    for (size_t i = 0; i < report.count; ++i)
      if (!feedback_view(output,"spr_collect_view",destination,round.round,round.generation,i,phase.jobs[i].id,phase.views[i])) return false;
    for (size_t i = 0; i < report.count; ++i) {
      const auto& job = phase.jobs[i];
      const response_number coordinates[]{
        {"round",round.round},{"generation",round.generation},{"index",i},{"id",job.id}
      };
      if (fprintf(output,"spr_collect_job %s",destination) < 0 ||
          !response_numbers(output,coordinates,sizeof(coordinates)/sizeof(*coordinates),false) ||
          !collect_job_fields(output,job,round.baseline[i])) return false;
    }
    for (size_t k = 0; k < report.max_moves; ++k) {
      const auto& rank = round.rank[k];
      const response_number coordinates[]{
        {"round",round.round},{"generation",round.generation}
      };
      if (fprintf(output,"spr_collect_rank %s",destination) < 0 ||
          !response_numbers(output,coordinates,sizeof(coordinates)/sizeof(*coordinates),false) ||
          !collect_rank_fields(output,rank,k)) return false;
      for (size_t i = 0; i < report.count; ++i) {
        const response_number coordinates[]{
          {"round",round.round},{"generation",round.generation},{"index",i},{"id",phase.jobs[i].id},{"rank",k}
        };
        if (fprintf(output,"spr_collect_move %s",destination) < 0 ||
            !response_numbers(output,coordinates,sizeof(coordinates)/sizeof(*coordinates),false) ||
            !collect_move_fields(output,rank.jobs[i])) return false;
      }
    }
  }
  return feedback_owners(output,"spr_collect_owner",destination,report.count,report.working,report.assigned);
}
int merge_response_summary(FILE* output, char const* label, char const* name,
    object_handle handle, resident_merge_report const& report, bool continued) noexcept {
  const auto& merge = report.merge; const auto& merger = report.merger; const auto& budget = report.output;
  return fprintf(output,
    "%s %s handle=%u:%llu count=%llu added=%llu published=%llu output_nodes=%llu output_edges=%llu output_mutations=%llu output_alleles=%llu reserved_bytes=%llu workers_requested=%u workers_used=%u snapshot_attempted=%u snapshot_complete=%u validated=%u cancelled=%u graphs_added=%llu source_nodes=%llu source_edges=%llu duplicate_nodes=%llu duplicate_edges=%llu add_calls=%llu add_successes=%llu add_failures=%llu projection_edges=%llu projection_mutations=%llu projection_alleles=%llu projection_shared_updates=%llu alternative_scanned_edges=%llu alternative_checks=%llu snapshot_clade_assignments=%llu validated_nodes=%llu validated_edges=%llu initialize_ns=%llu add_attempt_ns=%llu snapshot_ns=%llu validation_ns=%llu total_ns=%llu merger_limit_bytes=%llu merger_current_bytes=%llu merger_peak_bytes=%llu merger_scratch_peak_bytes=%llu merger_allocations=%llu merger_tracked_copy_bytes=%llu output_limit_bytes=%llu output_current_bytes=%llu output_peak_bytes=%llu output_scratch_peak_bytes=%llu output_allocations=%llu output_tracked_copy_bytes=%llu%s",
    label, name, handle.slot, (unsigned long long)handle.generation, (unsigned long long)report.count,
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
    (unsigned long long)budget.allocations, (unsigned long long)budget.tracked_copy_bytes, continued ? "" : "\n");
}
bool prepared_ingestion_rows(FILE* output, const char* label, const char* destination,
    size_t count, size_t unique_sources, const resident_merge_input_report* inputs,
    const uint64_t* input_to_preparation, const resident_prepared_merge_job_report* preparations,
    const merge_prepared_add_report* imports) noexcept {
  for (size_t i = 0; i < count; ++i) {
    const auto& input = inputs[i];
    if (fprintf(output,
        "%s_input %s index=%u source=%u:%llu attempted=%u added=%u problem=%u problem_offset=%llu add_ns=%llu preparation_index=%llu\n",
        label,destination,unsigned(i),input.source.slot,(unsigned long long)input.source.generation,
        unsigned(input.attempted),unsigned(input.added),unsigned(input.problem),
        (unsigned long long)input.problem_offset,(unsigned long long)input.add_ns,
        (unsigned long long)input_to_preparation[i]) < 0) return false;
  }
  for (size_t i = 0; i < unique_sources; ++i) {
    const auto& job = preparations[i]; const auto& native = job.preparation;
    const auto& projection = native.projection_work; const auto& alternative = native.alternative_work;
    const auto& owner = job.memory;
    const response_number fields[]{
      {"attempted",native.attempted},{"prepared",native.prepared},{"cancelled",native.cancelled},
      {"source_nodes",native.source_nodes},{"source_edges",native.source_edges},
      {"alternative_scanned_edges",native.alternative_scanned_edges},{"alternative_checks",native.alternative_checks},
      {"projection_edges",projection.edges},{"projection_mutations",projection.mutation_records},
      {"projection_alleles",projection.allele_values},{"projection_shared_updates",projection.shared_updates},
      {"projection_copied_materializations",projection.copied_materializations},
      {"projection_copied_builds",projection.copied_builds},
      {"alternative_projection_edges",alternative.edges},{"alternative_projection_mutations",alternative.mutation_records},
      {"alternative_projection_alleles",alternative.allele_values},{"alternative_projection_shared_updates",alternative.shared_updates},
      {"alternative_projection_copied_materializations",alternative.copied_materializations},
      {"alternative_projection_copied_builds",alternative.copied_builds},
      {"projection_ns",native.projection_ns},{"alternative_ns",native.alternative_ns},{"total_ns",native.total_ns},
      {"payload_bytes",native.payload_bytes},{"native_budget_current_bytes",native.budget_current_bytes},
      {"native_budget_peak_bytes",native.budget_peak_bytes},{"problem",uint64_t(native.problem)},
      {"problem_offset",native.problem_offset},{"owner_limit_bytes",owner.limit_bytes},
      {"owner_current_bytes",owner.current_bytes},{"owner_peak_bytes",owner.peak_bytes},
      {"owner_scratch_peak_bytes",owner.scratch_peak_bytes},{"owner_allocations",owner.allocations},
      {"owner_tracked_copy_bytes",owner.tracked_copy_bytes}
    };
    if (fprintf(output,"%s_job %s index=%u source=%u:%llu input_index=%llu status=%u",
        label,destination,unsigned(i),job.source.slot,(unsigned long long)job.source.generation,
        (unsigned long long)job.input_index,unsigned(job.status)) < 0 ||
        !response_numbers(output,fields,sizeof(fields)/sizeof(*fields))) return false;
  }
  for (size_t i = 0; i < count; ++i) {
    const auto& native = imports[i]; const auto source = inputs[i].source;
    const response_number fields[]{
      {"attempted",native.attempted},{"added",native.added},{"source_nodes",native.source_nodes},
      {"source_edges",native.source_edges},{"transfer_roots",native.transfer_roots},
      {"transfer_map_bytes",native.transfer_map_bytes},{"transfer_ns",native.transfer_ns},
      {"total_ns",native.total_ns},{"problem",uint64_t(native.problem)},{"problem_offset",native.problem_offset}
    };
    if (fprintf(output,"%s_import %s index=%u source=%u:%llu preparation_index=%llu",
        label,destination,unsigned(i),source.slot,(unsigned long long)source.generation,
        (unsigned long long)input_to_preparation[i]) < 0 ||
        !response_numbers(output,fields,sizeof(fields)/sizeof(*fields))) return false;
  }
  return true;
}
bool prepared_merge_response(FILE* output, const char* destination, object_handle handle,
    resident_prepared_merge_report const& report) noexcept {
  if (merge_response_summary(output,"merge_prepared",destination,handle,report.common,true) < 0) return false;
  const auto& batch = report.batch; const auto& controller = report.controller;
  const response_number summary[]{
    {"unique_sources",report.unique_sources},{"preparation_started",batch.started},
    {"preparation_workers_requested",batch.workers_requested},{"preparation_workers_used",batch.workers_used},
    {"preparation_submitted",batch.submitted},{"preparation_succeeded",batch.succeeded},
    {"preparation_failed",batch.failed},{"preparation_cancelled",batch.cancelled},
    {"preparation_aggregate_reserved_bytes",batch.aggregate_reserved_bytes},{"preparation_total_ns",batch.total_ns},
    {"preparation_source_current_bytes",report.source_current_bytes},
    {"preparation_controller_current_bytes",report.controller_current_bytes},
    {"controller_limit_bytes",controller.limit_bytes},{"controller_current_bytes",controller.current_bytes},
    {"controller_peak_bytes",controller.peak_bytes},{"controller_scratch_peak_bytes",controller.scratch_peak_bytes},
    {"controller_allocations",controller.allocations},{"controller_tracked_copy_bytes",controller.tracked_copy_bytes}
  };
  return response_numbers(output,summary,sizeof(summary)/sizeof(*summary)) &&
    prepared_ingestion_rows(output,"merge_prepared",destination,report.common.count,report.unique_sources,
      report.common.inputs,report.input_to_preparation,report.preparations,report.imports);
}
bool fragment_response_work(FILE* output, fragment_context_batch_report const& fragments,
    bool newline = true) noexcept {
  const auto& work = fragments.work;
  const auto& projection = work.projection;
  // These copied observations are not legacy merge.fragment_* counters.
  const response_number fields[]{
    {"batch_attempted",fragments.attempted},{"batch_complete",fragments.complete},{"batch_count",fragments.count},
    {"batch_stage_attempted",fragments.stage_attempted},{"batch_staged",fragments.staged},
    {"batch_attach_attempted",fragments.attach_attempted},{"batch_attached",fragments.attached},
    {"batch_final_prefix_nodes",fragments.final_prefix_nodes},{"batch_total_ns",fragments.total_ns},
    {"batch_problem",uint64_t(fragments.problem)},{"batch_problem_offset",fragments.problem_offset},
    {"batch_setup_ns",work.setup_ns},{"batch_validation_ns",work.validation_ns},
    {"batch_local_ns",work.local_ns},{"batch_context_ns",work.context_ns},{"batch_statistics_ns",work.statistics_ns},
    {"batch_local_nodes",work.local_nodes},{"batch_internal_edges",work.internal_edges},
    {"batch_context_attachments",work.context_attachments},{"batch_context_node_scans",work.context_node_scans},
    {"batch_context_partition_probes",work.context_partition_probes},{"batch_statistics_leaf_sets",work.statistics_leaf_sets},
    {"batch_projection_edges",projection.edges},{"batch_projection_mutations",projection.mutation_records},
    {"batch_projection_alleles",projection.allele_values},{"batch_projection_shared_updates",projection.shared_updates},
    {"batch_projection_copied_materializations",projection.copied_materializations},
    {"batch_projection_copied_builds",projection.copied_builds}
  };
  return response_numbers(output, fields, sizeof(fields) / sizeof(*fields), newline);
}
bool subdag_response_selection(FILE* output, subdag_selection_report const& subdag,
    bool newline = true) noexcept {
  const auto& alternative = subdag.alternative_projection;
  const response_number fields[]{
    {"subdag_source_edge",subdag.source_edge},{"subdag_source_parent",subdag.source_parent},
    {"subdag_source_root",subdag.source_root},{"subdag_source_nodes",subdag.source_nodes},
    {"subdag_source_edges",subdag.source_edges},{"subdag_selected_nodes",subdag.selected_nodes},
    {"subdag_selected_edges",subdag.selected_edges},{"subdag_selected_leaves",subdag.selected_leaves},
    {"subdag_boundary_entries",subdag.boundary_entries},{"subdag_source_validated",subdag.source_validated},
    {"subdag_selection_complete",subdag.selection_complete},{"subdag_selection_ns",subdag.selection_ns},
    {"subdag_selection_scratch_bytes",subdag.selection_scratch_bytes},{"subdag_source_node_scans",subdag.source_node_scans},
    {"subdag_selection_node_visits",subdag.selection_node_visits},{"subdag_selection_edge_visits",subdag.selection_edge_visits},
    {"subdag_selection_incoming_scans",subdag.selection_incoming_scans},{"subdag_alternative_ns",subdag.alternative_ns},
    {"subdag_alternative_scanned_edges",subdag.alternative_scanned_edges},{"subdag_alternative_checks",subdag.alternative_checks},
    {"subdag_alternative_projection_edges",alternative.edges},
    {"subdag_alternative_projection_mutations",alternative.mutation_records},
    {"subdag_alternative_projection_alleles",alternative.allele_values},
    {"subdag_alternative_projection_shared_updates",alternative.shared_updates},
    {"subdag_alternative_projection_copied_materializations",alternative.copied_materializations},
    {"subdag_alternative_projection_copied_builds",alternative.copied_builds}
  };
  return response_numbers(output, fields, sizeof(fields) / sizeof(*fields), newline);
}
const char* merger_phase_name(merger_phase phase) noexcept {
  switch (phase) {
    case merger_phase::ready: return "ready";
    case merger_phase::staged: return "staged";
    case merger_phase::waiting: return "waiting";
    case merger_phase::failed: return "failed";
  }
  return "invalid";
}
bool merger_response_budget(FILE* output, resident_merge_budget const& budget,
    char const* prefix) noexcept {
  const response_number fields[]{
    {"limit_bytes",budget.limit_bytes},{"current_bytes",budget.current_bytes},
    {"peak_bytes",budget.peak_bytes},{"scratch_peak_bytes",budget.scratch_peak_bytes},
    {"allocations",budget.allocations},{"tracked_copy_bytes",budget.tracked_copy_bytes}
  };
  for (auto const& field : fields)
    if (fprintf(output, " %s_%s=%llu", prefix, field.key, (unsigned long long)field.value) < 0) return false;
  return true;
}
bool merger_response_status(FILE* output, merger_stats const& status, bool newline = true) noexcept {
  if (fprintf(output, " generation=%llu phase=%s", (unsigned long long)status.handle.generation,
      merger_phase_name(status.phase)) < 0) return false;
  const response_number retained[]{
    {"intent_count",status.retained.intent_count},{"matched_intents",status.retained.matched_intents},
    {"reconciled_prefix_nodes",status.retained.reconciled_prefix_nodes},{"dirty",status.retained.dirty},
    {"nodes",status.nodes},{"edges",status.edges}
  };
  if (!response_numbers(output, retained, sizeof(retained) / sizeof(*retained), false) ||
      !merger_response_budget(output, status.merger, "merger")) return false;
  // These three totals are WORKSPACE-global, not this private merger budget.
  const response_number global[]{
    {"workspace_owned_bytes",status.owned_bytes},{"workspace_reserved_bytes",status.reserved_bytes},
    {"workspace_owned_peak_upper_bound_bytes",status.owned_peak_upper_bound_bytes},
    {"problem",uint64_t(status.problem)},{"problem_offset",status.problem_offset}
  };
  return response_numbers(output, global, sizeof(global) / sizeof(*global), newline);
}
bool merger_prepared_add_response(FILE* output, const char* builder,
    resident_merger_prepared_add_report const& report) noexcept {
  const auto& batch = report.batch; const auto& controller = report.controller;
  const auto& cumulative = report.cumulative;
  const auto& projection = cumulative.add_projection_work;
  // Per-call preparation/import observations and retained-owner lifetime work
  // deliberately have different names. Status rows are copies, not new charges.
  const response_number summary[]{
    {"count",report.count},{"added",report.added},{"unique_sources",report.unique_sources},
    {"reserved_bytes",report.reserved_bytes},{"cancelled",report.cancelled},{"total_ns",report.total_ns},
    {"preparation_started",batch.started},{"preparation_workers_requested",batch.workers_requested},
    {"preparation_workers_used",batch.workers_used},{"preparation_submitted",batch.submitted},
    {"preparation_succeeded",batch.succeeded},{"preparation_failed",batch.failed},
    {"preparation_cancelled",batch.cancelled},
    {"preparation_aggregate_reserved_bytes",batch.aggregate_reserved_bytes},{"preparation_total_ns",batch.total_ns},
    {"preparation_source_current_bytes",report.source_current_bytes},
    {"preparation_controller_current_bytes",report.controller_current_bytes},
    {"controller_limit_bytes",controller.limit_bytes},{"controller_current_bytes",controller.current_bytes},
    {"controller_peak_bytes",controller.peak_bytes},{"controller_scratch_peak_bytes",controller.scratch_peak_bytes},
    {"controller_allocations",controller.allocations},{"controller_tracked_copy_bytes",controller.tracked_copy_bytes},
    {"cumulative_graphs_added",cumulative.graphs_added},{"cumulative_source_nodes",cumulative.source_nodes},
    {"cumulative_source_edges",cumulative.source_edges},{"cumulative_duplicate_nodes",cumulative.duplicate_nodes},
    {"cumulative_duplicate_edges",cumulative.duplicate_edges},{"cumulative_add_calls",cumulative.add_calls},
    {"cumulative_add_successes",cumulative.add_successes},{"cumulative_add_failures",cumulative.add_failures},
    {"cumulative_add_attempt_ns",cumulative.add_attempt_ns},{"cumulative_projection_edges",projection.edges},
    {"cumulative_projection_mutations",projection.mutation_records},
    {"cumulative_projection_alleles",projection.allele_values},
    {"cumulative_projection_shared_updates",projection.shared_updates},
    {"cumulative_projection_copied_materializations",projection.copied_materializations},
    {"cumulative_projection_copied_builds",projection.copied_builds},
    {"cumulative_alternative_scanned_edges",cumulative.add_alternative_scanned_edges},
    {"cumulative_alternative_checks",cumulative.add_alternative_checks},
    {"cumulative_snapshot_calls",cumulative.snapshot_calls},{"cumulative_snapshot_failures",cumulative.snapshot_failures},
    {"cumulative_snapshot_clade_assignments",cumulative.snapshot_clade_assignments},
    {"cumulative_snapshot_ns",cumulative.snapshot_ns}
  };
  return fprintf(output,"merger_add_prepared %s",builder) >= 0 &&
    response_numbers(output,summary,sizeof(summary)/sizeof(*summary)) &&
    fprintf(output,"merger_add_prepared_before %s",builder) >= 0 && merger_response_status(output,report.before) &&
    fprintf(output,"merger_add_prepared_after %s",builder) >= 0 && merger_response_status(output,report.after) &&
    prepared_ingestion_rows(output,"merger_add_prepared",builder,report.count,report.unique_sources,
      report.inputs,report.input_to_preparation,report.preparations,report.imports);
}
bool merger_collect_response(FILE* output, const char* builder,
    resident_merger_collect_report const& report,
    radius_spr_collect_acceptance acceptance = radius_spr_collect_acceptance::strict_profitable) noexcept {
  const bool neutral = acceptance == radius_spr_collect_acceptance::nonworsening;
  const char* label = neutral ? "merger_collect_neutral" : "merger_collect";
  const auto& merge = report.merge; const auto& phase = report.phase;
  // Retained-owner histories are cumulative; temporary owner histories below
  // belong to this call only. The status rows are observations, not added charges.
  const response_number summary[]{
    {"builder_generation",report.status.handle.generation},
    {"sample_seed",report.sample_seed},{"start",report.start},{"count",report.count},
    {"radius",report.radius},{"pair_cap",report.pair_cap},{"max_moves",report.max_moves},
    {"reserved_bytes",report.reserved_bytes},{"attempted",report.attempted},{"completed",report.completed},
    {"cancelled",report.cancelled},{"problem",uint64_t(report.problem)},{"problem_offset",report.problem_offset},
    {"total_ns",report.total_ns},{"baseline_added",report.baseline_added},{"alternatives_added",report.alternatives_added},
    {"cumulative_graphs_added",merge.graphs_added},{"cumulative_source_nodes",merge.source_nodes},
    {"cumulative_source_edges",merge.source_edges},{"cumulative_duplicate_nodes",merge.duplicate_nodes},
    {"cumulative_duplicate_edges",merge.duplicate_edges},{"cumulative_add_calls",merge.add_calls},
    {"cumulative_add_successes",merge.add_successes},{"cumulative_add_failures",merge.add_failures},
    {"cumulative_add_attempt_ns",merge.add_attempt_ns},{"cumulative_snapshot_calls",merge.snapshot_calls},
    {"cumulative_snapshot_failures",merge.snapshot_failures},{"cumulative_snapshot_ns",merge.snapshot_ns},
    {"cumulative_projection_edges",merge.add_projection_work.edges},
    {"cumulative_projection_mutations",merge.add_projection_work.mutation_records},
    {"cumulative_projection_alleles",merge.add_projection_work.allele_values},
    {"cumulative_projection_shared_updates",merge.add_projection_work.shared_updates}
  };
  const response_number mode[]{{"selection_mode",uint64_t(acceptance)}};
  if (fprintf(output,"%s %s",label,builder) < 0 ||
      !response_numbers(output,summary,sizeof(summary)/sizeof(*summary),false) ||
      (neutral && !response_numbers(output,mode,sizeof(mode)/sizeof(*mode),false)) ||
      !feedback_snapshot(output,"initial",report.initial) ||
      !feedback_budget(output,"temporary_source",report.source_budget) ||
      !feedback_budget(output,"controller",report.controller) || fputc('\n',output) == EOF ||
      fprintf(output,"%s_before %s",label,builder) < 0 || !merger_response_status(output,report.before) ||
      fprintf(output,"%s_after %s",label,builder) < 0 || !merger_response_status(output,report.status)) return false;
  const response_number coordinates[]{
    {"start",report.start},{"count",report.count}
  };
  if (fprintf(output,"%s_phase %s",label,builder) < 0 ||
      !response_numbers(output,coordinates,sizeof(coordinates)/sizeof(*coordinates),false) ||
      !collect_phase_fields(output,phase,report.baseline_source_current_bytes,report.baseline_controller_current_bytes) ||
      !feedback_batch(output,"baseline",report.baseline_batch) || !feedback_batch(output,"search",phase.search) ||
      fputc('\n',output) == EOF) return false;
  for (size_t i = 0; i < report.count; ++i) {
    const response_number identity[]{{"index",i},{"id",phase.jobs[i].id}};
    if (fprintf(output,"%s_view %s",label,builder) < 0 ||
        !response_numbers(output,identity,sizeof(identity)/sizeof(*identity),false) ||
        !feedback_view_fields(output,phase.views[i])) return false;
  }
  for (size_t i = 0; i < report.count; ++i) {
    const response_number identity[]{{"index",i},{"id",phase.jobs[i].id}};
    if (fprintf(output,"%s_job %s",label,builder) < 0 ||
        !response_numbers(output,identity,sizeof(identity)/sizeof(*identity),false) ||
        !collect_job_fields(output,phase.jobs[i],report.baseline[i])) return false;
  }
  for (size_t k = 0; k < report.max_moves; ++k) {
    const auto& rank = report.rank[k];
    if (fprintf(output,"%s_rank %s",label,builder) < 0 || !collect_rank_fields(output,rank,k)) return false;
    for (size_t i = 0; i < report.count; ++i) {
      const response_number identity[]{{"index",i},{"id",phase.jobs[i].id},{"rank",k}};
      if (fprintf(output,"%s_move %s",label,builder) < 0 ||
          !response_numbers(output,identity,sizeof(identity)/sizeof(*identity),false) ||
          !collect_move_fields(output,rank.jobs[i])) return false;
    }
  }
  return feedback_owners(output,neutral ? "merger_collect_neutral_owner" : "merger_collect_owner",
    builder,report.count,report.working,report.assigned);
}
bool walk_phase_fields(FILE* output, resident_walk_phase_report const& phase,
    uint64_t baseline_source_current_bytes, uint64_t baseline_controller_current_bytes) noexcept {
  const auto& preparation = phase.preparation; const auto& runtime = phase.runtime; const auto& sampling = phase.sampling;
  const response_number fields[]{
    {"start",phase.start},{"count",phase.count},{"phase_cancelled",phase.cancelled},
    {"phase_prepare_ns",phase.prepare_ns},{"phase_total_ns",phase.total_ns},
    {"minimum_attempted",preparation.attempted},{"minimum_prepared",preparation.prepared},{"minimum_cancelled",preparation.cancelled},
    {"minimum_source_nodes",preparation.source_nodes},{"minimum_source_edges",preparation.source_edges},
    {"minimum_mutations",preparation.minimum_mutations},{"minimum_dp_nodes",preparation.dp_nodes},
    {"minimum_dp_edges",preparation.dp_edges},{"minimum_dp_clades",preparation.dp_clades},{"minimum_payload_bytes",preparation.payload_bytes},
    {"minimum_validation_ns",preparation.validation_ns},{"minimum_dp_ns",preparation.dp_ns},{"minimum_total_ns",preparation.total_ns},
    {"minimum_budget_current_bytes",preparation.budget_current_bytes},{"minimum_budget_peak_bytes",preparation.budget_peak_bytes},
    {"minimum_problem",uint64_t(preparation.problem)},{"minimum_problem_offset",preparation.problem_offset},
    {"source_prepare_ns",phase.source_prepare_ns},{"sampling_ns",phase.sampling_ns},
    {"native_source_current_bytes",phase.native_source_current_bytes},{"native_controller_current_bytes",phase.native_controller_current_bytes},
    {"baseline_source_current_bytes",baseline_source_current_bytes},{"baseline_controller_current_bytes",baseline_controller_current_bytes},
    {"search_source_current_bytes",phase.search_source_current_bytes},{"search_controller_current_bytes",phase.search_controller_current_bytes},
    {"publication_source_current_bytes",phase.publication_source_current_bytes},{"publication_controller_current_bytes",phase.publication_controller_current_bytes},
    {"runtime_workers_requested",runtime.workers_requested},{"runtime_workers_prepared",runtime.workers_used},
    {"runtime_queue_bytes",runtime.queue_bytes},{"runtime_stack_bytes",runtime.stack_bytes},{"runtime_frame_bytes",runtime.frame_bytes},
    {"runtime_scope_bytes",runtime.scope_bytes},{"runtime_control_bytes",runtime.control_bytes},
    {"runtime_aggregate_reserved_bytes",runtime.aggregate_reserved_bytes},{"runtime_owned_live_bytes",runtime.owned_live_bytes},
    {"runtime_owned_peak_upper_bound_bytes",runtime.owned_peak_upper_bound_bytes},{"runtime_allocations",runtime.allocation_count},
    {"runtime_tracked_copy_bytes",runtime.tracked_copy_bytes},{"runtime_planned_bytes",runtime.planned_bytes},
    {"runtime_reserved_bytes",runtime.reserved_bytes},{"runtime_metadata_bytes",runtime.metadata_bytes},
    {"runtime_index_bytes",runtime.index_bytes},{"runtime_virtual_bytes",runtime.virtual_bytes},{"runtime_prepare_ns",runtime.prepare_ns},
    {"sampling_workers_requested",sampling.workers_requested},{"sampling_workers_used",sampling.workers_used},
    {"sampling_submitted",sampling.submitted},{"sampling_succeeded",sampling.succeeded},{"sampling_failed",sampling.failed},
    {"sampling_cancelled",sampling.cancelled},{"sampling_reserved_bytes",sampling.aggregate_reserved_bytes},
    {"sampling_owned_live_bytes",sampling.owned_live_bytes},{"sampling_owned_peak_upper_bound_bytes",sampling.owned_peak_upper_bound_bytes},
    {"sampling_scratch_peak_upper_bound_bytes",sampling.scratch_peak_upper_bound_bytes},{"sampling_allocations",sampling.allocation_count},
    {"sampling_tracked_copy_bytes",sampling.tracked_copy_bytes},{"sampling_planned_bytes",sampling.planned_bytes},
    {"sampling_runtime_reserved_bytes",sampling.reserved_bytes},{"sampling_metadata_bytes",sampling.metadata_bytes},
    {"sampling_index_bytes",sampling.index_bytes},{"sampling_virtual_bytes",sampling.virtual_bytes},
    {"sampling_prepare_ns",sampling.prepare_ns},{"sampling_batch_ns",sampling.batch_ns}
  };
  return response_numbers(output,fields,sizeof(fields)/sizeof(*fields),false);
}
bool walk_job_fields(FILE* output, resident_walk_job_report const& job,
    resident_feedback_assignment const& baseline, resident_feedback_assignment const& endpoint) noexcept {
  const auto& walk = job.search; const auto& working = job.working;
  const response_number fields[]{
    {"initialized",job.initialized},{"status",uint64_t(job.status)},{"search_status",uint64_t(job.search_status)},
    {"publication_status",uint64_t(job.publication_status)},{"problem",uint64_t(job.problem)},{"problem_offset",job.problem_offset},
    {"walk_attempted",walk.attempted},{"no_eligible",walk.no_eligible},{"step_limit_reached",walk.step_limit_reached},
    {"cancelled",walk.cancelled},{"score_known",walk.score_known},
    {"attempted_steps",walk.attempted_steps},{"completed_steps",walk.completed_steps},{"accepted_steps",walk.accepted_steps},
    {"profitable_commits",walk.profitable_commits},{"neutral_commits",walk.neutral_commits},
    {"initial_score",walk.initial_score},{"initial_ua_score",walk.initial_ua_score},
    {"final_score",walk.score},{"final_ua_score",walk.ua_score},
    {"pairs",walk.pairs},{"invalid_pairs",walk.invalid_pairs},{"scored_pairs",walk.scored_pairs},
    {"improving",walk.improving},{"ties",walk.ties},{"worse",walk.worse},{"query_count",walk.query_count},
    {"initial_nodes",walk.initial_nodes},{"initial_edges",walk.initial_edges},
    {"initial_node_slots",walk.initial_node_slots},{"initial_edge_slots",walk.initial_edge_slots},
    {"live_nodes",walk.live_nodes},{"live_edges",walk.live_edges},{"node_slots",walk.node_slots},{"edge_slots",walk.edge_slots},
    {"initial_rng_state",walk.initial_rng_state},{"final_rng_state",walk.final_rng_state},{"rng_draws",walk.rng_draws},
    {"baseline_ns",walk.baseline_ns},{"scan_ns",walk.scan_ns},{"selection_ns",walk.selection_ns},{"replay_ns",walk.replay_ns},
    {"topology_validation_ns",walk.validation_ns},{"query_ns",walk.query_ns},{"walk_total_ns",walk.total_ns},
    {"walk_allocations",walk.allocation_delta},{"walk_tracked_copy_bytes",walk.copy_delta},
    {"working_attempted",working.attempted},{"working_applied",working.accepted},{"working_rejected",working.rejected},
    {"working_budget_failures",working.budget_failures},{"working_local_checks",working.local_checks},{"working_ancestor_steps",working.ancestor_steps},
    {"working_live_nodes",working.live_nodes},{"working_live_edges",working.live_edges},
    {"working_node_slots",working.node_slots},{"working_edge_slots",working.edge_slots},
    {"working_planned_additional_node_slots",working.planned_additional_node_slots},
    {"working_inventory_growths",working.inventory_growths},{"working_inventory_copied_bytes",working.inventory_copied_bytes},
    {"working_trial_started",working.trial_started},{"working_trial_committed",working.trial_committed},
    {"working_trial_rolled_back",working.trial_rolled_back},{"working_planned_bytes",working.planned_bytes},
    {"working_reserved_bytes",working.reserved_bytes},{"working_metadata_bytes",working.metadata_bytes},
    {"working_virtual_bytes",working.virtual_bytes},{"working_index_bytes",working.working_index_bytes},
    {"prepare_ns",job.prepare_ns},{"search_ns",job.search_ns},{"publication_ns",job.publication_ns}
  };
  return response_numbers(output,fields,sizeof(fields)/sizeof(*fields),false) &&
    feedback_assignment(output,"baseline",baseline) && feedback_assignment(output,"endpoint",endpoint) &&
    fputc('\n',output) != EOF;
}
bool walk_last_fields(FILE* output, radius_spr_walk_step const& last) noexcept {
  const auto& scan = last.scan; const auto& move = last.move;
  // The unchanged strict scan winner is distinct from the uniform chosen
  // record. A copied LAST step is not a variable-length trajectory journal.
  const response_number fields[]{
    {"attempted",last.attempted},{"completed",last.completed},{"selected",last.selected},
    {"committed",last.committed},{"cancelled",last.cancelled},{"problem",uint64_t(last.problem)},{"problem_offset",last.problem_offset},
    {"eligible",last.eligible},{"chosen_ordinal",last.chosen_ordinal},{"chosen_index",last.chosen_index},
    {"chosen_src",last.src},{"chosen_dst",last.dst},{"chosen_lca",last.lca},
    {"chosen_score",last.chosen_score},{"chosen_ua_score",last.chosen_ua_score},
    {"initial_rng_state",last.initial_rng_state},{"final_rng_state",last.final_rng_state},{"rng_draws",last.rng_draws},
    {"selection_ns",last.selection_ns},{"replay_ns",last.replay_ns},{"topology_validation_ns",last.validation_ns},{"total_ns",last.total_ns},
    {"scan_attempted",scan.attempted},{"scan_baseline_scored",scan.baseline_scored},{"scan_complete",scan.complete},
    {"scan_incomplete",scan.incomplete},{"scan_selected",scan.selected},{"scan_committed",scan.committed},{"scan_cancelled",scan.cancelled},
    {"scan_baseline_score",scan.baseline_score},{"scan_baseline_ua_score",scan.baseline_ua_score},
    {"scan_score",scan.score},{"scan_ua_score",scan.ua_score},{"scan_best_score",scan.best_score},
    {"scan_best_ua_score",scan.best_ua_score},{"scan_best_index",scan.best_index},
    {"scan_src",scan.src},{"scan_dst",scan.dst},{"scan_lca",scan.lca},
    {"scan_pairs",scan.pairs},{"scan_invalid_pairs",scan.invalid_pairs},{"scan_scored_pairs",scan.scored_pairs},
    {"scan_improving",scan.improving},{"scan_ties",scan.ties},{"scan_worse",scan.worse},{"scan_query_count",scan.query_count},
    {"scan_initial_nodes",scan.initial_nodes},{"scan_initial_edges",scan.initial_edges},
    {"scan_initial_node_slots",scan.initial_node_slots},{"scan_initial_edge_slots",scan.initial_edge_slots},
    {"scan_live_nodes",scan.live_nodes},{"scan_live_edges",scan.live_edges},{"scan_node_slots",scan.node_slots},{"scan_edge_slots",scan.edge_slots},
    {"scan_baseline_ns",scan.baseline_ns},{"scan_ns",scan.scan_ns},{"scan_replay_ns",scan.replay_ns},
    {"scan_validation_ns",scan.validation_ns},{"scan_query_ns",scan.query_ns},{"scan_total_ns",scan.total_ns},
    {"scan_allocations",scan.allocation_delta},{"scan_tracked_copy_bytes",scan.copy_delta},
    {"chosen_old_parent",move.old_parent},{"chosen_old_destination_parent",move.old_destination_parent},
    {"chosen_new_parent",move.new_parent},{"chosen_bridge_child",move.bridge_child},
    {"chosen_removed_count",move.removed_count},{"chosen_new_count",move.new_count},{"chosen_suppressed",move.suppressed},
    {"chosen_removed_edge0",move.removed_edges[0]},{"chosen_removed_edge1",move.removed_edges[1]},
    {"chosen_removed_edge2",move.removed_edges[2]},{"chosen_removed_edge3",move.removed_edges[3]},
    {"chosen_new_edge0",move.new_edges[0]},{"chosen_new_edge1",move.new_edges[1]},
    {"chosen_new_edge2",move.new_edges[2]},{"chosen_new_edge3",move.new_edges[3]}
  };
  return response_numbers(output,fields,sizeof(fields)/sizeof(*fields));
}
bool merger_walk_response(FILE* output, const char* builder, resident_merger_walk_report const& report) noexcept {
  if (!report.operation.max_steps || report.operation.max_steps>final_walk_step_capacity) return false;
  const auto& merge = report.merge; const auto& phase = report.phase;
  const response_number summary[]{
    {"builder_generation",report.status.handle.generation},
    {"sample_seed",report.sample_seed},{"move_seed",report.move_seed},{"start",report.start},{"count",report.count},
    {"radius",report.radius},{"pair_cap",report.pair_cap},{"max_steps",report.max_steps},
    {"reserved_bytes",report.reserved_bytes},{"attempted",report.attempted},{"completed",report.completed},
    {"cancelled",report.cancelled},{"problem",uint64_t(report.problem)},{"problem_offset",report.problem_offset},
    {"total_ns",report.total_ns},{"baseline_added",report.baseline_added},
    {"endpoint_eligible",report.endpoint_eligible},{"endpoint_added",report.endpoint_added},
    {"cumulative_graphs_added",merge.graphs_added},{"cumulative_source_nodes",merge.source_nodes},
    {"cumulative_source_edges",merge.source_edges},{"cumulative_duplicate_nodes",merge.duplicate_nodes},
    {"cumulative_duplicate_edges",merge.duplicate_edges},{"cumulative_add_calls",merge.add_calls},
    {"cumulative_add_successes",merge.add_successes},{"cumulative_add_failures",merge.add_failures},
    {"cumulative_add_attempt_ns",merge.add_attempt_ns},{"cumulative_snapshot_calls",merge.snapshot_calls},
    {"cumulative_snapshot_failures",merge.snapshot_failures},{"cumulative_snapshot_ns",merge.snapshot_ns},
    {"cumulative_projection_edges",merge.add_projection_work.edges},
    {"cumulative_projection_mutations",merge.add_projection_work.mutation_records},
    {"cumulative_projection_alleles",merge.add_projection_work.allele_values},
    {"cumulative_projection_shared_updates",merge.add_projection_work.shared_updates}
  };
  if (fprintf(output,"merger_walk_neutral %s",builder) < 0 ||
      !response_numbers(output,summary,sizeof(summary)/sizeof(*summary),false) ||
      !feedback_snapshot(output,"initial",report.initial) ||
      !feedback_budget(output,"temporary_source",report.source_budget) ||
      !feedback_budget(output,"controller",report.controller) || fputc('\n',output) == EOF ||
      fprintf(output,"merger_walk_neutral_before %s",builder) < 0 || !merger_response_status(output,report.before) ||
      fprintf(output,"merger_walk_neutral_after %s",builder) < 0 || !merger_response_status(output,report.status) ||
      fprintf(output,"merger_walk_neutral_phase %s",builder) < 0 ||
      !walk_phase_fields(output,phase,report.baseline_source_current_bytes,report.baseline_controller_current_bytes) ||
      !feedback_batch(output,"baseline",report.baseline_batch) || !feedback_batch(output,"search",phase.search) ||
      !feedback_batch(output,"endpoint",phase.publication) || fputc('\n',output) == EOF) return false;
  for (size_t i = 0; i < report.count; ++i) {
    const response_number identity[]{{"index",i},{"id",phase.jobs[i].id}};
    if (fprintf(output,"merger_walk_neutral_view %s",builder) < 0 ||
        !response_numbers(output,identity,sizeof(identity)/sizeof(*identity),false) ||
        !feedback_view_fields(output,phase.views[i])) return false;
  }
  for (size_t i = 0; i < report.count; ++i) {
    const response_number identity[]{{"index",i},{"id",phase.jobs[i].id}};
    if (fprintf(output,"merger_walk_neutral_job %s",builder) < 0 ||
        !response_numbers(output,identity,sizeof(identity)/sizeof(*identity),false) ||
        !walk_job_fields(output,phase.jobs[i],report.baseline[i],report.endpoint[i])) return false;
  }
  for (size_t i = 0; i < report.count; ++i) {
    const response_number identity[]{{"index",i},{"id",phase.jobs[i].id}};
    if (fprintf(output,"merger_walk_neutral_last %s",builder) < 0 ||
        !response_numbers(output,identity,sizeof(identity)/sizeof(*identity),false) ||
        !walk_last_fields(output,phase.jobs[i].search.last)) return false;
  }
  return feedback_owners(output,"merger_walk_neutral_owner",builder,report.count,report.working,report.assigned);
}
bool merger_response_work(FILE* output, fragment_context_work const& work,
    char const* prefix) noexcept {
  const auto& projection = work.projection;
  const response_number fields[]{
    {"setup_ns",work.setup_ns},{"validation_ns",work.validation_ns},{"local_ns",work.local_ns},
    {"context_ns",work.context_ns},{"statistics_ns",work.statistics_ns},
    {"local_nodes",work.local_nodes},{"internal_edges",work.internal_edges},
    {"context_attachments",work.context_attachments},{"context_node_scans",work.context_node_scans},
    {"context_partition_probes",work.context_partition_probes},{"statistics_leaf_sets",work.statistics_leaf_sets},
    {"projection_edges",projection.edges},{"projection_mutations",projection.mutation_records},
    {"projection_alleles",projection.allele_values},{"projection_shared_updates",projection.shared_updates},
    {"projection_copied_materializations",projection.copied_materializations},
    {"projection_copied_builds",projection.copied_builds}
  };
  for (auto const& field : fields)
    if (fprintf(output, " %s_%s=%llu", prefix, field.key, (unsigned long long)field.value) < 0) return false;
  return true;
}
bool merger_response_publish(FILE* output, char const* label, char const* destination,
    char const* builder, object_handle handle, resident_merger_publish_report const& report,
    bool newline = true) noexcept {
  char result_name[48]{"none"};
  if (report.published) snprintf(result_name, sizeof(result_name), "%u:%llu",
    handle.slot, (unsigned long long)handle.generation);
  if (fprintf(output, "%s %s builder=%s result=%s", label, destination, builder, result_name) < 0 ||
      !merger_response_status(output, report.status, false)) return false;
  const response_number publication[]{
    {"snapshot_attempted",report.snapshot_attempted},{"snapshot_complete",report.snapshot_complete},
    {"validated",report.validated},{"published",report.published},{"cancelled",report.cancelled},
    {"output_nodes",report.output_nodes},{"output_edges",report.output_edges},
    {"output_mutations",report.output_mutations},{"output_alleles",report.output_alleles},
    {"snapshot_ns",report.snapshot_ns},{"validation_ns",report.validation_ns},{"total_ns",report.total_ns},
    {"validated_nodes",report.validation.nodes_checked},{"validated_edges",report.validation.edges_checked}
  };
  if (!response_numbers(output, publication, sizeof(publication) / sizeof(*publication), false) ||
      !merger_response_budget(output, report.output, "output")) return false;
  const auto& reconcile = report.reconciliation;
  const response_number reconciliation[]{
    {"reconcile_attempted",reconcile.attempted},{"waiting",reconcile.waiting},{"ready",reconcile.ready},
    {"reconcile_intent_count",reconcile.intent_count},{"waiting_intents",reconcile.waiting_intents},
    {"first_waiting",reconcile.first_waiting},{"reconcile_prefix_nodes",reconcile.prefix_nodes},
    {"preflight_root_visits",reconcile.preflight_root_visits},{"preflight_node_scans",reconcile.preflight_node_scans},
    {"preflight_partition_probes",reconcile.preflight_partition_probes},{"preflight_matches",reconcile.preflight_matches},
    {"processed_intents",reconcile.processed_intents},{"preflight_ns",reconcile.preflight_ns},
    {"reconcile_total_ns",reconcile.total_ns},{"reconcile_problem",uint64_t(reconcile.problem)},
    {"reconcile_problem_offset",reconcile.problem_offset}
  };
  if (!response_numbers(output, reconciliation, sizeof(reconciliation) / sizeof(*reconciliation), false) ||
      !merger_response_work(output, reconcile.work, "reconcile")) return false;
  return !newline || fputc('\n', output) != EOF;
}
bool merger_response_plan(FILE* output, snapshot_plan_report const& plan) noexcept {
  const response_number fields[]{
    {"plan_attempted",plan.attempted},{"plan_hit",plan.hit},{"plan_built",plan.built},
    {"plan_invalidated",plan.invalidated},{"plan_valid",plan.valid},
    {"plan_source_nodes",plan.source_nodes},{"plan_source_edges",plan.source_edges},
    {"plan_active_edges",plan.active_edges},{"plan_mutations",plan.mutations},
    {"plan_bytes",plan.plan_bytes},{"plan_prepare_ns",plan.prepare_ns},{"plan_total_ns",plan.total_ns},
    {"plan_key_ns",plan.key_ns},{"plan_order_ns",plan.order_ns},{"plan_clade_ns",plan.clade_ns},
    {"plan_edge_sort_ns",plan.edge_sort_ns},{"plan_mutation_count_ns",plan.mutation_count_ns},
    {"plan_emit_ns",plan.emit_ns},{"plan_mutation_write_ns",plan.mutation_write_ns},
    {"plan_transfer_ns",plan.transfer_ns},{"plan_transfer_plan_ns",plan.transfer_plan_ns},
    {"plan_seed_check_ns",plan.seed_check_ns},{"plan_finalize_ns",plan.finalize_ns},
    {"plan_clade_assignments",plan.clade_assignments},{"plan_sort_calls",plan.sort_calls},
    {"plan_mutation_count_edges",plan.mutation_count_edges},{"plan_mutation_write_edges",plan.mutation_write_edges},
    {"plan_transfer_calls",plan.transfer_calls},{"plan_transfer_roots",plan.transfer_roots},
    {"plan_problem",uint64_t(plan.problem)},{"plan_problem_offset",plan.problem_offset}
  };
  return response_numbers(output, fields, sizeof(fields) / sizeof(*fields));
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
    case object_kind::anchored_fragment: return "anchored_fragment";
    case object_kind::imported_tree: return "imported_tree";
    case object_kind::rs_fold: return "rs_fold";
  }
  return "invalid";
}
const char* rs_compatibility_name(rs_compatibility reason) noexcept {
  switch(reason){
    case rs_compatibility::unknown:return "unknown";
    case rs_compatibility::compatible:return "compatible";
    case rs_compatibility::reference_identity:return "reference_identity";
    case rs_compatibility::reference_states:return "reference_states";
    case rs_compatibility::leaf_names:return "leaf_names";
    case rs_compatibility::masks:return "masks";
    case rs_compatibility::policy:return "policy";
  }
  return "invalid";
}
}

struct command_frontend::implementation {
  ckit::graph graph;
  ckit::run_checkpoint checkpoint{};
  uint64_t committed{};
  size_t next_region{};
  parse_status status{parse_status::need_input};
  bool begun{}, consumed{}, failed{}, quit{};
  error failure{};
  char diagnostic[112]{};
  explicit implementation(frontend_options options) noexcept : graph{core_options(options)} {}
  parse_status settled(error& err) noexcept {
    auto next = parse_status::ready;
    for (size_t i = 0; i < graph.region_count(); ++i) {
      const auto region = graph.region(i);
      if (region.state == ckit::availability::error) {
        const auto problem = graph.region_diagnostic(region.handle);
        memcpy(diagnostic, problem.message, sizeof(diagnostic));
        diagnostic[sizeof(diagnostic) - 1] = 0;
        fail(err, errc::malformed, problem.source.begin,
             diagnostic[0] ? diagnostic : "invalid command syntax or arguments");
        return status = parse_status::invalid;
      }
      if (region.state == ckit::availability::need_input) next = parse_status::need_input;
      else if (!graph.fact(region.handle, command_key).present) {
        // Separator-only input is a no-op; genuine missing semantic output is not.
        bool meaningful{};
        for (size_t j = 0; j < region.token_count; ++j) {
          const auto token = graph.region_token(region.handle, j);
          if (token.kind != ckit::token_kind::newline && !text_is(graph.token_text(token), ";")) meaningful = true;
        }
        if (meaningful) { fail(err, errc::malformed, region.source.begin, "command refinement did not complete"); return status = parse_status::invalid; }
      }
    }
    return status = next;
  }
  frontend_refinement snapshot(ckit::run_report const& report) const noexcept {
    frontend_refinement out{status, report.calls, report.rounds, 0, 0, report.paused};
    // run_report's blocked count is populated only after an unpaused settle.
    for (size_t i = 0; i < graph.region_count(); ++i) {
      const auto state = graph.region(i).state;
      out.pending_regions += state == ckit::availability::pending;
      out.blocked_regions += state == ckit::availability::blocked;
    }
    return out;
  }
};
command_frontend::command_frontend(memory_budget& memory, frontend_options options) noexcept : memory_{&memory}, options_{options} {}
command_frontend::~command_frontend() {
  if (impl_) { impl_->~implementation(); memory_->deallocate(impl_); }
}
bool command_frontend::begin(byte_view source, error& err) noexcept {
  if (impl_) { impl_->checkpoint = {}; impl_->status = parse_status::invalid; impl_->begun = false; }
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
  impl_->checkpoint = {};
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
  // Retiring the saved handle does not reset the graph's cumulative work.
  impl_->checkpoint = {};
  const auto report = impl_->graph.run(workers);
  if (!core_success(report.status, err)) return impl_->status = parse_status::invalid;
  return impl_->settled(err);
}
frontend_refinement command_frontend::refine_slice(uint32_t workers,
    uint32_t maximum_rounds, error& err) noexcept {
  if (!impl_ || !impl_->begun) {
    fail(err, errc::malformed, 0, "no command submission");
    return {parse_status::invalid};
  }
  if ((workers != 1 && workers != 4) || !maximum_rounds) {
    fail(err, errc::resource_limit, 0, !maximum_rounds ? "refinement rounds must be positive"
                                                   : "refinement supports one or four workers");
    impl_->status = parse_status::invalid;
    return impl_->snapshot({}); // Invalid arguments preserve a resumable checkpoint.
  }
  ckit::run_checkpoint next{};
  const auto report = impl_->checkpoint
    ? impl_->graph.resume_joined(impl_->checkpoint, workers, maximum_rounds, next)
    : impl_->graph.run_joined(workers, maximum_rounds, next);
  if (!core_success(report.status, err)) {
    impl_->checkpoint = {};
    impl_->status = parse_status::invalid;
    return impl_->snapshot(report);
  }
  impl_->checkpoint = next;
  // A later-owner error can precede an earlier semantic error while paused.
  // Preserve source-ordered diagnostics by classifying only after settlement.
  if (report.paused) impl_->status = parse_status::pending;
  else impl_->settled(err);
  return impl_->snapshot(report);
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
    // Declarations and empty forwarding owners belong to refinement only.
    // They are consumed exactly once without output, effects or command count.
    if (kind == command_kind::constant || kind == command_kind::empty) continue;
    char names[5][64]{}; char path[4096]{};
    auto expected = shape(kind);
    const auto query=kind==command_kind::stats?grammar_detail::object_query(value.words[grammar_detail::object_query_word]):
      grammar_detail::object_query::inventory;
    const bool local_workers=(grammar_detail::rs_locus_search_query(query)||grammar_detail::rs_locus_round_query(query))&&
      value.words[grammar_detail::locus_parallel_count_word]==5;
    const bool part3=query==grammar_detail::object_query::rs_part_joint3||query==grammar_detail::object_query::rs_part_bnb_cached_early3||
      query==grammar_detail::object_query::rs_part_bnb3||query==grammar_detail::object_query::rs_part_bnb_cached3;
    if(query==grammar_detail::object_query::rs_score)expected.numbers=uint8_t(value.words[numeric_count_word]);
    if(query==grammar_detail::object_query::rs_fold||query==grammar_detail::object_query::rs_fold_input||query==grammar_detail::object_query::rs_share||
        query==grammar_detail::object_query::rs_compatible||query==grammar_detail::object_query::rs_optimize||
        query==grammar_detail::object_query::rs_spr_sweep)expected.names=2;
    if(query==grammar_detail::object_query::rs_union)expected.names=3;
    if(query==grammar_detail::object_query::rs_part_bank_carrier){expected.names=2;expected.numbers=0;}
    if(query==grammar_detail::object_query::rs_locus_trajectory||query==grammar_detail::object_query::rs_locus_trajectory_whole){
      expected.names=2;expected.numbers=uint8_t(value.words[numeric_count_word]);}
    if(query==grammar_detail::object_query::rs_locus_search_advance){expected.names=1;expected.numbers=1;}
    if(query==grammar_detail::object_query::rs_locus_search_status||query==grammar_detail::object_query::rs_locus_search_drop){expected.names=1;expected.numbers=0;}
    if(query==grammar_detail::object_query::rs_locus_search_finish){expected.names=2;expected.numbers=0;}
    if(query==grammar_detail::object_query::rs_locus_search_checkpoint){expected.names=1;expected.numbers=0;}
    if(query==grammar_detail::object_query::rs_locus_search_restore){expected.names=2;expected.numbers=0;}
    if(query==grammar_detail::object_query::rs_context)expected.numbers=1;
    if(query==grammar_detail::object_query::rs_context_envelopes){expected.names=2;expected.numbers=3;}
    if(query==grammar_detail::object_query::rs_context_optimize){expected.names=3;expected.numbers=3;}
    if(query==grammar_detail::object_query::rs_spr_descent){expected.names=2;expected.numbers=1;}
    if(query==grammar_detail::object_query::rs_spr_descent_reuse){expected.names=2;expected.numbers=2;}
    if(query==grammar_detail::object_query::rs_spr_begin){expected.names=2;expected.numbers=1;}
    if(query==grammar_detail::object_query::rs_spr_advance){expected.names=1;expected.numbers=1;}
    if(query==grammar_detail::object_query::rs_spr_status||query==grammar_detail::object_query::rs_spr_drop){expected.names=1;expected.numbers=0;}
    if(query==grammar_detail::object_query::rs_spr_finish){expected.names=2;expected.numbers=0;}
    if(query==grammar_detail::object_query::rs_spr_restore){expected.names=2;expected.numbers=0;}
    if(query==grammar_detail::object_query::rs_descent_begin){expected.names=2;expected.numbers=2;}
    if(query==grammar_detail::object_query::rs_descent_advance){expected.names=1;expected.numbers=1;}
    if(query==grammar_detail::object_query::rs_descent_status||query==grammar_detail::object_query::rs_descent_drop){expected.names=1;expected.numbers=0;}
    if(query==grammar_detail::object_query::rs_descent_finish||query==grammar_detail::object_query::rs_descent_restore){expected.names=2;expected.numbers=0;}
    if(query==grammar_detail::object_query::rs_chart_begin_parallel){expected.names=2;expected.numbers=5;}
    if(query==grammar_detail::object_query::rs_chart_advance_parallel){expected.names=1;expected.numbers=2;}
    if(query==grammar_detail::object_query::rs_spr_advance_parallel||
       query==grammar_detail::object_query::rs_descent_advance_parallel){expected.names=1;expected.numbers=2;}
    if(query==grammar_detail::object_query::rs_chart_builder_begin||query==grammar_detail::object_query::rs_chart_builder_search){expected.names=2;expected.numbers=2;}
    if(query==grammar_detail::object_query::rs_chart_builder_add||query==grammar_detail::object_query::rs_chart_builder_restore){expected.names=2;expected.numbers=0;}
    if(query==grammar_detail::object_query::rs_chart_builder_status||query==grammar_detail::object_query::rs_chart_builder_drop||query==grammar_detail::object_query::rs_chart_builder_checkpoint){expected.names=1;expected.numbers=0;}
    if(query==grammar_detail::object_query::rs_chart_begin){expected.names=2;expected.numbers=4;}
    if(query==grammar_detail::object_query::rs_chart_advance){expected.names=1;expected.numbers=1;}
    if(query==grammar_detail::object_query::rs_chart_status||query==grammar_detail::object_query::rs_chart_drop){expected.names=1;expected.numbers=0;}
    if(query==grammar_detail::object_query::rs_chart_finish||query==grammar_detail::object_query::rs_chart_restore){expected.names=2;expected.numbers=0;}
    if(query==grammar_detail::object_query::rs_sampled_round||grammar_detail::rs_locus_search_query(query)||
       grammar_detail::rs_locus_round_query(query)){expected.names=3;expected.numbers=local_workers?5:4;}
    if(query==grammar_detail::object_query::rs_sampled_search){expected.names=2;expected.numbers=5;}
    if(query==grammar_detail::object_query::rs_sampled_search_continue){expected.names=2;expected.numbers=1;}
    if(query==grammar_detail::object_query::rs_locus_spr){expected.names=2;expected.numbers=uint8_t(value.words[numeric_count_word]);}
    if(query==grammar_detail::object_query::rs_scaffold_bounds){expected.names=2;expected.numbers=2;}
    if(query==grammar_detail::object_query::rs_scaffold_optimize){expected.names=2;expected.numbers=3;}
    if(query==grammar_detail::object_query::rs_scaffold_optimize_bnb){expected.names=2;expected.numbers=3;}
    if(query==grammar_detail::object_query::rs_chart_bounds){expected.names=2;expected.numbers=2;}
    if(query==grammar_detail::object_query::rs_chart_prefix_bounds){expected.names=2;expected.numbers=4;}
    if(query==grammar_detail::object_query::rs_chart_prefix_fanout){expected.names=2;expected.numbers=5;}
    if(query==grammar_detail::object_query::rs_chart_optimize){expected.names=2;expected.numbers=4;}
    if(query==grammar_detail::object_query::rs_part_bank_add_chart){expected.names=2;expected.numbers=2;}
    if(query==grammar_detail::object_query::rs_part_bank_accumulate){expected.names=1;expected.numbers=5;}
    if(query==grammar_detail::object_query::rs_part_bank_accumulate_preserving){expected.names=1;expected.numbers=5;}
    if(query==grammar_detail::object_query::rs_part_bank_accumulation_begin){expected.names=1;expected.numbers=4;}
    if(query==grammar_detail::object_query::rs_part_bank_accumulation_next){expected.names=1;expected.numbers=1;}
    if(query==grammar_detail::object_query::rs_part_display){expected.names=4;expected.numbers=3;}
    if(query==grammar_detail::object_query::rs_part_joint||query==grammar_detail::object_query::rs_part_bnb||
       query==grammar_detail::object_query::rs_part_bnb_cached||query==grammar_detail::object_query::rs_part_bnb_cached_early){expected.names=4;expected.numbers=1;}
    if(part3){expected.names=5;expected.numbers=1;}
    const bool bank=grammar_detail::rs_part_bank_query(query);
    if(bank){
      expected.names=query==grammar_detail::object_query::rs_part_bank_stats||query==grammar_detail::object_query::rs_part_bank_retire||
        query==grammar_detail::object_query::rs_part_bank_accumulation_status?1:2;
      expected.numbers=grammar_detail::rs_part_bank_triple_query(query)||query==grammar_detail::object_query::rs_part_bank_round?2:
        grammar_detail::rs_part_bank_begin_query(query)||query==grammar_detail::object_query::rs_part_bank_round_continue||query==grammar_detail::object_query::rs_part_bank_pair||query==grammar_detail::object_query::rs_part_bank_pair_bnb||query==grammar_detail::object_query::rs_part_bank_pair_bnb_cached||query==grammar_detail::object_query::rs_part_bank_pair_bnb_cached_early||query==grammar_detail::object_query::rs_part_bank_add_pair?1:0;
    }
    const auto import_mode=kind==command_kind::load?value.words[15]:0;
    const bool import_fasta=import_mode==uint64_t(grammar_detail::text_import_mode::fasta_newick);
    const bool import_vcf=import_mode==uint64_t(grammar_detail::text_import_mode::vcf);
    if(import_vcf)expected.names=2;
    if (wide_names(kind)) expected.names = uint8_t(value.words[list_name_count_word]);
    const bool reference_rf=(kind==command_kind::sample_min_many || kind==command_kind::merger_publish_trimmed) &&
      grammar_detail::reference_rf_operation(value.words[grammar_detail::record_objective_word]);
    if(reference_rf)expected.names=3;
    if (kind == command_kind::extract_many) expected.numbers = uint8_t(value.words[numeric_count_word]);
    if (kind == command_kind::merger_publish_trimmed && value.words[grammar_detail::record_objective_word])
      expected.numbers = value.words[grammar_detail::record_objective_word]==6?2:
        (value.words[grammar_detail::record_objective_word]==7||value.words[grammar_detail::record_objective_word]==8)?uint8_t(value.words[numeric_count_word]):0;
    if (kind == command_kind::merge_clades) expected.numbers = uint8_t(expected.names - 2);
    if (kind == command_kind::merge_clades_into) expected.numbers = uint8_t(expected.names - 3);
    if (kind == command_kind::merge_subdags_final || kind == command_kind::merge_subdags_final_prepared)
      expected.numbers = uint8_t(expected.names - 2);
    if(grammar_detail::conditional_chart_query(query)){const auto policy=grammar_detail::conditional_chart_command_policy(query);
      expected.names=policy.names;expected.numbers=policy.numbers;}
    if(grammar_detail::local_domain_query(query)){const auto policy=grammar_detail::local_domain_command_policy(query);
      expected.names=policy.names;expected.numbers=policy.numbers;}
    if(expected.names>sizeof(names)/sizeof(*names)){
      fail(err,errc::malformed,region.source.begin,"invalid command object name count");return failed();
    }
    for (size_t i = 0; i < expected.names; ++i){
      const auto span=grammar_detail::local_domain_name_span(query,value,i);
      if(span.begin>span.end||span.end>source.size||span.end-span.begin>=sizeof(names[i])){
        fail(err,errc::malformed,region.source.begin,"invalid command object name range");return failed();
      }
      memcpy(names[i],source.data+span.begin,span.end-span.begin);
    }
    const auto* numbers = value.words + (part3?grammar_detail::part3_numeric_word:(query==grammar_detail::object_query::rs_part_display||
      query==grammar_detail::object_query::rs_part_joint||query==grammar_detail::object_query::rs_part_bnb||
      query==grammar_detail::object_query::rs_part_bnb_cached||query==grammar_detail::object_query::rs_part_bnb_cached_early)?grammar_detail::part_numeric_word:
      (query==grammar_detail::object_query::rs_sampled_round||grammar_detail::rs_locus_search_query(query)||
       grammar_detail::rs_locus_round_query(query))?grammar_detail::sampled_round_numeric_word:
      (query==grammar_detail::object_query::rs_sampled_search||query==grammar_detail::object_query::rs_sampled_search_continue)?grammar_detail::sampled_search_numeric_word:
      reference_rf||query==grammar_detail::object_query::rs_context_optimize?grammar_detail::rf_numeric_word:first_number_word(kind));
    buffer<uint8_t> part_name{*memory_,true},third_name{*memory_,true};
    rs_part_anchor_selector part_anchor{},third_anchor{};bool named_part{},named_third{};
    const bool triple=grammar_detail::rs_part_bank_triple_query(query);
    if(kind==command_kind::stats&&grammar_detail::rs_part_query(query)){
      const auto anchor=impl_->graph.fact(region.handle,grammar_detail::part_anchor_key);
      if((triple?value.words[15]!=2:value.words[15]>1)||anchor.present!=bool(value.words[15])||
          ((query==grammar_detail::object_query::rs_locus_spr||grammar_detail::rs_locus_search_query(query)||
            grammar_detail::rs_locus_round_query(query))&&value.words[15]!=1)){
        fail(err,errc::malformed,region.source.begin,"RS part anchor refinement did not complete");return failed();
      }
      if(anchor.present){
        const auto& a=anchor.value;const auto owner=unpack_owner(a.words[4]);
        bool valid=a.words[0]==value.words[0]&&a.words[1]==uint64_t(query)&&owner==region.handle&&impl_->graph.contains(owner);
        for(size_t i=triple?7:5;i<16;++i)valid=valid&&!a.words[i];
        if(!valid){fail(err,errc::malformed,region.source.begin,"RS part anchor refinement did not complete");return failed();}
        const auto bytes=impl_->graph.bytes(owner);
        valid=valid&&a.words[2]<=a.words[3]&&a.words[3]<=bytes.size;
        if(!valid){fail(err,errc::malformed,region.source.begin,"RS part anchor refinement did not complete");return failed();}
        if(!decode_part_name({bytes.data+size_t(a.words[2]),size_t(a.words[3]-a.words[2])},&part_name,err))return failed();
        memory_->note_copy(part_name.size());
        part_anchor={{part_name.data(),part_name.size()},numbers[0]};named_part=true;
        if(triple){
          if(a.words[5]>a.words[6]||a.words[6]>bytes.size){
            fail(err,errc::malformed,region.source.begin,"RS part triple anchor refinement did not complete");return failed();
          }
          if(!decode_part_name({bytes.data+size_t(a.words[5]),size_t(a.words[6]-a.words[5])},&third_name,err))return failed();
          memory_->note_copy(third_name.size());third_anchor={{third_name.data(),third_name.size()},numbers[1]};named_third=true;
        }
      }
    }
    object_handle handle{}, source_handle{}; object_stats stats{}; run_handle run{}; run_stats run_stats{}; int written{};
    merger_handle cursor_merger{}; resident_merger_random_status_report random_cursor{};
    if (kind==command_kind::merger_optimize_step || kind==command_kind::merger_optimize_status) {
      if (!workspace.lookup_merger(names[0],cursor_merger,err) ||
          !workspace.inspect_merger_random(cursor_merger,random_cursor,err)) return failed();
    }
    if(import_fasta||import_vcf){
      char strings[3][4096]{};const auto count=import_fasta?3u:2u;
      for(unsigned i=0;i<count;++i){const auto word=5+3*i;ckit::fact_value captured{};
        captured.words[path_begin_word]=value.words[word];captured.words[path_end_word]=value.words[word+1];
        captured.words[path_owner_word]=value.words[word+2];
        if(!decode_owned_path(impl_->graph,captured,strings[i],err))return failed();}
      resident_text_import_report report{};
      if(import_fasta){
        if(!workspace.load_fasta_newick(names[0],strings[0],strings[1],strings[2],handle,report,err))return failed();
      }else{
        if(!workspace.lookup(names[1],source_handle,err)||!workspace.apply_vcf_snps(names[0],source_handle,strings[0],
            {reinterpret_cast<const uint8_t*>(strings[1]),strlen(strings[1])},handle,report,err))return failed();
      }
      ++impl_->committed;
      if(output){
        written=fprintf(output,"%s %s handle=%u:%llu",import_fasta?"loaded_fasta":"applied_vcf",names[0],handle.slot,
          static_cast<unsigned long long>(handle.generation));
        const response_number fields[]{
          {"loads",workspace.load_count()},{"load_number",report.load_number},{"input_count",report.input_count},
          {"attempted",report.attempted},{"completed",report.completed},{"published",report.published},
          {"nodes",import_fasta?report.fasta.nodes:report.vcf.nodes},{"edges",import_fasta?report.fasta.edges:report.vcf.edges},
          {"mutations",import_fasta?report.fasta.mutations:report.vcf.mutations},
          {"records",import_fasta?report.fasta.records:report.vcf.records},{"sites",report.fasta.sites},
          {"sample_columns",report.vcf.sample_columns},{"calls",report.vcf.calls},{"reference_calls",report.vcf.reference_calls},
          {"changed_calls",report.vcf.changed_calls},{"changed_leaves",report.vcf.changed_leaves},
          {"output_limit_bytes",report.output_limit_bytes},{"output_current_bytes",report.output_current_bytes},
          {"output_peak_bytes",report.output_peak_bytes},{"output_scratch_peak_bytes",report.output_scratch_peak_bytes},
          {"total_ns",report.total_ns}
        };
        if(written>=0&&(!response_numbers(output,fields,sizeof(fields)/sizeof(*fields))||fputc('\n',output)==EOF))written=-1;
      }
    } else if (kind == command_kind::load) {
      if (!decode_owned_path(impl_->graph, value, path, err) ||
          !workspace.load(names[0], path, handle, err)) return failed();
      ++impl_->committed;
      if (output) written = fprintf(output, "loaded %s handle=%u:%llu loads=%llu\n", names[0], handle.slot, (unsigned long long)handle.generation, (unsigned long long)workspace.load_count());
    } else if (kind==command_kind::stats&&(query==grammar_detail::object_query::rs_fold||query==grammar_detail::object_query::rs_fold_input)) {
      rs_fold_handle fold{};resident_rs_fold_report report{};
      const bool input=query==grammar_detail::object_query::rs_fold_input;
      const auto normalization=input?rs_normalization::input_order_left_comb:rs_normalization::lexical_left_comb;
      if(!workspace.lookup(names[1],source_handle,err)||
          !workspace.create_rs_fold(names[0],source_handle,normalization,{},fold,report,err))return failed();
      ++impl_->committed;
      if(output){
        written=fprintf(output,"%s %s handle=%u:%llu policy=%s status=ready normalization=%s",input?"rs_fold_input":"rs_fold",names[0],fold.slot,
          static_cast<unsigned long long>(fold.generation),input?"fixed_binary":"canonical_left_comb",normalization_name(report.preparation.normalization));
        const auto& result=report.preparation;
        const response_number fields[]{
          {"nodes",result.nodes},{"partitions",result.partitions},{"slots",result.slots},{"alternatives",result.alternatives},
          {"logical_leaves",result.logical_leaves},{"classes",result.classes},
          {"contracted_unaries",result.contracted_unaries},{"condensed_stars",result.condensed_stars},
          {"auxiliary_nodes",result.auxiliary_nodes},{"prepare_work",result.work},
          {"input_order_nodes",result.input_order_nodes},{"input_order_children",result.input_order_children},{"input_order_names",result.input_order_names},
          {"observation_work",result.observations.work},{"observation_entries",result.observations.observation_entries},
          {"observation_row_scan_work",result.observations.row_scan_work},{"observation_pattern_work",result.observations.pattern_work},
          {"observation_row_prepare_work",result.observations.row_prepare_work},{"observation_row_active_entries",result.observations.row_active_entries},
          {"observation_row_state_updates",result.observations.row_state_updates},{"observation_row_sort_comparisons",result.observations.row_sort_comparisons},
          {"observation_row_peak_active",result.observations.row_peak_active},{"observation_row_state_bytes",result.observations.row_state_bytes},
          {"observation_row_active_bytes",result.observations.row_active_bytes},{"observation_row_snapshot_bytes",result.observations.row_snapshot_bytes},
          {"observation_pattern_entries",result.observations.pattern_entries},{"observation_pattern_probes",result.observations.pattern_probes},
          {"observation_pattern_comparisons",result.observations.pattern_comparisons},{"observation_pattern_scratch_bytes",result.observations.pattern_scratch_bytes},
          {"reserved_bytes",report.reserved_bytes},{"output_limit_bytes",report.output.limit_bytes},
          {"output_current_bytes",report.output.current_bytes},{"output_peak_bytes",report.output.peak_bytes},
          {"output_scratch_peak_bytes",report.output.scratch_peak_bytes},{"tracked_copy_bytes",report.output.tracked_copy_bytes},
          {"prepared",result.prepared},{"published",report.published},{"total_ns",report.total_ns}
        };
        if(written>=0&&(!response_numbers(output,fields,sizeof(fields)/sizeof(*fields))||fputc('\n',output)==EOF))written=-1;
      }
    } else if (kind==command_kind::stats&&query==grammar_detail::object_query::rs_fold_stats) {
      rs_fold_handle fold{};rs_fold_metrics report{};
      if(!workspace.lookup_rs_fold(names[0],fold,err)||!workspace.inspect_rs_fold(fold,report,err))return failed();
      ++impl_->committed;
      if(output){
        written=fprintf(output,"rs_fold_stats %s handle=%u:%llu policy=%s status=ready scope=%s normalization=%s",names[0],fold.slot,
          static_cast<unsigned long long>(fold.generation),report.normalization==rs_normalization::lexical_left_comb?"canonical_left_comb":"fixed_binary",
          report.root_union?"root_union":"fixed_display",normalization_name(report.normalization));
        const response_number fields[]{
          {report.root_union?"local_nodes":"nodes",report.nodes},
          {report.root_union?"local_partitions":"partitions",report.partitions},
          {report.root_union?"local_slots":"slots",report.slots},
          {report.root_union?"local_alternatives":"alternatives",report.alternatives},
          {"logical_leaves",report.logical_leaves},{"classes",report.classes},
          {"contracted_unaries",report.contracted_unaries},{"condensed_stars",report.condensed_stars},
          {"auxiliary_nodes",report.auxiliary_nodes},{"prepare_work",report.work},
          {"input_order_nodes",report.input_order_nodes},{"input_order_children",report.input_order_children},{"input_order_names",report.input_order_names},
          {"observation_entries",report.observations.observation_entries},{"prepared",report.prepared}
        };
        if(written>=0&&!response_numbers(output,fields,sizeof(fields)/sizeof(*fields),false))written=-1;
        if(written>=0&&report.root_union){
          const response_number root_fields[]{
            {"root_partitions",report.root_partitions},{"root_slots",report.root_slots},{"root_alternatives",report.root_alternatives},
            {"direct_parents",report.direct_parents},{"parent_depth",report.parent_depth}
          };
          if(!response_numbers(output,root_fields,sizeof(root_fields)/sizeof(*root_fields),false))written=-1;
        }
        if(written>=0&&fputc('\n',output)==EOF)written=-1;
      }
    } else if (kind==command_kind::stats&&query==grammar_detail::object_query::rs_drop) {
      rs_fold_handle fold{};
      if(!workspace.lookup_rs_fold(names[0],fold,err)||!workspace.drop_rs_fold(fold,err))return failed();
      ++impl_->committed;
      if(output)written=fprintf(output,"rs_drop %s handle=%u:%llu retained_objects=%llu loads=%llu workspace_owned_bytes=%llu reserved_bytes=%llu\n",
        names[0],fold.slot,static_cast<unsigned long long>(fold.generation),
        static_cast<unsigned long long>(workspace.object_count()),static_cast<unsigned long long>(workspace.load_count()),
        static_cast<unsigned long long>(workspace.owned_bytes()),static_cast<unsigned long long>(workspace.reserved_bytes()));
    } else if (kind==command_kind::stats&&query==grammar_detail::object_query::rs_part_bank_carrier) {
      rs_part_bank_handle bank{};rs_fold_handle fold{};resident_rs_bank_carrier_report report{};
      if(!workspace.lookup_rs_part_bank(names[1],bank,err)||
          !workspace.share_rs_part_bank_carrier(names[0],bank,fold,report,err))return failed();
      ++impl_->committed;
      if(output){
        written=fprintf(output,"rs_part_bank_carrier %s status=ready handle=%u:%llu",names[0],fold.slot,
          static_cast<unsigned long long>(fold.generation));
        const response_number fields[]{
          {"bank_version",report.bank_version},{"shared",report.shared},{"published",report.published},
          {"backing_references",report.backing_references},{"reserved_bytes",report.reserved_bytes},
          {"cancelled",report.cancelled},{"total_ns",report.total_ns}
        };
        if(written>=0&&(!response_numbers(output,fields,sizeof(fields)/sizeof(*fields),false)||
            !part_bank_response_file_budget(output,report.backing,"backing")||fputc('\n',output)==EOF))written=-1;
      }
    } else if (kind==command_kind::stats&&query==grammar_detail::object_query::rs_share) {
      rs_fold_handle source_fold{},fold{};resident_rs_share_report report{};
      if(!workspace.lookup_rs_fold(names[1],source_fold,err)||
          !workspace.share_rs_fold(names[0],source_fold,fold,report,err))return failed();
      ++impl_->committed;
      if(output){
        written=fprintf(output,"rs_share %s status=ready shared=%u handle=%u:%llu",names[0],unsigned(report.shared),
          fold.slot,static_cast<unsigned long long>(fold.generation));
        const response_number fields[]{
          {"published",report.published},{"backing_references",report.backing_references},
          {"reserved_bytes",report.reserved_bytes},{"backing_limit_bytes",report.backing.limit_bytes},
          {"backing_current_bytes",report.backing.current_bytes},{"backing_peak_bytes",report.backing.peak_bytes},
          {"backing_scratch_peak_bytes",report.backing.scratch_peak_bytes},{"backing_allocations",report.backing.allocations},
          {"backing_tracked_copy_bytes",report.backing.tracked_copy_bytes},{"total_ns",report.total_ns}
        };
        if(written>=0&&(!response_numbers(output,fields,sizeof(fields)/sizeof(*fields))||fputc('\n',output)==EOF))written=-1;
      }
    } else if (kind==command_kind::stats&&query==grammar_detail::object_query::rs_compatible) {
      rs_fold_handle left{},right{};resident_rs_compat_report report{};
      if(!workspace.lookup_rs_fold(names[0],left,err)||!workspace.lookup_rs_fold(names[1],right,err)||
          !workspace.compatible_rs_folds(left,right,{},report,err))return failed();
      ++impl_->committed;
      if(output){
        const auto& result=report.comparison;
        written=fprintf(output,"rs_compatible %s %s status=%s reason=%s",names[0],names[1],
          result.compatible?"compatible":"mismatch",rs_compatibility_name(result.reason));
        const response_number fields[]{
          {"compatible",result.compatible},{"completed",result.completed},{"work",result.work},
          {"names_checked",result.names_checked},{"payload_pairs",result.payload_pairs},{"entries_checked",result.entries_checked},
          {"reference_sites",result.reference_sites},{"reference_identity_bytes",result.reference_identity_bytes},
          {"reserved_bytes",report.reserved_bytes},{"score_limit_bytes",report.score.limit_bytes},
          {"score_current_bytes",report.score.current_bytes},{"score_peak_bytes",report.score.peak_bytes},
          {"score_scratch_peak_bytes",report.score.scratch_peak_bytes},{"score_allocations",report.score.allocations},
          {"score_tracked_copy_bytes",report.score.tracked_copy_bytes},{"total_ns",report.total_ns}
        };
        if(written>=0&&(!response_numbers(output,fields,sizeof(fields)/sizeof(*fields))||fputc('\n',output)==EOF))written=-1;
      }
    } else if (kind==command_kind::stats&&query==grammar_detail::object_query::rs_union) {
      rs_fold_handle left{},right{},fold{};resident_rs_union_report report{};
      if(!workspace.lookup_rs_fold(names[1],left,err)||!workspace.lookup_rs_fold(names[2],right,err)||
          !workspace.union_rs_folds(names[0],left,right,{},fold,report,err))return failed();
      ++impl_->committed;
      if(output){
        written=fprintf(output,"rs_union %s status=ready scope=root handle=%u:%llu",names[0],fold.slot,
          static_cast<unsigned long long>(fold.generation));
        const auto& result=report.preparation;
        const response_number fields[]{
          {"work",result.work},{"local_nodes",result.local_nodes},{"local_partitions",result.local_partitions},
          {"local_slots",result.local_slots},{"local_alternatives",result.local_alternatives},
          {"root_partitions",result.root_partitions},{"root_slots",result.root_slots},{"root_alternatives",result.root_alternatives},
          {"direct_parents",result.direct_parents},{"parent_depth",result.parent_depth},
          {"prepared",result.prepared},{"shared_fast_path",result.shared_fast_path},
          {"compatible",result.compatibility.compatible},{"compatibility_completed",result.compatibility.completed},
          {"compatibility_work",result.compatibility.work},{"reserved_bytes",report.reserved_bytes},
          {"output_limit_bytes",report.output.limit_bytes},{"output_current_bytes",report.output.current_bytes},
          {"output_peak_bytes",report.output.peak_bytes},{"output_scratch_peak_bytes",report.output.scratch_peak_bytes},
          {"output_allocations",report.output.allocations},{"output_tracked_copy_bytes",report.output.tracked_copy_bytes},
          {"query_limit_bytes",report.query.limit_bytes},{"query_current_bytes",report.query.current_bytes},
          {"query_peak_bytes",report.query.peak_bytes},{"query_scratch_peak_bytes",report.query.scratch_peak_bytes},
          {"query_allocations",report.query.allocations},{"query_tracked_copy_bytes",report.query.tracked_copy_bytes},
          {"published",report.published},{"total_ns",report.total_ns}
        };
        if(written>=0&&(!response_numbers(output,fields,sizeof(fields)/sizeof(*fields))||fputc('\n',output)==EOF))written=-1;
      }
    } else if (kind == command_kind::stats&&query==grammar_detail::object_query::rs_score) {
      resident_rs_score_report report{};
      const bool explicit_work=value.words[numeric_count_word]==1;rs_limits limits{};
      if(explicit_work)limits.max_work=value.words[numeric_word];
      error lookup_error{};
      if(workspace.lookup(names[0],handle,lookup_error)){
        if(!workspace.rs_score(handle,limits,report,err))return failed();
      }else{
        if(lookup_error.code!=errc::unsupported){err=lookup_error;return failed();}
        rs_fold_handle fold{};
        if(!workspace.lookup_rs_fold(names[0],fold,err)||!workspace.rs_score(fold,limits,report,err))return failed();
      }
      ++impl_->committed;
      if(output){
        const auto& result=report.scoring;
        const auto* policy=resolution_name(result.resolution);
        written=fprintf(output,"rs_score %s policy=%s status=complete",names[0],policy);
        if(written>=0&&result.resolution!=rs_resolution::native_multiway&&
           fprintf(output," normalization=%s",normalization_name(report.normalization))<0)written=-1;
        const response_number fields[]{
          {"total",result.score},{"ua",result.ua_score},{"logical_leaves",result.logical_leaves},
          {"physical_leaves",result.physical_leaves},{"payloads",result.payloads},{"sites",result.sites},
          {"classes",result.classes},{"observation_entries",result.observation_entries},
          {"prepare_work",report.preparation.work},{"score_work",result.work},
          {"reserved_bytes",report.reserved_bytes},{"score_limit_bytes",report.score.limit_bytes},
          {"score_current_bytes",report.score.current_bytes},{"score_peak_bytes",report.score.peak_bytes},
          {"score_scratch_peak_bytes",report.score.scratch_peak_bytes},{"tracked_copy_bytes",report.score.tracked_copy_bytes},
          {"completed",report.completed},{"total_ns",report.total_ns}
        };
        if(written>=0&&!response_numbers(output,fields,sizeof(fields)/sizeof(*fields),!explicit_work))written=-1;
        if(written>=0&&explicit_work){
          const response_number work_fields[]{{"requested_work",report.requested_work},{"effective_work",report.effective_work}};
          if(!response_numbers(output,work_fields,sizeof(work_fields)/sizeof(*work_fields),false))written=-1;
        }
        if(written>=0&&fputc('\n',output)==EOF)written=-1;
      }
    } else if (kind==command_kind::stats&&query==grammar_detail::object_query::rs_envelopes) {
      rs_fold_handle fold{};resident_rs_envelopes_report report{};
      if(!workspace.lookup_rs_fold(names[0],fold,err)||!workspace.rs_envelopes(fold,{},report,err))return failed();
      ++impl_->committed;
      if(output){
        written=fprintf(output,"rs_envelopes %s status=complete scope=full_grammar_per_class_relaxation",names[0]);
        const auto& result=report.analysis;
        const response_number fields[]{
          {"relaxed_total",result.relaxed_total},{"inside_relaxation",result.inside_relaxation},
          {"reference_closure_adjustment",result.reference_closure_adjustment},
          {"classes",result.classes},{"classes_completed",result.classes_completed},{"sites",result.sites},
          {"logical_leaves",result.logical_leaves},{"reachable_forms",result.reachable_forms},
          {"partitions",result.partitions},{"slots",result.slots},{"alternatives",result.alternatives},
          {"work",result.work},{"tiles",result.tiles},{"max_tile_classes",result.max_tile_classes},
          {"node_class_cells",result.node_class_cells},{"memo_hits",result.memo_hits},{"memo_probes",result.memo_probes},
          {"reserved_bytes",report.reserved_bytes},{"query_limit_bytes",report.query.limit_bytes},
          {"query_current_bytes",report.query.current_bytes},{"query_peak_bytes",report.query.peak_bytes},
          {"query_scratch_peak_bytes",report.query.scratch_peak_bytes},{"query_allocations",report.query.allocations},
          {"query_tracked_copy_bytes",report.query.tracked_copy_bytes},{"completed",report.completed},{"total_ns",report.total_ns}
        };
        if(written>=0&&(!response_numbers(output,fields,sizeof(fields)/sizeof(*fields),false)||fputc('\n',output)==EOF))written=-1;
      }
    } else if (kind==command_kind::stats&&query==grammar_detail::object_query::rs_context) {
      rs_fold_handle fold{};resident_rs_context_report report{};
      if(!workspace.lookup_rs_fold(names[0],fold,err)||!workspace.rs_context(fold,numbers[0],{},report,err))return failed();
      ++impl_->committed;
      if(output){
        written=fprintf(output,"rs_context %s status=complete scope=fixed_carrier_context cut_domain=local_fold_node",names[0]);
        const auto& result=report.preparation;
        const response_number fields[]{
          {"identity_total",result.identity_total},{"baseline_total",result.baseline_total},{"baseline_ua",result.baseline_ua},
          {"cut",result.cut},{"parent",result.parent},{"root_cut",result.root_cut},
          {"part_leaves",result.part_leaves},{"carrier_forms",result.carrier_forms},
          {"classes",result.classes},{"classes_completed",result.classes_completed},{"sites",result.sites},
          {"logical_leaves",result.logical_leaves},{"outside_excludes_part",1},{"outside_excludes_edge",1},{"incoming_includes_edge",1},
          {"work",result.work},{"tiles",result.tiles},{"max_tile_classes",result.max_tile_classes},
          {"node_class_cells",result.node_class_cells},{"outside_steps",result.outside_steps},{"prepared",result.prepared},
          {"reserved_bytes",report.reserved_bytes},{"output_limit_bytes",report.output.limit_bytes},
          {"output_current_bytes",report.output.current_bytes},{"output_peak_bytes",report.output.peak_bytes},
          {"output_scratch_peak_bytes",report.output.scratch_peak_bytes},{"output_allocations",report.output.allocations},
          {"output_tracked_copy_bytes",report.output.tracked_copy_bytes},{"query_limit_bytes",report.query.limit_bytes},
          {"query_current_bytes",report.query.current_bytes},{"query_peak_bytes",report.query.peak_bytes},
          {"query_scratch_peak_bytes",report.query.scratch_peak_bytes},{"query_allocations",report.query.allocations},
          {"query_tracked_copy_bytes",report.query.tracked_copy_bytes},{"completed",report.completed},{"total_ns",report.total_ns}
        };
        if(written>=0&&(!response_numbers(output,fields,sizeof(fields)/sizeof(*fields),false)||fputc('\n',output)==EOF))written=-1;
      }
    } else if (kind==command_kind::stats&&query==grammar_detail::object_query::rs_context_envelopes) {
      rs_fold_handle carrier{},grammar{};resident_rs_context_envelopes_report report{};
      if(!workspace.lookup_rs_fold(names[0],carrier,err)||!workspace.lookup_rs_fold(names[1],grammar,err)||
          !workspace.rs_context_envelopes(carrier,numbers[0],grammar,numbers[1],numbers[2],{},report,err))return failed();
      ++impl_->committed;
      if(output){
        written=fprintf(output,"rs_context_envelopes %s %s status=complete scope=context_per_class_relaxation domain=selected_root_slot",names[0],names[1]);
        const auto& result=report.analysis;
        const response_number fields[]{
          {"contextual_relaxation",result.contextual_relaxation},{"inside_relaxation",result.inside_relaxation},
          {"context_adjustment",result.context_adjustment},{"cut",report.cut},
          {"root_partition",result.root_partition},{"root_slot",result.root_slot},{"listed_alternatives",result.listed_alternatives},
          {"part_leaves",result.part_leaves},{"classes",result.classes},{"classes_completed",result.classes_completed},
          {"sites",result.sites},{"logical_leaves",result.logical_leaves},{"reachable_forms",result.reachable_forms},
          {"partitions",result.partitions},{"slots",result.slots},{"alternatives",result.alternatives},
          {"work",report.work},{"preparation_work",report.preparation.work},{"analysis_work",result.work},
          {"tiles",result.tiles},{"max_tile_classes",result.max_tile_classes},{"node_class_cells",result.node_class_cells},
          {"memo_hits",result.memo_hits},{"memo_probes",result.memo_probes},{"compatible",result.compatibility.compatible},
          {"compatibility_completed",result.compatibility.completed},{"rows_retained",result.rows_retained},
          {"reserved_bytes",report.reserved_bytes},{"output_limit_bytes",report.output.limit_bytes},
          {"output_current_bytes",report.output.current_bytes},{"output_peak_bytes",report.output.peak_bytes},
          {"output_scratch_peak_bytes",report.output.scratch_peak_bytes},{"output_allocations",report.output.allocations},
          {"output_tracked_copy_bytes",report.output.tracked_copy_bytes},{"query_limit_bytes",report.query.limit_bytes},
          {"query_current_bytes",report.query.current_bytes},{"query_peak_bytes",report.query.peak_bytes},
          {"query_scratch_peak_bytes",report.query.scratch_peak_bytes},{"query_allocations",report.query.allocations},
          {"query_tracked_copy_bytes",report.query.tracked_copy_bytes},{"completed",report.completed},{"total_ns",report.total_ns}
        };
        if(written>=0&&(!response_numbers(output,fields,sizeof(fields)/sizeof(*fields),false)||fputc('\n',output)==EOF))written=-1;
      }
    } else if (kind==command_kind::stats&&query==grammar_detail::object_query::rs_scaffold_bounds) {
      rs_part_bank_handle bank{};rs_fold_handle fold{};resident_rs_scaffold_report report{};rs_scaffold_trace trace{*memory_};
      rs_context_limits limits{};limits.work.max_work=__UINT64_MAX__;
      if(!workspace.lookup_rs_part_bank(names[1],bank,err))return failed();
      const auto outcome=workspace.create_rs_scaffold_bounds(names[0],bank,numbers[0],numbers[1],limits,fold,report,err,&trace);
      if(outcome==rs_scaffold_outcome::unavailable)return failed();
      ++impl_->committed;
      if(output&&!scaffold_response(output,names[0],report,trace))written=-1;
    } else if (kind==command_kind::stats&&(query==grammar_detail::object_query::rs_scaffold_optimize||
        query==grammar_detail::object_query::rs_scaffold_optimize_bnb)) {
      rs_part_bank_handle bank{};rs_fold_handle fold{};resident_rs_scaffold_optimize_report report{};rs_scaffold_trace trace{*memory_};
      rs_context_limits limits{};limits.work.max_work=__UINT64_MAX__;
      if(!workspace.lookup_rs_part_bank(names[1],bank,err))return failed();
      const auto mode=query==grammar_detail::object_query::rs_scaffold_optimize_bnb?
        rs_scaffold_search_mode::prefix_bnb:rs_scaffold_search_mode::exhaustive;
      const auto outcome=workspace.create_rs_scaffold_optimize(names[0],bank,numbers[0],numbers[1],numbers[2],mode,limits,fold,report,err,&trace);
      if(outcome==rs_scaffold_outcome::unavailable)return failed();
      ++impl_->committed;
      if(output&&!scaffold_optimize_response(output,names[0],report,trace))written=-1;
    } else if (kind==command_kind::stats&&query==grammar_detail::object_query::rs_chart_bounds) {
      rs_part_bank_handle bank{};rs_fold_handle fold{};resident_rs_chart_report report{};rs_chart_trace trace{*memory_};
      rs_context_limits limits{};limits.work.max_work=__UINT64_MAX__;
      if(!workspace.lookup_rs_part_bank(names[1],bank,err))return failed();
      const auto outcome=workspace.create_rs_chart_bounds(names[0],bank,numbers[0],numbers[1],limits,fold,report,err,&trace);
      if(outcome==rs_scaffold_outcome::unavailable)return failed();
      ++impl_->committed;
      if(output&&!chart_response(output,names[0],report,trace))written=-1;
    } else if (kind==command_kind::stats&&query==grammar_detail::object_query::rs_chart_prefix_bounds) {
      rs_part_bank_handle bank{};rs_fold_handle fold{};resident_rs_chart_prefix_report report{};rs_chart_prefix_trace trace{*memory_};
      rs_context_limits limits{};limits.work.max_work=__UINT64_MAX__;
      if(!workspace.lookup_rs_part_bank(names[1],bank,err))return failed();
      const auto outcome=workspace.create_rs_chart_prefix_bounds(names[0],bank,numbers[0],numbers[1],numbers[2],numbers[3],limits,fold,report,err,&trace);
      if(outcome==rs_scaffold_outcome::unavailable)return failed();
      ++impl_->committed;
      if(output&&!chart_prefix_response(output,names[0],report,trace))written=-1;
    } else if (kind==command_kind::stats&&query==grammar_detail::object_query::rs_chart_optimize) {
      rs_part_bank_handle bank{};rs_fold_handle fold{};resident_rs_chart_optimize_report report{};rs_chart_optimize_trace trace{*memory_};
      rs_context_limits limits{};limits.work.max_work=__UINT64_MAX__;
      if(!workspace.lookup_rs_part_bank(names[1],bank,err))return failed();
      const auto outcome=workspace.create_rs_chart_optimize(names[0],bank,numbers[0],numbers[1],numbers[2],numbers[3],limits,fold,report,err,&trace);
      if(outcome==rs_scaffold_outcome::unavailable)return failed();
      ++impl_->committed;
      if(output&&!chart_optimize_response(output,names[0],report,trace))written=-1;
    } else if (kind==command_kind::stats&&query==grammar_detail::object_query::rs_chart_prefix_fanout) {
      rs_part_bank_handle bank{};rs_fold_handle fold{};resident_rs_chart_fanout_report report{};rs_chart_fanout_trace trace{*memory_};
      rs_context_limits limits{};limits.work.max_work=__UINT64_MAX__;
      if(!workspace.lookup_rs_part_bank(names[1],bank,err))return failed();
      const auto outcome=workspace.create_rs_chart_prefix_fanout(names[0],bank,numbers[0],numbers[1],numbers[2],numbers[3],numbers[4],limits,fold,report,err,&trace);
      if(outcome==rs_scaffold_outcome::unavailable)return failed();
      ++impl_->committed;
      if(output&&!chart_fanout_response(output,names[0],report,trace))written=-1;
    } else if(kind==command_kind::stats&&grammar_detail::local_domain_query(query)){
      using q=grammar_detail::object_query;const auto* verb=grammar_detail::local_domain_command_name(query);
      const auto policy=grammar_detail::local_domain_command_policy(query);
      rs_local_domain_handle handle{};resident_rs_local_domain_report report{};
      const bool refinement_literal=query==q::rs_local_domain_fork||query==q::rs_local_domain_refine||
        grammar_detail::local_preparation_query(query);
      ckit::text_view choice_text{};
      if(refinement_literal){const auto owner=unpack_owner(value.words[15]);
        if(!owner||!(owner==region.handle)||!impl_->graph.contains(owner)){
          fail(err,errc::malformed,0,"local refinement literal needs its exact current command owner");return failed();}
        const auto bytes=impl_->graph.bytes(owner);const auto packed=value.words[3];
        const auto begin=uint64_t(uint32_t(packed)),length=uint64_t(uint32_t(packed>>32));uint64_t end{};
        if(!checked_add(begin,length,end)||end>bytes.size){
          fail(err,errc::malformed,0,"local refinement literal range is invalid");return failed();}
        choice_text={bytes.data+size_t(begin),size_t(length)};
        if(query==q::rs_local_domain_fork&&!decode_path(choice_text,path,err,false))return failed();
      }else if(policy.strings&&!grammar_detail::local_experiment_query(query)){const auto owner=unpack_owner(value.words[8]);
        if(!owner||!impl_->graph.contains(owner)){fail(err,errc::malformed,0,"invalid local domain path owner");return failed();}
        const auto bytes=impl_->graph.bytes(owner);const auto begin=value.words[9],end=value.words[10];
        if(begin>end||end>bytes.size||!decode_path({bytes.data+size_t(begin),size_t(end-begin)},path,err,false))return failed();
      }
      if((query>=q::rs_local_prepare&&query<=q::rs_local_refine_prepared_status)||query==q::rs_local_prepare_first||
          query==q::rs_local_refine_next_cuts){
        if(!workspace.lookup_rs_local_domain(names[0],handle,err))return failed();
        resident_rs_local_prepared_report prepared{};bool completed{};
        auto outcome=rs_local_refinement_outcome::unavailable;
        if(grammar_detail::local_preparation_query(query)){
          rs_local_prepared_start starts[8]{};size_t count{};
          if(!local_prepared_starts(choice_text,starts,count,err))return failed();
          rs_local_prepared_limits limits{};limits.max_neighborhoods=numbers[2];limits.max_spr_escapes=numbers[3];
          limits.retain=numbers[4];limits.kernel.work.max_work=numbers[5];
          if(query==q::rs_local_prepare_first)limits.spr_policy=rs_local_prepared_spr_policy::first_improving_cut;
          completed=workspace.begin_rs_local_prepared_refinement(handle,numbers[0],numbers[1],starts,count,limits,prepared,err);
          if(completed)outcome=rs_local_refinement_outcome::retained_incomplete;
        }else if(query==q::rs_local_refine_next||query==q::rs_local_refine_next_cuts){
          const bool sliced=query==q::rs_local_refine_next_cuts;
          rs_context_limits limits{};limits.work.max_work=numbers[sliced?3:2];limits.tile_classes=64;
          const rs_local_prepared_quantum quantum{numbers[1],sliced?numbers[2]:0};
          outcome=workspace.advance_rs_local_prepared_refinement(handle,numbers[0],quantum,limits,prepared,err);
          completed=outcome!=rs_local_refinement_outcome::unavailable;
        }else if(query==q::rs_local_refine_publish){
          rs_context_limits limits{};limits.work.max_work=numbers[1];limits.tile_classes=64;
          outcome=workspace.publish_rs_local_prepared_refinement(handle,numbers[0],limits,prepared,err);
          completed=outcome!=rs_local_refinement_outcome::unavailable;
        }else if(query==q::rs_local_refine_discard){
          completed=workspace.discard_rs_local_prepared_refinement(handle,prepared,err);
          if(completed)outcome=rs_local_refinement_outcome::complete;
        }else{
          completed=workspace.inspect_rs_local_prepared_refinement(handle,prepared,err);
          if(completed)outcome=prepared.prepared.completed?rs_local_refinement_outcome::complete:rs_local_refinement_outcome::retained_incomplete;
        }
        if(output&&!local_prepared_response(output,verb,names[0],prepared,err,outcome))written=-1;
        if(!completed)return failed();
        ++impl_->committed;
      }else if(query==q::rs_local_domain_enrich||query==q::rs_local_domain_enrich_status||
          query==q::rs_local_domain_enrich_begin||query==q::rs_local_domain_enrich_part||query==q::rs_local_domain_enrich_end){
        if(!workspace.lookup_rs_local_domain(names[0],handle,err))return failed();
        resident_rs_local_enrichment_report enriched{};rs_local_enrichment_summary summary{};bool completed{};
        if(query==q::rs_local_domain_enrich||query==q::rs_local_domain_enrich_part){
          rs_local_enrichment_limits limits{};limits.radius=numbers[2];limits.pair_cap=numbers[3];
          limits.neutral=numbers[4];limits.improving=numbers[5];limits.kernel.work.max_work=numbers[6];
          limits.ordinary.max_node_site_work=numbers[6];
          if(query==q::rs_local_domain_enrich){object_handle source{};
            if(!workspace.lookup(names[1],source,err))return failed();
            completed=workspace.enrich_rs_local_domain(handle,source,numbers[0],numbers[1],limits,enriched,err);
          }else completed=workspace.enrich_prepared_rs_local_domain(handle,numbers[0],numbers[1],limits,enriched,err);
          summary=enriched.enrichment.summary;
        }else if(query==q::rs_local_domain_enrich_begin){object_handle source{};
          if(!workspace.lookup(names[1],source,err))return failed();
          rs_local_enrichment_limits limits{};limits.kernel.work.max_work=numbers[1];limits.ordinary.max_node_site_work=numbers[1];
          completed=workspace.begin_rs_local_enrichment(handle,source,numbers[0],limits,enriched,err);
          summary=enriched.enrichment.summary;
        }else if(query==q::rs_local_domain_enrich_end){
          completed=workspace.end_rs_local_enrichment(handle,numbers[0],enriched,err);
          summary=enriched.enrichment.summary;
        }else completed=workspace.inspect_rs_local_enrichment(handle,summary,err);
        if(output&&!local_enrichment_response(output,verb,names[0],summary,
            query==q::rs_local_domain_enrich_status?nullptr:&enriched))written=-1;
        if(!completed)return failed();
        ++impl_->committed;
      }else if(query==q::rs_local_domain_sweep){
        if(!workspace.lookup_rs_local_domain(names[0],handle,err))return failed();
        rs_local_rich_sweep_limits limits{};limits.pool_per_port=numbers[1];limits.max_sweeps=numbers[2];
        limits.kernel.work.max_work=numbers[3];resident_rs_local_rich_sweep_report swept{};
        const auto outcome=workspace.sweep_rs_local_domain(handle,numbers[0],limits,swept,err);
        if(output&&!local_rich_sweep_response(output,names[0],outcome,swept,err))written=-1;
        if(outcome==rs_scaffold_outcome::unavailable)return failed();
        ++impl_->committed;
      }else if(query==q::rs_local_domain_continue){
        if(!workspace.lookup_rs_local_domain(names[0],handle,err))return failed();
        resident_rs_local_continuation_report continued{};
        const bool completed=workspace.continue_rs_local_domain(handle,numbers[0],numbers[1],numbers[2],
          numbers[3],numbers[4],numbers[5],continued,err);
        if(output&&!local_continuation_response(output,names[0],continued,err))written=-1;
        if(!completed)return failed();
        ++impl_->committed;
      }else if(query==q::rs_local_domain_fork){
        rs_chart_persistence_limits limits{};limits.work.max_work=__UINT64_MAX__;
        resident_rs_local_fork_report forked{};auto extra=numbers[3];
        const rs_local_fork_request request{numbers[0],numbers[1],numbers[2]};
        const bool completed=workspace.fork_rs_local_domain(names[0],path,request,limits,extra,handle,forked,err);
        forked.common.extra_persistence_work=extra;
        if(output&&!local_fork_response(output,names[0],forked,err))written=-1;
        if(!completed)return failed();
        ++impl_->committed;
      }else if(query==q::rs_local_domain_refine){
        if(!workspace.lookup_rs_local_domain(names[0],handle,err))return failed();
        buffer<rs_conditional_chart_choice> word{*memory_,true};rs_local_refinement_seed seed{};
        const bool parsed=local_refinement_literal(choice_text,seed,&word,err);
        memory_->note_copy(uint64_t(word.size())*sizeof(rs_conditional_chart_choice));
        if(!parsed)return failed();
        rs_local_refinement_limits limits{};limits.max_neighborhoods=numbers[2];
        limits.max_spr_escapes=numbers[3];limits.kernel.work.max_work=numbers[4];
        resident_rs_local_refinement_report refined{};
        const auto outcome=workspace.refine_rs_local_domain(handle,numbers[0],numbers[1],seed,limits,refined,err);
        const auto cause=err;error observed{};rs_local_refinement_summary summary{};
        const bool inspected=workspace.inspect_rs_local_refinement(handle,summary,observed);
        if(output&&!local_refinement_response(output,names[0],outcome,refined,
            inspected?summary:refined.refinement.summary,cause))written=-1;
        err=cause;if(outcome==rs_local_refinement_outcome::unavailable)return failed();
        if(!inspected){err=observed;return failed();}
        ++impl_->committed;
      }else if(query==q::rs_local_domain_refine_status){
        rs_local_refinement_summary summary{};
        if(!workspace.lookup_rs_local_domain(names[0],handle,err)||!workspace.inspect_rs_local_domain(handle,report,err)||
            !workspace.inspect_rs_local_refinement(handle,summary,err))return failed();
        if(output&&!local_refinement_status_response(output,names[0],report,summary))written=-1;
        ++impl_->committed;
      }else if(query==q::rs_local_domain_query){
        if(!workspace.lookup_rs_local_domain(names[0],handle,err))return failed();
        rs_chart_session_limits limits{};limits.family.kernel.work.max_work=numbers[1];
        limits.max_prefixes=numbers[2];limits.max_extra_witnesses=numbers[3];
        resident_rs_local_query_report queried{};
        const auto outcome=workspace.query_rs_local_domain(handle,numbers[0],limits,queried,err);
        if(output&&!local_query_response(output,names[0],outcome,queried,err))written=-1;
        if(outcome==rs_scaffold_outcome::unavailable)return failed();
        ++impl_->committed;
      }else if(query==q::rs_local_domain_checkpoint||query==q::rs_local_domain_restore){
        rs_chart_persistence_limits limits{};limits.work.max_work=__UINT64_MAX__;
        resident_rs_local_persistence_report saved{};bool completed{};
        if(query==q::rs_local_domain_restore){auto extra=numbers[0];
          completed=workspace.restore_rs_local_domain(names[0],path,limits,extra,handle,saved,err);
          saved.extra_persistence_work=extra;
        }else{
          if(!workspace.lookup_rs_local_domain(names[0],handle,err))return failed();
          completed=workspace.checkpoint_rs_local_domain(handle,path,limits,saved,err);
        }
        // Failed restore prefixes still report the caller-held retry debit.
        // The same checkpoint's next retry must supply that cumulative EXTRA_P.
        if(output&&!local_domain_persistence_response(output,verb,names[0],saved))written=-1;
        if(!completed)return failed();
        ++impl_->committed;
      }else{
        bool completed=true;
        if(grammar_detail::local_experiment_query(query)){
          const auto literal_owner=unpack_owner(value.words[15]);
          if(!literal_owner||!(literal_owner==region.handle)||!impl_->graph.contains(literal_owner)){
            fail(err,errc::malformed,0,"experiment literals need their exact current command owner");return failed();}
          const auto bytes=impl_->graph.bytes(literal_owner);ckit::text_view literals[2]{};
          const bool scaffold=grammar_detail::local_scaffold_query(query);
          const bool rooted_spr=query==q::rs_local_domain_scaffold_spr;
          const bool from_fold=query==q::rs_local_domain_large_experiment_from_fold||scaffold;
          for(size_t i=0;i<policy.strings;++i){const auto packed=value.words[3+i];
            const auto begin=uint64_t(uint32_t(packed)),length=uint64_t(uint32_t(packed>>32));uint64_t end{};
            if(!checked_add(begin,length,end)||end>bytes.size){fail(err,errc::malformed,0,"experiment literal range is invalid");return failed();}
            literals[i]={bytes.data+size_t(begin),size_t(length)};
          }
          buffer<detail::conditional_preorder_spec> plan{*memory_,true};
          buffer<uint64_t> atoms{*memory_,true},required{*memory_,true};buffer<rs_conditional_port_spec> native_plan{*memory_,true};
          rs_scaffold_nni_spec scaffold_spec{};rs_scaffold_nni_limits scaffold_limits{};
          if(scaffold){
            if(!local_scaffold_literal(literals[0],scaffold_spec,scaffold_limits,&atoms,&required,&native_plan,err))return failed();
            memory_->note_copy(uint64_t(atoms.size()+required.size())*sizeof(uint64_t)+uint64_t(native_plan.size())*sizeof(rs_conditional_port_spec));
          }else if((!from_fold&&!decode_path(literals[0],path,err,false))||
             !conditional_plan_literal(literals[from_fold?0:1],&plan,err))return failed();
          rs_locus_trajectory_limits limits{};rs_context_limits kernel{};
          kernel.work.max_work=scaffold?scaffold_limits.kernel.work.max_work:
            numbers[3]<600000000000ULL?numbers[3]:600000000000ULL;
          const bool large=query==q::rs_local_domain_large_experiment||from_fold;
          if(!(large?rs_large_locus_policy(numbers[2],kernel,limits,err):rs_moderate_locus_policy(numbers[2],kernel,limits,err)))return failed();
          const rs_local_domain_allowances allowances{numbers[3],numbers[5],numbers[4],numbers[6]};
          if(from_fold){rs_fold_handle carrier{};
            if(!workspace.lookup_rs_fold(names[1],carrier,err))return failed();
            if(scaffold){
              const auto* source=workspace.rs_fold_view(carrier,err);if(!source)return failed();
              const auto leaves=source->observations().leaf_count();
              if(leaves<3){fail(err,errc::invalid_graph,leaves,"scaffold domain needs a proper envelope");return failed();}
              limits.experiment=rs_locus_experiment_kind::scaffold;scaffold_limits.kernel.tile_classes=64;
              resident_rs_local_scaffold_report scaffolded{};
              if(rooted_spr){
                const rs_scaffold_spr_limits spr_limits{scaffold_limits.kernel,scaffold_limits.max_atoms,scaffold_limits.max_neighborhoods,
                  scaffold_limits.max_candidates,scaffold_limits.retain};
                completed=workspace.begin_rs_local_scaffold_spr_experiment(names[0],carrier,scaffold_spec,native_plan.data(),native_plan.size(),
                  {2,leaves-1},numbers[0],numbers[1],limits,allowances,spr_limits,handle,scaffolded,err);
              }else completed=workspace.begin_rs_local_scaffold_experiment(names[0],carrier,scaffold_spec,native_plan.data(),native_plan.size(),
                  {2,leaves-1},numbers[0],numbers[1],limits,allowances,scaffold_limits,handle,scaffolded,err);
              report=scaffolded.common;
              if(output){const auto& m=scaffolded.scaffold;const auto& n=m.scaffold;
                if(fprintf(output,"%s %s scope=contracted_frozen_atoms stop_error=%s",
                    rooted_spr?"rs_local_domain_scaffold_spr_search":"rs_local_domain_scaffold_search",names[0],
                    conditional_error_name(n.stop_error.code))<0)written=-1;
                const response_number fields[]{{"atoms",n.atoms},{"logical_leaves",n.logical_leaves},{"classes",n.classes},
                  {"neighborhoods",n.neighborhoods},{"candidates",n.candidates},{"accepted",n.accepted},{"retained",n.retained},
                  {"numerical_work",n.work},{"response_work",n.response_work},{"search_work",n.search_work},
                  {"response_bytes",n.response_bytes},{"copy_bytes",m.copy_bytes},{"native_work",m.work},{"new_contexts",m.new_contexts},
                  {"source_bindings",n.source_bindings},{"descriptor_candidates",n.descriptor_candidates},
                  {"descriptor_duplicates",n.descriptor_duplicates},{"expanded_keys",n.expanded_keys},
                  {"prepared",n.prepared},{"numerical_total",n.score},{"numerical_ua",n.ua},
                  {"winner_completed",m.winner.completed},{"winner_total",m.winner.score},{"winner_ua",m.winner.ua_score},
                  {"winner_work",m.winner.work},{"round_completed",m.round.completed},{"round_total",m.round.score},
                  {"round_ua",m.round.ua_score},{"round_work",m.round.work},{"final_completed",m.final.completed},
                  {"final_total",m.final.score},{"final_ua",m.final.ua_score},{"final_work",m.final.work},
                  {"plateau",n.plateau},{"completed",n.completed},{"cancelled",m.cancelled},
                  {"adopted",m.adopted},{"published",m.published}};
                if(!response_numbers(output,fields,sizeof(fields)/sizeof(*fields)))written=-1;
                if(rooted_spr){const auto& s=m.spr;
                  const response_number spr_fields[]{{"cuts_attempted",s.cuts_attempted},{"cuts_completed",s.cuts_completed},
                    {"pairs_available",s.pairs_available},{"pairs_completed",s.pairs_completed}};
                  if(!response_numbers(output,spr_fields,sizeof(spr_fields)/sizeof(*spr_fields)))written=-1;}
              }
            }else completed=workspace.begin_rs_local_experiment_from_fold_preorder(names[0],carrier,plan.data(),plan.size(),
              {101,1300},numbers[0],numbers[1],limits,allowances,handle,report,err);
          }else completed=workspace.begin_rs_local_experiment_preorder(names[0],path,plan.data(),plan.size(),
              {101,large?uint64_t{1300}:uint64_t{300}},numbers[0],numbers[1],limits,allowances,handle,report,err);
        }else if(query==q::rs_local_domain_begin){rs_conditional_chart_builder_handle builder{};
          if(!workspace.lookup_rs_conditional_chart_builder(names[1],builder,err))return failed();
          rs_locus_trajectory_limits limits{};limits.domain=rs_locus_search_domain::whole_locus;
          limits.endpoint_storage=rs_locus_endpoint_storage::owned_local;
          limits.max_loci=numbers[1];limits.search.starts=numbers[2];limits.search.max_donors=16;
          limits.search.local.max_moves=39601;limits.search.local.max_trials=12672320;
          limits.search.local.kernel.work.max_work=numbers[3];
          const rs_local_domain_allowances allowances{numbers[3],numbers[5],numbers[4],numbers[6]};
          completed=workspace.begin_rs_local_domain(names[0],builder,{},numbers[0],limits,allowances,handle,report,err);
        }else{
          const auto* name=query==q::rs_local_domain_finish?names[1]:names[0];
          if(!workspace.lookup_rs_local_domain(name,handle,err))return failed();
          if(query==q::rs_local_domain_advance){
            const auto outcome=workspace.advance_rs_local_domain(handle,numbers[0],report,err);
            completed=outcome!=rs_local_spr_outcome::unavailable;
          }else if(query==q::rs_local_domain_finish){rs_fold_handle result{};
            completed=workspace.finish_rs_local_domain(names[0],handle,result,report,err);
          }else if(query==q::rs_local_domain_drop){
            completed=workspace.inspect_rs_local_domain(handle,report,err)&&workspace.drop_rs_local_domain(handle,err);
            report.reserved_bytes=workspace.reserved_bytes();
          }else completed=workspace.inspect_rs_local_domain(handle,report,err);
        }
        const auto cause=err;error observed{};
        if(output&&!local_domain_response(output,verb,names[0],workspace,report,observed,
            completed&&query!=q::rs_local_domain_drop))written=-1;
        if(output&&completed&&query==q::rs_local_domain_status){rs_local_query_summary summary{};
          if(!workspace.inspect_rs_local_query(handle,summary,observed)){
            err=cause.code==errc::none?observed:cause;return failed();
          }
          if(!local_query_summary_response(output,names[0],summary))written=-1;
        }
        err=cause;if(!completed)return failed();
        ++impl_->committed;
      }
    } else if (kind==command_kind::stats&&(query==grammar_detail::object_query::rs_locus_trajectory||
        query==grammar_detail::object_query::rs_locus_trajectory_whole)) {
      rs_conditional_chart_builder_handle builder{};rs_fold_handle fold{};resident_rs_locus_trajectory_report report{};
      rs_locus_trajectory_limits limits{};limits.search.local.kernel.work.max_work=__UINT64_MAX__;
      if(query==grammar_detail::object_query::rs_locus_trajectory_whole){
        limits.domain=rs_locus_search_domain::whole_locus;
        limits.endpoint_storage=rs_locus_endpoint_storage::owned_local;
        limits.whole.min_leaves=numbers[1];limits.whole.max_leaves=numbers[2];
        limits.max_loci=numbers[3];limits.search.starts=numbers[4];
        limits.search.local.kernel.work.max_work=numbers[5];limits.search.max_donors=16;
      }else{
        limits.max_loci=numbers[1];limits.search.starts=numbers[2];
        if(expected.numbers==4)limits.search.local.workers=uint32_t(numbers[3]);
      }
      if(!workspace.lookup_rs_conditional_chart_builder(names[1],builder,err))return failed();
      const auto outcome=workspace.create_rs_locus_trajectory(names[0],builder,numbers[0],limits,fold,report,err);
      if(outcome==rs_local_spr_outcome::unavailable){
        if(output)(void)locus_trajectory_response(output,names[0],report);
        return failed();
      }
      ++impl_->committed;
      if(output&&!locus_trajectory_response(output,names[0],report))written=-1;
    } else if (kind==command_kind::stats&&grammar_detail::rs_locus_round_query(query)) {
      rs_fold_handle carrier{},fold{};rs_conditional_chart_builder_handle builder{};resident_rs_locus_round_report report{};
      const bool protected_mode=query==grammar_detail::object_query::rs_locus_round_protected;
      rs_local_spr_search_limits limits{};limits.local.kernel.work.max_work=__UINT64_MAX__;limits.starts=numbers[3];
      if(local_workers)limits.local.workers=uint32_t(numbers[4]);
      if(!named_part){fail(err,errc::malformed,region.source.begin,"RS local round needs a named anchor");return failed();}
      if(!workspace.lookup_rs_fold(names[1],carrier,err)||!workspace.lookup_rs_conditional_chart_builder(names[2],builder,err))return failed();
      const auto outcome=protected_mode?
        workspace.create_rs_locus_round_protected(names[0],carrier,builder,part_anchor,numbers[1],numbers[2],limits,fold,report,err):
        workspace.create_rs_locus_round(names[0],carrier,builder,part_anchor,numbers[1],numbers[2],limits,fold,report,err);
      if(outcome==rs_local_spr_outcome::unavailable)return failed();
      ++impl_->committed;
      if(output&&!local_search_response(output,names[0],report.search,&report,protected_mode))written=-1;
    } else if(kind==command_kind::stats&&query>=grammar_detail::object_query::rs_locus_search_begin&&
        query<=grammar_detail::object_query::rs_locus_search_restore){
      const bool restore=query==grammar_detail::object_query::rs_locus_search_restore;
      const bool checkpoint=query==grammar_detail::object_query::rs_locus_search_checkpoint;
      rs_local_spr_session_handle session{};resident_rs_local_spr_session_report report{};
      if(restore||checkpoint){
        auto path_value=value;if(restore){path_value.words[path_begin_word]=value.words[9];path_value.words[path_end_word]=value.words[10];path_value.words[path_owner_word]=value.words[11];}
        if(!decode_owned_path(impl_->graph,path_value,path,err))return failed();
        rs_spr_persistence_limits limits{};if(value.words[numeric_count_word]==1)limits.work.max_work=value.words[numeric_word];
        resident_rs_local_spr_persistence_report stored{};
        if(restore){rs_fold_handle basis{};
          if(!workspace.lookup_rs_fold(names[1],basis,err)||!workspace.restore_rs_local_spr_session(names[0],basis,path,limits,session,stored,err))return failed();
        }else if(!workspace.lookup_rs_local_spr_session(names[0],session,err)||
            !workspace.checkpoint_rs_local_spr_session(session,path,limits,stored,err))return failed();
        ++impl_->committed;
        if(output){const auto& p=stored.persistence;const auto& io=p.storage;
          written=fprintf(output,"%s %s phase=%s scope=fixed_context_complete_start_boundaries trusted_saved_computation=1",
            restore?"rs_locus_search_restore":"rs_locus_search_checkpoint",names[0],local_session_phase_name(p.session.phase));
          const response_number fields[]{
            {"session",stored.session.generation},{"starts_finished",p.session.search.starts_finished},{"search_work",p.session.search.work},
            {"setup_work",p.session.setup_work},{"max_work",p.session.limits.local.kernel.work.max_work},
            {"next_rng_state",p.session.search.next_rng_state},{"donors",p.session.search.donors},{"total",p.session.search.score},{"ua",p.session.search.ua_score},
            {"persistence_work",io.work},{"identity_work",io.identity_work},{"structure_work",io.structure_work},{"io_work",io.io_work},
            {"rebuild_work",io.rebuild_work},{"context_work",p.context_work},{"preparation_work",p.preparation_work},{"witness_work",p.witness_work},
            {"bytes",io.bytes},{"mapped_bytes",io.mapped_bytes},{"copy_bytes",io.copy_bytes},{"integrity_checked",io.integrity_checked},
            {"completed",io.completed},{"restored",io.restored},{"archive_published",io.published},{"published",stored.published},
            {"reserved_bytes",stored.reserved_bytes},{"total_ns",stored.total_ns}};
          if(written>=0&&(!response_numbers(output,fields,sizeof(fields)/sizeof(*fields),false)||fputc('\n',output)==EOF))written=-1;
        }
      }else{
        const char* command{};
        if(query==grammar_detail::object_query::rs_locus_search_begin){
          rs_fold_handle carrier{};rs_conditional_chart_builder_handle builder{};rs_local_spr_search_limits limits{};
          limits.local.kernel.work.max_work=__UINT64_MAX__;limits.starts=numbers[3];if(local_workers)limits.local.workers=uint32_t(numbers[4]);
          if(!named_part){fail(err,errc::malformed,region.source.begin,"local SPR session needs a named anchor");return failed();}
          if(!workspace.lookup_rs_fold(names[1],carrier,err)||!workspace.lookup_rs_conditional_chart_builder(names[2],builder,err)||
             !workspace.begin_rs_local_spr_session(names[0],carrier,builder,part_anchor,numbers[1],numbers[2],limits,session,report,err))return failed();
          command="rs_locus_search_begin";
        }else{
          const auto* name=query==grammar_detail::object_query::rs_locus_search_finish?names[1]:names[0];
          if(!workspace.lookup_rs_local_spr_session(name,session,err))return failed();
          if(query==grammar_detail::object_query::rs_locus_search_advance){
            if(!workspace.advance_rs_local_spr_session(session,numbers[0],report,err))return failed();
            command="rs_locus_search_advance";
          }else if(query==grammar_detail::object_query::rs_locus_search_finish){rs_fold_handle result{};
            if(!workspace.finish_rs_local_spr_session(names[0],session,result,report,err))return failed();
            command="rs_locus_search_finish";
          }else if(query==grammar_detail::object_query::rs_locus_search_drop){
            if(!workspace.inspect_rs_local_spr_session(session,report,err)||!workspace.drop_rs_local_spr_session(session,err))return failed();
            command="rs_locus_search_drop";report.reserved_bytes=workspace.reserved_bytes();
          }else{if(!workspace.inspect_rs_local_spr_session(session,report,err))return failed();command="rs_locus_search_status";}
        }
        ++impl_->committed;if(output&&!local_session_response(output,command,names[0],report))written=-1;
      }
    } else if (kind==command_kind::stats&&query==grammar_detail::object_query::rs_locus_search) {
      rs_fold_handle carrier{},fold{};rs_conditional_chart_builder_handle builder{};resident_rs_locus_search_report report{};
      rs_local_spr_search_limits limits{};limits.local.kernel.work.max_work=__UINT64_MAX__;limits.starts=numbers[3];
      if(local_workers)limits.local.workers=uint32_t(numbers[4]);
      if(!named_part){fail(err,errc::malformed,region.source.begin,"RS local search needs a named anchor");return failed();}
      if(!workspace.lookup_rs_fold(names[1],carrier,err)||!workspace.lookup_rs_conditional_chart_builder(names[2],builder,err))return failed();
      const auto outcome=workspace.create_rs_locus_search(names[0],carrier,builder,part_anchor,numbers[1],numbers[2],limits,fold,report,err);
      if(outcome==rs_local_spr_outcome::unavailable)return failed();
      ++impl_->committed;
      if(output&&!local_search_response(output,names[0],report))written=-1;
    } else if (kind==command_kind::stats&&query==grammar_detail::object_query::rs_locus_spr) {
      rs_fold_handle carrier{},fold{};resident_rs_locus_spr_report report{};
      rs_local_spr_limits limits{};limits.kernel.work.max_work=__UINT64_MAX__;limits.max_trials=numbers[2];
      if(expected.numbers==4)limits.workers=uint32_t(numbers[3]);
      if(!named_part){fail(err,errc::malformed,region.source.begin,"RS local SPR needs a named anchor");return failed();}
      if(!workspace.lookup_rs_fold(names[1],carrier,err))return failed();
      const auto outcome=workspace.create_rs_locus_spr(names[0],carrier,part_anchor,numbers[1],limits,fold,report,err);
      if(outcome==rs_local_spr_outcome::unavailable)return failed();
      ++impl_->committed;
      if(output&&!local_spr_response(output,names[0],report))written=-1;
    } else if (kind==command_kind::stats&&(query==grammar_detail::object_query::rs_sampled_search||
        query==grammar_detail::object_query::rs_sampled_search_continue)) {
      rs_fold_handle carrier{},fold{};resident_rs_sampled_search_report report{};
      rs_part_joint_limits limits{};limits.kernel.work.max_work=__UINT64_MAX__;limits.bnb=true;
      if(!workspace.lookup_rs_fold(names[1],carrier,err))return failed();
      const auto outcome=query==grammar_detail::object_query::rs_sampled_search_continue?
        workspace.create_rs_sampled_search(names[0],carrier,numbers[0],limits.kernel,fold,report,err):
        workspace.create_rs_sampled_search(names[0],carrier,numbers[0],numbers[1],numbers[2],numbers[3],numbers[4],limits,fold,report,err);
      if(outcome==rs_sampled_search_outcome::unavailable)return failed();
      ++impl_->committed;
      if(output&&!sampled_search_response(output,names[0],report))written=-1;
    } else if (kind==command_kind::stats&&query==grammar_detail::object_query::rs_sampled_round) {
      rs_fold_handle carrier{},fold{};rs_part_bank_handle bank_handle{};resident_rs_sampled_round_report report{};
      rs_part_joint_limits limits{};limits.kernel.work.max_work=__UINT64_MAX__;limits.bnb=true;
      if(!workspace.lookup_rs_fold(names[2],carrier,err)||
          !workspace.create_rs_sampled_round(names[0],names[1],carrier,numbers[0],numbers[1],numbers[2],numbers[3],
            limits,bank_handle,fold,report,err))return failed();
      ++impl_->committed;
      if(output){
        written=fprintf(output,"rs_sampled_round %s status=%s scope=uniform_eligible_locus_round locus_domain=proper_in_band_both_children_at_least3 bank=%s",
          names[0],report.no_eligible?"no_eligible":"complete",names[1]);
        if(written>=0&&report.published)written=fprintf(output," handle=%u:%llu",fold.slot,static_cast<unsigned long long>(fold.generation));
        if(written>=0&&!sampled_round_response(output,workspace,report))written=-1;
      }
    } else if (kind==command_kind::stats&&query==grammar_detail::object_query::rs_part_bank_add_chart) {
      rs_part_bank_handle bank_handle{};rs_fold_handle donor{};resident_rs_part_bank_chart_add_report report{};rs_context_limits limits{};
      limits.work.max_work=__UINT64_MAX__;
      if(!workspace.lookup_rs_part_bank(names[0],bank_handle,err)||!workspace.lookup_rs_fold(names[1],donor,err)||
          !workspace.add_rs_part_bank_chart(bank_handle,donor,numbers[0],numbers[1],limits,report,err))return failed();
      ++impl_->committed;
      if(output&&!part_bank_chart_add_response(output,names[0],report))written=-1;
    } else if (kind==command_kind::stats&&query==grammar_detail::object_query::rs_part_bank_accumulation_status) {
      rs_part_bank_handle bank_handle{};rs_part_bank_accumulation_info info{};
      if(!workspace.lookup_rs_part_bank(names[0],bank_handle,err)||
          !workspace.inspect_rs_part_bank_accumulation_stream(bank_handle,info,err))return failed();
      ++impl_->committed;
      if(output){
        const auto& stream=info.stream;
        const response_number fields[]{
          {"bank_generation",info.bank.generation},{"bank_version",info.bank_version},
          {"configured",stream.configured},{"current",info.current},{"rng",stream.next_rng_state},
          {"draws",stream.draws},{"min_leaves",stream.min_leaves},{"max_leaves",stream.max_leaves},
          {"basis_version",stream.basis_version},{"metadata_only",1}
        };
        written=fprintf(output,"rs_part_bank_accumulation_status %s",names[0]);
        if(written>=0&&!response_numbers(output,fields,sizeof(fields)/sizeof(*fields)))written=-1;
      }
    } else if (kind==command_kind::stats&&query==grammar_detail::object_query::rs_part_bank_accumulation_begin) {
      rs_part_bank_handle bank_handle{};resident_rs_part_bank_accumulation_stream_report report{};rs_context_limits limits{};
      limits.work.max_work=__UINT64_MAX__;
      if(!workspace.lookup_rs_part_bank(names[0],bank_handle,err))return failed();
      const bool complete=workspace.begin_rs_part_bank_accumulation_stream(bank_handle,numbers[0],numbers[1],numbers[2],numbers[3],limits,report,err);
      if(output&&!part_bank_stream_response(output,names[0],report))written=-1;
      if(!complete)return failed();
      ++impl_->committed;
    } else if (kind==command_kind::stats&&query==grammar_detail::object_query::rs_part_bank_accumulation_next) {
      rs_part_bank_handle bank_handle{};resident_rs_part_bank_accumulation_stream_report report{};rs_context_limits limits{};
      limits.work.max_work=__UINT64_MAX__;rs_part_bank_preserving_trace trace{*memory_};
      if(!workspace.lookup_rs_part_bank(names[0],bank_handle,err))return failed();
      const bool complete=workspace.continue_rs_part_bank_accumulation_stream(bank_handle,numbers[0],limits,report,err,&trace);
      if(output&&!part_bank_stream_response(output,names[0],report,&trace))written=-1;
      if(!complete)return failed();
      ++impl_->committed;
    } else if (kind==command_kind::stats&&query==grammar_detail::object_query::rs_part_bank_accumulate_preserving) {
      rs_part_bank_handle bank_handle{};resident_rs_part_bank_preserving_report report{};rs_context_limits limits{};
      limits.work.max_work=__UINT64_MAX__;rs_part_bank_preserving_trace trace{*memory_};
      if(!workspace.lookup_rs_part_bank(names[0],bank_handle,err))return failed();
      const bool complete=workspace.accumulate_rs_part_bank_chart_preserving(bank_handle,numbers[0],numbers[1],numbers[2],numbers[3],numbers[4],
        limits,report,err,&trace);
      if(output&&!part_bank_accumulate_response(output,names[0],report.accumulation,trace.accumulation,&report,&trace))written=-1;
      if(!complete)return failed();
      ++impl_->committed;
    } else if (kind==command_kind::stats&&query==grammar_detail::object_query::rs_part_bank_accumulate) {
      rs_part_bank_handle bank_handle{};resident_rs_part_bank_accumulate_report report{};rs_context_limits limits{};
      limits.work.max_work=__UINT64_MAX__;rs_part_bank_accumulate_trace trace{*memory_};
      if(!workspace.lookup_rs_part_bank(names[0],bank_handle,err))return failed();
      const bool complete=workspace.accumulate_rs_part_bank_chart(bank_handle,numbers[0],numbers[1],numbers[2],numbers[3],numbers[4],
        limits,report,err,&trace);
      if(output&&!part_bank_accumulate_response(output,names[0],report,trace))written=-1;
      if(!complete)return failed();
      ++impl_->committed;
    } else if (kind==command_kind::stats&&bank) {
      rs_part_bank_handle bank_handle{};
      if(grammar_detail::rs_part_bank_begin_query(query)){
        if(!named_part){fail(err,errc::malformed,region.source.begin,"RS part bank requires an exact named current selector");return failed();}
        rs_fold_handle carrier{};resident_rs_part_bank_report report{};rs_part_family_limits limits{};
        limits.kernel.work.max_work=__UINT64_MAX__;
        if(!workspace.lookup_rs_fold(names[1],carrier,err)||
            !workspace.begin_rs_part_bank(names[0],carrier,part_anchor,limits,
              query==grammar_detail::object_query::rs_part_bank_begin_partitioned?rs_part_bank_mode::partitioned:rs_part_bank_mode::strict,
              bank_handle,report,err))return failed();
        ++impl_->committed;
        if(output){
          written=fprintf(output,"rs_part_bank_begin %s status=ready",names[0]);
          if(written>=0&&!part_bank_response_update(output,workspace,report))written=-1;
        }
      }else if(query==grammar_detail::object_query::rs_part_bank_add){
        rs_fold_handle donor{};resident_rs_part_bank_report report{};rs_context_limits limits{};
        limits.work.max_work=__UINT64_MAX__;
        if(!workspace.lookup_rs_part_bank(names[0],bank_handle,err)||!workspace.lookup_rs_fold(names[1],donor,err)||
            !workspace.add_rs_part_bank(bank_handle,donor,limits,report,err))return failed();
        ++impl_->committed;
        if(output){
          written=fprintf(output,"rs_part_bank_add %s status=complete",names[0]);
          if(written>=0&&!part_bank_response_update(output,workspace,report))written=-1;
        }
      }else if(query==grammar_detail::object_query::rs_part_bank_add_pair){
        if(!named_part){fail(err,errc::malformed,region.source.begin,"RS part bank pair add requires an exact named current selector");return failed();}
        rs_fold_handle donor{};resident_rs_part_bank_pair_add_report report{};rs_context_limits limits{};
        limits.work.max_work=__UINT64_MAX__;
        if(!workspace.lookup_rs_part_bank(names[0],bank_handle,err)||!workspace.lookup_rs_fold(names[1],donor,err)||
            !workspace.add_rs_part_bank_pair(bank_handle,donor,part_anchor,limits,report,err))return failed();
        ++impl_->committed;
        if(output){
          written=fprintf(output,"rs_part_bank_add_pair %s status=complete",names[0]);
          if(written>=0&&!part_bank_response_pair_add(output,workspace,report))written=-1;
        }
      }else if(query==grammar_detail::object_query::rs_part_bank_round||query==grammar_detail::object_query::rs_part_bank_round_continue){
        rs_fold_handle fold{};resident_rs_part_bank_round_report report{};rs_part_joint_limits limits{};
        limits.kernel.work.max_work=__UINT64_MAX__;limits.bnb=true;
        if(!workspace.lookup_rs_part_bank(names[1],bank_handle,err))return failed();
        const bool completed=query==grammar_detail::object_query::rs_part_bank_round_continue?
          workspace.create_rs_part_bank_round(names[0],bank_handle,numbers[0],limits,fold,report,err):
          workspace.create_rs_part_bank_round(names[0],bank_handle,numbers[0],numbers[1],limits,fold,report,err);
        if(!completed)return failed();
        ++impl_->committed;
        if(output){
          written=fprintf(output,"rs_part_bank_round %s status=complete scope=explicit_anchor_bounded_round domain=retained_contributor_cartesian_product locus=bank_anchor proposal_policy=alternating_child_spr order=carrier_identity_first handle=%u:%llu",
            names[0],fold.slot,static_cast<unsigned long long>(fold.generation));
          if(written>=0&&!part_bank_response_round(output,workspace,report))written=-1;
        }
      }else if(query==grammar_detail::object_query::rs_part_bank_stats||query==grammar_detail::object_query::rs_part_bank_retire){
        rs_part_bank_stats stats{};
        if(!workspace.lookup_rs_part_bank(names[0],bank_handle,err)||!workspace.inspect_rs_part_bank(bank_handle,stats,err))return failed();
        if(query==grammar_detail::object_query::rs_part_bank_retire){
          // Copy/print indexed metadata while its serial owner is still live;
          // no row pointer escapes the retirement below.
          if(output){
            written=fprintf(output,"rs_part_bank_retire %s status=complete topology_mode=%s partition_count=%llu",
              names[0],stats.mode==rs_part_bank_mode::partitioned?"partitioned":"strict",
              (unsigned long long)stats.family.partition_count);
            if(written>=0&&!part_bank_response_rows(output,workspace,stats))written=-1;
          }
          if(!workspace.retire_rs_part_bank(bank_handle,err))return failed();
          ++impl_->committed;
          if(output){
            const response_number fields[]{
              {"bank_generation",bank_handle.generation},{"bank_version",stats.version},{"donor_count",stats.donor_count},
              {"workspace_owned_bytes",workspace.owned_bytes()},{"reserved_bytes",workspace.reserved_bytes()}
            };
            if(written>=0&&!response_numbers(output,fields,sizeof(fields)/sizeof(*fields)))written=-1;
          }
        }else{
          ++impl_->committed;
          if(output){
            written=fprintf(output,"rs_part_bank_stats %s status=ready",names[0]);
            if(written>=0&&!part_bank_response_status(output,workspace,stats,true))written=-1;
          }
        }
      }else if(query==grammar_detail::object_query::rs_part_bank_triple_global_bnb){
        if(!named_part||!named_third){fail(err,errc::malformed,region.source.begin,"RS part triple needs two named clade selectors");return failed();}
        rs_fold_handle fold{};resident_rs_part_bank_triple_global_report report{};rs_context_limits limits{};
        limits.work.max_work=__UINT64_MAX__;
        if(!workspace.lookup_rs_part_bank(names[1],bank_handle,err)||
           !workspace.create_rs_part_bank_triple_global_bnb(names[0],bank_handle,part_anchor,third_anchor,limits,fold,report,err))return failed();
        ++impl_->committed;
        if(output){
          written=fprintf(output,"rs_part_bank_global_bnb %s status=complete scope=disjoint_three_anchor_product domain=retained_contributor_cartesian_product search=global_incumbent_bnb handle=%u:%llu",
            names[0],fold.slot,static_cast<unsigned long long>(fold.generation));
          if(written>=0&&!part_bank_response_triple_global(output,workspace,report))written=-1;
        }
      }else if(query==grammar_detail::object_query::rs_part_bank_triple_bnb){
        if(!named_part||!named_third){fail(err,errc::malformed,region.source.begin,"RS part triple needs two named clade selectors");return failed();}
        rs_fold_handle fold{};resident_rs_part_bank_triple_bnb_report report{};rs_part_joint_limits limits{};
        limits.kernel.work.max_work=__UINT64_MAX__;limits.bnb=true;
        if(!workspace.lookup_rs_part_bank(names[1],bank_handle,err)||
           !workspace.create_rs_part_bank_triple_bnb(names[0],bank_handle,part_anchor,third_anchor,limits,fold,report,err))return failed();
        ++impl_->committed;
        if(output){
          written=fprintf(output,"rs_part_bank_bnb %s status=complete scope=disjoint_three_anchor_product domain=retained_contributor_cartesian_product search=conditioned_c_bnb handle=%u:%llu",
            names[0],fold.slot,static_cast<unsigned long long>(fold.generation));
          if(written>=0&&!part_bank_response_triple_bnb(output,workspace,report))written=-1;
        }
      }else if(query==grammar_detail::object_query::rs_part_bank_triple){
        if(!named_part||!named_third){fail(err,errc::malformed,region.source.begin,"RS part triple needs two named clade selectors");return failed();}
        rs_fold_handle fold{};resident_rs_part_bank_triple_report report{};rs_part_joint_limits limits{};limits.kernel.work.max_work=__UINT64_MAX__;
        if(!workspace.lookup_rs_part_bank(names[1],bank_handle,err)||
           !workspace.create_rs_part_bank_joint(names[0],bank_handle,part_anchor,third_anchor,limits,fold,report,err))return failed();
        ++impl_->committed;
        if(output){
          written=fprintf(output,"rs_part_bank_joint %s status=complete scope=disjoint_three_anchor_product domain=retained_contributor_cartesian_product search=exhaustive handle=%u:%llu",
            names[0],fold.slot,static_cast<unsigned long long>(fold.generation));
          if(written>=0&&!part_bank_response_triple(output,workspace,report))written=-1;
        }
      }else if(query==grammar_detail::object_query::rs_part_bank_pair||query==grammar_detail::object_query::rs_part_bank_pair_bnb||
                query==grammar_detail::object_query::rs_part_bank_pair_bnb_cached||query==grammar_detail::object_query::rs_part_bank_pair_bnb_cached_early){
        if(!named_part){fail(err,errc::malformed,region.source.begin,"RS part pair needs a named clade selector");return failed();}
        rs_fold_handle fold{};resident_rs_part_bank_pair_report report{};rs_part_joint_limits limits{};limits.kernel.work.max_work=__UINT64_MAX__;
        limits.bnb=query!=grammar_detail::object_query::rs_part_bank_pair;
        limits.bound_early_cut=query==grammar_detail::object_query::rs_part_bank_pair_bnb_cached_early;
        limits.cache_right=query==grammar_detail::object_query::rs_part_bank_pair_bnb_cached||limits.bound_early_cut;
        if(!workspace.lookup_rs_part_bank(names[1],bank_handle,err)||
           !workspace.create_rs_part_bank_joint(names[0],bank_handle,part_anchor,limits,fold,report,err))return failed();
        ++impl_->committed;
        if(output){
          written=fprintf(output,"%s %s status=complete scope=disjoint_two_anchor_product domain=retained_contributor_cartesian_product search=%s handle=%u:%llu",
            limits.bound_early_cut?"rs_part_bank_bnb_cached_early":limits.cache_right?"rs_part_bank_bnb_cached":limits.bnb?"rs_part_bank_bnb":"rs_part_bank_joint",names[0],
            limits.bound_early_cut?"conditioned_bnb_cached_early":limits.cache_right?"conditioned_bnb_cached":limits.bnb?"conditioned_bnb":"exhaustive",fold.slot,static_cast<unsigned long long>(fold.generation));
          if(written>=0&&!part_bank_response_pair(output,workspace,report,limits.bnb,limits.cache_right))written=-1;
        }
      }else{
        rs_part_joint_limits limits{};limits.kernel.work.max_work=__UINT64_MAX__;
        limits.bnb=query!=grammar_detail::object_query::rs_part_bank_joint;
        limits.bound_early_cut=query==grammar_detail::object_query::rs_part_bank_bnb_cached_early;
        limits.cache_right=query==grammar_detail::object_query::rs_part_bank_bnb_cached||limits.bound_early_cut;
        rs_fold_handle fold{};resident_rs_part_bank_query_report report{};
        if(!workspace.lookup_rs_part_bank(names[1],bank_handle,err)||
            !workspace.create_rs_part_bank_joint(names[0],bank_handle,limits,fold,report,err))return failed();
        ++impl_->committed;
        if(output){
          written=fprintf(output,"%s %s status=complete scope=%s handle=%u:%llu",
            limits.bound_early_cut?"rs_part_bank_bnb_cached_early":limits.cache_right?"rs_part_bank_bnb_cached":
              limits.bnb?"rs_part_bank_bnb":"rs_part_bank_joint",names[0],
            report.family.mode==rs_part_bank_mode::partitioned?"frozen_context_partitioned_family":"frozen_context_two_slot_product",
            fold.slot,static_cast<unsigned long long>(fold.generation));
          if(written>=0&&!part_bank_response_query(output,workspace,report))written=-1;
        }
      }
    } else if (kind==command_kind::stats&&query==grammar_detail::object_query::rs_part_display) {
      rs_fold_handle carrier{},source0{},source1{},fold{};resident_rs_part_display_report report{};
      rs_part_family_limits limits{};limits.kernel.work.max_work=__UINT64_MAX__;
      if(!workspace.lookup_rs_fold(names[1],carrier,err)||!workspace.lookup_rs_fold(names[2],source0,err)||
         !workspace.lookup_rs_fold(names[3],source1,err))return failed();
      const bool displayed=named_part?
        workspace.create_rs_part_display(names[0],carrier,part_anchor,source0,source1,numbers[1],numbers[2],limits,fold,report,err):
        workspace.create_rs_part_display(names[0],carrier,numbers[0],source0,source1,numbers[1],numbers[2],limits,fold,report,err);
      if(!displayed)return failed();
      ++impl_->committed;
      if(output){
        const auto& family=report.family_preparation;const auto& display=report.display;
        written=fprintf(output,"rs_part_display %s status=complete scope=frozen_context_two_slot_tuple handle=%u:%llu",names[0],fold.slot,
          static_cast<unsigned long long>(fold.generation));
        const response_number fields[]{
          {"total",display.score},{"ua",display.ua_score},{"contextual_total",display.contextual_total},
          {"verified_total",display.verification.score},{"verified_ua",display.verification.ua_score},
          {"seed_total",family.seed_score},{"seed_ua",family.seed_ua_score},{"seed_verified",family.seed_verified},
          {"anchor_cut",report.anchor_cut},{"part_leaves",family.part_leaves},{"left_leaves",family.slot_leaves[0]},
          {"right_leaves",family.slot_leaves[1]},{"left_options",family.slot_options[0]},{"right_options",family.slot_options[1]},
          {"derivations",family.derivations},{"left_choice",display.choices[0]},{"right_choice",display.choices[1]},
          {"selected_derivation",display.derivation},{"sources_checked",family.sources_checked},{"pinned_sources",family.pinned_sources},
          {"family_prepared",family.prepared},{"materialized",display.materialized},{"verified",display.verified},{"completed",display.completed},
          {"classes",display.classes},{"classes_completed",display.classes_completed},{"sites",display.sites},{"logical_leaves",display.logical_leaves},
          {"context_identity_total",family.context.identity_total},{"context_baseline_total",family.context.baseline_total},
          {"context_baseline_ua",family.context.baseline_ua},{"context_classes_completed",family.context.classes_completed},
          {"work",report.work},{"selector_work",report.selector_work},{"family_work",family.work},{"display_work",display.work},
          {"family_context_work",family.context_work},{"family_compatibility_work",family.compatibility_work},{"family_dedup_work",family.dedup_work},
          {"source_copy_bytes",family.source_copy_bytes},{"tiles",display.tiles},{"max_tile_classes",display.max_tile_classes},
          {"node_class_cells",display.node_class_cells},{"verification_nodes",display.verification.nodes},
          {"verification_classes",display.verification.classes},{"verification_work",display.verification.work},
          {"verification_completed",display.verification.completed},{"materialized_nodes",display.materialized_nodes},
          {"materialized_clade_members",display.materialized_clade_members},{"topology_copy_bytes",display.topology_copy_bytes},
          {"max_work",report.max_work},{"max_classes",report.max_classes},{"tile_classes",report.tile_classes},
          {"family_limit_bytes",report.family.limit_bytes},{"family_current_bytes",report.family.current_bytes},
          {"family_peak_bytes",report.family.peak_bytes},{"family_allocations",report.family.allocations},{"family_tracked_copy_bytes",report.family.tracked_copy_bytes},
          {"output_limit_bytes",report.output.limit_bytes},{"output_current_bytes",report.output.current_bytes},
          {"output_peak_bytes",report.output.peak_bytes},{"output_allocations",report.output.allocations},{"output_tracked_copy_bytes",report.output.tracked_copy_bytes},
          {"query_limit_bytes",report.query.limit_bytes},{"query_current_bytes",report.query.current_bytes},
          {"query_peak_bytes",report.query.peak_bytes},{"query_scratch_peak_bytes",report.query.scratch_peak_bytes},
          {"query_allocations",report.query.allocations},{"query_tracked_copy_bytes",report.query.tracked_copy_bytes},
          {"reserved_bytes",report.reserved_bytes},{"published",report.published},{"total_ns",report.total_ns}
        };
        if(written>=0&&(!response_numbers(output,fields,sizeof(fields)/sizeof(*fields),false)||fputc('\n',output)==EOF))written=-1;
      }
    } else if (kind==command_kind::stats&&(part3||query==grammar_detail::object_query::rs_part_joint||query==grammar_detail::object_query::rs_part_bnb||
        query==grammar_detail::object_query::rs_part_bnb_cached||query==grammar_detail::object_query::rs_part_bnb_cached_early)) {
      rs_fold_handle carrier{},sources[3]{},fold{};resident_rs_part_joint_report report{};
      rs_part_family_limits family_limits{};rs_part_joint_limits limits{};limits.kernel.work.max_work=__UINT64_MAX__;
      limits.bound_early_cut=query==grammar_detail::object_query::rs_part_bnb_cached_early||query==grammar_detail::object_query::rs_part_bnb_cached_early3;
      limits.cache_right=query==grammar_detail::object_query::rs_part_bnb_cached||query==grammar_detail::object_query::rs_part_bnb_cached3||limits.bound_early_cut;
      limits.bnb=query==grammar_detail::object_query::rs_part_bnb||query==grammar_detail::object_query::rs_part_bnb3||limits.cache_right;
      const size_t source_count=part3?3:2;
      if(!workspace.lookup_rs_fold(names[1],carrier,err))return failed();
      for(size_t i=0;i<source_count;++i)if(!workspace.lookup_rs_fold(names[i+2],sources[i],err))return failed();
      const bool optimized=named_part?
        workspace.create_rs_part_joint(names[0],carrier,part_anchor,sources,source_count,family_limits,limits,fold,report,err):
        workspace.create_rs_part_joint(names[0],carrier,numbers[0],sources,source_count,family_limits,limits,fold,report,err);
      if(!optimized)return failed();
      ++impl_->committed;
      if(output){
        const auto& family=report.family_preparation;const auto& joint=report.optimization;const auto& display=joint.final_display;
        written=fprintf(output,"%s %s status=complete scope=%s handle=%u:%llu",
          part3?(limits.bound_early_cut?"rs_part_bnb_cached_early3":limits.cache_right?"rs_part_bnb_cached3":limits.bnb?"rs_part_bnb3":"rs_part_joint3"):
          limits.bound_early_cut?"rs_part_bnb_cached_early":limits.cache_right?"rs_part_bnb_cached":limits.bnb?"rs_part_bnb":"rs_part_joint",names[0],
          family.partition_count>1?"frozen_context_root_partition_products":"frozen_context_two_slot_family",
          fold.slot,static_cast<unsigned long long>(fold.generation));
        const response_number fields[]{
          {"total",joint.score},{"ua",joint.ua_score},{"verified_total",display.verification.score},{"verified_ua",display.verification.ua_score},
          {"seed_total",joint.baseline_total},{"seed_ua",joint.identity_verification.ua_score},{"seed_verified",joint.identity_verifications==1},
          {"anchor_cut",report.anchor_cut},{"part_leaves",family.part_leaves},{"left_leaves",family.slot_leaves[0]},{"right_leaves",family.slot_leaves[1]},
          {"left_options",family.slot_options[0]},{"right_options",family.slot_options[1]},{"derivations",joint.derivations},
          {"partition_count",family.partition_count},{"selected_partition",joint.selected_partition},
          {"selected_partition_derivation",joint.selected_partition_derivation},{"partition_branches",joint.partition_branches},
          {"left_choice",joint.choices[0]},{"right_choice",joint.choices[1]},{"selected_derivation",joint.selected_derivation},{"bnb",joint.bnb},
          {"candidates_scored",joint.candidates_scored},{"left_branches",joint.left_branches},{"right_branches",joint.right_branches},
          {"bounds",joint.bounds},{"pruned_prefixes",joint.pruned_prefixes},{"covered_derivations",joint.covered_derivations},
          {"cache_requested",joint.cache_requested},{"cache_prepared",joint.cache_prepared},{"right_cache_rows",joint.right_cache_rows},
          {"right_cache_payload_bytes",joint.right_cache_payload_bytes},{"right_cache_charge_bytes",joint.right_cache_charge_bytes},
          {"right_cache_work",joint.right_cache_work},{"right_cache_tiles",joint.right_cache_tiles},
          {"right_cache_node_class_cells",joint.right_cache_node_class_cells},{"right_topologies_prepared",joint.right_topologies_prepared},
          {"right_cache_options_completed",joint.right_cache_options_completed},{"right_cache_response_updates",joint.right_cache_response_updates},
          {"right_cache_lookups",joint.right_cache_lookups},
          {"right_cache_partitions_prepared",joint.right_cache_partitions_prepared},
          {"identity_verifications",joint.identity_verifications},{"incumbents_verified",joint.incumbents_verified},
          {"provisional_gains",joint.provisional_gains},{"temporary_restorations",joint.temporary_restorations},
          {"output_baseline_bytes",joint.output_baseline_bytes},{"selected_identity",joint.selected_identity},{"improved",joint.improved},
          {"prepared",joint.prepared},{"optimal",joint.optimal},{"materialized",display.materialized},{"verified",joint.verified},{"completed",joint.completed},
          {"classes",joint.classes},{"sites",joint.sites},{"logical_leaves",joint.logical_leaves},
          {"sources_checked",family.sources_checked},{"pinned_sources",family.pinned_sources},{"family_prepared",family.prepared},
          {"context_identity_total",family.context.identity_total},{"context_baseline_total",family.context.baseline_total},
          {"context_baseline_ua",family.context.baseline_ua},{"context_classes_completed",family.context.classes_completed},
          {"work",report.work},{"selector_work",report.selector_work},{"family_work",family.work},{"optimization_work",joint.work},
          {"family_context_work",family.context_work},{"family_compatibility_work",family.compatibility_work},{"family_dedup_work",family.dedup_work},
          {"source_copy_bytes",family.source_copy_bytes},{"identity_work",joint.identity_work},{"score_work",joint.score_work},{"bound_work",joint.bound_work},
          {"incumbent_work",joint.incumbent_work},{"incumbent_score_work",joint.incumbent_score_work},
          {"incumbent_node_class_cells",joint.incumbent_node_class_cells},{"incumbent_materialized_nodes",joint.incumbent_materialized_nodes},
          {"incumbent_topology_copy_bytes",joint.incumbent_topology_copy_bytes},{"final_work",display.work},
          {"tiles",joint.tiles},{"max_tile_classes",joint.max_tile_classes},{"node_class_cells",joint.node_class_cells},
          {"verification_nodes",display.verification.nodes},{"verification_classes",display.verification.classes},
          {"verification_work",display.verification.work},{"verification_completed",display.verification.completed},
          {"materialized_nodes",display.materialized_nodes},{"materialized_clade_members",display.materialized_clade_members},
          {"topology_copy_bytes",display.topology_copy_bytes},{"max_work",report.max_work},{"max_classes",report.max_classes},{"tile_classes",report.tile_classes},
          {"family_limit_bytes",report.family.limit_bytes},{"family_current_bytes",report.family.current_bytes},
          {"family_peak_bytes",report.family.peak_bytes},{"family_allocations",report.family.allocations},{"family_tracked_copy_bytes",report.family.tracked_copy_bytes},
          {"output_limit_bytes",report.output.limit_bytes},{"output_current_bytes",report.output.current_bytes},
          {"output_peak_bytes",report.output.peak_bytes},{"output_allocations",report.output.allocations},{"output_tracked_copy_bytes",report.output.tracked_copy_bytes},
          {"query_limit_bytes",report.query.limit_bytes},{"query_current_bytes",report.query.current_bytes},
          {"query_peak_bytes",report.query.peak_bytes},{"query_scratch_peak_bytes",report.query.scratch_peak_bytes},
          {"query_allocations",report.query.allocations},{"query_tracked_copy_bytes",report.query.tracked_copy_bytes},
          {"reserved_bytes",report.reserved_bytes},{"published",report.published},{"total_ns",report.total_ns}
        };
        if(written>=0&&!response_numbers(output,fields,sizeof(fields)/sizeof(*fields),false))written=-1;
        for(uint64_t p=0;written>=0&&p<family.partition_count;++p){
          const auto& declared=report.partition[p];
          if(fprintf(output," partition%llu_left_leaves=%llu partition%llu_right_leaves=%llu"
              " partition%llu_left_options=%llu partition%llu_right_options=%llu"
              " partition%llu_derivation_offset=%llu partition%llu_derivations=%llu",
              static_cast<unsigned long long>(p),static_cast<unsigned long long>(declared.slot_leaves[0]),
              static_cast<unsigned long long>(p),static_cast<unsigned long long>(declared.slot_leaves[1]),
              static_cast<unsigned long long>(p),static_cast<unsigned long long>(declared.slot_options[0]),
              static_cast<unsigned long long>(p),static_cast<unsigned long long>(declared.slot_options[1]),
              static_cast<unsigned long long>(p),static_cast<unsigned long long>(declared.derivation_offset),
              static_cast<unsigned long long>(p),static_cast<unsigned long long>(declared.derivations))<0)written=-1;
        }
        if(written>=0&&limits.bound_early_cut){
          const response_number early_fields[]{
            {"bound_early_cut_requested",joint.bound_early_cut_requested},{"bound_class_cells",joint.bound_class_cells},
            {"bound_tiles",joint.bound_tiles},{"bound_checks",joint.bound_checks},{"bound_early_cuts",joint.bound_early_cuts},
            {"bound_skipped_classes",joint.bound_skipped_classes},{"bound_skipped_tiles",joint.bound_skipped_tiles},
            {"bound_tail_lower_bound",joint.bound_tail_lower_bound}
          };
          if(!response_numbers(output,early_fields,sizeof(early_fields)/sizeof(*early_fields),false))written=-1;
        }
        if(written>=0&&part3){
          const response_number source_fields[]{{"source_count",report.source_count}};
          if(!response_numbers(output,source_fields,1,false))written=-1;
        }
        if(written>=0&&fputc('\n',output)==EOF)written=-1;
      }
    } else if(kind==command_kind::stats&&grammar_detail::conditional_chart_query(query)){
      using q=grammar_detail::object_query;const auto* verb=grammar_detail::conditional_chart_command_name(query);
      const auto policy=grammar_detail::conditional_chart_command_policy(query);
      ckit::text_view strings[2]{};
      for(size_t i=0;i<policy.strings;++i){
        const auto owner=unpack_owner(value.words[i?15:8]);
        if(!owner||!impl_->graph.contains(owner)){
          fail(err,errc::malformed,0,"invalid conditional chart literal owner");return failed();
        }
        const auto bytes=impl_->graph.bytes(owner);const auto begin=value.words[9+2*i],end=value.words[10+2*i];
        if(begin>end||end>bytes.size){fail(err,errc::malformed,0,"invalid conditional chart literal span");return failed();}
        strings[i]={bytes.data+size_t(begin),size_t(end-begin)};
      }
      rs_conditional_chart_builder_handle builder{};rs_conditional_chart_session_handle session{};
      if(query>=q::rs_conditional_chart_accumulation_begin){
        if(query==q::rs_conditional_chart_accumulation_restore){
          rs_part_bank_handle bank{};if(!workspace.lookup_rs_part_bank(names[1],bank,err))return failed();
          buffer<detail::conditional_preorder_spec> plan{*memory_,true};
          if(!conditional_plan_literal(strings[0],&plan,err)||!decode_path(strings[1],path,err,false))return failed();
          resident_rs_conditional_accumulation_persistence_report report{};rs_chart_persistence_limits limits{};
          limits.work.max_work=__UINT64_MAX__;
          if(!detail::conditional_plan_access::restore_accumulation(workspace,names[0],bank,plan.data(),plan.size(),
              {numbers[0],numbers[1]},path,limits,builder,report,err))return failed();
          ++impl_->committed;
          if(output)written=conditional_accumulation_persistence_response(output,verb,names[0],report)?0:-1;
        }else{
          if(!workspace.lookup_rs_conditional_chart_builder(names[0],builder,err))return failed();
          if(query==q::rs_conditional_chart_accumulation_checkpoint){
            if(!decode_path(strings[0],path,err,false))return failed();
            resident_rs_conditional_accumulation_persistence_report report{};rs_chart_persistence_limits limits{};
            limits.work.max_work=__UINT64_MAX__;
            if(!workspace.checkpoint_rs_conditional_chart_accumulation(builder,path,limits,report,err))return failed();
            ++impl_->committed;
            if(output)written=conditional_accumulation_persistence_response(output,verb,names[0],report)?0:-1;
          }else{
            resident_rs_conditional_accumulation_report report{};
            const bool inspection=query==q::rs_conditional_chart_accumulation_status;
            if(query==q::rs_conditional_chart_accumulation_begin){
              if(!detail::conditional_plan_access::begin_accumulation(workspace,builder,numbers[0],numbers[1],
                  {numbers[2],numbers[3]},numbers[4],report,err))return failed();
            }else if(query==q::rs_conditional_chart_accumulation_next){
              if(!workspace.continue_rs_conditional_chart_accumulation(builder,numbers[0],report,err))return failed();
            }else{
              if(!workspace.inspect_rs_conditional_chart_accumulation(builder,report.after,err))return failed();
              report.builder=builder;report.bank=report.after.bank;report.before=report.after;
              report.effective_work=report.after.stream.max_work;report.completed=true;
              report.initial_rng_state=report.after.stream.initial_rng_state;
              report.attempted_rng_state=report.next_rng_state=report.after.stream.next_rng_state;
              report.status=rs_status::complete;report.stop=rs_conditional_accumulation_stop::observed;
              rs_conditional_chart_metrics metrics{};
              if(!workspace.inspect_rs_conditional_chart_builder(builder,metrics,err))return failed();
              report.domain.current_bytes=metrics.owner.domain_current_bytes;report.domain.peak_bytes=metrics.owner.domain_peak_bytes;
              if(report.after.current_bank_version){rs_part_bank_stats bank_status{};
                if(!workspace.inspect_rs_part_bank(report.bank,bank_status,err))return failed();
                report.controller=bank_status.controller;}
            }
            ++impl_->committed;
            if(output)written=conditional_accumulation_response(output,verb,names[0],report,inspection)?0:-1;
          }
        }
      }else if(policy.plan){
        rs_part_bank_handle bank{};if(!workspace.lookup_rs_part_bank(names[1],bank,err))return failed();
        buffer<detail::conditional_preorder_spec> plan{*memory_,true};
        if(!conditional_plan_literal(strings[0],&plan,err))return failed();
        if(query==q::rs_conditional_chart_builder_begin){
          resident_rs_conditional_builder_report report{};rs_part_family_limits limits{};limits.kernel.work.max_work=__UINT64_MAX__;
          if(!detail::conditional_plan_access::begin(workspace,names[0],bank,plan.data(),plan.size(),{numbers[0],numbers[1]},limits,builder,report,err))return failed();
          ++impl_->committed;if(output)written=conditional_update_response(output,verb,names[0],report.update)?0:-1;
        }else{
          if(!decode_path(strings[1],path,err,false))return failed();
          resident_rs_conditional_persistence_report report{};rs_chart_persistence_limits limits{};limits.work.max_work=__UINT64_MAX__;
          const bool builder_restore=query==q::rs_conditional_chart_builder_restore;
          const bool restored=builder_restore?detail::conditional_plan_access::restore_builder(workspace,names[0],bank,plan.data(),plan.size(),
              {numbers[0],numbers[1]},path,limits,builder,report,err):
            detail::conditional_plan_access::restore_session(workspace,names[0],bank,plan.data(),plan.size(),
              {numbers[0],numbers[1]},path,limits,session,report,err);
          if(!restored)return failed();
          ++impl_->committed;if(output)written=conditional_persistence_response(output,verb,names[0],report.persistence,builder_restore)?0:-1;
        }
      }else if(query==q::rs_conditional_chart_builder_add||query==q::rs_conditional_chart_builder_status||
          query==q::rs_conditional_chart_builder_drop||query==q::rs_conditional_chart_builder_checkpoint){
        if(!workspace.lookup_rs_conditional_chart_builder(names[0],builder,err))return failed();
        if(query==q::rs_conditional_chart_builder_add){rs_fold_handle donor{};resident_rs_conditional_builder_report report{};rs_context_limits limits{};limits.work.max_work=__UINT64_MAX__;
          if(!workspace.lookup_rs_fold(names[1],donor,err)||!workspace.add_rs_conditional_chart_builder(builder,donor,limits,report,err))return failed();
          ++impl_->committed;if(output)written=conditional_update_response(output,verb,names[0],report.update)?0:-1;
        }else if(query==q::rs_conditional_chart_builder_status){rs_conditional_chart_metrics metrics{};
          if(!workspace.inspect_rs_conditional_chart_builder(builder,metrics,err))return failed();
          ++impl_->committed;if(output)written=conditional_builder_status_response(output,names[0],workspace,builder,metrics,err)?0:-1;
        }else if(query==q::rs_conditional_chart_builder_drop){
          if(!workspace.drop_rs_conditional_chart_builder(builder,err))return failed();
          ++impl_->committed;if(output)written=fprintf(output,"%s %s dropped=1\n",verb,names[0]);
        }else{
          if(!decode_path(strings[0],path,err,false))return failed();
          resident_rs_conditional_persistence_report report{};rs_chart_persistence_limits limits{};limits.work.max_work=__UINT64_MAX__;
          if(!workspace.checkpoint_rs_conditional_chart_builder(builder,path,limits,report,err))return failed();
          ++impl_->committed;if(output)written=conditional_persistence_response(output,verb,names[0],report.persistence,true)?0:-1;
        }
      }else if(query==q::rs_conditional_chart_search){
        if(!workspace.lookup_rs_conditional_chart_builder(names[1],builder,err))return failed();
        resident_rs_conditional_session_report report{};rs_chart_session_limits limits{};
        limits.family.kernel.work.max_work=__UINT64_MAX__;limits.max_prefixes=numbers[0];limits.max_extra_witnesses=numbers[1];
        if(!workspace.begin_rs_conditional_chart_search(names[0],builder,limits,session,report,err))return failed();
        ++impl_->committed;
        if(output){written=fprintf(output,"%s %s",verb,names[0]);
          if(written>=0&&(!conditional_session_fields(output,report.progress,&report)||fputc('\n',output)==EOF||
              !conditional_prefix_response(output,names[0],report.progress.last_prefix)))written=-1;}
      }else{
        const bool finish=query==q::rs_conditional_chart_finish;
        const char* session_name=names[finish?1:0];
        if(!workspace.lookup_rs_conditional_chart_session(session_name,session,err))return failed();
        if(query==q::rs_conditional_chart_drop){
          if(!workspace.drop_rs_conditional_chart_session(session,err))return failed();
          ++impl_->committed;if(output)written=fprintf(output,"%s %s dropped=1\n",verb,names[0]);
        }else if(query==q::rs_conditional_chart_checkpoint){
          if(!decode_path(strings[0],path,err,false))return failed();
          resident_rs_conditional_persistence_report report{};rs_chart_persistence_limits limits{};limits.work.max_work=__UINT64_MAX__;
          if(!workspace.checkpoint_rs_conditional_chart_session(session,path,limits,report,err))return failed();
          ++impl_->committed;if(output)written=conditional_persistence_response(output,verb,names[0],report.persistence,false)?0:-1;
        }else{
          resident_rs_conditional_session_report report{};resident_rs_conditional_parallel_report parallel{};bool passive{};
          const bool is_parallel=query==q::rs_conditional_chart_advance_parallel;
          if(query==q::rs_conditional_chart_advance){if(!workspace.advance_rs_conditional_chart_session(session,numbers[0],report,err))return failed();}
          else if(is_parallel){resident_rs_conditional_session_report before{};
            if(!workspace.inspect_rs_conditional_chart_session(session,before,err))return failed();
            passive=!numbers[0]||before.progress.phase==rs_chart_session_phase::complete;
            if(!workspace.advance_rs_conditional_chart_session_parallel(session,numbers[0],uint32_t(numbers[1]),parallel,err))return failed();
            report=parallel.session;
          }else if(finish){rs_fold_handle result{};if(!workspace.finish_rs_conditional_chart_session(names[0],session,result,report,err))return failed();}
          else if(!workspace.inspect_rs_conditional_chart_session(session,report,err))return failed();
          ++impl_->committed;
          if(output){written=finish?fprintf(output,"%s %s session=%s",verb,names[0],session_name):fprintf(output,"%s %s",verb,names[0]);
            if(written>=0&&(!conditional_session_fields(output,report.progress)||fputc('\n',output)==EOF))written=-1;
            if(written>=0&&is_parallel&&!conditional_runtime_response(output,session_name,parallel.execution,passive))written=-1;
            if(written>=0&&!conditional_prefix_response(output,session_name,report.progress.last_prefix))written=-1;
          }
        }
      }
    } else if(kind==command_kind::stats&&query>=grammar_detail::object_query::rs_chart_builder_begin&&
        query<=grammar_detail::object_query::rs_chart_builder_restore){
      using q=grammar_detail::object_query;
      rs_chart_builder_handle builder{};
      if(query==q::rs_chart_builder_begin){
        rs_part_bank_handle bank{};resident_rs_chart_builder_report report{};rs_part_family_limits limits{};
        limits.kernel.work.max_work=__UINT64_MAX__;
        if(!workspace.lookup_rs_part_bank(names[1],bank,err)||
           !workspace.begin_rs_chart_builder(names[0],bank,{numbers[0],numbers[1]},limits,builder,report,err))return failed();
        ++impl_->committed;
        if(output)written=builder_update_response(output,"rs_chart_builder_begin",names[0],report.update)?0:-1;
      }else if(query==q::rs_chart_builder_restore){
        auto path_value=value;path_value.words[path_begin_word]=value.words[9];
        path_value.words[path_end_word]=value.words[10];path_value.words[path_owner_word]=value.words[11];
        if(!decode_owned_path(impl_->graph,path_value,path,err))return failed();
        rs_part_bank_handle bank{};resident_rs_chart_builder_persistence_report report{};rs_chart_persistence_limits limits{};
        limits.work.max_work=__UINT64_MAX__;
        if(!workspace.lookup_rs_part_bank(names[1],bank,err)||
           !workspace.restore_rs_chart_builder(names[0],bank,path,limits,builder,report,err))return failed();
        ++impl_->committed;
        if(output)written=builder_persistence_response(output,"rs_chart_builder_restore",names[0],report.persistence)?0:-1;
      }else if(query==q::rs_chart_builder_search){
        if(!workspace.lookup_rs_chart_builder(names[1],builder,err))return failed();
        rs_chart_session_handle session{};resident_rs_chart_builder_search_report report{};rs_chart_session_limits limits{};
        limits.family.kernel.work.max_work=__UINT64_MAX__;limits.max_prefixes=numbers[0];limits.max_extra_witnesses=numbers[1];
        if(!workspace.begin_rs_chart_builder_search(names[0],builder,limits,session,report,err))return failed();
        ++impl_->committed;
        if(output)written=builder_search_response(output,names[0],report)?0:-1;
      }else{
        if(!workspace.lookup_rs_chart_builder(names[0],builder,err))return failed();
        if(query==q::rs_chart_builder_add){
          rs_fold_handle donor{};resident_rs_chart_builder_report report{};rs_context_limits limits{};
          limits.work.max_work=__UINT64_MAX__;
          if(!workspace.lookup_rs_fold(names[1],donor,err)||!workspace.add_rs_chart_builder(builder,donor,limits,report,err))return failed();
          ++impl_->committed;
          if(output)written=builder_update_response(output,"rs_chart_builder_add",names[0],report.update)?0:-1;
        }else if(query==q::rs_chart_builder_status){
          rs_chart_builder_metrics metrics{};if(!workspace.inspect_rs_chart_builder(builder,metrics,err))return failed();
          ++impl_->committed;
          if(output)written=builder_status_response(output,names[0],workspace,builder,metrics,err)?0:-1;
        }else if(query==q::rs_chart_builder_drop){
          if(!workspace.drop_rs_chart_builder(builder,err))return failed();
          ++impl_->committed;
          if(output)written=fprintf(output,"rs_chart_builder_drop %s dropped=1\n",names[0]);
        }else{
          if(!decode_owned_path(impl_->graph,value,path,err))return failed();
          resident_rs_chart_builder_persistence_report report{};rs_chart_persistence_limits limits{};limits.work.max_work=__UINT64_MAX__;
          if(!workspace.checkpoint_rs_chart_builder(builder,path,limits,report,err))return failed();
          ++impl_->committed;
          if(output)written=builder_persistence_response(output,"rs_chart_builder_checkpoint",names[0],report.persistence)?0:-1;
        }
      }
    } else if(kind==command_kind::stats&&(query==grammar_detail::object_query::rs_chart_checkpoint||
        query==grammar_detail::object_query::rs_chart_restore)){
      const bool restore=query==grammar_detail::object_query::rs_chart_restore;
      auto path_value=value;
      if(restore){path_value.words[path_begin_word]=value.words[9];path_value.words[path_end_word]=value.words[10];path_value.words[path_owner_word]=value.words[11];}
      if(!decode_owned_path(impl_->graph,path_value,path,err))return failed();
      rs_chart_session_handle session{};resident_rs_chart_persistence_report report{};rs_chart_persistence_limits limits{};
      if(restore){
        rs_part_bank_handle bank{};
        if(!workspace.lookup_rs_part_bank(names[1],bank,err)||
           !workspace.restore_rs_chart_session(names[0],bank,path,limits,session,report,err))return failed();
      }else if(!workspace.lookup_rs_chart_session(names[0],session,err)||
          !workspace.checkpoint_rs_chart_session(session,path,limits,report,err))return failed();
      ++impl_->committed;
      if(output){
        const auto& persistence=report.persistence;const auto& progress=persistence.session;const auto& search=progress.search;
        written=fprintf(output,"%s %s phase=paused status=incomplete scope=unfinished_coherent_finite_chart trusted_saved_computation=1",
          restore?"rs_chart_restore":"rs_chart_checkpoint",names[0]);
        const response_number fields[]{
          {"session",report.session.generation},{"bank_generation",report.bank.generation},{"bank_current",report.bank_current},
          {"advances",progress.advances},{"prefixes_completed",progress.prefixes_completed},{"next_depth",progress.next_depth},
          {"next_ordinal",progress.next_ordinal},{"retained_budget",progress.retained_budget},{"total",search.upper_bound},
          {"ua",search.verification.ua_score},{"search_work",progress.work},{"admission_work",progress.admission_work},
          {"search_max_work",persistence.search_limits.family.kernel.work.max_work},
          {"max_prefixes",persistence.search_limits.max_prefixes},{"max_extra_witnesses",persistence.search_limits.max_extra_witnesses},
          {"persistence_completed",persistence.completed},{"archive_published",persistence.published},{"restored",persistence.restored},
          {"integrity_checked",persistence.integrity_checked},{"snapshot_matched",persistence.snapshot_matched},{"cancelled",persistence.cancelled},
          {"work",persistence.work},{"io_work",persistence.io_work},{"identity_work",persistence.identity_work},
          {"structure_work",persistence.structure_work},{"rebuild_work",persistence.rebuild_work},{"verification_work",persistence.verification_work},
          {"bytes",persistence.bytes},{"mapped_bytes",persistence.mapped_bytes},{"copy_bytes",persistence.copy_bytes},
          {"io_peak_bytes",persistence.io_peak_bytes},{"saved_domain_limit_bytes",persistence.saved_domain_limit_bytes},
          {"saved_query_limit_bytes",persistence.saved_query_limit_bytes},{"primary_limit_bytes",persistence.primary_limit_bytes},
          {"alternate_limit_bytes",persistence.alternate_limit_bytes},{"domain_current_bytes",report.domain.current_bytes},
          {"domain_peak_bytes",report.domain.peak_bytes},{"query_current_bytes",report.query.current_bytes},
          {"query_peak_bytes",report.query.peak_bytes},{"reserved_bytes",report.reserved_bytes},{"total_ns",report.total_ns}
        };
        if(written>=0&&(!response_numbers(output,fields,sizeof(fields)/sizeof(*fields),false)||fputc('\n',output)==EOF))written=-1;
      }
    } else if(kind==command_kind::stats&&((query>=grammar_detail::object_query::rs_chart_begin&&
        query<=grammar_detail::object_query::rs_chart_drop)||query==grammar_detail::object_query::rs_chart_begin_parallel||
        query==grammar_detail::object_query::rs_chart_advance_parallel)){
      rs_chart_session_handle session{};resident_rs_chart_session_report report{};rs_fold_handle point{};
      resident_rs_chart_parallel_report parallel{};
      const bool parallel_command=query==grammar_detail::object_query::rs_chart_begin_parallel||
        query==grammar_detail::object_query::rs_chart_advance_parallel;
      bool parallel_passive=false;
      if(query==grammar_detail::object_query::rs_chart_begin||query==grammar_detail::object_query::rs_chart_begin_parallel){
        rs_part_bank_handle bank{};rs_chart_session_limits limits{};
        limits.family.kernel.work.max_work=__UINT64_MAX__;limits.max_prefixes=numbers[2];limits.max_extra_witnesses=numbers[3];
        if(!workspace.lookup_rs_part_bank(names[1],bank,err))return failed();
        if(parallel_command){
          if(!numbers[4]||numbers[4]>64){fail(err,errc::malformed,0,"RS chart workers must be in 1..64");return failed();}
          if(!workspace.begin_rs_chart_session_parallel(names[0],bank,{numbers[0],numbers[1]},limits,
              uint32_t(numbers[4]),session,parallel,err))return failed();
          report=parallel.session;
        }else if(!workspace.begin_rs_chart_session(names[0],bank,{numbers[0],numbers[1]},limits,session,report,err))return failed();
      }else{
        if(!workspace.lookup_rs_chart_session(names[0],session,err))return failed();
        if(query==grammar_detail::object_query::rs_chart_advance_parallel){
          if(!numbers[1]||numbers[1]>64){fail(err,errc::malformed,0,"RS chart workers must be in 1..64");return failed();}
          resident_rs_chart_session_report prior{};
          if(!workspace.inspect_rs_chart_session(session,prior,err))return failed();
          parallel_passive=!numbers[0]||prior.progress.phase==rs_chart_session_phase::complete;
          if(!workspace.advance_rs_chart_session_parallel(session,numbers[0],uint32_t(numbers[1]),parallel,err))return failed();
          report=parallel.session;
        }else if(query==grammar_detail::object_query::rs_chart_advance){
          if(!workspace.advance_rs_chart_session(session,numbers[0],report,err))return failed();
        }else if(query==grammar_detail::object_query::rs_chart_finish){
          if(!workspace.finish_rs_chart_session(names[1],session,point,report,err))return failed();
        }else if(query==grammar_detail::object_query::rs_chart_drop){
          if(!workspace.inspect_rs_chart_session(session,report,err)||!workspace.drop_rs_chart_session(session,err))return failed();
          report.domain.current_bytes=report.query.current_bytes=0;report.reserved_bytes=workspace.reserved_bytes();
        }else if(!workspace.inspect_rs_chart_session(session,report,err))return failed();
      }
      ++impl_->committed;
      if(output){
        const auto& progress=report.progress;const auto& search=progress.search;
        const char* command=query==grammar_detail::object_query::rs_chart_begin_parallel?"rs_chart_begin_parallel":
          query==grammar_detail::object_query::rs_chart_advance_parallel?"rs_chart_advance_parallel":
          query==grammar_detail::object_query::rs_chart_begin?"rs_chart_begin":
          query==grammar_detail::object_query::rs_chart_advance?"rs_chart_advance":
          query==grammar_detail::object_query::rs_chart_status?"rs_chart_status":
          query==grammar_detail::object_query::rs_chart_finish?"rs_chart_finish":"rs_chart_drop";
        const char* phase=progress.phase==rs_chart_session_phase::paused?"paused":
          progress.phase==rs_chart_session_phase::complete?"complete":progress.phase==rs_chart_session_phase::stopped?"stopped":
          progress.phase==rs_chart_session_phase::finished?"finished":"unavailable";
        const char* stop=search.stop==rs_chart_optimize_stop::root_bound?"root_bound":
          search.stop==rs_chart_optimize_stop::exhausted?"exhausted":search.stop==rs_chart_optimize_stop::prefix_limit?"prefix_limit":
          search.stop==rs_chart_optimize_stop::witness_limit?"witness_limit":search.stop==rs_chart_optimize_stop::resource_limit?"resource_limit":
          search.stop==rs_chart_optimize_stop::cancelled?"cancelled":search.stop==rs_chart_optimize_stop::invalid?"invalid":"none";
        const char* status=search.status==rs_status::complete?"complete":search.status==rs_status::invalid?"invalid":
          search.status==rs_status::unsupported?"unsupported":search.status==rs_status::unavailable?"unavailable":"incomplete";
        const char* outcome=search.outcome==rs_scaffold_outcome::complete?"complete":
          search.outcome==rs_scaffold_outcome::retained_incomplete?"retained_incomplete":"unavailable";
        written=fprintf(output,"%s %s phase=%s stop=%s status=%s outcome=%s scope=coherent_finite_chart",
          command,names[0],phase,stop,status,outcome);
        const response_number fields[]{
          {"session",report.session.generation},{"bank_generation",report.bank.generation},{"bank_current",report.bank_current},
          {"advances",progress.advances},{"prefixes_completed",progress.prefixes_completed},{"next_depth",progress.next_depth},
          {"next_ordinal",progress.next_ordinal},{"retained_budget",progress.retained_budget},{"retained",search.witness_verified},
          {"total",search.upper_bound},{"ua",search.verification.ua_score},{"completed",search.completed},{"optimal",search.optimal},
          {"improved",search.improved},{"cancelled",search.cancelled},{"stop_error",uint64_t(search.stop_error.code)},
          {"stop_offset",search.stop_error.offset},{"max_work",report.limits.family.kernel.work.max_work},
          {"max_prefixes",report.limits.max_prefixes},{"max_extra_witnesses",report.limits.max_extra_witnesses},
          {"work",progress.work},{"admission_work",progress.admission_work},{"kernel_work",search.work},{"initial_work",search.initial.work},
          {"setup_work",search.setup_work},{"control_work",search.control_work},{"restore_work",search.restore_work},
          {"bound_work",search.bound_work},{"witness_work",search.witness_work},{"verification_work",search.verification_work},
          {"prefix_transactions",search.prefix_transactions},{"dp_attempts",search.dp_attempts},{"bounds_completed",search.bounds_completed},
          {"pruned_prefixes",search.pruned_prefixes},{"exact_leaves_completed",search.exact_leaves_completed},
          {"identity_skipped",search.identity_skipped},{"witness_attempts",search.witness_attempts},
          {"whole_scores_completed",search.whole_scores_completed},{"improvements",search.improvements},
          {"lower_bound_available",search.lower_bound_available},{"lower_bound",search.lower_bound},{"upper_bound",search.upper_bound},
          {"selected_derivation_available",search.selected_derivation_available},{"selected_derivation",search.selected_derivation},
          {"domain_current_bytes",report.domain.current_bytes},{"domain_peak_bytes",report.domain.peak_bytes},
          {"query_current_bytes",report.query.current_bytes},{"query_peak_bytes",report.query.peak_bytes},
          {"reserved_bytes",report.reserved_bytes},{"published",report.published},{"result_slot",report.result.slot},
          {"result_generation",report.result.generation},{"total_ns",report.total_ns}
        };
        if(written>=0&&(!response_numbers(output,fields,sizeof(fields)/sizeof(*fields),false)||fputc('\n',output)==EOF))written=-1;
        if(written>=0&&parallel_command){
          const auto& runtime=parallel.execution;
          const char* mode=runtime.parallel_tiles?"parallel":parallel_passive?"passive":"serial";
          written=fprintf(output,"rs_chart_parallel_runtime %s scope=same_prefix_class_tiles mode=%s",names[0],mode);
          const response_number execution_fields[]{
            {"workers_requested",runtime.workers_requested},{"workers_used",runtime.workers_used},{"lanes_peak",runtime.lanes_peak},
            {"parallel_tiles",runtime.parallel_tiles},{"serial_tiles",runtime.serial_tiles},{"serial_tail_tiles",runtime.serial_tail_tiles},
            {"submitted",runtime.submitted},{"succeeded",runtime.succeeded},{"failed",runtime.failed},{"peak_active_jobs",runtime.peak_active_jobs},
            {"planning_work",runtime.planning_work},{"kernel_work",runtime.kernel_work},{"reduction_work",runtime.reduction_work},
            {"scratch_peak_bytes",runtime.scratch_peak_bytes},{"runtime_control_bytes",runtime.runtime_control_bytes},
            {"runtime_stack_bytes",runtime.runtime_stack_bytes},{"joins",runtime.joins},{"drains",runtime.drains},
            {"attempted",runtime.attempted},{"prepared",runtime.prepared},{"completed",runtime.completed},{"cancelled",runtime.cancelled},
            {"serial_fallback",runtime.serial_fallback},{"joined",runtime.joined},{"drained",runtime.drained},{"total_ns",runtime.total_ns}
          };
          if(written>=0&&(!response_numbers(output,execution_fields,sizeof(execution_fields)/sizeof(*execution_fields),false)||fputc('\n',output)==EOF))written=-1;
        }
      }
    } else if(kind==command_kind::stats&&(query==grammar_detail::object_query::rs_descent_checkpoint||
        query==grammar_detail::object_query::rs_descent_restore)){
      const bool restore=query==grammar_detail::object_query::rs_descent_restore;
      auto path_value=value;
      if(restore){path_value.words[path_begin_word]=value.words[9];path_value.words[path_end_word]=value.words[10];path_value.words[path_owner_word]=value.words[11];}
      if(!decode_owned_path(impl_->graph,path_value,path,err))return failed();
      rs_descent_session_handle session{};resident_rs_descent_persistence_report report{};rs_spr_persistence_limits limits{};
      if(restore){
        rs_fold_handle basis{};
        if(!workspace.lookup_rs_fold(names[1],basis,err)||
           !workspace.restore_rs_descent_session(names[0],basis,path,limits,session,report,err))return failed();
      }else if(!workspace.lookup_rs_descent_session(names[0],session,err)||
          !workspace.checkpoint_rs_descent_session(session,path,limits,report,err))return failed();
      ++impl_->committed;
      if(output){
        const auto& persistence=report.persistence;const auto& storage=persistence.storage;
        const auto& progress=persistence.session;const auto& descent=progress.descent;
        written=fprintf(output,"%s %s status=incomplete phase=paused scope=unfinished_fullpattern_spr_descent trusted_saved_computation=1",
          restore?"rs_descent_restore":"rs_descent_checkpoint",names[0]);
        const response_number fields[]{
          {"session",report.session.generation},{"source_slot",report.source.slot},{"source_generation",report.source.generation},
          {"source_current",report.source_current},{"persistence_completed",storage.completed},
          {"archive_published",storage.published},{"restored",storage.restored},{"integrity_checked",storage.integrity_checked},
          {"carrier_matched",storage.carrier_matched},{"cancelled",storage.cancelled},
          {"active_sweep",progress.active_sweep},{"advances",progress.advances},{"completed_batches",progress.completed_batches},
          {"search_work",descent.work},{"search_max_work",persistence.search_limits.sweep.work.max_work},
          {"max_sweeps",persistence.search_limits.max_sweeps},{"sweeps_attempted",descent.sweeps_attempted},
          {"sweeps_completed",descent.sweeps_completed},{"improvements",descent.improvements},
          {"cuts_completed",descent.cuts_completed},{"moves_scored",descent.moves_scored},{"target_class_cells",descent.target_class_cells},
          {"retained",descent.retained},{"retained_is_seed",descent.retained_is_seed},{"retained_total",descent.score},{"retained_ua",descent.ua_score},
          {"active_next_source",progress.active.next_source},{"active_work",progress.active.sweep.work},
          {"work",storage.work},{"identity_work",storage.identity_work},{"structure_work",storage.structure_work},
          {"cache_work",storage.cache_work},{"io_work",storage.io_work},{"rebuild_work",storage.rebuild_work},
          {"retained_verification_work",persistence.retained_verification_work},
          {"bytes",storage.bytes},{"mapped_bytes",storage.mapped_bytes},{"copy_bytes",storage.copy_bytes},
          {"saved_query_limit_bytes",storage.saved_query_limit_bytes},{"io_peak_bytes",storage.io_peak_bytes},
          {"primary_limit_bytes",persistence.primary_limit_bytes},{"alternate_limit_bytes",persistence.alternate_limit_bytes},
          {"query_current_bytes",report.query.current_bytes},{"query_peak_bytes",report.query.peak_bytes},
          {"reserved_bytes",report.reserved_bytes},{"total_ns",report.total_ns}
        };
        if(written>=0&&(!response_numbers(output,fields,sizeof(fields)/sizeof(*fields),false)||fputc('\n',output)==EOF))written=-1;
      }
    } else if(kind==command_kind::stats&&((query>=grammar_detail::object_query::rs_descent_begin&&
        query<=grammar_detail::object_query::rs_descent_drop)||query==grammar_detail::object_query::rs_descent_advance_parallel)){
      rs_descent_session_handle session{};resident_rs_descent_session_report report{};rs_fold_handle fold{};
      resident_rs_descent_parallel_report parallel{};
      const bool parallel_command=query==grammar_detail::object_query::rs_descent_advance_parallel;
      if(query==grammar_detail::object_query::rs_descent_begin){
        rs_fold_handle carrier{};rs_spr_descent_limits limits{};
        limits.sweep.reuse_inside=true;limits.sweep.cut_batch=numbers[0];limits.max_sweeps=numbers[1];
        limits.sweep.work.max_work=__UINT64_MAX__;
        if(!workspace.lookup_rs_fold(names[1],carrier,err)||
           !workspace.begin_rs_descent_session(names[0],carrier,limits,session,report,err))return failed();
      }else{
        if(!workspace.lookup_rs_descent_session(names[0],session,err))return failed();
        if(parallel_command){
          if(!numbers[1]||numbers[1]>64){fail(err,errc::malformed,0,"RS SPR workers must be in 1..64");return failed();}
          if(!workspace.advance_rs_descent_session_parallel(session,numbers[0],uint32_t(numbers[1]),parallel,err))return failed();
          report=parallel.session;
        }else if(query==grammar_detail::object_query::rs_descent_advance){
          if(!workspace.advance_rs_descent_session(session,numbers[0],report,err))return failed();
        }else if(query==grammar_detail::object_query::rs_descent_finish){
          if(!workspace.finish_rs_descent_session(names[1],session,fold,report,err))return failed();
        }else if(query==grammar_detail::object_query::rs_descent_drop){
          if(!workspace.inspect_rs_descent_session(session,report,err)||!workspace.drop_rs_descent_session(session,err))return failed();
          report.query.current_bytes=0;report.reserved_bytes=workspace.reserved_bytes();
        }else if(!workspace.inspect_rs_descent_session(session,report,err))return failed();
      }
      ++impl_->committed; // Count every successful authored command, including passive status/advance0.
      if(output){
        const auto& progress=report.progress;const auto& descent=progress.descent;
        const char* command=parallel_command?"rs_descent_advance_parallel":
          query==grammar_detail::object_query::rs_descent_begin?"rs_descent_begin":
          query==grammar_detail::object_query::rs_descent_advance?"rs_descent_advance":
          query==grammar_detail::object_query::rs_descent_status?"rs_descent_status":
          query==grammar_detail::object_query::rs_descent_finish?"rs_descent_finish":"rs_descent_drop";
        const char* phase=progress.phase==rs_spr_descent_session_phase::paused?"paused":
          progress.phase==rs_spr_descent_session_phase::complete?"complete":
          progress.phase==rs_spr_descent_session_phase::stopped?"stopped":
          progress.phase==rs_spr_descent_session_phase::finished?"finished":"unavailable";
        const char* stop=descent.stop==rs_spr_descent_stop::sweep_limit?"sweep_limit":
          descent.stop==rs_spr_descent_stop::resource_limit?"resource_limit":
          descent.stop==rs_spr_descent_stop::cancelled?"cancelled":
          descent.stop==rs_spr_descent_stop::invalid?"invalid":"none";
        const char* outcome=descent.outcome==rs_spr_descent_outcome::plateau?"plateau":
          descent.outcome==rs_spr_descent_outcome::no_eligible?"no_eligible":
          descent.outcome==rs_spr_descent_outcome::retained_incomplete?"retained_incomplete":"unavailable";
        written=fprintf(output,"%s %s phase=%s stop=%s status=%s outcome=%s scope=fullpattern_spr_descent session=%llu",
          command,names[0],phase,stop,descent.completed?"complete":"incomplete",outcome,static_cast<unsigned long long>(session.generation));
        const response_number fields[]{
          {"source_slot",report.source.slot},{"source_generation",report.source.generation},{"source_current",report.source_current},
          {"active_sweep",progress.active_sweep},{"advances",progress.advances},{"completed_batches",progress.completed_batches},
          {"retained",descent.retained},{"retained_is_seed",descent.retained_is_seed},{"retained_total",descent.score},{"retained_ua",descent.ua_score},
          {"seed_verified",descent.seed_verified},{"seed_total",descent.seed_score},{"seed_ua",descent.seed_ua_score},
          {"total",descent.score},{"ua",descent.ua_score},{"completed",descent.completed},
          {"plateau",descent.plateau},{"no_eligible",descent.no_eligible},{"cancelled",descent.cancelled},
          {"stop_error",uint64_t(descent.stop_error.code)},{"stop_offset",descent.stop_error.offset},
          {"work",descent.work},{"prepare_work",descent.prepare_work},{"seed_work",descent.seed_work},
          {"controller_work",descent.controller_work},{"sweep_work",descent.sweep_work},
          {"sweeps_attempted",descent.sweeps_attempted},{"sweeps_completed",descent.sweeps_completed},{"improvements",descent.improvements},
          {"cuts_completed",descent.cuts_completed},{"moves_scored",descent.moves_scored},{"target_class_cells",descent.target_class_cells},
          {"retained_budget",descent.retained_budget},{"active_next_source",progress.active.next_source},
          {"active_work",progress.active.sweep.work},{"active_cuts_completed",progress.active.sweep.cuts_completed},
          {"active_moves_scored",progress.active.sweep.moves_scored},{"query_current_bytes",report.query.current_bytes},
          {"query_peak_bytes",report.query.peak_bytes},{"reserved_bytes",report.reserved_bytes},{"published",report.published},
          {"result_slot",report.result.slot},{"result_generation",report.result.generation},{"total_ns",report.total_ns}
        };
        if(written>=0&&(!response_numbers(output,fields,sizeof(fields)/sizeof(*fields),false)||fputc('\n',output)==EOF))written=-1;
        if(written>=0&&parallel_command&&!spr_execution_response(output,"rs_descent_execution",parallel.execution))written=-1;
      }
    } else if(kind==command_kind::stats&&(query==grammar_detail::object_query::rs_spr_checkpoint||
        query==grammar_detail::object_query::rs_spr_restore)){
      const bool restore=query==grammar_detail::object_query::rs_spr_restore;
      auto path_value=value;
      if(restore){path_value.words[path_begin_word]=value.words[9];path_value.words[path_end_word]=value.words[10];path_value.words[path_owner_word]=value.words[11];}
      if(!decode_owned_path(impl_->graph,path_value,path,err))return failed();
      rs_spr_session_handle session{};resident_rs_spr_persistence_report report{};rs_spr_persistence_limits limits{};
      if(restore){
        rs_fold_handle carrier{};
        if(!workspace.lookup_rs_fold(names[1],carrier,err)||
           !workspace.restore_rs_spr_session(names[0],carrier,path,limits,session,report,err))return failed();
      }else if(!workspace.lookup_rs_spr_session(names[0],session,err)||
          !workspace.checkpoint_rs_spr_session(session,path,limits,report,err))return failed();
      ++impl_->committed;
      if(output){
        const auto& persistence=report.persistence;const auto& progress=persistence.session;const auto& sweep=progress.sweep;
        written=fprintf(output,"%s %s status=incomplete phase=paused scope=unfinished_fullpattern_spr trusted_saved_computation=1",
          restore?"rs_spr_restore":"rs_spr_checkpoint",names[0]);
        const response_number fields[]{
          {"session",report.session.generation},{"source_slot",report.source.slot},{"source_generation",report.source.generation},
          {"source_current",report.source_current},{"persistence_completed",persistence.completed},
          {"archive_published",persistence.published},{"restored",persistence.restored},{"integrity_checked",persistence.integrity_checked},
          {"carrier_matched",persistence.carrier_matched},{"cancelled",persistence.cancelled},
          {"search_completed",sweep.completed},{"neighborhood_complete",progress.neighborhood_complete},
          {"next_source",progress.next_source},{"advances",progress.advances},{"completed_batches",progress.completed_batches},
          {"search_work",sweep.work},{"search_max_work",persistence.search_limits.work.max_work},
          {"cuts_completed",sweep.cuts_completed},{"moves_scored",sweep.moves_scored},{"target_class_cells",sweep.target_class_cells},
          {"seed_verified",sweep.seed_verified},{"seed_total",sweep.seed_score},{"seed_ua",sweep.seed_ua_score},
          {"frozen_cache_bytes",sweep.frozen_cache_bytes},{"frozen_cache_ready",sweep.frozen_cache_ready},
          {"frozen_outside_cache_bytes",sweep.frozen_outside_cache_bytes},{"frozen_outside_cache_ready",sweep.frozen_outside_cache_ready},
          {"work",persistence.work},{"identity_work",persistence.identity_work},{"structure_work",persistence.structure_work},
          {"cache_work",persistence.cache_work},{"io_work",persistence.io_work},{"rebuild_work",persistence.rebuild_work},
          {"bytes",persistence.bytes},{"mapped_bytes",persistence.mapped_bytes},{"copy_bytes",persistence.copy_bytes},
          {"saved_query_limit_bytes",persistence.saved_query_limit_bytes},{"io_peak_bytes",persistence.io_peak_bytes},
          {"query_current_bytes",report.query.current_bytes},{"query_peak_bytes",report.query.peak_bytes},
          {"reserved_bytes",report.reserved_bytes},{"total_ns",report.total_ns}
        };
        if(written>=0&&(!response_numbers(output,fields,sizeof(fields)/sizeof(*fields),false)||fputc('\n',output)==EOF))written=-1;
      }
    } else if(kind==command_kind::stats&&((query>=grammar_detail::object_query::rs_spr_begin&&
        query<=grammar_detail::object_query::rs_spr_drop)||query==grammar_detail::object_query::rs_spr_advance_parallel)){
      rs_spr_session_handle session{};resident_rs_spr_session_report report{};rs_fold_handle fold{};
      resident_rs_spr_parallel_report parallel{};
      const bool parallel_command=query==grammar_detail::object_query::rs_spr_advance_parallel;
      if(query==grammar_detail::object_query::rs_spr_begin){
        rs_fold_handle carrier{};rs_spr_limits limits{};limits.reuse_inside=true;limits.cut_batch=numbers[0];
        limits.work.max_work=__UINT64_MAX__;
        if(!workspace.lookup_rs_fold(names[1],carrier,err)||
           !workspace.begin_rs_spr_session(names[0],carrier,limits,session,report,err))return failed();
      }else{
        const auto* name=query==grammar_detail::object_query::rs_spr_finish?names[1]:names[0];
        if(!workspace.lookup_rs_spr_session(name,session,err))return failed();
        if(parallel_command){
          if(!numbers[1]||numbers[1]>64){fail(err,errc::malformed,0,"RS SPR workers must be in 1..64");return failed();}
          if(!workspace.advance_rs_spr_session_parallel(session,numbers[0],uint32_t(numbers[1]),parallel,err))return failed();
          report=parallel.session;
        }else if(query==grammar_detail::object_query::rs_spr_advance){
          if(!workspace.advance_rs_spr_session(session,numbers[0],report,err))return failed();
        }else if(query==grammar_detail::object_query::rs_spr_finish){
          if(!workspace.finish_rs_spr_session(names[0],session,fold,report,err))return failed();
        }else if(query==grammar_detail::object_query::rs_spr_drop){
          if(!workspace.inspect_rs_spr_session(session,report,err)||!workspace.drop_rs_spr_session(session,err))return failed();
          report.query.current_bytes=0;report.reserved_bytes=workspace.reserved_bytes();
        }else if(!workspace.inspect_rs_spr_session(session,report,err))return failed();
      }
      ++impl_->committed; // Count successful RS commands, including passive observations.
      if(output){
        const auto& progress=report.progress;const auto& sweep=progress.sweep;
        const char* command=parallel_command?"rs_spr_advance_parallel":
          query==grammar_detail::object_query::rs_spr_begin?"rs_spr_begin":
          query==grammar_detail::object_query::rs_spr_advance?"rs_spr_advance":
          query==grammar_detail::object_query::rs_spr_status?"rs_spr_status":
          query==grammar_detail::object_query::rs_spr_finish?"rs_spr_finish":"rs_spr_drop";
        const char* phase=progress.phase==rs_spr_session_phase::paused?"paused":
          progress.phase==rs_spr_session_phase::scanned?"scanned":progress.phase==rs_spr_session_phase::stopped?"stopped":
          progress.phase==rs_spr_session_phase::finished?"finished":"unavailable";
        const char* stop=progress.stop==rs_spr_session_stop::early_finish?"early_finish":
          progress.stop==rs_spr_session_stop::resource_limit?"resource_limit":progress.stop==rs_spr_session_stop::cancelled?"cancelled":
          progress.stop==rs_spr_session_stop::invalid?"invalid":"none";
        written=fprintf(output,"%s %s phase=%s stop=%s status=%s scope=full_legal_rooted_binary_spr session=%llu",
          command,names[0],phase,stop,sweep.completed?"complete":"incomplete",static_cast<unsigned long long>(session.generation));
        const response_number fields[]{
          {"source_slot",report.source.slot},{"source_generation",report.source.generation},{"source_current",report.source_current},
          {"next_source",progress.next_source},{"advances",progress.advances},{"completed_batches",progress.completed_batches},
          {"neighborhood_complete",progress.neighborhood_complete},{"retained",progress.retained},{"retained_is_seed",progress.retained_is_seed},
          {"retained_total",progress.retained_score},{"retained_ua",progress.retained_ua_score},
          {"seed_verified",sweep.seed_verified},{"seed_total",sweep.seed_score},{"seed_ua",sweep.seed_ua_score},
          {"total",progress.retained?progress.retained_score:sweep.score},
          {"ua",progress.retained?progress.retained_ua_score:sweep.ua_score},{"completed",sweep.completed},{"verified",sweep.verified},
          {"improved",sweep.improved},{"plateau",sweep.plateau},{"no_eligible",sweep.no_eligible},{"cancelled",sweep.cancelled},
          {"stop_error",uint64_t(progress.stop_error.code)},{"stop_offset",progress.stop_error.offset},
          {"work",sweep.work},{"prepare_work",sweep.prepare_work},{"seed_work",sweep.seed_work},{"search_work",sweep.search_work},
          {"winner_work",sweep.winner_work},{"cuts",sweep.cuts},{"moves",sweep.moves},{"cuts_completed",sweep.cuts_completed},
          {"moves_scored",sweep.moves_scored},{"classes_completed",sweep.classes_completed},{"target_class_cells",sweep.target_class_cells},
          {"selected_cut",sweep.selected_cut},{"selected_target",sweep.selected_target},
          {"reuse_work",sweep.reuse_work},{"reuse_copy_bytes",sweep.reuse_copy_bytes},{"reuse_buffer_bytes",sweep.reuse_buffer_bytes},
          {"frozen_cache_bytes",sweep.frozen_cache_bytes},{"frozen_cache_ready",sweep.frozen_cache_ready},
          {"frozen_cache_hits",sweep.frozen_cache_hits},{"frozen_outside_cache_bytes",sweep.frozen_outside_cache_bytes},
          {"frozen_outside_cache_ready",sweep.frozen_outside_cache_ready},{"frozen_outside_reuse_cells",sweep.frozen_outside_reuse_cells},
          {"query_limit_bytes",report.query.limit_bytes},{"query_current_bytes",report.query.current_bytes},
          {"query_peak_bytes",report.query.peak_bytes},{"output_current_bytes",report.output.current_bytes},
          {"output_peak_bytes",report.output.peak_bytes},{"reserved_bytes",report.reserved_bytes},
          {"published",report.published},{"total_ns",report.total_ns}
        };
        if(written>=0&&(!response_numbers(output,fields,sizeof(fields)/sizeof(*fields),false)||fputc('\n',output)==EOF))written=-1;
        if(written>=0&&parallel_command&&!spr_execution_response(output,"rs_spr_execution",parallel.execution))written=-1;
      }
    } else if (kind==command_kind::stats&&(query==grammar_detail::object_query::rs_spr_descent||
        query==grammar_detail::object_query::rs_spr_descent_reuse)) {
      rs_fold_handle carrier{},fold{};resident_rs_spr_descent_report report{};
      rs_spr_descent_limits limits{};limits.max_sweeps=numbers[0];limits.sweep.work.max_work=__UINT64_MAX__;
      const bool reuse=query==grammar_detail::object_query::rs_spr_descent_reuse;
      limits.sweep.reuse_inside=reuse;if(reuse)limits.sweep.cut_batch=numbers[1];
      if(!workspace.lookup_rs_fold(names[1],carrier,err)||
         !workspace.create_rs_spr_descent(names[0],carrier,limits,fold,report,err))return failed();
      ++impl_->committed;
      if(output){
        const auto& result=report.descent;
        const char* outcome=result.outcome==rs_spr_descent_outcome::plateau?"plateau":
          result.outcome==rs_spr_descent_outcome::no_eligible?"no_eligible":"retained_incomplete";
        const char* stop=result.stop==rs_spr_descent_stop::sweep_limit?"sweep_limit":
          result.stop==rs_spr_descent_stop::resource_limit?"resource_limit":
          result.stop==rs_spr_descent_stop::cancelled?"cancelled":result.stop==rs_spr_descent_stop::invalid?"invalid":"none";
        written=fprintf(output,"%s %s status=%s outcome=%s stop=%s scope=full_legal_rooted_binary_spr handle=%u:%llu",
          reuse?"rs_spr_descent_reuse":"rs_spr_descent",names[0],
          result.completed?"complete":"incomplete",outcome,stop,fold.slot,static_cast<unsigned long long>(fold.generation));
        const response_number fields[]{
          {"total",result.score},{"ua",result.ua_score},{"seed_total",result.seed_score},{"seed_ua",result.seed_ua_score},
          {"seed_verified",result.seed_verified},{"prepared",result.prepared},{"retained",result.retained},
          {"retained_is_seed",result.retained_is_seed},{"retained_budget",result.retained_budget},
          {"completed",result.completed},{"plateau",result.plateau},{"no_eligible",result.no_eligible},{"cancelled",result.cancelled},
          {"stop_error",uint64_t(result.stop_error.code)},{"stop_offset",result.stop_error.offset},
          {"nodes",result.nodes},{"classes",result.classes},{"sites",result.sites},{"logical_leaves",result.logical_leaves},
          {"work",result.work},{"prepare_work",result.prepare_work},{"seed_work",result.seed_work},
          {"controller_work",result.controller_work},{"sweep_work",result.sweep_work},
          {"sweeps_attempted",result.sweeps_attempted},{"sweeps_completed",result.sweeps_completed},{"improvements",result.improvements},
          {"cuts_completed",result.cuts_completed},{"moves_scored",result.moves_scored},{"target_class_cells",result.target_class_cells},
          {"reuse_inside",report.reuse_inside},{"cut_batch",report.cut_batch},
          {"frozen_node_class_cells",result.frozen_node_class_cells},{"patched_node_class_cells",result.patched_node_class_cells},
          {"reuse_plan_work",result.reuse_plan_work},{"reuse_work",result.reuse_work},{"reuse_copy_bytes",result.reuse_copy_bytes},
          {"last_sweep_status",uint64_t(result.last_sweep.status)},{"last_sweep_completed",result.last_sweep.completed},
          {"last_sweep_verified",result.last_sweep.verified},{"last_sweep_work",result.last_sweep.work},
          {"last_sweep_cuts_completed",result.last_sweep.cuts_completed},{"last_sweep_moves_scored",result.last_sweep.moves_scored},
          {"last_sweep_target_class_cells",result.last_sweep.target_class_cells},{"last_sweep_total",result.last_sweep.score},
          {"last_sweep_ua",result.last_sweep.ua_score},{"last_sweep_seed_verified",result.last_sweep.seed_verified},
          {"last_sweep_seed_total",result.last_sweep.seed_score},{"last_sweep_seed_ua",result.last_sweep.seed_ua_score},
          {"last_sweep_selected_cut",result.last_sweep.selected_cut},{"last_sweep_selected_target",result.last_sweep.selected_target},
          {"last_sweep_classes",result.last_sweep.classes},{"last_sweep_classes_completed",result.last_sweep.classes_completed},
          {"last_sweep_tiles",result.last_sweep.tiles},{"last_sweep_inside_node_class_cells",result.last_sweep.inside_node_class_cells},
          {"last_sweep_outside_node_class_cells",result.last_sweep.outside_node_class_cells},
          {"last_sweep_reuse_enabled",result.last_sweep.reuse_enabled},
          {"last_sweep_reuse_batch_capacity",result.last_sweep.reuse_batch_capacity},{"last_sweep_reuse_batches",result.last_sweep.reuse_batches},
          {"last_sweep_reuse_positive_cuts",result.last_sweep.reuse_positive_cuts},{"last_sweep_reuse_scalar_cells",result.last_sweep.reuse_scalar_cells},
          {"last_sweep_reuse_scalar_bytes",result.last_sweep.reuse_scalar_bytes},{"last_sweep_reuse_buffer_bytes",result.last_sweep.reuse_buffer_bytes},
          {"last_sweep_frozen_tiles",result.last_sweep.frozen_tiles},{"last_sweep_frozen_node_class_cells",result.last_sweep.frozen_node_class_cells},
          {"last_sweep_frozen_cache_bytes",result.last_sweep.frozen_cache_bytes},
          {"last_sweep_frozen_cache_hits",result.last_sweep.frozen_cache_hits},
          {"last_sweep_frozen_cache_init_work",result.last_sweep.frozen_cache_init_work},
          {"last_sweep_frozen_cache_encode_work",result.last_sweep.frozen_cache_encode_work},
          {"last_sweep_frozen_cache_ready",result.last_sweep.frozen_cache_ready},
          {"last_sweep_frozen_outside_cache_bytes",result.last_sweep.frozen_outside_cache_bytes},
          {"last_sweep_frozen_outside_cache_word_bytes",result.last_sweep.frozen_outside_cache_word_bytes},
          {"last_sweep_frozen_outside_cache_init_work",result.last_sweep.frozen_outside_cache_init_work},
          {"last_sweep_frozen_outside_cache_encode_work",result.last_sweep.frozen_outside_cache_encode_work},
          {"last_sweep_frozen_outside_node_class_cells",result.last_sweep.frozen_outside_node_class_cells},
          {"last_sweep_frozen_outside_reuse_cells",result.last_sweep.frozen_outside_reuse_cells},
          {"last_sweep_frozen_outside_cache_ready",result.last_sweep.frozen_outside_cache_ready},
          {"last_sweep_patched_node_class_cells",result.last_sweep.patched_node_class_cells},
          {"last_sweep_reused_message_reads",result.last_sweep.reused_message_reads},{"last_sweep_patched_message_reads",result.last_sweep.patched_message_reads},
          {"last_sweep_reuse_plan_replays",result.last_sweep.reuse_plan_replays},{"last_sweep_reuse_plan_work",result.last_sweep.reuse_plan_work},
          {"last_sweep_reuse_patch_work",result.last_sweep.reuse_patch_work},{"last_sweep_reuse_copy_bytes",result.last_sweep.reuse_copy_bytes},
          {"last_sweep_reuse_work",result.last_sweep.reuse_work},
          {"max_work",report.max_work},{"max_sweeps",report.max_sweeps},{"max_classes",report.max_classes},
          {"tile_classes",report.tile_classes},{"max_cuts",report.max_cuts},{"max_moves",report.max_moves},
          {"output_limit_bytes",report.output.limit_bytes},{"output_current_bytes",report.output.current_bytes},
          {"output_peak_bytes",report.output.peak_bytes},{"output_allocations",report.output.allocations},
          {"output_tracked_copy_bytes",report.output.tracked_copy_bytes},
          {"alternate_limit_bytes",report.alternate.limit_bytes},{"alternate_current_bytes",report.alternate.current_bytes},
          {"alternate_peak_bytes",report.alternate.peak_bytes},{"alternate_allocations",report.alternate.allocations},
          {"alternate_tracked_copy_bytes",report.alternate.tracked_copy_bytes},
          {"query_limit_bytes",report.query.limit_bytes},{"query_current_bytes",report.query.current_bytes},
          {"query_peak_bytes",report.query.peak_bytes},{"query_scratch_peak_bytes",report.query.scratch_peak_bytes},
          {"query_allocations",report.query.allocations},{"query_tracked_copy_bytes",report.query.tracked_copy_bytes},
          {"reserved_bytes",report.reserved_bytes},{"published",report.published},{"total_ns",report.total_ns}
        };
        if(written>=0&&(!response_numbers(output,fields,sizeof(fields)/sizeof(*fields),false)||fputc('\n',output)==EOF))written=-1;
      }
    } else if (kind==command_kind::stats&&query==grammar_detail::object_query::rs_spr_sweep) {
      rs_fold_handle carrier{},fold{};resident_rs_spr_report report{};
      // The two-argument command requests the finite workspace/global ceiling;
      // the native API retains its own bounded default for ordinary callers.
      const rs_spr_limits sweep_limits{.work={__UINT64_MAX__}};
      if(!workspace.lookup_rs_fold(names[1],carrier,err)||
         !workspace.create_rs_spr_swept(names[0],carrier,sweep_limits,fold,report,err))return failed();
      ++impl_->committed;
      if(output){
        written=fprintf(output,"rs_spr_sweep %s status=complete scope=full_legal_rooted_binary_spr handle=%u:%llu",names[0],fold.slot,
          static_cast<unsigned long long>(fold.generation));
        const auto& result=report.sweep;
        const response_number fields[]{
          {"total",result.score},{"ua",result.ua_score},{"seed_total",result.seed_score},{"seed_ua",result.seed_ua_score},
          {"verified_total",result.verification.score},{"verified_ua",result.verification.ua_score},
          {"completed",result.completed},{"verified",result.verified},{"prepared",result.prepared},{"seed_verified",result.seed_verified},
          {"improved",result.improved},{"plateau",result.plateau},{"no_eligible",result.no_eligible},
          {"nodes",result.nodes},{"classes",result.classes},{"sites",result.sites},{"logical_leaves",result.logical_leaves},
          {"cuts",result.cuts},{"cuts_started",result.cuts_started},{"cuts_completed",result.cuts_completed},
          {"moves",result.moves},{"moves_scored",result.moves_scored},{"classes_completed",result.classes_completed},
          {"selected_cut",result.selected_cut},{"selected_target",result.selected_target},
          {"tiles",result.tiles},{"max_tile_classes",result.max_tile_classes},
          {"inside_node_class_cells",result.inside_node_class_cells},{"outside_node_class_cells",result.outside_node_class_cells},
          {"target_class_cells",result.target_class_cells},{"work",result.work},{"prepare_work",result.prepare_work},
          {"search_work",result.search_work},{"seed_work",result.seed_work},{"winner_attempts",result.winner_attempts},
          {"winner_verified",result.winner_verified},{"winner_work",result.winner_work},{"winner_score_work",result.winner_score_work},
          {"winner_materialized_nodes",result.winner_materialized_nodes},{"winner_topology_copy_bytes",result.winner_topology_copy_bytes},
          {"materialized_nodes",result.materialized_nodes},{"materialized_clade_members",result.materialized_clade_members},
          {"topology_copy_bytes",result.topology_copy_bytes},{"verification_completed",result.verification.completed},
          {"verification_work",result.verification.work},{"max_work",report.max_work},{"max_classes",report.max_classes},
          {"tile_classes",report.tile_classes},{"max_cuts",report.max_cuts},{"max_moves",report.max_moves},
          {"output_limit_bytes",report.output.limit_bytes},{"output_current_bytes",report.output.current_bytes},
          {"output_peak_bytes",report.output.peak_bytes},{"output_scratch_peak_bytes",report.output.scratch_peak_bytes},
          {"output_allocations",report.output.allocations},{"output_tracked_copy_bytes",report.output.tracked_copy_bytes},
          {"query_limit_bytes",report.query.limit_bytes},{"query_current_bytes",report.query.current_bytes},
          {"query_peak_bytes",report.query.peak_bytes},{"query_scratch_peak_bytes",report.query.scratch_peak_bytes},
          {"query_allocations",report.query.allocations},{"query_tracked_copy_bytes",report.query.tracked_copy_bytes},
          {"reserved_bytes",report.reserved_bytes},{"published",report.published},{"total_ns",report.total_ns}
        };
        if(written>=0&&(!response_numbers(output,fields,sizeof(fields)/sizeof(*fields),false)||fputc('\n',output)==EOF))written=-1;
      }
    } else if (kind==command_kind::stats&&query==grammar_detail::object_query::rs_optimize) {
      rs_fold_handle grammar{},fold{};resident_rs_optimize_report report{};
      if(!workspace.lookup_rs_fold(names[1],grammar,err)||
          !workspace.create_rs_optimized(names[0],grammar,{},fold,report,err))return failed();
      ++impl_->committed;
      if(output){
        written=fprintf(output,"rs_optimize %s status=complete scope=current_root_product_exact domain=derivations handle=%u:%llu",names[0],fold.slot,
          static_cast<unsigned long long>(fold.generation));
        const auto& result=report.optimization;
        const response_number fields[]{
          {"total",result.score},{"ua",result.ua_score},{"verified_total",result.verification.score},
          {"verified_ua",result.verification.ua_score},{"scoped_optimal",result.optimal},{"verified",result.verified},
          {"verification_completed",result.verification.completed},{"completed",result.completed},{"prepared",result.prepared},
          {"classes",result.classes},{"classes_completed",result.classes_completed},{"sites",result.sites},
          {"logical_leaves",result.logical_leaves},{"root_partitions",result.root_partitions},
          {"derivations",result.derivations},{"profile_retained_derivations",result.profile_retained_derivations},
          {"retained_derivations",result.retained_derivations},
          {"derivations_scored",result.derivations_scored},{"batches",result.batches},{"batch_capacity",result.batch_capacity},
          {"profile_alternatives",result.profile_alternatives},{"profile_groups",result.profile_groups},
          {"profile_removed",result.profile_removed},{"profile_hash_cells",result.profile_hash_cells},
          {"profile_comparisons",result.profile_comparisons},{"profile_equality_passes",result.profile_equality_passes},
          {"profile_work",result.profile_work},
          {"dominance_passes",result.dominance_passes},{"dominance_pairs",result.dominance_pairs},
          {"dominance_class_cells",result.dominance_class_cells},{"dominance_tiles",result.dominance_tiles},
          {"dominance_removed",result.dominance_removed},{"dominance_work",result.dominance_work},
          {"branched",result.branched},{"derivations_pruned",result.derivations_pruned},
          {"prefixes_visited",result.prefixes_visited},{"prefixes_pruned",result.prefixes_pruned},
          {"partial_prefixes_pruned",result.partial_prefixes_pruned},{"max_prefix_depth",result.max_prefix_depth},
          {"bound_passes",result.bound_passes},{"bound_class_cells",result.bound_class_cells},
          {"bound_work",result.bound_work},{"leaf_work",result.leaf_work},
          {"seed_derivations",result.seed_derivations},{"seed_derivation",result.seed_derivation},
          {"incumbent_attempts",result.incumbent_attempts},{"incumbents_verified",result.incumbents_verified},
          {"incumbent_work",result.incumbent_work},{"incumbent_score_work",result.incumbent_score_work},
          {"incumbent_materialized_nodes",result.incumbent_materialized_nodes},
          {"incumbent_topology_copy_bytes",result.incumbent_topology_copy_bytes},
          {"response_forms",result.response_forms},{"response_cached_classes",result.response_cached_classes},
          {"response_capacity_cells",result.response_capacity_cells},{"response_capacity_bytes",result.response_capacity_bytes},
          {"response_prepare_work",result.response_prepare_work},{"response_fill_cells",result.response_fill_cells},
          {"response_restore_cells",result.response_restore_cells},{"response_hit_tiles",result.response_hit_tiles},
          {"response_copy_bytes",result.response_copy_bytes},{"response_work",result.response_work},
          {"response_requests",result.response_requests},
          {"completion_capacity_tiles",result.completion_capacity_tiles},{"completion_capacity_bytes",result.completion_capacity_bytes},
          {"completion_classes",result.completion_classes},{"completion_tiles",result.completion_tiles},
          {"completion_prepare_work",result.completion_prepare_work},{"completion_lower_bound",result.completion_lower_bound},
          {"completion_ready",result.completion_ready},{"bound_completion_tiles",result.bound_completion_tiles},
          {"bound_early_completions",result.bound_early_completions},{"bound_skipped_classes",result.bound_skipped_classes},
          {"bound_skipped_tiles",result.bound_skipped_tiles},
          {"candidate_rejected",result.candidate_rejected},{"candidate_completion_tiles",result.candidate_completion_tiles},
          {"candidate_checks",result.candidate_checks},{"candidate_rejected_class_cells",result.candidate_rejected_class_cells},
          {"candidate_skipped_classes",result.candidate_skipped_classes},{"candidate_skipped_tiles",result.candidate_skipped_tiles},
          {"root_message_reads",result.root_message_reads},{"root_state_joins",result.root_state_joins},
          {"raw_message_reads",result.raw_message_reads},{"raw_state_joins",result.raw_state_joins},
          {"selected_partition",result.selected_partition},{"selected_derivation",result.selected_derivation},{"selected_slots",result.selected_slots},
          {"reachable_forms",result.reachable_forms},{"partitions",result.partitions},{"slots",result.slots},{"alternatives",result.alternatives},
          {"work",result.work},{"tiles",result.tiles},{"max_tile_classes",result.max_tile_classes},
          {"node_class_cells",result.node_class_cells},{"class_derivation_cells",result.class_derivation_cells},
          {"memo_hits",result.memo_hits},{"memo_probes",result.memo_probes},
          {"materialized_nodes",result.materialized_nodes},{"materialized_partitions",result.materialized_partitions},
          {"materialized_slots",result.materialized_slots},{"materialized_alternatives",result.materialized_alternatives},
          {"materialized_clade_members",result.materialized_clade_members},{"topology_copy_bytes",result.topology_copy_bytes},
          {"max_work",report.max_work},{"max_classes",report.max_classes},{"tile_classes",report.tile_classes},
          {"max_derivations",report.max_derivations},{"reserved_bytes",report.reserved_bytes},
          {"output_limit_bytes",report.output.limit_bytes},{"output_current_bytes",report.output.current_bytes},
          {"output_peak_bytes",report.output.peak_bytes},{"output_scratch_peak_bytes",report.output.scratch_peak_bytes},
          {"output_allocations",report.output.allocations},{"output_tracked_copy_bytes",report.output.tracked_copy_bytes},
          {"query_limit_bytes",report.query.limit_bytes},{"query_current_bytes",report.query.current_bytes},
          {"query_peak_bytes",report.query.peak_bytes},{"query_scratch_peak_bytes",report.query.scratch_peak_bytes},
          {"query_allocations",report.query.allocations},{"query_tracked_copy_bytes",report.query.tracked_copy_bytes},
          {"published",report.published},{"total_ns",report.total_ns}
        };
        if(written>=0&&(!response_numbers(output,fields,sizeof(fields)/sizeof(*fields),false)||fputc('\n',output)==EOF))written=-1;
      }
    } else if (kind==command_kind::stats&&query==grammar_detail::object_query::rs_context_optimize) {
      rs_fold_handle carrier{},grammar{},fold{};resident_rs_context_optimize_report report{};
      if(!workspace.lookup_rs_fold(names[1],carrier,err)||!workspace.lookup_rs_fold(names[2],grammar,err)||
          !workspace.create_rs_context_optimized(names[0],carrier,numbers[0],grammar,numbers[1],numbers[2],{},fold,report,err))return failed();
      ++impl_->committed;
      if(output){
        written=fprintf(output,"rs_context_optimize %s status=complete scope=fixed_context_candidate_list_exact domain=identity_plus_listed_fixed_alternatives handle=%u:%llu",names[0],fold.slot,
          static_cast<unsigned long long>(fold.generation));
        const auto& result=report.optimization;
        const response_number fields[]{
          {"baseline_total",result.baseline_total},{"total",result.score},{"ua",result.ua_score},
          {"verified_total",result.verification.score},{"verified_ua",result.verification.ua_score},
          {"scoped_optimal",result.optimal},{"verified",result.verified},{"verification_completed",result.verification.completed},
          {"completed",result.completed},{"prepared",result.prepared},{"identity_ordinal",0},
          {"selected_candidate",result.selected_candidate},{"selected_identity",result.selected_identity},{"improved",result.improved},
          {"cut",report.cut},{"root_partition",result.root_partition},{"root_slot",result.root_slot},
          {"listed_alternatives",result.listed_alternatives},{"candidates",result.candidates},{"candidates_scored",result.candidates_scored},
          {"candidates_rejected",result.candidates_rejected},{"batches",result.batches},{"batch_capacity",result.batch_capacity},
          {"batch_capacity_bytes",result.batch_capacity_bytes},{"candidate_completion_tiles",result.candidate_completion_tiles},
          {"candidate_checks",result.candidate_checks},{"candidate_rejected_class_cells",result.candidate_rejected_class_cells},
          {"candidate_skipped_classes",result.candidate_skipped_classes},{"candidate_skipped_tiles",result.candidate_skipped_tiles},
          {"identity_verifications",result.identity_verifications},{"identity_work",result.identity_work},
          {"identity_score_work",result.identity_score_work},{"identity_node_class_cells",result.identity_node_class_cells},
          {"incumbent_attempts",result.incumbent_attempts},{"incumbents_verified",result.incumbents_verified},
          {"incumbent_work",result.incumbent_work},{"incumbent_score_work",result.incumbent_score_work},
          {"incumbent_node_class_cells",result.incumbent_node_class_cells},
          {"incumbent_materialized_nodes",result.incumbent_materialized_nodes},
          {"incumbent_topology_copy_bytes",result.incumbent_topology_copy_bytes},
          {"part_leaves",result.part_leaves},{"classes",result.classes},{"classes_completed",result.classes_completed},
          {"sites",result.sites},{"logical_leaves",result.logical_leaves},{"reachable_forms",result.reachable_forms},
          {"partitions",result.partitions},{"slots",result.slots},{"alternatives",result.alternatives},
          {"work",report.work},{"preparation_work",report.preparation.work},{"optimization_work",result.work},
          {"tiles",result.tiles},{"max_tile_classes",result.max_tile_classes},{"node_class_cells",result.node_class_cells},
          {"class_candidate_cells",result.class_candidate_cells},{"memo_hits",result.memo_hits},{"memo_probes",result.memo_probes},
          {"materialized_nodes",result.materialized_nodes},{"materialized_partitions",result.materialized_partitions},
          {"materialized_slots",result.materialized_slots},{"materialized_alternatives",result.materialized_alternatives},
          {"materialized_clade_members",result.materialized_clade_members},{"topology_copy_bytes",result.topology_copy_bytes},
          {"max_work",report.max_work},{"max_classes",report.max_classes},{"tile_classes",report.tile_classes},
          {"max_derivations",report.max_derivations},{"reserved_bytes",report.reserved_bytes},
          {"context_output_limit_bytes",report.context_output.limit_bytes},{"context_output_current_bytes",report.context_output.current_bytes},
          {"context_output_peak_bytes",report.context_output.peak_bytes},{"context_output_scratch_peak_bytes",report.context_output.scratch_peak_bytes},
          {"context_output_allocations",report.context_output.allocations},{"context_output_tracked_copy_bytes",report.context_output.tracked_copy_bytes},
          {"output_limit_bytes",report.output.limit_bytes},{"output_current_bytes",report.output.current_bytes},
          {"output_peak_bytes",report.output.peak_bytes},{"output_scratch_peak_bytes",report.output.scratch_peak_bytes},
          {"output_allocations",report.output.allocations},{"output_tracked_copy_bytes",report.output.tracked_copy_bytes},
          {"query_limit_bytes",report.query.limit_bytes},{"query_current_bytes",report.query.current_bytes},
          {"query_peak_bytes",report.query.peak_bytes},{"query_scratch_peak_bytes",report.query.scratch_peak_bytes},
          {"query_allocations",report.query.allocations},{"query_tracked_copy_bytes",report.query.tracked_copy_bytes},
          {"published",report.published},{"total_ns",report.total_ns}
        };
        if(written>=0&&(!response_numbers(output,fields,sizeof(fields)/sizeof(*fields),false)||fputc('\n',output)==EOF))written=-1;
      }
    } else if (kind==command_kind::stats&&(query==grammar_detail::object_query::rs_part_bank_checkpoint||
        query==grammar_detail::object_query::rs_part_bank_checkpoint_continuation||
        query==grammar_detail::object_query::rs_part_bank_checkpoint_accumulation)) {
      rs_part_bank_handle bank_handle{};resident_rs_part_bank_checkpoint_report report{};
      const auto policy=query==grammar_detail::object_query::rs_part_bank_checkpoint_continuation?
        rs_part_bank_checkpoint_policy::continuation:query==grammar_detail::object_query::rs_part_bank_checkpoint_accumulation?
        rs_part_bank_checkpoint_policy::accumulation:rs_part_bank_checkpoint_policy::family;
      rs_checkpoint_limits limits{};
      if(query==grammar_detail::object_query::rs_part_bank_checkpoint&&value.words[numeric_count_word]==1)
        limits.work.max_work=value.words[numeric_word];
      if(!decode_owned_path(impl_->graph,value,path,err,false)||!workspace.lookup_rs_part_bank(names[0],bank_handle,err)||
          !workspace.checkpoint_rs_part_bank(bank_handle,path,policy,limits,report,err))return failed();
      ++impl_->committed;
      if(output){
        written=fprintf(output,"rs_part_bank_checkpoint %s status=complete scope=part_family_process_persistent format=%s between_operations=1",names[0],
          report.wire_version==4?"larch3_part_bank_v4":report.wire_version==3?"larch3_part_bank_v3":report.wire_version==2?"larch3_part_bank_v2":"larch3_part_bank_v1");
        const response_number fields[]{{"temporary_created",report.temp_created},{"temporary_cleaned",report.temp_cleaned},
          {"continuation_saved",report.continuation_saved},{"source_scores_reused",report.source_scores_reused},
          {"source_scores_fresh",report.source_scores_fresh},{"reload_scores_fresh",report.reload_scores_fresh},
          {"source_receipt_work",report.source_receipt_work}};
        const response_number accumulation_fields[]{{"accumulation_saved",report.accumulation_saved}};
        if(written>=0&&(!part_bank_response_file(output,workspace,report)||
            !part_bank_response_file_budget(output,report.writer,"writer")||
            !part_bank_response_file_budget(output,report.reload_graph,"reload_graph")||
            !part_bank_response_file_budget(output,report.reload_fold,"reload_fold")||
            !part_bank_response_file_budget(output,report.query,"query")||
            !response_numbers(output,fields,sizeof(fields)/sizeof(*fields),report.wire_version!=4)||
            (report.wire_version==4&&(!part_bank_response_accumulation_file(output,report)||
              !response_numbers(output,accumulation_fields,sizeof(accumulation_fields)/sizeof(*accumulation_fields))))))written=-1;
      }
    } else if (kind==command_kind::stats&&query==grammar_detail::object_query::rs_part_bank_restore) {
      rs_part_bank_handle bank_handle{};resident_rs_part_bank_restore_report report{};
      if(!decode_owned_path(impl_->graph,value,path,err,false)||
          !workspace.restore_rs_part_bank(names[0],path,{},bank_handle,report,err))return failed();
      ++impl_->committed;
      if(output){
        written=fprintf(output,"rs_part_bank_restore %s status=ready scope=part_family_process_persistent format=%s between_operations=1",names[0],
          report.wire_version==4?"larch3_part_bank_v4":report.wire_version==3?"larch3_part_bank_v3":report.wire_version==2?"larch3_part_bank_v2":"larch3_part_bank_v1");
        const response_number fields[]{{"continuation_restored",report.continuation_restored}};
        const response_number accumulation_fields[]{{"accumulation_decoded",report.accumulation_decoded},
          {"accumulation_restored",report.accumulation_restored}};
        if(written>=0&&(!part_bank_response_file(output,workspace,report)||
            !part_bank_response_file_budget(output,report.controller,"restore_controller")||
            !part_bank_response_file_budget(output,report.backing,"backing")||
            !part_bank_response_file_budget(output,report.reload_graph,"reload_graph")||
            !part_bank_response_file_budget(output,report.query,"query")||
            !response_numbers(output,fields,sizeof(fields)/sizeof(*fields),report.wire_version!=4)||
            (report.wire_version==4&&(!part_bank_response_accumulation_file(output,report)||
              !response_numbers(output,accumulation_fields,sizeof(accumulation_fields)/sizeof(*accumulation_fields))))))written=-1;
      }
    } else if (kind==command_kind::stats&&query==grammar_detail::object_query::rs_checkpoint_continuation) {
      rs_fold_handle fold{};resident_rs_search_checkpoint_report report{};
      if(!decode_owned_path(impl_->graph,value,path,err,false)||!workspace.lookup_rs_fold(names[0],fold,err)||
          !workspace.checkpoint_rs_sampled_search(fold,path,{},report,err))return failed();
      ++impl_->committed;
      if(output){
        written=fprintf(output,"rs_checkpoint %s status=complete scope=sampled_search_completed_boundary format=larch3_search_v1 normalization=%s topology=explicit_binary",
          names[0],normalization_name(report.checkpoint.normalization));
        const response_number fields[]{
          {"wire_version",report.wire_version},{"wire_bytes",report.wire_bytes},{"mapped_bytes",report.mapped_bytes},
          {"total",report.checkpoint.source_score.score},{"ua",report.checkpoint.source_score.ua_score},
          {"verified_total",report.checkpoint.reload_score.score},{"verified_ua",report.checkpoint.reload_score.ua_score},
          {"source_score_completed",report.checkpoint.source_score.completed},{"reload_score_completed",report.checkpoint.reload_score.completed},
          {"source_score_work",report.checkpoint.source_score.work},{"reload_score_work",report.checkpoint.reload_score.work},
          {"nodes",report.checkpoint.nodes},{"edges",report.checkpoint.edges},{"logical_leaves",report.checkpoint.logical_leaves},
          {"sites",report.checkpoint.sites},{"classes",report.checkpoint.classes},
          {"work",report.work},{"native_work",report.native_work},{"frame_work",report.frame_work},
          {"max_work",report.max_work},{"max_output_bytes",report.max_output_bytes},{"reserved_bytes",report.reserved_bytes},
          {"cursor_copy_bytes",report.cursor_copy_bytes},{"continuation_saved",report.continuation_saved},
          {"temporary_created",report.temp_created},{"temporary_cleaned",report.temp_cleaned},
          {"completed",report.completed},{"published",report.published},{"total_ns",report.total_ns}
        };
        if(written>=0&&(!response_numbers(output,fields,sizeof(fields)/sizeof(*fields),false)||
            !sampled_search_cursor_response(output,report.cursor,"cursor_")||
            !part_bank_response_file_budget(output,report.writer,"writer")||
            !part_bank_response_file_budget(output,report.reload_graph,"reload_graph")||
            !part_bank_response_file_budget(output,report.reload_fold,"reload_fold")||
            !part_bank_response_file_budget(output,report.query,"query")||fputc('\n',output)==EOF))written=-1;
      }
    } else if (kind==command_kind::stats&&query==grammar_detail::object_query::rs_search_restore) {
      rs_fold_handle fold{};resident_rs_search_restore_report report{};
      if(!decode_owned_path(impl_->graph,value,path,err,false)||
          !workspace.restore_rs_sampled_search(names[0],path,{},fold,report,err))return failed();
      ++impl_->committed;
      if(output){
        written=fprintf(output,"rs_search_restore %s status=ready scope=sampled_search_completed_boundary format=larch3_search_v1 normalization=%s topology=explicit_binary",
          names[0],normalization_name(report.preparation.normalization));
        const response_number fields[]{
          {"wire_version",report.wire_version},{"wire_bytes",report.wire_bytes},{"mapped_bytes",report.mapped_bytes},
          {"total",report.verification.score},{"ua",report.verification.ua_score},{"verified",report.verification.completed},
          {"nodes",report.verification.nodes},{"edges",report.verification.edges},{"logical_leaves",report.verification.logical_leaves},
          {"sites",report.verification.sites},{"classes",report.verification.classes},
          {"work",report.work},{"decode_work",report.decode_work},{"preparation_work",report.preparation_work},
          {"verification_work",report.verification_work},{"max_work",report.max_work},{"max_output_bytes",report.max_output_bytes},
          {"reserved_bytes",report.reserved_bytes},{"cursor_copy_bytes",report.cursor_copy_bytes},
          {"continuation_restored",report.continuation_restored},{"completed",report.completed},{"published",report.published},{"total_ns",report.total_ns}
        };
        if(written>=0&&(!response_numbers(output,fields,sizeof(fields)/sizeof(*fields),false)||
            !sampled_search_cursor_response(output,report.cursor,"cursor_")||
            !part_bank_response_file_budget(output,report.backing,"backing")||
            !part_bank_response_file_budget(output,report.reload_graph,"reload_graph")||
            !part_bank_response_file_budget(output,report.query,"query")||fputc('\n',output)==EOF))written=-1;
      }
    } else if (kind==command_kind::stats&&query==grammar_detail::object_query::rs_checkpoint) {
      rs_fold_handle fold{};resident_rs_checkpoint_report report{};
      if(!decode_owned_path(impl_->graph,value,path,err,false)||!workspace.lookup_rs_fold(names[0],fold,err)||
          !workspace.rs_checkpoint(fold,path,{},report,err))return failed();
      ++impl_->committed;
      if(output){
        written=fprintf(output,"rs_checkpoint %s status=complete scope=fixed_witness_process_persistent format=native normalization=%s reload_normalization=%s topology=explicit_binary",
          names[0],normalization_name(report.checkpoint.normalization),normalization_name(report.checkpoint.reload_normalization));
        const auto& result=report.checkpoint;
        const response_number fields[]{
          {"total",result.source_score.score},{"ua",result.source_score.ua_score},
          {"verified_total",result.reload_score.score},{"verified_ua",result.reload_score.ua_score},
          {"source_score_completed",result.source_score.completed},{"reload_score_completed",result.reload_score.completed},
          {"compatibility_completed",result.compatibility.completed},{"observations_compatible",result.compatibility.compatible},
          {"nodes",result.nodes},{"edges",result.edges},{"logical_leaves",result.logical_leaves},
          {"sites",result.sites},{"classes",result.classes},{"sparse_entries",result.sparse_entries},{"name_bytes",result.name_bytes},
          {"work",result.work},{"plan_work",result.plan_work},{"write_work",result.write_work},
          {"reload_fold_work",result.reload_work},{"comparison_work",result.comparison_work},{"topology_work",result.topology_work},
          {"verification_work",result.verification_work},{"source_score_work",result.source_score.work},
          {"reload_score_work",result.reload_score.work},{"loader_work_metered",0},{"loader_midcall_cancellation",0},
          {"mapped_bytes",result.mapped_bytes},{"reload_nodes",result.reload_nodes},{"reload_edges",result.reload_edges},
          {"mutations",result.wire.mutations},{"alleles",result.wire.alleles},{"encoded_bytes",result.wire.encoded_bytes},
          {"bytes_written",result.wire.bytes_written},{"write_calls",result.wire.write_calls},{"buffer_bytes",result.wire.buffer_bytes},
          {"writer_scratch_charge_bytes",result.wire.scratch_charge_bytes},
          {"max_work",report.max_work},{"max_output_bytes",report.max_output_bytes},{"max_record_bytes",report.max_record_bytes},
          {"max_nodes",report.max_nodes},{"max_edges",report.max_edges},{"reserved_bytes",report.reserved_bytes},
          {"writer_limit_bytes",report.writer.limit_bytes},{"writer_current_bytes",report.writer.current_bytes},
          {"writer_peak_bytes",report.writer.peak_bytes},{"writer_scratch_peak_bytes",report.writer.scratch_peak_bytes},
          {"writer_allocations",report.writer.allocations},{"writer_tracked_copy_bytes",report.writer.tracked_copy_bytes},
          {"reload_graph_limit_bytes",report.reload_graph.limit_bytes},{"reload_graph_current_bytes",report.reload_graph.current_bytes},
          {"reload_graph_peak_bytes",report.reload_graph.peak_bytes},{"reload_graph_scratch_peak_bytes",report.reload_graph.scratch_peak_bytes},
          {"reload_graph_allocations",report.reload_graph.allocations},{"reload_graph_tracked_copy_bytes",report.reload_graph.tracked_copy_bytes},
          {"reload_fold_limit_bytes",report.reload_fold.limit_bytes},{"reload_fold_current_bytes",report.reload_fold.current_bytes},
          {"reload_fold_peak_bytes",report.reload_fold.peak_bytes},{"reload_fold_scratch_peak_bytes",report.reload_fold.scratch_peak_bytes},
          {"reload_fold_allocations",report.reload_fold.allocations},{"reload_fold_tracked_copy_bytes",report.reload_fold.tracked_copy_bytes},
          {"query_limit_bytes",report.query.limit_bytes},{"query_current_bytes",report.query.current_bytes},
          {"query_peak_bytes",report.query.peak_bytes},{"query_scratch_peak_bytes",report.query.scratch_peak_bytes},
          {"query_allocations",report.query.allocations},{"query_tracked_copy_bytes",report.query.tracked_copy_bytes},
          {"attempted",report.attempted},{"completed",report.completed},{"verified",result.verified},
          {"published",result.published},{"total_ns",report.total_ns}
        };
        if(written>=0&&(!response_numbers(output,fields,sizeof(fields)/sizeof(*fields),false)||fputc('\n',output)==EOF))written=-1;
      }
    } else if (kind == command_kind::stats) {
      if (!workspace.lookup(names[0], handle, err) || !workspace.inspect(handle, stats, err)) return failed();
      ++impl_->committed;
      if (output) written = fprintf(output, "stats %s handle=%u:%llu nodes=%llu edges=%llu mutations=%llu workspace_owned_bytes=%llu load=%llu kind=%u reserved_bytes=%llu", names[0],
        handle.slot, (unsigned long long)handle.generation, (unsigned long long)stats.nodes, (unsigned long long)stats.edges,
        (unsigned long long)stats.mutations, (unsigned long long)stats.owned_bytes, (unsigned long long)stats.load_number,
        unsigned(stats.kind), (unsigned long long)workspace.reserved_bytes());
      if (output && written>=0 && stats.native_clade_groups_repaired)
        written= fprintf(output," native_clade_groups_repaired=%llu native_clade_edges_reassigned=%llu native_clade_repair_work=%llu",
          (unsigned long long)stats.native_clade_groups_repaired,(unsigned long long)stats.native_clade_edges_reassigned,
          (unsigned long long)stats.native_clade_repair_work);
      if (output && written>=0 && fputc('\n',output)==EOF) written=-1;
    } else if (kind == command_kind::merge_clades || kind == command_kind::merge_clades_into) {
      const bool into = kind == command_kind::merge_clades_into;
      resident_clade_merge_request requests[3]{};
      resident_clade_merge_into_report fused{};
      auto& report = fused.clades;
      object_handle base{};
      if (into && !workspace.lookup(names[1], base, err)) return failed();
      if (!workspace.lookup(names[into ? 2 : 1], source_handle, err)) return failed();
      for (size_t i = 0; i < expected.numbers; ++i) {
        requests[i].node = numbers[i];
        if (!workspace.lookup(names[i + (into ? 3 : 2)], requests[i].fragment, err)) return failed();
      }
      const bool merged = into
        ? workspace.merge_clades_into(names[0], base, source_handle, requests, expected.numbers, handle, fused, err)
        : workspace.merge_clades(names[0], source_handle, requests, expected.numbers, handle, report, err);
      if (!merged) return failed();
      ++impl_->committed; // ALL independent variants precede ONE publication response.
      if (output) {
        const auto& atlas = report.atlas; const auto& merge = report.merge; const auto& validation = report.validation;
        const auto& controller = report.controller; const auto& merger = report.merger; const auto& owned = report.output;
        const response_number summary[]{
          {"handle_slot",handle.slot},{"handle_generation",handle.generation},
          {"parent_slot",report.parent.slot},{"parent_generation",report.parent.generation},
          {"count",report.count},{"added",report.added},{"reserved_bytes",report.reserved_bytes},
          {"output_nodes",report.output_nodes},{"output_edges",report.output_edges},
          {"output_mutations",report.output_mutations},{"output_alleles",report.output_alleles},
          {"workers_requested",report.workers_requested},{"workers_used",report.workers_used},
          {"atlas_prepared",report.atlas_prepared},{"merger_initialized",report.merger_initialized},{"source_bound",report.source_bound},
          {"snapshot_attempted",report.snapshot_attempted},{"snapshot_complete",report.snapshot_complete},
          {"validated",report.validated},{"published",report.published},{"cancelled",report.cancelled},
          {"atlas_prepare_ns",report.atlas_prepare_ns},{"initialize_ns",report.initialize_ns},{"bind_ns",report.bind_ns},
          {"validation_ns",report.validation_ns},{"total_ns",report.total_ns},
          {"atlas_nodes",atlas.nodes},{"atlas_edges",atlas.edges},{"atlas_leaves",atlas.leaves},{"atlas_index_bytes",atlas.index_bytes},
          {"atlas_validation_ns",atlas.validation_ns},{"atlas_plan_ns",atlas.plan_ns},{"atlas_total_ns",atlas.total_ns},
          {"graphs_added",merge.graphs_added},{"source_nodes",merge.source_nodes},{"source_edges",merge.source_edges},
          {"duplicate_nodes",merge.duplicate_nodes},{"duplicate_edges",merge.duplicate_edges},
          {"unique_leaf_sets",merge.unique_leaf_sets},{"unique_partitions",merge.unique_partitions},
          {"merge_index_bytes",merge.index_bytes},{"stored_genome_nodes",merge.stored_genome_nodes},{"stored_genome_entries",merge.stored_genome_entries},
          {"add_calls",merge.add_calls},{"add_successes",merge.add_successes},{"add_failures",merge.add_failures},
          {"anchored_calls",merge.anchored_calls},{"anchored_successes",merge.anchored_successes},{"anchored_failures",merge.anchored_failures},
          {"anchored_local_nodes",merge.anchored_local_nodes},{"anchored_local_edges",merge.anchored_local_edges},{"anchored_clade_edges",merge.anchored_clade_edges},
          {"anchored_outside_node_scans",merge.anchored_outside_node_scans},{"anchored_outside_edge_scans",merge.anchored_outside_edge_scans},
          {"anchored_outside_nodes",merge.anchored_outside_nodes},{"anchored_outside_edges",merge.anchored_outside_edges},
          {"anchored_logical_nodes",merge.anchored_logical_nodes},{"anchored_logical_edges",merge.anchored_logical_edges},
          {"anchored_map_bytes",merge.anchored_map_bytes},
          {"snapshot_calls",merge.snapshot_calls},{"snapshot_failures",merge.snapshot_failures},
          {"add_rank_sort_calls",merge.add_rank_sort_calls},{"add_rank_sort_comparisons",merge.add_rank_sort_comparisons},
          {"add_rank_sort_workspace_bytes",merge.add_rank_sort_workspace_bytes},
          {"merge_add_attempt_ns",merge.add_attempt_ns},{"merge_add_ranks_ns",merge.add_ranks_ns},
          {"merge_anchored_attempt_ns",merge.anchored_attempt_ns},{"merge_anchored_bind_ns",merge.anchored_bind_ns},
          {"merge_anchored_mapping_ns",merge.anchored_mapping_ns},{"merge_anchored_local_ns",merge.anchored_local_ns},
          {"merge_anchored_count_ns",merge.anchored_count_ns},{"merge_snapshot_ns",merge.snapshot_ns},
          {"tree_fast_path",validation.tree_fast_path},{"nodes_checked",validation.nodes_checked},{"edges_checked",validation.edges_checked},
          {"leaf_set_nodes",validation.leaf_set_nodes},{"leaf_set_index_bytes",validation.leaf_set_index_bytes},{"leaf_union_visits",validation.leaf_union_visits},
          {"leaf_multiway_calls",validation.leaf_multiway_calls},{"leaf_multiway_operands",validation.leaf_multiway_operands},
          {"leaf_multiway_node_visits",validation.leaf_multiway_node_visits},{"leaf_multiway_new_branches",validation.leaf_multiway_new_branches},
          {"leaf_multiway_workspace_bytes",validation.leaf_multiway_workspace_bytes},
          {"genome_branch_visits",validation.genome_branch_visits},{"genome_leaf_visits",validation.genome_leaf_visits},
          {"genome_shared_subtrees_skipped",validation.genome_shared_subtrees_skipped},{"genome_shared_entries_skipped",validation.genome_shared_entries_skipped},
          {"controller_limit_bytes",controller.limit_bytes},{"controller_current_bytes",controller.current_bytes},
          {"controller_peak_bytes",controller.peak_bytes},{"controller_scratch_peak_bytes",controller.scratch_peak_bytes},
          {"controller_allocations",controller.allocations},{"controller_tracked_copy_bytes",controller.tracked_copy_bytes},
          {"merger_limit_bytes",merger.limit_bytes},{"merger_current_bytes",merger.current_bytes},
          {"merger_peak_bytes",merger.peak_bytes},{"merger_scratch_peak_bytes",merger.scratch_peak_bytes},
          {"merger_allocations",merger.allocations},{"merger_tracked_copy_bytes",merger.tracked_copy_bytes},
          {"output_limit_bytes",owned.limit_bytes},{"output_current_bytes",owned.current_bytes},
          {"output_peak_bytes",owned.peak_bytes},{"output_scratch_peak_bytes",owned.scratch_peak_bytes},
          {"output_allocations",owned.allocations},{"output_tracked_copy_bytes",owned.tracked_copy_bytes}
        };
        const auto* label = into ? "merge_clades_into" : "merge_clades";
        if (fprintf(output,"%s %s",label,names[0]) < 0 || !response_numbers(output,summary,sizeof(summary)/sizeof(*summary),!into)) written=-1;
        if (into && written >= 0) {
          const auto& input = fused.base;
          const response_number fields[]{
            {"base_slot",input.source.slot},{"base_generation",input.source.generation},
            {"base_attempted",input.attempted},{"base_added",input.added},
            {"base_problem",uint64_t(input.problem)},{"base_problem_offset",input.problem_offset},{"base_add_ns",input.add_ns}
          };
          if (!response_numbers(output,fields,sizeof(fields)/sizeof(*fields))) written=-1;
        }
        for (size_t i = 0; i < report.count && written >= 0; ++i) {
          const auto& request = report.requests[i];
          const response_number row[]{
            {"input",i},{"fragment_slot",request.fragment.slot},{"fragment_generation",request.fragment.generation},
            {"source_node",request.source_node},{"source_parent",request.source_parent},{"source_edge",request.source_edge},
            {"preorder_begin",request.preorder_begin},{"preorder_end",request.preorder_end},
            {"subtree_nodes",request.subtree_nodes},{"subtree_leaves",request.subtree_leaves},{"boundary_entries",request.boundary_entries},
            {"anchor_prepared",request.anchor_prepared},{"attempted",request.attempted},{"added",request.added},
            {"problem",uint64_t(request.problem)},{"problem_offset",request.problem_offset},
            {"anchor_prepare_ns",request.anchor_prepare_ns},{"add_ns",request.add_ns}
          };
          if (fprintf(output,"%s_request %s",label,names[0]) < 0 || !response_numbers(output,row,sizeof(row)/sizeof(*row))) written=-1;
        }
      }
    } else if (kind == command_kind::merge_clade) {
      object_handle fragment_handle{}; resident_clade_merge_report report{};
      if (!workspace.lookup(names[1], source_handle, err) || !workspace.lookup(names[2], fragment_handle, err) ||
          !workspace.merge_clade(names[0], source_handle, numbers[0], fragment_handle, handle, report, err)) return failed();
      ++impl_->committed; // The independently owned complete DAG is published.
      if (output) {
        const auto& atlas = report.atlas; const auto& merge = report.merge; const auto& validation = report.validation;
        const auto& controller = report.controller; const auto& merger = report.merger; const auto& owned = report.output;
        const response_number summary[]{
          {"handle_slot",handle.slot},{"handle_generation",handle.generation},
          {"parent_slot",report.parent.slot},{"parent_generation",report.parent.generation},
          {"fragment_slot",report.fragment.slot},{"fragment_generation",report.fragment.generation},
          {"source_node",report.source_node},{"source_parent",report.source_parent},{"source_edge",report.source_edge},
          {"preorder_begin",report.preorder_begin},{"preorder_end",report.preorder_end},
          {"subtree_nodes",report.subtree_nodes},{"subtree_leaves",report.subtree_leaves},{"boundary_entries",report.boundary_entries},
          {"reserved_bytes",report.reserved_bytes},
          {"output_nodes",report.output_nodes},{"output_edges",report.output_edges},
          {"output_mutations",report.output_mutations},{"output_alleles",report.output_alleles},
          {"workers_requested",report.workers_requested},{"workers_used",report.workers_used},
          {"atlas_prepared",report.atlas_prepared},{"merger_initialized",report.merger_initialized},{"source_bound",report.source_bound},
          {"anchor_prepared",report.anchor_prepared},{"added",report.added},{"snapshot_attempted",report.snapshot_attempted},
          {"snapshot_complete",report.snapshot_complete},{"validated",report.validated},{"published",report.published},{"cancelled",report.cancelled},
          {"atlas_prepare_ns",report.atlas_prepare_ns},{"initialize_ns",report.initialize_ns},{"bind_ns",report.bind_ns},
          {"anchor_prepare_ns",report.anchor_prepare_ns},{"add_ns",report.add_ns},{"validation_ns",report.validation_ns},{"total_ns",report.total_ns},
          {"atlas_nodes",atlas.nodes},{"atlas_edges",atlas.edges},{"atlas_leaves",atlas.leaves},{"atlas_index_bytes",atlas.index_bytes},
          {"atlas_validation_ns",atlas.validation_ns},{"atlas_plan_ns",atlas.plan_ns},{"atlas_total_ns",atlas.total_ns},
          {"graphs_added",merge.graphs_added},{"source_nodes",merge.source_nodes},{"source_edges",merge.source_edges},
          {"duplicate_nodes",merge.duplicate_nodes},{"duplicate_edges",merge.duplicate_edges},
          {"unique_leaf_sets",merge.unique_leaf_sets},{"unique_partitions",merge.unique_partitions},
          {"merge_index_bytes",merge.index_bytes},{"stored_genome_nodes",merge.stored_genome_nodes},{"stored_genome_entries",merge.stored_genome_entries},
          {"add_calls",merge.add_calls},{"add_successes",merge.add_successes},{"add_failures",merge.add_failures},
          {"anchored_calls",merge.anchored_calls},{"anchored_successes",merge.anchored_successes},{"anchored_failures",merge.anchored_failures},
          {"anchored_local_nodes",merge.anchored_local_nodes},{"anchored_local_edges",merge.anchored_local_edges},{"anchored_clade_edges",merge.anchored_clade_edges},
          {"anchored_outside_node_scans",merge.anchored_outside_node_scans},{"anchored_outside_edge_scans",merge.anchored_outside_edge_scans},
          {"anchored_outside_nodes",merge.anchored_outside_nodes},{"anchored_outside_edges",merge.anchored_outside_edges},
          {"anchored_logical_nodes",merge.anchored_logical_nodes},{"anchored_logical_edges",merge.anchored_logical_edges},
          {"anchored_map_bytes",merge.anchored_map_bytes},
          {"snapshot_calls",merge.snapshot_calls},{"snapshot_failures",merge.snapshot_failures},
          {"add_rank_sort_calls",merge.add_rank_sort_calls},{"add_rank_sort_comparisons",merge.add_rank_sort_comparisons},
          {"add_rank_sort_workspace_bytes",merge.add_rank_sort_workspace_bytes},
          {"merge_add_attempt_ns",merge.add_attempt_ns},{"merge_add_ranks_ns",merge.add_ranks_ns},
          {"merge_anchored_attempt_ns",merge.anchored_attempt_ns},{"merge_anchored_bind_ns",merge.anchored_bind_ns},
          {"merge_anchored_mapping_ns",merge.anchored_mapping_ns},{"merge_anchored_local_ns",merge.anchored_local_ns},
          {"merge_anchored_count_ns",merge.anchored_count_ns},{"merge_snapshot_ns",merge.snapshot_ns},
          {"tree_fast_path",validation.tree_fast_path},{"nodes_checked",validation.nodes_checked},{"edges_checked",validation.edges_checked},
          {"leaf_set_nodes",validation.leaf_set_nodes},{"leaf_set_index_bytes",validation.leaf_set_index_bytes},{"leaf_union_visits",validation.leaf_union_visits},
          {"leaf_multiway_calls",validation.leaf_multiway_calls},{"leaf_multiway_operands",validation.leaf_multiway_operands},
          {"leaf_multiway_node_visits",validation.leaf_multiway_node_visits},{"leaf_multiway_new_branches",validation.leaf_multiway_new_branches},
          {"leaf_multiway_workspace_bytes",validation.leaf_multiway_workspace_bytes},
          {"genome_branch_visits",validation.genome_branch_visits},{"genome_leaf_visits",validation.genome_leaf_visits},
          {"genome_shared_subtrees_skipped",validation.genome_shared_subtrees_skipped},{"genome_shared_entries_skipped",validation.genome_shared_entries_skipped},
          {"controller_limit_bytes",controller.limit_bytes},{"controller_current_bytes",controller.current_bytes},
          {"controller_peak_bytes",controller.peak_bytes},{"controller_scratch_peak_bytes",controller.scratch_peak_bytes},
          {"controller_allocations",controller.allocations},{"controller_tracked_copy_bytes",controller.tracked_copy_bytes},
          {"merger_limit_bytes",merger.limit_bytes},{"merger_current_bytes",merger.current_bytes},
          {"merger_peak_bytes",merger.peak_bytes},{"merger_scratch_peak_bytes",merger.scratch_peak_bytes},
          {"merger_allocations",merger.allocations},{"merger_tracked_copy_bytes",merger.tracked_copy_bytes},
          {"output_limit_bytes",owned.limit_bytes},{"output_current_bytes",owned.current_bytes},
          {"output_peak_bytes",owned.peak_bytes},{"output_scratch_peak_bytes",owned.scratch_peak_bytes},
          {"output_allocations",owned.allocations},{"output_tracked_copy_bytes",owned.tracked_copy_bytes}
        };
        if (fprintf(output,"merge_clade %s",names[0]) < 0 || !response_numbers(output,summary,sizeof(summary)/sizeof(*summary))) written=-1;
      }
    } else if (kind == command_kind::extract_many) {
      object_handle outputs[4]{}; resident_extraction_batch_report report{};
      if (!workspace.lookup(names[1], source_handle, err) ||
          !workspace.extract_clades(names[0], source_handle, numbers, expected.numbers, outputs, report, err)) return failed();
      ++impl_->committed; // ALL verified independent fragments are published.
      if (output) {
        const auto& atlas = report.atlas; const auto& controller = report.controller;
        const response_number summary[]{
          {"source_slot",report.source.slot},{"source_generation",report.source.generation},
          {"count",report.count},{"published",report.published},{"reserved_bytes",report.reserved_bytes},
          {"atlas_prepared",report.atlas_prepared},{"cancelled",report.cancelled},
          {"atlas_nodes",atlas.nodes},{"atlas_edges",atlas.edges},{"atlas_leaves",atlas.leaves},{"atlas_index_bytes",atlas.index_bytes},
          {"atlas_validation_ns",atlas.validation_ns},{"atlas_plan_ns",atlas.plan_ns},{"atlas_total_ns",atlas.total_ns},
          {"atlas_prepare_ns",report.atlas_prepare_ns},{"total_ns",report.total_ns},
          {"controller_limit_bytes",controller.limit_bytes},{"controller_current_bytes",controller.current_bytes},
          {"controller_peak_bytes",controller.peak_bytes},{"controller_scratch_peak_bytes",controller.scratch_peak_bytes},
          {"controller_allocations",controller.allocations},{"controller_tracked_copy_bytes",controller.tracked_copy_bytes}
        };
        if (fprintf(output,"extract_many %s",names[0]) < 0 || !response_numbers(output,summary,sizeof(summary)/sizeof(*summary))) written=-1;
        for (size_t i = 0; i < report.count && written >= 0; ++i) {
          const auto& job = report.jobs[i]; const auto& extraction = job.extraction; const auto& owned = job.output;
          const response_number row[]{
            {"input",i},{"handle_slot",job.handle.slot},{"handle_generation",job.handle.generation},
            {"source_node",job.source_node},{"source_parent",job.source_parent},{"source_edge",job.source_edge},
            {"preorder_begin",job.preorder_begin},{"preorder_end",job.preorder_end},
            {"subtree_nodes",job.subtree_nodes},{"subtree_leaves",job.subtree_leaves},{"boundary_entries",job.boundary_entries},
            {"anchor_prepared",job.anchor_prepared},{"extracted",job.extracted},{"verified",job.verified},
            {"published",job.published},{"cancelled",job.cancelled},
            {"problem",uint64_t(job.problem)},{"problem_offset",job.problem_offset},
            {"anchor_prepare_ns",job.anchor_prepare_ns},{"extract_ns",job.extract_ns},{"verification_ns",job.verification_ns},
            {"extraction_nodes",extraction.nodes},{"extraction_edges",extraction.edges},{"extraction_leaves",extraction.leaves},
            {"output_mutations",job.output_mutations},{"output_alleles",job.output_alleles},
            {"extraction_workspace_bytes",extraction.workspace_bytes},{"extraction_payload_copied_bytes",extraction.payload_copied_bytes},
            {"extraction_plan_ns",extraction.plan_ns},{"extraction_emit_ns",extraction.emit_ns},
            {"extraction_finalize_ns",extraction.finalize_ns},{"extraction_total_ns",extraction.total_ns},
            {"output_limit_bytes",owned.limit_bytes},{"output_current_bytes",owned.current_bytes},
            {"output_peak_bytes",owned.peak_bytes},{"output_scratch_peak_bytes",owned.scratch_peak_bytes},
            {"output_allocations",owned.allocations},{"output_tracked_copy_bytes",owned.tracked_copy_bytes}
          };
          if (fprintf(output,"extract_job %s_%llu",names[0],(unsigned long long)i) < 0 ||
              !response_numbers(output,row,sizeof(row)/sizeof(*row))) written=-1;
        }
      }
    } else if (kind == command_kind::extract) {
      resident_extraction_report report{};
      if (!workspace.lookup(names[1], source_handle, err) ||
          !workspace.extract_clade(names[0], source_handle, numbers[0], handle, report, err)) return failed();
      ++impl_->committed; // The independently owned fragment already exists.
      if (output) {
        const auto& atlas = report.atlas; const auto& extraction = report.extraction;
        const auto& controller = report.controller; const auto& owned = report.output;
        const response_number fields[]{
          {"handle_slot",handle.slot},{"handle_generation",handle.generation},
          {"source_slot",report.source.slot},{"source_generation",report.source.generation},
          {"source_node",report.source_node},{"source_parent",report.source_parent},{"source_edge",report.source_edge},
          {"preorder_begin",report.preorder_begin},{"preorder_end",report.preorder_end},
          {"subtree_nodes",report.subtree_nodes},{"subtree_leaves",report.subtree_leaves},
          {"boundary_entries",report.boundary_entries},{"reserved_bytes",report.reserved_bytes},
          {"atlas_prepared",report.atlas_prepared},{"anchor_prepared",report.anchor_prepared},
          {"extracted",report.extracted},{"verified",report.verified},{"published",report.published},{"cancelled",report.cancelled},
          {"atlas_nodes",atlas.nodes},{"atlas_edges",atlas.edges},{"atlas_leaves",atlas.leaves},{"atlas_index_bytes",atlas.index_bytes},
          {"atlas_validation_ns",atlas.validation_ns},{"atlas_plan_ns",atlas.plan_ns},{"atlas_total_ns",atlas.total_ns},
          {"atlas_prepare_ns",report.atlas_prepare_ns},{"anchor_prepare_ns",report.anchor_prepare_ns},
          {"extract_ns",report.extract_ns},{"verification_ns",report.verification_ns},{"total_ns",report.total_ns},
          {"extraction_nodes",extraction.nodes},{"extraction_edges",extraction.edges},{"extraction_leaves",extraction.leaves},
          {"output_mutations",report.output_mutations},{"output_alleles",report.output_alleles},
          {"extraction_workspace_bytes",extraction.workspace_bytes},{"extraction_payload_copied_bytes",extraction.payload_copied_bytes},
          {"extraction_plan_ns",extraction.plan_ns},{"extraction_emit_ns",extraction.emit_ns},
          {"extraction_finalize_ns",extraction.finalize_ns},{"extraction_total_ns",extraction.total_ns},
          {"controller_limit_bytes",controller.limit_bytes},{"controller_current_bytes",controller.current_bytes},
          {"controller_peak_bytes",controller.peak_bytes},{"controller_scratch_peak_bytes",controller.scratch_peak_bytes},
          {"controller_allocations",controller.allocations},{"controller_tracked_copy_bytes",controller.tracked_copy_bytes},
          {"output_limit_bytes",owned.limit_bytes},{"output_current_bytes",owned.current_bytes},
          {"output_peak_bytes",owned.peak_bytes},{"output_scratch_peak_bytes",owned.scratch_peak_bytes},
          {"output_allocations",owned.allocations},{"output_tracked_copy_bytes",owned.tracked_copy_bytes}
        };
        if (fprintf(output,"extracted %s",names[0]) < 0 || !response_numbers(output,fields,sizeof(fields)/sizeof(*fields))) written=-1;
      }
    } else if (kind == command_kind::validate) {
      object_handle sources[4]{};
      // Resolve the complete list before starting any scientific work. Object
      // identifiers never substitute source-local numeric/path constants.
      for (size_t i = 0; i < expected.names; ++i)
        if (!workspace.lookup(names[i], sources[i], err)) return failed();
      resident_validation_report report{};
      if (!workspace.validate_graphs(sources, expected.names, report, err)) return failed();
      ++impl_->committed; // One joined observation precedes ALL response writes.
      if (output) {
        const auto& batch = report.batch; const auto& control = report.controller;
        written = fprintf(output,
          "validated count=%llu workers_requested=%u workers_used=%u submitted=%llu succeeded=%llu failed=%llu cancelled=%llu peak_active_job_lifetimes=%llu reserved_bytes=%llu native_aggregate_reserved_bytes=%llu control_bytes=%llu total_ns=%llu prepare_ns=%llu batch_ns=%llu controller_limit_bytes=%llu controller_current_bytes=%llu controller_peak_bytes=%llu controller_scratch_peak_bytes=%llu controller_allocations=%llu controller_tracked_copy_bytes=%llu\n",
          (unsigned long long)report.count, batch.workers_requested, batch.workers_used,
          (unsigned long long)batch.submitted, (unsigned long long)batch.succeeded,
          (unsigned long long)batch.failed, (unsigned long long)batch.cancelled,
          (unsigned long long)batch.peak_active_job_lifetimes, (unsigned long long)report.reserved_bytes,
          (unsigned long long)batch.aggregate_reserved_bytes, (unsigned long long)batch.control_bytes,
          (unsigned long long)report.total_ns, (unsigned long long)batch.prepare_ns, (unsigned long long)batch.batch_ns,
          (unsigned long long)control.limit_bytes, (unsigned long long)control.current_bytes,
          (unsigned long long)control.peak_bytes, (unsigned long long)control.scratch_peak_bytes,
          (unsigned long long)control.allocations, (unsigned long long)control.tracked_copy_bytes);
        for (size_t i = 0; i < report.count && written >= 0; ++i) {
          const auto& job = report.jobs[i]; const auto& scratch = job.scratch; const auto& validation = job.validation;
          written = fprintf(output,
            "validation_job %s input=%llu source_slot=%u source_generation=%llu status=%u problem=%u problem_offset=%llu validation_ns=%llu scratch_limit_bytes=%llu scratch_current_bytes=%llu scratch_peak_bytes=%llu scratch_tagged_peak_bytes=%llu scratch_allocations=%llu scratch_tracked_copy_bytes=%llu tree_fast_path=%u nodes_checked=%llu edges_checked=%llu leaf_set_nodes=%llu leaf_set_index_bytes=%llu leaf_union_visits=%llu leaf_multiway_calls=%llu leaf_multiway_operands=%llu leaf_multiway_node_visits=%llu leaf_multiway_new_branches=%llu leaf_multiway_workspace_bytes=%llu genome_branch_visits=%llu genome_leaf_visits=%llu genome_shared_subtrees_skipped=%llu genome_shared_entries_skipped=%llu\n",
            names[i], (unsigned long long)i, job.source.slot, (unsigned long long)job.source.generation,
            unsigned(job.status), unsigned(job.problem), (unsigned long long)job.problem_offset,
            (unsigned long long)job.validation_ns, (unsigned long long)scratch.limit_bytes,
            (unsigned long long)scratch.current_bytes, (unsigned long long)scratch.peak_bytes,
            (unsigned long long)scratch.scratch_peak_bytes, (unsigned long long)scratch.allocations,
            (unsigned long long)scratch.tracked_copy_bytes, unsigned(validation.tree_fast_path),
            (unsigned long long)validation.nodes_checked, (unsigned long long)validation.edges_checked,
            (unsigned long long)validation.leaf_set_nodes, (unsigned long long)validation.leaf_set_index_bytes,
            (unsigned long long)validation.leaf_union_visits, (unsigned long long)validation.leaf_multiway_calls,
            (unsigned long long)validation.leaf_multiway_operands, (unsigned long long)validation.leaf_multiway_node_visits,
            (unsigned long long)validation.leaf_multiway_new_branches, (unsigned long long)validation.leaf_multiway_workspace_bytes,
            (unsigned long long)validation.genome_branch_visits, (unsigned long long)validation.genome_leaf_visits,
            (unsigned long long)validation.genome_shared_subtrees_skipped, (unsigned long long)validation.genome_shared_entries_skipped);
        }
      }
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
      if (output && (!sample_response_summary(output, "sample_batch", names[0], report) ||
          !sample_response_jobs(output, "sample_job", names[0], outputs, report))) written=-1;
    } else if (kind == command_kind::sample_min_many) {
      if(value.words[grammar_detail::record_objective_word]==4){
        object_handle outputs[4]{};resident_diverse_sample_report report{};
        if(!workspace.lookup(names[1],source_handle,err)||!workspace.sample_diverse_trees(names[0],source_handle,
            numbers[0],numbers[1],numbers[2],size_t(numbers[3]),numbers[4],outputs,report,err))return failed();
        ++impl_->committed;
        if(output&&!diverse_response(output,names[0],outputs,report))written=-1;
      }else if(reference_rf){
        object_handle reference{},outputs[4]{};resident_rf_sample_report report{};
        const bool maximum=value.words[grammar_detail::record_objective_word]==3;
        if(!workspace.lookup(names[1],source_handle,err)||!workspace.lookup(names[2],reference,err)||
           !workspace.sample_rf_trees(names[0],source_handle,reference,numbers[0],numbers[1],size_t(numbers[2]),
             maximum?rf_sampling_objective::maximum_sum:rf_sampling_objective::minimum_sum,outputs,report,err))return failed();
        ++impl_->committed;
        const auto* label=maximum?"sample_rf_max_many":"sample_rf_min_many";
        if(output){
          if(!sample_response_summary(output,label,names[0],report.common,false)||!reference_rf_fields(output,reference,report.preparation)||
             !sample_response_jobs(output,maximum?"sample_rf_max_job":"sample_rf_min_job",names[0],outputs,report.common))written=-1;
          for(size_t i=0;i<report.common.count&&written>=0;++i)
            if(fprintf(output,"sample_rf_score %s input=%zu selected_rf_sum=%lld verified_rf_sum=%lld\n",names[0],i,
                (long long)report.common.jobs[i].sampling.selected_rf_sum,(long long)report.common.jobs[i].validation.selected_rf_sum)<0)written=-1;
        }
      }else{
      object_handle outputs[4]{}; resident_minimum_sample_report report{};
      const bool maximum = value.words[grammar_detail::record_objective_word] != 0;
      if (!workspace.lookup(names[1], source_handle, err) ||
          !(maximum ? workspace.sample_max_trees(names[0], source_handle, numbers[0], numbers[1], size_t(numbers[2]), outputs, report, err)
                    : workspace.sample_min_trees(names[0], source_handle, numbers[0], numbers[1], size_t(numbers[2]), outputs, report, err))) return failed();
      ++impl_->committed; // One atomic output batch, consumed before any response I/O.
      if (output && (!sample_response_summary(output, maximum ? "sample_max_many" : "sample_min_many", names[0], report.common, false) ||
          !(maximum ? sample_response_maximum(output,report) : sample_response_minimum(output, report)) ||
          !sample_response_jobs(output, maximum ? "sample_max_job" : "sample_min_job", names[0], outputs, report.common))) written=-1;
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
    } else if (kind == command_kind::merger_begin) {
      merger_handle merger{};
      resident_merger_begin_report report{};
      if (!workspace.lookup(names[1], source_handle, err) ||
          !workspace.begin_merger(names[0], source_handle, merger, report, err)) return failed();
      ++impl_->committed;
      if (output) {
        written = fprintf(output, "merger_begin %s source=%u:%llu", names[0],
          report.source.slot, (unsigned long long)report.source.generation);
        if (written >= 0 && !merger_response_status(output, report.status, false)) written=-1;
        if (written >= 0) {
          const response_number fields[]{
            {"initialized",report.initialized},{"base_attempted",report.base_attempted},
            {"base_added",report.base_added},{"cancelled",report.cancelled},
            {"initialize_ns",report.initialize_ns},{"add_ns",report.add_ns},{"total_ns",report.total_ns}
          };
          if (!response_numbers(output, fields, sizeof(fields) / sizeof(*fields))) written=-1;
        }
      }
    } else if (kind == command_kind::merger_stage) {
      merger_handle merger{};
      resident_merger_stage_report report{};
      if (!workspace.lookup_merger(names[0], merger, err) || !workspace.lookup(names[1], source_handle, err) ||
          !workspace.stage_merger(merger, source_handle, numbers[0], report, err)) return failed();
      ++impl_->committed;
      if (output) {
        written = fprintf(output, "merger_stage %s source=%u:%llu", names[0],
          report.source.slot, (unsigned long long)report.source.generation);
        if (written >= 0 && !merger_response_status(output, report.status, false)) written=-1;
        if (written >= 0) {
          const auto& stage = report.stage;
          const response_number fields[]{
            {"cancelled",report.cancelled},{"total_ns",report.total_ns},{"stage_attempted",stage.attempted},
            {"local_staged",stage.local_staged},{"retained",stage.retained},{"intent_index",stage.intent_index},
            {"stage_intent_count",stage.intent_count},{"stage_problem",uint64_t(stage.problem)},
            {"stage_problem_offset",stage.problem_offset},{"stage_total_ns",stage.total_ns}
          };
          if (!response_numbers(output, fields, sizeof(fields) / sizeof(*fields), false) ||
              !merger_response_work(output, stage.work, "stage") ||
              !subdag_response_selection(output, stage.selection)) written=-1;
        }
      }
    } else if (kind == command_kind::merger_add_prepared) {
      merger_handle merger{};
      object_handle inputs[4]{};
      resident_merger_prepared_add_report report{};
      const auto count = size_t(expected.names - 1);
      if (!workspace.lookup_merger(names[0],merger,err)) return failed();
      for (size_t i = 0; i < count; ++i)
        if (!workspace.lookup(names[i + 1],inputs[i],err)) return failed();
      if (!workspace.add_merger_prepared(merger,inputs,count,report,err)) {
        // A native public attempt can retain work or poison even when added0.
        // Guard/preparation failures have no such attempt and no durable count.
        for (size_t i = 0; i < count; ++i)
          if (report.imports[i].attempted) { ++impl_->committed; break; }
        return failed();
      }
      ++impl_->committed; // All durable imports precede response I/O, never replayed.
      if (output && !merger_prepared_add_response(output,names[0],report)) written=-1;
    } else if (kind == command_kind::merger_add) {
      merger_handle merger{};
      resident_merger_add_report report{};
      if (!workspace.lookup_merger(names[0], merger, err) || !workspace.lookup(names[1], source_handle, err) ||
          !workspace.add_merger(merger, source_handle, report, err)) return failed();
      ++impl_->committed;
      if (output) {
        const auto& input = report.input;
        written = fprintf(output, "merger_add %s source=%u:%llu", names[0],
          input.source.slot, (unsigned long long)input.source.generation);
        if (written >= 0 && !merger_response_status(output, report.status, false)) written=-1;
        if (written >= 0) {
          const response_number fields[]{
            {"attempted",input.attempted},{"added",input.added},{"add_problem",uint64_t(input.problem)},
            {"add_problem_offset",input.problem_offset},{"add_ns",input.add_ns},
            {"source_nodes",report.source_nodes},{"source_edges",report.source_edges},
            {"cancelled",report.cancelled},{"total_ns",report.total_ns}
          };
          if (!response_numbers(output, fields, sizeof(fields) / sizeof(*fields))) written=-1;
        }
      }
    } else if (kind == command_kind::merger_collect || kind == command_kind::merger_collect_neutral) {
      const bool neutral = kind == command_kind::merger_collect_neutral;
      merger_handle merger{}; resident_merger_collect_report report{};
      if (!workspace.lookup_merger(names[0],merger,err)) return failed();
      const bool collected = neutral
        ? workspace.collect_merger(merger,numbers[0],numbers[1],size_t(numbers[2]),
            numbers[3],numbers[4],numbers[5],radius_spr_collect_acceptance::nonworsening,report,err)
        : workspace.collect_merger(merger,numbers[0],numbers[1],size_t(numbers[2]),
            numbers[3],numbers[4],numbers[5],report,err);
      if (!collected) return failed();
      ++impl_->committed; // Retained mutations precede output; failed prefixes are sticky, never replayed.
      if (output && !merger_collect_response(output,names[0],report,
          neutral ? radius_spr_collect_acceptance::nonworsening : radius_spr_collect_acceptance::strict_profitable)) written=-1;
    } else if (kind == command_kind::merger_collect_all) {
      merger_handle merger{}; resident_merger_collect_all_report report{};
      if (!workspace.lookup_merger(names[0],merger,err)) return failed();
      if (!workspace.collect_merger_all(merger,numbers[0],numbers[1],size_t(numbers[2]),
          numbers[3],numbers[4],report,err)) {
        bool public_attempt{};
        for (size_t i = 0; i < 4; ++i)
          public_attempt = public_attempt || report.baseline[i].add_attempted ||
            report.last.jobs[i].assignment.add_attempted;
        if (public_attempt) ++impl_->committed;
        return failed();
      }
      ++impl_->committed; // Complete public effects precede output; never replay after I/O failure.
      if (output && !write_merger_collect_all_response(output,names[0],report)) written=-1;
    } else if ((kind==command_kind::merger_optimize_step || kind==command_kind::merger_optimize_status) &&
               random_cursor.initialized) {
      if (kind==command_kind::merger_optimize_status) {
        if (output && !write_merger_random_status_response(output,names[0],random_cursor)) written=-1;
      } else {
        resident_merger_random_chunk_report report{};
        if (!workspace.step_merger_random(cursor_merger,value.words[6],report,err)) {
          if (report.admitted) ++impl_->committed;
          return failed();
        }
        ++impl_->committed;
        if (output && !write_merger_random_chunk_response(output,names[0],false,report)) written=-1;
      }
    } else if (kind == command_kind::merger_optimize_begin || kind == command_kind::merger_optimize_step ||
               kind == command_kind::merger_optimize_drift_begin) {
      merger_handle merger{}; resident_merger_auto_chunk_report report{};
      if (!workspace.lookup_merger(names[0],merger,err)) return failed();
      const bool drift_begin=kind==command_kind::merger_optimize_drift_begin;
      const bool beginning=kind==command_kind::merger_optimize_begin || drift_begin;
      bool succeeded{};
      if (beginning) {
        const auto count=value.words[list_name_count_word];
        automatic_run_options run{}; auto& operation=run.rounds;
        run.total_iterations=value.words[11]; operation.max_iterations=1; operation.patience=value.words[12];
        operation.sample_seed=value.words[6]; operation.source_bytes=value.words[9]; operation.initial_tree_bytes=value.words[10];
        operation.selection.selection_seed=value.words[6]; operation.selection.radius=2; operation.selection.pair_cap=value.words[4];
        if (!value.words[8]) operation.selection.switch_after=__UINT64_MAX__;
        else { operation.selection.min_leaves=value.words[8]; operation.selection.max_leaves=value.words[5]; }
        operation.radii.max_stages=value.words[3]; operation.radii.refresh_whole=true;
        operation.radii.refresh_seed=value.words[6]; operation.radii.refresh_source_bytes=value.words[9];
        operation.radii.scoring.parsimony_coefficient=1; operation.radii.scoring.novelty_coefficient=0;
        operation.radii.scoring.delta_ceiling=-1; operation.radii.scoring.max_moves=1;
        if (grammar_detail::optimize_move_value(value.words[13])==grammar_detail::optimize_move_policy::all_profitable) {
          operation.move_policy=automatic_move_policy::all_profitable; operation.radii.scoring.max_moves=0;
        }
        switch (grammar_detail::optimize_sampling_value(value.words[13])) {
          case grammar_detail::optimize_sampling_mode::minimum: break;
          case grammar_detail::optimize_sampling_mode::minimum_uniform:
            operation.sampling_policy=minimum_sampling_policy::full_minimum_trees; break;
          case grammar_detail::optimize_sampling_mode::all_local:
            operation.sampling_domain=tree_sampling_domain::all_local; break;
          case grammar_detail::optimize_sampling_mode::all_uniform:
            operation.sampling_domain=tree_sampling_domain::all_uniform; break;
          case grammar_detail::optimize_sampling_mode::edge_weight:
            operation.sampling_domain=tree_sampling_domain::minimum_edge_weight; break;
          case grammar_detail::optimize_sampling_mode::edge_weight_uniform:
            operation.sampling_domain=tree_sampling_domain::minimum_edge_weight;
            operation.sampling_policy=minimum_sampling_policy::full_minimum_trees; break;
          case grammar_detail::optimize_sampling_mode::rf_minsum:
            operation.sampling_domain=tree_sampling_domain::minimum_rf_sum; break;
          case grammar_detail::optimize_sampling_mode::rf_minsum_uniform:
            operation.sampling_domain=tree_sampling_domain::minimum_rf_sum;
            operation.sampling_policy=minimum_sampling_policy::full_minimum_trees; break;
          case grammar_detail::optimize_sampling_mode::rf_maxsum:
            operation.sampling_domain=tree_sampling_domain::maximum_rf_sum; break;
          case grammar_detail::optimize_sampling_mode::rf_maxsum_uniform:
            operation.sampling_domain=tree_sampling_domain::maximum_rf_sum;
            operation.sampling_policy=minimum_sampling_policy::full_minimum_trees; break;
          case grammar_detail::optimize_sampling_mode::minimum_ua_free:
            operation.sampling_domain=tree_sampling_domain::minimum_records;
            operation.root_policy=mutation_record_root_policy::exclude_ua; break;
          case grammar_detail::optimize_sampling_mode::minimum_ua_free_uniform:
            operation.sampling_domain=tree_sampling_domain::minimum_records;
            operation.root_policy=mutation_record_root_policy::exclude_ua;
            operation.sampling_policy=minimum_sampling_policy::full_minimum_trees; break;
        }
        if (!apply_optimizer_scoring(impl_->graph,region.handle,uint64_t(kind),operation,err,region.source.begin) ||
            !apply_optimizer_execution(impl_->graph,region.handle,uint64_t(kind),size_t(count),operation,err,region.source.begin)) return failed();
        if (drift_begin) {
          const auto policy=impl_->graph.fact(region.handle,grammar_detail::optimize_drift_policy_key);
          if (!policy.present || policy.value.words[0]!=uint64_t(kind) || policy.value.words[1]>1 || policy.value.words[2]>1 ||
              policy.value.words[9]>1) {
            fail(err,errc::malformed,region.source.begin,"optimizer drift policy refinement did not complete"); return failed();
          }
          const auto& p=policy.value;
          bool valid_fanout=p.words[15]<=uint64_t(radius_spr_source_policy::identical_sibling_leaves);uint64_t fanout_bytes{};
          if (!p.words[10]) valid_fanout=valid_fanout && !p.words[11] && !p.words[12] && !p.words[13]&&!p.words[14]&&!p.words[15];
          else {
            valid_fanout=valid_fanout && p.words[9]==uint64_t(grammar_detail::optimize_drift_mode::walk_fanout) &&
              p.words[10]<=radius_spr_rank_capacity && p.words[11]>=1 && p.words[11]<=4;
            if (p.words[11]>1) valid_fanout=valid_fanout && count>=1 && count<=4 &&
              p.words[12] && p.words[13] &&
              checked_add(p.words[12],p.words[13],fanout_bytes) && checked_mul(fanout_bytes,p.words[11],fanout_bytes);
            if(p.words[14]||p.words[15])valid_fanout=valid_fanout&&p.words[11]>1;
            if(p.words[14])valid_fanout=valid_fanout&&!p.words[1]&&p.words[14]<=__SIZE_MAX__/sizeof(radius_spr_candidate);
          }
          if (!valid_fanout) {
            fail(err,errc::malformed,region.source.begin,"optimizer drift fanout policy refinement did not complete"); return failed();
          }
          auto& drift=run.drift;
          drift.enabled=true; drift.every_step=p.words[2]==uint64_t(grammar_detail::optimize_drift_emission::checkpoints);
          drift.mode=p.words[9]==uint64_t(grammar_detail::optimize_drift_mode::walk_only)
            ? automatic_drift_mode::walk_only : automatic_drift_mode::walk_fanout;
          drift.sample_seed=value.words[6]; drift.objective_source_bytes=value.words[9]; drift.max_attempts=p.words[8];
          drift.walk.radius=2; drift.walk.pair_cap=value.words[4]; drift.walk.move_seed=value.words[6];
          drift.walk.max_steps=p.words[3]; drift.walk.accept_threshold=p.words[4]; drift.walk.worsening_budget=p.words[5];
          drift.walk.selection=p.words[1]==uint64_t(grammar_detail::optimize_drift_selection::weighted)
            ? radius_spr_walk_selection::random_weighted : radius_spr_walk_selection::random_uniform;
          drift.walk.initial_temperature=double(p.words[6])/1000.0;
          drift.walk.cooling_rate=double(p.words[7])/1000000.0;
          drift.fanout.pair_cap=value.words[4]; drift.fanout.max_moves=p.words[10] ? p.words[10] : 1;
          if (p.words[10]) drift.materialization={p.words[11],p.words[12],p.words[13],p.words[14],radius_spr_source_policy(p.words[15])};
          drift.fanout_radius=fanout_radius_policy::endpoint_depth;
        }
        succeeded=workspace.begin_merger_automatic(merger,value.words[7],size_t(count),run,report,err);
      } else succeeded=workspace.step_merger_automatic(merger,value.words[6],report,err);
      if (!succeeded) {
        // An admitted error stores a terminal cursor even when no add ran.
        if (report.admitted) ++impl_->committed;
        return failed();
      }
      ++impl_->committed; // Saved progress precedes output; EPIPE cannot replay it.
      if (output && !write_merger_optimize_chunk_response(output,names[0],beginning,report)) written=-1;
    } else if (kind == command_kind::merger_optimize_status) {
      merger_handle merger{}; resident_merger_optimize_status_report report{};
      if (!workspace.lookup_merger(names[0],merger,err) || !workspace.inspect_merger_automatic(merger,report,err)) return failed();
      // Read-only status does not advance the committed-effects counter.
      if (output && !write_merger_optimize_status_response(output,names[0],report)) written=-1;
    } else if (kind == command_kind::merger_optimize_random || kind == command_kind::merger_optimize_random_begin) {
      merger_handle merger{};
      if (!workspace.lookup_merger(names[0],merger,err)) return failed();
      random_round_options operation{};
      operation.sample_seed=value.words[6]; operation.move_seed=value.words[7];
      operation.source_bytes=value.words[9]; operation.tree_bytes=value.words[10];
      operation.max_iterations=value.words[11]; operation.patience=value.words[12];
      operation.max_alternatives=value.words[3]; operation.total_attempts=value.words[4];
      switch (grammar_detail::optimize_sampling_mode(value.words[13])) {
        case grammar_detail::optimize_sampling_mode::minimum: break;
        case grammar_detail::optimize_sampling_mode::minimum_uniform:
          operation.sampling_policy=minimum_sampling_policy::full_minimum_trees; break;
        case grammar_detail::optimize_sampling_mode::all_local:
          operation.sampling_domain=tree_sampling_domain::all_local; break;
        case grammar_detail::optimize_sampling_mode::all_uniform:
          operation.sampling_domain=tree_sampling_domain::all_uniform; break;
        case grammar_detail::optimize_sampling_mode::edge_weight:
          operation.sampling_domain=tree_sampling_domain::minimum_edge_weight; break;
        case grammar_detail::optimize_sampling_mode::edge_weight_uniform:
          operation.sampling_domain=tree_sampling_domain::minimum_edge_weight;
          operation.sampling_policy=minimum_sampling_policy::full_minimum_trees; break;
        case grammar_detail::optimize_sampling_mode::rf_minsum:
          operation.sampling_domain=tree_sampling_domain::minimum_rf_sum; break;
        case grammar_detail::optimize_sampling_mode::rf_minsum_uniform:
          operation.sampling_domain=tree_sampling_domain::minimum_rf_sum;
          operation.sampling_policy=minimum_sampling_policy::full_minimum_trees; break;
        case grammar_detail::optimize_sampling_mode::rf_maxsum:
          operation.sampling_domain=tree_sampling_domain::maximum_rf_sum; break;
        case grammar_detail::optimize_sampling_mode::rf_maxsum_uniform:
          operation.sampling_domain=tree_sampling_domain::maximum_rf_sum;
          operation.sampling_policy=minimum_sampling_policy::full_minimum_trees; break;
        case grammar_detail::optimize_sampling_mode::minimum_ua_free:
          operation.root_policy=mutation_record_root_policy::exclude_ua; break;
        case grammar_detail::optimize_sampling_mode::minimum_ua_free_uniform:
          operation.root_policy=mutation_record_root_policy::exclude_ua;
          operation.sampling_policy=minimum_sampling_policy::full_minimum_trees; break;
      }
      if (kind==command_kind::merger_optimize_random_begin) {
        random_run_options run{}; run.rounds=operation; run.total_iterations=value.words[11]; run.rounds.max_iterations=1;
        resident_merger_random_chunk_report report{};
        if (!workspace.begin_merger_random(merger,value.words[8],run,report,err)) {
          if (report.admitted) ++impl_->committed;
          return failed();
        }
        ++impl_->committed; // Cursor progress precedes output even without a public import.
        if (output && !write_merger_random_chunk_response(output,names[0],true,report)) written=-1;
      } else {
        resident_merger_random_rounds_report report{};
        if (!workspace.collect_merger_random_rounds(merger,value.words[8],operation,report,err)) {
          if (report.public_add_attempts) ++impl_->committed;
          return failed();
        }
        ++impl_->committed; // Public effects precede copied response I/O and cannot replay.
        if (output && !write_merger_optimize_random_response(output,names[0],report)) written=-1;
      }
    } else if (kind == command_kind::merger_optimize) {
      merger_handle merger{}; resident_merger_auto_rounds_report report{};
      if (!workspace.lookup_merger(names[0],merger,err)) return failed();
      automatic_round_options operation{};
      operation.sample_seed=value.words[6]; operation.max_iterations=value.words[11]; operation.patience=value.words[12];
      operation.source_bytes=value.words[9]; operation.initial_tree_bytes=value.words[10];
      operation.selection.switch_after=__UINT64_MAX__; operation.selection.selection_seed=value.words[6];
      operation.selection.radius=2; operation.selection.pair_cap=value.words[4];
      operation.radii.max_stages=value.words[3]; operation.radii.refresh_whole=true;
      operation.radii.refresh_seed=value.words[6]; operation.radii.refresh_source_bytes=value.words[9];
      operation.radii.scoring.parsimony_coefficient=1; operation.radii.scoring.novelty_coefficient=0;
      operation.radii.scoring.delta_ceiling=-1; operation.radii.scoring.max_moves=value.words[5];
      if (grammar_detail::optimize_move_value(value.words[13])==grammar_detail::optimize_move_policy::all_profitable)
        operation.move_policy=automatic_move_policy::all_profitable;
      switch (grammar_detail::optimize_sampling_value(value.words[13])) {
        case grammar_detail::optimize_sampling_mode::minimum: break;
        case grammar_detail::optimize_sampling_mode::minimum_uniform:
          operation.sampling_policy=minimum_sampling_policy::full_minimum_trees; break;
        case grammar_detail::optimize_sampling_mode::all_local:
          operation.sampling_domain=tree_sampling_domain::all_local; break;
        case grammar_detail::optimize_sampling_mode::all_uniform:
          operation.sampling_domain=tree_sampling_domain::all_uniform; break;
        case grammar_detail::optimize_sampling_mode::edge_weight:
          operation.sampling_domain=tree_sampling_domain::minimum_edge_weight; break;
        case grammar_detail::optimize_sampling_mode::edge_weight_uniform:
          operation.sampling_domain=tree_sampling_domain::minimum_edge_weight;
          operation.sampling_policy=minimum_sampling_policy::full_minimum_trees; break;
        case grammar_detail::optimize_sampling_mode::rf_minsum:
          operation.sampling_domain=tree_sampling_domain::minimum_rf_sum; break;
        case grammar_detail::optimize_sampling_mode::rf_minsum_uniform:
          operation.sampling_domain=tree_sampling_domain::minimum_rf_sum;
          operation.sampling_policy=minimum_sampling_policy::full_minimum_trees; break;
        case grammar_detail::optimize_sampling_mode::rf_maxsum:
          operation.sampling_domain=tree_sampling_domain::maximum_rf_sum; break;
        case grammar_detail::optimize_sampling_mode::rf_maxsum_uniform:
          operation.sampling_domain=tree_sampling_domain::maximum_rf_sum;
          operation.sampling_policy=minimum_sampling_policy::full_minimum_trees; break;
        case grammar_detail::optimize_sampling_mode::minimum_ua_free:
          operation.sampling_domain=tree_sampling_domain::minimum_records;
          operation.root_policy=mutation_record_root_policy::exclude_ua; break;
        case grammar_detail::optimize_sampling_mode::minimum_ua_free_uniform:
          operation.sampling_domain=tree_sampling_domain::minimum_records;
          operation.root_policy=mutation_record_root_policy::exclude_ua;
          operation.sampling_policy=minimum_sampling_policy::full_minimum_trees; break;
      }
      if (!apply_optimizer_scoring(impl_->graph,region.handle,uint64_t(kind),operation,err,region.source.begin) ||
          !apply_optimizer_execution(impl_->graph,region.handle,uint64_t(kind),size_t(value.words[8]),operation,err,region.source.begin)) return failed();
      if (!workspace.collect_merger_auto_rounds(merger,value.words[7],size_t(value.words[8]),operation,report,err)) {
        if (report.public_add_attempts) ++impl_->committed;
        return failed();
      }
      ++impl_->committed; // ONE complete optimizer command precedes copied output.
      if (output && !write_merger_optimize_response(output,names[0],report)) written=-1;
    } else if (kind == command_kind::merger_collect_all_rounds) {
      merger_handle merger{}; resident_merger_collect_rounds_report report{};
      if (!workspace.lookup_merger(names[0],merger,err)) return failed();
      if (!workspace.collect_merger_all_rounds(merger,numbers[0],numbers[1],size_t(numbers[2]),
          numbers[3],numbers[4],numbers[5],numbers[6],report,err)) {
        if (report.public_add_attempts) ++impl_->committed;
        return failed();
      }
      ++impl_->committed; // All rounds form ONE command, committed before output.
      if (output && !write_merger_collect_all_rounds_response(output,names[0],report)) written=-1;
    } else if (kind == command_kind::merger_walk_neutral) {
      merger_handle merger{}; resident_merger_walk_report report{};
      if (!workspace.lookup_merger(names[0],merger,err) ||
          !workspace.walk_merger(merger,numbers[0],numbers[1],numbers[2],size_t(numbers[3]),
            numbers[4],numbers[5],numbers[6],report,err)) return failed();
      ++impl_->committed; // Public prefixes precede output and are never replayed after an I/O failure.
      if (output && !merger_walk_response(output,names[0],report)) written=-1;
    } else if (kind == command_kind::merger_walk_budgeted) {
      merger_handle merger{}; resident_merger_walk_report report{};
      if (!workspace.lookup_merger(names[0],merger,err)) return failed();
      const radius_spr_walk_options operation{
        numbers[4],numbers[5],numbers[6],numbers[1],value.words[3],value.words[4]
      };
      if (!workspace.walk_merger(merger,numbers[0],numbers[2],size_t(numbers[3]),operation,report,err)) {
        bool public_attempt{};
        for (size_t i = 0; i < 4; ++i)
          public_attempt = public_attempt || report.baseline[i].add_attempted || report.endpoint[i].add_attempted;
        if (public_attempt) ++impl_->committed;
        return failed();
      }
      ++impl_->committed; // Success/public-prefix effects precede every writer call.
      if (output && !write_merger_walk_budgeted_response(output,names[0],report)) written=-1;
    } else if (kind == command_kind::merger_walk_weighted) {
      merger_handle merger{}; resident_merger_walk_report report{};
      if (!workspace.lookup_merger(names[0],merger,err)) return failed();
      // Kind53's explicit fixed layout: word5 is TEMP_MILLI, never a count.
      const radius_spr_walk_options operation{
        numbers[4],numbers[5],numbers[6],numbers[1],value.words[3],value.words[4],
        radius_spr_walk_selection::random_weighted,
        double(value.words[5])/1000.0,double(value.words[13])/1000000.0
      };
      if (!workspace.walk_merger(merger,numbers[0],numbers[2],size_t(numbers[3]),operation,report,err)) {
        bool public_attempt{};
        for (size_t i = 0; i < 4; ++i)
          public_attempt = public_attempt || report.baseline[i].add_attempted || report.endpoint[i].add_attempted;
        if (public_attempt) ++impl_->committed;
        return failed();
      }
      ++impl_->committed; // Completed public effects precede I/O, never replayed.
      if (output && !write_merger_walk_weighted_response(output,names[0],report)) written=-1;
    } else if (kind == command_kind::merger_walk_checkpoints) {
      merger_handle merger{}; resident_merger_walk_checkpoints_report report{};
      if (!workspace.lookup_merger(names[0],merger,err)) return failed();
      const radius_spr_walk_options operation{
        numbers[4],numbers[5],numbers[6],numbers[1],value.words[3],value.words[4]
      };
      if (!workspace.walk_merger_checkpoints(merger,numbers[0],numbers[2],size_t(numbers[3]),operation,report,err)) {
        bool public_attempt{};
        for (size_t i = 0; i < 4; ++i) {
          public_attempt = public_attempt || report.baseline[i].add_attempted;
          for (size_t k = 0; k < 4; ++k)
            public_attempt = public_attempt || report.level[k].jobs[i].checkpoint.add_attempted;
        }
        if (public_attempt) ++impl_->committed;
        return failed();
      }
      ++impl_->committed; // The complete public prefix is durable before output.
      if (output && !write_merger_walk_checkpoints_response(output,names[0],report)) written=-1;
    } else if (kind == command_kind::merger_walk_fanout) {
      merger_handle merger{}; resident_merger_walk_fanout_report report{};
      if (!workspace.lookup_merger(names[0],merger,err)) return failed();
      const radius_spr_walk_options operation{
        numbers[4],numbers[5],numbers[6],numbers[1],value.words[3],value.words[4]
      };
      const radius_spr_collect_options collection{
        numbers[4],numbers[5],value.words[13],radius_spr_collect_acceptance::strict_profitable
      };
      if (!workspace.walk_merger_fanout(merger,numbers[0],numbers[2],size_t(numbers[3]),
          operation,collection,report,err)) {
        bool public_attempt{};
        for (size_t i = 0; i < 4; ++i) {
          public_attempt = public_attempt || report.common.baseline[i].add_attempted ||
            report.common.endpoint[i].add_attempted;
          for (const auto& rank : report.fanout.rank)
            public_attempt = public_attempt || rank.jobs[i].assignment.add_attempted;
        }
        if (public_attempt) ++impl_->committed;
        return failed();
      }
      ++impl_->committed; // Any public prefix is durable before the copied writer.
      if (output && !write_merger_walk_fanout_response(output,names[0],report)) written=-1;
    } else if (kind == command_kind::merger_walk_checkpoints_fanout) {
      merger_handle merger{}; resident_merger_walk_checkpoints_fanout_report report{};
      if (!workspace.lookup_merger(names[0],merger,err)) return failed();
      const radius_spr_walk_options operation{
        numbers[4],numbers[5],numbers[6],numbers[1],value.words[3],value.words[4]
      };
      const radius_spr_collect_options collection{
        numbers[4],numbers[5],value.words[13],radius_spr_collect_acceptance::strict_profitable
      };
      if (!workspace.walk_merger_checkpoints_fanout(merger,numbers[0],numbers[2],size_t(numbers[3]),
          operation,collection,report,err)) {
        bool public_attempt{};
        for (size_t i = 0; i < 4; ++i) {
          public_attempt = public_attempt || report.common.baseline[i].add_attempted;
          for (const auto& level : report.common.level)
            public_attempt = public_attempt || level.jobs[i].checkpoint.add_attempted;
          for (const auto& rank : report.fanout.rank)
            public_attempt = public_attempt || rank.jobs[i].assignment.add_attempted;
        }
        if (public_attempt) ++impl_->committed;
        return failed();
      }
      ++impl_->committed; // Every accepted public level/rank precedes output.
      if (output && !write_merger_walk_checkpoints_fanout_response(output,names[0],report)) written=-1;
    } else if (kind == command_kind::merger_stage_fragment) {
      merger_handle merger{};
      resident_merger_fragment_report report{};
      if (!workspace.lookup_merger(names[0], merger, err) || !workspace.lookup(names[1], source_handle, err) ||
          !workspace.stage_merger_fragment(merger, source_handle, report, err)) return failed();
      ++impl_->committed;
      if (output) {
        written = fprintf(output, "merger_stage_fragment %s source=%u:%llu", names[0],
          report.source.slot, (unsigned long long)report.source.generation);
        if (written >= 0 && !merger_response_status(output, report.status, false)) written=-1;
        if (written >= 0) {
          const auto& stage = report.stage;
          const response_number fields[]{
            {"cancelled",report.cancelled},{"total_ns",report.total_ns},
            {"source_nodes",stage.source_nodes},{"source_edges",stage.source_edges},
            {"stage_attempted",stage.attempted},{"stage_local_staged",stage.local_staged},
            {"stage_retained",stage.retained},{"stage_intent_index",stage.intent_index},
            {"stage_intent_count",stage.intent_count},{"stage_problem",uint64_t(stage.problem)},
            {"stage_problem_offset",stage.problem_offset},{"stage_total_ns",stage.total_ns}
          };
          if (!response_numbers(output, fields, sizeof(fields) / sizeof(*fields), false) ||
              !merger_response_work(output, stage.work, "stage") || fputc('\n', output) == EOF) written=-1;
        }
      }
    } else if (kind == command_kind::merger_publish) {
      merger_handle merger{};
      resident_merger_publish_report report{};
      if (!workspace.lookup_merger(names[1], merger, err) ||
          !workspace.publish_merger(names[0], merger, handle, report, err)) return failed();
      // Successful WAITING is consumed once too; it must not become a later
      // implicit retry when another submission stages new matching contexts.
      ++impl_->committed;
      if (output && !merger_response_publish(output, "merger_publish", names[0], names[1], handle, report)) written=-1;
    } else if (kind == command_kind::merger_publish_trimmed) {
      if(value.words[grammar_detail::record_objective_word]==7||value.words[grammar_detail::record_objective_word]==8){
        resident_spr_checkpoint_report report{};
        if(!workspace.lookup(names[1],source_handle,err))return failed();
        const bool grouped=value.words[grammar_detail::record_objective_word]==8;
        const spr_checkpoint_options operation{numbers[0],numbers[1],numbers[2],numbers[3],
          numbers[grouped?5:4],numbers[grouped?6:5],grouped?numbers[4]:1};
        if(!workspace.spr_checkpoint(names[0],source_handle,operation,handle,report,err)){
          if(report.published)++impl_->committed;
          // Paid preparation/query/packet prefixes remain observable on a
          // normal cancellation or resource refusal; no winner is fabricated.
          if(output&&report.attempted){(void)spr_checkpoint_response(output,names[0],report);(void)fflush(output);}
          return failed();
        }
        ++impl_->committed;
        if(output&&!spr_checkpoint_response(output,names[0],report))written=-1;
      }else if(value.words[grammar_detail::record_objective_word]==6){
        resident_record_histogram_report report{};histogram_row_output row_output{output,names[0]};
        record_histogram_consumer consumer{};if(output)consumer={histogram_row,&row_output};
        if(!workspace.lookup(names[0],source_handle,err))return failed();
        if(!workspace.score_histogram(source_handle,{numbers[0],numbers[1]},consumer,report,err)){
          if(report.analyzed)++impl_->committed;
          return failed();
        }
        ++impl_->committed;
        if(output&&!histogram_response(output,names[0],report))written=-1;
      }else if(value.words[grammar_detail::record_objective_word]==4||value.words[grammar_detail::record_objective_word]==5){
        const bool projection=value.words[grammar_detail::record_objective_word]==5;
        const auto* source_name=names[projection?1:0];
        penalty_row_output row_output{output,projection?"penalty_graph_row":"edge_penalty_row",names[0]};
        edge_penalty_consumer consumer{};if(output)consumer={penalty_row,&row_output};
        resident_edge_penalty_report report{};
        if(!workspace.lookup(source_name,source_handle,err))return failed();
        const bool okay=projection?workspace.penalty_graph(names[0],source_handle,handle,consumer,report,err)
          :workspace.edge_penalties(source_handle,consumer,report,err);
        if(!okay){if(projection?report.published:report.analyzed)++impl_->committed;return failed();}
        ++impl_->committed;
        if(output&&!edge_penalty_response(output,projection?"penalty_graph":"edge_penalties",names[0],report))written=-1;
      }else if(reference_rf){
        object_handle reference{};resident_rf_trim_report report{};
        const bool maximum=value.words[grammar_detail::record_objective_word]==3;
        if(!workspace.lookup(names[1],source_handle,err)||!workspace.lookup(names[2],reference,err)||
           !workspace.trim_rf_graph(names[0],source_handle,reference,
             maximum?rf_sampling_objective::maximum_sum:rf_sampling_objective::minimum_sum,handle,report,err))return failed();
        ++impl_->committed;
        if(output){
          const response_number fields[]{
            {"handle_slot",handle.slot},{"handle_generation",handle.generation},{"source_slot",source_handle.slot},
            {"source_generation",source_handle.generation},{"attempted",report.attempted},{"completed",report.completed},
            {"published",report.published},{"cancelled",report.cancelled},{"reserved_bytes",report.reserved_bytes},
            {"output_nodes",report.trim.projection.selected_nodes},{"output_edges",report.trim.projection.selected_edges},
            {"output_mutations",report.trim.projection.selected_mutations},{"output_alleles",report.trim.projection.selected_alleles},
            {"verified",report.verification.complete},{"controller_current_bytes",report.controller.current_bytes},
            {"controller_peak_bytes",report.controller.peak_bytes},{"score_current_bytes",report.score.current_bytes},
            {"score_peak_bytes",report.score.peak_bytes},{"output_current_bytes",report.output.current_bytes},
            {"output_peak_bytes",report.output.peak_bytes},{"total_ns",report.total_ns}
          };
          if(fprintf(output,"%s %s source=%s",maximum?"trim_rf_max":"trim_rf_min",names[0],names[1])<0 ||
             !response_numbers(output,fields,sizeof(fields)/sizeof(*fields),false)||!reference_rf_fields(output,reference,report.preparation))written=-1;
        }
      } else if (value.words[grammar_detail::record_objective_word]) {
        resident_record_trim_report report{};
        if (!workspace.lookup(names[1],source_handle,err) || !workspace.trim_max_graph(names[0],source_handle,handle,report,err)) return failed();
        ++impl_->committed;
        if (output) {
          const auto& p = report.preparation; const auto& t = report.trim;
          const response_number fields[]{
            {"handle_slot",handle.slot},{"handle_generation",handle.generation},{"source_slot",source_handle.slot},
            {"source_generation",source_handle.generation},{"record_objective",uint64_t(p.objective)},
            {"maximum_mutations",p.optimal_mutations},{"maximum_mutations_including_ua",p.optimal_mutations_including_ua},
            {"root_policy",uint64_t(p.root_policy)},{"attempted",report.attempted},{"completed",report.completed},
            {"published",report.published},{"cancelled",report.cancelled},{"reserved_bytes",report.reserved_bytes},
            {"output_nodes",t.projection.selected_nodes},{"output_edges",t.projection.selected_edges},
            {"output_mutations",t.projection.selected_mutations},{"output_alleles",t.projection.selected_alleles},
            {"verified",report.verification.complete},{"controller_current_bytes",report.controller.current_bytes},
            {"controller_peak_bytes",report.controller.peak_bytes},{"score_current_bytes",report.score.current_bytes},
            {"score_peak_bytes",report.score.peak_bytes},{"output_current_bytes",report.output.current_bytes},
            {"output_peak_bytes",report.output.peak_bytes},{"total_ns",report.total_ns}
          };
          if (fprintf(output,"trim_max %s source=%s",names[0],names[1]) < 0 ||
              !response_numbers(output,fields,sizeof(fields)/sizeof(*fields))) written=-1;
        }
      } else {
      merger_handle merger{}; resident_merger_trimmed_publish_report report{};
      if (!workspace.lookup_merger(names[1],merger,err)) return failed();
      if (!workspace.publish_merger_trimmed(names[0],merger,numbers[0],handle,report,err)) {
        if (report.reconciliation.processed_intents || report.reconciliation.work.context_attachments ||
            (report.reconciliation.attempted && report.status.phase == merger_phase::failed)) ++impl_->committed;
        return failed();
      }
      ++impl_->committed; // WAITING and publication are consumed before response I/O.
      if (output && !write_merger_publish_trimmed_response(output,names[0],names[1],report)) written=-1;
      }
    } else if (kind == command_kind::merger_publish_prepared) {
      merger_handle merger{};
      resident_merger_prepared_publish_report report{};
      if (!workspace.lookup_merger(names[1], merger, err) ||
          !workspace.publish_merger_prepared(names[0], merger, handle, report, err)) return failed();
      ++impl_->committed; // WAITING is consumed once, just like uncached publish.
      if (output && (!merger_response_publish(output, "merger_publish_prepared", names[0], names[1], handle, report.common, false) ||
          !merger_response_plan(output, report.plan))) written=-1;
    } else if (kind == command_kind::merger_retire) {
      merger_handle merger{};
      resident_merger_retire_report report{};
      if (!workspace.lookup_merger(names[0], merger, err) || !workspace.retire_merger(merger, report, err)) return failed();
      ++impl_->committed;
      if (output) {
        written = fprintf(output, "merger_retire %s", names[0]);
        if (written >= 0 && (!merger_response_status(output, report.status, false) ||
            !merger_response_budget(output, report.released, "released"))) written=-1;
        const response_number fields[]{ {"total_ns",report.total_ns} };
        if (written >= 0 && !response_numbers(output, fields, 1)) written=-1;
      }
    } else if (kind == command_kind::merge_subdags_final_prepared) {
      const auto count=size_t(expected.numbers);
      object_handle base{}; resident_subdag_request requests[3]{};
      resident_subdag_prepared_final_report report{};
      if (!workspace.lookup(names[1],base,err)) return failed();
      for (size_t i=0;i<count;++i) {
        if (!workspace.lookup(names[i+2],requests[i].donor,err)) return failed();
        requests[i].source_edge=numbers[i];
      }
      // The entire owner/prefix is private until publication; every failure
      // publishes nothing and does not count as a committed command.
      if (!workspace.merge_subdags_final_prepared(names[0],base,requests,count,handle,report,err)) return failed();
      ++impl_->committed;
      if (output && !write_subdags_final_prepared_response(output,names[0],report)) written=-1;
    } else if (kind == command_kind::merge_subdags_final) {
      const auto count = size_t(expected.numbers);
      object_handle base{};
      resident_subdag_request requests[3]{};
      resident_subdag_final_report report{};
      if (!workspace.lookup(names[1], base, err)) return failed();
      for (size_t i = 0; i < count; ++i) {
        if (!workspace.lookup(names[i + 2], requests[i].donor, err)) return failed();
        requests[i].source_edge = numbers[i];
      }
      if (!workspace.merge_subdags_final(names[0], base, requests, count, handle, report, err)) return failed();
      ++impl_->committed;
      if (output) {
        const auto& common = report.common;
        const auto& subdags = report.subdags;
        written = merge_response_summary(output, "merge_subdags_final", names[0], handle, common, true);
        if (written >= 0 && !fragment_response_work(output, subdags.fragment, false)) written=-1;
        if (written >= 0) {
          const response_number fields[]{
            {"unique_donors",subdags.unique_donors},{"donor_validation_attempts",subdags.donor_validation_attempts},
            {"donors_validated",subdags.donors_validated},{"donor_validation_reuses",subdags.donor_validation_reuses},
            {"donor_validation_ns",subdags.donor_validation_ns}
          };
          if (!response_numbers(output, fields, sizeof(fields) / sizeof(*fields))) written=-1;
        }
        for (size_t i = 0; written >= 0 && i < count + 1; ++i) {
          const auto& input = common.inputs[i];
          written = fprintf(output,
            "merge_subdags_final_input %s index=%u source=%u:%llu attempted=%u added=%u problem=%u problem_offset=%llu add_ns=%llu\n",
            names[0], unsigned(i), input.source.slot, (unsigned long long)input.source.generation,
            unsigned(input.attempted), unsigned(input.added), unsigned(input.problem),
            (unsigned long long)input.problem_offset, (unsigned long long)input.add_ns);
        }
        for (size_t i = 0; written >= 0 && i < count; ++i) {
          const auto& input = subdags.inputs[i];
          const auto source = common.inputs[i + 1].source;
          written = fprintf(output, "merge_subdags_final_selection %s index=%u source=%u:%llu",
            names[0], unsigned(i), source.slot, (unsigned long long)source.generation);
          if (written >= 0 && !subdag_response_selection(output, input, false)) written=-1;
          if (written >= 0) {
            const response_number fields[]{
              {"validation_input",input.validation_input},{"validation_attempted",input.validation_attempted},
              {"validation_reused",input.validation_reused},{"donor_validation_ns",input.donor_validation_ns}
            };
            if (!response_numbers(output, fields, sizeof(fields) / sizeof(*fields))) written=-1;
          }
        }
        for (size_t i = 0; written >= 0 && i < count; ++i) {
          const auto& input = subdags.fragment.inputs[i];
          const auto source = common.inputs[i + 1].source;
          written = fprintf(output,
            "merge_subdags_final_fragment %s index=%u source=%u:%llu stage_attempted=%u staged=%u attach_attempted=%u attached=%u problem=%u problem_offset=%llu stage_ns=%llu attach_ns=%llu\n",
            names[0], unsigned(i), source.slot, (unsigned long long)source.generation,
            unsigned(input.stage_attempted), unsigned(input.staged), unsigned(input.attach_attempted), unsigned(input.attached),
            unsigned(input.problem), (unsigned long long)input.problem_offset,
            (unsigned long long)input.stage_ns, (unsigned long long)input.attach_ns);
        }
      }
    } else if (kind == command_kind::merge_subdag) {
      object_handle sources[2]{};
      resident_subdag_merge_report report{};
      for (size_t i = 0; i < 2; ++i)
        if (!workspace.lookup(names[i + 1], sources[i], err)) return failed();
      if (!workspace.merge_subdag(names[0], sources[0], sources[1], numbers[0], handle, report, err)) return failed();
      ++impl_->committed; // The independently owned result precedes all output.
      if (output) {
        const auto& common = report.common;
        const auto& subdag = report.subdag;
        written = merge_response_summary(output, "merge_subdag", names[0], handle, common, true);
        if (written >= 0 && !fragment_response_work(output, subdag.fragment, false)) written=-1;
        if (written >= 0 && !subdag_response_selection(output, subdag)) written=-1;
        for (size_t i = 0; written >= 0 && i < 2; ++i) {
          const auto& input = common.inputs[i];
          written = fprintf(output,
            "merge_subdag_input %s index=%u source=%u:%llu attempted=%u added=%u problem=%u problem_offset=%llu add_ns=%llu\n",
            names[0], unsigned(i), input.source.slot, (unsigned long long)input.source.generation,
            unsigned(input.attempted), unsigned(input.added), unsigned(input.problem),
            (unsigned long long)input.problem_offset, (unsigned long long)input.add_ns);
        }
        if (written >= 0) {
          const auto& input = subdag.fragment.inputs[0];
          const auto source = common.inputs[1].source;
          written = fprintf(output,
            "merge_subdag_fragment %s index=0 source=%u:%llu stage_attempted=%u staged=%u attach_attempted=%u attached=%u problem=%u problem_offset=%llu stage_ns=%llu attach_ns=%llu\n",
            names[0], source.slot, (unsigned long long)source.generation,
            unsigned(input.stage_attempted), unsigned(input.staged), unsigned(input.attach_attempted), unsigned(input.attached),
            unsigned(input.problem), (unsigned long long)input.problem_offset,
            (unsigned long long)input.stage_ns, (unsigned long long)input.attach_ns);
        }
      }
    } else if (kind == command_kind::merge_prepared) {
      object_handle sources[4]{}; resident_prepared_merge_report report{};
      const auto count = size_t(expected.names-1);
      for (size_t i = 0; i < count; ++i)
        if (!workspace.lookup(names[i+1],sources[i],err)) return failed();
      if (!workspace.merge_graphs_prepared(names[0],sources,count,handle,report,err)) return failed();
      ++impl_->committed; // ONE independent published graph precedes every response.
      if (output && !prepared_merge_response(output,names[0],handle,report)) written=-1;
    } else if (kind == command_kind::merge || kind == command_kind::merge_fragment || kind == command_kind::merge_fragments || kind == command_kind::merge_fragments_final) {
      const bool final_context = kind == command_kind::merge_fragments_final;
      const bool batch = kind == command_kind::merge_fragments;
      const bool legacy_fragment = kind == command_kind::merge_fragment || batch;
      const bool fragment = legacy_fragment || final_context;
      object_handle sources[4]{}; resident_fragment_final_report final_report{};
      auto& report = final_report.common;
      const auto count = size_t(expected.names - 1);
      for (size_t i = 0; i < count; ++i)
        if (!workspace.lookup(names[i + 1], sources[i], err)) return failed();
      const bool merged = final_context
        ? workspace.merge_fragments_final(names[0], sources[0], sources + 1, count - 1, handle, final_report, err)
        : batch ? workspace.merge_fragments(names[0], sources[0], sources + 1, count - 1, handle, report, err)
        : legacy_fragment ? workspace.merge_fragment(names[0], sources[0], sources[1], handle, report, err)
        : workspace.merge_graphs(names[0], sources, count, handle, report, err);
      if (!merged) return failed();
      ++impl_->committed; // One fully owned result is published before response output.
      if (output) {
        const auto& merge = report.merge;
        written = merge_response_summary(output,
          final_context ? "merge_fragments_final" : batch ? "merge_fragments" : legacy_fragment ? "merge_fragment" : "merged",
          names[0], handle, report, fragment);
        if (legacy_fragment && written >= 0) {
          const auto& projection = merge.fragment_projection_work;
          const response_number fields[]{
            {"fragment_calls",merge.fragment_calls},{"fragment_successes",merge.fragment_successes},{"fragment_failures",merge.fragment_failures},
            {"fragment_attempt_ns",merge.fragment_attempt_ns},{"fragment_setup_ns",merge.fragment_setup_ns},
            {"fragment_validation_ns",merge.fragment_validation_ns},{"fragment_local_ns",merge.fragment_local_ns},
            {"fragment_context_ns",merge.fragment_context_ns},{"fragment_statistics_ns",merge.fragment_statistics_ns},
            {"fragment_local_nodes",merge.fragment_local_nodes},{"fragment_internal_edges",merge.fragment_internal_edges},
            {"fragment_context_attachments",merge.fragment_context_attachments},
            {"fragment_context_node_scans",merge.fragment_context_node_scans},
            {"fragment_context_partition_probes",merge.fragment_context_partition_probes},
            {"fragment_statistics_leaf_sets",merge.fragment_statistics_leaf_sets},
            {"fragment_projection_edges",projection.edges},{"fragment_projection_mutations",projection.mutation_records},
            {"fragment_projection_alleles",projection.allele_values},{"fragment_projection_shared_updates",projection.shared_updates},
            {"fragment_projection_copied_materializations",projection.copied_materializations},
            {"fragment_projection_copied_builds",projection.copied_builds},
            {"snapshot_calls",merge.snapshot_calls},{"snapshot_failures",merge.snapshot_failures},
            {"anchored_calls",merge.anchored_calls},{"anchored_successes",merge.anchored_successes},
            {"anchored_outside_node_scans",merge.anchored_outside_node_scans},
            {"anchored_outside_edge_scans",merge.anchored_outside_edge_scans}
          };
          if (!response_numbers(output,fields,sizeof(fields)/sizeof(*fields))) written=-1;
        }
        if (final_context && written >= 0 && !fragment_response_work(output, final_report.fragments)) written=-1;
        for (size_t i = 0; written >= 0 && i < count; ++i) {
          const auto& input = report.inputs[i];
          written = fprintf(output,
            "%s %s index=%u source=%u:%llu attempted=%u added=%u problem=%u problem_offset=%llu add_ns=%llu\n",
            final_context ? "merge_fragments_final_input" : batch ? "merge_fragments_input" : legacy_fragment ? "merge_fragment_input" : "merge_input", names[0], unsigned(i), input.source.slot, (unsigned long long)input.source.generation,
            unsigned(input.attempted), unsigned(input.added), unsigned(input.problem),
            (unsigned long long)input.problem_offset, (unsigned long long)input.add_ns);
        }
        if (final_context) {
          for (size_t i = 0; written >= 0 && i < size_t(final_report.fragments.count); ++i) {
            const auto& input = final_report.fragments.inputs[i];
            const auto source = report.inputs[i + 1].source;
            written = fprintf(output,
              "merge_fragments_final_fragment %s index=%u source=%u:%llu stage_attempted=%u staged=%u attach_attempted=%u attached=%u problem=%u problem_offset=%llu stage_ns=%llu attach_ns=%llu\n",
              names[0], unsigned(i), source.slot, (unsigned long long)source.generation,
              unsigned(input.stage_attempted), unsigned(input.staged), unsigned(input.attach_attempted), unsigned(input.attached),
              unsigned(input.problem), (unsigned long long)input.problem_offset,
              (unsigned long long)input.stage_ns, (unsigned long long)input.attach_ns);
          }
        }
      }
    } else if (kind == command_kind::spr_min_collect) {
      resident_minimum_collect_report report{};
      if (!workspace.lookup(names[1],source_handle,err) ||
          !workspace.spr_min_collect(names[0],source_handle,numbers[0],size_t(numbers[1]),
            numbers[2],numbers[3],numbers[4],numbers[5],handle,report,err)) return failed();
      ++impl_->committed; // ONE final graph precedes every copied scan/rank response.
      if (output && !collect_response(output,names[0],report)) written=-1;
    } else if (kind == command_kind::spr_min_feedback) {
      resident_minimum_feedback_report report{};
      if (!workspace.lookup(names[1],source_handle,err) ||
          !workspace.spr_min_feedback(names[0],source_handle,numbers[0],size_t(numbers[1]),
            numbers[2],numbers[3],numbers[4],numbers[5],handle,report,err)) return failed();
      ++impl_->committed; // ONE final graph exists before any copied response write.
      if (output && !feedback_response(output,names[0],report)) written=-1;
    } else if (kind == command_kind::spr_min_descent_many) {
      object_handle outputs[4]{}; resident_minimum_descent_spr_report report{};
      if (!workspace.lookup(names[1],source_handle,err) ||
          !workspace.spr_min_descent_trees(names[0],source_handle,numbers[0],numbers[1],size_t(numbers[2]),
            numbers[3],numbers[4],numbers[5],outputs,report,err)) return failed();
      ++impl_->committed; // Every trajectory and exact assigned owner precedes any response write.
      if (output && !descent_response(output,names[0],outputs,report)) written=-1;
    } else if (kind == command_kind::spr_min_best_many) {
      object_handle outputs[4]{}; resident_minimum_best_spr_report report{};
      if (!workspace.lookup(names[1],source_handle,err) ||
          !workspace.spr_min_best_trees(names[0],source_handle,numbers[0],numbers[1],size_t(numbers[2]),
            numbers[3],numbers[4],outputs,report,err)) return failed();
      ++impl_->committed; // COMPLETE best scan and exact assigned owners precede every response write.
      if (output && !best_response(output,names[0],outputs,report)) written=-1;
    } else if (kind == command_kind::spr || kind == command_kind::spr_min_many) {
      const bool minimum = kind == command_kind::spr_min_many;
      object_handle sources[4]{}, outputs[4]{};
      resident_spr_report ordinary{}; resident_minimum_spr_report minimum_report{};
      auto& report = minimum ? minimum_report.common : ordinary;
      const auto count = minimum ? size_t(numbers[3]) : size_t(expected.names - 1);
      if (minimum) {
        if (!workspace.lookup(names[1], source_handle, err) ||
            !workspace.spr_min_trees(names[0], source_handle, numbers[0], numbers[1], numbers[2],
              count, numbers[4], outputs, minimum_report, err)) return failed();
      } else {
        for (size_t i = 0; i < count; ++i)
          if (!workspace.lookup(names[i + 1], sources[i], err)) return failed();
        if (!workspace.spr_trees(names[0], sources, count, numbers[0], numbers[1], numbers[2], outputs, report, err)) return failed();
      }
      ++impl_->committed; // All exact-assigned owners precede the one response boundary.
      if (output) {
        const auto& runtime = report.runtime; const auto& search = report.search; const auto& publication = report.publication;
        const auto& control = report.controller;
        const response_number fields[]{
          {"seed",report.seed},{"start",report.start},{"trials",report.trials},{"count",report.count},{"published",report.published},
          {"reserved_bytes",report.reserved_bytes},{"cancelled",report.cancelled},
          {"runtime_workers_requested",runtime.workers_requested},{"runtime_workers_prepared",runtime.workers_used},
          {"runtime_queue_bytes",runtime.queue_bytes},{"runtime_stack_bytes",runtime.stack_bytes},{"runtime_frame_bytes",runtime.frame_bytes},
          {"runtime_scope_bytes",runtime.scope_bytes},{"runtime_control_bytes",runtime.control_bytes},
          {"runtime_aggregate_reserved_bytes",runtime.aggregate_reserved_bytes},{"runtime_owned_live_bytes",runtime.owned_live_bytes},
          {"runtime_owned_peak_upper_bound_bytes",runtime.owned_peak_upper_bound_bytes},{"runtime_allocations",runtime.allocation_count},
          {"runtime_tracked_copy_bytes",runtime.tracked_copy_bytes},{"runtime_planned_bytes",runtime.planned_bytes},
          {"runtime_reserved_bytes",runtime.reserved_bytes},{"runtime_metadata_bytes",runtime.metadata_bytes},
          {"runtime_index_bytes",runtime.index_bytes},{"runtime_virtual_bytes",runtime.virtual_bytes},{"runtime_prepare_ns",runtime.prepare_ns},
          {"search_started",search.started},{"search_workers_requested",search.workers_requested},{"search_workers_used",search.workers_used},
          {"search_submitted",search.submitted},{"search_succeeded",search.succeeded},{"search_failed",search.failed},{"search_cancelled",search.cancelled},
          {"search_reserved_bytes",search.aggregate_reserved_bytes},{"search_ns",search.total_ns},
          {"publication_started",publication.started},{"publication_workers_requested",publication.workers_requested},{"publication_workers_used",publication.workers_used},
          {"publication_submitted",publication.submitted},{"publication_succeeded",publication.succeeded},{"publication_failed",publication.failed},{"publication_cancelled",publication.cancelled},
          {"publication_reserved_bytes",publication.aggregate_reserved_bytes},{"publication_ns",publication.total_ns},
          {"prepare_ns",report.prepare_ns},{"total_ns",report.total_ns},{"controller_limit_bytes",control.limit_bytes},
          {"controller_current_bytes",control.current_bytes},{"controller_peak_bytes",control.peak_bytes},
          {"controller_scratch_peak_bytes",control.scratch_peak_bytes},{"controller_allocations",control.allocations},{"controller_tracked_copy_bytes",control.tracked_copy_bytes}
        };
        if (fprintf(output,"%s %s",minimum ? "spr_min_many" : "spr",names[0]) < 0 ||
            !response_numbers(output,fields,sizeof(fields)/sizeof(*fields),!minimum)) written=-1;
        if (minimum && written >= 0 && (!spr_response_minimum(output,minimum_report,report.jobs[0].source) ||
            !spr_response_views(output,"spr_min_view",names[0],minimum_report,report.jobs,count))) written=-1;
        const auto prefix_size = strlen(names[0]);
        char destinations[4][64]{};
        for (size_t i=0;i<count;++i) {
          memcpy(destinations[i],names[0],prefix_size); destinations[i][prefix_size]='_';
          destinations[i][prefix_size+1]=char('0'+i); destinations[i][prefix_size+2]=0;
        }
        for (size_t i=0;written>=0&&i<count;++i) {
          const auto& job=report.jobs[i];const auto& initial=job.initial.direct;const auto& working=job.working;
          const auto& compact=job.compact;const auto& assigned=job.reassignment;const auto& validation=job.validation;
          const auto& work_budget=job.working_budget;const auto& budget=job.output_budget;
          const response_number row[]{
            {"initialized",job.initialized},{"status",uint64_t(job.status)},{"search_status",uint64_t(job.search_status)},
            {"publication_status",uint64_t(job.publication_status)},{"problem",uint64_t(job.problem)},{"problem_offset",job.problem_offset},
            {"initial_score",job.initial.score},{"initial_ua_score",job.initial.ua_score},{"final_score",job.final_score},{"final_ua_score",job.final_ua_score},
            {"initial_rng_state",job.initial_rng_state},{"final_rng_state",job.final_rng_state},{"initial_node_slots",job.initial_node_slots},{"initial_edge_slots",job.initial_edge_slots},
            {"completed_trials",job.completed_trials},{"accepted",job.accepted},{"ties",job.ties},{"worse",job.worse},{"query_count",job.query_count},{"exhausted",job.exhausted},
            {"initial_nodes",initial.nodes},{"initial_edges",initial.edges},{"initial_leaves",initial.leaves},{"initial_active_sites",initial.active_sites},
            {"initial_tiles",initial.tiles},{"initial_dp_passes",initial.dp_passes},{"initial_node_site_cells",initial.node_site_cells},{"initial_edge_site_cells",initial.edge_site_cells},
            {"initial_leaf_lookups",initial.leaf_lookups},{"initial_leaf_point_lookups",initial.leaf_point_lookups},{"initial_leaf_cursor_initializations",initial.leaf_cursor_initializations},
            {"initial_leaf_cursor_advances",initial.leaf_cursor_advances},{"initial_leaf_cursor_entries",initial.leaf_cursor_entries},{"initial_workspace_bytes",initial.workspace_bytes},
            {"initial_query_node_slots",initial.node_slots},{"initial_query_edge_slots",initial.edge_slots},{"initial_leaf_cursor_record_bytes",initial.leaf_cursor_record_bytes},
            {"initial_leaf_cursor_capacity",initial.leaf_cursor_capacity},{"initial_leaf_cursor_workspace_bytes",initial.leaf_cursor_workspace_bytes},
            {"initial_genome_branch_visits",initial.genome.branch_visits},{"initial_genome_leaf_visits",initial.genome.leaf_visits},
            {"initial_genome_shared_subtrees_skipped",initial.genome.shared_subtrees_skipped},{"initial_genome_shared_entries_skipped",initial.genome.shared_entries_skipped},
            {"initial_leaf_projection_branch_visits",initial.leaf_projection_genome.branch_visits},{"initial_leaf_projection_leaf_visits",initial.leaf_projection_genome.leaf_visits},
            {"initial_leaf_projection_shared_subtrees_skipped",initial.leaf_projection_genome.shared_subtrees_skipped},{"initial_leaf_projection_shared_entries_skipped",initial.leaf_projection_genome.shared_entries_skipped},
            {"working_attempted",working.attempted},{"working_applied",working.accepted},{"working_rejected",working.rejected},{"working_budget_failures",working.budget_failures},
            {"working_local_checks",working.local_checks},{"working_ancestor_steps",working.ancestor_steps},{"working_live_nodes",working.live_nodes},{"working_live_edges",working.live_edges},
            {"working_node_slots",working.node_slots},{"working_edge_slots",working.edge_slots},{"working_planned_additional_node_slots",working.planned_additional_node_slots},
            {"working_inventory_growths",working.inventory_growths},{"working_inventory_copied_bytes",working.inventory_copied_bytes},
            {"working_trial_started",working.trial_started},{"working_trial_committed",working.trial_committed},{"working_trial_rolled_back",working.trial_rolled_back},
            {"working_planned_bytes",working.planned_bytes},{"working_reserved_bytes",working.reserved_bytes},{"working_metadata_bytes",working.metadata_bytes},
            {"working_virtual_bytes",working.virtual_bytes},{"working_index_bytes",working.working_index_bytes},
            {"compact_nodes",compact.nodes},{"compact_edges",compact.edges},{"compact_mutations",compact.mutations},{"compact_remap_bytes",compact.remap_bytes},
            {"compact_payload_copied_bytes",compact.payload_copied_bytes},{"compact_count_edges",compact.count_edges},{"compact_write_edges",compact.write_edges},{"compact_ns",compact.total_ns},
            {"compact_strings",compact.strings},{"compact_samples",compact.samples},{"compact_annotations",compact.annotations},
            {"compact_count_branch_visits",compact.count_work.branch_visits},{"compact_count_leaf_visits",compact.count_work.leaf_visits},
            {"compact_count_shared_subtrees_skipped",compact.count_work.shared_subtrees_skipped},{"compact_count_shared_entries_skipped",compact.count_work.shared_entries_skipped},
            {"compact_write_branch_visits",compact.write_work.branch_visits},{"compact_write_leaf_visits",compact.write_work.leaf_visits},
            {"compact_write_shared_subtrees_skipped",compact.write_work.shared_subtrees_skipped},{"compact_write_shared_entries_skipped",compact.write_work.shared_entries_skipped},
            {"assigned_nodes",assigned.nodes},{"assigned_edges",assigned.edges},{"assigned_leaves",assigned.leaves},{"assigned_active_sites",assigned.active_sites},
            {"publication_source_score",assigned.source_score},{"publication_source_ua_score",assigned.source_ua_score},{"assigned_score",assigned.score},{"assigned_ua_score",assigned.ua_score},
            {"assigned_mutations",assigned.mutations},{"assigned_alleles",assigned.alleles},{"assigned_tiles",assigned.tiles},{"assigned_dp_passes",assigned.dp_passes},
            {"assigned_node_site_cells",assigned.node_site_cells},{"assigned_edge_site_cells",assigned.edge_site_cells},{"assigned_leaf_lookups",assigned.leaf_lookups},
            {"assigned_workspace_bytes",assigned.workspace_bytes},{"assigned_payload_copied_bytes",assigned.payload_copied_bytes},{"assigned_ns",assigned.total_ns},
            {"assigned_genome_branch_visits",assigned.genome.branch_visits},{"assigned_genome_leaf_visits",assigned.genome.leaf_visits},
            {"assigned_genome_shared_subtrees_skipped",assigned.genome.shared_subtrees_skipped},{"assigned_genome_shared_entries_skipped",assigned.genome.shared_entries_skipped},
            {"validation_nodes",validation.nodes},{"validation_edges",validation.edges},{"validation_leaves",validation.leaves},{"validation_active_sites",validation.active_sites},
            {"validation_score",validation.score},{"validation_ua_score",validation.ua_score},{"validation_node_site_cells",validation.node_site_cells},{"validation_edge_site_cells",validation.edge_site_cells},{"validation_ns",validation.total_ns},
            {"validation_tiles",validation.tiles},{"validation_workspace_bytes",validation.workspace_bytes},
            {"validation_genome_branch_visits",validation.genome.branch_visits},{"validation_genome_leaf_visits",validation.genome.leaf_visits},
            {"validation_genome_shared_subtrees_skipped",validation.genome.shared_subtrees_skipped},{"validation_genome_shared_entries_skipped",validation.genome.shared_entries_skipped},
            {"working_limit_bytes",work_budget.limit_bytes},{"working_current_bytes",work_budget.current_bytes},{"working_peak_bytes",work_budget.peak_bytes},
            {"working_scratch_peak_bytes",work_budget.scratch_peak_bytes},{"working_allocations",work_budget.allocations},{"working_tracked_copy_bytes",work_budget.tracked_copy_bytes},
            {"output_limit_bytes",budget.limit_bytes},{"output_current_bytes",budget.current_bytes},{"output_peak_bytes",budget.peak_bytes},
            {"output_scratch_peak_bytes",budget.scratch_peak_bytes},{"output_allocations",budget.allocations},{"output_tracked_copy_bytes",budget.tracked_copy_bytes},
            {"prepare_ns",job.prepare_ns},{"search_ns",job.search_ns},{"publication_ns",job.publication_ns}
          };
          if (fprintf(output,"%s %s id=%llu source=%u:%llu handle=%u:%llu",minimum ? "spr_min_job" : "spr_job",destinations[i],(unsigned long long)job.id,
              job.source.slot,(unsigned long long)job.source.generation,outputs[i].slot,(unsigned long long)outputs[i].generation)<0 ||
              !response_numbers(output,row,sizeof(row)/sizeof(*row))) written=-1;
        }
        for (size_t i=0;written>=0&&i<count;++i) for (uint64_t t=0;written>=0&&t<report.jobs[i].completed_trials;++t) {
          const auto& trial=report.jobs[i].trials[t];const auto& move=trial.move;const auto& query=trial.query.direct;
          const response_number row[]{
            {"state_before",trial.state_before},{"state_after",trial.state_after},{"attempts",trial.attempts},{"invalid_proposals",trial.invalid_proposals},
            {"incumbent_score",trial.incumbent_score},{"incumbent_ua_score",trial.incumbent_ua_score},{"candidate_score",trial.candidate_score},{"candidate_ua_score",trial.candidate_ua_score},{"accepted",trial.accepted},
            {"src",move.src},{"dst",move.dst},{"old_parent",move.old_parent},{"old_destination_parent",move.old_destination_parent},{"new_parent",move.new_parent},{"bridge_child",move.bridge_child},
            {"removed_count",move.removed_count},{"new_count",move.new_count},{"suppressed",move.suppressed},
            {"removed_edge0",move.removed_edges[0]},{"removed_edge1",move.removed_edges[1]},{"removed_edge2",move.removed_edges[2]},{"removed_edge3",move.removed_edges[3]},
            {"new_edge0",move.new_edges[0]},{"new_edge1",move.new_edges[1]},{"new_edge2",move.new_edges[2]},{"new_edge3",move.new_edges[3]},
            {"node_slots",trial.node_slots},{"edge_slots",trial.edge_slots},{"candidate_nodes",trial.candidate_nodes},{"candidate_edges",trial.candidate_edges},{"retained_nodes",trial.retained_nodes},{"retained_edges",trial.retained_edges},
            {"query_score",trial.query.score},{"query_ua_score",trial.query.ua_score},{"query_nodes",query.nodes},{"query_edges",query.edges},{"query_leaves",query.leaves},{"query_active_sites",query.active_sites},
            {"query_tiles",query.tiles},{"query_dp_passes",query.dp_passes},{"query_node_site_cells",query.node_site_cells},{"query_edge_site_cells",query.edge_site_cells},{"query_leaf_lookups",query.leaf_lookups},
            {"query_leaf_point_lookups",query.leaf_point_lookups},{"query_leaf_cursor_initializations",query.leaf_cursor_initializations},{"query_leaf_cursor_advances",query.leaf_cursor_advances},
            {"query_leaf_cursor_entries",query.leaf_cursor_entries},{"query_workspace_bytes",query.workspace_bytes},
            {"query_node_slots",query.node_slots},{"query_edge_slots",query.edge_slots},{"query_leaf_cursor_record_bytes",query.leaf_cursor_record_bytes},
            {"query_leaf_cursor_capacity",query.leaf_cursor_capacity},{"query_leaf_cursor_workspace_bytes",query.leaf_cursor_workspace_bytes},
            {"query_genome_branch_visits",query.genome.branch_visits},{"query_genome_leaf_visits",query.genome.leaf_visits},
            {"query_genome_shared_subtrees_skipped",query.genome.shared_subtrees_skipped},{"query_genome_shared_entries_skipped",query.genome.shared_entries_skipped},
            {"query_leaf_projection_branch_visits",query.leaf_projection_genome.branch_visits},{"query_leaf_projection_leaf_visits",query.leaf_projection_genome.leaf_visits},
            {"query_leaf_projection_shared_subtrees_skipped",query.leaf_projection_genome.shared_subtrees_skipped},{"query_leaf_projection_shared_entries_skipped",query.leaf_projection_genome.shared_entries_skipped},
            {"proposal_ns",trial.proposal_ns},{"decision_ns",trial.decision_ns},{"query_ns",trial.query.total_ns},{"query_allocations",trial.query.allocation_delta},{"query_tracked_copy_bytes",trial.query.copy_delta}
          };
          if (fprintf(output,"%s %s id=%llu trial=%llu",minimum ? "spr_min_trial" : "spr_trial",destinations[i],(unsigned long long)report.jobs[i].id,(unsigned long long)t)<0 ||
              !response_numbers(output,row,sizeof(row)/sizeof(*row))) written=-1;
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
      newick_save_metrics newick_metrics{};
      const auto format = grammar_detail::save_format(value.words[save_format_word]);
      if (format != grammar_detail::save_format::native && format != grammar_detail::save_format::newick) {
        fail(err, errc::malformed, region.source.begin, "invalid save format"); return failed();
      }
      if (!decode_owned_path(impl_->graph, value, path, err, false) ||
          !workspace.lookup(names[0], handle, err) ||
          !(format == grammar_detail::save_format::newick
            ? workspace.save_graph_newick(handle, path, writer, err, newick_metrics)
            : workspace.save_graph(handle, path, writer, err, metrics))) {
        char cause[80]{}; snprintf(cause,sizeof(cause),"%s",err.message);
        snprintf(impl_->diagnostic,sizeof(impl_->diagnostic),"save failed: %.54s; any newly created output may be partial",cause);
        err.message=impl_->diagnostic; return failed();
      }
      ++impl_->committed;
      if (output && format == grammar_detail::save_format::newick) written = fprintf(output,
        "saved_newick %s handle=%u:%llu nodes=%llu edges=%llu leaves=%llu encoded_bytes=%llu bytes_written=%llu write_calls=%llu max_depth=%llu buffer_bytes=%llu stack_bytes=%llu scratch_charge_bytes=%llu allocations=%llu tracked_copy_bytes=%llu total_ns=%llu\n",
        names[0], handle.slot, (unsigned long long)handle.generation, (unsigned long long)newick_metrics.nodes,
        (unsigned long long)newick_metrics.edges, (unsigned long long)newick_metrics.leaves,
        (unsigned long long)newick_metrics.encoded_bytes, (unsigned long long)newick_metrics.bytes_written,
        (unsigned long long)newick_metrics.write_calls, (unsigned long long)newick_metrics.max_depth,
        (unsigned long long)newick_metrics.buffer_bytes, (unsigned long long)newick_metrics.stack_bytes,
        (unsigned long long)newick_metrics.scratch_charge_bytes, (unsigned long long)newick_metrics.allocations,
        (unsigned long long)newick_metrics.tracked_copy_bytes, (unsigned long long)newick_metrics.total_ns);
      else if (output) written = fprintf(output,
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
          "objects graphs=%llu has_run=%u main_owned_bytes=%llu main_reserved_bytes=%llu private_owned_bytes=%llu private_reserved_bytes=%llu run_owned_bytes=%llu run_reserved_bytes=%llu owned_bytes=%llu reserved_bytes=%llu aggregate_limit_bytes=%llu loads=%llu inspections=%llu folds=%llu has_part_bank=%u\n",
          (unsigned long long)(snapshot.graph_count-snapshot.fold_count), unsigned(snapshot.has_run),
          (unsigned long long)snapshot.main_owned_bytes,
          (unsigned long long)snapshot.main_reserved_bytes, (unsigned long long)snapshot.private_owned_bytes,
          (unsigned long long)snapshot.private_reserved_bytes, (unsigned long long)snapshot.run_owned_bytes,
          (unsigned long long)snapshot.run_reserved_bytes, (unsigned long long)snapshot.owned_bytes,
          (unsigned long long)snapshot.reserved_bytes, (unsigned long long)snapshot.aggregate_limit_bytes,
          (unsigned long long)snapshot.load_count, (unsigned long long)snapshot.inspection_count,
          (unsigned long long)snapshot.fold_count,unsigned(snapshot.has_part_bank));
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
        if (written >= 0 && snapshot.has_merger) {
          written = fprintf(output, "merger %s", snapshot.merger.name);
          if (written >= 0 && !merger_response_status(output, snapshot.merger.status)) written=-1;
        }
        if(written>=0&&snapshot.has_part_bank){
          const auto& row=snapshot.part_bank;
          written=fprintf(output,"rs_part_bank %s status=ready",row.name);
          const response_number fields[]{
            {"bank_generation",row.handle.generation},{"bank_version",row.version},{"donor_count",row.donor_count},
            {"anchor_cut",row.anchor_cut},{"left_options",row.slot_options[0]},{"right_options",row.slot_options[1]},
            {"derivations",row.derivations},{"owned_bytes",row.owned_bytes},{"reserved_bytes",row.reserved_bytes}
          };
          if(written>=0&&!response_numbers(output,fields,sizeof(fields)/sizeof(*fields)))written=-1;
        }
      }
    } else if (kind == command_kind::help) {
      ++impl_->committed;
      if (output) written = fprintf(output,
        "load(NAME, \"PATH\"); save(NAME, \"PATH\"[, newick]); stats(NAME); rs_score(TREE_OR_FOLD[, WORK]); sample(TREE, DAG, SEED, ID);\n"
        "rs_fold(DEST,SOURCE); lexical-clade left comb. rs_fold_input(DEST,SOURCE); explicit input-child-order left comb.\n"
        "rs_local_domain_enrich(NAME,SOURCE,REV,PORT,RADIUS,CAP,NEUTRAL,IMPROVING,WORK); exact ordinary sparse proposals enrich a current laminar PLAN envelope; no adoption. Finite cumulative defaults survive restore. rs_local_domain_enrich_status(NAME); paid ordinary and conditional-only objectives/history.\n"
        "rs_local_domain_enrich_begin(NAME,SOURCE,REV,WORK); retain an owned exact ordinary preparation. rs_local_domain_enrich_part(NAME,REV,PORT,RADIUS,CAP,NEUTRAL,IMPROVING,WORK); enrich from retained preparation after source retirement. rs_local_domain_enrich_end(NAME,REV); retire preparation without allowance refill.\n"
        "rs_local_domain_sweep(NAME,REV,POOL,SWEEPS,WORK); true whole-objective one-away sweeps over bounded per-port coherent pools, with fresh strict-witness verification and whole-family adoption. Closure is limited to the declared pools.\n"
        "rs_fold_stats(FOLD); rs_drop(FOLD); owned folds retain original raw TREE observations.\n"
        "rs_share(DEST,FOLD); share immutable fold storage; rs_compatible(LEFT,RIGHT); exact observation/reference/policy comparison.\n"
        "rs_union(DEST,LEFT,RIGHT); bounded root union of compatible folds; fixed-display rs_score rejects choices.\n"
        "rs_optimize(DEST,GRAMMAR); score current root derivations with fixed descendants and own the verified winner.\n"
        "rs_spr_sweep(DEST,CARRIER); one full legal fixed-binary SPR sweep; exact full-pattern score, at most one move.\n"
        "rs_spr_descent(DEST,CARRIER,MAX_SWEEPS); bounded full legal descent; retain verified progress on an incomplete stop.\n"
        "rs_spr_descent_reuse(DEST,CARRIER,MAX_SWEEPS,CUT_BATCH); opt-in inside reuse with batches of 1..64 cuts.\n"
        "rs_locus_spr(DEST,SOURCE,\"ANCHOR_NAME\",ANCHOR_LEAVES,SLOT,MAX_TRIALS[,WORKERS]); exact local SPR sweep inside ordered child0/1; retain a verified seed on an incomplete stop.\n"
        "rs_locus_search(DEST,SOURCE,BUILDER,clade(\"NAME\",LEAVES),SLOT,SEED,STARTS[,WORKERS]); deterministic local descent/multistart; stage every verified endpoint into the paired BANK/builder; default three sweeps/start.\n"
        "rs_locus_search_begin(SESSION,SOURCE,BUILDER,clade(\"NAME\",LEAVES),SLOT,SEED,STARTS[,WORKERS]); detach one exact protected local multistart domain.\n"
        "rs_locus_search_advance(SESSION,COMPLETE_START_QUOTA); yield after joined verified complete starts; zero observes.\n"
        "rs_locus_search_status(SESSION); rs_locus_search_finish(OUT,SESSION); rs_locus_search_drop(SESSION); inspect, export verified best, or retire.\n"
        "rs_locus_search_checkpoint(SESSION,PATH[,WORK]); rs_locus_search_restore(SESSION,BASIS,PATH[,WORK]); save/restore a complete-start boundary against exact observations.\n"
        "rs_locus_round(DEST,SOURCE,BUILDER,clade(\"NAME\",LEAVES),SLOT,SEED,STARTS[,WORKERS]); local search, strict whole-verified adoption and exact marked-plan BANK/builder refresh; chain outputs across explicit loci.\n"
        "rs_locus_round_protected(DEST,SOURCE,BUILDER,clade(\"NAME\",LEAVES),SLOT,SEED,STARTS[,WORKERS]); preserve all marked PLAN clades while searching the local domain, with verified transactional adoption and refresh.\n"
        "rs_locus_trajectory(OUT,BUILDER,SEED,LOCI,STARTS[,WORKERS]); execute 1..16 protected selected loci with 1..16 starts, one shared WORK allowance and verified prefix publication; WORKERS defaults1, range1..64.\n"
        "rs_locus_trajectory_whole(OUT,BUILDER,SEED,MIN,MAX,LOCI,STARTS,WORK); uniform distinct whole loci in an independent inclusive band with partitioned BANK, mandatory protection and at most2 retained endpoints per locus; three-sweep initial quantum, no global plateau claim.\n"
        "rs_local_domain_begin(NAME,BUILDER,SEED,LOCI,STARTS,W_LIMIT,P_LIMIT,W_SPENT,P_SPENT); convert the complete represented conditional PLAN to owned local values, uniform13..100 acquisition, loci<=16/starts<=10 and explicit cumulative budgets<=600e9. Legacy BANK/aliases retire explicitly.\n"
        "rs_local_domain_experiment(NAME,\"PB\",\"PLAN\",PRIMARY,SEED,LOCI,W_LIMIT,P_LIMIT,W_SPENT,P_SPENT); new separate moderate experiment, proper native carrier PRIMARY, PLAN preorder rows in101..300, uniform101..300 acquisition/10starts/3sweeps/perturb16/cut-batch8. Prior owner language/history is not imported; explicit failed-prefix spent persists.\n"
        "rs_local_domain_large_experiment(NAME,\"PB\",\"PLAN\",PRIMARY,SEED,LOCI,W_LIMIT,P_LIMIT,W_SPENT,P_SPENT); separate large profile,301..1300 acquisition and hierarchical PLAN101..1300; explicit cumulative W/P through2T with carried paid prefixes, every operation at most600b. Old language/trials/RNG/pruning are not imported. Whole-carrier node/class and workspace role admission remain explicit.\n"
        "rs_local_domain_large_experiment_from_fold(NAME,SOURCE,\"PLAN\",PRIMARY,SEED,LOCI,W_LIMIT,P_LIMIT,W_SPENT,P_SPENT); new large experiment from a named verified owned fold, retaining all backing/provider leases across staged owner replacement. Fresh domain/history/RNG and explicit budgets; no PB roundtrip. Failure preserves the prior owner.\n"
        "rs_local_domain_advance(NAME,LOCI); commit a bounded prefix with fresh whole winner/round/final gates. rs_local_domain_status(NAME); exact committed members/coverage/RNG and local/outside/adoption intersections.\n"
        "rs_local_domain_query(NAME,EXPECTED_REVISION,WORK,MAX_PREFIXES,MAX_EXTRA_WITNESSES); query the owned conditional language synchronously and adopt only a fresh verified strict TOTAL improvement. Explicit query bounds debit existing W; acquisition history/RNG remain literal. Status includes the durable query summary.\n"
        "rs_local_domain_finish(OUT,NAME); share only its current whole verified carrier. rs_local_domain_drop(NAME); retire the local owner.\n"
        "rs_local_domain_checkpoint(NAME,PATH); completed-owner donor-free value/epoch/query archive with fresh source and reload verification. rs_local_domain_restore(NAME,PATH,EXTRA_P); carry failed restore persistence work relative to this same checkpoint, including across fresh processes.\n"
        "rs_local_domain_fork(NAME,\"PARENT\",ADDED_W,INHERITED_TRIALS,EXTRA_W,EXTRA_P); explicit inclusive child import of the complete immutable parent language/history/RNG/spent W/P; no ordinary-restore refill. ADDED_W is positive, INHERITED_TRIALS declares actual parent trials. EXTRA_W carries the actual unpublished parent acquisition prefix within the old parent W cap; EXTRA_P carries actual failed/import prefixes associated with this same parent.\n"
        "rs_local_domain_refine(NAME,EXPECTED_REVISION,PORT,\"CHOICE\",NEIGHBORHOODS,SPR_ESCAPES,WORK); refine one current owned part with complete exact four-state NNI neighborhoods and bounded SPR escapes, no acquisition locus/RNG credit. CHOICE also admits independent:SEED (required-clade atom agglomeration) and perturbed:SEED:DEPTH (legal NNI depth1..64), with separate RNG and best-plus-first-distinct retention. Legacy choices are current, retained:K, port:partition:left:right;... or last; UINT64_MAX PORT selects last only. Per-attempt limits hold at64 neighborhoods/3 escapes/2 endpoints/128 keys; neighborhood plus generated-seed evaluations debit the owner's saved joint ceiling. See docs/RS-LOCAL-STARTS-V2.md.\n"
        "rs_local_domain_refine_status(NAME); current durable refinement aggregate and LAST only, with complete-word/key counts and all eight role budgets; historical coordinates require fresh native binding. Checkpoint v3 retains this bounded history and explicit fork lineage, not an unbounded log.\n"
        "rs_local_prepare(NAME,REV,PORT,\"STARTS\",NEIGHBORHOODS,SPR_SCANS,RETAIN,WORK); pin one exact unchanged part and prepare once. STARTS has1..8 declarations separated by ';': current, independent:SEED or perturbed:SEED:DEPTH. Limits are512 neighborhoods/128 SPR scans per start and16 retained exact local alternatives; WORK and existing joint trials stay cumulative.\n"
        "rs_local_domain_continue(NAME,REV,QUERY,JOINT,OLD_CAP,NEW_CAP,WORK); one explicit exhausted large-to-continued-large transition after a fresh verified current-bank query. NEW_CAP<=50689280, with exact expected query/trials/old cap; preserves W/P limits, spent/history/RNG/PLAN/language. No refill, repeat grant, direct initialization or fork.\n"
        "rs_local_prepare_first(NAME,REV,PORT,\"STARTS\",NEIGHBORHOODS,SPR_SCANS,RETAIN,WORK); continued-large only: exact all-pattern first improving COMPLETE cut; an improving prefix is not a full SPR plateau. Both prepared policies admit terminal:ATTEMPT:K starts (K0..7) only in continued-large, from the last successful captured terminal bank. Restart freshly binds/scores that structure after retirement/restore; historical scores are not authority.\n"
        "rs_local_refine_next(NAME,REV,NEIGHBORHOODS,WORK); continue the prepared numerical phase across a bounded quantum. rs_local_refine_publish(NAME,REV,WORK); stage the retained union once, freshly verify/adopt, then retire preparation. rs_local_refine_discard(NAME); retire private preparation while preserving spent costs. rs_local_refine_prepared_status(NAME); inspect live preparation and completed history. Query/checkpoint/domain mutation require closed preparation; numerical planes are process-local.\n"
        "rs_local_refine_next_cuts(NAME,REV,NEIGHBORHOODS,CUTS,WORK); continue the same prepared context with an additional soft quota of1..100000 complete all-pattern SPR cuts per call. A yielded cut cursor is process-local and grants no WORK/trial/RNG refill; interrupted partial cuts remain terminal.\n"
        "rs_local_domain_scaffold(NAME,SOURCE,\"SPEC\",PRIMARY,SEED,LOCI,W_LIMIT,P_LIMIT,W_SPENT,P_SPENT); explicit fresh owned scaffold domain. SPEC has envelope=N;atoms=N,N;required=N or empty;plan=M:N,O:N;atomcap>=2;neighborhoods=1..64;candidates=1..1000000;retain=1..8;work=1..600000000000. Actual atom count must fit atomcap, the proper envelope, checked storage sizes, providers and WORK/J; default64 is not a representation ceiling. All coordinates are native source node IDs. Complete frozen clades must exactly cover a proper envelope; no old protection, history or allowance is inferred. Retained full-pattern coherent NNI structures enter the new owned language; fresh whole checks alone authorize strict adoption.\n"
        "rs_local_domain_scaffold_spr(NAME,SOURCE,\"SPEC\",PRIMARY,SEED,LOCI,W_LIMIT,P_LIMIT,W_SPENT,P_SPENT); distinct exact frozen-atom rooted SPR with the same explicit SPEC/limits. Complete-cut residual inside/fixed/free responses cover all patterns; protected atom groups rebind after accepted suppression/grafts. Root-edge, self/descendant, sibling/no-op guards remain exact. J admits each full cut; hard partial cuts are terminal and only earlier complete retained keys survive noncancelled resource stops. No warm/cursor restore, allowance refill or forced adoption.\n"
        "rs_part_bank_carrier(OUT,BANK); name an immutable alias of the exact current BANK carrier, including after restore.\n"
        "rs_spr_begin(SESSION,CARRIER,CUT_BATCH); pin one cumulative full-pattern SPR search.\n"
        "rs_spr_advance(SESSION,MAX_BATCHES); yield after whole cut batches; zero is passive.\n"
        "rs_spr_advance_parallel(SESSION,MAX_BATCHES,WORKERS); same-batch pattern lanes, ordered totals and frozen WORK.\n"
        "rs_spr_status(SESSION); inspect copied progress, source currentness and resource state.\n"
        "rs_spr_finish(DEST,SESSION); verify the full winner or retain the seed as incomplete.\n"
        "rs_spr_drop(SESSION); retire the search without revoking published outputs.\n"
        "rs_spr_checkpoint(SESSION,PATH); exclusively save an unfinished completed-batch boundary.\n"
        "rs_spr_restore(SESSION,CARRIER,PATH); validate saved computation against an exact owned carrier and resume its frozen WORK cap.\n"
        "rs_descent_begin(SESSION,CARRIER,CUT_BATCH,MAX_SWEEPS); pin repeated full-pattern SPR under one cumulative WORK cap.\n"
        "rs_descent_advance(SESSION,MAX_BATCHES); yield at whole batches or verified promotions; zero is passive.\n"
        "rs_descent_advance_parallel(SESSION,MAX_BATCHES,WORKERS); same-batch pattern lanes, ordered totals and frozen WORK.\n"
        "rs_descent_status(SESSION); inspect current verified score and active sweep without advancing.\n"
        "rs_descent_finish(SESSION,OUTPUT); publish verified current; only plateau/no-eligible is complete.\n"
        "rs_descent_drop(SESSION); retire the controller without revoking owned results.\n"
        "rs_descent_checkpoint(SESSION,PATH); save a paused completed-batch descent including promoted current.\n"
        "rs_descent_restore(SESSION,BASIS,PATH); verify persisted current against the exact original observation basis and continue frozen limits.\n"
        "rs_chart_begin_parallel(SESSION,BANK,MIN_LEAVES,MAX_LEAVES,HARD_PREFIX_CAP,HARD_WITNESS_CAP,WORKERS); overlap only pattern columns within each chart bound.\n"
        "rs_chart_advance_parallel(SESSION,COMPLETED_PREFIX_QUOTA,WORKERS); joined same-prefix pattern tiles with ordered reduction and frozen WORK.\n"
        "rs_chart_begin(SESSION,BANK,MIN_LEAVES,MAX_LEAVES,HARD_PREFIX_CAP,HARD_WITNESS_CAP); pin a coherent finite chart under one frozen WORK allowance.\n"
        "rs_chart_advance(SESSION,COMPLETED_PREFIX_QUOTA); complete bounded prefix transactions, including any verified incumbent, before yielding.\n"
        "rs_chart_status(SESSION); inspect the verified incumbent and next local prefix without advancing.\n"
        "rs_chart_finish(SESSION,OUTPUT); publish the verified incumbent; only finite-chart root closure or exhausted DFS is complete.\n"
        "rs_chart_drop(SESSION); retire chart state without revoking owned outputs.\n"
        "rs_chart_checkpoint(SESSION,PATH); save a prepared paused chart, requiring its matching separately saved BANK on restore.\n"
        "rs_chart_restore(SESSION,BANK,PATH); validate the exact ordered snapshot, freshly verify the incumbent and continue frozen search.\n"
        "rs_chart_builder_begin(BUILDER,BANK,MIN_LEAVES,MAX_LEAVES); retain a compiled chart with a frozen selected-port band.\n"
        "rs_chart_builder_add(BUILDER,DONOR); append compatible alternatives, rebuilding changed ports and their ancestors.\n"
        "rs_chart_builder_status(BUILDER); inspect retained versions and per-port content revisions.\n"
        "rs_chart_builder_search(SESSION,BUILDER,HARD_PREFIX_CAP,HARD_WITNESS_CAP); start a fresh frozen-domain search; existing chart commands advance it.\n"
        "rs_chart_builder_drop(BUILDER); release the builder while existing search snapshots remain owned.\n"
        "rs_chart_builder_checkpoint(BUILDER,PATH); save a builder manifest paired with a separately saved matching BANK.\n"
        "rs_chart_builder_restore(BUILDER,BANK,PATH); verify the matching roster and reconstruct retained compilation.\n"
        "rs_conditional_chart_builder_begin(BUILDER,BANK,MIN_LEAVES,MAX_LEAVES,\"PLAN\"); retain an explicit mandatory/optional plan.\n"
        "rs_conditional_chart_builder_add(BUILDER,DONOR); append compatible conditional contexts.\n"
        "rs_conditional_chart_accumulation_begin(BUILDER,SEED,DRAWS,MIN_LEAVES,MAX_LEAVES,MAX_WORK); freeze a sampled mandatory-preserving stream and explicit total WORK.\n"
        "rs_conditional_chart_accumulation_next(BUILDER,MAX_LOCI); atomically extend its raw BANK, builder and completed RNG boundary.\n"
        "rs_conditional_chart_accumulation_status(BUILDER); inspect current, stale or exhausted sampling history.\n"
        "rs_conditional_chart_accumulation_checkpoint(BUILDER,\"PATH\"); save the distinct configured stream manifest.\n"
        "rs_conditional_chart_accumulation_restore(BUILDER,BANK,MIN_LEAVES,MAX_LEAVES,\"PLAN\",\"PATH\"); restore the exact paired BANK/builder/RNG boundary.\n"
        "rs_conditional_chart_builder_status(BUILDER); inspect the frozen plan and current version.\n"
        "rs_conditional_chart_builder_drop(BUILDER); release the name while search snapshots stay owned.\n"
        "rs_conditional_chart_search(SESSION,BUILDER,HARD_PREFIX_CAP,HARD_WITNESS_CAP); start a fresh active-language search.\n"
        "rs_conditional_chart_advance(SESSION,MAX_PREFIXES); continue whole prefix transactions.\n"
        "rs_conditional_chart_advance_parallel(SESSION,MAX_PREFIXES,WORKERS); use one through64 prepared workers.\n"
        "rs_conditional_chart_status(SESSION); inspect current progress without advancing.\n"
        "rs_conditional_chart_finish(DEST,SESSION); publish a freshly verified owned fold.\n"
        "rs_conditional_chart_drop(SESSION); retire the conditional search binding.\n"
        "rs_conditional_chart_builder_checkpoint(BUILDER,\"PATH\"); save the current plan/version manifest.\n"
        "rs_conditional_chart_builder_restore(BUILDER,BANK,MIN_LEAVES,MAX_LEAVES,\"PLAN\",\"PATH\"); restore against the exact roster/plan.\n"
        "rs_conditional_chart_checkpoint(SESSION,\"PATH\"); save an unfinished conditional continuation.\n"
        "rs_conditional_chart_restore(SESSION,BANK,MIN_LEAVES,MAX_LEAVES,\"PLAN\",\"PATH\"); rebuild and continue frozen conditional history.\n"
        "PLAN is empty or comma-separated M:PREORDER/O:PREORDER rows, with ASCII spaces around tokens; no implicit ports.\n"
        "rs_part_display(DEST,CARRIER,PART_LEAVES,SOURCE0,SOURCE1,LEFT,RIGHT); materialize one fixed two-slot family tuple in the carrier context.\n"
        "rs_part_joint(DEST,CARRIER,PART_LEAVES,SOURCE0,SOURCE1); exact OR of ordered binary partition products in the original frozen context.\n"
        "rs_part_bnb(DEST,CARRIER,PART_LEAVES,SOURCE0,SOURCE1); same search with admissible left-prefix pruning.\n"
        "rs_part_bnb_cached(DEST,CARRIER,PART_LEAVES,SOURCE0,SOURCE1); BnB with query-local all-class RIGHT response minima.\n"
        "rs_part_bnb_cached_early(DEST,CARRIER,PART_LEAVES,SOURCE0,SOURCE1); cached BnB tile-prefix cutoff with remaining-pattern tail bound0.\n"
        "Two-/three-donor joint modes keep partition0 first, then first-contributor partitions; left/right summary fields describe partition0. Display and bank operations retain the original ordered child members.\n"
        "rs_part_joint3(DEST,CARRIER,PART_LEAVES,SOURCE0,SOURCE1,SOURCE2); exact OR of ordered binary partition products from three donors in the original frozen context.\n"
        "rs_part_bnb_cached_early3(DEST,CARRIER,PART_LEAVES,SOURCE0,SOURCE1,SOURCE2); three-donor cached BnB with tile-prefix cutoff.\n"
        "rs_part_bnb3(DEST,CARRIER,PART_LEAVES,SOURCE0,SOURCE1,SOURCE2); three-donor search with admissible left-prefix pruning.\n"
        "rs_part_bnb_cached3(DEST,CARRIER,PART_LEAVES,SOURCE0,SOURCE1,SOURCE2); three-donor BnB with all-class RIGHT response minima.\n"
        "The display and two-/three-donor rs_part operations also accept clade(\"FULL_LOGICAL_NAME\",PART_LEAVES) in place of PART_LEAVES; selects the exact proper clade containing that leaf in the current carrier.\n"
        "rs_part_bank_begin(BANK,CARRIER,clade(\"FULL_LOGICAL_NAME\",PART_LEAVES)); retain one strict frozen-context family.\n"
        "Add fourth literal partitioned to retain alternative ordered root partitions; default strict child membership is unchanged.\n"
        "rs_part_bank_add(BANK,DONOR); retain new compatible child options; validated duplicates leave the family version unchanged.\n"
        "rs_part_bank_joint(DEST,BANK); rs_part_bank_bnb(DEST,BANK); exact accumulated-family search, with optional admissible prefix pruning.\n"
        "rs_part_bank_joint(DEST,BANK,clade(\"NAME\",N)); exhaustively splice two disjoint carrier clades using the bank's retained contributors.\n"
        "rs_part_bank_joint(DEST,BANK,clade(\"B_NAME\",B_N),clade(\"C_NAME\",C_N)); exhaustively splice three pairwise-disjoint proper clades.\n"
        "rs_part_bank_bnb(DEST,BANK,clade(\"NAME\",N)); uncached BnB conditions B's outside on each A choice; pair caches remain unsupported.\n"
        "rs_part_bank_bnb_cached(DEST,BANK); rs_part_bank_bnb_cached_early(DEST,BANK); cached BnB, optionally with tile-prefix cutoff.\n"
        "rs_part_bank_bnb_cached(DEST,BANK,clade(\"NAME\",N)); conditioned pair BnB with immutable LEFT responses and a private RIGHT cache per B solver.\n"
        "rs_part_bank_bnb_cached_early(DEST,BANK,clade(\"NAME\",N)); the same conditioned cached BnB with admissible current-D tile-prefix cutoff.\n"
        "rs_part_bank_stats(BANK); inspect all partition rows, family/version/budgets. rs_part_bank_retire(BANK); release the bank.\n"
        "rs_part_bank_checkpoint(BANK,\"PATH\"); exclusively save the frozen carrier and ordered donors; strict uses version1, partitioned version2.\n"
        "rs_part_bank_checkpoint(BANK,PATH,WORK); request separate persistence WORK, clipped to the workspace ceiling; PATH may be an earlier path constant.\n"
        "rs_part_bank_round(DEST,BANK,DRAWS); continue the last published proposal stream at this bank's anchor; an explicit SEED starts a new lineage.\n"
        "rs_part_bank_checkpoint(BANK,\"PATH\",continuation); opt in to version3 with the last published between-round RNG cursor.\n"
        "rs_part_bank_checkpoint(BANK,\"PATH\",accumulation); save a current preserving stream and its complete bank for continuation after restore.\n"
        "rs_sampled_search(DEST,CARRIER,SEED,ROUNDS,DRAWS,MIN,MAX); serial current-locus search, ROUNDS1..8, one allowance and an owned verified checkpoint; local banks retire each round.\n"
        "rs_scaffold_bounds(DEST,BANK,MIN,MAX); full-pattern bounds for maximal proper closed parts and an owned simultaneous identity witness.\n"
        "rs_scaffold_optimize(DEST,BANK,MIN,MAX,MAX_EXTRA_WITNESSES); optimize coherent choices for maximal proper closed parts with a budget for additional whole-verified witnesses.\n"
        "rs_scaffold_optimize_bnb(DEST,BANK,MIN,MAX,MAX_EXTRA_WITNESSES); search coherent choices using full-pattern port-prefix bounds and the same witness budget.\n"
        "rs_chart_bounds(DEST,BANK,MIN,MAX); full-pattern bounds for all common nested closed clades, with an owned identity witness.\n"
        "rs_chart_prefix_bounds(DEST,BANK,MIN,MAX,PREFIX_COUNT,PREFIX_ORDINAL); bound one nested port prefix while retaining a verified global identity point.\n"
        "rs_chart_prefix_fanout(DEST,BANK,MIN,MAX,PARENT_COUNT,PARENT_ORDINAL,MAX_CHILDREN); bound immediate siblings with one chart and retain a verified global identity.\n"
        "rs_chart_optimize(DEST,BANK,MIN,MAX,MAX_PREFIXES,MAX_EXTRA_WITNESSES); search coherent nested choices with prefix and fresh-witness limits.\n"
        "rs_part_bank_add_chart(BANK,DONOR,MIN,MAX); retain a whole contributor while preserving this band's current common-clade language.\n"
        "rs_part_bank_accumulate(BANK,SEED,MAX_LOCI,DRAWS,MIN,MAX); sample compatible whole contributors on this fixed carrier.\n"
        "rs_part_bank_accumulate_preserving(BANK,SEED,MAX_LOCI,DRAWS,MIN,MAX); sample the protected-clade-preserving move domain.\n"
        "rs_part_bank_accumulation_begin(BANK,SEED,DRAWS,MIN,MAX); begin or reset a resident preserving ensemble stream.\n"
        "rs_part_bank_accumulation_next(BANK,MAX_LOCI); continue that stream with a fresh invocation allowance.\n"
        "rs_part_bank_accumulation_status(BANK); inspect configured/current stream metadata without consuming its controls or RNG.\n"
        "rs_sampled_search(DEST,CURSOR,ROUNDS); continue its owned policy/RNG with a fresh whole and a new invocation allowance; source remains branchable.\n"
        "rs_checkpoint(CURSOR,\"PATH\",continuation); save one fixed tree and completed-boundary sampled-search cursor; no local ensemble or metric authority.\n"
        "rs_search_restore(DEST,\"PATH\"); freshly verify and restore that search envelope; historical lineage counters are checkpoint-declared.\n"
        "rs_part_bank_restore(BANK,\"PATH\"); restore the saved topology mode and family, then continue adds; completed searches are queried again.\n"
        "rs_context_optimize(DEST,CARRIER,CUT,GRAMMAR,PARTITION,SLOT); exact identity plus listed fixed alternatives; TOTAL ties retain identity.\n"
        "rs_checkpoint(FOLD,\"PATH\"); verified process-persistent fixed witness; exclusive native output, no crash-durability guarantee.\n"
        "Checkpoint reload loader has separate byte/record/node/edge caps; cancellation is checked around that load pass.\n"
        "rs_envelopes(FOLD); bounded per-class relaxation over every grammar choice.\n"
        "rs_context(FOLD,CUT); fixed-carrier context at a local fold node ID; CUT accepts checked integer expressions.\n"
        "rs_context_envelopes(CARRIER,CUT,GRAMMAR,PARTITION,SLOT); contextual per-class relaxation over a selected root slot.\n"
        "PARTITION and SLOT are zero-based selectors at GRAMMAR's root; CUT is a local CARRIER fold node ID.\n"
        "Context O excludes the cut part and edge; D includes the edge at the cut state; fixed root closure counts UA once.\n"
        "load_fasta(NAME,FASTA,NEWICK,REFERENCE); apply_vcf(DEST,SOURCE,VCF,CHROM); strings quoted or existing path constants.\n"
        "Text imports publish raw independently owned TREEs; fitch(PREFIX,TREE) assigns ancestors explicitly. Native strict concrete/VCF profiles apply.\n"
        "Newick saves an explicit TREE topology with quoted primary leaf names; UA/internal labels, aliases, weights and genomes are omitted.\n"
        "sample_batch(PREFIX, DAG, SEED, START, COUNT);\n"
        "sample_min_many(PREFIX, SOURCE, SEED, START, COUNT); stored-mutation minimum trees.\n"
        "sample_max_many(PREFIX, SOURCE, SEED, START, COUNT); full-uniform maximum stored-record trees, including UA.\n"
        "trim_max(DEST,SOURCE); owned union of all maximum stored-record paths, including UA; no Fitch reassignment.\n"
        "sample_rf_min_many/sample_rf_max_many(PREFIX,SOURCE,REFERENCE,SEED,START,COUNT); full-uniform separate-reference RF occurrence optima.\n"
        "trim_rf_min/trim_rf_max(DEST,SOURCE,REFERENCE); all RF-optimal paths; exact named taxa, independent genomes/weights.\n"
        "RF sums rooted clade occurrences over all physical reference trees, including singleton/full clades; unary repeats can give negative scores.\n"
        "sample_diverse_many(PREFIX,SOURCE,SEED,START,POOL,COUNT[,KEEP]); exact LOCAL record-optimal pool, unique topologies/Fitch cutoff ties, true farthest-first internal-clade multiset RF.\n"
        "edge_penalties(SOURCE); exact uint64 full-tree forced-edge record minima and global penalties.\n"
        "penalty_graph(DEST,SOURCE); full owned graph with exact float32 penalty weights; tree weight sum is not the parsimony gap.\n"
        "score_histogram(SOURCE,SUPPORT,WORK); exact stored-record score/multiplicity over ALL physical trees, bounded sparse support/work/query memory.\n"
        "spr_checkpoint(DEST,SOURCE,RADIUS,CAP,PACKET,PACKETS[,ROWS[,MS]]); verified TREE at packet fences. ROWS0..16/default0 needs index when positive; MS0 disables soft budget, PACKETS0 needs MS>0.\n"
        "spr_min_many(PREFIX, SOURCE, SAMPLE_SEED, SPR_SEED, START, COUNT, TRIALS); minimum views into retained SPR.\n"
        "spr_min_best_many(PREFIX, SOURCE, SAMPLE_SEED, START, COUNT, RADIUS, PAIR_CAP); complete radius-best SPR.\n"
        "spr_min_descent_many(PREFIX, SOURCE, SAMPLE_SEED, START, COUNT, RADIUS, PAIR_CAP, MAX_EPOCHS); repeated complete best SPR.\n"
        "spr_min_feedback(DEST, BASE, SAMPLE_SEED, COUNT, RADIUS, PAIR_CAP, MAX_EPOCHS, ROUNDS); private baseline-first feedback.\n"
        "spr_min_collect(DEST, BASE, SEED, COUNT, RADIUS, PAIR_CAP, MAX_MOVES, ROUNDS); ranked profitable baseline alternatives.\n"
        "merger_collect(BUILDER, SEED, START, COUNT, RADIUS, PAIR_CAP, MAX_MOVES); strict ranks into READY merger; separate publish.\n"
        "merger_collect_neutral(BUILDER, SEED, START, COUNT, RADIUS, PAIR_CAP, MAX_MOVES); profitable/equal-score records; same counts/publish rules.\n"
        "merger_collect_all(M,SEED,START,COUNT,RADIUS,PAIR_CAP); checked expressions; ALL strict directed records in traversal order; explicit publish.\n"
        "merger_collect_all_rounds(M,SEED,START,COUNT,RADIUS,PAIR_CAP,ROUNDS,PATIENCE); ALL rounds; observed pre-round patience; explicit publish.\n"
        "merger_walk_neutral(M,SAMPLE_SEED,MOVE_SEED,START,COUNT,RADIUS,PAIR_CAP,MAX_STEPS); uniform nonworsening final endpoint, COUNT=1..4, STEPS=1..64; explicit publish.\n"
        "merger_walk_budgeted(M,SAMPLE_SEED,MOVE_SEED,START,COUNT,RADIUS,CAP,budget(STEPS,THRESHOLD,BUDGET)); checked expressions/constants, COUNT=1..4, final STEPS=1..64; explicit publish.\n"
        "merger_walk_checkpoints(M,SAMPLE_SEED,MOVE_SEED,START,COUNT,RADIUS,CAP,budget(STEPS,THRESHOLD,BUDGET)); retains every accepted verified level; explicit publish.\n"
        "merger_walk_fanout(M,SAMPLE_SEED,MOVE_SEED,START,COUNT,RADIUS,CAP,search(STEPS,THRESHOLD,BUDGET,MOVES)); final STEPS=1..64 then same-endpoint strict ranks; shared RADIUS/CAP, MOVES=1..50; explicit publish.\n"
        "merger_walk_checkpoints_fanout(M,SAMPLE_SEED,MOVE_SEED,START,COUNT,RADIUS,CAP,search(STEPS,THRESHOLD,BUDGET,MOVES)); checkpoints then same-endpoint strict ranks; shared RADIUS/CAP, MOVES=1..50; explicit publish.\n"
        "merger_walk_weighted(M,SAMPLE_SEED,MOVE_SEED,START,COUNT,RADIUS,CAP,anneal(STEPS,THRESHOLD,BUDGET,TEMP_MILLI,COOL_PPM)); weighted final endpoint, STEPS=1..64; explicit publish.\n"
        "spr(PREFIX, SEED, START, TRIALS, TREE0[, TREE1[, TREE2[, TREE3]]]);\n"
        "fitch(PREFIX, TREE0[, TREE1[, TREE2[, TREE3]]]);\n"
        "merge(OUT, INPUT0[, INPUT1[, INPUT2[, INPUT3]]]);\n"
        "merge_prepared(OUT, INPUT0[, INPUT1[, INPUT2[, INPUT3]]]); opt-in private preparation, ordered serial import.\n"
        "merge_fragment(DEST, BASE, FRAGMENT); enriches all existing matching child-clade contexts.\n"
        "merge_fragments(DEST, BASE, FRAGMENT0[, FRAGMENT1[, FRAGMENT2]]); adds 1..3 fragments in order.\n"
        "merge_fragments_final(DEST, BASE, FRAGMENT0[, FRAGMENT1[, FRAGMENT2]]); reconciles 1..3 fragments against request-final contexts.\n"
        "merge_subdag(DEST, BASE, DONOR, SOURCE_EDGE); merges the closed descendant DAG selected by a donor runtime edge.\n"
        "merge_subdags_final(DEST, BASE, DONOR0, EDGE0[, DONOR1, EDGE1[, DONOR2, EDGE2]]); reconciles 1..3 selected DAGs together.\n"
        "merge_subdags_final_prepared(DEST,BASE,D0,E0[,D1,E1[,D2,E2]]); checked EDGE expressions, joined private preparation then ordered integration.\n"
        "Prepared selected DAGs use --prepare-bytes per unique(handle,edge); --donor-bytes 0 keeps independent preparation, positive enables shared donor work.\n"
        "merger_begin(BUILDER, BASE); merger_stage(BUILDER, DONOR, EDGE); merger_publish(DEST, BUILDER); merger_retire(BUILDER);\n"
        "merger_publish_prepared(DEST, BUILDER); opts into an owner-local retained snapshot layout plan.\n"
        "merger_publish_trimmed(DEST,M,SOURCE_BYTES); publishes all minimum-record-cost paths, then save(DEST,path).\n"
        "merger_optimize(M,SEED,START,COUNT,sampling(MODE,SOURCE_BYTES,TREE_BYTES),rounds(ITERATIONS,PATIENCE,STAGES,PAIR_CAP,K));\n"
        "merger_optimize_random(M,SAMPLE_SEED,MOVE_SEED,START,sampling(MODE,SOURCE,TREE),random(I,P,A,T));\n"
        "merger_optimize_random_begin(M,SAMPLE_SEED,MOVE_SEED,START,sampling(MODE,SOURCE,TREE),random(TOTAL,PATIENCE,A,T));\n"
        "  Executes one iteration; TOTAL positive, PATIENCE0 disables early stopping. Generic step/status follow the most recent admitted begin.\n"
        "  One source tree per iteration; I/P1..4, A1..10, T1..100 total pair attempts. Native-valid alternatives include ties/worse/duplicates, then baseline LAST.\n"
        "MODE=minimum|minimum_uniform|all_local|all_uniform|edge_weight|edge_weight_uniform|rf_minsum|rf_minsum_uniform|rf_maxsum|rf_maxsum_uniform|minimum_ua_free|minimum_ua_free_uniform; strict parsimony best-K, doubling radii and conditional refresh.\n"
        "rounds(all_profitable,ITERATIONS,PATIENCE,STAGES,PAIR_CAP,0) selects every strict profitable directed move; sampling MODE independently selects source trees.\n"
        "rounds(exhaustive_weighted,I,P,STAGES,CAP,K,execution(SCAN,B,WORK,OUTPUT,scoring(PC,NC,QUERY))) evaluates all eligible candidates; NC>0, K1..50.\n"
        "rounds(reference_weighted_best,I,P,STAGES,CAP,K,execution(SCAN,B,WORK,OUTPUT,scoring(PC,NC,QUERY))) uses PC*delta-NC*novel_nodes<=0; raw delta<=0 if NC>0, otherwise strict; K1..50.\n"
        "Begin accepts the same selector and execution/scoring policy with rounds(TOTAL,PATIENCE,STAGES,CAP,MAX); default saved weighted K is1 and MAX is the clade limit.\n"
        "Begin also accepts rounds(all_profitable,TOTAL,PATIENCE,STAGES,CAP,MAX); saved max_moves=0; minimum-record source modes also support drift.\n"
        "Edge-weight modes support COUNT1..4 with disabled drift; patience takes MIN actual original whole-sample edge-weight sum.\n"
        "Exact weight ties retain the first logical sample ID; strict preparation minima print separately.\n"
        "RF modes minimize/maximize summed RF against CURRENT's physical trees; _uniform counts optimal completions.\n"
        "RF COUNT1..4, disabled drift; signed original whole-sample observations and strict initial/refresh scores stay separate.\n"
        "UA-free modes exclude UA-edge records from sampling/ordinary patience, retaining raw records and fixed-UA Fitch.\n"
        "Drift samples follow that policy, but entry/post gates use full parsimony; reports distinguish these costs.\n"
        "SOURCE_BYTES admits distinct initial/refresh owners; TREE_BYTES limits initial TREEs. Publish/trim/save remain explicit.\n"
        "merger_optimize_begin(M,SEED,START,MIN,sampling(MODE,SOURCE,TREE),rounds(TOTAL,PATIENCE,STAGES,CAP,MAX[,execution(...)[,K]])[,COUNT]);\n"
        "Ordinary saved begin accepts K=1..50 after execution; omitted K stays1, ALL stays0. MAX is the leaf bound.\n"
        "  Executes chunk1 and saves progress; MIN/MAX0/0 whole, else2<=MIN<=MAX enables clade selection with actual whole fallback.\n"
        "  Saved begin execution(SCAN,B,WORK,OUTPUT[,scoring(PC,NC,QUERY)][,routing(SWITCH_AFTER,REFRESH)]) optionally delays clade selection and sets whole-radius refresh0/1.\n"
        "  SWITCH_AFTER uses global iterations across chunks; MIN0 requires SWITCH_AFTER0 and stays whole-only. Omitted routing keeps immediate clades and refresh1.\n"
        "  Saved automatic PATIENCE0 disables early stopping and configured drift; best/idle observations continue through TOTAL. One-shot PATIENCE remains1..4.\n"
        "  COUNT1..4 (default1); weighted K1..50 (default1) or ALL K0; scan lanes=workers, one extra lane budget group only above1. Only admitted work replaces an earlier cursor.\n"
        "merger_optimize_drift_begin(M,SEED,START,MIN,sampling(MODE,SOURCE,TREE),rounds(TOTAL,PATIENCE,STAGES,CAP,MAX),drift(SELECT,EMIT,STEPS,THRESHOLD,BUDGET,TEMP_MILLI,COOL_PPM,ATTEMPTS[,fanout(K,B,WORK,OUTPUT)])[,COUNT]);\n"
        "  COUNT1..4 (default1); four minimum modes only (including UA-free); weighted or ALL normal rounds; SELECT uniform|weighted, EMIT final|checkpoints, final STEPS1..64/checkpoints STEPS1..4, ATTEMPTS1..4.\n"
        "  drift(walk_only,SELECT,EMIT,STEPS,THRESHOLD,BUDGET,TEMP_MILLI,COOL_PPM,ATTEMPTS) publishes accepted moves only, with no baseline occurrence or fanout.\n"
        "  Optional fanout uses K1..50 and B1..4; B2..4 requires COUNT1..4 and positive per-lane WORK/OUTPUT limits, for final or checkpoint emission. Omitted fanout stays K1/B1; radius follows endpoint depth.\n"
        "  fanout(K,B,WORK,OUTPUT,scan(P,all_nodes|identical_sibling_leaves)): P0 retains full journals; positive P bounds candidate storage for uniform WALK and strict endpoint scans. Opt-ins require B2..4. Sibling condensation changes source multiplicity, retaining all destinations/payloads.\n"
        "  Weighted T=TEMP_MILLI/1000, cooling=COOL_PPM/1000000; outer SEED/SOURCE/CAP also configure drift.\n"
        "merger_optimize_step(M,CHUNK); CHUNK1..4 continues fixed TOTAL/IDs/config; status is read-only and counts0 effects.\n"
        "merger_optimize_status(M); saved cursor retires with MERGE; external mutation stales it; begin explicitly restarts.\n"
        "merger_add(BUILDER, SOURCE); ingests one complete compatible ordinary DAG without publishing an output.\n"
        "merger_add_prepared(M, INPUT0[, INPUT1[, INPUT2[, INPUT3]]]); opt-in private preparation, ordered retained ingestion.\n"
        "merger_stage_fragment(BUILDER, SOURCE); stages one compact anchored tree without publishing an output.\n"
        "begin(RUN, TREE, R0, R1, R2, R3, WAVES, TRIALS, SEED); advance(RUN); inspect(RUN); finish(RESULT, RUN); help; quit;\n"
        "clades(TREE, CURSOR, MIN_LEAVES, MAX_LEAVES, SCAN, LIMIT); retire(RUN); drop(NAME); objects;\n"
        "validate(NAME0[, NAME1[, NAME2[, NAME3]]]); checks 1..4 immutable graphs with independent jobs.\n"
        "extract(DEST, TREE, NODE); owns one unchanged eligible sampled/Fitch clade at a current runtime index.\n"
        "extract_many(PREFIX, TREE, NODE0[, NODE1[, NODE2[, NODE3]]]); owns 1..4 clades from ONE fresh atlas.\n"
        "merge_clade(DEST, PARENT, NODE, FRAGMENT); checks one parent/clade pair and publishes a complete merged_result.\n"
        "merge_clades(DEST, PARENT, NODE0, FRAGMENT0[, NODE1, FRAGMENT1[, NODE2, FRAGMENT2]]); checks 1..3 ordered pairs.\n"
        "merge_clades_into(DEST, BASE, PARENT, NODE0, FRAGMENT0[, NODE1, FRAGMENT1]); accumulates 1..2 checked variants with BASE.\n"
        "const NAME = EXPR; or const NAME = \"PATH\"; defines an earlier-only immutable value within one submission.\n"
        "Bare constant aliases infer numeric/path type; load/save accept quoted paths or bare path names.\n"
        "Checked uint64 decimal +,-,*,groups; earlier numeric constants (max22).\n"
        "Weighted T=TEMP_MILLI/1000.0, rate=COOL_PPM/1000000.0 (COOL_PPM<=1000000); T=0 is greedy, not uniform.\n"
        "Exception: merge_subdag SOURCE_EDGE, merge_subdags_final EDGE0..2 and merger_stage EDGE are single decimal uint64 literals.\n"
        "Sample_min_many SEED, START and COUNT are also single decimal uint64 literals, not constants/expressions.\n"
        "Names are identifiers; expression limits32 tokens/depth8. WAVES=1..4, TRIALS=1..8.\n"
        "Clades use sampled-runtime cursors, MIN_LEAVES>=2, MAX_LEAVES>=MIN_LEAVES, SCAN>0, LIMIT=1..64.\n"
        "Owned sampling; search uses four sampled-runtime roots, one active run, all-wave publication.\n"
        "Sample batches publish PREFIX_0.._3 together from one prepared source; COUNT=1..4, PREFIX<=61.\n"
        "Checked logical IDs START..START+COUNT-1; each verified tree owns a private output budget.\n"
        "Minimum sampling: ONE read-only cost table; publish 1..4 independent owned trees all-or-none.\n"
        "Objective: stored mutation RECORDS incl UA, not alleles, float weights or reoptimized Fitch.\n"
        "Minimum edges tie locally uniformly, NOT uniformly over whole optimal trees.\n"
        "PREFIX<=61, COUNT=1..4, checked contiguous IDs; old sample/sample_batch stay uniform, syntax unchanged.\n"
        "minimum_* preparation timers nest source_prepare_ns; retained payload is not whole controller charge.\n"
        "spr_min_many takes five single decimal uint64 literals: COUNT=1..4, TRIALS=1..8, checked START+COUNT-1.\n"
        "One minimum plan selects views and retires before search/final exact Fitch assignment; no initial owned samples.\n"
        "SOURCE must be a complete DAG/tree, not an anchored fragment; selected views obey search caps.\n"
        "spr_min_best_many uses five literal uint64s; COUNT=1..4, RADIUS/PAIR_CAP positive, checked candidate spans.\n"
        "Scan ALL lateral pairs against one baseline; cap truncation fails without publication, even after an improving prefix.\n"
        "Only complete scans commit strict best, ties by (src,dst); exact Fitch assignment required.\n"
        "spr_min_descent_many takes six literal uint64s; positive RADIUS/PAIR_CAP/MAX_EPOCHS, checked full history and journals.\n"
        "Complete no-improvement converges; last allowed winner means bounded progress, not convergence.\n"
        "One view/working/candidate set per trajectory; one final assignment; later failure publishes nothing.\n"
        "Feedback uses six literal uint64s, COUNT=1..4, ROUNDS=1..2, positive radius/cap/epochs and DEST<=63.\n"
        "BASE is seeded once; each round samples a fresh validated canonical DAG using checked IDs round*COUNT+i.\n"
        "Assign/verify all baselines before ordered ingestion/search; add assigned endpoints only after strict commits.\n"
        "One final merged_result or none; private generation IDs, budgets once, no timing/convergence promise.\n"
        "Collect uses six literal uint64s; MAX_MOVES=1..4, COUNT=1..4, ROUNDS=1..2, radius/cap positive, DEST<=63.\n"
        "Complete one baseline scan, rank strict improvements by(score,src,dst), then assign/verify/rollback each stored pair.\n"
        "Baseline-first ingestion; equal output topologies are NOT deduplicated. Cap/error publishes nothing, not a rank prefix.\n"
        "native_source/controller_current_bytes describe pre-runtime CURRENT charges with the table once; final controller is retired.\n"
        "SPR publishes 1..4 assigned trees/fragments together; PREFIX<=61, TRIALS=1..8, checked IDs START+i.\n"
        "Inputs need genuine sampled/Fitch-tree or fragment SPR eligibility; each fragment keeps its kind and fixed UA.\n"
        "Mixed/repeated/empty-UA fragment requests retain anchored_fragment; working+output per job and one controller are reserved.\n"
        "Only strict Fitch-optimum decrease is accepted; ties/worse roll back. Improvement is not guaranteed.\n"
        "Fitch publishes PREFIX_0.._3 together from 1..4 sampled/Fitch trees or fragments; PREFIX is at most 61 bytes.\n"
        "Each fragment-derived output retains anchored_fragment and its fixed UA, including in mixed/repeated batches.\n"
        "Verified outputs each own a private budget; workers parallelize jobs, not one tree's DP.\n"
        "Merge ingests 1..4 ordered compatible reference-UA graphs serially into one new owned merged_result.\n"
        "Repeats add current-projection multiplicity, not ancestry; failed merge publishes nothing.\n"
        "Merge_fragment seeds one complete BASE then adds one anchored_fragment's proper-subset tree locally.\n"
        "All call-entry matching child-clade contexts receive it, regardless of parent genome; no match is an error.\n"
        "Native fragment identity/genome/reference/branching checks apply; no new samples or UA fallback.\n"
        "One serial merger/snapshot/validation/output; merge+output LIMITs, no controller/atlas or intermediate graph.\n"
        "Its counts are local occurrence history, not a complete variant, novelty or optimizer-policy claim.\n"
        "Merge_fragments seeds BASE once, ingests 1..3 anchored fragments IN ORDER, then snapshots/validates/publishes once.\n"
        "Each fragment sees call-entry contexts incl earlier additions, never future ones; order affects science.\n"
        "Unmatched input fails immediately; later inputs cannot rescue it. Repeats count per ingestion.\n"
        "One merge+output LIMIT each, no multiplied quotas; ALL source/name/kind checks precede native work.\n"
        "Merge_fragments_final stages ALL 1..3 local fragments first, then attaches ALL roots against ONE final node prefix.\n"
        "Earlier roots may use legal contexts from later inputs in THIS request; every root must match.\n"
        "No persistent orphans, later-request revival, fixpoint, UA fallback or parallel mutable merge.\n"
        "No bitwise input-order guarantee for ties, occurrence history or IDs.\n"
        "Staged != attached/published; batch/fragment rows separate phases and active times.\n"
        "One serial seed/merger/snapshot/validation/output; one merge+output LIMIT each; compatibility unchanged.\n"
        "Merge_subdag takes ordinary complete BASE and DONOR graphs; SOURCE_EDGE is DONOR's CURRENT RUNTIME edge index.\n"
        "Its parent must be real/non-UA; its child selects ALL reachable nodes/edges/alternatives/shared descendants once.\n"
        "The selected parent's absolute genome and edge weight define the boundary and context-attachment weight.\n"
        "Full DONOR validation/source-sized selection scratch/scans precede local projection/exact context matching.\n"
        "The selected DAG must be a branching proper subset with unchanged existing leaf identities/genomes.\n"
        "No temporary fragment, controller/atlas or intermediate output; one merge+output LIMIT and one serial owned publication.\n"
        "Source IDs, sampled BFS IDs and other outside incoming edges are not substitute attachment selectors.\n"
        "Merge_subdags_final stages ALL 1..3 selected DAGs, freezes one final canonical prefix, then attaches EVERY root.\n"
        "A later selected DAG may provide an earlier root's context within this request; every root must match.\n"
        "Each identical immutable DONOR validates once per call, never cached across calls.\n"
        "Repeated donors contribute local records/edges per selection; validation reuse is NOT science deduplication.\n"
        "ALL local interning precedes attachments; equal-weight ties/history/IDs need not be bitwise order-independent.\n"
        "One BASE/serial merger/snapshot/validation/output and one merge+output LIMIT; no intermediate graph or multiplied quotas.\n"
        "Selection rows identify the first zero-based donor-validation request; validation/selection/alternative times are nested work.\n"
        "BUILDER seeds BASE once and owns staged root intents, borrowing neither BASE nor DONOR graphs.\n"
        "Merger_stage revalidates DONOR; intent growth uses merger budget/global bounds, not a fixed three-stage cap.\n"
        "Publish preflights ALL roots; WAITING succeeds once: published=0/result=none, no graph.\n"
        "After staging, publish FRESH; replay never retries consumed WAITING.\n"
        "READY reconciles all roots (old roots/new contexts too), then snapshots/validates one owned output.\n"
        "Builder survives repeated publication; prior outputs stay independent/immutable.\n"
        "No UA fallback/new taxa or graph/run replacement; graph/run/builder names share collision checks.\n"
        "Charge held MERGE once, one OUTPUT per publication; objects has a distinct merger row.\n"
        "Native stage/commit poison stays charged/inspectable until retire; output-only failure need not poison.\n"
        "Prepared publication retains canonical order/edge IDs/layout counts in MERGE, never output/genome handles.\n"
        "Node/edge growth invalidates; occurrence/weight-only hits read live stored weights.\n"
        "Every hit writes/transfers/finalizes and fully validates a fresh independent graph.\n"
        "plan_* is current-call work; plan_bytes is retained payload capacity, not whole-budget ownership.\n"
        "Prepare nests snapshot; transfer-plan/seed-check nest transfer/finalize, not disjoint costs.\n"
        "WAITING: result=none, no plan attempt; old merger_publish stays uncached, response unchanged.\n"
        "Merger_add accepts ordinary loaded/sampled/Fitch/merged owners, never an anchored_fragment, even with an empty boundary.\n"
        "It uses native whole-graph mutation projection, not selected-DAG full DONOR validation; no new taxa or changed leaf genomes.\n"
        "Drop source afterward; current projection adds once, not lost snapshot ancestry.\n"
        "No slot/controller/output; old roots backfill new contexts on next publish.\n"
        "Prepared layout invalidates on node/edge growth; occurrence/minimum-weight hits read live weights.\n"
        "Merger_stage_fragment requires an anchored_fragment, including empty-UA outputs; ordinary owners reject.\n"
        "It validates the compact proper-subset branching tree with its fixed UA, then owns local records and one root intent.\n"
        "The boundary reconstructs absolute genomes, not a parent-genome filter; no selection pass or full-DONOR scan.\n"
        "Source may drop immediately. Mixed tree/DAG intents share all-root WAITING/backfill, one budget and prepared layout rules.\n"
        "Local staging, intent retention and final statistics are distinct; accepted native failure can poison until retire.\n"
        "Finish finalizes a successful prefix; retirement discards private work without creating a result. Occupied names are rejected.\n"
        "Drop releases one graph/name without cascading; a retained run's source is protected until retire.\n"
        "Objects lists copied graph/run metadata and workspace accounting once without advancing or inspecting.\n"
        "Validation uses one transient controller and one score-budget scratch per input; no result objects or validation cache.\n"
        "Each validator is serial; worker/job counts do not prove CPU overlap.\n"
        "Extract prepares a fresh full-source controller-budget atlas; fragment+verification use a private output budget.\n"
        "Extract_many shares only that one atlas, checks every anchor first and publishes PREFIX_0.._3 together or none.\n"
        "Repeated/overlapping nodes are allowed; PREFIX<=61, one output LIMIT per result, serial extraction/verification.\n"
        "Its anchored_fragment owns the source-parent UA boundary and supports validate/stats/objects/fitch/spr/drop plus merge_fragment/merge_fragments/merge_fragments_final/merger_stage_fragment and checked merge_clade/merge_clades/merge_clades_into.\n"
        "Merge_clade requires an eligible ordinary-reference-UA sampled/Fitch parent and an exactly compatible fragment at parent NODE.\n"
        "It owns the original parent PLUS a substituted variant, not a destructive graft or exactly-two-tree guarantee.\n"
        "Fresh atlas/controller, merger and output LIMITs are reserved; native execution is serial, added is not novelty or improvement.\n"
        "Merge_clades shares ONE atlas/bind/snapshot/output for 1..3 pairs; each substitutes into the SAME immutable original parent.\n"
        "It owns original PLUS independent variants, NOT a cumulative multi-graft; repeats/overlaps need native compatibility.\n"
        "Any failure publishes nothing; each addition still scans original nodes/edges, with no cache or parallel merge.\n"
        "Fragment export, ordinary merge, samplers, run, clades and single/batch re-extraction remain forbidden.\n"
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
                command_frontend& frontend, uint32_t workers, error& err, uint64_t committed_prefix) noexcept {
  uint64_t total_committed{}; bool pending{}, continuation{}; char chunk[4096]{};
  auto failed = [&]() {
    if (diagnostics) {
      uint64_t cumulative{};
      if (checked_add(committed_prefix, total_committed, cumulative))
        fprintf(diagnostics, "larch3: stopped after committed_commands=%llu; %s (offset %llu)\n",
          (unsigned long long)cumulative, err.message, (unsigned long long)err.offset);
      else
        fprintf(diagnostics,
          "larch3: stopped after committed_commands=overflow; prior_committed_commands=%llu; stream_committed_commands=%llu; %s (offset %llu)\n",
          (unsigned long long)committed_prefix, (unsigned long long)total_committed,
          err.message, (unsigned long long)err.offset);
    }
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
