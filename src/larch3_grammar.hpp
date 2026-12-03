#pragma once

#include <ckit/grammar.hpp>

namespace ogi_phylo::larch3::grammar_detail {

inline constexpr uint64_t syntax_key = 0x6c61726368330001ULL;
inline constexpr uint64_t command_key = 0x6c61726368330002ULL;
// ONE copied policy fact on the same drift-begin owner; no retained profile.
inline constexpr uint64_t optimize_drift_policy_key = 0x6c61726368330003ULL;
// Optional copied execution policy on the SAME command owner. Words0..4 are
// command kind, scan lanes, candidate lanes, private WORK cap, private OUTPUT cap.
// Word5 is the existing move-mode tag. Word6 optionally carries saved ordinary
// ranked K1..50 (zero omitted); words7..9 carry optional saved routing and
// words10..15 remain unused.
inline constexpr uint64_t optimize_execution_policy_key = 0x6c61726368330004ULL;
// Optional nonnegative scoring policy: words0..3 are kind, PC, NC, QUERY.
inline constexpr uint64_t optimize_scoring_policy_key = 0x6c61726368330005ULL;
// Optional exact part-anchor name on the SAME part command owner. Words0..4
// are kind, query, begin, end, captured owner. Main ready word15 distinguishes
// the named selector; syntax word15 remains0.
inline constexpr uint64_t part_anchor_key = 0x6c61726368330006ULL;
inline constexpr uint64_t load_kind = 1, stats_kind = 2, drop_kind = 12,
                                 save_kind = 14, validate_kind = 19;
inline constexpr uint64_t fitch_kind = 15, merge_kind = 16, merge_prepared_kind = 47;
inline constexpr uint64_t help_kind = 3, quit_kind = 4, advance_kind = 7,
  inspect_kind = 8, finish_kind = 9, retire_kind = 11, objects_kind = 13;
inline constexpr uint64_t merger_add_prepared_kind = 48;
inline constexpr uint64_t sample_kind = 5, sample_batch_kind = 17,
  extract_kind = 20, extract_many_kind = 22;
inline constexpr uint64_t spr_kind = 18, begin_kind = 6, clades_kind = 10,
  merge_clade_kind = 23, merge_clades_kind = 24, merge_clades_into_kind = 25;
inline constexpr uint64_t constant_kind = 21;
inline constexpr uint64_t merge_fragment_kind = 26;
inline constexpr uint64_t merge_fragments_kind = 27;
inline constexpr uint64_t merge_fragments_final_kind = 28;
inline constexpr uint64_t merge_subdag_kind = 29;
inline constexpr uint64_t merge_subdags_final_kind = 30;
inline constexpr uint64_t merger_begin_kind = 31;
inline constexpr uint64_t merger_stage_kind = 32;
inline constexpr uint64_t merger_publish_kind = 33;
inline constexpr uint64_t merger_retire_kind = 34;
inline constexpr uint64_t merger_publish_prepared_kind = 35;
inline constexpr uint64_t merger_add_kind = 36;
inline constexpr uint64_t merger_stage_fragment_kind = 37;
inline constexpr uint64_t sample_min_many_kind = 38;
inline constexpr uint64_t spr_min_many_kind = 39;
inline constexpr uint64_t spr_min_best_many_kind = 40;
inline constexpr uint64_t spr_min_descent_many_kind = 41;
inline constexpr uint64_t spr_min_feedback_kind = 42;
inline constexpr uint64_t spr_min_collect_kind = 43;
inline constexpr uint64_t merger_collect_kind = 44;
inline constexpr uint64_t merger_collect_neutral_kind = 45;
inline constexpr uint64_t merger_walk_neutral_kind = 46;
inline constexpr uint64_t merger_walk_budgeted_kind = 49;
inline constexpr uint64_t merger_walk_checkpoints_kind = 50;
inline constexpr uint64_t merger_walk_fanout_kind = 51;
inline constexpr uint64_t merger_walk_checkpoints_fanout_kind = 52;
inline constexpr uint64_t merger_walk_weighted_kind = 53;
inline constexpr uint64_t merger_collect_all_kind = 54;
inline constexpr uint64_t merger_collect_all_rounds_kind = 55;
inline constexpr uint64_t merger_publish_trimmed_kind = 56;
inline constexpr uint64_t merger_optimize_kind = 57;
inline constexpr uint64_t merge_subdags_final_prepared_kind = 58;
inline constexpr uint64_t merger_optimize_begin_kind = 59, merger_optimize_step_kind = 60,
                                 merger_optimize_status_kind = 61;
inline constexpr uint64_t merger_optimize_drift_begin_kind = 62;
inline constexpr uint64_t merger_optimize_random_kind = 63;
inline constexpr uint64_t merger_optimize_random_begin_kind = 64;
inline constexpr size_t source_edge_word = 7;
// Plural selected-DAG commands use11..13 for three EDGE ranges/values;
// constants' initializer tag at13 belongs to a different command layout.
inline constexpr size_t source_edges_word = 11;
inline constexpr size_t initializer_word = 13;
enum class initializer : uint64_t { quoted_path = 1, alias = 2, numeric = 3 };
enum class arithmetic_action : uint16_t { add, subtract, multiply };
enum class numeric_leaf_action : uint16_t { integer, name };

struct constant_syntax {
  size_t name_begin{}, name_end{}, initializer_begin{}, initializer_end{};
  initializer kind{};
};
struct resident_command_syntax {
  uint64_t kind{}, candidates{}, name_count{}, edge_count{}, record_operation{};
  ckit::grammar::token_range names[5]{};
  // Bounded integer captures: source edges or explicit minimum-operation IDs.
  // Kinds54/55 retain five/seven original checked-expression ranges here;
  // kind56 retains its one original SOURCE_BYTES expression.
  ckit::grammar::token_range source_edges[7]{};
  ckit::span problem{};
};
inline constexpr size_t record_objective_word = 13;
// Kinds38/56: 0 legacy minimum/merger trim, 1 maximum records,
// 2/3 separate-reference RF min/max; kind38 tag4 is diverse sampling,
// Kind56 tags4/5 are integer edge analysis/exact weighted projection;
// tag6 is ALL-physical score histogram with two numeric limits;
// tag7 is a verified SPR checkpoint with four limits, optional ROWS and MS.
// tag8 is grouped scan/retain: four scan limits, COMMITS, ROWS, optional MS.
// RF uses three name spans1..6,
// numeric words7..9/count10 (sample only), selector13/environment14/count15.
inline constexpr size_t rf_numeric_word = 7, rf_numeric_count_word = 10;
// Sampled RS round: three name spans1..6 and four numbers7..10/count11.
// This local policy leaves RF's three-number/count10 layout unchanged.
inline constexpr size_t sampled_round_numeric_word=7,sampled_round_count_word=11;
// Local SPR search/round alone may append WORKERS as number5 at word11;
// that form moves count to12. Omitted-worker forms keep count11 unchanged.
inline constexpr size_t locus_parallel_count_word=12;
// Local sampled search: two names1..4, count5 and five numbers6..10.
inline constexpr size_t sampled_search_numeric_word=6,sampled_search_count_word=5;
inline constexpr bool reference_rf_operation(uint64_t mode) noexcept {return mode==2||mode==3;}
enum class object_path : uint64_t { none, quoted, named };
// SAVE alone uses word8 for this format tag; validate's name ranges own the
// same word in their distinct command layout. Native is the omitted default.
enum class save_format : uint64_t { native, newick };
// The stats family owns a bounded query selector; no 65th candidate bit.
enum class object_query : uint64_t { inventory, rs_score, rs_fold, rs_fold_stats, rs_drop, rs_share, rs_compatible, rs_union, rs_envelopes, rs_context, rs_context_envelopes, rs_optimize, rs_context_optimize, rs_checkpoint, rs_fold_input, rs_spr_sweep, rs_spr_descent, rs_spr_descent_reuse, rs_part_display, rs_part_joint, rs_part_bnb, rs_part_bnb_cached, rs_part_bnb_cached_early, rs_part_joint3, rs_part_bnb_cached_early3, rs_part_bnb3, rs_part_bnb_cached3, rs_part_bank_begin, rs_part_bank_add, rs_part_bank_joint, rs_part_bank_bnb, rs_part_bank_bnb_cached, rs_part_bank_bnb_cached_early, rs_part_bank_stats, rs_part_bank_retire, rs_part_bank_checkpoint, rs_part_bank_restore, rs_part_bank_begin_partitioned, rs_part_bank_pair, rs_part_bank_pair_bnb, rs_part_bank_pair_bnb_cached, rs_part_bank_add_pair, rs_part_bank_pair_bnb_cached_early, rs_part_bank_triple, rs_part_bank_triple_bnb, rs_part_bank_triple_global_bnb, rs_part_bank_round, rs_sampled_round, rs_part_bank_round_continue, rs_part_bank_checkpoint_continuation, rs_sampled_search, rs_sampled_search_continue, rs_checkpoint_continuation, rs_search_restore, rs_scaffold_bounds, rs_scaffold_optimize, rs_scaffold_optimize_bnb, rs_chart_bounds, rs_chart_prefix_bounds, rs_chart_prefix_fanout, rs_chart_optimize, rs_part_bank_add_chart, rs_part_bank_accumulate, rs_part_bank_accumulate_preserving, rs_part_bank_accumulation_begin, rs_part_bank_accumulation_next, rs_part_bank_checkpoint_accumulation, rs_part_bank_accumulation_status, rs_spr_begin, rs_spr_advance, rs_spr_status, rs_spr_finish, rs_spr_drop, rs_spr_checkpoint, rs_spr_restore, rs_descent_begin, rs_descent_advance, rs_descent_status, rs_descent_finish, rs_descent_drop, rs_descent_checkpoint, rs_descent_restore, rs_chart_begin, rs_chart_advance, rs_chart_status, rs_chart_finish, rs_chart_drop, rs_chart_checkpoint, rs_chart_restore, rs_chart_begin_parallel, rs_chart_advance_parallel, rs_spr_advance_parallel, rs_descent_advance_parallel, rs_chart_builder_begin, rs_chart_builder_add, rs_chart_builder_status, rs_chart_builder_drop, rs_chart_builder_search, rs_chart_builder_checkpoint, rs_chart_builder_restore, rs_conditional_chart_builder_begin, rs_conditional_chart_builder_add, rs_conditional_chart_builder_status, rs_conditional_chart_builder_drop, rs_conditional_chart_search, rs_conditional_chart_advance, rs_conditional_chart_advance_parallel, rs_conditional_chart_status, rs_conditional_chart_finish, rs_conditional_chart_drop, rs_conditional_chart_builder_checkpoint, rs_conditional_chart_builder_restore, rs_conditional_chart_checkpoint, rs_conditional_chart_restore, rs_conditional_chart_accumulation_begin, rs_conditional_chart_accumulation_next, rs_conditional_chart_accumulation_status, rs_conditional_chart_accumulation_checkpoint, rs_conditional_chart_accumulation_restore, rs_locus_spr, rs_locus_search, rs_locus_round, rs_locus_round_protected, rs_locus_trajectory, rs_part_bank_carrier, rs_locus_search_begin, rs_locus_search_advance, rs_locus_search_status, rs_locus_search_finish, rs_locus_search_drop, rs_locus_search_checkpoint, rs_locus_search_restore, rs_locus_trajectory_whole,
  rs_local_domain_begin,rs_local_domain_advance,rs_local_domain_status,rs_local_domain_finish,
  rs_local_domain_drop,rs_local_domain_checkpoint,rs_local_domain_restore,rs_local_domain_query,
  rs_local_domain_experiment,rs_local_domain_fork,rs_local_domain_refine,rs_local_domain_refine_status,
  rs_local_prepare,rs_local_refine_next,rs_local_refine_publish,rs_local_refine_discard,rs_local_refine_prepared_status,
  rs_local_domain_large_experiment,rs_local_domain_continue,rs_local_prepare_first,
  rs_local_domain_large_experiment_from_fold,rs_local_refine_next_cuts,rs_local_domain_scaffold,rs_local_domain_scaffold_spr,
  rs_local_domain_enrich,rs_local_domain_enrich_status,
  rs_local_domain_enrich_begin,rs_local_domain_enrich_part,rs_local_domain_enrich_end,rs_local_domain_sweep,
  rs_local_domain_optimize,rs_local_domain_split,
  rs_local_domain_session_begin,rs_local_domain_session_advance,
  rs_local_domain_session_status,rs_local_domain_session_discard,rs_local_domain_line_begin,rs_local_domain_carve,
  rs_local_domain_induced,rs_local_domain_induced_optimize,chart_free,
  chart_begin,chart_advance,chart_status,chart_frontier,chart_finish,chart_end,chart_extend,chart_port_quote,chart_checkpoint,
  grammar_price,enrich_round,enrich_round_keep,
  chart_part_plan,chart_part_extract,chart_part_summary,merger_enrich,merger_enrich_keep,chart_context,chart_portfolio,chart_enrich,chart_join,
  plateau_optimize };
inline constexpr bool local_session_query(object_query q) noexcept {
  return q>=object_query::rs_local_domain_session_begin&&q<=object_query::rs_local_domain_line_begin;
}
inline constexpr bool local_scaffold_query(object_query q) noexcept {
  return q==object_query::rs_local_domain_scaffold||q==object_query::rs_local_domain_scaffold_spr;
}
inline constexpr bool local_experiment_query(object_query q) noexcept {
  return q==object_query::rs_local_domain_experiment||q==object_query::rs_local_domain_large_experiment||
    q==object_query::rs_local_domain_large_experiment_from_fold||local_scaffold_query(q);
}
inline constexpr bool local_continued_query(object_query q) noexcept {
  return q==object_query::rs_local_domain_continue||q==object_query::rs_local_prepare_first||
    q==object_query::rs_local_refine_next_cuts||q==object_query::rs_local_domain_enrich||q==object_query::rs_local_domain_enrich_status;
}
inline constexpr bool local_enrichment_query(object_query q) noexcept {
  return q>=object_query::rs_local_domain_enrich_begin&&q<=object_query::rs_local_domain_split;
}
inline constexpr bool local_preparation_query(object_query q) noexcept {
  return q==object_query::rs_local_prepare||q==object_query::rs_local_prepare_first;
}
// Conditional commands keep the existing sixteen-word fact: names1..4,
// numeric count5/values6..7, string byte spans9..12, query13/environment14.
// Accumulation BEGIN alone has five numeric values6..10 and no strings.
// For string commands word8 packs quoted/named forms; semantic words8/15 hold
// the exact original literal owners. No string lookup occurs during dispatch.
struct conditional_chart_policy { uint8_t names{},numbers{},strings{};bool plan{}; };
struct conditional_chart_syntax {
  object_query query{};uint8_t names{},numbers{},strings{};
  ckit::grammar::token_range name_ranges[2]{},expressions[5]{},literals[2]{};
  ckit::span problem{};
};
bool conditional_chart_query(object_query) noexcept;
conditional_chart_policy conditional_chart_command_policy(object_query) noexcept;
const char* conditional_chart_command_signature(object_query) noexcept;
const char* conditional_chart_command_name(object_query) noexcept;
ckit::grammar::status recognize_conditional_chart_command(ckit::context&,size_t,size_t,
    conditional_chart_syntax&) noexcept;
ckit::grammar::semantic_description const& conditional_chart_semantics(object_query) noexcept;
// Durable local-domain commands own at most two names and seven numbers in
// the same sixteen-word fact: names1..4, count5, values6..12, query13/env14.
// Legacy file forms store one exact literal byte span9/10. Syntax word8 is its
// quoted/named tag; semantic word8 is the captured original literal owner.
// BEGIN owns word8 as its third number. Experiment packs two quoted spans in
// words3/4; fork/refine pack one in word3. Packed spans are offset32/length32,
// with exact current command owner15. INDUCED packs its quoted member list in
// word3 with the same exact owner15; all other legacy forms keep word15zero.
// FROM_FOLD packs its two names in words1/2 and PLAN in word3, leaving word4
// zero. This preserves seven numeric expressions and the same owner/environment.
inline ckit::span local_domain_name_span(object_query q,const ckit::fact_value& value,size_t index) noexcept {
  if(q==object_query::rs_local_domain_large_experiment_from_fold||local_scaffold_query(q)){
    const auto packed=value.words[1+index];
    const auto begin=uint64_t(uint32_t(packed)),length=uint64_t(uint32_t(packed>>32));
    return {size_t(begin),size_t(begin+length)};
  }
  return {size_t(value.words[1+2*index]),size_t(value.words[2+2*index])};
}
inline constexpr size_t local_domain_numeric_word=6,local_domain_count_word=5;
inline constexpr size_t local_domain_path_word=9,local_domain_path_owner_word=8;
struct local_domain_policy {uint8_t names{},numbers{},strings{};};
struct local_domain_syntax {
  object_query query{};uint8_t names{},numbers{},strings{};
  ckit::grammar::token_range name_ranges[2]{},expressions[7]{},literal{},experiment_plan{};
  ckit::span problem{};
};
bool local_domain_query(object_query) noexcept;
local_domain_policy local_domain_command_policy(object_query) noexcept;
const char* local_domain_command_name(object_query) noexcept;
const char* local_domain_command_signature(object_query) noexcept;
ckit::grammar::status recognize_local_domain_command(ckit::context&,size_t,size_t,local_domain_syntax&) noexcept;
// Action0..7 follows BEGIN, ADVANCE, STATUS, FINISH, DROP, CHECKPOINT, RESTORE, QUERY.
const ckit::grammar::semantic_description& local_domain_semantics() noexcept;
const ckit::grammar::semantic_description& local_refinement_semantics() noexcept;
const ckit::grammar::semantic_description& local_continued_semantics() noexcept;
const ckit::grammar::semantic_description& local_session_semantics() noexcept;
const ckit::grammar::semantic_description& local_carve_semantics() noexcept;
const ckit::grammar::semantic_description& local_induced_semantics() noexcept;
const ckit::grammar::semantic_description& local_induced_optimize_semantics() noexcept;
const ckit::grammar::semantic_description& local_enrichment_semantics() noexcept;
const ckit::grammar::semantic_description& local_experiment_semantics() noexcept;
const char* local_domain_number_error(object_query,size_t source_order,uint64_t) noexcept;
const char* local_domain_numbers_error(object_query,const uint64_t*,size_t) noexcept;
bool rs_locus_round_query(object_query) noexcept;
bool rs_locus_search_query(object_query) noexcept;
bool rs_part_bank_begin_query(object_query) noexcept;
bool rs_part_bank_triple_query(object_query) noexcept;
bool rs_part_query(object_query) noexcept;
bool rs_part_bank_query(object_query) noexcept;
struct part_anchor_syntax {
  ckit::grammar::token_range name{},leaves{};
  ckit::span problem{};
};
ckit::grammar::status recognize_part_anchor(ckit::context&,ckit::grammar::token_range,
    ckit::grammarlet_handle expected_parent,part_anchor_syntax&) noexcept;
const char* part_anchor_signature() noexcept;
inline constexpr size_t object_query_word=13;
// Four-name part layout: names1..8, numbers9..11/count12,
// query13/environment14/tag15. Existing sixteen-word fact stays unchanged.
inline constexpr size_t part_numeric_word=9,part_numeric_count_word=12;
// Five-name three-donor layout: names1..10, number11/count12; the query,
// environment and tag remain13..15 in the same sixteen-word fact.
inline constexpr size_t part3_numeric_word=11;
// The bank triple reuses two names1..4, count5 and selector ranges6/7.
// Its named-anchor fact retains B spans2/3 and shared owner4, adding C spans5/6;
// ready tag15 is2 only for this query. Legacy named-anchor tag1 stays unchanged.
// Existing LOAD kind, separate layout: dest1/2, optional source3/4, strings in
// three (begin,end,owner) triples5..13, environment14 and selector15. Syntax
// triples initially carry quoted/named tags, replaced by captured owner IDs.
enum class text_import_mode : uint64_t { fasta_newick=16, vcf=17, usher=18 };
struct text_import_syntax {
  text_import_mode mode{};
  ckit::grammar::token_range names[2]{},strings[3]{};
  ckit::span problem{};
};
ckit::grammar::status recognize_text_import_command(ckit::context&,size_t,size_t,text_import_syntax&) noexcept;
const char* text_import_signature(text_import_mode) noexcept;
const ckit::grammar::semantic_description& text_import_semantics() noexcept;
// Paths1..2 pack begin/end offsets; tags3..4 become their resolved owners.
// Numeric expressions/values5..12 use count15, query13 and environment14.
inline constexpr size_t plateau_number_word=5,plateau_count_word=15;
struct plateau_command_syntax {
  ckit::grammar::token_range paths[2]{},numbers[8]{};
  size_t number_count{};
  ckit::span problem{};
};
ckit::grammar::status recognize_plateau_command(ckit::context&,size_t,size_t,plateau_command_syntax&) noexcept;
const char* plateau_command_signature() noexcept;
const ckit::grammar::semantic_description& plateau_command_semantics() noexcept;
enum class object_action : uint16_t {
  one_name, name_list, input_quoted, input_named, output_quoted, output_named,
  prefixed_name_list, fixed_two_names, zero_names, import_fasta, import_vcf,
  two_names_output_quoted, two_names_output_named, import_usher, plateau_optimize
};
struct object_command_syntax {
  uint64_t kind{}, candidates{}, name_count{};
  ckit::grammar::token_range names[4]{}, path{}, operation_work{};
  object_path path_form{};
  uint8_t path_word{3},path_owner_word{7};
  save_format format{};
  object_query query{};
  ckit::span problem{};
};
struct named_graph_command_syntax {
  uint64_t kind{}, candidates{}, name_count{};
  ckit::grammar::token_range names[5]{};
  ckit::span problem{};
};
enum class argument_component : uint32_t { opening = 1, closing, separator, other };
enum class argument_action : uint8_t { keep, enter, leave, separate, reject };
struct original_arguments {
  ckit::grammarlet_handle wrapper{};
  ckit::grammar::token_range ranges[10]{};
  size_t separators[9]{}, count{};
  ckit::span problem{};
};
struct prepared_subdags_command_syntax {
  uint64_t candidates{}, name_count{}, edge_count{};
  original_arguments outer{};
  ckit::grammar::token_range names[5]{}, source_edges[3]{};
  ckit::span problem{};
};
ckit::grammar::status recognize_prepared_subdags_command(ckit::context&, size_t begin, size_t end,
                                                       prepared_subdags_command_syntax&) noexcept;
const char* prepared_subdags_command_signature() noexcept;
const ckit::grammar::semantic_description& prepared_subdags_command_semantics() noexcept;
enum class optimize_sampling_mode : uint64_t {
  minimum, minimum_uniform, all_local, all_uniform, edge_weight, edge_weight_uniform,
  rf_minsum, rf_minsum_uniform, rf_maxsum, rf_maxsum_uniform,
  minimum_ua_free, minimum_ua_free_uniform
};
enum class optimize_move_policy : uint64_t { weighted_best, all_profitable, exhaustive_weighted, reference_weighted_best };
// Orthogonal source/move choices share one existing fact word. All other bits
// remain part of the exact sampling-ID match and cannot become extra policies.
// exhaustive_weighted and reference_weighted_best instead use word5 of the
// same-owner execution fact; both require authored execution/scoring and add
// no main-fact bit.
inline constexpr uint64_t optimize_move_policy_bit = uint64_t{1} << 32;
inline constexpr uint64_t optimize_sampling_match_mask = ~optimize_move_policy_bit;
constexpr optimize_sampling_mode optimize_sampling_value(uint64_t value) noexcept {
  return optimize_sampling_mode(value & optimize_sampling_match_mask);
}
constexpr optimize_move_policy optimize_move_value(uint64_t value) noexcept {
  return value & optimize_move_policy_bit ? optimize_move_policy::all_profitable
                                        : optimize_move_policy::weighted_best;
}
struct optimize_command_syntax {
  uint64_t candidates{};
  original_arguments outer{};
  ckit::grammar::token_range name{}, expressions[3]{}, sampling_range{}, rounds_range{};
  ckit::span problem{};
};
struct optimize_sampling_syntax {
  original_arguments inner{};
  optimize_sampling_mode mode{};
  ckit::grammar::token_range expressions[2]{};
  ckit::span problem{};
};
struct optimize_rounds_syntax {
  original_arguments inner{};
  optimize_move_policy move_policy{};
  ckit::grammar::token_range expressions[5]{};
  ckit::grammar::token_range execution_range{};
  ckit::grammar::token_range ranked_k_range{}; // Ordinary saved begin only, after execution.
  ckit::span problem{};
};
struct optimize_execution_syntax {
  // Execution fact words7/8/9 hold routing presence/switch/refresh; the
  // native optimizer stores only the corresponding existing effective fields.
  original_arguments inner{};
  ckit::grammar::token_range expressions[4]{};
  ckit::grammar::token_range scoring_range{};
  ckit::grammar::token_range routing_range{};
  ckit::span problem{};
};
struct optimize_scoring_syntax {
  original_arguments inner{};
  ckit::grammar::token_range expressions[3]{};
  ckit::span problem{};
};
struct optimize_routing_syntax {
  original_arguments inner{};
  ckit::grammar::token_range expressions[2]{};
  ckit::span problem{};
};
struct optimize_number_rule {
  uint8_t word{ckit::grammar::no_input};
  uint64_t minimum{}, maximum{};
  const char* message{};
};
ckit::grammar::status recognize_optimize_command(ckit::context&, size_t begin, size_t end,
                                                optimize_command_syntax&) noexcept;
ckit::grammar::status recognize_optimize_sampling(ckit::context&, ckit::grammar::token_range,
    ckit::grammarlet_handle expected_parent, optimize_sampling_syntax&) noexcept;
ckit::grammar::status recognize_optimize_rounds(ckit::context&, ckit::grammar::token_range,
    ckit::grammarlet_handle expected_parent, optimize_rounds_syntax&, bool saved_ordinary=false) noexcept;
ckit::grammar::status recognize_optimize_execution(ckit::context&, ckit::grammar::token_range,
    ckit::grammarlet_handle expected_parent, optimize_execution_syntax&) noexcept;
ckit::grammar::status recognize_optimize_scoring(ckit::context&, ckit::grammar::token_range,
    ckit::grammarlet_handle expected_parent, optimize_scoring_syntax&) noexcept;
ckit::grammar::status recognize_optimize_routing(ckit::context&, ckit::grammar::token_range,
    ckit::grammarlet_handle expected_parent, optimize_routing_syntax&) noexcept;
const char* optimize_command_signature() noexcept;
const char* optimize_sampling_signature() noexcept;
const char* optimize_rounds_signature() noexcept;
const char* optimize_execution_signature() noexcept;
const char* optimize_scoring_signature() noexcept;
const char* optimize_routing_signature() noexcept;
const ckit::grammar::semantic_description& optimize_command_semantics() noexcept;
optimize_number_rule optimize_numeric_rule(size_t source_order,
    optimize_move_policy = optimize_move_policy::weighted_best) noexcept;
optimize_number_rule optimize_execution_numeric_rule(size_t source_order) noexcept;
optimize_number_rule optimize_scoring_numeric_rule(size_t source_order) noexcept;
optimize_number_rule optimize_routing_numeric_rule(size_t source_order) noexcept;
// Dedicated reference-random outer strategy. Its nine original expressions
// occupy words6/7/8/9/10/11/12/3/4; word13 is an EXACT source mode, with no move bit.
struct optimize_random_command_syntax {
  uint64_t kind{}, candidates{};
  original_arguments outer{};
  ckit::grammar::token_range name{}, expressions[3]{}, sampling_range{}, random_range{};
  ckit::span problem{};
};
struct optimize_random_syntax {
  original_arguments inner{};
  ckit::grammar::token_range expressions[4]{};
  ckit::span problem{};
};
ckit::grammar::status recognize_optimize_random_command(ckit::context&, size_t begin, size_t end,
    optimize_random_command_syntax&) noexcept;
ckit::grammar::status recognize_optimize_random(ckit::context&, ckit::grammar::token_range,
    ckit::grammarlet_handle expected_parent, optimize_random_syntax&) noexcept;
const char* optimize_random_command_signature(uint64_t kind = merger_optimize_random_kind) noexcept;
const char* optimize_random_signature(uint64_t kind = merger_optimize_random_kind) noexcept;
const ckit::grammar::semantic_description& optimize_random_command_semantics() noexcept;
const ckit::grammar::semantic_description& optimize_random_begin_command_semantics() noexcept;
optimize_number_rule optimize_random_numeric_rule(size_t source_order) noexcept;
optimize_number_rule optimize_random_begin_numeric_rule(size_t source_order) noexcept;
// Saved optimizer commands have independent whole outer productions and
// meaning. Begin reuses sampling/rounds original-range composition; its MIN
// word8 and MAX word5 are never COUNT/K or numeric-count metadata. Optional
// trailing COUNT on either begin uses ready word15 only after the one-NAME
// syntax check and the preceding policy's numeric expressions have folded.
struct optimize_session_command_syntax {
  uint64_t kind{}, candidates{};
  original_arguments outer{};
  ckit::grammar::token_range name{}, expressions[3]{}, sampling_range{}, rounds_range{}, drift_range{}, count_range{};
  ckit::span problem{};
};
ckit::grammar::status recognize_optimize_session_command(ckit::context&, size_t begin, size_t end,
                                                         optimize_session_command_syntax&) noexcept;
const char* optimize_session_command_signature(uint64_t kind) noexcept;
const char* optimize_session_rounds_signature() noexcept;
const ckit::grammar::semantic_description& optimize_session_command_semantics() noexcept;
optimize_number_rule optimize_session_numeric_rule(size_t source_order) noexcept;
optimize_number_rule optimize_session_count_numeric_rule() noexcept;
optimize_number_rule optimize_session_k_numeric_rule() noexcept;
enum class optimize_drift_selection : uint64_t { uniform, weighted };
enum class optimize_drift_emission : uint64_t { final, checkpoints };
enum class optimize_drift_mode : uint64_t { walk_fanout, walk_only };
struct optimize_drift_syntax {
  original_arguments inner{};
  optimize_drift_selection selection{};
  optimize_drift_emission emission{};
  optimize_drift_mode mode{};
  ckit::grammar::token_range expressions[6]{};
  ckit::grammar::token_range fanout_range{};
  ckit::span problem{};
};
// Auxiliary semantic fact: kind0, selection1, emission2; STEPS/THRESHOLD/
// BUDGET/TEMP_MILLI/COOL_PPM/ATTEMPTS in3..8, mode9; optional fanout K/B/WORK/
// OUTPUT in10..13, optional scan P/SOURCES in14/15. Main fact stays unchanged.
ckit::grammar::status recognize_optimize_drift(ckit::context&, ckit::grammar::token_range,
    ckit::grammarlet_handle expected_parent, optimize_drift_syntax&) noexcept;
const char* optimize_drift_signature() noexcept;
const ckit::grammar::semantic_description& optimize_drift_command_semantics() noexcept;
optimize_number_rule optimize_drift_numeric_rule(size_t source_order,
    optimize_drift_emission = optimize_drift_emission::final) noexcept;
struct optimize_drift_fanout_syntax {
  original_arguments inner{};
  ckit::grammar::token_range expressions[4]{};
  ckit::grammar::token_range scan_range{};
  ckit::span problem{};
};
ckit::grammar::status recognize_optimize_drift_fanout(ckit::context&,ckit::grammar::token_range,
    ckit::grammarlet_handle expected_parent,optimize_drift_fanout_syntax&) noexcept;
const char* optimize_drift_fanout_signature() noexcept;
optimize_number_rule optimize_drift_fanout_numeric_rule(size_t source_order) noexcept;
enum class optimize_scan_sources : uint64_t { all_nodes, identical_sibling_leaves };
struct optimize_drift_scan_syntax {
  original_arguments inner{};
  ckit::grammar::token_range packet_pairs{};
  optimize_scan_sources sources{};
  ckit::span problem{};
};
ckit::grammar::status recognize_optimize_drift_scan(ckit::context&,ckit::grammar::token_range,
    ckit::grammarlet_handle expected_parent,optimize_drift_scan_syntax&) noexcept;
const char* optimize_drift_scan_signature() noexcept;

// Outer roles are a completed coarse stage, not proof of budget/search/anneal
// literal or numeric syntax. The caller checks six NO-FOLD ranges first.
struct budgeted_command_syntax {
  uint64_t kind{}, candidates{};
  original_arguments outer{};
  ckit::grammar::token_range name{}, expressions[6]{}, budget_range{};
  ckit::span problem{};
};
struct budget_literal_syntax {
  original_arguments inner{};
  ckit::grammar::token_range expressions[3]{};
  ckit::span problem{};
};
struct fanout_literal_syntax {
  original_arguments inner{};
  ckit::grammar::token_range expressions[4]{};
  ckit::span problem{};
};
struct anneal_literal_syntax {
  original_arguments inner{};
  ckit::grammar::token_range expressions[5]{};
  ckit::span problem{};
};
enum class budgeted_guard : uint8_t { none, count, radius, cap, steps, moves, cooling, checkpoint_steps };
struct budgeted_number_rule {
  uint8_t word{ckit::grammar::no_input};
  budgeted_guard guard{};
};
ckit::grammar::status recognize_budgeted_command(ckit::context&, size_t begin,
    size_t end, budgeted_command_syntax&) noexcept;
ckit::grammar::status recognize_budget_literal(ckit::context&,
    ckit::grammar::token_range, ckit::grammarlet_handle expected_parent,
    budget_literal_syntax&) noexcept;
ckit::grammar::status recognize_search_literal(ckit::context&,
    ckit::grammar::token_range, ckit::grammarlet_handle expected_parent,
    fanout_literal_syntax&) noexcept;
ckit::grammar::status recognize_anneal_literal(ckit::context&,
    ckit::grammar::token_range, ckit::grammarlet_handle expected_parent,
    anneal_literal_syntax&) noexcept;
char const* budgeted_command_signature() noexcept;
char const* budgeted_command_signature(uint64_t kind) noexcept;
char const* budget_literal_signature() noexcept;
char const* search_literal_signature() noexcept;
char const* anneal_literal_signature() noexcept;
ckit::grammar::semantic_description const& budgeted_command_semantics() noexcept;
ckit::grammar::semantic_description const& budgeted_command_semantics(uint64_t kind) noexcept;
// Source-order outer6 then inner3, with independent authored policy tables.
budgeted_number_rule budgeted_numeric_rule(size_t number) noexcept;
// Kinds51/52 use the fourth search role, MOVES at word13.
// Kind53 has eleven fixed roles: word5 is TEMP_MILLI, NOT count metadata;
// word13 is COOL_PPM. Constant environment14 and namecount15 stay unchanged.
budgeted_number_rule budgeted_numeric_rule(uint64_t kind, size_t number) noexcept;
struct expression_command_syntax {
  uint64_t kind{}, candidates{}, name_count{}, number_count{};
  object_query query{};
  uint8_t number_word{6},count_word{5};
  ckit::grammar::token_range names[3]{}, expressions[4]{};
  original_arguments arguments{};
  ckit::span problem{};
};
// Only the four local SPR commands may extend the shared four captures.
// A quoted fixed-sweep anchor also occupies one expression capture.
struct rs_locus_expression_tail { ckit::grammar::token_range fifth{}; };
// These local full/continuation signatures do not enlarge the generic
// four-expression command record or any shared syntax capture bound.
struct rs_sampled_search_syntax {
  uint64_t candidates{};
  ckit::grammar::token_range names[2]{},expressions[5]{};
  original_arguments arguments{};
  ckit::span problem{};
  bool continued{};
};
// Fanout owns a separate five-expression transport; the generic four-span
// record and sampled-search full/continuation roles remain unchanged.
struct rs_chart_fanout_syntax {
  uint64_t candidates{};
  ckit::grammar::token_range names[2]{},expressions[5]{};
  original_arguments arguments{};
  ckit::span problem{};
};
// Whole-locus trajectories own six numeric roles, without changing the
// generic four-expression command record or the shared eight-capture bound.
struct rs_locus_trajectory_whole_syntax {
  uint64_t candidates{};
  ckit::grammar::token_range names[2]{},expressions[6]{};
  ckit::span problem{};
};
// Reuse the bounded two-name/five-expression transport for parallel begin.
using rs_chart_parallel_begin_syntax=rs_chart_fanout_syntax;
// One bank name and five checked expressions, without enlarging generic4.
struct rs_part_bank_accumulate_syntax {
  uint64_t candidates{};
  ckit::grammar::token_range name{},expressions[5]{};
  original_arguments arguments{};
  ckit::span problem{};
  bool preserving{};
};
enum class expression_action : uint16_t { plain_names, prefixed_names, sample_batch, one_name, three_names, four_names, five_names, bank_two_names, bank_one_name, sampled_round_names, locus_parallel_names, enrichment_keep_names, chart_portfolio_names, chart_enrich_names, chart_join_names };
struct expression_policy {uint8_t names{},number_word{},count_word{};bool prefix{};};
expression_policy expression_command_policy(expression_action) noexcept;
const char* rs_chart_parallel_number_error(object_query,size_t source_order,uint64_t) noexcept;
enum class command_role : uint8_t { name, number };
enum class remaining_action : uint16_t { spr, begin, clades, merge_clade, merge_clades, merge_clades_into };
struct remaining_policy {
  uint8_t names{}, numbers{}, number_word{}, numbers_from_names{};
  bool prefix{};
};
enum class remaining_guard : uint8_t { none, range, at_least_prior, start_names };
struct remaining_constraint {
  remaining_guard kind{};
  uint64_t minimum{}, maximum{};
  uint8_t prior{};
  char const* message{};
};
struct remaining_command_syntax {
  uint64_t kind{}, candidates{}, name_count{}, number_count{};
  uint8_t number_word{}, count_word{ckit::grammar::no_input};
  original_arguments arguments{};
  command_role roles[9]{};
  ckit::grammar::token_range names[5]{}, expressions[7]{};
  size_t name_arguments[5]{}, expression_arguments[7]{}, first_bad_name{9};
  ckit::span problem{};
};
// Whole ARITY and original role staging only: first_bad_name is an argument
// ordinal, not a reason to skip earlier numeric no-fold checks in the caller.
ckit::grammar::status recognize_remaining_command(ckit::context&, size_t begin,
    size_t end, remaining_command_syntax&) noexcept;
char const* remaining_command_signature(uint64_t kind) noexcept;
ckit::grammar::semantic_description const& remaining_command_semantics() noexcept;
remaining_policy remaining_command_policy(uint16_t action) noexcept;
remaining_constraint remaining_numeric_constraint(uint16_t action, size_t number) noexcept;
ckit::grammar::syntax_description const& argument_boundary_syntax() noexcept;
ckit::grammar::status recognize_argument_component(ckit::grammar::token_stream const&,
    size_t first, uint32_t& component) noexcept;
argument_action argument_boundary_semantics(uint32_t component, bool nested) noexcept;
// Whole original command range, excluding its final separator. The composer
// ignores the first token's spelling; wrapper is a real closed raw graph node.
ckit::grammar::status compose_original_arguments(ckit::context&, size_t begin,
    size_t end, original_arguments&) noexcept;
// Nested concrete literals require this EXACT original parent, not any ancestor.
ckit::grammar::status compose_original_arguments(ckit::context&, size_t begin,
    size_t end, ckit::grammarlet_handle expected_parent, original_arguments&) noexcept;
// Only the dedicated ten-role experiment opts into the extra physical slot;
// every existing consumer keeps the nine-argument admission rule.
ckit::grammar::status compose_original_arguments(ckit::context&, size_t begin,
    size_t end, ckit::grammarlet_handle expected_parent, original_arguments&,size_t maximum) noexcept;
// Coarse whole roles/ranges ONLY. The frontend must validate every captured
// numeric range with the existing no-fold grammar before publishing syntax.
ckit::grammar::status recognize_expression_command(ckit::context&, size_t begin,
    size_t end, expression_command_syntax&) noexcept;
ckit::grammar::status recognize_expression_command(ckit::context&,size_t begin,size_t end,
    expression_command_syntax&,ckit::grammar::token_range* names,size_t capacity) noexcept;
ckit::grammar::status recognize_expression_command(ckit::context&,size_t begin,size_t end,
    expression_command_syntax&,ckit::grammar::token_range* names,size_t capacity,
    rs_locus_expression_tail*) noexcept;
ckit::grammar::status recognize_rs_sampled_search_command(ckit::context&,size_t begin,size_t end,
    rs_sampled_search_syntax&) noexcept;
ckit::grammar::status recognize_rs_chart_fanout_command(ckit::context&,size_t begin,size_t end,
    rs_chart_fanout_syntax&) noexcept;
ckit::grammar::status recognize_rs_locus_trajectory_whole_command(ckit::context&,size_t begin,size_t end,
    rs_locus_trajectory_whole_syntax&) noexcept;
char const* expression_command_signature(uint64_t kind,object_query query=object_query::inventory) noexcept;
ckit::grammar::semantic_description const& expression_command_semantics() noexcept;
ckit::grammar::semantic_description const& rs_context_semantics() noexcept;
ckit::grammar::semantic_description const& rs_locus_spr_semantics() noexcept;
ckit::grammar::semantic_description const& rs_locus_search_semantics() noexcept;
ckit::grammar::semantic_description const& rs_locus_trajectory_semantics() noexcept;
ckit::grammar::semantic_description const& rs_locus_trajectory_whole_semantics() noexcept;
const char* rs_locus_trajectory_number_error(size_t source_order,uint64_t) noexcept;
const char* rs_locus_trajectory_whole_number_error(size_t source_order,uint64_t) noexcept;
const char* rs_locus_search_number_error(size_t source_order,uint64_t) noexcept;
const char* rs_locus_spr_number_error(size_t source_order,uint64_t) noexcept;
ckit::grammar::semantic_description const& rs_spr_session_semantics() noexcept;
ckit::grammar::semantic_description const& rs_local_spr_session_semantics() noexcept;
ckit::grammar::semantic_description const& rs_local_spr_file_semantics() noexcept;
ckit::grammar::semantic_description const& rs_chart_parallel_semantics() noexcept;
ckit::grammar::semantic_description const& rs_chart_builder_semantics() noexcept;
ckit::grammar::semantic_description const& rs_chart_builder_file_semantics() noexcept;
const char* rs_chart_builder_numbers_error(object_query,const uint64_t*,size_t) noexcept;
ckit::grammar::status recognize_rs_chart_parallel_begin(ckit::context&,size_t,size_t,rs_chart_parallel_begin_syntax&) noexcept;
ckit::grammar::semantic_description const& rs_spr_file_semantics() noexcept;
ckit::grammar::semantic_description const& rs_part_bank_semantics() noexcept;
ckit::grammar::semantic_description const& rs_part_bank_triple_semantics() noexcept;
ckit::grammar::semantic_description const& rs_sampled_round_semantics() noexcept;
ckit::grammar::semantic_description const& rs_sampled_search_semantics() noexcept;
ckit::grammar::semantic_description const& rs_sampled_search_continue_semantics() noexcept;
ckit::grammar::semantic_description const& rs_search_file_semantics() noexcept;
ckit::grammar::semantic_description const& rs_scaffold_semantics() noexcept;
ckit::grammar::semantic_description const& rs_scaffold_optimize_semantics() noexcept;
ckit::grammar::semantic_description const& rs_scaffold_optimize_bnb_semantics() noexcept;
ckit::grammar::semantic_description const& rs_chart_semantics() noexcept;
ckit::grammar::semantic_description const& rs_chart_prefix_semantics() noexcept;
ckit::grammar::semantic_description const& rs_chart_fanout_semantics() noexcept;
ckit::grammar::semantic_description const& rs_chart_optimize_semantics() noexcept;
ckit::grammar::semantic_description const& rs_part_bank_chart_add_semantics() noexcept;
ckit::grammar::status recognize_rs_part_bank_accumulate_command(ckit::context&,size_t begin,size_t end,
    rs_part_bank_accumulate_syntax&) noexcept;
ckit::grammar::semantic_description const& rs_part_bank_accumulate_semantics() noexcept;
ckit::grammar::semantic_description const& rs_part_bank_preserving_semantics() noexcept;
ckit::grammar::semantic_description const& rs_part_bank_stream_begin_semantics() noexcept;
ckit::grammar::semantic_description const& rs_part_bank_stream_next_semantics() noexcept;
ckit::grammar::semantic_description const& rs_part_bank_stream_status_semantics() noexcept;

// Declarations, whole-command signatures and numeric binary precedence are
// grammar-authored. Numeric primaries/arithmetic remain bounded native leaves;
// whole syntax is separate from semantic prerequisite/policy descriptions.
bool recognize_constant(ckit::context&, ckit::delta&, size_t begin, size_t end,
                        constant_syntax&) noexcept;
// Selected object keywords never fall through to a different acceptance path.
// A malformed role may carry a precise diagnostic span, never an accepted fact.
ckit::grammar::status recognize_object_command(ckit::context&, size_t begin,
    size_t end, object_command_syntax&) noexcept;
char const* object_command_signature(uint64_t kind,object_query query=object_query::inventory) noexcept;
ckit::grammar::semantic_description const& object_command_semantics() noexcept;
ckit::grammar::semantic_description const& rs_command_semantics() noexcept;
ckit::grammar::semantic_description const& rs_score_work_semantics() noexcept;
ckit::grammar::semantic_description const& rs_part_bank_file_semantics() noexcept;
ckit::grammar::semantic_description const& rs_part_bank_checkpoint_work_semantics() noexcept;
ckit::grammar::status recognize_control_command(ckit::context&, size_t begin,
    size_t end, object_command_syntax&) noexcept;
char const* control_command_signature(uint64_t kind) noexcept;
ckit::grammar::semantic_description const& control_command_semantics() noexcept;
ckit::grammar::status recognize_named_graph_command(ckit::context&, size_t begin,
    size_t end, named_graph_command_syntax&) noexcept;
char const* named_graph_command_signature(uint64_t kind) noexcept;
ckit::grammar::semantic_description const& name_list_command_semantics() noexcept;
// no_match leaves an unrelated command to another described operation group. A
// recognized keyword with a malformed whole production returns native_error;
// the coarse command graph, not this completed-production helper, owns input
// continuation. Captured ranges retain raw token indices, including newlines.
ckit::grammar::status recognize_resident_command(ckit::context&, size_t begin,
    size_t end, resident_command_syntax&) noexcept;
char const* resident_command_signature(uint64_t kind,uint64_t variant=0) noexcept;
ckit::grammar::semantic_description const& constant_semantics() noexcept;
// Consumer-authored groups share real prerequisites. Only no_match advances;
// pending/native/configuration failures never fall through to another group.
ckit::grammar::status apply_resident_command_semantics(
    ckit::grammar::semantic_bindings const&, ckit::context&, ckit::delta&) noexcept;
ckit::grammar::binary_syntax_description const& numeric_syntax() noexcept;
ckit::grammar::binary_semantic_description const& numeric_semantics() noexcept;
ckit::grammar::operand_syntax_description const& numeric_operands() noexcept;
ckit::grammar::operand_semantic_description const& numeric_operand_semantics() noexcept;
extern ckit::grammar::syntax_description const numeric_closing_syntax;

} // namespace ogi_phylo::larch3::grammar_detail
