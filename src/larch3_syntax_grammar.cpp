#include "larch3_grammar.hpp"
#include <ckit/structural_group_index.hpp>
#include <ogi/owned_object_array.hpp>
#include <stdlib.h>

namespace ogi_phylo::larch3::grammar_detail {
namespace {
using namespace ckit::grammar;
constexpr atom keyword{atom_kind::literal, {"const", 5}};
constexpr atom name{atom_kind::token_kind, {}, ckit::token_kind::identifier, 0, 0};
constexpr atom equals{atom_kind::literal, {"=", 1}};
constexpr atom quoted{atom_kind::token_kind, {}, ckit::token_kind::quoted, 0, 1};
constexpr atom alias_name{atom_kind::token_kind, {}, ckit::token_kind::identifier, 0, 1};
// This lexical lookahead excludes a quoted initializer from the native numeric
// leaf. It does not inspect bindings, evaluate an expression or consume a range.
constexpr atom numeric_start{atom_kind::native_terminal, {}, {}, 0, no_capture, true};
constexpr atom numeric_body{atom_kind::remainder, {}, {}, 0, 1};
constexpr atom quoted_production[]{keyword, name, equals, quoted};
constexpr atom alias_production[]{keyword, name, equals, alias_name};
constexpr atom numeric_production[]{keyword, name, equals, numeric_start, numeric_body};
constexpr production alternatives[]{
  {uint32_t(initializer::quoted_path), 0, quoted_production, 4},
  {uint32_t(initializer::alias), 0, alias_production, 4},
  {uint32_t(initializer::numeric), 0, numeric_production, 5}
};
constexpr syntax_description declaration{alternatives, 3, true};

// Complete signatures, spellings and capture order live here. One-atom prefix
// alternatives share keywords and distinguish malformed targeted input from an unrelated
// command; they cannot accept a partial command as complete.
constexpr atom fragment_keyword{atom_kind::literal, {"merge_fragment", 14}};
constexpr atom fragments_keyword{atom_kind::literal, {"merge_fragments", 15}};
constexpr atom final_keyword{atom_kind::literal, {"merge_fragments_final", 21}};
constexpr atom subdag_keyword{atom_kind::literal, {"merge_subdag", 12}};
constexpr atom subdags_final_keyword{atom_kind::literal, {"merge_subdags_final", 19}};
constexpr atom merger_begin_keyword{atom_kind::literal, {"merger_begin", 12}};
constexpr atom merger_stage_keyword{atom_kind::literal, {"merger_stage", 12}};
constexpr atom merger_publish_keyword{atom_kind::literal, {"merger_publish", 14}};
constexpr atom merger_retire_keyword{atom_kind::literal, {"merger_retire", 13}};
constexpr atom merger_prepared_keyword{atom_kind::literal, {"merger_publish_prepared", 23}};
constexpr atom merger_add_keyword{atom_kind::literal, {"merger_add", 10}};
constexpr atom merger_stage_fragment_keyword{atom_kind::literal, {"merger_stage_fragment", 21}};
constexpr atom sample_min_many_keyword{atom_kind::literal, {"sample_min_many", 15}};
constexpr atom sample_max_many_keyword{atom_kind::literal, {"sample_max_many", 15}};
constexpr atom sample_rf_min_keyword{atom_kind::literal,{"sample_rf_min_many",18}};
constexpr atom sample_rf_max_keyword{atom_kind::literal,{"sample_rf_max_many",18}};
constexpr atom sample_diverse_keyword{atom_kind::literal,{"sample_diverse_many",19}};
constexpr atom diverse_pool{atom_kind::token_kind,{},ckit::token_kind::integer,0,4};
constexpr atom diverse_count{atom_kind::token_kind,{},ckit::token_kind::integer,0,5};
constexpr atom diverse_keep{atom_kind::token_kind,{},ckit::token_kind::integer,0,6};
constexpr atom rf_reference_name{atom_kind::token_kind,{},ckit::token_kind::identifier,0,2};
constexpr atom rf_seed{atom_kind::token_kind,{},ckit::token_kind::integer,0,3};
constexpr atom rf_start{atom_kind::token_kind,{},ckit::token_kind::integer,0,4};
constexpr atom rf_count{atom_kind::token_kind,{},ckit::token_kind::integer,0,5};
constexpr atom spr_min_many_keyword{atom_kind::literal, {"spr_min_many", 12}};
constexpr atom spr_min_best_many_keyword{atom_kind::literal, {"spr_min_best_many", 17}};
constexpr atom spr_min_descent_many_keyword{atom_kind::literal, {"spr_min_descent_many", 20}};
constexpr atom spr_min_feedback_keyword{atom_kind::literal, {"spr_min_feedback", 16}};
constexpr atom spr_min_collect_keyword{atom_kind::literal, {"spr_min_collect", 15}};
constexpr atom merger_collect_keyword{atom_kind::literal, {"merger_collect", 14}};
constexpr atom merger_collect_neutral_keyword{atom_kind::literal, {"merger_collect_neutral", 22}};
constexpr atom merger_walk_neutral_keyword{atom_kind::literal, {"merger_walk_neutral", 19}};
constexpr atom merger_collect_all_keyword{atom_kind::literal, {"merger_collect_all", 18}};
constexpr atom merger_collect_all_rounds_keyword{atom_kind::literal, {"merger_collect_all_rounds", 25}};
constexpr atom opening{atom_kind::literal, {"(", 1}};
constexpr atom comma{atom_kind::literal, {",", 1}};
constexpr atom closing{atom_kind::literal, {")", 1}};
constexpr atom base_name{atom_kind::token_kind, {}, ckit::token_kind::identifier, 0, 1};
constexpr atom fragment_name{atom_kind::token_kind, {}, ckit::token_kind::identifier, 0, 2};
constexpr atom second_fragment_name{atom_kind::token_kind, {}, ckit::token_kind::identifier, 0, 3};
constexpr atom third_fragment_name{atom_kind::token_kind, {}, ckit::token_kind::identifier, 0, 4};
constexpr atom load_keyword{atom_kind::literal, {"load", 4}};
constexpr atom stats_keyword{atom_kind::literal, {"stats", 5}};
constexpr atom rs_score_keyword{atom_kind::literal, {"rs_score", 8}};
constexpr atom rs_fold_keyword{atom_kind::literal, {"rs_fold", 7}};
constexpr atom rs_fold_input_keyword{atom_kind::literal, {"rs_fold_input", 13}};
constexpr atom chart_free_keyword{atom_kind::literal, {"chart_free", 10}};
constexpr atom rs_spr_sweep_keyword{atom_kind::literal, {"rs_spr_sweep", 12}};
constexpr atom rs_spr_descent_keyword{atom_kind::literal, {"rs_spr_descent", 14}};
constexpr atom rs_spr_descent_reuse_keyword{atom_kind::literal, {"rs_spr_descent_reuse", 20}};
constexpr atom rs_spr_begin_keyword{atom_kind::literal,{"rs_spr_begin",12}};
constexpr atom rs_spr_advance_keyword{atom_kind::literal,{"rs_spr_advance",14}};
constexpr atom rs_spr_status_keyword{atom_kind::literal,{"rs_spr_status",13}};
constexpr atom rs_spr_finish_keyword{atom_kind::literal,{"rs_spr_finish",13}};
constexpr atom rs_spr_drop_keyword{atom_kind::literal,{"rs_spr_drop",11}};
constexpr atom rs_descent_begin_keyword{atom_kind::literal,{"rs_descent_begin",16}};
constexpr atom rs_descent_advance_keyword{atom_kind::literal,{"rs_descent_advance",18}};
constexpr atom rs_descent_status_keyword{atom_kind::literal,{"rs_descent_status",17}};
constexpr atom rs_descent_finish_keyword{atom_kind::literal,{"rs_descent_finish",17}};
constexpr atom rs_descent_drop_keyword{atom_kind::literal,{"rs_descent_drop",15}};
constexpr atom rs_chart_begin_keyword{atom_kind::literal,{"rs_chart_begin",14}};
constexpr atom rs_chart_begin_parallel_keyword{atom_kind::literal,{"rs_chart_begin_parallel",23}};
constexpr atom rs_spr_advance_parallel_keyword{atom_kind::literal,{"rs_spr_advance_parallel",23}};
constexpr atom rs_descent_advance_parallel_keyword{atom_kind::literal,{"rs_descent_advance_parallel",27}};
constexpr atom rs_chart_advance_parallel_keyword{atom_kind::literal,{"rs_chart_advance_parallel",25}};
constexpr atom rs_chart_advance_keyword{atom_kind::literal,{"rs_chart_advance",16}};
constexpr atom rs_chart_status_keyword{atom_kind::literal,{"rs_chart_status",15}};
constexpr atom rs_chart_finish_keyword{atom_kind::literal,{"rs_chart_finish",15}};
constexpr atom rs_chart_drop_keyword{atom_kind::literal,{"rs_chart_drop",13}};
constexpr atom rs_chart_builder_begin_keyword{atom_kind::literal,{"rs_chart_builder_begin",sizeof("rs_chart_builder_begin")-1}};
constexpr atom rs_chart_builder_add_keyword{atom_kind::literal,{"rs_chart_builder_add",sizeof("rs_chart_builder_add")-1}};
constexpr atom rs_chart_builder_status_keyword{atom_kind::literal,{"rs_chart_builder_status",sizeof("rs_chart_builder_status")-1}};
constexpr atom rs_chart_builder_drop_keyword{atom_kind::literal,{"rs_chart_builder_drop",sizeof("rs_chart_builder_drop")-1}};
constexpr atom rs_chart_builder_search_keyword{atom_kind::literal,{"rs_chart_builder_search",sizeof("rs_chart_builder_search")-1}};
constexpr atom rs_chart_builder_checkpoint_keyword{atom_kind::literal,{"rs_chart_builder_checkpoint",sizeof("rs_chart_builder_checkpoint")-1}};
constexpr atom rs_chart_builder_restore_keyword{atom_kind::literal,{"rs_chart_builder_restore",sizeof("rs_chart_builder_restore")-1}};

constexpr atom rs_part_display_keyword{atom_kind::literal, {"rs_part_display", 15}};
constexpr atom rs_part_joint_keyword{atom_kind::literal, {"rs_part_joint", 13}};
constexpr atom rs_part_bnb_keyword{atom_kind::literal, {"rs_part_bnb", 11}};
constexpr atom rs_part_bnb_cached_keyword{atom_kind::literal, {"rs_part_bnb_cached", 18}};
constexpr atom rs_part_bnb_cached_early_keyword{atom_kind::literal, {"rs_part_bnb_cached_early", 24}};
constexpr atom rs_part_joint3_keyword{atom_kind::literal, {"rs_part_joint3", 14}};
constexpr atom rs_part_bnb_cached_early3_keyword{atom_kind::literal, {"rs_part_bnb_cached_early3", 25}};
constexpr atom rs_part_bnb3_keyword{atom_kind::literal, {"rs_part_bnb3", 12}};
constexpr atom rs_part_bnb_cached3_keyword{atom_kind::literal, {"rs_part_bnb_cached3", 19}};
constexpr atom rs_part_bank_begin_keyword{atom_kind::literal, {"rs_part_bank_begin", 18}};
constexpr atom rs_part_bank_partitioned_mode{atom_kind::literal, {"partitioned", 11}};
constexpr atom rs_part_bank_add_keyword{atom_kind::literal, {"rs_part_bank_add", 16}};
constexpr atom rs_part_bank_round_keyword{atom_kind::literal, {"rs_part_bank_round", 18}};
constexpr atom rs_sampled_round_keyword{atom_kind::literal, {"rs_sampled_round",16}};
constexpr atom rs_sampled_search_keyword{atom_kind::literal, {"rs_sampled_search",17}};
constexpr atom rs_locus_spr_keyword{atom_kind::literal,{"rs_locus_spr",12}};
constexpr atom rs_locus_search_keyword{atom_kind::literal,{"rs_locus_search",15}};
constexpr atom rs_locus_search_begin_keyword{atom_kind::literal,{"rs_locus_search_begin",sizeof("rs_locus_search_begin")-1}};
constexpr atom rs_locus_search_advance_keyword{atom_kind::literal,{"rs_locus_search_advance",sizeof("rs_locus_search_advance")-1}};
constexpr atom rs_locus_search_status_keyword{atom_kind::literal,{"rs_locus_search_status",sizeof("rs_locus_search_status")-1}};
constexpr atom rs_locus_search_finish_keyword{atom_kind::literal,{"rs_locus_search_finish",sizeof("rs_locus_search_finish")-1}};
constexpr atom rs_locus_search_drop_keyword{atom_kind::literal,{"rs_locus_search_drop",sizeof("rs_locus_search_drop")-1}};
constexpr atom rs_locus_search_checkpoint_keyword{atom_kind::literal,{"rs_locus_search_checkpoint",sizeof("rs_locus_search_checkpoint")-1}};
constexpr atom rs_locus_search_restore_keyword{atom_kind::literal,{"rs_locus_search_restore",sizeof("rs_locus_search_restore")-1}};
constexpr atom rs_locus_round_keyword{atom_kind::literal,{"rs_locus_round",14}};
constexpr atom rs_locus_round_protected_keyword{atom_kind::literal,{"rs_locus_round_protected",24}};
constexpr atom rs_locus_trajectory_keyword{atom_kind::literal,{"rs_locus_trajectory",sizeof("rs_locus_trajectory")-1}};
constexpr atom rs_locus_trajectory_whole_keyword{atom_kind::literal,
  {"rs_locus_trajectory_whole",sizeof("rs_locus_trajectory_whole")-1}};
constexpr atom rs_part_bank_carrier_keyword{atom_kind::literal,{"rs_part_bank_carrier",sizeof("rs_part_bank_carrier")-1}};
constexpr atom rs_scaffold_bounds_keyword{atom_kind::literal,{"rs_scaffold_bounds",18}};
constexpr atom rs_scaffold_optimize_keyword{atom_kind::literal,{"rs_scaffold_optimize",20}};
constexpr atom rs_scaffold_optimize_bnb_keyword{atom_kind::literal,{"rs_scaffold_optimize_bnb",24}};
constexpr atom rs_chart_bounds_keyword{atom_kind::literal,{"rs_chart_bounds",15}};
constexpr atom rs_chart_prefix_bounds_keyword{atom_kind::literal,{"rs_chart_prefix_bounds",22}};
constexpr atom rs_chart_prefix_fanout_keyword{atom_kind::literal,{"rs_chart_prefix_fanout",22}};
constexpr atom rs_chart_optimize_keyword{atom_kind::literal,{"rs_chart_optimize",17}};
constexpr atom rs_part_bank_accumulate_keyword{atom_kind::literal,{"rs_part_bank_accumulate",23}};
constexpr atom rs_part_bank_preserving_keyword{atom_kind::literal,{"rs_part_bank_accumulate_preserving",34}};
constexpr atom rs_part_bank_stream_begin_keyword{atom_kind::literal,{"rs_part_bank_accumulation_begin",31}};
constexpr atom rs_part_bank_stream_next_keyword{atom_kind::literal,{"rs_part_bank_accumulation_next",30}};
constexpr atom rs_part_bank_stream_status_keyword{atom_kind::literal,{"rs_part_bank_accumulation_status",32}};
constexpr atom rs_part_bank_add_pair_keyword{atom_kind::literal, {"rs_part_bank_add_pair", 21}};
constexpr atom rs_part_bank_add_chart_keyword{atom_kind::literal,{"rs_part_bank_add_chart",22}};
constexpr atom rs_part_bank_joint_keyword{atom_kind::literal, {"rs_part_bank_joint", 18}};
constexpr atom rs_part_bank_bnb_keyword{atom_kind::literal, {"rs_part_bank_bnb", 16}};
constexpr atom rs_part_bank_global_bnb_keyword{atom_kind::literal, {"rs_part_bank_global_bnb", 23}};
constexpr atom rs_part_bank_bnb_cached_keyword{atom_kind::literal, {"rs_part_bank_bnb_cached", 23}};
constexpr atom rs_part_bank_bnb_cached_early_keyword{atom_kind::literal, {"rs_part_bank_bnb_cached_early", 29}};
constexpr atom rs_part_bank_stats_keyword{atom_kind::literal, {"rs_part_bank_stats", 18}};
constexpr atom rs_part_bank_retire_keyword{atom_kind::literal, {"rs_part_bank_retire", 19}};
constexpr atom rs_part_bank_checkpoint_keyword{atom_kind::literal, {"rs_part_bank_checkpoint", 23}};
constexpr atom rs_part_bank_restore_keyword{atom_kind::literal, {"rs_part_bank_restore", 20}};
constexpr atom rs_fold_stats_keyword{atom_kind::literal, {"rs_fold_stats", 13}};
constexpr atom rs_drop_keyword{atom_kind::literal, {"rs_drop", 7}};
constexpr atom rs_share_keyword{atom_kind::literal, {"rs_share", 8}};
constexpr atom rs_compatible_keyword{atom_kind::literal, {"rs_compatible", 13}};
constexpr atom rs_union_keyword{atom_kind::literal, {"rs_union", 8}};
constexpr atom rs_envelopes_keyword{atom_kind::literal, {"rs_envelopes", 12}};
constexpr atom rs_context_keyword{atom_kind::literal, {"rs_context", 10}};
constexpr atom rs_context_envelopes_keyword{atom_kind::literal, {"rs_context_envelopes", 20}};
constexpr atom rs_optimize_keyword{atom_kind::literal, {"rs_optimize", 11}};
constexpr atom rs_context_optimize_keyword{atom_kind::literal, {"rs_context_optimize", 19}};
constexpr atom rs_checkpoint_keyword{atom_kind::literal, {"rs_checkpoint", 13}};
constexpr atom rs_search_restore_keyword{atom_kind::literal,{"rs_search_restore",17}};
constexpr atom rs_spr_checkpoint_keyword{atom_kind::literal,{"rs_spr_checkpoint",17}};
constexpr atom rs_spr_restore_keyword{atom_kind::literal,{"rs_spr_restore",14}};
constexpr atom rs_descent_checkpoint_keyword{atom_kind::literal,{"rs_descent_checkpoint",21}};
constexpr atom rs_descent_restore_keyword{atom_kind::literal,{"rs_descent_restore",18}};
constexpr atom rs_chart_checkpoint_keyword{atom_kind::literal,{"rs_chart_checkpoint",19}};
constexpr atom rs_chart_restore_keyword{atom_kind::literal,{"rs_chart_restore",16}};
constexpr atom save_keyword{atom_kind::literal, {"save", 4}};
constexpr atom drop_keyword{atom_kind::literal, {"drop", 4}};
constexpr atom validate_keyword{atom_kind::literal, {"validate", 8}};
constexpr atom load_quoted[]{load_keyword, opening, name, comma, quoted, closing};
constexpr atom load_named[]{load_keyword, opening, name, comma, alias_name, closing};
constexpr atom stats_named[]{stats_keyword, opening, name, closing};
constexpr atom rs_score_named[]{rs_score_keyword, opening, name, closing};
constexpr atom rs_fold_named[]{rs_fold_keyword, opening, name, comma, base_name, closing};
constexpr atom rs_fold_input_named[]{rs_fold_input_keyword, opening, name, comma, base_name, closing};
constexpr atom chart_free_named[]{chart_free_keyword, opening, name, comma, base_name, closing};
constexpr atom rs_spr_sweep_named[]{rs_spr_sweep_keyword, opening, name, comma, base_name, closing};
constexpr atom rs_fold_stats_named[]{rs_fold_stats_keyword, opening, name, closing};
constexpr atom rs_drop_named[]{rs_drop_keyword, opening, name, closing};
constexpr atom rs_share_named[]{rs_share_keyword, opening, name, comma, base_name, closing};
constexpr atom rs_compatible_named[]{rs_compatible_keyword, opening, name, comma, base_name, closing};
constexpr atom rs_union_named[]{rs_union_keyword, opening, name, comma, base_name, comma, fragment_name, closing};
constexpr atom rs_envelopes_named[]{rs_envelopes_keyword, opening, name, closing};
constexpr atom rs_optimize_named[]{rs_optimize_keyword, opening, name, comma, base_name, closing};
constexpr atom rs_checkpoint_quoted[]{rs_checkpoint_keyword, opening, name, comma, quoted, closing};
constexpr atom rs_checkpoint_named[]{rs_checkpoint_keyword, opening, name, comma, alias_name, closing};
constexpr atom rs_part_bank_checkpoint_quoted[]{rs_part_bank_checkpoint_keyword,opening,name,comma,quoted,closing};
constexpr atom rs_part_bank_checkpoint_named[]{rs_part_bank_checkpoint_keyword,opening,name,comma,alias_name,closing};
constexpr atom rs_bank_continuation{atom_kind::literal,{"continuation",12}};
constexpr atom rs_bank_accumulation{atom_kind::literal,{"accumulation",12}};
constexpr atom rs_checkpoint_continuation_quoted[]{rs_checkpoint_keyword,opening,name,comma,quoted,comma,rs_bank_continuation,closing};
constexpr atom rs_checkpoint_continuation_named[]{rs_checkpoint_keyword,opening,name,comma,alias_name,comma,rs_bank_continuation,closing};
constexpr atom rs_search_restore_quoted[]{rs_search_restore_keyword,opening,name,comma,quoted,closing};
constexpr atom rs_search_restore_named[]{rs_search_restore_keyword,opening,name,comma,alias_name,closing};
constexpr atom spr_path_quoted{atom_kind::token_kind,{},ckit::token_kind::quoted,0,2};
constexpr atom spr_path_named{atom_kind::token_kind,{},ckit::token_kind::identifier,0,2};
constexpr atom rs_spr_checkpoint_quoted[]{rs_spr_checkpoint_keyword,opening,name,comma,quoted,closing};
constexpr atom rs_spr_checkpoint_named[]{rs_spr_checkpoint_keyword,opening,name,comma,alias_name,closing};
constexpr atom rs_spr_restore_quoted[]{rs_spr_restore_keyword,opening,name,comma,base_name,comma,spr_path_quoted,closing};
constexpr atom rs_spr_restore_named[]{rs_spr_restore_keyword,opening,name,comma,base_name,comma,spr_path_named,closing};
constexpr atom rs_descent_checkpoint_quoted[]{rs_descent_checkpoint_keyword,opening,name,comma,quoted,closing};
constexpr atom rs_chart_checkpoint_quoted[]{rs_chart_checkpoint_keyword,opening,name,comma,quoted,closing};
constexpr atom rs_descent_checkpoint_named[]{rs_descent_checkpoint_keyword,opening,name,comma,alias_name,closing};
constexpr atom rs_chart_checkpoint_named[]{rs_chart_checkpoint_keyword,opening,name,comma,alias_name,closing};
constexpr atom rs_descent_restore_quoted[]{rs_descent_restore_keyword,opening,name,comma,base_name,comma,spr_path_quoted,closing};
constexpr atom rs_chart_restore_quoted[]{rs_chart_restore_keyword,opening,name,comma,base_name,comma,spr_path_quoted,closing};
constexpr atom rs_descent_restore_named[]{rs_descent_restore_keyword,opening,name,comma,base_name,comma,spr_path_named,closing};
constexpr atom rs_chart_restore_named[]{rs_chart_restore_keyword,opening,name,comma,base_name,comma,spr_path_named,closing};
constexpr atom rs_part_bank_checkpoint_continuation_quoted[]{rs_part_bank_checkpoint_keyword,opening,name,comma,quoted,comma,rs_bank_continuation,closing};
constexpr atom rs_part_bank_checkpoint_continuation_named[]{rs_part_bank_checkpoint_keyword,opening,name,comma,alias_name,comma,rs_bank_continuation,closing};
constexpr atom rs_part_bank_checkpoint_accumulation_quoted[]{rs_part_bank_checkpoint_keyword,opening,name,comma,quoted,comma,rs_bank_accumulation,closing};
constexpr atom rs_part_bank_checkpoint_accumulation_named[]{rs_part_bank_checkpoint_keyword,opening,name,comma,alias_name,comma,rs_bank_accumulation,closing};
constexpr atom rs_part_bank_restore_quoted[]{rs_part_bank_restore_keyword,opening,name,comma,quoted,closing};
constexpr atom rs_part_bank_restore_named[]{rs_part_bank_restore_keyword,opening,name,comma,alias_name,closing};
constexpr atom drop_named[]{drop_keyword, opening, name, closing};
constexpr atom save_quoted[]{save_keyword, opening, name, comma, quoted, closing};
constexpr atom save_named[]{save_keyword, opening, name, comma, alias_name, closing};
constexpr atom newick_format{atom_kind::literal, {"newick", 6}};
constexpr atom save_newick_quoted[]{save_keyword, opening, name, comma, quoted, comma, newick_format, closing};
constexpr atom save_newick_named[]{save_keyword, opening, name, comma, alias_name, comma, newick_format, closing};
constexpr atom validate_one[]{validate_keyword, opening, name, closing};
constexpr atom validate_two[]{validate_keyword, opening, name, comma, base_name, closing};
constexpr atom validate_three[]{validate_keyword, opening, name, comma, base_name,
  comma, fragment_name, closing};
constexpr atom validate_four[]{validate_keyword, opening, name, comma, base_name,
  comma, fragment_name, comma, second_fragment_name, closing};
// Separate authored SAVE family keeps each description below64 atoms. Path
// kind, format and name-list arity remain exact whole grammar alternatives.
constexpr production object_alternatives[]{
  {1, uint64_t{1} << (load_kind - 1), load_quoted, 6},
  {2, uint64_t{1} << (load_kind - 1), load_named, 6},
  {3, uint64_t{1} << (stats_kind - 1), stats_named, 4},
  {4, uint64_t{1} << (drop_kind - 1), drop_named, 4},
  {7, uint64_t{1} << (validate_kind - 1), validate_one, 4},
  {8, uint64_t{1} << (validate_kind - 1), validate_two, 6},
  {9, uint64_t{1} << (validate_kind - 1), validate_three, 8},
  {10, uint64_t{1} << (validate_kind - 1), validate_four, 10}
};
constexpr syntax_description object_syntax{object_alternatives, 8, true};
constexpr production save_alternatives[]{
  {5, uint64_t{1} << (save_kind - 1), save_quoted, 6},
  {6, uint64_t{1} << (save_kind - 1), save_named, 6},
  {11, uint64_t{1} << (save_kind - 1), save_newick_quoted, 8},
  {12, uint64_t{1} << (save_kind - 1), save_newick_named, 8}
};
constexpr syntax_description save_syntax{save_alternatives, 4, true};
struct object_signature {
  uint64_t kind;uint8_t names;object_path path;save_format format{};object_query query{};
  uint8_t path_capture{1},path_word{3},path_owner_word{7};
};
constexpr object_signature object_signatures[]{
  {load_kind,1,object_path::quoted}, {load_kind,1,object_path::named},
  {stats_kind,1,object_path::none}, {drop_kind,1,object_path::none},
  {save_kind,1,object_path::quoted}, {save_kind,1,object_path::named},
  {validate_kind,1,object_path::none}, {validate_kind,2,object_path::none},
  {validate_kind,3,object_path::none}, {validate_kind,4,object_path::none},
  {save_kind,1,object_path::quoted,save_format::newick},
  {save_kind,1,object_path::named,save_format::newick}
};
// RS is its own small authored family. Query selectors share STATS' existing
// candidate bit and name-preparation leaves; no new command kind is required.
constexpr production rs_alternatives[]{
  {1,uint64_t{1}<<(stats_kind-1),rs_score_named,4},
  {2,uint64_t{1}<<(stats_kind-1),rs_fold_named,6},
  {3,uint64_t{1}<<(stats_kind-1),rs_fold_stats_named,4},
  {4,uint64_t{1}<<(stats_kind-1),rs_drop_named,4},
  {5,uint64_t{1}<<(stats_kind-1),rs_share_named,6},
  {6,uint64_t{1}<<(stats_kind-1),rs_compatible_named,6},
  {7,uint64_t{1}<<(stats_kind-1),rs_union_named,8},
  {8,uint64_t{1}<<(stats_kind-1),rs_envelopes_named,4},
  {9,uint64_t{1}<<(stats_kind-1),rs_optimize_named,6},
  {10,uint64_t{1}<<(stats_kind-1),rs_checkpoint_quoted,6},
  {11,uint64_t{1}<<(stats_kind-1),rs_checkpoint_named,6}
};
constexpr syntax_description rs_syntax{rs_alternatives,11,true};
// Keep the existing 60 atoms below the engine's per-description 64 limit.
// The explicit selector has its own bounded authored row, sharing signatures.
constexpr production rs_input_alternative{12,uint64_t{1}<<(stats_kind-1),rs_fold_input_named,6};
constexpr syntax_description rs_input_syntax{&rs_input_alternative,1,true};
constexpr production chart_free_alternative{46,uint64_t{1}<<(stats_kind-1),chart_free_named,6};
constexpr syntax_description chart_free_syntax{&chart_free_alternative,1,true};
constexpr production rs_spr_alternative{13,uint64_t{1}<<(stats_kind-1),rs_spr_sweep_named,6};
constexpr syntax_description rs_spr_syntax{&rs_spr_alternative,1,true};
constexpr production rs_bank_file_alternatives[]{
  {14,uint64_t{1}<<(stats_kind-1),rs_part_bank_checkpoint_quoted,6},
  {15,uint64_t{1}<<(stats_kind-1),rs_part_bank_checkpoint_named,6},
  {16,uint64_t{1}<<(stats_kind-1),rs_part_bank_restore_quoted,6},
  {17,uint64_t{1}<<(stats_kind-1),rs_part_bank_restore_named,6},
  {18,uint64_t{1}<<(stats_kind-1),rs_part_bank_checkpoint_continuation_quoted,8},
  {19,uint64_t{1}<<(stats_kind-1),rs_part_bank_checkpoint_continuation_named,8},
  {24,uint64_t{1}<<(stats_kind-1),rs_part_bank_checkpoint_accumulation_quoted,8},
  {25,uint64_t{1}<<(stats_kind-1),rs_part_bank_checkpoint_accumulation_named,8}
};
constexpr syntax_description rs_bank_file_syntax{
  rs_bank_file_alternatives,sizeof(rs_bank_file_alternatives)/sizeof(*rs_bank_file_alternatives),true};
// Checkpoint's existing two-argument rows retain their IDs and path forms;
// opt-in search continuation lives in this separate bounded family.
constexpr production rs_search_file_alternatives[]{
  {10,uint64_t{1}<<(stats_kind-1),rs_checkpoint_quoted,6},
  {11,uint64_t{1}<<(stats_kind-1),rs_checkpoint_named,6},
  {20,uint64_t{1}<<(stats_kind-1),rs_checkpoint_continuation_quoted,8},
  {21,uint64_t{1}<<(stats_kind-1),rs_checkpoint_continuation_named,8},
  {22,uint64_t{1}<<(stats_kind-1),rs_search_restore_quoted,6},
  {23,uint64_t{1}<<(stats_kind-1),rs_search_restore_named,6}
};
constexpr syntax_description rs_search_file_syntax{rs_search_file_alternatives,6,true};
constexpr production rs_spr_file_alternatives[]{
  {26,uint64_t{1}<<(stats_kind-1),rs_spr_checkpoint_quoted,6},
  {27,uint64_t{1}<<(stats_kind-1),rs_spr_checkpoint_named,6},
  {28,uint64_t{1}<<(stats_kind-1),rs_spr_restore_quoted,8},
  {29,uint64_t{1}<<(stats_kind-1),rs_spr_restore_named,8},
  {30,uint64_t{1}<<(stats_kind-1),rs_descent_checkpoint_quoted,6},
  {31,uint64_t{1}<<(stats_kind-1),rs_descent_checkpoint_named,6},
  {32,uint64_t{1}<<(stats_kind-1),rs_descent_restore_quoted,8},
  {33,uint64_t{1}<<(stats_kind-1),rs_descent_restore_named,8}
};
constexpr syntax_description rs_spr_file_syntax{rs_spr_file_alternatives,8,true};
// Keep the existing SPR/descent description's 56 atoms unchanged; chart
// persistence has its own 28-atom description under the same typed query seam.
constexpr production rs_chart_file_alternatives[]{
  {34,uint64_t{1}<<(stats_kind-1),rs_chart_checkpoint_quoted,6},
  {35,uint64_t{1}<<(stats_kind-1),rs_chart_checkpoint_named,6},
  {36,uint64_t{1}<<(stats_kind-1),rs_chart_restore_quoted,8},
  {37,uint64_t{1}<<(stats_kind-1),rs_chart_restore_named,8}
};
constexpr syntax_description rs_chart_file_syntax{rs_chart_file_alternatives,4,true};
constexpr atom builder_checkpoint_quoted[]{rs_chart_builder_checkpoint_keyword,opening,name,comma,quoted,closing};
constexpr atom builder_checkpoint_named[]{rs_chart_builder_checkpoint_keyword,opening,name,comma,alias_name,closing};
constexpr atom builder_restore_quoted[]{rs_chart_builder_restore_keyword,opening,name,comma,base_name,comma,spr_path_quoted,closing};
constexpr atom builder_restore_named[]{rs_chart_builder_restore_keyword,opening,name,comma,base_name,comma,spr_path_named,closing};
constexpr production builder_file_alternatives[]{
  {38,uint64_t{1}<<(stats_kind-1),builder_checkpoint_quoted,6},
  {39,uint64_t{1}<<(stats_kind-1),builder_checkpoint_named,6},
  {40,uint64_t{1}<<(stats_kind-1),builder_restore_quoted,8},
  {41,uint64_t{1}<<(stats_kind-1),builder_restore_named,8}
};
constexpr syntax_description builder_file_syntax{builder_file_alternatives,4,true};
constexpr atom local_search_checkpoint_quoted[]{rs_locus_search_checkpoint_keyword,opening,name,comma,quoted,closing};
constexpr atom local_search_checkpoint_named[]{rs_locus_search_checkpoint_keyword,opening,name,comma,alias_name,closing};
constexpr atom local_search_restore_quoted[]{rs_locus_search_restore_keyword,opening,name,comma,base_name,comma,spr_path_quoted,closing};
constexpr atom local_search_restore_named[]{rs_locus_search_restore_keyword,opening,name,comma,base_name,comma,spr_path_named,closing};
constexpr production local_search_file_alternatives[]{
  {42,uint64_t{1}<<(stats_kind-1),local_search_checkpoint_quoted,6},
  {43,uint64_t{1}<<(stats_kind-1),local_search_checkpoint_named,6},
  {44,uint64_t{1}<<(stats_kind-1),local_search_restore_quoted,8},
  {45,uint64_t{1}<<(stats_kind-1),local_search_restore_named,8}
};
constexpr syntax_description local_search_file_syntax{local_search_file_alternatives,4,true};
constexpr object_signature rs_signatures[]{
  {stats_kind,1,object_path::none,save_format::native,object_query::rs_score},
  {stats_kind,2,object_path::none,save_format::native,object_query::rs_fold},
  {stats_kind,1,object_path::none,save_format::native,object_query::rs_fold_stats},
  {stats_kind,1,object_path::none,save_format::native,object_query::rs_drop},
  {stats_kind,2,object_path::none,save_format::native,object_query::rs_share},
  {stats_kind,2,object_path::none,save_format::native,object_query::rs_compatible},
  {stats_kind,3,object_path::none,save_format::native,object_query::rs_union},
  {stats_kind,1,object_path::none,save_format::native,object_query::rs_envelopes},
  {stats_kind,2,object_path::none,save_format::native,object_query::rs_optimize},
  {stats_kind,1,object_path::quoted,save_format::native,object_query::rs_checkpoint},
  {stats_kind,1,object_path::named,save_format::native,object_query::rs_checkpoint},
  {stats_kind,2,object_path::none,save_format::native,object_query::rs_fold_input},
  {stats_kind,2,object_path::none,save_format::native,object_query::rs_spr_sweep},
  {stats_kind,1,object_path::quoted,save_format::native,object_query::rs_part_bank_checkpoint},
  {stats_kind,1,object_path::named,save_format::native,object_query::rs_part_bank_checkpoint},
  {stats_kind,1,object_path::quoted,save_format::native,object_query::rs_part_bank_restore},
  {stats_kind,1,object_path::named,save_format::native,object_query::rs_part_bank_restore},
  {stats_kind,1,object_path::quoted,save_format::native,object_query::rs_part_bank_checkpoint_continuation},
  {stats_kind,1,object_path::named,save_format::native,object_query::rs_part_bank_checkpoint_continuation},
  {stats_kind,1,object_path::quoted,save_format::native,object_query::rs_checkpoint_continuation},
  {stats_kind,1,object_path::named,save_format::native,object_query::rs_checkpoint_continuation},
  {stats_kind,1,object_path::quoted,save_format::native,object_query::rs_search_restore},
  {stats_kind,1,object_path::named,save_format::native,object_query::rs_search_restore},
  {stats_kind,1,object_path::quoted,save_format::native,object_query::rs_part_bank_checkpoint_accumulation},
  {stats_kind,1,object_path::named,save_format::native,object_query::rs_part_bank_checkpoint_accumulation},
  {stats_kind,1,object_path::quoted,save_format::native,object_query::rs_spr_checkpoint},
  {stats_kind,1,object_path::named,save_format::native,object_query::rs_spr_checkpoint},
  {stats_kind,2,object_path::quoted,save_format::native,object_query::rs_spr_restore,2,9,11},
  {stats_kind,2,object_path::named,save_format::native,object_query::rs_spr_restore,2,9,11},
  {stats_kind,1,object_path::quoted,save_format::native,object_query::rs_descent_checkpoint},
  {stats_kind,1,object_path::named,save_format::native,object_query::rs_descent_checkpoint},
  {stats_kind,2,object_path::quoted,save_format::native,object_query::rs_descent_restore,2,9,11},
  {stats_kind,2,object_path::named,save_format::native,object_query::rs_descent_restore,2,9,11},
  {stats_kind,1,object_path::quoted,save_format::native,object_query::rs_chart_checkpoint},
  {stats_kind,1,object_path::named,save_format::native,object_query::rs_chart_checkpoint},
  {stats_kind,2,object_path::quoted,save_format::native,object_query::rs_chart_restore,2,9,11},
  {stats_kind,2,object_path::named,save_format::native,object_query::rs_chart_restore,2,9,11},
  {stats_kind,1,object_path::quoted,save_format::native,object_query::rs_chart_builder_checkpoint},
  {stats_kind,1,object_path::named,save_format::native,object_query::rs_chart_builder_checkpoint},
  {stats_kind,2,object_path::quoted,save_format::native,object_query::rs_chart_builder_restore,2,9,11},
  {stats_kind,2,object_path::named,save_format::native,object_query::rs_chart_builder_restore,2,9,11},
  {stats_kind,1,object_path::quoted,save_format::native,object_query::rs_locus_search_checkpoint},
  {stats_kind,1,object_path::named,save_format::native,object_query::rs_locus_search_checkpoint},
  {stats_kind,2,object_path::quoted,save_format::native,object_query::rs_locus_search_restore,2,9,11},
  {stats_kind,2,object_path::named,save_format::native,object_query::rs_locus_search_restore,2,9,11},
  {stats_kind,2,object_path::none,save_format::native,object_query::chart_free}
};
constexpr production rs_prefix[]{
  {1,0,rs_score_named,1},{2,0,rs_fold_named,1},
  {3,0,rs_fold_stats_named,1},{4,0,rs_drop_named,1},
  {5,0,rs_share_named,1},{6,0,rs_compatible_named,1},
  {7,0,rs_union_named,1},{8,0,rs_envelopes_named,1},{9,0,rs_optimize_named,1},
  {10,0,rs_checkpoint_quoted,1},{12,0,rs_fold_input_named,1},{13,0,rs_spr_sweep_named,1},
  {14,0,rs_part_bank_checkpoint_quoted,1},{16,0,rs_part_bank_restore_quoted,1},
  {22,0,rs_search_restore_quoted,1},{46,0,chart_free_named,1}
};
constexpr syntax_description rs_keywords{rs_prefix,16,false};
constexpr production rs_spr_file_prefix[]{
  {26,0,rs_spr_checkpoint_quoted,1},{28,0,rs_spr_restore_quoted,1},
  {30,0,rs_descent_checkpoint_quoted,1},{32,0,rs_descent_restore_quoted,1},
  {34,0,rs_chart_checkpoint_quoted,1},{36,0,rs_chart_restore_quoted,1},
  {38,0,builder_checkpoint_quoted,1},{40,0,builder_restore_quoted,1},
  {42,0,local_search_checkpoint_quoted,1},{44,0,local_search_restore_quoted,1}
};
constexpr syntax_description rs_spr_file_keywords{rs_spr_file_prefix,10,false};
constexpr production object_prefix[]{
  {uint32_t(load_kind),0,load_quoted,1}, {uint32_t(stats_kind),0,stats_named,1},
  {uint32_t(save_kind),0,save_quoted,1}, {uint32_t(drop_kind),0,drop_named,1},
  {uint32_t(validate_kind),0,validate_one,1}
};
constexpr syntax_description object_keywords{object_prefix,5,false};
constexpr atom fasta_import_keyword{atom_kind::literal,{"load_fasta",10}};
constexpr atom usher_import_keyword{atom_kind::literal,{"load_usher",10}};
constexpr atom vcf_import_keyword{atom_kind::literal,{"apply_vcf",9}};
constexpr atom import_string_quoted[]{quoted},import_string_named[]{alias_name};
constexpr production import_string_alternatives[]{
  {1,0,import_string_quoted,1},{2,0,import_string_named,1}
};
constexpr syntax_description import_families[]{{import_string_alternatives,2,false}};
constexpr atom import_string1{atom_kind::family,{}, {},0,1},
  import_string2{atom_kind::family,{}, {},0,2},import_string3{atom_kind::family,{}, {},0,3};
constexpr atom fasta_import[]{fasta_import_keyword,opening,name,comma,import_string1,comma,import_string2,comma,import_string3,closing};
constexpr atom vcf_import[]{vcf_import_keyword,opening,name,comma,base_name,comma,import_string2,comma,import_string3,closing};
constexpr atom usher_import[]{usher_import_keyword,opening,name,comma,import_string1,comma,import_string2,closing};
constexpr production import_alternatives[]{
  {16,uint64_t{1}<<(load_kind-1),fasta_import,10},{17,uint64_t{1}<<(load_kind-1),vcf_import,10},
  {18,uint64_t{1}<<(load_kind-1),usher_import,8}
};
constexpr syntax_description import_syntax{import_alternatives,3,true};
constexpr production import_prefixes[]{{16,0,fasta_import,1},{17,0,vcf_import,1},{18,0,usher_import,1}};
constexpr syntax_description import_keywords{import_prefixes,3,false};
// Error-only probes retain wrong-kind argument spans. They can NEVER
// publish syntax or accept a command: the exact whole grammar above has failed.
// A native diagnostic view collapses argument ranges using existing token-tree
// boundaries; these productions alone select the required arity and roles.
constexpr atom role0{atom_kind::native_terminal, {}, {}, 0, 0};
constexpr atom role1{atom_kind::native_terminal, {}, {}, 0, 1};
constexpr atom role2{atom_kind::native_terminal, {}, {}, 0, 2};
constexpr atom role3{atom_kind::native_terminal, {}, {}, 0, 3};
constexpr atom load_bad[]{load_keyword,opening,role0,comma,role1,closing};
constexpr atom save_bad[]{save_keyword,opening,role0,comma,role1,closing};
constexpr atom stats_bad[]{stats_keyword,opening,role0,closing};
constexpr atom rs_score_bad[]{rs_score_keyword,opening,role0,closing};
constexpr atom rs_fold_bad[]{rs_fold_keyword,opening,role0,comma,role1,closing};
constexpr atom rs_fold_stats_bad[]{rs_fold_stats_keyword,opening,role0,closing};
constexpr atom rs_drop_bad[]{rs_drop_keyword,opening,role0,closing};
constexpr atom rs_share_bad[]{rs_share_keyword,opening,role0,comma,role1,closing};
constexpr atom rs_compatible_bad[]{rs_compatible_keyword,opening,role0,comma,role1,closing};
constexpr atom rs_union_bad[]{rs_union_keyword,opening,role0,comma,role1,comma,role2,closing};
constexpr atom rs_envelopes_bad[]{rs_envelopes_keyword,opening,role0,closing};
constexpr atom rs_optimize_bad[]{rs_optimize_keyword,opening,role0,comma,role1,closing};
constexpr atom rs_checkpoint_bad[]{rs_checkpoint_keyword,opening,role0,comma,role1,closing};
constexpr atom rs_checkpoint_continuation_bad[]{rs_checkpoint_keyword,opening,role0,comma,role1,comma,rs_bank_continuation,closing};
constexpr atom rs_search_restore_bad[]{rs_search_restore_keyword,opening,role0,comma,role1,closing};
constexpr atom rs_spr_checkpoint_bad[]{rs_spr_checkpoint_keyword,opening,role0,comma,role1,closing};
constexpr atom rs_spr_restore_bad[]{rs_spr_restore_keyword,opening,role0,comma,role1,comma,role2,closing};
constexpr atom rs_descent_checkpoint_bad[]{rs_descent_checkpoint_keyword,opening,role0,comma,role1,closing};
constexpr atom rs_chart_checkpoint_bad[]{rs_chart_checkpoint_keyword,opening,role0,comma,role1,closing};
constexpr atom rs_descent_restore_bad[]{rs_descent_restore_keyword,opening,role0,comma,role1,comma,role2,closing};
constexpr atom rs_chart_restore_bad[]{rs_chart_restore_keyword,opening,role0,comma,role1,comma,role2,closing};
constexpr atom rs_part_bank_checkpoint_bad[]{rs_part_bank_checkpoint_keyword,opening,role0,comma,role1,closing};
constexpr atom rs_part_bank_checkpoint_accumulation_bad[]{rs_part_bank_checkpoint_keyword,opening,role0,comma,role1,comma,rs_bank_accumulation,closing};
constexpr atom rs_part_bank_restore_bad[]{rs_part_bank_restore_keyword,opening,role0,comma,role1,closing};
constexpr atom drop_bad[]{drop_keyword,opening,role0,closing};
constexpr atom validate_bad1[]{validate_keyword,opening,role0,closing};
constexpr atom validate_bad2[]{validate_keyword,opening,role0,comma,role1,closing};
constexpr atom validate_bad3[]{validate_keyword,opening,role0,comma,role1,comma,role2,closing};
constexpr atom validate_bad4[]{validate_keyword,opening,role0,comma,role1,comma,role2,comma,role3,closing};
constexpr production object_probes[]{
  {0,0,load_bad,6}, {4,0,save_bad,6}, {2,0,stats_bad,4}, {3,0,drop_bad,4},
  {6,0,validate_bad1,4}, {7,0,validate_bad2,6},
  {8,0,validate_bad3,8}, {9,0,validate_bad4,10}
};
constexpr syntax_description object_diagnostics{object_probes,8,true};
constexpr production rs_probes[]{
  {0,0,rs_score_bad,4},{1,0,rs_fold_bad,6},
  {2,0,rs_fold_stats_bad,4},{3,0,rs_drop_bad,4},
  {4,0,rs_share_bad,6},{5,0,rs_compatible_bad,6},
  {6,0,rs_union_bad,8},{7,0,rs_envelopes_bad,4},{8,0,rs_optimize_bad,6},
  {9,0,rs_checkpoint_bad,6}
};
constexpr syntax_description rs_diagnostics{rs_probes,10,true};
constexpr production rs_bank_file_probes[]{
  {13,0,rs_part_bank_checkpoint_bad,6},{15,0,rs_part_bank_restore_bad,6},
  {23,0,rs_part_bank_checkpoint_accumulation_bad,8}
};
constexpr syntax_description rs_bank_file_diagnostics{
  rs_bank_file_probes,sizeof(rs_bank_file_probes)/sizeof(*rs_bank_file_probes),true};
// Select only the error signature when the literal policy is followed by an
// extra argument. This authored prefix never accepts or emits a command.
constexpr production rs_bank_accumulation_probe_prefix{23,0,rs_part_bank_checkpoint_accumulation_bad,7};
constexpr syntax_description rs_bank_accumulation_diagnostic_prefix{&rs_bank_accumulation_probe_prefix,1,false};
constexpr production rs_search_file_probes[]{
  {9,0,rs_checkpoint_bad,6},{19,0,rs_checkpoint_continuation_bad,8},{21,0,rs_search_restore_bad,6}
};
constexpr syntax_description rs_search_file_diagnostics{rs_search_file_probes,3,true};
constexpr production rs_spr_file_probes[]{
  {25,0,rs_spr_checkpoint_bad,6},{27,0,rs_spr_restore_bad,8},
  {29,0,rs_descent_checkpoint_bad,6},{31,0,rs_descent_restore_bad,8},
  {33,0,rs_chart_checkpoint_bad,6},{35,0,rs_chart_restore_bad,8}
};
constexpr syntax_description rs_spr_file_diagnostics{rs_spr_file_probes,6,true};
constexpr atom builder_checkpoint_bad[]{rs_chart_builder_checkpoint_keyword,opening,role0,comma,role1,closing};
constexpr atom builder_restore_bad[]{rs_chart_builder_restore_keyword,opening,role0,comma,role1,comma,role2,closing};
constexpr production builder_file_probes[]{
  {37,0,builder_checkpoint_bad,6},{39,0,builder_restore_bad,8}
};
constexpr syntax_description builder_file_diagnostics{builder_file_probes,2,true};
constexpr atom help_keyword{atom_kind::literal,{"help",4}};
constexpr atom quit_keyword{atom_kind::literal,{"quit",4}};
constexpr atom objects_keyword{atom_kind::literal,{"objects",7}};
constexpr atom advance_keyword{atom_kind::literal,{"advance",7}};
constexpr atom inspect_keyword{atom_kind::literal,{"inspect",7}};
constexpr atom finish_keyword{atom_kind::literal,{"finish",6}};
constexpr atom retire_keyword{atom_kind::literal,{"retire",6}};
constexpr atom help_bare[]{help_keyword};
constexpr atom help_empty[]{help_keyword,opening,closing};
constexpr atom quit_bare[]{quit_keyword};
constexpr atom quit_empty[]{quit_keyword,opening,closing};
constexpr atom objects_bare[]{objects_keyword};
constexpr atom objects_empty[]{objects_keyword,opening,closing};
constexpr atom advance_named[]{advance_keyword,opening,name,closing};
constexpr atom inspect_named[]{inspect_keyword,opening,name,closing};
constexpr atom retire_named[]{retire_keyword,opening,name,closing};
constexpr atom finish_named[]{finish_keyword,opening,name,comma,base_name,closing};
// Ten complete alternatives / thirty atoms; empty wrappers are syntax policy,
// not optional punctuation handled by the old argument splitter.
constexpr production control_alternatives[]{
  {uint32_t(help_kind),uint64_t{1}<<(help_kind-1),help_bare,1},
  {uint32_t(help_kind),uint64_t{1}<<(help_kind-1),help_empty,3},
  {uint32_t(quit_kind),uint64_t{1}<<(quit_kind-1),quit_bare,1},
  {uint32_t(quit_kind),uint64_t{1}<<(quit_kind-1),quit_empty,3},
  {uint32_t(objects_kind),uint64_t{1}<<(objects_kind-1),objects_bare,1},
  {uint32_t(objects_kind),uint64_t{1}<<(objects_kind-1),objects_empty,3},
  {uint32_t(advance_kind),uint64_t{1}<<(advance_kind-1),advance_named,4},
  {uint32_t(inspect_kind),uint64_t{1}<<(inspect_kind-1),inspect_named,4},
  {uint32_t(retire_kind),uint64_t{1}<<(retire_kind-1),retire_named,4},
  {uint32_t(finish_kind),uint64_t{1}<<(finish_kind-1),finish_named,6}
};
constexpr syntax_description control_syntax{control_alternatives,10,true};
constexpr production control_prefix[]{
  {uint32_t(help_kind),0,help_bare,1}, {uint32_t(quit_kind),0,quit_bare,1},
  {uint32_t(objects_kind),0,objects_bare,1}, {uint32_t(advance_kind),0,advance_named,1},
  {uint32_t(inspect_kind),0,inspect_named,1}, {uint32_t(retire_kind),0,retire_named,1},
  {uint32_t(finish_kind),0,finish_named,1}
};
constexpr syntax_description control_keywords{control_prefix,7,false};
struct control_operation { uint64_t kind; uint8_t names; char const* signature; };
constexpr control_operation control_operations[]{
  {help_kind,0,"help and quit take no arguments"},
  {quit_kind,0,"help and quit take no arguments"},
  {objects_kind,0,"objects takes no arguments"},
  {advance_kind,1,"expected advance(RUN)"}, {inspect_kind,1,"expected inspect(RUN)"},
  {retire_kind,1,"expected retire(RUN)"}, {finish_kind,2,"expected finish(RESULT, RUN)"}
};
constexpr atom advance_bad[]{advance_keyword,opening,role0,closing};
constexpr atom inspect_bad[]{inspect_keyword,opening,role0,closing};
constexpr atom retire_bad[]{retire_keyword,opening,role0,closing};
constexpr atom finish_bad[]{finish_keyword,opening,role0,comma,role1,closing};
constexpr production control_probes[]{
  {uint32_t(advance_kind),0,advance_bad,4}, {uint32_t(inspect_kind),0,inspect_bad,4},
  {uint32_t(retire_kind),0,retire_bad,4}, {uint32_t(finish_kind),0,finish_bad,6}
};
constexpr syntax_description control_diagnostics{control_probes,4,true};
constexpr atom boundary_open[]{ {atom_kind::native_terminal,{}, {},1} };
constexpr atom boundary_close[]{ {atom_kind::native_terminal,{}, {},2} };
constexpr atom boundary_comma[]{ {atom_kind::native_terminal,{}, {},3} };
constexpr atom boundary_other[]{ {atom_kind::native_terminal,{}, {},0} };
constexpr production boundary_components[]{
  {uint32_t(argument_component::opening),0,boundary_open,1},
  {uint32_t(argument_component::closing),0,boundary_close,1},
  {uint32_t(argument_component::separator),0,boundary_comma,1},
  {uint32_t(argument_component::other),0,boundary_other,1}
};
constexpr syntax_description boundary_syntax{boundary_components,4,false};
constexpr atom sample_keyword{atom_kind::literal,{"sample",6}};
constexpr atom sample_batch_keyword{atom_kind::literal,{"sample_batch",12}};
constexpr atom extract_keyword{atom_kind::literal,{"extract",7}};
constexpr atom extract_many_keyword{atom_kind::literal,{"extract_many",12}};
constexpr atom range_name0{atom_kind::native_terminal,{}, {},0,0};
constexpr atom range_name1{atom_kind::native_terminal,{}, {},0,1};
constexpr atom range_name2{atom_kind::native_terminal,{}, {},0,2};
constexpr atom expression0{atom_kind::native_terminal,{}, {},1,2};
constexpr atom expression1{atom_kind::native_terminal,{}, {},1,3};
constexpr atom expression2{atom_kind::native_terminal,{}, {},1,4};
constexpr atom expression3{atom_kind::native_terminal,{}, {},1,5};
constexpr atom expression4{atom_kind::native_terminal,{}, {},1,6};
constexpr atom part_source1_name{atom_kind::native_terminal,{}, {},0,3};
constexpr atom part_source2_name{atom_kind::native_terminal,{}, {},0,4};
constexpr atom part3_leaves_expression{atom_kind::native_terminal,{}, {},1,5};
constexpr atom part_right_expression{atom_kind::native_terminal,{}, {},1,6};
constexpr atom rs_part_arguments[]{rs_part_display_keyword,opening,range_name0,comma,range_name1,comma,expression2,
  comma,range_name2,comma,part_source1_name,comma,expression3,comma,part_right_expression,closing};
constexpr atom rs_part_joint_arguments[]{rs_part_joint_keyword,opening,range_name0,comma,range_name1,comma,expression2,
  comma,range_name2,comma,part_source1_name,closing};
constexpr atom rs_part_bnb_arguments[]{rs_part_bnb_keyword,opening,range_name0,comma,range_name1,comma,expression2,
  comma,range_name2,comma,part_source1_name,closing};
constexpr atom rs_part_bnb_cached_arguments[]{rs_part_bnb_cached_keyword,opening,range_name0,comma,range_name1,comma,expression2,
  comma,range_name2,comma,part_source1_name,closing};
constexpr atom rs_part_bnb_cached_early_arguments[]{rs_part_bnb_cached_early_keyword,opening,range_name0,comma,range_name1,comma,expression2,
  comma,range_name2,comma,part_source1_name,closing};
constexpr atom rs_part_joint3_arguments[]{rs_part_joint3_keyword,opening,range_name0,comma,range_name1,comma,part3_leaves_expression,
  comma,range_name2,comma,part_source1_name,comma,part_source2_name,closing};
constexpr atom rs_part_bnb_cached_early3_arguments[]{rs_part_bnb_cached_early3_keyword,opening,range_name0,comma,range_name1,comma,part3_leaves_expression,
  comma,range_name2,comma,part_source1_name,comma,part_source2_name,closing};
constexpr atom rs_part_bnb3_arguments[]{rs_part_bnb3_keyword,opening,range_name0,comma,range_name1,comma,part3_leaves_expression,
  comma,range_name2,comma,part_source1_name,comma,part_source2_name,closing};
constexpr atom rs_part_bnb_cached3_arguments[]{rs_part_bnb_cached3_keyword,opening,range_name0,comma,range_name1,comma,part3_leaves_expression,
  comma,range_name2,comma,part_source1_name,comma,part_source2_name,closing};
constexpr atom rs_part_bank_begin_arguments[]{rs_part_bank_begin_keyword,opening,range_name0,comma,range_name1,comma,expression0,closing};
constexpr atom rs_part_bank_begin_partitioned_arguments[]{rs_part_bank_begin_keyword,opening,range_name0,comma,range_name1,comma,expression0,
  comma,rs_part_bank_partitioned_mode,closing};
constexpr atom rs_part_bank_add_arguments[]{rs_part_bank_add_keyword,opening,range_name0,comma,range_name1,closing};
constexpr atom rs_part_bank_round_arguments[]{rs_part_bank_round_keyword,opening,range_name0,comma,range_name1,
  comma,expression0,comma,expression1,closing};
constexpr atom rs_part_bank_round_continue_arguments[]{rs_part_bank_round_keyword,opening,range_name0,comma,range_name1,
  comma,expression0,closing};
constexpr atom sampled_round_number0{atom_kind::native_terminal,{}, {},1,3};
constexpr atom sampled_round_number1{atom_kind::native_terminal,{}, {},1,4};
constexpr atom sampled_round_number2{atom_kind::native_terminal,{}, {},1,5};
constexpr atom sampled_round_number3{atom_kind::native_terminal,{}, {},1,6};
constexpr atom rs_sampled_round_arguments[]{rs_sampled_round_keyword,opening,range_name0,comma,range_name1,comma,range_name2,
  comma,sampled_round_number0,comma,sampled_round_number1,comma,sampled_round_number2,comma,sampled_round_number3,closing};
constexpr atom rs_locus_search_arguments[]{rs_locus_search_keyword,opening,range_name0,comma,range_name1,comma,range_name2,
  comma,sampled_round_number0,comma,sampled_round_number1,comma,sampled_round_number2,comma,sampled_round_number3,closing};
constexpr atom locus_number4{atom_kind::native_terminal,{}, {},1,7};
constexpr atom rs_locus_search_workers_arguments[]{rs_locus_search_keyword,opening,range_name0,comma,range_name1,comma,range_name2,
  comma,sampled_round_number0,comma,sampled_round_number1,comma,sampled_round_number2,comma,sampled_round_number3,
  comma,locus_number4,closing};
constexpr uint32_t rs_locus_search_syntax_id=268;
constexpr production rs_locus_search_alternatives[]{
  {rs_locus_search_syntax_id,uint64_t{1}<<(stats_kind-1),rs_locus_search_arguments,16},
  {rs_locus_search_syntax_id,uint64_t{1}<<(stats_kind-1),rs_locus_search_workers_arguments,18}
};
constexpr atom local_search_begin_arguments[]{rs_locus_search_begin_keyword,opening,range_name0,comma,range_name1,comma,range_name2,
  comma,sampled_round_number0,comma,sampled_round_number1,comma,sampled_round_number2,comma,sampled_round_number3,closing};
constexpr atom local_search_begin_workers_arguments[]{rs_locus_search_begin_keyword,opening,range_name0,comma,range_name1,comma,range_name2,
  comma,sampled_round_number0,comma,sampled_round_number1,comma,sampled_round_number2,comma,sampled_round_number3,
  comma,locus_number4,closing};
constexpr atom local_search_advance_arguments[]{rs_locus_search_advance_keyword,opening,range_name0,comma,expression0,closing};
constexpr atom local_search_status_arguments[]{rs_locus_search_status_keyword,opening,range_name0,closing};
constexpr atom local_search_finish_arguments[]{rs_locus_search_finish_keyword,opening,range_name0,comma,range_name1,closing};
constexpr atom local_search_drop_arguments[]{rs_locus_search_drop_keyword,opening,range_name0,closing};
constexpr uint32_t local_search_begin_id=273,local_search_advance_id=274,local_search_status_id=275,
  local_search_finish_id=276,local_search_drop_id=277;
constexpr production local_search_begin_alternatives[]{
  {local_search_begin_id,uint64_t{1}<<(stats_kind-1),local_search_begin_arguments,16},
  {local_search_begin_id,uint64_t{1}<<(stats_kind-1),local_search_begin_workers_arguments,18}};
constexpr production local_search_advance_alternatives[]{{local_search_advance_id,uint64_t{1}<<(stats_kind-1),local_search_advance_arguments,6}};
constexpr production local_search_status_alternatives[]{{local_search_status_id,uint64_t{1}<<(stats_kind-1),local_search_status_arguments,4}};
constexpr production local_search_finish_alternatives[]{{local_search_finish_id,uint64_t{1}<<(stats_kind-1),local_search_finish_arguments,6}};
constexpr production local_search_drop_alternatives[]{{local_search_drop_id,uint64_t{1}<<(stats_kind-1),local_search_drop_arguments,4}};
constexpr atom rs_locus_round_arguments[]{rs_locus_round_keyword,opening,range_name0,comma,range_name1,comma,range_name2,
  comma,sampled_round_number0,comma,sampled_round_number1,comma,sampled_round_number2,comma,sampled_round_number3,closing};
constexpr atom rs_locus_round_workers_arguments[]{rs_locus_round_keyword,opening,range_name0,comma,range_name1,comma,range_name2,
  comma,sampled_round_number0,comma,sampled_round_number1,comma,sampled_round_number2,comma,sampled_round_number3,
  comma,locus_number4,closing};
constexpr uint32_t rs_locus_round_syntax_id=269;
constexpr production rs_locus_round_alternatives[]{
  {rs_locus_round_syntax_id,uint64_t{1}<<(stats_kind-1),rs_locus_round_arguments,16},
  {rs_locus_round_syntax_id,uint64_t{1}<<(stats_kind-1),rs_locus_round_workers_arguments,18}
};
constexpr atom rs_locus_round_protected_arguments[]{rs_locus_round_protected_keyword,opening,range_name0,comma,range_name1,comma,range_name2,
  comma,sampled_round_number0,comma,sampled_round_number1,comma,sampled_round_number2,comma,sampled_round_number3,closing};
constexpr atom rs_locus_round_protected_workers_arguments[]{rs_locus_round_protected_keyword,opening,range_name0,comma,range_name1,comma,range_name2,
  comma,sampled_round_number0,comma,sampled_round_number1,comma,sampled_round_number2,comma,sampled_round_number3,
  comma,locus_number4,closing};
constexpr uint32_t rs_locus_round_protected_syntax_id=270;
constexpr production rs_locus_round_protected_alternatives[]{
  {rs_locus_round_protected_syntax_id,uint64_t{1}<<(stats_kind-1),rs_locus_round_protected_arguments,16},
  {rs_locus_round_protected_syntax_id,uint64_t{1}<<(stats_kind-1),rs_locus_round_protected_workers_arguments,18}
};
constexpr atom rs_locus_trajectory_arguments[]{rs_locus_trajectory_keyword,opening,range_name0,comma,range_name1,
  comma,expression0,comma,expression1,comma,expression2,closing};
constexpr atom rs_locus_trajectory_workers_arguments[]{rs_locus_trajectory_keyword,opening,range_name0,comma,range_name1,
  comma,expression0,comma,expression1,comma,expression2,comma,expression3,closing};
constexpr atom rs_part_bank_carrier_arguments[]{rs_part_bank_carrier_keyword,opening,range_name0,comma,range_name1,closing};
constexpr uint32_t rs_locus_trajectory_syntax_id=271,rs_part_bank_carrier_syntax_id=272;
constexpr production rs_locus_trajectory_alternatives[]{
  {rs_locus_trajectory_syntax_id,uint64_t{1}<<(stats_kind-1),rs_locus_trajectory_arguments,12},
  {rs_locus_trajectory_syntax_id,uint64_t{1}<<(stats_kind-1),rs_locus_trajectory_workers_arguments,14}
};
constexpr atom whole_locus_number5{atom_kind::native_terminal,{},{},1,7};
constexpr atom rs_locus_trajectory_whole_arguments[]{rs_locus_trajectory_whole_keyword,opening,
  range_name0,comma,range_name1,comma,expression0,comma,expression1,comma,expression2,
  comma,expression3,comma,expression4,comma,whole_locus_number5,closing};
constexpr production rs_locus_trajectory_whole_prefix[]{
  {1,0,&rs_locus_trajectory_whole_keyword,1}
};
constexpr production rs_locus_trajectory_whole_productions[]{
  {1,uint64_t{1}<<(stats_kind-1),rs_locus_trajectory_whole_arguments,18}
};
constexpr syntax_description rs_locus_trajectory_whole_keywords{rs_locus_trajectory_whole_prefix,1,false};
constexpr syntax_description rs_locus_trajectory_whole_description{rs_locus_trajectory_whole_productions,1,true};
static_assert(8<=max_captures&&sizeof rs_locus_trajectory_whole_arguments/
  sizeof *rs_locus_trajectory_whole_arguments<=max_atoms);
constexpr production rs_part_bank_carrier_alternatives[]{
  {rs_part_bank_carrier_syntax_id,uint64_t{1}<<(stats_kind-1),rs_part_bank_carrier_arguments,6}
};
constexpr atom sampled_search_number4{atom_kind::native_terminal,{}, {},1,6};
constexpr atom rs_sampled_search_arguments[]{rs_sampled_search_keyword,opening,range_name0,comma,range_name1,
  comma,expression0,comma,expression1,comma,expression2,comma,expression3,comma,sampled_search_number4,closing};
constexpr atom rs_sampled_search_continue_arguments[]{rs_sampled_search_keyword,opening,range_name0,comma,range_name1,
  comma,expression0,closing};
constexpr atom rs_locus_spr_arguments[]{rs_locus_spr_keyword,opening,range_name0,comma,range_name1,
  comma,expression0,comma,expression1,comma,expression2,comma,expression3,closing};
constexpr atom rs_locus_spr_workers_arguments[]{rs_locus_spr_keyword,opening,range_name0,comma,range_name1,
  comma,expression0,comma,expression1,comma,expression2,comma,expression3,comma,sampled_search_number4,closing};
constexpr uint32_t rs_locus_spr_syntax_id=267;
constexpr production rs_locus_spr_alternatives[]{
  {rs_locus_spr_syntax_id,uint64_t{1}<<(stats_kind-1),rs_locus_spr_arguments,14},
  {rs_locus_spr_syntax_id,uint64_t{1}<<(stats_kind-1),rs_locus_spr_workers_arguments,16}
};
constexpr production rs_sampled_search_prefix[]{
  {1,0,&rs_sampled_search_keyword,1}
};
constexpr production rs_sampled_search_whole[]{
  {1,uint64_t{1}<<(stats_kind-1),rs_sampled_search_arguments,16},
  {2,uint64_t{1}<<(stats_kind-1),rs_sampled_search_continue_arguments,8}
};
constexpr syntax_description rs_sampled_search_keywords{rs_sampled_search_prefix,1,false};
constexpr syntax_description rs_sampled_search_description{rs_sampled_search_whole,2,true};
static_assert(7<=max_captures&&sizeof rs_sampled_search_arguments/sizeof *rs_sampled_search_arguments<=max_atoms);
constexpr atom rs_scaffold_bounds_arguments[]{rs_scaffold_bounds_keyword,opening,range_name0,comma,range_name1,
  comma,expression0,comma,expression1,closing};
constexpr uint32_t rs_scaffold_bounds_syntax_id=230;
constexpr production rs_scaffold_bounds_alternatives[]{
  {rs_scaffold_bounds_syntax_id,uint64_t{1}<<(stats_kind-1),rs_scaffold_bounds_arguments,10}
};
constexpr atom rs_scaffold_optimize_arguments[]{rs_scaffold_optimize_keyword,opening,range_name0,comma,range_name1,
  comma,expression0,comma,expression1,comma,expression2,closing};
constexpr uint32_t rs_scaffold_optimize_syntax_id=231;
constexpr production rs_scaffold_optimize_alternatives[]{
  {rs_scaffold_optimize_syntax_id,uint64_t{1}<<(stats_kind-1),rs_scaffold_optimize_arguments,12}
};
static_assert(5<=max_captures&&sizeof rs_scaffold_optimize_arguments/sizeof *rs_scaffold_optimize_arguments<=max_atoms);
constexpr atom rs_scaffold_optimize_bnb_arguments[]{rs_scaffold_optimize_bnb_keyword,opening,range_name0,comma,range_name1,
  comma,expression0,comma,expression1,comma,expression2,closing};
constexpr uint32_t rs_scaffold_optimize_bnb_syntax_id=232;
constexpr production rs_scaffold_optimize_bnb_alternatives[]{
  {rs_scaffold_optimize_bnb_syntax_id,uint64_t{1}<<(stats_kind-1),rs_scaffold_optimize_bnb_arguments,12}
};
static_assert(5<=max_captures&&sizeof rs_scaffold_optimize_bnb_arguments/sizeof *rs_scaffold_optimize_bnb_arguments<=max_atoms);
constexpr atom rs_chart_bounds_arguments[]{rs_chart_bounds_keyword,opening,range_name0,comma,range_name1,
  comma,expression0,comma,expression1,closing};
constexpr uint32_t rs_chart_bounds_syntax_id=233;
constexpr production rs_chart_bounds_alternatives[]{
  {rs_chart_bounds_syntax_id,uint64_t{1}<<(stats_kind-1),rs_chart_bounds_arguments,10}
};
static_assert(4<=max_captures&&sizeof rs_chart_bounds_arguments/sizeof *rs_chart_bounds_arguments<=max_atoms);
constexpr atom rs_chart_prefix_bounds_arguments[]{rs_chart_prefix_bounds_keyword,opening,range_name0,comma,range_name1,
  comma,expression0,comma,expression1,comma,expression2,comma,expression3,closing};
constexpr uint32_t rs_chart_prefix_bounds_syntax_id=234;
constexpr production rs_chart_prefix_bounds_alternatives[]{
  {rs_chart_prefix_bounds_syntax_id,uint64_t{1}<<(stats_kind-1),rs_chart_prefix_bounds_arguments,14}
};
static_assert(6<=max_captures&&sizeof rs_chart_prefix_bounds_arguments/sizeof *rs_chart_prefix_bounds_arguments<=max_atoms);
constexpr atom rs_chart_optimize_arguments[]{rs_chart_optimize_keyword,opening,range_name0,comma,range_name1,
  comma,expression0,comma,expression1,comma,expression2,comma,expression3,closing};
constexpr uint32_t rs_chart_optimize_syntax_id=236;
constexpr production rs_chart_optimize_alternatives[]{
  {rs_chart_optimize_syntax_id,uint64_t{1}<<(stats_kind-1),rs_chart_optimize_arguments,14}
};
static_assert(6<=max_captures&&sizeof rs_chart_optimize_arguments/sizeof *rs_chart_optimize_arguments<=max_atoms);
constexpr atom rs_part_bank_add_chart_arguments[]{rs_part_bank_add_chart_keyword,opening,range_name0,comma,range_name1,
  comma,expression0,comma,expression1,closing};
constexpr uint32_t rs_part_bank_add_chart_syntax_id=237;
constexpr production rs_part_bank_add_chart_alternatives[]{
  {rs_part_bank_add_chart_syntax_id,uint64_t{1}<<(stats_kind-1),rs_part_bank_add_chart_arguments,10}
};
static_assert(4<=max_captures&&sizeof rs_part_bank_add_chart_arguments/sizeof *rs_part_bank_add_chart_arguments<=max_atoms);
constexpr atom accumulate_numbers[]{
  {atom_kind::native_terminal,{},{},1,1},{atom_kind::native_terminal,{},{},1,2},
  {atom_kind::native_terminal,{},{},1,3},{atom_kind::native_terminal,{},{},1,4},
  {atom_kind::native_terminal,{},{},1,5}
};
constexpr atom rs_part_bank_accumulate_arguments[]{rs_part_bank_accumulate_keyword,opening,range_name0,
  comma,accumulate_numbers[0],comma,accumulate_numbers[1],comma,accumulate_numbers[2],
  comma,accumulate_numbers[3],comma,accumulate_numbers[4],closing};
constexpr uint32_t rs_part_bank_accumulate_syntax_id=238;
constexpr atom rs_part_bank_preserving_arguments[]{rs_part_bank_preserving_keyword,opening,range_name0,
  comma,accumulate_numbers[0],comma,accumulate_numbers[1],comma,accumulate_numbers[2],
  comma,accumulate_numbers[3],comma,accumulate_numbers[4],closing};
constexpr uint32_t rs_part_bank_preserving_syntax_id=239;
constexpr production rs_part_bank_accumulate_whole[]{
  {rs_part_bank_accumulate_syntax_id,uint64_t{1}<<(stats_kind-1),rs_part_bank_accumulate_arguments,14},
  {rs_part_bank_preserving_syntax_id,uint64_t{1}<<(stats_kind-1),rs_part_bank_preserving_arguments,14}
};
constexpr production rs_part_bank_accumulate_prefix[]{
  {1,0,&rs_part_bank_accumulate_keyword,1},{2,0,&rs_part_bank_preserving_keyword,1}
};
constexpr syntax_description rs_part_bank_accumulate_keywords{rs_part_bank_accumulate_prefix,
  sizeof rs_part_bank_accumulate_prefix/sizeof *rs_part_bank_accumulate_prefix,false};
constexpr syntax_description rs_part_bank_accumulate_description{rs_part_bank_accumulate_whole,
  sizeof rs_part_bank_accumulate_whole/sizeof *rs_part_bank_accumulate_whole,true};
static_assert(6<=max_captures&&sizeof rs_part_bank_accumulate_arguments/sizeof *rs_part_bank_accumulate_arguments<=max_atoms);
static_assert(sizeof rs_part_bank_preserving_arguments/sizeof *rs_part_bank_preserving_arguments<=max_atoms);
constexpr atom rs_part_bank_stream_begin_arguments[]{rs_part_bank_stream_begin_keyword,opening,range_name0,comma,
  expression0,comma,expression1,comma,expression2,comma,expression3,closing};
constexpr atom rs_part_bank_stream_next_arguments[]{rs_part_bank_stream_next_keyword,opening,range_name0,comma,expression0,closing};
constexpr uint32_t rs_part_bank_stream_begin_syntax_id=240,rs_part_bank_stream_next_syntax_id=241;
constexpr production rs_part_bank_stream_begin_alternatives[]{
  {rs_part_bank_stream_begin_syntax_id,uint64_t{1}<<(stats_kind-1),rs_part_bank_stream_begin_arguments,12}
};
constexpr production rs_part_bank_stream_next_alternatives[]{
  {rs_part_bank_stream_next_syntax_id,uint64_t{1}<<(stats_kind-1),rs_part_bank_stream_next_arguments,6}
};
static_assert(6<=max_captures&&sizeof rs_part_bank_stream_begin_arguments/sizeof *rs_part_bank_stream_begin_arguments<=max_atoms);
constexpr atom rs_chart_prefix_fanout_arguments[]{rs_chart_prefix_fanout_keyword,opening,range_name0,comma,range_name1,
  comma,expression0,comma,expression1,comma,expression2,comma,expression3,comma,sampled_search_number4,closing};
constexpr uint32_t rs_chart_prefix_fanout_syntax_id=235;
constexpr production rs_chart_prefix_fanout_alternatives[]{
  {rs_chart_prefix_fanout_syntax_id,uint64_t{1}<<(stats_kind-1),rs_chart_prefix_fanout_arguments,16}
};
constexpr production rs_chart_prefix_fanout_prefix[]{
  {1,0,&rs_chart_prefix_fanout_keyword,1}
};
constexpr syntax_description rs_chart_prefix_fanout_keywords{rs_chart_prefix_fanout_prefix,1,false};
constexpr syntax_description rs_chart_prefix_fanout_description{rs_chart_prefix_fanout_alternatives,1,true};
static_assert(7<=max_captures&&sizeof rs_chart_prefix_fanout_arguments/sizeof *rs_chart_prefix_fanout_arguments<=max_atoms);
constexpr atom rs_part_bank_add_pair_arguments[]{rs_part_bank_add_pair_keyword,opening,range_name0,comma,range_name1,
  comma,expression0,comma,expression1,closing};
constexpr atom rs_part_bank_joint_arguments[]{rs_part_bank_joint_keyword,opening,range_name0,comma,range_name1,closing};
constexpr atom rs_part_bank_pair_arguments[]{rs_part_bank_joint_keyword,opening,range_name0,comma,range_name1,comma,expression0,closing};
constexpr atom rs_part_bank_triple_arguments[]{rs_part_bank_joint_keyword,opening,range_name0,comma,range_name1,
  comma,expression0,comma,expression1,closing};
constexpr atom rs_part_bank_bnb_arguments[]{rs_part_bank_bnb_keyword,opening,range_name0,comma,range_name1,closing};
constexpr atom rs_part_bank_pair_bnb_arguments[]{rs_part_bank_bnb_keyword,opening,range_name0,comma,range_name1,comma,expression0,closing};
constexpr atom rs_part_bank_triple_bnb_arguments[]{rs_part_bank_bnb_keyword,opening,range_name0,comma,range_name1,
  comma,expression0,comma,expression1,closing};
constexpr atom rs_part_bank_global_bnb_arguments[]{rs_part_bank_global_bnb_keyword,opening,range_name0,comma,range_name1,
  comma,expression0,comma,expression1,closing};
constexpr atom rs_part_bank_bnb_cached_arguments[]{rs_part_bank_bnb_cached_keyword,opening,range_name0,comma,range_name1,closing};
constexpr atom rs_part_bank_pair_bnb_cached_arguments[]{rs_part_bank_bnb_cached_keyword,opening,range_name0,comma,range_name1,comma,expression0,closing};
constexpr atom rs_part_bank_bnb_cached_early_arguments[]{rs_part_bank_bnb_cached_early_keyword,opening,range_name0,comma,range_name1,closing};
constexpr atom rs_part_bank_pair_bnb_cached_early_arguments[]{rs_part_bank_bnb_cached_early_keyword,opening,range_name0,comma,range_name1,comma,expression0,closing};
constexpr atom rs_part_bank_stats_arguments[]{rs_part_bank_stats_keyword,opening,range_name0,closing};
constexpr atom rs_part_bank_stream_status_arguments[]{rs_part_bank_stream_status_keyword,opening,range_name0,closing};
constexpr atom rs_part_bank_retire_arguments[]{rs_part_bank_retire_keyword,opening,range_name0,closing};
constexpr atom sample_arguments[]{sample_keyword,opening,range_name0,comma,range_name1,
  comma,expression0,comma,expression1,closing};
constexpr atom sample_batch_arguments[]{sample_batch_keyword,opening,range_name0,comma,range_name1,
  comma,expression0,comma,expression1,comma,expression2,closing};
constexpr atom extract_arguments[]{extract_keyword,opening,range_name0,comma,range_name1,comma,expression0,closing};
constexpr atom rs_context_arguments[]{rs_context_keyword,opening,range_name0,comma,expression0,closing};
constexpr atom rs_spr_descent_arguments[]{rs_spr_descent_keyword,opening,range_name0,comma,range_name1,comma,expression0,closing};
constexpr atom rs_spr_reuse_arguments[]{rs_spr_descent_reuse_keyword,opening,range_name0,comma,range_name1,comma,expression0,comma,expression1,closing};
constexpr atom rs_spr_begin_arguments[]{rs_spr_begin_keyword,opening,range_name0,comma,range_name1,comma,expression0,closing};
constexpr atom rs_spr_advance_arguments[]{rs_spr_advance_keyword,opening,range_name0,comma,expression0,closing};
constexpr atom rs_spr_status_arguments[]{rs_spr_status_keyword,opening,range_name0,closing};
constexpr atom rs_spr_finish_arguments[]{rs_spr_finish_keyword,opening,range_name0,comma,range_name1,closing};
constexpr atom rs_spr_drop_arguments[]{rs_spr_drop_keyword,opening,range_name0,closing};
constexpr atom rs_descent_begin_arguments[]{rs_descent_begin_keyword,opening,range_name0,comma,range_name1,comma,expression0,comma,expression1,closing};
constexpr atom rs_chart_begin_arguments[]{rs_chart_begin_keyword,opening,range_name0,comma,range_name1,comma,expression0,comma,expression1,comma,expression2,comma,expression3,closing};
constexpr atom rs_descent_advance_arguments[]{rs_descent_advance_keyword,opening,range_name0,comma,expression0,closing};
constexpr atom rs_chart_advance_arguments[]{rs_chart_advance_keyword,opening,range_name0,comma,expression0,closing};
constexpr atom rs_chart_begin_parallel_arguments[]{rs_chart_begin_parallel_keyword,opening,range_name0,comma,range_name1,comma,expression0,comma,expression1,comma,expression2,comma,expression3,comma,expression4,closing};
constexpr atom rs_spr_advance_parallel_arguments[]{rs_spr_advance_parallel_keyword,opening,range_name0,comma,expression0,comma,expression1,closing};
constexpr atom rs_descent_advance_parallel_arguments[]{rs_descent_advance_parallel_keyword,opening,range_name0,comma,expression0,comma,expression1,closing};
constexpr atom rs_chart_advance_parallel_arguments[]{rs_chart_advance_parallel_keyword,opening,range_name0,comma,expression0,comma,expression1,closing};
constexpr atom rs_descent_status_arguments[]{rs_descent_status_keyword,opening,range_name0,closing};
constexpr atom rs_chart_status_arguments[]{rs_chart_status_keyword,opening,range_name0,closing};
constexpr atom rs_descent_finish_arguments[]{rs_descent_finish_keyword,opening,range_name0,comma,range_name1,closing};
constexpr atom rs_chart_finish_arguments[]{rs_chart_finish_keyword,opening,range_name0,comma,range_name1,closing};
constexpr atom rs_descent_drop_arguments[]{rs_descent_drop_keyword,opening,range_name0,closing};
constexpr atom rs_chart_drop_arguments[]{rs_chart_drop_keyword,opening,range_name0,closing};
constexpr atom builder_begin_arguments[]{rs_chart_builder_begin_keyword,opening,range_name0,comma,range_name1,comma,expression0,comma,expression1,closing};
constexpr atom builder_add_arguments[]{rs_chart_builder_add_keyword,opening,range_name0,comma,range_name1,closing};
constexpr atom builder_status_arguments[]{rs_chart_builder_status_keyword,opening,range_name0,closing};
constexpr atom builder_drop_arguments[]{rs_chart_builder_drop_keyword,opening,range_name0,closing};
constexpr atom builder_search_arguments[]{rs_chart_builder_search_keyword,opening,range_name0,comma,range_name1,comma,expression0,comma,expression1,closing};
constexpr uint32_t builder_begin_id=262,builder_add_id=263,builder_status_id=264,builder_drop_id=265,builder_search_id=266;
constexpr production builder_begin_alternatives[]{{builder_begin_id,uint64_t{1}<<(stats_kind-1),builder_begin_arguments,10}};
constexpr production builder_add_alternatives[]{{builder_add_id,uint64_t{1}<<(stats_kind-1),builder_add_arguments,6}};
constexpr production builder_status_alternatives[]{{builder_status_id,uint64_t{1}<<(stats_kind-1),builder_status_arguments,4}};
constexpr production builder_drop_alternatives[]{{builder_drop_id,uint64_t{1}<<(stats_kind-1),builder_drop_arguments,4}};
constexpr production builder_search_alternatives[]{{builder_search_id,uint64_t{1}<<(stats_kind-1),builder_search_arguments,10}};
constexpr atom rs_context_envelopes_arguments[]{rs_context_envelopes_keyword,opening,range_name0,comma,expression0,
  comma,range_name1,comma,expression1,comma,expression2,closing};
constexpr atom rs_context_optimize_arguments[]{rs_context_optimize_keyword,opening,range_name0,comma,range_name1,
  comma,expression1,comma,range_name2,comma,expression2,comma,expression3,closing};
constexpr atom extract_many_one[]{extract_many_keyword,opening,range_name0,comma,range_name1,comma,expression0,closing};
constexpr atom extract_many_two[]{extract_many_keyword,opening,range_name0,comma,range_name1,
  comma,expression0,comma,expression1,closing};
constexpr atom extract_many_three[]{extract_many_keyword,opening,range_name0,comma,range_name1,
  comma,expression0,comma,expression1,comma,expression2,closing};
constexpr atom extract_many_four[]{extract_many_keyword,opening,range_name0,comma,range_name1,
  comma,expression0,comma,expression1,comma,expression2,comma,expression3,closing};
constexpr production fixed_expression_alternatives[]{
  {uint32_t(sample_kind),uint64_t{1}<<(sample_kind-1),sample_arguments,10},
  {uint32_t(sample_batch_kind),uint64_t{1}<<(sample_batch_kind-1),sample_batch_arguments,12},
  {uint32_t(extract_kind),uint64_t{1}<<(extract_kind-1),extract_arguments,8}
};
constexpr production extract_many_alternatives[]{
  {uint32_t(extract_many_kind),uint64_t{1}<<(extract_many_kind-1),extract_many_one,8},
  {uint32_t(extract_many_kind),uint64_t{1}<<(extract_many_kind-1),extract_many_two,10},
  {uint32_t(extract_many_kind),uint64_t{1}<<(extract_many_kind-1),extract_many_three,12},
  {uint32_t(extract_many_kind),uint64_t{1}<<(extract_many_kind-1),extract_many_four,14}
};
constexpr production rs_context_alternatives[]{
  {uint32_t(object_query::rs_context),uint64_t{1}<<(stats_kind-1),rs_context_arguments,6}
};
constexpr production rs_context_envelopes_alternatives[]{
  {uint32_t(object_query::rs_context_envelopes),uint64_t{1}<<(stats_kind-1),rs_context_envelopes_arguments,12}
};
constexpr production rs_context_optimize_alternatives[]{
  {uint32_t(object_query::rs_context_optimize),uint64_t{1}<<(stats_kind-1),rs_context_optimize_arguments,14}
};
constexpr production rs_spr_descent_alternatives[]{
  {uint32_t(object_query::rs_spr_descent),uint64_t{1}<<(stats_kind-1),rs_spr_descent_arguments,8}
};
// Syntax IDs are local: query17 would collide with sample_batch's kind17.
constexpr uint32_t rs_spr_reuse_syntax_id=200;
constexpr production rs_spr_reuse_alternatives[]{
  {rs_spr_reuse_syntax_id,uint64_t{1}<<(stats_kind-1),rs_spr_reuse_arguments,10}
};
constexpr uint32_t rs_part_syntax_id=201;
constexpr uint32_t rs_spr_begin_syntax_id=243,rs_spr_advance_syntax_id=244,rs_spr_status_syntax_id=245,
  rs_spr_finish_syntax_id=246,rs_spr_drop_syntax_id=247;
constexpr production rs_spr_begin_alternatives[]{
  {rs_spr_begin_syntax_id,uint64_t{1}<<(stats_kind-1),rs_spr_begin_arguments,8}};
constexpr production rs_spr_advance_alternatives[]{
  {rs_spr_advance_syntax_id,uint64_t{1}<<(stats_kind-1),rs_spr_advance_arguments,6}};
constexpr production rs_spr_status_alternatives[]{
  {rs_spr_status_syntax_id,uint64_t{1}<<(stats_kind-1),rs_spr_status_arguments,4}};
constexpr production rs_spr_finish_alternatives[]{
  {rs_spr_finish_syntax_id,uint64_t{1}<<(stats_kind-1),rs_spr_finish_arguments,6}};
constexpr production rs_spr_drop_alternatives[]{
  {rs_spr_drop_syntax_id,uint64_t{1}<<(stats_kind-1),rs_spr_drop_arguments,4}};
constexpr uint32_t rs_descent_begin_syntax_id=248,rs_descent_advance_syntax_id=249,rs_descent_status_syntax_id=250,
  rs_descent_finish_syntax_id=251,rs_descent_drop_syntax_id=252;
constexpr production rs_descent_begin_alternatives[]{
  {rs_descent_begin_syntax_id,uint64_t{1}<<(stats_kind-1),rs_descent_begin_arguments,10}};
constexpr production rs_descent_advance_alternatives[]{
  {rs_descent_advance_syntax_id,uint64_t{1}<<(stats_kind-1),rs_descent_advance_arguments,6}};
constexpr production rs_descent_status_alternatives[]{
  {rs_descent_status_syntax_id,uint64_t{1}<<(stats_kind-1),rs_descent_status_arguments,4}};
constexpr production rs_descent_finish_alternatives[]{
  {rs_descent_finish_syntax_id,uint64_t{1}<<(stats_kind-1),rs_descent_finish_arguments,6}};
constexpr production rs_descent_drop_alternatives[]{
  {rs_descent_drop_syntax_id,uint64_t{1}<<(stats_kind-1),rs_descent_drop_arguments,4}};
constexpr uint32_t rs_chart_begin_syntax_id=253,rs_chart_advance_syntax_id=254,rs_chart_status_syntax_id=255,
  rs_chart_finish_syntax_id=256,rs_chart_drop_syntax_id=257;
constexpr uint32_t rs_chart_begin_parallel_syntax_id=258,rs_chart_advance_parallel_syntax_id=259;
constexpr uint32_t rs_spr_advance_parallel_syntax_id=260,rs_descent_advance_parallel_syntax_id=261;
constexpr production rs_spr_advance_parallel_alternatives[]{
  {rs_spr_advance_parallel_syntax_id,uint64_t{1}<<(stats_kind-1),rs_spr_advance_parallel_arguments,8}};
constexpr production rs_descent_advance_parallel_alternatives[]{
  {rs_descent_advance_parallel_syntax_id,uint64_t{1}<<(stats_kind-1),rs_descent_advance_parallel_arguments,8}};
constexpr production rs_chart_begin_parallel_alternatives[]{
  {rs_chart_begin_parallel_syntax_id,uint64_t{1}<<(stats_kind-1),rs_chart_begin_parallel_arguments,16}};
constexpr production rs_chart_begin_parallel_prefix[]{
  {1,0,rs_chart_begin_parallel_arguments,1}};
constexpr syntax_description rs_chart_begin_parallel_keywords{rs_chart_begin_parallel_prefix,1,false};
constexpr syntax_description rs_chart_begin_parallel_description{rs_chart_begin_parallel_alternatives,1,true};
constexpr production rs_chart_advance_parallel_alternatives[]{
  {rs_chart_advance_parallel_syntax_id,uint64_t{1}<<(stats_kind-1),rs_chart_advance_parallel_arguments,8}};
constexpr production rs_chart_begin_alternatives[]{
  {rs_chart_begin_syntax_id,uint64_t{1}<<(stats_kind-1),rs_chart_begin_arguments,14}};
constexpr production rs_chart_advance_alternatives[]{
  {rs_chart_advance_syntax_id,uint64_t{1}<<(stats_kind-1),rs_chart_advance_arguments,6}};
constexpr production rs_chart_status_alternatives[]{
  {rs_chart_status_syntax_id,uint64_t{1}<<(stats_kind-1),rs_chart_status_arguments,4}};
constexpr production rs_chart_finish_alternatives[]{
  {rs_chart_finish_syntax_id,uint64_t{1}<<(stats_kind-1),rs_chart_finish_arguments,6}};
constexpr production rs_chart_drop_alternatives[]{
  {rs_chart_drop_syntax_id,uint64_t{1}<<(stats_kind-1),rs_chart_drop_arguments,4}};
constexpr production rs_part_alternatives[]{
  {rs_part_syntax_id,uint64_t{1}<<(stats_kind-1),rs_part_arguments,16}
};
constexpr uint32_t rs_part_joint_syntax_id=202,rs_part_bnb_syntax_id=203;
constexpr production rs_part_joint_alternatives[]{
  {rs_part_joint_syntax_id,uint64_t{1}<<(stats_kind-1),rs_part_joint_arguments,12}
};
constexpr production rs_part_bnb_alternatives[]{
  {rs_part_bnb_syntax_id,uint64_t{1}<<(stats_kind-1),rs_part_bnb_arguments,12}
};
constexpr uint32_t rs_part_bnb_cached_syntax_id=204;
constexpr production rs_part_bnb_cached_alternatives[]{
  {rs_part_bnb_cached_syntax_id,uint64_t{1}<<(stats_kind-1),rs_part_bnb_cached_arguments,12}
};
constexpr uint32_t rs_part_bnb_cached_early_syntax_id=205;
constexpr production rs_part_bnb_cached_early_alternatives[]{
  {rs_part_bnb_cached_early_syntax_id,uint64_t{1}<<(stats_kind-1),rs_part_bnb_cached_early_arguments,12}
};
constexpr uint32_t rs_part_joint3_syntax_id=206,rs_part_bnb_cached_early3_syntax_id=207;
constexpr production rs_part_joint3_alternatives[]{
  {rs_part_joint3_syntax_id,uint64_t{1}<<(stats_kind-1),rs_part_joint3_arguments,14}
};
constexpr production rs_part_bnb_cached_early3_alternatives[]{
  {rs_part_bnb_cached_early3_syntax_id,uint64_t{1}<<(stats_kind-1),rs_part_bnb_cached_early3_arguments,14}
};
constexpr uint32_t rs_part_bnb3_syntax_id=208,rs_part_bnb_cached3_syntax_id=209;
constexpr production rs_part_bnb3_alternatives[]{
  {rs_part_bnb3_syntax_id,uint64_t{1}<<(stats_kind-1),rs_part_bnb3_arguments,14}
};
constexpr production rs_part_bnb_cached3_alternatives[]{
  {rs_part_bnb_cached3_syntax_id,uint64_t{1}<<(stats_kind-1),rs_part_bnb_cached3_arguments,14}
};
constexpr uint32_t rs_part_bank_begin_syntax_id=210,rs_part_bank_begin_partitioned_syntax_id=218;
constexpr production rs_part_bank_begin_alternatives[]{
  {rs_part_bank_begin_syntax_id,uint64_t{1}<<(stats_kind-1),rs_part_bank_begin_arguments,8},
  {rs_part_bank_begin_partitioned_syntax_id,uint64_t{1}<<(stats_kind-1),rs_part_bank_begin_partitioned_arguments,10}
};
constexpr uint32_t rs_part_bank_add_syntax_id=211;
constexpr production rs_part_bank_add_alternatives[]{
  {rs_part_bank_add_syntax_id,uint64_t{1}<<(stats_kind-1),rs_part_bank_add_arguments,6}
};
constexpr uint32_t rs_part_bank_round_syntax_id=227,rs_part_bank_round_continue_syntax_id=229;
constexpr production rs_part_bank_round_alternatives[]{
  {rs_part_bank_round_syntax_id,uint64_t{1}<<(stats_kind-1),rs_part_bank_round_arguments,10},
  {rs_part_bank_round_continue_syntax_id,uint64_t{1}<<(stats_kind-1),rs_part_bank_round_continue_arguments,8}
};
constexpr uint32_t rs_sampled_round_syntax_id=228;
constexpr production rs_sampled_round_alternatives[]{
  {rs_sampled_round_syntax_id,uint64_t{1}<<(stats_kind-1),rs_sampled_round_arguments,16}
};
constexpr uint32_t rs_part_bank_add_pair_syntax_id=222;
constexpr production rs_part_bank_add_pair_alternatives[]{
  {rs_part_bank_add_pair_syntax_id,uint64_t{1}<<(stats_kind-1),rs_part_bank_add_pair_arguments,10}
};
constexpr uint32_t rs_part_bank_joint_syntax_id=212,rs_part_bank_pair_syntax_id=219,rs_part_bank_triple_syntax_id=224;
constexpr production rs_part_bank_joint_alternatives[]{
  {rs_part_bank_joint_syntax_id,uint64_t{1}<<(stats_kind-1),rs_part_bank_joint_arguments,6},
  {rs_part_bank_pair_syntax_id,uint64_t{1}<<(stats_kind-1),rs_part_bank_pair_arguments,8},
  {rs_part_bank_triple_syntax_id,uint64_t{1}<<(stats_kind-1),rs_part_bank_triple_arguments,10}
};
constexpr uint32_t rs_part_bank_bnb_syntax_id=213,rs_part_bank_pair_bnb_syntax_id=220,rs_part_bank_triple_bnb_syntax_id=225;
constexpr production rs_part_bank_bnb_alternatives[]{
  {rs_part_bank_bnb_syntax_id,uint64_t{1}<<(stats_kind-1),rs_part_bank_bnb_arguments,6},
  {rs_part_bank_pair_bnb_syntax_id,uint64_t{1}<<(stats_kind-1),rs_part_bank_pair_bnb_arguments,8},
  {rs_part_bank_triple_bnb_syntax_id,uint64_t{1}<<(stats_kind-1),rs_part_bank_triple_bnb_arguments,10}
};
constexpr uint32_t rs_part_bank_global_bnb_syntax_id=226;
constexpr production rs_part_bank_global_bnb_alternatives[]{
  {rs_part_bank_global_bnb_syntax_id,uint64_t{1}<<(stats_kind-1),rs_part_bank_global_bnb_arguments,10}
};
constexpr uint32_t rs_part_bank_bnb_cached_syntax_id=214,rs_part_bank_pair_bnb_cached_syntax_id=221;
constexpr production rs_part_bank_bnb_cached_alternatives[]{
  {rs_part_bank_bnb_cached_syntax_id,uint64_t{1}<<(stats_kind-1),rs_part_bank_bnb_cached_arguments,6},
  {rs_part_bank_pair_bnb_cached_syntax_id,uint64_t{1}<<(stats_kind-1),rs_part_bank_pair_bnb_cached_arguments,8}
};
constexpr uint32_t rs_part_bank_bnb_cached_early_syntax_id=215,rs_part_bank_pair_bnb_cached_early_syntax_id=223;
constexpr production rs_part_bank_bnb_cached_early_alternatives[]{
  {rs_part_bank_bnb_cached_early_syntax_id,uint64_t{1}<<(stats_kind-1),rs_part_bank_bnb_cached_early_arguments,6},
  {rs_part_bank_pair_bnb_cached_early_syntax_id,uint64_t{1}<<(stats_kind-1),rs_part_bank_pair_bnb_cached_early_arguments,8}
};
constexpr uint32_t rs_part_bank_stats_syntax_id=216;
constexpr production rs_part_bank_stats_alternatives[]{
  {rs_part_bank_stats_syntax_id,uint64_t{1}<<(stats_kind-1),rs_part_bank_stats_arguments,4}
};
constexpr uint32_t rs_part_bank_stream_status_syntax_id=242;
constexpr production rs_part_bank_stream_status_alternatives[]{
  {rs_part_bank_stream_status_syntax_id,uint64_t{1}<<(stats_kind-1),rs_part_bank_stream_status_arguments,4}
};
constexpr uint32_t rs_part_bank_retire_syntax_id=217;
constexpr production rs_part_bank_retire_alternatives[]{
  {rs_part_bank_retire_syntax_id,uint64_t{1}<<(stats_kind-1),rs_part_bank_retire_arguments,4}
};
struct expression_operation {
  uint32_t syntax_id;uint64_t kind; syntax_description syntax; char const* signature;
  uint8_t names{2};object_query query{};
  uint8_t capture_base{2},number_word{6},count_word{5};
};
constexpr expression_operation expression_operations[]{
  {uint32_t(sample_kind),sample_kind,{fixed_expression_alternatives,3,true},"expected sample(TREE, DAG, SEED, ID)"},
  {uint32_t(sample_batch_kind),sample_batch_kind,{fixed_expression_alternatives,3,true},"expected sample_batch(PREFIX, DAG, SEED, START, COUNT)"},
  {uint32_t(extract_kind),extract_kind,{fixed_expression_alternatives,3,true},"expected extract(DEST, TREE, NODE)"},
  {uint32_t(extract_many_kind),extract_many_kind,{extract_many_alternatives,4,true},"expected extract_many(PREFIX, TREE, NODE0[, NODE1[, NODE2[, NODE3]]])"},
  {uint32_t(object_query::rs_context),stats_kind,{rs_context_alternatives,1,true},"expected rs_context(FOLD, CUT)",1,object_query::rs_context},
  {uint32_t(object_query::rs_context_envelopes),stats_kind,{rs_context_envelopes_alternatives,1,true},
    "expected rs_context_envelopes(CARRIER, CUT, GRAMMAR, PARTITION, SLOT)",2,object_query::rs_context_envelopes},
  {uint32_t(object_query::rs_context_optimize),stats_kind,{rs_context_optimize_alternatives,1,true},
    "expected rs_context_optimize(DEST, CARRIER, CUT, GRAMMAR, PARTITION, SLOT)",3,object_query::rs_context_optimize,
    3,uint8_t(rf_numeric_word),uint8_t(rf_numeric_count_word)},
  {uint32_t(object_query::rs_spr_descent),stats_kind,{rs_spr_descent_alternatives,1,true},
    "expected rs_spr_descent(DEST, CARRIER, MAX_SWEEPS)",2,object_query::rs_spr_descent},
  {rs_spr_reuse_syntax_id,stats_kind,{rs_spr_reuse_alternatives,1,true},
    "expected rs_spr_descent_reuse(DEST, CARRIER, MAX_SWEEPS, CUT_BATCH)",2,object_query::rs_spr_descent_reuse},
  {rs_spr_begin_syntax_id,stats_kind,{rs_spr_begin_alternatives,1,true},
    "expected rs_spr_begin(SESSION, CARRIER, CUT_BATCH)",2,object_query::rs_spr_begin},
  {rs_spr_advance_syntax_id,stats_kind,{rs_spr_advance_alternatives,1,true},
    "expected rs_spr_advance(SESSION, MAX_BATCHES)",1,object_query::rs_spr_advance},
  {rs_spr_status_syntax_id,stats_kind,{rs_spr_status_alternatives,1,true},
    "expected rs_spr_status(SESSION)",1,object_query::rs_spr_status},
  {rs_spr_finish_syntax_id,stats_kind,{rs_spr_finish_alternatives,1,true},
    "expected rs_spr_finish(DEST, SESSION)",2,object_query::rs_spr_finish},
  {rs_spr_drop_syntax_id,stats_kind,{rs_spr_drop_alternatives,1,true},
    "expected rs_spr_drop(SESSION)",1,object_query::rs_spr_drop},
  {rs_descent_begin_syntax_id,stats_kind,{rs_descent_begin_alternatives,1,true},
    "expected rs_descent_begin(SESSION, CARRIER, CUT_BATCH, MAX_SWEEPS)",2,object_query::rs_descent_begin},
  {rs_descent_advance_syntax_id,stats_kind,{rs_descent_advance_alternatives,1,true},
    "expected rs_descent_advance(SESSION, MAX_BATCHES)",1,object_query::rs_descent_advance},
  {rs_descent_status_syntax_id,stats_kind,{rs_descent_status_alternatives,1,true},
    "expected rs_descent_status(SESSION)",1,object_query::rs_descent_status},
  {rs_descent_finish_syntax_id,stats_kind,{rs_descent_finish_alternatives,1,true},
    "expected rs_descent_finish(SESSION, OUTPUT)",2,object_query::rs_descent_finish},
  {rs_descent_drop_syntax_id,stats_kind,{rs_descent_drop_alternatives,1,true},
    "expected rs_descent_drop(SESSION)",1,object_query::rs_descent_drop},
  {rs_spr_advance_parallel_syntax_id,stats_kind,{rs_spr_advance_parallel_alternatives,1,true},
    "expected rs_spr_advance_parallel(SESSION, MAX_BATCHES, WORKERS)",1,object_query::rs_spr_advance_parallel},
  {rs_descent_advance_parallel_syntax_id,stats_kind,{rs_descent_advance_parallel_alternatives,1,true},
    "expected rs_descent_advance_parallel(SESSION, MAX_BATCHES, WORKERS)",1,object_query::rs_descent_advance_parallel},
  {rs_chart_advance_parallel_syntax_id,stats_kind,{rs_chart_advance_parallel_alternatives,1,true},
    "expected rs_chart_advance_parallel(SESSION, COMPLETED_PREFIX_QUOTA, WORKERS)",1,object_query::rs_chart_advance_parallel},
  {builder_begin_id,stats_kind,{builder_begin_alternatives,1,true},
    "expected rs_chart_builder_begin(BUILDER, BANK, MIN_LEAVES, MAX_LEAVES)",2,object_query::rs_chart_builder_begin},
  {builder_add_id,stats_kind,{builder_add_alternatives,1,true},
    "expected rs_chart_builder_add(BUILDER, DONOR)",2,object_query::rs_chart_builder_add},
  {builder_status_id,stats_kind,{builder_status_alternatives,1,true},
    "expected rs_chart_builder_status(BUILDER)",1,object_query::rs_chart_builder_status},
  {builder_drop_id,stats_kind,{builder_drop_alternatives,1,true},
    "expected rs_chart_builder_drop(BUILDER)",1,object_query::rs_chart_builder_drop},
  {builder_search_id,stats_kind,{builder_search_alternatives,1,true},
    "expected rs_chart_builder_search(SESSION, BUILDER, HARD_PREFIX_CAP, HARD_WITNESS_CAP)",2,object_query::rs_chart_builder_search},
  {rs_locus_spr_syntax_id,stats_kind,{rs_locus_spr_alternatives,2,true},
    "expected rs_locus_spr(DEST, SOURCE, \"ANCHOR_NAME\", ANCHOR_LEAVES, SLOT, MAX_TRIALS[, WORKERS])",2,object_query::rs_locus_spr},
  {rs_locus_search_syntax_id,stats_kind,{rs_locus_search_alternatives,2,true},
    "expected rs_locus_search(DEST, SOURCE, BUILDER, clade(\"NAME\", LEAVES), SLOT, SEED, STARTS[, WORKERS])",3,object_query::rs_locus_search,
    3,uint8_t(sampled_round_numeric_word),uint8_t(sampled_round_count_word)},
  {local_search_begin_id,stats_kind,{local_search_begin_alternatives,2,true},
    "expected rs_locus_search_begin(SESSION, SOURCE, BUILDER, clade(\"NAME\", LEAVES), SLOT, SEED, STARTS[, WORKERS])",3,object_query::rs_locus_search_begin,
    3,uint8_t(sampled_round_numeric_word),uint8_t(sampled_round_count_word)},
  {local_search_advance_id,stats_kind,{local_search_advance_alternatives,1,true},
    "expected rs_locus_search_advance(SESSION, COMPLETE_START_QUOTA)",1,object_query::rs_locus_search_advance},
  {local_search_status_id,stats_kind,{local_search_status_alternatives,1,true},
    "expected rs_locus_search_status(SESSION)",1,object_query::rs_locus_search_status},
  {local_search_finish_id,stats_kind,{local_search_finish_alternatives,1,true},
    "expected rs_locus_search_finish(OUT, SESSION)",2,object_query::rs_locus_search_finish},
  {local_search_drop_id,stats_kind,{local_search_drop_alternatives,1,true},
    "expected rs_locus_search_drop(SESSION)",1,object_query::rs_locus_search_drop},
  {rs_locus_round_syntax_id,stats_kind,{rs_locus_round_alternatives,2,true},
    "expected rs_locus_round(DEST, SOURCE, BUILDER, clade(\"NAME\", LEAVES), SLOT, SEED, STARTS[, WORKERS])",3,object_query::rs_locus_round,
    3,uint8_t(sampled_round_numeric_word),uint8_t(sampled_round_count_word)},
  {rs_locus_round_protected_syntax_id,stats_kind,{rs_locus_round_protected_alternatives,2,true},
    "expected rs_locus_round_protected(DEST, SOURCE, BUILDER, clade(\"NAME\", LEAVES), SLOT, SEED, STARTS[, WORKERS])",3,object_query::rs_locus_round_protected,
    3,uint8_t(sampled_round_numeric_word),uint8_t(sampled_round_count_word)},
  {rs_locus_trajectory_syntax_id,stats_kind,{rs_locus_trajectory_alternatives,2,true},
    "expected rs_locus_trajectory(OUT, BUILDER, SEED, LOCI, STARTS[, WORKERS])",2,object_query::rs_locus_trajectory},
  {rs_part_bank_carrier_syntax_id,stats_kind,{rs_part_bank_carrier_alternatives,1,true},
    "expected rs_part_bank_carrier(OUT, BANK)",2,object_query::rs_part_bank_carrier},
  {rs_chart_begin_syntax_id,stats_kind,{rs_chart_begin_alternatives,1,true},
    "expected rs_chart_begin(SESSION, BANK, MIN_LEAVES, MAX_LEAVES, HARD_PREFIX_CAP, HARD_WITNESS_CAP)",2,object_query::rs_chart_begin},
  {rs_chart_advance_syntax_id,stats_kind,{rs_chart_advance_alternatives,1,true},
    "expected rs_chart_advance(SESSION, COMPLETED_PREFIX_QUOTA)",1,object_query::rs_chart_advance},
  {rs_chart_status_syntax_id,stats_kind,{rs_chart_status_alternatives,1,true},
    "expected rs_chart_status(SESSION)",1,object_query::rs_chart_status},
  {rs_chart_finish_syntax_id,stats_kind,{rs_chart_finish_alternatives,1,true},
    "expected rs_chart_finish(SESSION, OUTPUT)",2,object_query::rs_chart_finish},
  {rs_chart_drop_syntax_id,stats_kind,{rs_chart_drop_alternatives,1,true},
    "expected rs_chart_drop(SESSION)",1,object_query::rs_chart_drop},
  {rs_part_syntax_id,stats_kind,{rs_part_alternatives,1,true},
    "expected rs_part_display(DEST, CARRIER, PART_LEAVES, SOURCE0, SOURCE1, LEFT, RIGHT)",4,object_query::rs_part_display,
    4,uint8_t(part_numeric_word),uint8_t(part_numeric_count_word)},
  {rs_part_joint_syntax_id,stats_kind,{rs_part_joint_alternatives,1,true},
    "expected rs_part_joint(DEST, CARRIER, PART_LEAVES, SOURCE0, SOURCE1)",4,object_query::rs_part_joint,
    4,uint8_t(part_numeric_word),uint8_t(part_numeric_count_word)},
  {rs_part_bnb_syntax_id,stats_kind,{rs_part_bnb_alternatives,1,true},
    "expected rs_part_bnb(DEST, CARRIER, PART_LEAVES, SOURCE0, SOURCE1)",4,object_query::rs_part_bnb,
    4,uint8_t(part_numeric_word),uint8_t(part_numeric_count_word)},
  {rs_part_bnb_cached_syntax_id,stats_kind,{rs_part_bnb_cached_alternatives,1,true},
    "expected rs_part_bnb_cached(DEST, CARRIER, PART_LEAVES, SOURCE0, SOURCE1)",4,object_query::rs_part_bnb_cached,
    4,uint8_t(part_numeric_word),uint8_t(part_numeric_count_word)},
  {rs_part_bnb_cached_early_syntax_id,stats_kind,{rs_part_bnb_cached_early_alternatives,1,true},
    "expected rs_part_bnb_cached_early(DEST, CARRIER, PART_LEAVES, SOURCE0, SOURCE1)",4,object_query::rs_part_bnb_cached_early,
    4,uint8_t(part_numeric_word),uint8_t(part_numeric_count_word)},
  {rs_part_joint3_syntax_id,stats_kind,{rs_part_joint3_alternatives,1,true},
    "expected rs_part_joint3(DEST, CARRIER, PART_LEAVES, SOURCE0, SOURCE1, SOURCE2)",5,object_query::rs_part_joint3,
    5,uint8_t(part3_numeric_word),uint8_t(part_numeric_count_word)},
  {rs_part_bnb_cached_early3_syntax_id,stats_kind,{rs_part_bnb_cached_early3_alternatives,1,true},
    "expected rs_part_bnb_cached_early3(DEST, CARRIER, PART_LEAVES, SOURCE0, SOURCE1, SOURCE2)",5,object_query::rs_part_bnb_cached_early3,
    5,uint8_t(part3_numeric_word),uint8_t(part_numeric_count_word)},
  {rs_part_bnb3_syntax_id,stats_kind,{rs_part_bnb3_alternatives,1,true},
    "expected rs_part_bnb3(DEST, CARRIER, PART_LEAVES, SOURCE0, SOURCE1, SOURCE2)",5,object_query::rs_part_bnb3,
    5,uint8_t(part3_numeric_word),uint8_t(part_numeric_count_word)},
  {rs_part_bnb_cached3_syntax_id,stats_kind,{rs_part_bnb_cached3_alternatives,1,true},
    "expected rs_part_bnb_cached3(DEST, CARRIER, PART_LEAVES, SOURCE0, SOURCE1, SOURCE2)",5,object_query::rs_part_bnb_cached3,
    5,uint8_t(part3_numeric_word),uint8_t(part_numeric_count_word)},
  {rs_part_bank_begin_syntax_id,stats_kind,{rs_part_bank_begin_alternatives,2,true},
    "expected rs_part_bank_begin(BANK, CARRIER, clade(\"FULL_LOGICAL_NAME\", PART_LEAVES))",2,object_query::rs_part_bank_begin},
  {rs_part_bank_add_syntax_id,stats_kind,{rs_part_bank_add_alternatives,1,true},
    "expected rs_part_bank_add(BANK, DONOR)",2,object_query::rs_part_bank_add},
  {rs_part_bank_round_syntax_id,stats_kind,{rs_part_bank_round_alternatives,2,true},
    "expected rs_part_bank_round(DEST, BANK, SEED, DRAWS) or rs_part_bank_round(DEST, BANK, DRAWS)",2,object_query::rs_part_bank_round},
  {rs_sampled_round_syntax_id,stats_kind,{rs_sampled_round_alternatives,1,true},
    "expected rs_sampled_round(DEST, BANK, CARRIER, SEED, DRAWS, MIN_LEAVES, MAX_LEAVES)",3,object_query::rs_sampled_round,
    3,uint8_t(sampled_round_numeric_word),uint8_t(sampled_round_count_word)},
  {rs_part_bank_add_pair_syntax_id,stats_kind,{rs_part_bank_add_pair_alternatives,1,true},
    "expected rs_part_bank_add_pair(BANK, DONOR, PART_LEAVES, \"FULL_LOGICAL_NAME\")",2,object_query::rs_part_bank_add_pair},
  {rs_part_bank_joint_syntax_id,stats_kind,{rs_part_bank_joint_alternatives,3,true},
    "expected rs_part_bank_joint(DEST, BANK)",2,object_query::rs_part_bank_joint},
  {rs_part_bank_bnb_syntax_id,stats_kind,{rs_part_bank_bnb_alternatives,3,true},
    "expected rs_part_bank_bnb(DEST, BANK)",2,object_query::rs_part_bank_bnb},
  {rs_part_bank_global_bnb_syntax_id,stats_kind,{rs_part_bank_global_bnb_alternatives,1,true},
    "expected rs_part_bank_global_bnb(DEST, BANK, clade(\"B_NAME\", B_LEAVES), clade(\"C_NAME\", C_LEAVES))",2,object_query::rs_part_bank_triple_global_bnb},
  {rs_part_bank_bnb_cached_syntax_id,stats_kind,{rs_part_bank_bnb_cached_alternatives,2,true},
    "expected rs_part_bank_bnb_cached(DEST, BANK)",2,object_query::rs_part_bank_bnb_cached},
  {rs_part_bank_bnb_cached_early_syntax_id,stats_kind,{rs_part_bank_bnb_cached_early_alternatives,2,true},
    "expected rs_part_bank_bnb_cached_early(DEST, BANK)",2,object_query::rs_part_bank_bnb_cached_early},
  {rs_part_bank_stats_syntax_id,stats_kind,{rs_part_bank_stats_alternatives,1,true},
    "expected rs_part_bank_stats(BANK)",1,object_query::rs_part_bank_stats},
  {rs_part_bank_retire_syntax_id,stats_kind,{rs_part_bank_retire_alternatives,1,true},
    "expected rs_part_bank_retire(BANK)",1,object_query::rs_part_bank_retire},
  {rs_scaffold_bounds_syntax_id,stats_kind,{rs_scaffold_bounds_alternatives,1,true},
    "expected rs_scaffold_bounds(DEST, BANK, MIN_LEAVES, MAX_LEAVES)",2,object_query::rs_scaffold_bounds},
  {rs_scaffold_optimize_syntax_id,stats_kind,{rs_scaffold_optimize_alternatives,1,true},
    "expected rs_scaffold_optimize(DEST, BANK, MIN_LEAVES, MAX_LEAVES, MAX_EXTRA_WITNESSES)",2,object_query::rs_scaffold_optimize},
  {rs_scaffold_optimize_bnb_syntax_id,stats_kind,{rs_scaffold_optimize_bnb_alternatives,1,true},
    "expected rs_scaffold_optimize_bnb(DEST, BANK, MIN_LEAVES, MAX_LEAVES, MAX_EXTRA_WITNESSES)",2,object_query::rs_scaffold_optimize_bnb},
  {rs_chart_bounds_syntax_id,stats_kind,{rs_chart_bounds_alternatives,1,true},
    "expected rs_chart_bounds(DEST, BANK, MIN_LEAVES, MAX_LEAVES)",2,object_query::rs_chart_bounds},
  {rs_chart_prefix_bounds_syntax_id,stats_kind,{rs_chart_prefix_bounds_alternatives,1,true},
    "expected rs_chart_prefix_bounds(DEST, BANK, MIN_LEAVES, MAX_LEAVES, PREFIX_COUNT, PREFIX_ORDINAL)",2,object_query::rs_chart_prefix_bounds},
  {rs_chart_optimize_syntax_id,stats_kind,{rs_chart_optimize_alternatives,1,true},
    "expected rs_chart_optimize(DEST, BANK, MIN_LEAVES, MAX_LEAVES, MAX_PREFIXES, MAX_EXTRA_WITNESSES)",2,object_query::rs_chart_optimize},
  {rs_part_bank_add_chart_syntax_id,stats_kind,{rs_part_bank_add_chart_alternatives,1,true},
    "expected rs_part_bank_add_chart(BANK, DONOR, MIN_LEAVES, MAX_LEAVES)",2,object_query::rs_part_bank_add_chart},
  {rs_part_bank_stream_begin_syntax_id,stats_kind,{rs_part_bank_stream_begin_alternatives,1,true},
    "expected rs_part_bank_accumulation_begin(BANK, SEED, DRAWS, MIN_LEAVES, MAX_LEAVES)",1,object_query::rs_part_bank_accumulation_begin},
  {rs_part_bank_stream_next_syntax_id,stats_kind,{rs_part_bank_stream_next_alternatives,1,true},
    "expected rs_part_bank_accumulation_next(BANK, MAX_LOCI)",1,object_query::rs_part_bank_accumulation_next},
  {rs_part_bank_stream_status_syntax_id,stats_kind,{rs_part_bank_stream_status_alternatives,1,true},
    "expected rs_part_bank_accumulation_status(BANK)",1,object_query::rs_part_bank_accumulation_status}
};
constexpr production expression_base_prefix[]{
  {uint32_t(sample_kind),0,sample_arguments,1}, {uint32_t(sample_batch_kind),0,sample_batch_arguments,1},
  {uint32_t(extract_kind),0,extract_arguments,1}, {uint32_t(extract_many_kind),0,extract_many_one,1},
  {uint32_t(object_query::rs_context),0,rs_context_arguments,1},
  {uint32_t(object_query::rs_context_envelopes),0,rs_context_envelopes_arguments,1},
  {uint32_t(object_query::rs_context_optimize),0,rs_context_optimize_arguments,1},
  {uint32_t(object_query::rs_spr_descent),0,rs_spr_descent_arguments,1},
  {rs_spr_reuse_syntax_id,0,rs_spr_reuse_arguments,1},
  {rs_scaffold_bounds_syntax_id,0,rs_scaffold_bounds_arguments,1},
  {rs_scaffold_optimize_syntax_id,0,rs_scaffold_optimize_arguments,1},
  {rs_scaffold_optimize_bnb_syntax_id,0,rs_scaffold_optimize_bnb_arguments,1},
  {rs_chart_bounds_syntax_id,0,rs_chart_bounds_arguments,1},
  {rs_chart_prefix_bounds_syntax_id,0,rs_chart_prefix_bounds_arguments,1},
  {rs_chart_optimize_syntax_id,0,rs_chart_optimize_arguments,1},
  {rs_part_bank_add_chart_syntax_id,0,rs_part_bank_add_chart_arguments,1}
};
constexpr production expression_part_prefix[]{
  {rs_part_syntax_id,0,rs_part_arguments,1},
  {rs_part_joint_syntax_id,0,rs_part_joint_arguments,1},{rs_part_bnb_syntax_id,0,rs_part_bnb_arguments,1},
  {rs_part_bnb_cached_syntax_id,0,rs_part_bnb_cached_arguments,1},
  {rs_part_bnb_cached_early_syntax_id,0,rs_part_bnb_cached_early_arguments,1}
};
constexpr production expression_part3_prefix[]{
  {rs_part_joint3_syntax_id,0,rs_part_joint3_arguments,1},
  {rs_part_bnb_cached_early3_syntax_id,0,rs_part_bnb_cached_early3_arguments,1},
  {rs_part_bnb3_syntax_id,0,rs_part_bnb3_arguments,1},
  {rs_part_bnb_cached3_syntax_id,0,rs_part_bnb_cached3_arguments,1}
};
constexpr production expression_bank_prefix[]{
  {rs_part_bank_begin_syntax_id,0,rs_part_bank_begin_arguments,1},
  {rs_part_bank_add_syntax_id,0,rs_part_bank_add_arguments,1},
  {rs_part_bank_round_syntax_id,0,rs_part_bank_round_arguments,1},
  {rs_sampled_round_syntax_id,0,rs_sampled_round_arguments,1},
  {rs_locus_search_syntax_id,0,rs_locus_search_arguments,1},
  {rs_locus_round_syntax_id,0,rs_locus_round_arguments,1},
  {rs_locus_round_protected_syntax_id,0,rs_locus_round_protected_arguments,1},
  {rs_part_bank_add_pair_syntax_id,0,rs_part_bank_add_pair_arguments,1},
  {rs_part_bank_joint_syntax_id,0,rs_part_bank_joint_arguments,1},
  {rs_part_bank_bnb_syntax_id,0,rs_part_bank_bnb_arguments,1},
  {rs_part_bank_global_bnb_syntax_id,0,rs_part_bank_global_bnb_arguments,1},
  {rs_part_bank_bnb_cached_syntax_id,0,rs_part_bank_bnb_cached_arguments,1},
  {rs_part_bank_bnb_cached_early_syntax_id,0,rs_part_bank_bnb_cached_early_arguments,1},
  {rs_part_bank_stats_syntax_id,0,rs_part_bank_stats_arguments,1},
  {rs_part_bank_retire_syntax_id,0,rs_part_bank_retire_arguments,1}
};
constexpr production expression_stream_prefix[]{
  {rs_part_bank_stream_begin_syntax_id,0,rs_part_bank_stream_begin_arguments,1},
  {rs_part_bank_stream_next_syntax_id,0,rs_part_bank_stream_next_arguments,1},
  {rs_part_bank_stream_status_syntax_id,0,rs_part_bank_stream_status_arguments,1}
};
constexpr production expression_spr_session_prefix[]{
  {rs_spr_begin_syntax_id,0,rs_spr_begin_arguments,1},
  {rs_spr_advance_syntax_id,0,rs_spr_advance_arguments,1},
  {rs_spr_status_syntax_id,0,rs_spr_status_arguments,1},
  {rs_spr_finish_syntax_id,0,rs_spr_finish_arguments,1},
  {rs_spr_drop_syntax_id,0,rs_spr_drop_arguments,1},
  {rs_descent_begin_syntax_id,0,rs_descent_begin_arguments,1},
  {rs_descent_advance_syntax_id,0,rs_descent_advance_arguments,1},
  {rs_descent_status_syntax_id,0,rs_descent_status_arguments,1},
  {rs_descent_finish_syntax_id,0,rs_descent_finish_arguments,1},
  {rs_descent_drop_syntax_id,0,rs_descent_drop_arguments,1},
  {rs_chart_begin_syntax_id,0,rs_chart_begin_arguments,1},
  {rs_chart_advance_syntax_id,0,rs_chart_advance_arguments,1},
  {rs_chart_status_syntax_id,0,rs_chart_status_arguments,1},
  {rs_chart_finish_syntax_id,0,rs_chart_finish_arguments,1},
  {rs_chart_drop_syntax_id,0,rs_chart_drop_arguments,1}
};
constexpr production expression_builder_prefix[]{
  {builder_begin_id,0,builder_begin_arguments,1},
  {builder_add_id,0,builder_add_arguments,1},
  {builder_status_id,0,builder_status_arguments,1},
  {builder_drop_id,0,builder_drop_arguments,1},
  {builder_search_id,0,builder_search_arguments,1},
  {rs_locus_spr_syntax_id,0,rs_locus_spr_arguments,1},
};
constexpr production expression_chart_parallel_prefix[]{
  {rs_chart_advance_parallel_syntax_id,0,rs_chart_advance_parallel_arguments,1},
  {rs_spr_advance_parallel_syntax_id,0,rs_spr_advance_parallel_arguments,1},
  {rs_descent_advance_parallel_syntax_id,0,rs_descent_advance_parallel_arguments,1}
};
constexpr production expression_trajectory_prefix[]{
  {rs_locus_trajectory_syntax_id,0,rs_locus_trajectory_arguments,1},
  {rs_part_bank_carrier_syntax_id,0,rs_part_bank_carrier_arguments,1}
};
constexpr production expression_local_search_prefix[]{
  {local_search_begin_id,0,local_search_begin_arguments,1},
  {local_search_advance_id,0,local_search_advance_arguments,1},
  {local_search_status_id,0,local_search_status_arguments,1},
  {local_search_finish_id,0,local_search_finish_arguments,1},
  {local_search_drop_id,0,local_search_drop_arguments,1}
};
// Local authored groups retain the existing per-description matcher limits.
// Selection only routes a keyword; each operation's existing WHOLE grammar still
// owns argument roles, source captures and diagnostics.
constexpr syntax_description expression_keyword_groups[]{
  {expression_base_prefix,sizeof expression_base_prefix/sizeof *expression_base_prefix,false},
  {expression_part_prefix,5,false},
  {expression_part3_prefix,4,false},
  {expression_bank_prefix,sizeof expression_bank_prefix/sizeof *expression_bank_prefix,false},
  {expression_stream_prefix,sizeof expression_stream_prefix/sizeof *expression_stream_prefix,false},
  {expression_spr_session_prefix,sizeof expression_spr_session_prefix/sizeof *expression_spr_session_prefix,false},
  {expression_chart_parallel_prefix,3,false},
  {expression_builder_prefix,sizeof expression_builder_prefix/sizeof *expression_builder_prefix,false},
  {expression_trajectory_prefix,sizeof expression_trajectory_prefix/sizeof *expression_trajectory_prefix,false},
  {expression_local_search_prefix,sizeof expression_local_search_prefix/sizeof *expression_local_search_prefix,false}
};
status select_expression_operation(token_stream const& words,
    const expression_operation*& output) noexcept {
  const expression_operation* selected{};
  bool incomplete{};
  for (const auto& group : expression_keyword_groups) {
    syntax_matches prefix{};
    const auto targeted = match(group,words,0,words.count,prefix);
    if (targeted == status::need_input) { incomplete = true; continue; }
    if (targeted == status::no_match) continue;
    if (targeted != status::matched) return targeted;
    if (prefix.count != 1 || selected) return status::invalid;
    for (const auto& candidate : expression_operations)
      if (candidate.syntax_id == prefix.matches[0].id) { selected = &candidate; break; }
    if (!selected) return status::invalid;
  }
  if (!selected) return incomplete ? status::need_input : status::no_match;
  output = selected;
  return status::matched;
}
constexpr atom spr_keyword{atom_kind::literal,{"spr",3}};
constexpr atom begin_keyword{atom_kind::literal,{"begin",5}};
constexpr atom clades_keyword{atom_kind::literal,{"clades",6}};
constexpr atom merge_clade_keyword{atom_kind::literal,{"merge_clade",11}};
constexpr atom merge_clades_keyword{atom_kind::literal,{"merge_clades",12}};
constexpr atom merge_into_keyword{atom_kind::literal,{"merge_clades_into",17}};
constexpr atom rn0{atom_kind::native_terminal,{}, {},0,0}, rn1{atom_kind::native_terminal,{}, {},0,1},
  rn2{atom_kind::native_terminal,{}, {},0,2}, rn3{atom_kind::native_terminal,{}, {},0,3},
  rn4{atom_kind::native_terminal,{}, {},0,4}, rn5{atom_kind::native_terminal,{}, {},0,5},
  rn6{atom_kind::native_terminal,{}, {},0,6}, rn7{atom_kind::native_terminal,{}, {},0,7};
constexpr atom re0{atom_kind::native_terminal,{}, {},1,0}, re1{atom_kind::native_terminal,{}, {},1,1},
  re2{atom_kind::native_terminal,{}, {},1,2}, re3{atom_kind::native_terminal,{}, {},1,3},
  re4{atom_kind::native_terminal,{}, {},1,4}, re5{atom_kind::native_terminal,{}, {},1,5},
  re6{atom_kind::native_terminal,{}, {},1,6}, re7{atom_kind::native_terminal,{}, {},1,7},
  re_tail{atom_kind::native_terminal,{}, {},1};
constexpr atom part_anchor_keyword{atom_kind::literal,{"clade",5}};
constexpr atom part_anchor_arguments[]{part_anchor_keyword,opening,re0,comma,re1,closing};
constexpr production part_anchor_alternatives[]{{1,0,part_anchor_arguments,6}};
constexpr syntax_description part_anchor_inner{part_anchor_alternatives,1,true};
constexpr atom budgeted_keyword{atom_kind::literal,{"merger_walk_budgeted",20}};
constexpr atom checkpoints_keyword{atom_kind::literal,{"merger_walk_checkpoints",23}};
constexpr atom fanout_keyword{atom_kind::literal,{"merger_walk_fanout",18}};
constexpr atom checkpoints_fanout_keyword{atom_kind::literal,{"merger_walk_checkpoints_fanout",30}};
constexpr atom weighted_keyword{atom_kind::literal,{"merger_walk_weighted",20}};
constexpr atom budget_keyword{atom_kind::literal,{"budget",6}};
constexpr atom search_keyword{atom_kind::literal,{"search",6}};
constexpr atom anneal_keyword{atom_kind::literal,{"anneal",6}};
constexpr atom optimize_keyword{atom_kind::literal,{"merger_optimize",15}};
constexpr atom prepared_subdags_keyword{atom_kind::literal,{"merge_subdags_final_prepared",28}};
constexpr atom prepared_subdags_one[]{prepared_subdags_keyword,opening,rn0,comma,rn1,comma,rn2,comma,re3,closing};
constexpr atom prepared_subdags_two[]{prepared_subdags_keyword,opening,rn0,comma,rn1,comma,rn2,comma,re3,
  comma,rn4,comma,re5,closing};
constexpr atom prepared_subdags_three[]{prepared_subdags_keyword,opening,rn0,comma,rn1,comma,rn2,comma,re3,
  comma,rn4,comma,re5,comma,rn6,comma,re7,closing};
constexpr production prepared_subdags_prefix[]{{uint32_t(merge_subdags_final_prepared_kind),0,prepared_subdags_one,1}};
constexpr syntax_description prepared_subdags_keywords{prepared_subdags_prefix,1,false};
constexpr production prepared_subdags_alternatives[]{
  {1,uint64_t{1}<<(merge_subdags_final_prepared_kind-1),prepared_subdags_one,10},
  {2,uint64_t{1}<<(merge_subdags_final_prepared_kind-1),prepared_subdags_two,14},
  {3,uint64_t{1}<<(merge_subdags_final_prepared_kind-1),prepared_subdags_three,18}
};
constexpr syntax_description prepared_subdags_syntax{prepared_subdags_alternatives,3,true};
constexpr atom sampling_keyword{atom_kind::literal,{"sampling",8}};
constexpr atom rounds_keyword{atom_kind::literal,{"rounds",6}};
constexpr atom execution_keyword{atom_kind::literal,{"execution",9}};
constexpr atom scoring_keyword{atom_kind::literal,{"scoring",7}};
constexpr atom all_profitable_moves{atom_kind::literal,{"all_profitable",14}};
constexpr atom exhaustive_weighted_moves{atom_kind::literal,{"exhaustive_weighted",19}};
constexpr atom reference_weighted_best_moves{atom_kind::literal,{"reference_weighted_best",23}};
constexpr atom minimum_mode{atom_kind::literal,{"minimum",7}};
constexpr atom minimum_uniform_mode{atom_kind::literal,{"minimum_uniform",15}};
constexpr atom all_local_mode{atom_kind::literal,{"all_local",9}};
constexpr atom all_uniform_mode{atom_kind::literal,{"all_uniform",11}};
constexpr atom edge_weight_mode{atom_kind::literal,{"edge_weight",11}};
constexpr atom edge_weight_uniform_mode{atom_kind::literal,{"edge_weight_uniform",19}};
constexpr atom rf_minsum_mode{atom_kind::literal,{"rf_minsum",9}};
constexpr atom rf_minsum_uniform_mode{atom_kind::literal,{"rf_minsum_uniform",17}};
constexpr atom rf_maxsum_mode{atom_kind::literal,{"rf_maxsum",9}};
constexpr atom rf_maxsum_uniform_mode{atom_kind::literal,{"rf_maxsum_uniform",17}};
constexpr atom minimum_ua_free_mode{atom_kind::literal,{"minimum_ua_free",15}};
constexpr atom minimum_ua_free_uniform_mode{atom_kind::literal,{"minimum_ua_free_uniform",23}};
constexpr atom optimize_outer[]{optimize_keyword,opening,rn0,comma,re1,comma,re2,
  comma,re3,comma,re4,comma,re5,closing};
constexpr production optimize_prefix[]{{uint32_t(merger_optimize_kind),0,optimize_outer,1}};
constexpr syntax_description optimize_keywords{optimize_prefix,1,false};
constexpr production optimize_alternatives[]{
  {uint32_t(merger_optimize_kind),uint64_t{1}<<(merger_optimize_kind-1),optimize_outer,14}
};
constexpr syntax_description optimize_outer_syntax{optimize_alternatives,1,true};
constexpr atom optimize_random_keyword{atom_kind::literal,{"merger_optimize_random",22}};
constexpr atom optimize_random_outer[]{optimize_random_keyword,opening,rn0,comma,re1,comma,re2,
  comma,re3,comma,re4,comma,re5,closing};
constexpr atom optimize_random_begin_keyword{atom_kind::literal,{"merger_optimize_random_begin",28}};
constexpr atom optimize_random_begin_outer[]{optimize_random_begin_keyword,opening,rn0,comma,re1,comma,re2,
  comma,re3,comma,re4,comma,re5,closing};
constexpr production optimize_random_prefix[]{
  {uint32_t(merger_optimize_random_kind),0,optimize_random_outer,1},
  {uint32_t(merger_optimize_random_begin_kind),0,optimize_random_begin_outer,1}
};
constexpr syntax_description optimize_random_keywords{optimize_random_prefix,2,false};
constexpr production optimize_random_alternatives[]{
  {uint32_t(merger_optimize_random_kind),uint64_t{1}<<(merger_optimize_random_kind-1),optimize_random_outer,14},
  {uint32_t(merger_optimize_random_begin_kind),uint64_t{1}<<(merger_optimize_random_begin_kind-1),optimize_random_begin_outer,14}
};
constexpr syntax_description optimize_random_outer_syntax{optimize_random_alternatives,2,true};
constexpr atom optimize_begin_keyword{atom_kind::literal,{"merger_optimize_begin",21}};
constexpr atom optimize_step_keyword{atom_kind::literal,{"merger_optimize_step",20}};
constexpr atom optimize_status_keyword{atom_kind::literal,{"merger_optimize_status",22}};
constexpr atom optimize_drift_begin_keyword{atom_kind::literal,{"merger_optimize_drift_begin",27}};
constexpr atom optimize_begin_outer[]{optimize_begin_keyword,opening,rn0,comma,re1,comma,re2,
  comma,re3,comma,re4,comma,re5,closing};
constexpr atom optimize_counted_begin_outer[]{optimize_begin_keyword,opening,rn0,comma,re1,comma,re2,
  comma,re3,comma,re4,comma,re5,comma,re6,closing};
constexpr atom optimize_drift_begin_outer[]{optimize_drift_begin_keyword,opening,rn0,comma,re1,comma,re2,
  comma,re3,comma,re4,comma,re5,comma,re6,closing};
constexpr atom optimize_counted_drift_begin_outer[]{optimize_drift_begin_keyword,opening,rn0,comma,re1,comma,re2,
  comma,re3,comma,re4,comma,re5,comma,re6,comma,re7,closing};
constexpr atom optimize_step_outer[]{optimize_step_keyword,opening,rn0,comma,re1,closing};
constexpr atom optimize_status_outer[]{optimize_status_keyword,opening,rn0,closing};
constexpr production optimize_session_prefix[]{
  {uint32_t(merger_optimize_begin_kind),0,optimize_begin_outer,1},
  {uint32_t(merger_optimize_step_kind),0,optimize_step_outer,1},
  {uint32_t(merger_optimize_status_kind),0,optimize_status_outer,1},
  {uint32_t(merger_optimize_drift_begin_kind),0,optimize_drift_begin_outer,1}
};
constexpr syntax_description optimize_session_keywords{optimize_session_prefix,4,false};
constexpr production optimize_session_alternatives[]{
  {uint32_t(merger_optimize_begin_kind),uint64_t{1}<<(merger_optimize_begin_kind-1),optimize_begin_outer,14},
  {uint32_t(merger_optimize_begin_kind),uint64_t{1}<<(merger_optimize_begin_kind-1),optimize_counted_begin_outer,16},
  {uint32_t(merger_optimize_step_kind),uint64_t{1}<<(merger_optimize_step_kind-1),optimize_step_outer,6},
  {uint32_t(merger_optimize_status_kind),uint64_t{1}<<(merger_optimize_status_kind-1),optimize_status_outer,4}
};
constexpr syntax_description optimize_session_outer{optimize_session_alternatives,4,true};
constexpr production optimize_drift_session_alternatives[]{
  {uint32_t(merger_optimize_drift_begin_kind),uint64_t{1}<<(merger_optimize_drift_begin_kind-1),optimize_drift_begin_outer,16},
  {uint32_t(merger_optimize_drift_begin_kind),uint64_t{1}<<(merger_optimize_drift_begin_kind-1),optimize_counted_drift_begin_outer,18}
};
// Select an authored command family after the keyword match. Its40 and34
// atoms each fit the existing64-atom bound, including counted forms.
constexpr syntax_description optimize_drift_session_outer{optimize_drift_session_alternatives,2,true};
// One common wrapper and twelve literal mode atoms fit the existing64-atom
// budget. Mode recognition is its own authored description; captures/ranges
// of the two numeric expressions keep their original positions.
constexpr atom sampling_mode{atom_kind::token_kind,{},ckit::token_kind::identifier};
constexpr atom sampling_shape[]{sampling_keyword,opening,sampling_mode,comma,re0,comma,re1,closing};
constexpr production optimize_sampling_alternatives[]{{1,0,sampling_shape,8}};
constexpr syntax_description optimize_sampling_inner{optimize_sampling_alternatives,1,true};
constexpr production optimize_sampling_modes[]{
  {1,0,&minimum_mode,1},{2,0,&minimum_uniform_mode,1},
  {3,0,&all_local_mode,1},{4,0,&all_uniform_mode,1},
  {5,0,&edge_weight_mode,1},{6,0,&edge_weight_uniform_mode,1},
  {7,0,&rf_minsum_mode,1},{8,0,&rf_minsum_uniform_mode,1},
  {9,0,&rf_maxsum_mode,1},{10,0,&rf_maxsum_uniform_mode,1},
  {11,0,&minimum_ua_free_mode,1},{12,0,&minimum_ua_free_uniform_mode,1}
};
constexpr syntax_description optimize_sampling_mode_syntax{optimize_sampling_modes,12,true};
constexpr production optimize_move_selectors[]{
  {1,0,&all_profitable_moves,1},{2,0,&exhaustive_weighted_moves,1},
  {3,0,&reference_weighted_best_moves,1}
};
constexpr syntax_description optimize_move_selector{optimize_move_selectors,3,false};
constexpr atom optimize_rounds_tuple[]{re0,comma,re1,comma,re2,comma,re3,comma,re4};
constexpr atom optimize_execution_tuple[]{re0,comma,re1,comma,re2,comma,re3,comma,re4,comma,re5};
constexpr atom optimize_saved_k_tuple[]{re0,comma,re1,comma,re2,comma,re3,comma,re4,comma,re5,comma,re6};
constexpr production optimize_rounds_tuples[]{
  {1,0,optimize_rounds_tuple,9},{2,0,optimize_execution_tuple,11}
};
constexpr syntax_description optimize_rounds_families[]{
  optimize_move_selector,{optimize_rounds_tuples,2,false}
};
// Saved ordinary K follows the entire execution/scoring wrapper. Scoped
// child captures retain the existing parent selector and tuple capture roles.
constexpr production optimize_saved_rounds_tuples[]{
  {1,0,optimize_rounds_tuple,9},{2,0,optimize_execution_tuple,11},{3,0,optimize_saved_k_tuple,13}
};
constexpr syntax_description optimize_saved_rounds_families[]{
  optimize_move_selector,{optimize_saved_rounds_tuples,3,false}
};
constexpr atom rounds_selector{atom_kind::family,{}, {},0,6},rounds_tuple{atom_kind::family,{}, {},1,0};
constexpr atom optimize_rounds[]{rounds_keyword,opening,rounds_tuple,closing};
constexpr atom optimize_selected_rounds[]{rounds_keyword,opening,rounds_selector,comma,rounds_tuple,closing};
constexpr production optimize_rounds_alternatives[]{
  {1,0,optimize_rounds,4},{2,0,optimize_selected_rounds,6}
};
constexpr syntax_description optimize_rounds_inner{optimize_rounds_alternatives,2,true};
constexpr atom execution_shape[]{execution_keyword,opening,re0,comma,re1,comma,re2,comma,re3,closing};
constexpr atom scoring_argument{atom_kind::literal,{"scoring",7},{},0,4};
constexpr atom routing_keyword{atom_kind::literal,{"routing",7}};
constexpr atom routing_argument{atom_kind::literal,{"routing",7},{},0,4};
constexpr atom routing_after_scoring{atom_kind::literal,{"routing",7},{},0,5};
constexpr atom scored_execution_shape[]{execution_keyword,opening,re0,comma,re1,comma,re2,comma,re3,comma,scoring_argument,closing};
constexpr atom routed_execution_shape[]{execution_keyword,opening,re0,comma,re1,comma,re2,comma,re3,comma,routing_argument,closing};
constexpr atom scored_routed_execution_shape[]{execution_keyword,opening,re0,comma,re1,comma,re2,comma,re3,comma,scoring_argument,comma,routing_after_scoring,closing};
constexpr production optimize_execution_alternatives[]{
  {1,0,execution_shape,10},{2,0,scored_execution_shape,12},
  {3,0,routed_execution_shape,12},{4,0,scored_routed_execution_shape,14}
};
constexpr syntax_description optimize_execution_inner{optimize_execution_alternatives,4,true};
constexpr atom scoring_shape[]{scoring_keyword,opening,re0,comma,re1,comma,re2,closing};
constexpr production optimize_scoring_alternatives[]{{1,0,scoring_shape,8}};
constexpr syntax_description optimize_scoring_inner{optimize_scoring_alternatives,1,true};
constexpr atom routing_shape[]{routing_keyword,opening,re0,comma,re1,closing};
constexpr production optimize_routing_alternatives[]{{1,0,routing_shape,6}};
constexpr syntax_description optimize_routing_inner{optimize_routing_alternatives,1,true};
constexpr atom random_keyword{atom_kind::literal,{"random",6}};
constexpr atom random_shape[]{random_keyword,opening,re0,comma,re1,comma,re2,comma,re3,closing};
constexpr production random_alternatives[]{{1,0,random_shape,10}};
constexpr syntax_description optimize_random_inner{random_alternatives,1,true};
constexpr atom drift_keyword{atom_kind::literal,{"drift",5}};
constexpr atom drift_uniform{atom_kind::literal,{"uniform",7}}, drift_weighted{atom_kind::literal,{"weighted",8}};
constexpr atom drift_final{atom_kind::literal,{"final",5}}, drift_checkpoints{atom_kind::literal,{"checkpoints",11}};
constexpr atom drift_walk_only{atom_kind::literal,{"walk_only",9}};
constexpr atom drift_literal{atom_kind::token_kind,{},ckit::token_kind::identifier};
constexpr atom drift_shape[]{drift_keyword,opening,drift_literal,comma,drift_literal,comma,
  re0,comma,re1,comma,re2,comma,re3,comma,re4,comma,re5,closing};
constexpr atom drift_walk_shape[]{drift_keyword,opening,drift_walk_only,comma,drift_literal,comma,drift_literal,comma,
  re0,comma,re1,comma,re2,comma,re3,comma,re4,comma,re5,closing};
constexpr atom drift_fanout_shape[]{drift_keyword,opening,drift_literal,comma,drift_literal,comma,
  re0,comma,re1,comma,re2,comma,re3,comma,re4,comma,re5,comma,re6,closing};
constexpr production optimize_drift_alternatives[]{
  {1,0,drift_shape,18},{2,0,drift_walk_shape,20},{3,0,drift_fanout_shape,20}
};
// The outer58 atoms/captures7 stay bounded; the old six roles keep their indices.
constexpr syntax_description optimize_drift_inner{optimize_drift_alternatives,3,true};
constexpr atom drift_fanout_keyword{atom_kind::literal,{"fanout",6}};
constexpr atom drift_fanout_policy[]{drift_fanout_keyword,opening,re0,comma,re1,comma,re2,comma,re3,closing};
constexpr atom drift_fanout_scan_policy[]{drift_fanout_keyword,opening,re0,comma,re1,comma,re2,comma,re3,comma,re4,closing};
constexpr production optimize_drift_fanout_alternatives[]{{1,0,drift_fanout_policy,10},{2,0,drift_fanout_scan_policy,12}};
constexpr syntax_description optimize_drift_fanout_inner{optimize_drift_fanout_alternatives,2,true};
constexpr atom scan_keyword{atom_kind::literal,{"scan",4}};
constexpr atom scan_all_nodes{atom_kind::literal,{"all_nodes",9}};
constexpr atom scan_sibling_leaves{atom_kind::literal,{"identical_sibling_leaves",24}};
constexpr atom drift_scan_policy[]{scan_keyword,opening,re0,comma,drift_literal,closing};
constexpr production drift_scan_alternatives[]{{1,0,drift_scan_policy,6}};
constexpr syntax_description drift_scan_inner{drift_scan_alternatives,1,true};
constexpr production drift_scan_sources[]{{1,0,&scan_all_nodes,1},{2,0,&scan_sibling_leaves,1}};
constexpr syntax_description drift_scan_sources_syntax{drift_scan_sources,2,true};
constexpr production optimize_drift_selections[]{{1,0,&drift_uniform,1},{2,0,&drift_weighted,1}};
constexpr syntax_description optimize_drift_selection_syntax{optimize_drift_selections,2,true};
constexpr production optimize_drift_emissions[]{{1,0,&drift_final,1},{2,0,&drift_checkpoints,1}};
constexpr syntax_description optimize_drift_emission_syntax{optimize_drift_emissions,2,true};

// The last outer capture is an original RANGE, not acceptance of a nested
// literal. Its independent whole stage runs after six outer NO-FOLD checks.
constexpr atom budgeted_outer[]{budgeted_keyword,opening,rn0,comma,re1,comma,re2,
  comma,re3,comma,re4,comma,re5,comma,re6,comma,re7,closing};
constexpr atom checkpoints_outer[]{checkpoints_keyword,opening,rn0,comma,re1,comma,re2,
  comma,re3,comma,re4,comma,re5,comma,re6,comma,re7,closing};
constexpr atom fanout_outer[]{fanout_keyword,opening,rn0,comma,re1,comma,re2,
  comma,re3,comma,re4,comma,re5,comma,re6,comma,re7,closing};
constexpr production budgeted_outer_alternatives[]{
  {uint32_t(merger_walk_budgeted_kind),uint64_t{1}<<(merger_walk_budgeted_kind-1),budgeted_outer,18},
  {uint32_t(merger_walk_checkpoints_kind),uint64_t{1}<<(merger_walk_checkpoints_kind-1),checkpoints_outer,18},
  {uint32_t(merger_walk_fanout_kind),uint64_t{1}<<(merger_walk_fanout_kind-1),fanout_outer,18}
};
constexpr syntax_description budgeted_outer_syntax{budgeted_outer_alternatives,3,true};
// max_atoms64 is per description: retain the old54 atoms exactly, and put
// the independently authored later commands in a separate bounded36 group.
constexpr atom checkpoints_fanout_outer[]{checkpoints_fanout_keyword,opening,rn0,comma,re1,comma,re2,
  comma,re3,comma,re4,comma,re5,comma,re6,comma,re7,closing};
constexpr atom weighted_outer[]{weighted_keyword,opening,rn0,comma,re1,comma,re2,
  comma,re3,comma,re4,comma,re5,comma,re6,comma,re7,closing};
constexpr production checkpoints_fanout_alternatives[]{
  {uint32_t(merger_walk_checkpoints_fanout_kind),uint64_t{1}<<(merger_walk_checkpoints_fanout_kind-1),checkpoints_fanout_outer,18},
  {uint32_t(merger_walk_weighted_kind),uint64_t{1}<<(merger_walk_weighted_kind-1),weighted_outer,18}
};
constexpr syntax_description checkpoints_fanout_outer_syntax{checkpoints_fanout_alternatives,2,true};
constexpr production budgeted_prefix[]{
  {uint32_t(merger_walk_budgeted_kind),0,budgeted_outer,1},
  {uint32_t(merger_walk_checkpoints_kind),0,checkpoints_outer,1},
  {uint32_t(merger_walk_fanout_kind),0,fanout_outer,1},
  {uint32_t(merger_walk_checkpoints_fanout_kind),0,checkpoints_fanout_outer,1},
  {uint32_t(merger_walk_weighted_kind),0,weighted_outer,1}
};
constexpr syntax_description budgeted_keywords{budgeted_prefix,5,false};
constexpr atom budget_inner[]{budget_keyword,opening,re0,comma,re1,comma,re2,closing};
constexpr production budget_inner_alternatives[]{ {1,0,budget_inner,8} };
constexpr syntax_description budget_inner_syntax{budget_inner_alternatives,1,true};
constexpr atom search_inner[]{search_keyword,opening,re0,comma,re1,comma,re2,comma,re3,closing};
constexpr production search_inner_alternatives[]{ {1,0,search_inner,10} };
constexpr syntax_description search_inner_syntax{search_inner_alternatives,1,true};
constexpr atom anneal_inner[]{anneal_keyword,opening,re0,comma,re1,comma,re2,comma,re3,comma,re4,closing};
constexpr production anneal_inner_alternatives[]{ {1,0,anneal_inner,12} };
constexpr syntax_description anneal_inner_syntax{anneal_inner_alternatives,1,true};
constexpr atom spr_one[]{spr_keyword,opening,rn0,comma,re1,comma,re2,comma,re3,comma,rn4,closing};
constexpr atom spr_two[]{spr_keyword,opening,rn0,comma,re1,comma,re2,comma,re3,comma,rn4,comma,rn5,closing};
constexpr atom spr_three[]{spr_keyword,opening,rn0,comma,re1,comma,re2,comma,re3,comma,rn4,comma,rn5,comma,rn6,closing};
constexpr atom spr_four[]{spr_keyword,opening,rn0,comma,re1,comma,re2,comma,re3,comma,rn4,comma,rn5,comma,rn6,comma,rn7,closing};
constexpr atom begin_all[]{begin_keyword,opening,rn0,comma,rn1,comma,re2,comma,re3,comma,re4,
  comma,re5,comma,re6,comma,re7,comma,re_tail,closing};
// The WHOLE nine-role production certifies arity with eight captures. This
// second described stage captures ALL seven numeric roles, never a ninth slot.
constexpr atom begin_numbers[]{re0,comma,re1,comma,re2,comma,re3,comma,re4,comma,re5,comma,re6,closing};
constexpr production begin_number_capture[]{ {5,0,begin_numbers,14} };
constexpr syntax_description begin_number_syntax{begin_number_capture,1,true};
constexpr atom clades_all[]{clades_keyword,opening,rn0,comma,re1,comma,re2,comma,re3,comma,re4,comma,re5,closing};
constexpr atom merge_clade_all[]{merge_clade_keyword,opening,rn0,comma,rn1,comma,re2,comma,rn3,closing};
constexpr atom clades_one[]{merge_clades_keyword,opening,rn0,comma,rn1,comma,re2,comma,rn3,closing};
constexpr atom clades_two[]{merge_clades_keyword,opening,rn0,comma,rn1,comma,re2,comma,rn3,comma,re4,comma,rn5,closing};
constexpr atom clades_three[]{merge_clades_keyword,opening,rn0,comma,rn1,comma,re2,comma,rn3,comma,re4,comma,rn5,comma,re6,comma,rn7,closing};
constexpr atom into_one[]{merge_into_keyword,opening,rn0,comma,rn1,comma,rn2,comma,re3,comma,rn4,closing};
constexpr atom into_two[]{merge_into_keyword,opening,rn0,comma,rn1,comma,rn2,comma,re3,comma,rn4,comma,re5,comma,rn6,closing};
constexpr production spr_alternatives[]{
  {1,uint64_t{1}<<(spr_kind-1),spr_one,12}, {2,uint64_t{1}<<(spr_kind-1),spr_two,14},
  {3,uint64_t{1}<<(spr_kind-1),spr_three,16}, {4,uint64_t{1}<<(spr_kind-1),spr_four,18}
};
constexpr production fixed_remaining_alternatives[]{
  {5,uint64_t{1}<<(begin_kind-1),begin_all,20},
  {6,uint64_t{1}<<(clades_kind-1),clades_all,14},
  {7,uint64_t{1}<<(merge_clade_kind-1),merge_clade_all,10}
};
constexpr production clades_alternatives[]{
  {8,uint64_t{1}<<(merge_clades_kind-1),clades_one,10},
  {9,uint64_t{1}<<(merge_clades_kind-1),clades_two,14},
  {10,uint64_t{1}<<(merge_clades_kind-1),clades_three,18}
};
constexpr production into_alternatives[]{
  {11,uint64_t{1}<<(merge_clades_into_kind-1),into_one,12},
  {12,uint64_t{1}<<(merge_clades_into_kind-1),into_two,16}
};
struct remaining_operation {
  uint64_t kind; syntax_description syntax; uint8_t number_word, count_word;
  char const* signature; syntax_description const* tail{}; size_t tail_first{};
};
constexpr remaining_operation remaining_operations[]{
  {spr_kind,{spr_alternatives,4,true},11,15,"expected spr(PREFIX, SEED, START, TRIALS, TREE0[, TREE1[, TREE2[, TREE3]]])"},
  {begin_kind,{fixed_remaining_alternatives,3,true},6,5,"expected begin(RUN, TREE, R0, R1, R2, R3, WAVES, TRIALS, SEED)",&begin_number_syntax,6},
  {clades_kind,{fixed_remaining_alternatives,3,true},6,5,"expected clades(TREE, CURSOR, MIN_LEAVES, MAX_LEAVES, SCAN, LIMIT)"},
  {merge_clade_kind,{fixed_remaining_alternatives,3,true},7,no_input,"expected merge_clade(DEST, PARENT, NODE, FRAGMENT)"},
  {merge_clades_kind,{clades_alternatives,3,true},11,15,"expected merge_clades(DEST, PARENT, NODE0, FRAGMENT0[, NODE1, FRAGMENT1[, NODE2, FRAGMENT2]])"},
  {merge_clades_into_kind,{into_alternatives,2,true},11,15,"expected merge_clades_into(DEST, BASE, PARENT, NODE0, FRAGMENT0[, NODE1, FRAGMENT1])"}
};
constexpr production remaining_prefix[]{
  {uint32_t(spr_kind),0,spr_one,1}, {uint32_t(begin_kind),0,begin_all,1},
  {uint32_t(clades_kind),0,clades_all,1}, {uint32_t(merge_clade_kind),0,merge_clade_all,1},
  {uint32_t(merge_clades_kind),0,clades_one,1}, {uint32_t(merge_clades_into_kind),0,into_one,1}
};
constexpr syntax_description remaining_keywords{remaining_prefix,6,false};
constexpr atom merge_keyword{atom_kind::literal, {"merge",5}};
constexpr atom fitch_keyword{atom_kind::literal, {"fitch",5}};
constexpr atom prepared_keyword{atom_kind::literal, {"merge_prepared",14}};
constexpr atom retained_prepared_keyword{atom_kind::literal, {"merger_add_prepared",19}};
constexpr atom merge_one[]{merge_keyword,opening,name,comma,base_name,closing};
constexpr atom merge_two[]{merge_keyword,opening,name,comma,base_name,comma,fragment_name,closing};
constexpr atom merge_three[]{merge_keyword,opening,name,comma,base_name,comma,fragment_name,
  comma,second_fragment_name,closing};
constexpr atom merge_four[]{merge_keyword,opening,name,comma,base_name,comma,fragment_name,
  comma,second_fragment_name,comma,third_fragment_name,closing};
constexpr atom fitch_one[]{fitch_keyword,opening,name,comma,base_name,closing};
constexpr atom fitch_two[]{fitch_keyword,opening,name,comma,base_name,comma,fragment_name,closing};
constexpr atom fitch_three[]{fitch_keyword,opening,name,comma,base_name,comma,fragment_name,
  comma,second_fragment_name,closing};
constexpr atom fitch_four[]{fitch_keyword,opening,name,comma,base_name,comma,fragment_name,
  comma,second_fragment_name,comma,third_fragment_name,closing};
constexpr atom prepared_one[]{prepared_keyword,opening,name,comma,base_name,closing};
constexpr atom prepared_two[]{prepared_keyword,opening,name,comma,base_name,comma,fragment_name,closing};
constexpr atom prepared_three[]{prepared_keyword,opening,name,comma,base_name,comma,fragment_name,
  comma,second_fragment_name,closing};
constexpr atom prepared_four[]{prepared_keyword,opening,name,comma,base_name,comma,fragment_name,
  comma,second_fragment_name,comma,third_fragment_name,closing};
constexpr atom retained_prepared_one[]{retained_prepared_keyword,opening,name,comma,base_name,closing};
constexpr atom retained_prepared_two[]{retained_prepared_keyword,opening,name,comma,base_name,comma,fragment_name,closing};
constexpr atom retained_prepared_three[]{retained_prepared_keyword,opening,name,comma,base_name,comma,fragment_name,
  comma,second_fragment_name,closing};
constexpr atom retained_prepared_four[]{retained_prepared_keyword,opening,name,comma,base_name,comma,fragment_name,
  comma,second_fragment_name,comma,third_fragment_name,closing};
constexpr production merge_alternatives[]{
  {uint32_t(merge_kind),uint64_t{1}<<(merge_kind-1),merge_one,6},
  {uint32_t(merge_kind),uint64_t{1}<<(merge_kind-1),merge_two,8},
  {uint32_t(merge_kind),uint64_t{1}<<(merge_kind-1),merge_three,10},
  {uint32_t(merge_kind),uint64_t{1}<<(merge_kind-1),merge_four,12}
};
constexpr production fitch_alternatives[]{
  {uint32_t(fitch_kind),uint64_t{1}<<(fitch_kind-1),fitch_one,6},
  {uint32_t(fitch_kind),uint64_t{1}<<(fitch_kind-1),fitch_two,8},
  {uint32_t(fitch_kind),uint64_t{1}<<(fitch_kind-1),fitch_three,10},
  {uint32_t(fitch_kind),uint64_t{1}<<(fitch_kind-1),fitch_four,12}
};
constexpr production prepared_alternatives[]{
  {uint32_t(merge_prepared_kind),uint64_t{1}<<(merge_prepared_kind-1),prepared_one,6},
  {uint32_t(merge_prepared_kind),uint64_t{1}<<(merge_prepared_kind-1),prepared_two,8},
  {uint32_t(merge_prepared_kind),uint64_t{1}<<(merge_prepared_kind-1),prepared_three,10},
  {uint32_t(merge_prepared_kind),uint64_t{1}<<(merge_prepared_kind-1),prepared_four,12}
};
constexpr production retained_prepared_alternatives[]{
  {uint32_t(merger_add_prepared_kind),uint64_t{1}<<(merger_add_prepared_kind-1),retained_prepared_one,6},
  {uint32_t(merger_add_prepared_kind),uint64_t{1}<<(merger_add_prepared_kind-1),retained_prepared_two,8},
  {uint32_t(merger_add_prepared_kind),uint64_t{1}<<(merger_add_prepared_kind-1),retained_prepared_three,10},
  {uint32_t(merger_add_prepared_kind),uint64_t{1}<<(merger_add_prepared_kind-1),retained_prepared_four,12}
};
struct named_graph_operation { uint64_t kind; syntax_description syntax; char const* signature; };
// Each whole description has36 atoms, never one over-cap combined table.
constexpr named_graph_operation named_graph_operations[]{
  {merge_kind,{merge_alternatives,4,true},"expected merge(OUT, INPUT0[, INPUT1[, INPUT2[, INPUT3]]])"},
  {fitch_kind,{fitch_alternatives,4,true},"expected fitch(PREFIX, TREE0[, TREE1[, TREE2[, TREE3]]])"},
  {merge_prepared_kind,{prepared_alternatives,4,true},"expected merge_prepared(OUT, INPUT0[, INPUT1[, INPUT2[, INPUT3]]])"},
  {merger_add_prepared_kind,{retained_prepared_alternatives,4,true},"expected merger_add_prepared(M, INPUT0[, INPUT1[, INPUT2[, INPUT3]]])"}
};
constexpr production named_graph_prefix[]{
  {uint32_t(merge_kind),0,merge_one,1}, {uint32_t(fitch_kind),0,fitch_one,1},
  {uint32_t(merge_prepared_kind),0,prepared_one,1},
  {uint32_t(merger_add_prepared_kind),0,retained_prepared_one,1}
};
constexpr syntax_description named_graph_keywords{named_graph_prefix,4,false};
constexpr atom role4{atom_kind::native_terminal,{}, {},0,4};
constexpr atom diagnostic_keyword{atom_kind::native_terminal,{}, {},0};
// The selected keyword is already certified above. These ERROR-ONLY probes
// describe2..5 roles; they cannot emit a fact or recognize a valid source.
constexpr atom names_bad2[]{diagnostic_keyword,opening,role0,comma,role1,closing};
constexpr atom names_bad3[]{diagnostic_keyword,opening,role0,comma,role1,comma,role2,closing};
constexpr atom names_bad4[]{diagnostic_keyword,opening,role0,comma,role1,comma,role2,comma,role3,closing};
constexpr atom names_bad5[]{diagnostic_keyword,opening,role0,comma,role1,comma,role2,
  comma,role3,comma,role4,closing};
constexpr production names_probes[]{
  {2,0,names_bad2,6}, {3,0,names_bad3,8}, {4,0,names_bad4,10}, {5,0,names_bad5,12}
};
constexpr syntax_description names_diagnostics{names_probes,4,true};
constexpr atom edge_literal{atom_kind::token_kind, {}, ckit::token_kind::integer, 0, 3};
constexpr atom first_selected_edge{atom_kind::token_kind, {}, ckit::token_kind::integer, 0, 5};
constexpr atom second_selected_edge{atom_kind::token_kind, {}, ckit::token_kind::integer, 0, 6};
constexpr atom third_selected_edge{atom_kind::token_kind, {}, ckit::token_kind::integer, 0, 7};
constexpr atom stage_edge_literal{atom_kind::token_kind, {}, ckit::token_kind::integer, 0, 2};
constexpr atom minimum_seed{atom_kind::token_kind, {}, ckit::token_kind::integer, 0, 2};
constexpr atom minimum_start{atom_kind::token_kind, {}, ckit::token_kind::integer, 0, 3};
constexpr atom minimum_count{atom_kind::token_kind, {}, ckit::token_kind::integer, 0, 4};
constexpr atom minimum_spr_seed{atom_kind::token_kind, {}, ckit::token_kind::integer, 0, 3};
constexpr atom minimum_spr_start{atom_kind::token_kind, {}, ckit::token_kind::integer, 0, 4};
constexpr atom minimum_spr_count{atom_kind::token_kind, {}, ckit::token_kind::integer, 0, 5};
constexpr atom minimum_spr_trials{atom_kind::token_kind, {}, ckit::token_kind::integer, 0, 6};
constexpr atom minimum_best_start{atom_kind::token_kind, {}, ckit::token_kind::integer, 0, 3};
constexpr atom minimum_best_count{atom_kind::token_kind, {}, ckit::token_kind::integer, 0, 4};
constexpr atom minimum_best_radius{atom_kind::token_kind, {}, ckit::token_kind::integer, 0, 5};
constexpr atom minimum_best_pair_cap{atom_kind::token_kind, {}, ckit::token_kind::integer, 0, 6};
constexpr atom minimum_descent_epochs{atom_kind::token_kind, {}, ckit::token_kind::integer, 0, 7};
constexpr atom feedback_count{atom_kind::token_kind, {}, ckit::token_kind::integer, 0, 3};
constexpr atom feedback_radius{atom_kind::token_kind, {}, ckit::token_kind::integer, 0, 4};
constexpr atom feedback_pair_cap{atom_kind::token_kind, {}, ckit::token_kind::integer, 0, 5};
constexpr atom feedback_epochs{atom_kind::token_kind, {}, ckit::token_kind::integer, 0, 6};
constexpr atom feedback_rounds{atom_kind::token_kind, {}, ckit::token_kind::integer, 0, 7};
constexpr atom collect_moves{atom_kind::token_kind, {}, ckit::token_kind::integer, 0, 6};
constexpr atom merger_collect_seed{atom_kind::token_kind, {}, ckit::token_kind::integer, 0, 1};
constexpr atom walk_steps{atom_kind::token_kind, {}, ckit::token_kind::integer, 0, 7};
constexpr atom fragment_production[]{fragment_keyword, opening, name, comma,
                                    base_name, comma, fragment_name, closing};
constexpr atom fragments_one_production[]{fragments_keyword, opening, name,
  comma, base_name, comma, fragment_name, closing};
constexpr atom fragments_two_production[]{fragments_keyword, opening, name,
  comma, base_name, comma, fragment_name, comma, second_fragment_name, closing};
constexpr atom fragments_three_production[]{fragments_keyword, opening, name,
  comma, base_name, comma, fragment_name, comma, second_fragment_name,
  comma, third_fragment_name, closing};
constexpr atom final_one_production[]{final_keyword, opening, name,
  comma, base_name, comma, fragment_name, closing};
constexpr atom final_two_production[]{final_keyword, opening, name,
  comma, base_name, comma, fragment_name, comma, second_fragment_name, closing};
constexpr atom final_three_production[]{final_keyword, opening, name,
  comma, base_name, comma, fragment_name, comma, second_fragment_name,
  comma, third_fragment_name, closing};
constexpr atom subdag_production[]{subdag_keyword, opening, name, comma,
  base_name, comma, fragment_name, comma, edge_literal, closing};
constexpr atom subdags_one_production[]{subdags_final_keyword, opening, name, comma,
  base_name, comma, fragment_name, comma, first_selected_edge, closing};
constexpr atom subdags_two_production[]{subdags_final_keyword, opening, name, comma,
  base_name, comma, fragment_name, comma, first_selected_edge, comma,
  second_fragment_name, comma, second_selected_edge, closing};
constexpr atom subdags_three_production[]{subdags_final_keyword, opening, name, comma,
  base_name, comma, fragment_name, comma, first_selected_edge, comma,
  second_fragment_name, comma, second_selected_edge, comma,
  third_fragment_name, comma, third_selected_edge, closing};
constexpr atom merger_begin_production[]{merger_begin_keyword, opening, name, comma, base_name, closing};
constexpr atom merger_stage_production[]{merger_stage_keyword, opening, name, comma,
  base_name, comma, stage_edge_literal, closing};
constexpr atom merger_publish_production[]{merger_publish_keyword, opening, name, comma, base_name, closing};
constexpr atom merger_retire_production[]{merger_retire_keyword, opening, name, closing};
constexpr atom merger_prepared_production[]{merger_prepared_keyword, opening, name, comma, base_name, closing};
constexpr atom merger_add_production[]{merger_add_keyword, opening, name, comma, base_name, closing};
constexpr atom merger_stage_fragment_production[]{merger_stage_fragment_keyword, opening, name, comma, base_name, closing};
constexpr atom sample_min_many_production[]{sample_min_many_keyword, opening, name, comma,
  base_name, comma, minimum_seed, comma, minimum_start, comma, minimum_count, closing};
constexpr atom sample_max_many_production[]{sample_max_many_keyword, opening, name, comma,
  base_name, comma, minimum_seed, comma, minimum_start, comma, minimum_count, closing};
constexpr atom sample_rf_min_production[]{sample_rf_min_keyword,opening,name,comma,base_name,comma,
  rf_reference_name,comma,rf_seed,comma,rf_start,comma,rf_count,closing};
constexpr atom sample_rf_max_production[]{sample_rf_max_keyword,opening,name,comma,base_name,comma,
  rf_reference_name,comma,rf_seed,comma,rf_start,comma,rf_count,closing};
constexpr atom sample_diverse_production[]{sample_diverse_keyword,opening,name,comma,base_name,comma,
  minimum_seed,comma,minimum_start,comma,diverse_pool,comma,diverse_count,closing};
constexpr atom sample_diverse_keep_production[]{sample_diverse_keyword,opening,name,comma,base_name,comma,
  minimum_seed,comma,minimum_start,comma,diverse_pool,comma,diverse_count,comma,diverse_keep,closing};
constexpr atom spr_min_many_production[]{spr_min_many_keyword, opening, name, comma,
  base_name, comma, minimum_seed, comma, minimum_spr_seed, comma, minimum_spr_start,
  comma, minimum_spr_count, comma, minimum_spr_trials, closing};
constexpr atom spr_min_best_many_production[]{spr_min_best_many_keyword, opening, name, comma,
  base_name, comma, minimum_seed, comma, minimum_best_start, comma, minimum_best_count,
  comma, minimum_best_radius, comma, minimum_best_pair_cap, closing};
constexpr atom spr_min_descent_many_production[]{spr_min_descent_many_keyword, opening, name, comma,
  base_name, comma, minimum_seed, comma, minimum_best_start, comma, minimum_best_count,
  comma, minimum_best_radius, comma, minimum_best_pair_cap, comma, minimum_descent_epochs, closing};
constexpr atom spr_min_feedback_production[]{spr_min_feedback_keyword, opening, name, comma,
  base_name, comma, minimum_seed, comma, feedback_count, comma, feedback_radius,
  comma, feedback_pair_cap, comma, feedback_epochs, comma, feedback_rounds, closing};
constexpr atom spr_min_collect_production[]{spr_min_collect_keyword, opening, name, comma,
  base_name, comma, minimum_seed, comma, feedback_count, comma, feedback_radius,
  comma, feedback_pair_cap, comma, collect_moves, comma, feedback_rounds, closing};
constexpr atom merger_collect_production[]{merger_collect_keyword, opening, name, comma,
  merger_collect_seed, comma, minimum_seed, comma, feedback_count, comma,
  feedback_radius, comma, feedback_pair_cap, comma, collect_moves, closing};
constexpr atom merger_collect_neutral_production[]{merger_collect_neutral_keyword, opening, name, comma,
  merger_collect_seed, comma, minimum_seed, comma, feedback_count, comma,
  feedback_radius, comma, feedback_pair_cap, comma, collect_moves, closing};
constexpr atom merger_walk_neutral_production[]{merger_walk_neutral_keyword, opening, name, comma,
  merger_collect_seed, comma, minimum_seed, comma, feedback_count, comma,
  feedback_radius, comma, feedback_pair_cap, comma, collect_moves, comma, walk_steps, closing};
// One identifier plus five original argument ranges. The role leaf checks
// only whole roles; numeric syntax/folding is independently staged later.
constexpr atom merger_collect_all_production[]{merger_collect_all_keyword, opening, rn0, comma,
  re1, comma, re2, comma, re3, comma, re4, comma, re5, closing};
constexpr atom merger_collect_all_rounds_production[]{merger_collect_all_rounds_keyword, opening, rn0, comma,
  re1, comma, re2, comma, re3, comma, re4, comma, re5, comma, re6, comma, re7, closing};
constexpr atom merger_trimmed_keyword{atom_kind::literal,{"merger_publish_trimmed",22}};
constexpr atom trim_max_keyword{atom_kind::literal,{"trim_max",8}};
constexpr atom trim_max_production[]{trim_max_keyword,opening,rn0,comma,rn1,closing};
constexpr atom trim_rf_min_keyword{atom_kind::literal,{"trim_rf_min",11}};
constexpr atom trim_rf_max_keyword{atom_kind::literal,{"trim_rf_max",11}};
constexpr atom edge_penalties_keyword{atom_kind::literal,{"edge_penalties",14}};
constexpr atom penalty_graph_keyword{atom_kind::literal,{"penalty_graph",13}};
constexpr atom edge_penalties_production[]{edge_penalties_keyword,opening,rn0,closing};
constexpr atom penalty_graph_production[]{penalty_graph_keyword,opening,rn0,comma,rn1,closing};
constexpr atom score_histogram_keyword{atom_kind::literal,{"score_histogram",15}};
constexpr atom score_histogram_production[]{score_histogram_keyword,opening,rn0,comma,re1,comma,re2,closing};
constexpr atom spr_checkpoint_keyword{atom_kind::literal,{"spr_checkpoint",14}};
constexpr atom spr_checkpoint_production[]{spr_checkpoint_keyword,opening,rn0,comma,rn1,comma,re2,comma,re3,comma,re4,comma,re5,closing};
constexpr atom spr_checkpoint_cached_production[]{spr_checkpoint_keyword,opening,rn0,comma,rn1,comma,re2,comma,re3,comma,re4,comma,re5,comma,re6,closing};
constexpr atom spr_checkpoint_budget_production[]{spr_checkpoint_keyword,opening,rn0,comma,rn1,comma,re2,comma,re3,comma,re4,comma,re5,comma,re6,comma,re7,closing};
constexpr atom spr_checkpoint_grouped_production[]{spr_checkpoint_keyword,opening,rn0,comma,rn1,comma,re2,comma,re3,closing};
constexpr atom checkpoint_scan_keyword{atom_kind::literal,{"scan",4}};
constexpr atom checkpoint_retain_keyword{atom_kind::literal,{"retain",6}};
constexpr atom checkpoint_scan_production[]{checkpoint_scan_keyword,opening,re0,comma,re1,comma,re2,comma,re3,closing};
constexpr atom checkpoint_retain_production[]{checkpoint_retain_keyword,opening,re0,comma,re1,closing};
constexpr atom checkpoint_retain_budget_production[]{checkpoint_retain_keyword,opening,re0,comma,re1,comma,re2,closing};
constexpr production checkpoint_scan_alternatives[]{{1,1,checkpoint_scan_production,10}};
constexpr production checkpoint_retain_alternatives[]{{1,1,checkpoint_retain_production,6},{2,1,checkpoint_retain_budget_production,8}};
constexpr syntax_description checkpoint_scan_syntax{checkpoint_scan_alternatives,1,true};
constexpr syntax_description checkpoint_retain_syntax{checkpoint_retain_alternatives,2,true};
constexpr atom trim_rf_min_production[]{trim_rf_min_keyword,opening,rn0,comma,rn1,comma,rn2,closing};
constexpr atom trim_rf_max_production[]{trim_rf_max_keyword,opening,rn0,comma,rn1,comma,rn2,closing};
constexpr atom merger_trimmed_production[]{merger_trimmed_keyword,opening,rn0,comma,rn1,comma,re2,closing};
constexpr production fragment_alternatives[]{
  {uint32_t(merge_fragment_kind), uint64_t{1} << (merge_fragment_kind - 1),
   fragment_production, 8}
};
constexpr production fragments_alternatives[]{
  {uint32_t(merge_fragments_kind), uint64_t{1} << (merge_fragments_kind - 1),
   fragments_one_production, 8},
  {uint32_t(merge_fragments_kind), uint64_t{1} << (merge_fragments_kind - 1),
   fragments_two_production, 10},
  {uint32_t(merge_fragments_kind), uint64_t{1} << (merge_fragments_kind - 1),
   fragments_three_production, 12}
};
constexpr production final_alternatives[]{
  {uint32_t(merge_fragments_final_kind), uint64_t{1} << (merge_fragments_final_kind - 1),
   final_one_production, 8},
  {uint32_t(merge_fragments_final_kind), uint64_t{1} << (merge_fragments_final_kind - 1),
   final_two_production, 10},
  {uint32_t(merge_fragments_final_kind), uint64_t{1} << (merge_fragments_final_kind - 1),
   final_three_production, 12}
};
constexpr production subdag_alternatives[]{
  {uint32_t(merge_subdag_kind), uint64_t{1} << (merge_subdag_kind - 1),
   subdag_production, 10}
};
constexpr production subdags_final_alternatives[]{
  {uint32_t(merge_subdags_final_kind), uint64_t{1} << (merge_subdags_final_kind - 1),
   subdags_one_production, 10},
  {uint32_t(merge_subdags_final_kind), uint64_t{1} << (merge_subdags_final_kind - 1),
   subdags_two_production, 14},
  {uint32_t(merge_subdags_final_kind), uint64_t{1} << (merge_subdags_final_kind - 1),
   subdags_three_production, 18}
};
constexpr production merger_begin_alternatives[]{
  {uint32_t(merger_begin_kind), uint64_t{1} << (merger_begin_kind - 1), merger_begin_production, 6}
};
constexpr production merger_stage_alternatives[]{
  {uint32_t(merger_stage_kind), uint64_t{1} << (merger_stage_kind - 1), merger_stage_production, 8}
};
constexpr production merger_publish_alternatives[]{
  {uint32_t(merger_publish_kind), uint64_t{1} << (merger_publish_kind - 1), merger_publish_production, 6}
};
constexpr production merger_retire_alternatives[]{
  {uint32_t(merger_retire_kind), uint64_t{1} << (merger_retire_kind - 1), merger_retire_production, 4}
};
constexpr production merger_prepared_alternatives[]{
  {uint32_t(merger_publish_prepared_kind), uint64_t{1} << (merger_publish_prepared_kind - 1), merger_prepared_production, 6}
};
constexpr production merger_add_alternatives[]{
  {uint32_t(merger_add_kind), uint64_t{1} << (merger_add_kind - 1), merger_add_production, 6}
};
constexpr production merger_stage_fragment_alternatives[]{
  {uint32_t(merger_stage_fragment_kind), uint64_t{1} << (merger_stage_fragment_kind - 1), merger_stage_fragment_production, 6}
};
constexpr production sample_min_many_alternatives[]{
  {uint32_t(sample_min_many_kind), uint64_t{1} << (sample_min_many_kind - 1), sample_min_many_production, 12},
  {uint32_t(sample_min_many_kind) | 0x10000u, uint64_t{1} << (sample_min_many_kind - 1), sample_max_many_production, 12},
  {uint32_t(sample_min_many_kind) | 0x20000u, uint64_t{1} << (sample_min_many_kind - 1), sample_rf_min_production, 14},
  {uint32_t(sample_min_many_kind) | 0x30000u, uint64_t{1} << (sample_min_many_kind - 1), sample_rf_max_production, 14}
};
constexpr production spr_min_many_alternatives[]{
  {uint32_t(spr_min_many_kind), uint64_t{1} << (spr_min_many_kind - 1), spr_min_many_production, 16}
};
constexpr production spr_min_best_many_alternatives[]{
  {uint32_t(spr_min_best_many_kind), uint64_t{1} << (spr_min_best_many_kind - 1), spr_min_best_many_production, 16}
};
constexpr production spr_min_descent_many_alternatives[]{
  {uint32_t(spr_min_descent_many_kind), uint64_t{1} << (spr_min_descent_many_kind - 1), spr_min_descent_many_production, 18}
};
constexpr production spr_min_feedback_alternatives[]{
  {uint32_t(spr_min_feedback_kind), uint64_t{1} << (spr_min_feedback_kind - 1), spr_min_feedback_production, 18}
};
constexpr production spr_min_collect_alternatives[]{
  {uint32_t(spr_min_collect_kind), uint64_t{1} << (spr_min_collect_kind - 1), spr_min_collect_production, 18}
};
constexpr production merger_collect_alternatives[]{
  {uint32_t(merger_collect_kind), uint64_t{1} << (merger_collect_kind - 1), merger_collect_production, 16}
};
constexpr production merger_collect_neutral_alternatives[]{
  {uint32_t(merger_collect_neutral_kind), uint64_t{1} << (merger_collect_neutral_kind - 1), merger_collect_neutral_production, 16}
};
constexpr production merger_walk_neutral_alternatives[]{
  {uint32_t(merger_walk_neutral_kind), uint64_t{1} << (merger_walk_neutral_kind - 1), merger_walk_neutral_production, 18}
};
constexpr production merger_collect_all_alternatives[]{
  {uint32_t(merger_collect_all_kind), uint64_t{1} << (merger_collect_all_kind - 1), merger_collect_all_production, 14}
};
constexpr production merger_collect_all_rounds_alternatives[]{
  {uint32_t(merger_collect_all_rounds_kind), uint64_t{1} << (merger_collect_all_rounds_kind - 1), merger_collect_all_rounds_production, 18}
};
constexpr production merger_trimmed_alternatives[]{
  {uint32_t(merger_publish_trimmed_kind),uint64_t{1} << (merger_publish_trimmed_kind-1),merger_trimmed_production,8},
  {uint32_t(merger_publish_trimmed_kind) | 0x10000u,uint64_t{1} << (merger_publish_trimmed_kind-1),trim_max_production,6},
  {uint32_t(merger_publish_trimmed_kind) | 0x20000u,uint64_t{1} << (merger_publish_trimmed_kind-1),trim_rf_min_production,8},
  {uint32_t(merger_publish_trimmed_kind) | 0x30000u,uint64_t{1} << (merger_publish_trimmed_kind-1),trim_rf_max_production,8},
  {uint32_t(merger_publish_trimmed_kind) | 0x40000u,uint64_t{1} << (merger_publish_trimmed_kind-1),edge_penalties_production,4},
  {uint32_t(merger_publish_trimmed_kind) | 0x50000u,uint64_t{1} << (merger_publish_trimmed_kind-1),penalty_graph_production,6}
};
constexpr production score_histogram_alternatives[]{
  {uint32_t(merger_publish_trimmed_kind)|0x60000u,uint64_t{1}<<(merger_publish_trimmed_kind-1),score_histogram_production,8}
};
constexpr production spr_checkpoint_alternatives[]{
  {uint32_t(merger_publish_trimmed_kind)|0x70000u,uint64_t{1}<<(merger_publish_trimmed_kind-1),spr_checkpoint_production,14},
  {uint32_t(merger_publish_trimmed_kind)|0x70000u,uint64_t{1}<<(merger_publish_trimmed_kind-1),spr_checkpoint_cached_production,16},
  {uint32_t(merger_publish_trimmed_kind)|0x70000u,uint64_t{1}<<(merger_publish_trimmed_kind-1),spr_checkpoint_budget_production,18},
  {uint32_t(merger_publish_trimmed_kind)|0x80000u,uint64_t{1}<<(merger_publish_trimmed_kind-1),spr_checkpoint_grouped_production,10}
};
constexpr production sample_diverse_alternatives[]{
  {uint32_t(sample_min_many_kind)|0x40000u,uint64_t{1}<<(sample_min_many_kind-1),sample_diverse_production,14},
  {uint32_t(sample_min_many_kind)|0x40000u,uint64_t{1}<<(sample_min_many_kind-1),sample_diverse_keep_production,16}
};
struct resident_operation {
  uint32_t kind;
  syntax_description syntax;
  char const* signature;
  uint8_t name_captures{5}, edge_capture{no_capture}, edge_captures{1};
  uint16_t prefix_variant{};
};
// Each operation's whole description is independently bounded (at most42 atoms).
// Keyword matching routes only to grammar data; it never parses arguments or
// chooses an arity. Do not grow the shared atom cap for unrelated operations.
constexpr resident_operation resident_operations[]{
  {uint32_t(sample_min_many_kind),{sample_diverse_alternatives,2,true},
   "expected sample_diverse_many(PREFIX,SOURCE,SEED,START,POOL,COUNT[,KEEP]); numeric arguments must be decimal uint64 literals",2,2,5,4},
  {uint32_t(merge_fragment_kind), {fragment_alternatives, 1, true},
   "expected merge_fragment(DEST, BASE, FRAGMENT)"},
  {uint32_t(merge_fragments_kind), {fragments_alternatives, 3, true},
   "expected merge_fragments(DEST, BASE, FRAGMENT0[, FRAGMENT1[, FRAGMENT2]])"},
  {uint32_t(merge_fragments_final_kind), {final_alternatives, 3, true},
   "expected merge_fragments_final(DEST, BASE, FRAGMENT0[, FRAGMENT1[, FRAGMENT2]])"},
  {uint32_t(merge_subdag_kind), {subdag_alternatives, 1, true},
   "expected merge_subdag(DEST, BASE, DONOR, SOURCE_EDGE); SOURCE_EDGE must be one decimal uint64 literal", 3, 3},
  {uint32_t(merge_subdags_final_kind), {subdags_final_alternatives, 3, true},
   "expected merge_subdags_final(DEST, BASE, DONOR0, EDGE0[, DONOR1, EDGE1[, DONOR2, EDGE2]]); each EDGE must be one decimal uint64 literal", 5, 5, 3},
  {uint32_t(merger_begin_kind), {merger_begin_alternatives, 1, true},
   "expected merger_begin(BUILDER, BASE)", 2},
  {uint32_t(merger_stage_kind), {merger_stage_alternatives, 1, true},
   "expected merger_stage(BUILDER, DONOR, EDGE); EDGE must be one decimal uint64 literal", 2, 2},
  {uint32_t(merger_publish_kind), {merger_publish_alternatives, 1, true},
   "expected merger_publish(DEST, BUILDER)", 2},
  {uint32_t(merger_retire_kind), {merger_retire_alternatives, 1, true},
   "expected merger_retire(BUILDER)", 1},
  {uint32_t(merger_publish_prepared_kind), {merger_prepared_alternatives, 1, true},
   "expected merger_publish_prepared(DEST, BUILDER)", 2},
  {uint32_t(merger_add_kind), {merger_add_alternatives, 1, true},
   "expected merger_add(BUILDER, SOURCE)", 2},
  {uint32_t(merger_stage_fragment_kind), {merger_stage_fragment_alternatives, 1, true},
   "expected merger_stage_fragment(BUILDER, SOURCE)", 2},
  {uint32_t(sample_min_many_kind), {sample_min_many_alternatives, 4, true},
   "expected sample_min_many(PREFIX, SOURCE, SEED, START, COUNT), sample_max_many(...) or sample_rf_min_many/sample_rf_max_many(PREFIX,SOURCE,REFERENCE,SEED,START,COUNT); numeric arguments must be single decimal uint64 literals", 2, 2, 3},
  {uint32_t(spr_min_many_kind), {spr_min_many_alternatives, 1, true},
   "expected spr_min_many(PREFIX, SOURCE, SAMPLE_SEED, SPR_SEED, START, COUNT, TRIALS); numeric arguments must be single decimal uint64 literals", 2, 2, 5},
  {uint32_t(spr_min_best_many_kind), {spr_min_best_many_alternatives, 1, true},
   "expected spr_min_best_many(PREFIX, SOURCE, SAMPLE_SEED, START, COUNT, RADIUS, PAIR_CAP); numeric arguments must be single decimal uint64 literals", 2, 2, 5},
  {uint32_t(spr_min_descent_many_kind), {spr_min_descent_many_alternatives, 1, true},
   "expected spr_min_descent_many(PREFIX, SOURCE, SAMPLE_SEED, START, COUNT, RADIUS, PAIR_CAP, MAX_EPOCHS); numeric arguments must be single decimal uint64 literals", 2, 2, 6},
  {uint32_t(spr_min_feedback_kind), {spr_min_feedback_alternatives, 1, true},
   "expected spr_min_feedback(DEST, BASE, SAMPLE_SEED, COUNT, RADIUS, PAIR_CAP, MAX_EPOCHS, ROUNDS); numeric arguments must be single decimal uint64 literals", 2, 2, 6},
  {uint32_t(spr_min_collect_kind), {spr_min_collect_alternatives, 1, true},
   "expected spr_min_collect(DEST, BASE, SEED, COUNT, RADIUS, PAIR_CAP, MAX_MOVES, ROUNDS); numeric arguments must be single decimal uint64 literals", 2, 2, 6},
  {uint32_t(merger_collect_kind), {merger_collect_alternatives, 1, true},
   "expected merger_collect(BUILDER, SEED, START, COUNT, RADIUS, PAIR_CAP, MAX_MOVES); numeric arguments must be single decimal uint64 literals", 1, 1, 6},
  {uint32_t(merger_collect_neutral_kind), {merger_collect_neutral_alternatives, 1, true},
   "expected merger_collect_neutral(BUILDER, SEED, START, COUNT, RADIUS, PAIR_CAP, MAX_MOVES); numeric arguments must be single decimal uint64 literals", 1, 1, 6},
  {uint32_t(merger_walk_neutral_kind), {merger_walk_neutral_alternatives, 1, true},
   "expected merger_walk_neutral(M,SAMPLE_SEED,MOVE_SEED,START,COUNT,RADIUS,PAIR_CAP,MAX_STEPS)", 1, 1, 7},
  {uint32_t(merger_collect_all_kind), {merger_collect_all_alternatives, 1, true},
   "expected merger_collect_all(M,SEED,START,COUNT,RADIUS,PAIR_CAP)", 1, 1, 5},
  {uint32_t(merger_collect_all_rounds_kind), {merger_collect_all_rounds_alternatives, 1, true},
   "expected merger_collect_all_rounds(M,S,I,N,R,C,ROUNDS,PATIENCE)", 1, 1, 7},
  {uint32_t(merger_publish_trimmed_kind),{merger_trimmed_alternatives,4,true},
   "expected merger_publish_trimmed(DEST,M,SOURCE_BYTES), trim_max(DEST,SOURCE) or trim_rf_min/trim_rf_max(DEST,SOURCE,REFERENCE)",2,2,1},
  {uint32_t(merger_publish_trimmed_kind),{merger_trimmed_alternatives+4,1,true},
   "expected edge_penalties(SOURCE)",1,no_capture,0,4},
  {uint32_t(merger_publish_trimmed_kind),{merger_trimmed_alternatives+5,1,true},
   "expected penalty_graph(DEST,SOURCE)",2,no_capture,0,5},
  {uint32_t(merger_publish_trimmed_kind),{score_histogram_alternatives,1,true},
   "expected score_histogram(SOURCE,SUPPORT,WORK)",1,1,2,6},
  {uint32_t(merger_publish_trimmed_kind),{spr_checkpoint_alternatives,4,true},
   "expected spr_checkpoint(DEST,SOURCE,RADIUS,CAP,PACKET,PACKETS[,ROWS[,MS]])",2,2,6,7}
};
constexpr production fragment_prefix[]{
  {uint32_t(merge_fragment_kind), 0, fragment_production, 1},
  {uint32_t(merge_fragments_kind), 0, fragments_one_production, 1},
  {uint32_t(merge_fragments_final_kind), 0, final_one_production, 1},
  {uint32_t(merge_subdag_kind), 0, subdag_production, 1},
  {uint32_t(merge_subdags_final_kind), 0, subdags_one_production, 1},
  {uint32_t(merger_begin_kind), 0, merger_begin_production, 1},
  {uint32_t(merger_stage_kind), 0, merger_stage_production, 1},
  {uint32_t(merger_publish_kind), 0, merger_publish_production, 1},
  {uint32_t(merger_retire_kind), 0, merger_retire_production, 1},
  {uint32_t(merger_publish_prepared_kind), 0, merger_prepared_production, 1},
  {uint32_t(merger_add_kind), 0, merger_add_production, 1},
  {uint32_t(merger_stage_fragment_kind), 0, merger_stage_fragment_production, 1},
  {uint32_t(merger_collect_kind), 0, merger_collect_production, 1},
  {uint32_t(merger_collect_neutral_kind), 0, merger_collect_neutral_production, 1},
  {uint32_t(merger_walk_neutral_kind), 0, merger_walk_neutral_production, 1},
  {uint32_t(sample_min_many_kind), 0, sample_min_many_production, 1},
  {uint32_t(spr_min_many_kind), 0, spr_min_many_production, 1},
  {uint32_t(spr_min_best_many_kind), 0, spr_min_best_many_production, 1},
  {uint32_t(spr_min_descent_many_kind), 0, spr_min_descent_many_production, 1},
  {uint32_t(spr_min_feedback_kind), 0, spr_min_feedback_production, 1},
  {uint32_t(spr_min_collect_kind), 0, spr_min_collect_production, 1},
  {uint32_t(merger_collect_all_kind), 0, merger_collect_all_production, 1},
  {uint32_t(merger_collect_all_rounds_kind), 0, merger_collect_all_rounds_production, 1},
  {uint32_t(merger_publish_trimmed_kind),0,merger_trimmed_production,1},
  {uint32_t(sample_min_many_kind),0,sample_max_many_production,1},
  {uint32_t(merger_publish_trimmed_kind),0,trim_max_production,1},
  {uint32_t(sample_min_many_kind),0,sample_rf_min_production,1},
  {uint32_t(sample_min_many_kind),0,sample_rf_max_production,1},
  {uint32_t(merger_publish_trimmed_kind),0,trim_rf_min_production,1},
  {uint32_t(merger_publish_trimmed_kind),0,trim_rf_max_production,1},
  {uint32_t(sample_min_many_kind)|0x40000u,0,sample_diverse_production,1},
  {uint32_t(merger_publish_trimmed_kind)|0x40000u,0,edge_penalties_production,1},
  {uint32_t(merger_publish_trimmed_kind)|0x50000u,0,penalty_graph_production,1},
  {uint32_t(merger_publish_trimmed_kind)|0x60000u,0,score_histogram_production,1},
  {uint32_t(merger_publish_trimmed_kind)|0x70000u,0,spr_checkpoint_production,1}
};
// Consumer composition stays below the shared sixteen-alternative cap: merge
// families precede minimum/search/feedback families, each independently described.
constexpr syntax_description resident_prefix_groups[]{
  {fragment_prefix, 16, false}, {fragment_prefix + 16, 15, false}, {fragment_prefix + 31, 4, false}
};

// Composition/precedence is syntax data, not a choice in the arithmetic leaf.
// Stable syntax IDs are deliberately independent of native arithmetic IDs.
constexpr atom plus[]{ {atom_kind::literal, {"+", 1}} };
constexpr atom minus[]{ {atom_kind::literal, {"-", 1}} };
constexpr atom times[]{ {atom_kind::literal, {"*", 1}} };
constexpr binary_operator numeric_operators[]{
  {1, plus, 1, 1, associativity::left},
  {2, minus, 1, 1, associativity::left},
  {3, times, 1, 2, associativity::left}
};
constexpr binary_syntax_description numeric{numeric_operators, 3};
constexpr atom numeric_integer_head[]{ {atom_kind::token_kind, {}, ckit::token_kind::integer} };
constexpr atom numeric_name_head[]{ {atom_kind::token_kind, {}, ckit::token_kind::identifier} };
constexpr atom numeric_punctuation{atom_kind::token_kind, {}, ckit::token_kind::punctuation,
                                   0, no_capture, true};
constexpr atom numeric_group_head[]{numeric_punctuation,{atom_kind::literal,{"(",1}}};
constexpr atom numeric_group_close[]{numeric_punctuation,{atom_kind::literal,{")",1}}};
constexpr production numeric_heads[]{
  {1,1,numeric_integer_head,1},{2,2,numeric_name_head,1},{3,4,numeric_group_head,2}
};
constexpr production numeric_closer[]{ {1,0,numeric_group_close,2} };
constexpr operand_syntax_description numeric_operand_syntax{{},{numeric_heads,3,false}};

struct lexical_input {
  ckit::context* context{};
  size_t begin{}, end{};
  size_t raw(size_t ordinal) const noexcept {
    size_t meaningful{};
    for (size_t i = begin; i < end; ++i) {
      if (context->token_at(i).kind == ckit::token_kind::newline) continue;
      if (meaningful++ == ordinal) return i;
    }
    return end;
  }
};
token_view token_at(void const* opaque, size_t ordinal) noexcept {
  auto const& input = *static_cast<lexical_input const*>(opaque);
  const auto token = input.context->token_at(input.raw(ordinal));
  return {token.kind, input.context->text(token)};
}
bool numeric_token(void const*, uint16_t terminal, token_stream const& stream,
                   size_t ordinal) noexcept {
  return terminal == 0 && ordinal < stream.count &&
    stream.at(stream.user, ordinal).kind != ckit::token_kind::quoted;
}
bool any_role_token(void const*, uint16_t terminal, token_stream const& stream,
                    size_t ordinal) noexcept {
  return terminal == 0 && ordinal < stream.count;
}
bool boundary_token(void const*, uint16_t terminal, token_stream const& stream,
                    size_t ordinal) noexcept {
  if (ordinal >= stream.count) return false;
  if (!terminal) return true;
  const auto token = stream.at(stream.user,ordinal);
  if (token.kind != ckit::token_kind::punctuation) return false;
  return terminal == 1 ? ckit::equal(token.text,ckit::literal("("))
    : terminal == 2 ? ckit::equal(token.text,ckit::literal(")"))
    : terminal == 3 && ckit::equal(token.text,ckit::literal(","));
}
token_view raw_argument_token(void const* opaque, size_t ordinal) noexcept {
  const auto& context = *static_cast<ckit::context const*>(opaque);
  const auto token = context.token_at(ordinal);
  return {token.kind,context.text(token)};
}
struct argument_input {
  ckit::context* context{};
  original_arguments const* arguments{};
  size_t first{}, opening{}, closing{};
  bool diagnostic{};
  size_t count() const noexcept { return arguments->count ? 2*arguments->count+2 : 3; }
  size_t raw(size_t ordinal) const noexcept {
    if (!ordinal) return first;
    if (ordinal == 1) return opening;
    if (ordinal+1 == count()) return closing;
    return ordinal % 2 ? arguments->separators[(ordinal-3)/2]
      : arguments->ranges[(ordinal-2)/2].begin;
  }
};
token_view argument_token(void const* opaque, size_t ordinal) noexcept {
  const auto& input = *static_cast<argument_input const*>(opaque);
  return raw_argument_token(input.context,input.raw(ordinal));
}
bool argument_role(void const* opaque, uint16_t terminal, token_stream const& stream,
                   size_t ordinal) noexcept {
  const auto& input = *static_cast<argument_input const*>(opaque);
  if (ordinal < 2 || ordinal+1 >= stream.count || ordinal%2) return false;
  const auto& range = input.arguments->ranges[(ordinal-2)/2];
  if (!range.present || range.begin >= range.end) return false;
  return terminal == 1 || (terminal == 0 && (input.diagnostic ||
    (range.end == range.begin+1 && input.context->token_at(range.begin).kind == ckit::token_kind::identifier)));
}
constexpr atom conditional_keyword_0{atom_kind::literal,{"rs_conditional_chart_builder_begin",sizeof("rs_conditional_chart_builder_begin")-1}};
constexpr atom conditional_shape_0[]{conditional_keyword_0,opening,{atom_kind::native_terminal,{},{},0,0},comma,{atom_kind::native_terminal,{},{},0,1},comma,{atom_kind::native_terminal,{},{},1,2},comma,{atom_kind::native_terminal,{},{},1,3},comma,{atom_kind::native_terminal,{},{},2,4},closing};
constexpr production conditional_production_0{1,uint64_t{1}<<(stats_kind-1),conditional_shape_0,sizeof(conditional_shape_0)/sizeof(*conditional_shape_0)};
constexpr atom conditional_keyword_1{atom_kind::literal,{"rs_conditional_chart_builder_add",sizeof("rs_conditional_chart_builder_add")-1}};
constexpr atom conditional_shape_1[]{conditional_keyword_1,opening,{atom_kind::native_terminal,{},{},0,0},comma,{atom_kind::native_terminal,{},{},0,1},closing};
constexpr production conditional_production_1{2,uint64_t{1}<<(stats_kind-1),conditional_shape_1,sizeof(conditional_shape_1)/sizeof(*conditional_shape_1)};
constexpr atom conditional_keyword_2{atom_kind::literal,{"rs_conditional_chart_builder_status",sizeof("rs_conditional_chart_builder_status")-1}};
constexpr atom conditional_shape_2[]{conditional_keyword_2,opening,{atom_kind::native_terminal,{},{},0,0},closing};
constexpr production conditional_production_2{3,uint64_t{1}<<(stats_kind-1),conditional_shape_2,sizeof(conditional_shape_2)/sizeof(*conditional_shape_2)};
constexpr atom conditional_keyword_3{atom_kind::literal,{"rs_conditional_chart_builder_drop",sizeof("rs_conditional_chart_builder_drop")-1}};
constexpr atom conditional_shape_3[]{conditional_keyword_3,opening,{atom_kind::native_terminal,{},{},0,0},closing};
constexpr production conditional_production_3{4,uint64_t{1}<<(stats_kind-1),conditional_shape_3,sizeof(conditional_shape_3)/sizeof(*conditional_shape_3)};
constexpr atom conditional_keyword_4{atom_kind::literal,{"rs_conditional_chart_search",sizeof("rs_conditional_chart_search")-1}};
constexpr atom conditional_shape_4[]{conditional_keyword_4,opening,{atom_kind::native_terminal,{},{},0,0},comma,{atom_kind::native_terminal,{},{},0,1},comma,{atom_kind::native_terminal,{},{},1,2},comma,{atom_kind::native_terminal,{},{},1,3},closing};
constexpr production conditional_production_4{5,uint64_t{1}<<(stats_kind-1),conditional_shape_4,sizeof(conditional_shape_4)/sizeof(*conditional_shape_4)};
constexpr atom conditional_keyword_5{atom_kind::literal,{"rs_conditional_chart_advance",sizeof("rs_conditional_chart_advance")-1}};
constexpr atom conditional_shape_5[]{conditional_keyword_5,opening,{atom_kind::native_terminal,{},{},0,0},comma,{atom_kind::native_terminal,{},{},1,1},closing};
constexpr production conditional_production_5{6,uint64_t{1}<<(stats_kind-1),conditional_shape_5,sizeof(conditional_shape_5)/sizeof(*conditional_shape_5)};
constexpr atom conditional_keyword_6{atom_kind::literal,{"rs_conditional_chart_advance_parallel",sizeof("rs_conditional_chart_advance_parallel")-1}};
constexpr atom conditional_shape_6[]{conditional_keyword_6,opening,{atom_kind::native_terminal,{},{},0,0},comma,{atom_kind::native_terminal,{},{},1,1},comma,{atom_kind::native_terminal,{},{},1,2},closing};
constexpr production conditional_production_6{7,uint64_t{1}<<(stats_kind-1),conditional_shape_6,sizeof(conditional_shape_6)/sizeof(*conditional_shape_6)};
constexpr atom conditional_keyword_7{atom_kind::literal,{"rs_conditional_chart_status",sizeof("rs_conditional_chart_status")-1}};
constexpr atom conditional_shape_7[]{conditional_keyword_7,opening,{atom_kind::native_terminal,{},{},0,0},closing};
constexpr production conditional_production_7{8,uint64_t{1}<<(stats_kind-1),conditional_shape_7,sizeof(conditional_shape_7)/sizeof(*conditional_shape_7)};
constexpr atom conditional_keyword_8{atom_kind::literal,{"rs_conditional_chart_finish",sizeof("rs_conditional_chart_finish")-1}};
constexpr atom conditional_shape_8[]{conditional_keyword_8,opening,{atom_kind::native_terminal,{},{},0,0},comma,{atom_kind::native_terminal,{},{},0,1},closing};
constexpr production conditional_production_8{9,uint64_t{1}<<(stats_kind-1),conditional_shape_8,sizeof(conditional_shape_8)/sizeof(*conditional_shape_8)};
constexpr atom conditional_keyword_9{atom_kind::literal,{"rs_conditional_chart_drop",sizeof("rs_conditional_chart_drop")-1}};
constexpr atom conditional_shape_9[]{conditional_keyword_9,opening,{atom_kind::native_terminal,{},{},0,0},closing};
constexpr production conditional_production_9{10,uint64_t{1}<<(stats_kind-1),conditional_shape_9,sizeof(conditional_shape_9)/sizeof(*conditional_shape_9)};
constexpr atom conditional_keyword_10{atom_kind::literal,{"rs_conditional_chart_builder_checkpoint",sizeof("rs_conditional_chart_builder_checkpoint")-1}};
constexpr atom conditional_shape_10[]{conditional_keyword_10,opening,{atom_kind::native_terminal,{},{},0,0},comma,{atom_kind::native_terminal,{},{},2,1},closing};
constexpr production conditional_production_10{11,uint64_t{1}<<(stats_kind-1),conditional_shape_10,sizeof(conditional_shape_10)/sizeof(*conditional_shape_10)};
constexpr atom conditional_keyword_11{atom_kind::literal,{"rs_conditional_chart_builder_restore",sizeof("rs_conditional_chart_builder_restore")-1}};
constexpr atom conditional_shape_11[]{conditional_keyword_11,opening,{atom_kind::native_terminal,{},{},0,0},comma,{atom_kind::native_terminal,{},{},0,1},comma,{atom_kind::native_terminal,{},{},1,2},comma,{atom_kind::native_terminal,{},{},1,3},comma,{atom_kind::native_terminal,{},{},2,4},comma,{atom_kind::native_terminal,{},{},2,5},closing};
constexpr production conditional_production_11{12,uint64_t{1}<<(stats_kind-1),conditional_shape_11,sizeof(conditional_shape_11)/sizeof(*conditional_shape_11)};
constexpr atom conditional_keyword_12{atom_kind::literal,{"rs_conditional_chart_checkpoint",sizeof("rs_conditional_chart_checkpoint")-1}};
constexpr atom conditional_shape_12[]{conditional_keyword_12,opening,{atom_kind::native_terminal,{},{},0,0},comma,{atom_kind::native_terminal,{},{},2,1},closing};
constexpr production conditional_production_12{13,uint64_t{1}<<(stats_kind-1),conditional_shape_12,sizeof(conditional_shape_12)/sizeof(*conditional_shape_12)};
constexpr atom conditional_keyword_13{atom_kind::literal,{"rs_conditional_chart_restore",sizeof("rs_conditional_chart_restore")-1}};
constexpr atom conditional_shape_13[]{conditional_keyword_13,opening,{atom_kind::native_terminal,{},{},0,0},comma,{atom_kind::native_terminal,{},{},0,1},comma,{atom_kind::native_terminal,{},{},1,2},comma,{atom_kind::native_terminal,{},{},1,3},comma,{atom_kind::native_terminal,{},{},2,4},comma,{atom_kind::native_terminal,{},{},2,5},closing};
constexpr production conditional_production_13{14,uint64_t{1}<<(stats_kind-1),conditional_shape_13,sizeof(conditional_shape_13)/sizeof(*conditional_shape_13)};
constexpr atom conditional_keyword_14{atom_kind::literal,{"rs_conditional_chart_accumulation_begin",sizeof("rs_conditional_chart_accumulation_begin")-1}};
constexpr atom conditional_shape_14[]{conditional_keyword_14,opening,{atom_kind::native_terminal,{},{},0,0},comma,{atom_kind::native_terminal,{},{},1,1},comma,{atom_kind::native_terminal,{},{},1,2},comma,{atom_kind::native_terminal,{},{},1,3},comma,{atom_kind::native_terminal,{},{},1,4},comma,{atom_kind::native_terminal,{},{},1,5},closing};
constexpr production conditional_production_14{15,uint64_t{1}<<(stats_kind-1),conditional_shape_14,sizeof(conditional_shape_14)/sizeof(*conditional_shape_14)};
constexpr atom conditional_keyword_15{atom_kind::literal,{"rs_conditional_chart_accumulation_next",sizeof("rs_conditional_chart_accumulation_next")-1}};
constexpr atom conditional_shape_15[]{conditional_keyword_15,opening,{atom_kind::native_terminal,{},{},0,0},comma,{atom_kind::native_terminal,{},{},1,1},closing};
constexpr production conditional_production_15{16,uint64_t{1}<<(stats_kind-1),conditional_shape_15,sizeof(conditional_shape_15)/sizeof(*conditional_shape_15)};
constexpr atom conditional_keyword_16{atom_kind::literal,{"rs_conditional_chart_accumulation_status",sizeof("rs_conditional_chart_accumulation_status")-1}};
constexpr atom conditional_shape_16[]{conditional_keyword_16,opening,{atom_kind::native_terminal,{},{},0,0},closing};
constexpr production conditional_production_16{17,uint64_t{1}<<(stats_kind-1),conditional_shape_16,sizeof(conditional_shape_16)/sizeof(*conditional_shape_16)};
constexpr atom conditional_keyword_17{atom_kind::literal,{"rs_conditional_chart_accumulation_checkpoint",sizeof("rs_conditional_chart_accumulation_checkpoint")-1}};
constexpr atom conditional_shape_17[]{conditional_keyword_17,opening,{atom_kind::native_terminal,{},{},0,0},comma,{atom_kind::native_terminal,{},{},2,1},closing};
constexpr production conditional_production_17{18,uint64_t{1}<<(stats_kind-1),conditional_shape_17,sizeof(conditional_shape_17)/sizeof(*conditional_shape_17)};
constexpr atom conditional_keyword_18{atom_kind::literal,{"rs_conditional_chart_accumulation_restore",sizeof("rs_conditional_chart_accumulation_restore")-1}};
constexpr atom conditional_shape_18[]{conditional_keyword_18,opening,{atom_kind::native_terminal,{},{},0,0},comma,{atom_kind::native_terminal,{},{},0,1},comma,{atom_kind::native_terminal,{},{},1,2},comma,{atom_kind::native_terminal,{},{},1,3},comma,{atom_kind::native_terminal,{},{},2,4},comma,{atom_kind::native_terminal,{},{},2,5},closing};
constexpr production conditional_production_18{19,uint64_t{1}<<(stats_kind-1),conditional_shape_18,sizeof(conditional_shape_18)/sizeof(*conditional_shape_18)};
static_assert(6<=max_captures&&sizeof(conditional_shape_14)/sizeof(*conditional_shape_14)<=max_atoms);
constexpr production conditional_prefixes[]{{1,0,&conditional_keyword_0,1},{2,0,&conditional_keyword_1,1},{3,0,&conditional_keyword_2,1},{4,0,&conditional_keyword_3,1},{5,0,&conditional_keyword_4,1},{6,0,&conditional_keyword_5,1},{7,0,&conditional_keyword_6,1},{8,0,&conditional_keyword_7,1},{9,0,&conditional_keyword_8,1},{10,0,&conditional_keyword_9,1},{11,0,&conditional_keyword_10,1},{12,0,&conditional_keyword_11,1},{13,0,&conditional_keyword_12,1},{14,0,&conditional_keyword_13,1},{15,0,&conditional_keyword_14,1},{16,0,&conditional_keyword_15,1},{17,0,&conditional_keyword_16,1},{18,0,&conditional_keyword_17,1},{19,0,&conditional_keyword_18,1}};
// Each authored description stays within the held per-description bound.
constexpr syntax_description conditional_keywords{conditional_prefixes,14,false};
constexpr syntax_description conditional_accumulation_keywords{conditional_prefixes+14,5,false};
static_assert(14<=max_alternatives&&5<=max_alternatives);
struct conditional_operation {object_query query;uint8_t names,numbers,strings;const char* name;const char* signature;syntax_description syntax;};
constexpr conditional_operation conditional_operations[]{
{object_query::rs_conditional_chart_builder_begin,2,2,1,"rs_conditional_chart_builder_begin","expected rs_conditional_chart_builder_begin(BUILDER, BANK, MIN_LEAVES, MAX_LEAVES, \"PLAN\")",{&conditional_production_0,1,true}},
{object_query::rs_conditional_chart_builder_add,2,0,0,"rs_conditional_chart_builder_add","expected rs_conditional_chart_builder_add(BUILDER, DONOR)",{&conditional_production_1,1,true}},
{object_query::rs_conditional_chart_builder_status,1,0,0,"rs_conditional_chart_builder_status","expected rs_conditional_chart_builder_status(BUILDER)",{&conditional_production_2,1,true}},
{object_query::rs_conditional_chart_builder_drop,1,0,0,"rs_conditional_chart_builder_drop","expected rs_conditional_chart_builder_drop(BUILDER)",{&conditional_production_3,1,true}},
{object_query::rs_conditional_chart_search,2,2,0,"rs_conditional_chart_search","expected rs_conditional_chart_search(SESSION, BUILDER, HARD_PREFIX_CAP, HARD_WITNESS_CAP)",{&conditional_production_4,1,true}},
{object_query::rs_conditional_chart_advance,1,1,0,"rs_conditional_chart_advance","expected rs_conditional_chart_advance(SESSION, MAX_PREFIXES)",{&conditional_production_5,1,true}},
{object_query::rs_conditional_chart_advance_parallel,1,2,0,"rs_conditional_chart_advance_parallel","expected rs_conditional_chart_advance_parallel(SESSION, MAX_PREFIXES, WORKERS)",{&conditional_production_6,1,true}},
{object_query::rs_conditional_chart_status,1,0,0,"rs_conditional_chart_status","expected rs_conditional_chart_status(SESSION)",{&conditional_production_7,1,true}},
{object_query::rs_conditional_chart_finish,2,0,0,"rs_conditional_chart_finish","expected rs_conditional_chart_finish(DEST, SESSION)",{&conditional_production_8,1,true}},
{object_query::rs_conditional_chart_drop,1,0,0,"rs_conditional_chart_drop","expected rs_conditional_chart_drop(SESSION)",{&conditional_production_9,1,true}},
{object_query::rs_conditional_chart_builder_checkpoint,1,0,1,"rs_conditional_chart_builder_checkpoint","expected rs_conditional_chart_builder_checkpoint(BUILDER, \"PATH\")",{&conditional_production_10,1,true}},
{object_query::rs_conditional_chart_builder_restore,2,2,2,"rs_conditional_chart_builder_restore","expected rs_conditional_chart_builder_restore(BUILDER, BANK, MIN_LEAVES, MAX_LEAVES, \"PLAN\", \"PATH\")",{&conditional_production_11,1,true}},
{object_query::rs_conditional_chart_checkpoint,1,0,1,"rs_conditional_chart_checkpoint","expected rs_conditional_chart_checkpoint(SESSION, \"PATH\")",{&conditional_production_12,1,true}},
{object_query::rs_conditional_chart_restore,2,2,2,"rs_conditional_chart_restore","expected rs_conditional_chart_restore(SESSION, BANK, MIN_LEAVES, MAX_LEAVES, \"PLAN\", \"PATH\")",{&conditional_production_13,1,true}},
{object_query::rs_conditional_chart_accumulation_begin,1,5,0,"rs_conditional_chart_accumulation_begin","expected rs_conditional_chart_accumulation_begin(BUILDER, SEED, DRAWS_PER_LOCUS, MIN_LEAVES, MAX_LEAVES, MAX_WORK)",{&conditional_production_14,1,true}},
{object_query::rs_conditional_chart_accumulation_next,1,1,0,"rs_conditional_chart_accumulation_next","expected rs_conditional_chart_accumulation_next(BUILDER, MAX_LOCI)",{&conditional_production_15,1,true}},
{object_query::rs_conditional_chart_accumulation_status,1,0,0,"rs_conditional_chart_accumulation_status","expected rs_conditional_chart_accumulation_status(BUILDER)",{&conditional_production_16,1,true}},
{object_query::rs_conditional_chart_accumulation_checkpoint,1,0,1,"rs_conditional_chart_accumulation_checkpoint","expected rs_conditional_chart_accumulation_checkpoint(BUILDER, \"PATH\")",{&conditional_production_17,1,true}},
{object_query::rs_conditional_chart_accumulation_restore,2,2,2,"rs_conditional_chart_accumulation_restore","expected rs_conditional_chart_accumulation_restore(BUILDER, BANK, PLAN_MIN_LEAVES, PLAN_MAX_LEAVES, \"PLAN\", \"PATH\")",{&conditional_production_18,1,true}},
};
bool conditional_argument_role(void const* opaque,uint16_t terminal,token_stream const& stream,size_t ordinal) noexcept {
  if(terminal<2)return argument_role(opaque,terminal,stream,ordinal);
  const auto& in=*static_cast<const argument_input*>(opaque);
  if(terminal!=2||ordinal<2||ordinal+1>=stream.count||ordinal%2)return false;
  const auto& range=in.arguments->ranges[(ordinal-2)/2];
  if(!range.present||range.end!=range.begin+1)return false;
  const auto kind=in.context->token_at(range.begin).kind;
  return kind==ckit::token_kind::quoted||kind==ckit::token_kind::identifier;
}
constexpr atom plateau_keyword{atom_kind::literal,{"optimize",8}};
constexpr atom plateau_path{atom_kind::native_terminal,{}, {},2};
constexpr atom plateau_number{atom_kind::native_terminal,{}, {},1};
constexpr atom plateau_default[]{plateau_keyword,opening,plateau_path,comma,plateau_path,closing};
constexpr atom plateau_limits[]{plateau_keyword,opening,plateau_path,comma,plateau_path,
  comma,plateau_number,comma,plateau_number,comma,plateau_number,comma,plateau_number,closing};
constexpr atom plateau_affinity[]{plateau_keyword,opening,plateau_path,comma,plateau_path,
  comma,plateau_number,comma,plateau_number,comma,plateau_number,comma,plateau_number,
  comma,plateau_number,comma,plateau_number,comma,plateau_number,comma,plateau_number,closing};
constexpr production plateau_forms[]{
  {2,0,plateau_default,sizeof(plateau_default)/sizeof(*plateau_default)},
  {6,0,plateau_limits,sizeof(plateau_limits)/sizeof(*plateau_limits)},
  {10,0,plateau_affinity,sizeof(plateau_affinity)/sizeof(*plateau_affinity)}
};
constexpr production plateau_prefix{1,0,&plateau_keyword,1};
constexpr syntax_description plateau_keywords{&plateau_prefix,1,false};
constexpr syntax_description plateau_syntax{plateau_forms,3,true};
constexpr atom local_domain_begin_keyword{atom_kind::literal,{"rs_local_domain_begin",sizeof("rs_local_domain_begin")-1}};
constexpr atom local_domain_advance_keyword{atom_kind::literal,{"rs_local_domain_advance",sizeof("rs_local_domain_advance")-1}};
constexpr atom local_domain_status_keyword{atom_kind::literal,{"rs_local_domain_status",sizeof("rs_local_domain_status")-1}};
constexpr atom local_domain_finish_keyword{atom_kind::literal,{"rs_local_domain_finish",sizeof("rs_local_domain_finish")-1}};
constexpr atom local_domain_drop_keyword{atom_kind::literal,{"rs_local_domain_drop",sizeof("rs_local_domain_drop")-1}};
constexpr atom local_domain_checkpoint_keyword{atom_kind::literal,{"rs_local_domain_checkpoint",sizeof("rs_local_domain_checkpoint")-1}};
constexpr atom local_domain_restore_keyword{atom_kind::literal,{"rs_local_domain_restore",sizeof("rs_local_domain_restore")-1}};
constexpr atom local_domain_query_keyword{atom_kind::literal,{"rs_local_domain_query",sizeof("rs_local_domain_query")-1}};
// BEGIN has nine authored argument roles. Its first NAME is checked without a
// capture; the remaining eight fit the existing shared eight-capture bound.
constexpr atom local_domain_begin_shape[]{local_domain_begin_keyword,opening,
  {atom_kind::native_terminal,{},{},0,no_capture},comma,{atom_kind::native_terminal,{},{},0,0},comma,
  {atom_kind::native_terminal,{},{},1,1},comma,{atom_kind::native_terminal,{},{},1,2},comma,
  {atom_kind::native_terminal,{},{},1,3},comma,{atom_kind::native_terminal,{},{},1,4},comma,
  {atom_kind::native_terminal,{},{},1,5},comma,{atom_kind::native_terminal,{},{},1,6},comma,
  {atom_kind::native_terminal,{},{},1,7},closing};
constexpr atom local_domain_advance_shape[]{local_domain_advance_keyword,opening,
  {atom_kind::native_terminal,{},{},0,0},comma,{atom_kind::native_terminal,{},{},1,1},closing};
constexpr atom local_domain_status_shape[]{local_domain_status_keyword,opening,{atom_kind::native_terminal,{},{},0,0},closing};
constexpr atom local_domain_finish_shape[]{local_domain_finish_keyword,opening,
  {atom_kind::native_terminal,{},{},0,0},comma,{atom_kind::native_terminal,{},{},0,1},closing};
constexpr atom local_domain_drop_shape[]{local_domain_drop_keyword,opening,{atom_kind::native_terminal,{},{},0,0},closing};
constexpr atom local_domain_checkpoint_shape[]{local_domain_checkpoint_keyword,opening,
  {atom_kind::native_terminal,{},{},0,0},comma,{atom_kind::native_terminal,{},{},2,1},closing};
constexpr atom local_domain_restore_shape[]{local_domain_restore_keyword,opening,
  {atom_kind::native_terminal,{},{},0,0},comma,{atom_kind::native_terminal,{},{},2,1},comma,
  {atom_kind::native_terminal,{},{},1,2},closing};
constexpr atom local_domain_query_shape[]{local_domain_query_keyword,opening,
  {atom_kind::native_terminal,{},{},0,0},comma,{atom_kind::native_terminal,{},{},1,1},comma,
  {atom_kind::native_terminal,{},{},1,2},comma,{atom_kind::native_terminal,{},{},1,3},comma,
  {atom_kind::native_terminal,{},{},1,4},closing};
constexpr production local_domain_productions[]{
  {1,uint64_t{1}<<(stats_kind-1),local_domain_begin_shape,sizeof(local_domain_begin_shape)/sizeof(*local_domain_begin_shape)},
  {2,uint64_t{1}<<(stats_kind-1),local_domain_advance_shape,sizeof(local_domain_advance_shape)/sizeof(*local_domain_advance_shape)},
  {3,uint64_t{1}<<(stats_kind-1),local_domain_status_shape,sizeof(local_domain_status_shape)/sizeof(*local_domain_status_shape)},
  {4,uint64_t{1}<<(stats_kind-1),local_domain_finish_shape,sizeof(local_domain_finish_shape)/sizeof(*local_domain_finish_shape)},
  {5,uint64_t{1}<<(stats_kind-1),local_domain_drop_shape,sizeof(local_domain_drop_shape)/sizeof(*local_domain_drop_shape)},
  {6,uint64_t{1}<<(stats_kind-1),local_domain_checkpoint_shape,sizeof(local_domain_checkpoint_shape)/sizeof(*local_domain_checkpoint_shape)},
  {7,uint64_t{1}<<(stats_kind-1),local_domain_restore_shape,sizeof(local_domain_restore_shape)/sizeof(*local_domain_restore_shape)},
  {8,uint64_t{1}<<(stats_kind-1),local_domain_query_shape,sizeof(local_domain_query_shape)/sizeof(*local_domain_query_shape)}
};
constexpr production local_domain_prefixes[]{
  {1,0,&local_domain_begin_keyword,1},{2,0,&local_domain_advance_keyword,1},
  {3,0,&local_domain_status_keyword,1},{4,0,&local_domain_finish_keyword,1},
  {5,0,&local_domain_drop_keyword,1},{6,0,&local_domain_checkpoint_keyword,1},{7,0,&local_domain_restore_keyword,1},
  {8,0,&local_domain_query_keyword,1}
};
constexpr syntax_description local_domain_keywords{local_domain_prefixes,8,false};
constexpr atom local_experiment_keyword{atom_kind::literal,{"rs_local_domain_experiment",sizeof("rs_local_domain_experiment")-1}};
constexpr atom local_large_experiment_keyword{atom_kind::literal,{"rs_local_domain_large_experiment",sizeof("rs_local_domain_large_experiment")-1}};
constexpr atom local_fold_experiment_keyword{atom_kind::literal,{"rs_local_domain_large_experiment_from_fold",sizeof("rs_local_domain_large_experiment_from_fold")-1}};
constexpr atom local_scaffold_experiment_keyword{atom_kind::literal,{"rs_local_domain_scaffold",sizeof("rs_local_domain_scaffold")-1}};
constexpr atom local_scaffold_spr_experiment_keyword{atom_kind::literal,{"rs_local_domain_scaffold_spr",sizeof("rs_local_domain_scaffold_spr")-1}};
constexpr atom local_experiment_shape[]{local_experiment_keyword,opening,
  {atom_kind::native_terminal,{},{},0,no_capture},comma,{atom_kind::native_terminal,{},{},2,no_capture},comma,
  {atom_kind::native_terminal,{},{},2,0},comma,{atom_kind::native_terminal,{},{},1,1},comma,
  {atom_kind::native_terminal,{},{},1,2},comma,{atom_kind::native_terminal,{},{},1,3},comma,
  {atom_kind::native_terminal,{},{},1,4},comma,{atom_kind::native_terminal,{},{},1,5},comma,
  {atom_kind::native_terminal,{},{},1,6},comma,{atom_kind::native_terminal,{},{},1,7},closing};
constexpr atom local_large_experiment_shape[]{local_large_experiment_keyword,opening,
  {atom_kind::native_terminal,{},{},0,no_capture},comma,{atom_kind::native_terminal,{},{},2,no_capture},comma,
  {atom_kind::native_terminal,{},{},2,0},comma,{atom_kind::native_terminal,{},{},1,1},comma,
  {atom_kind::native_terminal,{},{},1,2},comma,{atom_kind::native_terminal,{},{},1,3},comma,
  {atom_kind::native_terminal,{},{},1,4},comma,{atom_kind::native_terminal,{},{},1,5},comma,
  {atom_kind::native_terminal,{},{},1,6},comma,{atom_kind::native_terminal,{},{},1,7},closing};
constexpr atom local_fold_experiment_shape[]{local_fold_experiment_keyword,opening,
  {atom_kind::native_terminal,{},{},0,no_capture},comma,{atom_kind::native_terminal,{},{},0,no_capture},comma,
  {atom_kind::native_terminal,{},{},2,0},comma,{atom_kind::native_terminal,{},{},1,1},comma,
  {atom_kind::native_terminal,{},{},1,2},comma,{atom_kind::native_terminal,{},{},1,3},comma,
  {atom_kind::native_terminal,{},{},1,4},comma,{atom_kind::native_terminal,{},{},1,5},comma,
  {atom_kind::native_terminal,{},{},1,6},comma,{atom_kind::native_terminal,{},{},1,7},closing};
constexpr atom local_scaffold_experiment_shape[]{local_scaffold_experiment_keyword,opening,
  {atom_kind::native_terminal,{},{},0,no_capture},comma,{atom_kind::native_terminal,{},{},0,no_capture},comma,
  {atom_kind::native_terminal,{},{},2,0},comma,{atom_kind::native_terminal,{},{},1,1},comma,
  {atom_kind::native_terminal,{},{},1,2},comma,{atom_kind::native_terminal,{},{},1,3},comma,
  {atom_kind::native_terminal,{},{},1,4},comma,{atom_kind::native_terminal,{},{},1,5},comma,
  {atom_kind::native_terminal,{},{},1,6},comma,{atom_kind::native_terminal,{},{},1,7},closing};
constexpr atom local_scaffold_spr_experiment_shape[]{local_scaffold_spr_experiment_keyword,opening,
  {atom_kind::native_terminal,{},{},0,no_capture},comma,{atom_kind::native_terminal,{},{},0,no_capture},comma,
  {atom_kind::native_terminal,{},{},2,0},comma,{atom_kind::native_terminal,{},{},1,1},comma,
  {atom_kind::native_terminal,{},{},1,2},comma,{atom_kind::native_terminal,{},{},1,3},comma,
  {atom_kind::native_terminal,{},{},1,4},comma,{atom_kind::native_terminal,{},{},1,5},comma,
  {atom_kind::native_terminal,{},{},1,6},comma,{atom_kind::native_terminal,{},{},1,7},closing};
constexpr production local_experiment_prefixes[]{{1,0,&local_experiment_keyword,1},{2,0,&local_large_experiment_keyword,1},
  {3,0,&local_fold_experiment_keyword,1},{4,0,&local_scaffold_experiment_keyword,1},
  {5,0,&local_scaffold_spr_experiment_keyword,1}};
constexpr production local_experiment_productions[]{
  {1,uint64_t{1}<<(stats_kind-1),local_experiment_shape,sizeof(local_experiment_shape)/sizeof(*local_experiment_shape)},
  {2,uint64_t{1}<<(stats_kind-1),local_large_experiment_shape,sizeof(local_large_experiment_shape)/sizeof(*local_large_experiment_shape)},
  {3,uint64_t{1}<<(stats_kind-1),local_fold_experiment_shape,sizeof(local_fold_experiment_shape)/sizeof(*local_fold_experiment_shape)},
  {4,uint64_t{1}<<(stats_kind-1),local_scaffold_experiment_shape,sizeof(local_scaffold_experiment_shape)/sizeof(*local_scaffold_experiment_shape)},
  {5,uint64_t{1}<<(stats_kind-1),local_scaffold_spr_experiment_shape,sizeof(local_scaffold_spr_experiment_shape)/sizeof(*local_scaffold_spr_experiment_shape)}};
constexpr syntax_description local_experiment_keywords{local_experiment_prefixes,5,false};
static_assert(8<=max_captures&&sizeof(local_experiment_shape)/sizeof(*local_experiment_shape)<=max_atoms);
static_assert(sizeof(local_large_experiment_shape)/sizeof(*local_large_experiment_shape)<=max_atoms);
static_assert(sizeof(local_fold_experiment_shape)/sizeof(*local_fold_experiment_shape)<=max_atoms);
static_assert(sizeof(local_scaffold_experiment_shape)/sizeof(*local_scaffold_experiment_shape)<=max_atoms);
static_assert(sizeof(local_scaffold_spr_experiment_shape)/sizeof(*local_scaffold_spr_experiment_shape)<=max_atoms);
bool local_experiment_role(void const* opaque,uint16_t terminal,token_stream const& stream,size_t ordinal) noexcept {
  if(terminal<2)return argument_role(opaque,terminal,stream,ordinal);
  const auto& in=*static_cast<const argument_input*>(opaque);
  if(terminal!=2||ordinal<2||ordinal+1>=stream.count||ordinal%2)return false;
  const auto& range=in.arguments->ranges[(ordinal-2)/2];
  return range.present&&range.end==range.begin+1&&in.context->token_at(range.begin).kind==ckit::token_kind::quoted;
}
struct local_domain_operation {object_query query;local_domain_policy policy;const char* name;const char* signature;};
constexpr atom local_fork_keyword{atom_kind::literal,{"rs_local_domain_fork",sizeof("rs_local_domain_fork")-1}};
constexpr atom local_refine_keyword{atom_kind::literal,{"rs_local_domain_refine",sizeof("rs_local_domain_refine")-1}};
constexpr atom local_refine_status_keyword{atom_kind::literal,{"rs_local_domain_refine_status",sizeof("rs_local_domain_refine_status")-1}};
constexpr atom local_prepare_keyword{atom_kind::literal,{"rs_local_prepare",sizeof("rs_local_prepare")-1}};
constexpr atom local_refine_next_keyword{atom_kind::literal,{"rs_local_refine_next",sizeof("rs_local_refine_next")-1}};
constexpr atom local_refine_publish_keyword{atom_kind::literal,{"rs_local_refine_publish",sizeof("rs_local_refine_publish")-1}};
constexpr atom local_refine_discard_keyword{atom_kind::literal,{"rs_local_refine_discard",sizeof("rs_local_refine_discard")-1}};
constexpr atom local_refine_prepared_status_keyword{atom_kind::literal,{"rs_local_refine_prepared_status",sizeof("rs_local_refine_prepared_status")-1}};
constexpr atom local_fork_shape[]{local_fork_keyword,opening,
  {atom_kind::native_terminal,{},{},0,0},comma,{atom_kind::native_terminal,{},{},2,1},comma,
  {atom_kind::native_terminal,{},{},1,2},comma,{atom_kind::native_terminal,{},{},1,3},comma,
  {atom_kind::native_terminal,{},{},1,4},comma,{atom_kind::native_terminal,{},{},1,5},closing};
constexpr atom local_refine_shape[]{local_refine_keyword,opening,
  {atom_kind::native_terminal,{},{},0,0},comma,{atom_kind::native_terminal,{},{},1,1},comma,
  {atom_kind::native_terminal,{},{},1,2},comma,{atom_kind::native_terminal,{},{},2,3},comma,
  {atom_kind::native_terminal,{},{},1,4},comma,{atom_kind::native_terminal,{},{},1,5},comma,
  {atom_kind::native_terminal,{},{},1,6},closing};
constexpr atom local_refine_status_shape[]{local_refine_status_keyword,opening,{atom_kind::native_terminal,{},{},0,0},closing};
constexpr atom local_prepare_shape[]{local_prepare_keyword,opening,
  {atom_kind::native_terminal,{},{},0,0},comma,{atom_kind::native_terminal,{},{},1,1},comma,
  {atom_kind::native_terminal,{},{},1,2},comma,{atom_kind::native_terminal,{},{},2,3},comma,
  {atom_kind::native_terminal,{},{},1,4},comma,{atom_kind::native_terminal,{},{},1,5},comma,
  {atom_kind::native_terminal,{},{},1,6},comma,{atom_kind::native_terminal,{},{},1,7},closing};
constexpr atom local_refine_next_shape[]{local_refine_next_keyword,opening,
  {atom_kind::native_terminal,{},{},0,0},comma,{atom_kind::native_terminal,{},{},1,1},comma,
  {atom_kind::native_terminal,{},{},1,2},comma,{atom_kind::native_terminal,{},{},1,3},closing};
constexpr atom local_refine_publish_shape[]{local_refine_publish_keyword,opening,
  {atom_kind::native_terminal,{},{},0,0},comma,{atom_kind::native_terminal,{},{},1,1},comma,
  {atom_kind::native_terminal,{},{},1,2},closing};
constexpr atom local_refine_discard_shape[]{local_refine_discard_keyword,opening,{atom_kind::native_terminal,{},{},0,0},closing};
constexpr atom local_refine_prepared_status_shape[]{local_refine_prepared_status_keyword,opening,{atom_kind::native_terminal,{},{},0,0},closing};
constexpr production local_refinement_productions[]{
  {1,uint64_t{1}<<(stats_kind-1),local_fork_shape,sizeof(local_fork_shape)/sizeof(*local_fork_shape)},
  {2,uint64_t{1}<<(stats_kind-1),local_refine_shape,sizeof(local_refine_shape)/sizeof(*local_refine_shape)},
  {3,uint64_t{1}<<(stats_kind-1),local_refine_status_shape,sizeof(local_refine_status_shape)/sizeof(*local_refine_status_shape)},
  {4,uint64_t{1}<<(stats_kind-1),local_prepare_shape,sizeof(local_prepare_shape)/sizeof(*local_prepare_shape)},
  {5,uint64_t{1}<<(stats_kind-1),local_refine_next_shape,sizeof(local_refine_next_shape)/sizeof(*local_refine_next_shape)},
  {6,uint64_t{1}<<(stats_kind-1),local_refine_publish_shape,sizeof(local_refine_publish_shape)/sizeof(*local_refine_publish_shape)},
  {7,uint64_t{1}<<(stats_kind-1),local_refine_discard_shape,sizeof(local_refine_discard_shape)/sizeof(*local_refine_discard_shape)},
  {8,uint64_t{1}<<(stats_kind-1),local_refine_prepared_status_shape,sizeof(local_refine_prepared_status_shape)/sizeof(*local_refine_prepared_status_shape)}};
constexpr production local_refinement_prefixes[]{
  {1,0,&local_fork_keyword,1},{2,0,&local_refine_keyword,1},{3,0,&local_refine_status_keyword,1},
  {4,0,&local_prepare_keyword,1},{5,0,&local_refine_next_keyword,1},{6,0,&local_refine_publish_keyword,1},
  {7,0,&local_refine_discard_keyword,1},{8,0,&local_refine_prepared_status_keyword,1}};
constexpr syntax_description local_refinement_keywords{local_refinement_prefixes,8,false};
constexpr local_domain_operation local_refinement_operations[]{
  {object_query::rs_local_domain_fork,{1,4,1},"rs_local_domain_fork","expected rs_local_domain_fork(NAME, \"PARENT\", ADDED_W, INHERITED_TRIALS, EXTRA_W, EXTRA_P)"},
  {object_query::rs_local_domain_refine,{1,5,1},"rs_local_domain_refine","expected rs_local_domain_refine(NAME, EXPECTED_REVISION, PORT, \"CHOICE\", NEIGHBORHOODS, SPR_ESCAPES, WORK)"},
  {object_query::rs_local_domain_refine_status,{1,0,0},"rs_local_domain_refine_status","expected rs_local_domain_refine_status(NAME)"},
  {object_query::rs_local_prepare,{1,6,1},"rs_local_prepare","expected rs_local_prepare(NAME, REV, PORT, \"STARTS\", NEIGHBORHOODS, SPR_SCANS, RETAIN, WORK)"},
  {object_query::rs_local_refine_next,{1,3,0},"rs_local_refine_next","expected rs_local_refine_next(NAME, REV, NEIGHBORHOODS, WORK)"},
  {object_query::rs_local_refine_publish,{1,2,0},"rs_local_refine_publish","expected rs_local_refine_publish(NAME, REV, WORK)"},
  {object_query::rs_local_refine_discard,{1,0,0},"rs_local_refine_discard","expected rs_local_refine_discard(NAME)"},
  {object_query::rs_local_refine_prepared_status,{1,0,0},"rs_local_refine_prepared_status","expected rs_local_refine_prepared_status(NAME)"}};
// A separate bounded family keeps the existing eight-alternative
// refinement grammar and its action identities unchanged.
constexpr atom local_continue_keyword{atom_kind::literal,{"rs_local_domain_continue",sizeof("rs_local_domain_continue")-1}};
constexpr atom local_prepare_first_keyword{atom_kind::literal,{"rs_local_prepare_first",sizeof("rs_local_prepare_first")-1}};
constexpr atom local_refine_next_cuts_keyword{atom_kind::literal,{"rs_local_refine_next_cuts",sizeof("rs_local_refine_next_cuts")-1}};
constexpr atom local_enrich_keyword{atom_kind::literal,{"rs_local_domain_enrich",sizeof("rs_local_domain_enrich")-1}};
constexpr atom local_enrich_status_keyword{atom_kind::literal,{"rs_local_domain_enrich_status",sizeof("rs_local_domain_enrich_status")-1}};
constexpr atom local_continue_shape[]{local_continue_keyword,opening,
  {atom_kind::native_terminal,{},{},0,0},comma,{atom_kind::native_terminal,{},{},1,1},comma,
  {atom_kind::native_terminal,{},{},1,2},comma,{atom_kind::native_terminal,{},{},1,3},comma,
  {atom_kind::native_terminal,{},{},1,4},comma,{atom_kind::native_terminal,{},{},1,5},comma,
  {atom_kind::native_terminal,{},{},1,6},closing};
constexpr atom local_prepare_first_shape[]{local_prepare_first_keyword,opening,
  {atom_kind::native_terminal,{},{},0,0},comma,{atom_kind::native_terminal,{},{},1,1},comma,
  {atom_kind::native_terminal,{},{},1,2},comma,{atom_kind::native_terminal,{},{},2,3},comma,
  {atom_kind::native_terminal,{},{},1,4},comma,{atom_kind::native_terminal,{},{},1,5},comma,
  {atom_kind::native_terminal,{},{},1,6},comma,{atom_kind::native_terminal,{},{},1,7},closing};
constexpr atom local_refine_next_cuts_shape[]{local_refine_next_cuts_keyword,opening,
  {atom_kind::native_terminal,{},{},0,0},comma,{atom_kind::native_terminal,{},{},1,1},comma,
  {atom_kind::native_terminal,{},{},1,2},comma,{atom_kind::native_terminal,{},{},1,3},comma,
  {atom_kind::native_terminal,{},{},1,4},closing};
constexpr atom local_enrich_shape[]{local_enrich_keyword,opening,
  {atom_kind::native_terminal,{},{},0,no_capture},comma,{atom_kind::native_terminal,{},{},0,0},comma,
  {atom_kind::native_terminal,{},{},1,1},comma,{atom_kind::native_terminal,{},{},1,2},comma,
  {atom_kind::native_terminal,{},{},1,3},comma,{atom_kind::native_terminal,{},{},1,4},comma,
  {atom_kind::native_terminal,{},{},1,5},comma,{atom_kind::native_terminal,{},{},1,6},comma,
  {atom_kind::native_terminal,{},{},1,7},closing};
constexpr atom local_enrich_status_shape[]{local_enrich_status_keyword,opening,
  {atom_kind::native_terminal,{},{},0,0},closing};
constexpr production local_continued_productions[]{
  {1,uint64_t{1}<<(stats_kind-1),local_continue_shape,sizeof(local_continue_shape)/sizeof(*local_continue_shape)},
  {2,uint64_t{1}<<(stats_kind-1),local_prepare_first_shape,sizeof(local_prepare_first_shape)/sizeof(*local_prepare_first_shape)},
  {3,uint64_t{1}<<(stats_kind-1),local_refine_next_cuts_shape,sizeof(local_refine_next_cuts_shape)/sizeof(*local_refine_next_cuts_shape)},
  {4,uint64_t{1}<<(stats_kind-1),local_enrich_shape,sizeof(local_enrich_shape)/sizeof(*local_enrich_shape)},
  {5,uint64_t{1}<<(stats_kind-1),local_enrich_status_shape,sizeof(local_enrich_status_shape)/sizeof(*local_enrich_status_shape)}};
constexpr production local_continued_prefixes[]{
  {1,0,&local_continue_keyword,1},{2,0,&local_prepare_first_keyword,1},{3,0,&local_refine_next_cuts_keyword,1},
  {4,0,&local_enrich_keyword,1},{5,0,&local_enrich_status_keyword,1}};
constexpr syntax_description local_continued_keywords{local_continued_prefixes,5,false};
constexpr local_domain_operation local_continued_operations[]{
  {object_query::rs_local_domain_continue,{1,6,0},"rs_local_domain_continue","expected rs_local_domain_continue(NAME, REV, QUERY, JOINT, OLD_CAP, NEW_CAP, WORK)"},
  {object_query::rs_local_prepare_first,{1,6,1},"rs_local_prepare_first","expected rs_local_prepare_first(NAME, REV, PORT, \"STARTS\", NEIGHBORHOODS, SPR_SCANS, RETAIN, WORK)"},
  {object_query::rs_local_refine_next_cuts,{1,4,0},"rs_local_refine_next_cuts","expected rs_local_refine_next_cuts(NAME, REV, NEIGHBORHOODS, CUTS, WORK)"},
  {object_query::rs_local_domain_enrich,{2,7,0},"rs_local_domain_enrich","expected rs_local_domain_enrich(NAME, SOURCE, REV, PORT, RADIUS, CAP, NEUTRAL, IMPROVING, WORK)"},
  {object_query::rs_local_domain_enrich_status,{1,0,0},"rs_local_domain_enrich_status","expected rs_local_domain_enrich_status(NAME)"}};
const local_domain_operation* local_continued_operation(object_query query) noexcept {
  for(const auto& operation:local_continued_operations)if(operation.query==query)return &operation;
  return nullptr;
}
// Retained ordinary preparation and bounded one-away search use a separate
// bounded family within the existing capture/alternative limits.
constexpr atom local_enrich_begin_keyword{atom_kind::literal,{"rs_local_domain_enrich_begin",sizeof("rs_local_domain_enrich_begin")-1}};
constexpr atom local_enrich_part_keyword{atom_kind::literal,{"rs_local_domain_enrich_part",sizeof("rs_local_domain_enrich_part")-1}};
constexpr atom local_enrich_end_keyword{atom_kind::literal,{"rs_local_domain_enrich_end",sizeof("rs_local_domain_enrich_end")-1}};
constexpr atom local_sweep_keyword{atom_kind::literal,{"rs_local_domain_sweep",sizeof("rs_local_domain_sweep")-1}};
constexpr atom local_optimize_keyword{atom_kind::literal,{"rs_local_domain_optimize",sizeof("rs_local_domain_optimize")-1}};
constexpr atom local_split_keyword{atom_kind::literal,{"rs_local_domain_split",sizeof("rs_local_domain_split")-1}};
constexpr atom local_enrich_begin_shape[]{local_enrich_begin_keyword,opening,
  {atom_kind::native_terminal,{},{},0,0},comma,{atom_kind::native_terminal,{},{},0,1},comma,
  {atom_kind::native_terminal,{},{},1,2},comma,{atom_kind::native_terminal,{},{},1,3},closing};
constexpr atom local_enrich_part_shape[]{local_enrich_part_keyword,opening,
  {atom_kind::native_terminal,{},{},0,0},comma,{atom_kind::native_terminal,{},{},1,1},comma,
  {atom_kind::native_terminal,{},{},1,2},comma,{atom_kind::native_terminal,{},{},1,3},comma,
  {atom_kind::native_terminal,{},{},1,4},comma,{atom_kind::native_terminal,{},{},1,5},comma,
  {atom_kind::native_terminal,{},{},1,6},comma,{atom_kind::native_terminal,{},{},1,7},closing};
constexpr atom local_enrich_end_shape[]{local_enrich_end_keyword,opening,
  {atom_kind::native_terminal,{},{},0,0},comma,{atom_kind::native_terminal,{},{},1,1},closing};
constexpr atom local_sweep_shape[]{local_sweep_keyword,opening,
  {atom_kind::native_terminal,{},{},0,0},comma,{atom_kind::native_terminal,{},{},1,1},comma,
  {atom_kind::native_terminal,{},{},1,2},comma,{atom_kind::native_terminal,{},{},1,3},comma,
  {atom_kind::native_terminal,{},{},1,4},closing};
constexpr atom local_optimize_shape[]{local_optimize_keyword,opening,
  {atom_kind::native_terminal,{},{},0,0},comma,{atom_kind::native_terminal,{},{},1,1},comma,
  {atom_kind::native_terminal,{},{},1,2},comma,{atom_kind::native_terminal,{},{},1,3},comma,
  {atom_kind::native_terminal,{},{},1,4},comma,{atom_kind::native_terminal,{},{},1,5},comma,
  {atom_kind::native_terminal,{},{},1,6},comma,{atom_kind::native_terminal,{},{},1,7},closing};
constexpr atom local_split_shape[]{local_split_keyword,opening,
  {atom_kind::native_terminal,{},{},0,0},comma,{atom_kind::native_terminal,{},{},1,1},comma,
  {atom_kind::native_terminal,{},{},1,2},closing};
constexpr production local_enrichment_productions[]{
  {1,uint64_t{1}<<(stats_kind-1),local_enrich_begin_shape,sizeof(local_enrich_begin_shape)/sizeof(*local_enrich_begin_shape)},
  {2,uint64_t{1}<<(stats_kind-1),local_enrich_part_shape,sizeof(local_enrich_part_shape)/sizeof(*local_enrich_part_shape)},
  {3,uint64_t{1}<<(stats_kind-1),local_enrich_end_shape,sizeof(local_enrich_end_shape)/sizeof(*local_enrich_end_shape)},
  {4,uint64_t{1}<<(stats_kind-1),local_sweep_shape,sizeof(local_sweep_shape)/sizeof(*local_sweep_shape)},
  {5,uint64_t{1}<<(stats_kind-1),local_optimize_shape,sizeof(local_optimize_shape)/sizeof(*local_optimize_shape)},
  {6,uint64_t{1}<<(stats_kind-1),local_split_shape,sizeof(local_split_shape)/sizeof(*local_split_shape)}};
constexpr production local_enrichment_prefixes[]{
  {1,0,&local_enrich_begin_keyword,1},{2,0,&local_enrich_part_keyword,1},
  {3,0,&local_enrich_end_keyword,1},{4,0,&local_sweep_keyword,1},
  {5,0,&local_optimize_keyword,1},{6,0,&local_split_keyword,1}};
constexpr syntax_description local_enrichment_keywords{local_enrichment_prefixes,6,false};
constexpr local_domain_operation local_enrichment_operations[]{
  {object_query::rs_local_domain_enrich_begin,{2,2,0},"rs_local_domain_enrich_begin","expected rs_local_domain_enrich_begin(NAME, SOURCE, REV, WORK)"},
  {object_query::rs_local_domain_enrich_part,{1,7,0},"rs_local_domain_enrich_part","expected rs_local_domain_enrich_part(NAME, REV, PORT, RADIUS, CAP, NEUTRAL, IMPROVING, WORK)"},
  {object_query::rs_local_domain_enrich_end,{1,1,0},"rs_local_domain_enrich_end","expected rs_local_domain_enrich_end(NAME, REV)"},
  {object_query::rs_local_domain_sweep,{1,4,0},"rs_local_domain_sweep","expected rs_local_domain_sweep(NAME, REV, POOL, SWEEPS, WORK)"},
  {object_query::rs_local_domain_optimize,{1,7,0},"rs_local_domain_optimize","expected rs_local_domain_optimize(NAME, REV, STARTS, DEPTH, QUANTA, CUTS, POOL, WORK)"},
  {object_query::rs_local_domain_split,{1,2,0},"rs_local_domain_split","expected rs_local_domain_split(NAME, REV, WORK)"}};
const local_domain_operation* local_enrichment_operation(object_query query) noexcept {
  for(const auto& operation:local_enrichment_operations)if(operation.query==query)return &operation;
  return nullptr;
}
constexpr atom local_session_begin_keyword{atom_kind::literal,{"rs_local_domain_session_begin",sizeof("rs_local_domain_session_begin")-1}};
constexpr atom local_line_begin_keyword{atom_kind::literal,{"rs_local_domain_line_begin",sizeof("rs_local_domain_line_begin")-1}};
constexpr atom local_session_advance_keyword{atom_kind::literal,{"rs_local_domain_session_advance",sizeof("rs_local_domain_session_advance")-1}};
constexpr atom local_session_status_keyword{atom_kind::literal,{"rs_local_domain_session_status",sizeof("rs_local_domain_session_status")-1}};
constexpr atom local_session_discard_keyword{atom_kind::literal,{"rs_local_domain_session_discard",sizeof("rs_local_domain_session_discard")-1}};
constexpr atom local_session_begin_shape[]{local_session_begin_keyword,opening,
  {atom_kind::native_terminal,{},{},0,0},comma,{atom_kind::native_terminal,{},{},1,1},comma,
  {atom_kind::native_terminal,{},{},1,2},comma,{atom_kind::native_terminal,{},{},1,3},comma,
  {atom_kind::native_terminal,{},{},1,4},comma,{atom_kind::native_terminal,{},{},1,5},comma,
  {atom_kind::native_terminal,{},{},1,6},comma,{atom_kind::native_terminal,{},{},1,7},closing};
constexpr atom local_line_begin_shape[]{local_line_begin_keyword,opening,
  {atom_kind::native_terminal,{},{},0,0},comma,{atom_kind::native_terminal,{},{},1,1},comma,
  {atom_kind::native_terminal,{},{},1,2},comma,{atom_kind::native_terminal,{},{},1,3},comma,
  {atom_kind::native_terminal,{},{},1,4},comma,{atom_kind::native_terminal,{},{},1,5},comma,
  {atom_kind::native_terminal,{},{},1,6},comma,{atom_kind::native_terminal,{},{},1,7},closing};
constexpr atom local_session_advance_shape[]{local_session_advance_keyword,opening,
  {atom_kind::native_terminal,{},{},0,0},comma,{atom_kind::native_terminal,{},{},1,1},closing};
constexpr atom local_session_status_shape[]{local_session_status_keyword,opening,{atom_kind::native_terminal,{},{},0,0},closing};
constexpr atom local_session_discard_shape[]{local_session_discard_keyword,opening,{atom_kind::native_terminal,{},{},0,0},closing};
constexpr production local_session_productions[]{
  {1,uint64_t{1}<<(stats_kind-1),local_session_begin_shape,sizeof(local_session_begin_shape)/sizeof(*local_session_begin_shape)},
  {2,uint64_t{1}<<(stats_kind-1),local_session_advance_shape,sizeof(local_session_advance_shape)/sizeof(*local_session_advance_shape)},
  {3,uint64_t{1}<<(stats_kind-1),local_session_status_shape,sizeof(local_session_status_shape)/sizeof(*local_session_status_shape)},
  {4,uint64_t{1}<<(stats_kind-1),local_session_discard_shape,sizeof(local_session_discard_shape)/sizeof(*local_session_discard_shape)},
  {5,uint64_t{1}<<(stats_kind-1),local_line_begin_shape,sizeof(local_line_begin_shape)/sizeof(*local_line_begin_shape)}};
constexpr production local_session_prefixes[]{
  {1,0,&local_session_begin_keyword,1},{2,0,&local_session_advance_keyword,1},
  {3,0,&local_session_status_keyword,1},{4,0,&local_session_discard_keyword,1},{5,0,&local_line_begin_keyword,1}};
constexpr syntax_description local_session_keywords{local_session_prefixes,5,false};
constexpr atom local_carve_keyword{atom_kind::literal,{"rs_local_domain_carve",sizeof("rs_local_domain_carve")-1}};
// Like BEGIN, the first name has an authored role but needs no ninth capture.
constexpr atom local_carve_shape[]{local_carve_keyword,opening,
  {atom_kind::native_terminal,{},{},0,no_capture},comma,{atom_kind::native_terminal,{},{},0,0},comma,
  {atom_kind::native_terminal,{},{},1,1},comma,{atom_kind::native_terminal,{},{},1,2},comma,
  {atom_kind::native_terminal,{},{},1,3},comma,{atom_kind::native_terminal,{},{},1,4},comma,
  {atom_kind::native_terminal,{},{},1,5},comma,{atom_kind::native_terminal,{},{},1,6},comma,
  {atom_kind::native_terminal,{},{},1,7},closing};
constexpr production local_carve_productions[]{
  {1,uint64_t{1}<<(stats_kind-1),local_carve_shape,sizeof(local_carve_shape)/sizeof(*local_carve_shape)}};
constexpr production local_carve_prefixes[]{{1,0,&local_carve_keyword,1}};
constexpr syntax_description local_carve_keywords{local_carve_prefixes,1,false};
constexpr local_domain_operation local_carve_operation{object_query::rs_local_domain_carve,{2,7,0},
  "rs_local_domain_carve","expected rs_local_domain_carve(NAME, ORIGINAL, NORM, MIN, MAX, SEED, W_LIMIT, P_LIMIT, J_LIMIT)"};
static_assert(sizeof(local_carve_shape)/sizeof(*local_carve_shape)<=max_atoms&&8<=max_captures&&1<=max_alternatives);
// Arbitrary induced restrictions use one independent production, preserving
// the existing bounded command families and their native action identities.
constexpr atom local_induced_keyword{atom_kind::literal,{"rs_local_domain_induced",sizeof("rs_local_domain_induced")-1}};
constexpr atom local_induced_shape[]{local_induced_keyword,opening,
  {atom_kind::native_terminal,{},{},0,0},comma,{atom_kind::native_terminal,{},{},1,1},comma,
  {atom_kind::native_terminal,{},{},2,2},comma,{atom_kind::native_terminal,{},{},1,3},closing};
constexpr production local_induced_productions[]{
  {1,uint64_t{1}<<(stats_kind-1),local_induced_shape,sizeof(local_induced_shape)/sizeof(*local_induced_shape)}};
constexpr production local_induced_prefixes[]{{1,0,&local_induced_keyword,1}};
constexpr syntax_description local_induced_keywords{local_induced_prefixes,1,false};
constexpr local_domain_operation local_induced_operation{object_query::rs_local_domain_induced,{1,2,1},
  "rs_local_domain_induced","expected rs_local_domain_induced(NAME, REV, \"MEMBERS\", WORK)"};
static_assert(sizeof(local_induced_shape)/sizeof(*local_induced_shape)<=max_atoms&&4<=max_captures&&1<=max_alternatives);
constexpr atom local_induced_optimize_keyword{atom_kind::literal,{"rs_local_domain_induced_optimize",sizeof("rs_local_domain_induced_optimize")-1}};
constexpr atom local_induced_optimize_shape[]{local_induced_optimize_keyword,opening,
  {atom_kind::native_terminal,{},{},0,0},comma,{atom_kind::native_terminal,{},{},1,1},comma,
  {atom_kind::native_terminal,{},{},1,2},comma,{atom_kind::native_terminal,{},{},1,3},comma,
  {atom_kind::native_terminal,{},{},1,4},closing};
constexpr production local_induced_optimize_productions[]{
  {1,uint64_t{1}<<(stats_kind-1),local_induced_optimize_shape,sizeof(local_induced_optimize_shape)/sizeof(*local_induced_optimize_shape)}};
constexpr production local_induced_optimize_prefixes[]{{1,0,&local_induced_optimize_keyword,1}};
constexpr syntax_description local_induced_optimize_keywords{local_induced_optimize_prefixes,1,false};
constexpr local_domain_operation local_induced_optimize_operation{object_query::rs_local_domain_induced_optimize,{1,4,0},
  "rs_local_domain_induced_optimize","expected rs_local_domain_induced_optimize(NAME, REV, PORT, WORK, PREFIXES)"};
static_assert(sizeof(local_induced_optimize_shape)/sizeof(*local_induced_optimize_shape)<=max_atoms&&5<=max_captures&&1<=max_alternatives);
constexpr local_domain_operation local_session_operations[]{
  {object_query::rs_local_domain_session_begin,{1,7,0},"rs_local_domain_session_begin","expected rs_local_domain_session_begin(NAME, REV, WORK, TRIALS, ROUNDS, QUANTA, SEED, TIERS)"},
  {object_query::rs_local_domain_session_advance,{1,1,0},"rs_local_domain_session_advance","expected rs_local_domain_session_advance(NAME, STEPS)"},
  {object_query::rs_local_domain_session_status,{1,0,0},"rs_local_domain_session_status","expected rs_local_domain_session_status(NAME)"},
  {object_query::rs_local_domain_session_discard,{1,0,0},"rs_local_domain_session_discard","expected rs_local_domain_session_discard(NAME)"},
  {object_query::rs_local_domain_line_begin,{1,7,0},"rs_local_domain_line_begin","expected rs_local_domain_line_begin(NAME, REV, WORK, TRIALS, ROUNDS, QUANTA, SEED, TIERS)"}};
const local_domain_operation* local_session_operation(object_query query) noexcept {
  for(const auto& operation:local_session_operations)if(operation.query==query)return &operation;
  return nullptr;
}
static_assert(sizeof(local_session_begin_shape)/sizeof(*local_session_begin_shape)<=max_atoms&&8<=max_captures&&4<=max_alternatives);
static_assert(sizeof(local_enrich_part_shape)/sizeof(*local_enrich_part_shape)<=max_atoms&&8<=max_captures&&4<=max_alternatives);
static_assert(sizeof(local_optimize_shape)/sizeof(*local_optimize_shape)<=max_atoms&&8<=max_captures&&6<=max_alternatives);
static_assert(sizeof(local_prepare_shape)/sizeof(*local_prepare_shape)<=max_atoms&&8<=max_captures&&8<=max_alternatives);
static_assert(sizeof(local_prepare_first_shape)/sizeof(*local_prepare_first_shape)<=max_atoms);
static_assert(sizeof(local_refine_next_cuts_shape)/sizeof(*local_refine_next_cuts_shape)<=max_atoms);
static_assert(sizeof(local_enrich_shape)/sizeof(*local_enrich_shape)<=max_atoms);
constexpr local_domain_operation local_domain_operations[]{
  {object_query::rs_local_domain_begin,{2,7,0},"rs_local_domain_begin","expected rs_local_domain_begin(NAME, BUILDER, SEED, LOCI, STARTS, W_LIMIT, P_LIMIT, W_SPENT, P_SPENT)"},
  {object_query::rs_local_domain_advance,{1,1,0},"rs_local_domain_advance","expected rs_local_domain_advance(NAME, LOCI)"},
  {object_query::rs_local_domain_status,{1,0,0},"rs_local_domain_status","expected rs_local_domain_status(NAME)"},
  {object_query::rs_local_domain_finish,{2,0,0},"rs_local_domain_finish","expected rs_local_domain_finish(OUT, NAME)"},
  {object_query::rs_local_domain_drop,{1,0,0},"rs_local_domain_drop","expected rs_local_domain_drop(NAME)"},
  {object_query::rs_local_domain_checkpoint,{1,0,1},"rs_local_domain_checkpoint","expected rs_local_domain_checkpoint(NAME, \"PATH\")"},
  {object_query::rs_local_domain_restore,{1,1,1},"rs_local_domain_restore","expected rs_local_domain_restore(NAME, \"PATH\", EXTRA_P)"},
  {object_query::rs_local_domain_query,{1,4,0},"rs_local_domain_query","expected rs_local_domain_query(NAME, EXPECTED_REVISION, WORK, MAX_PREFIXES, MAX_EXTRA_WITNESSES)"}
};
static_assert(8<=max_alternatives&&8<=max_captures&&sizeof(local_domain_begin_shape)/sizeof(*local_domain_begin_shape)<=max_atoms);
constexpr atom bank_checkpoint_work_shape[]{rs_part_bank_checkpoint_keyword,opening,
  {atom_kind::native_terminal,{},{},0,0},comma,{atom_kind::native_terminal,{},{},2,1},comma,
  {atom_kind::native_terminal,{},{},1,2},closing};
constexpr production bank_checkpoint_work_production{1,uint64_t{1}<<(stats_kind-1),bank_checkpoint_work_shape,8};
constexpr syntax_description bank_checkpoint_work_syntax{&bank_checkpoint_work_production,1,true};
constexpr atom score_work_shape[]{rs_score_keyword,opening,
  {atom_kind::native_terminal,{},{},0,0},comma,
  {atom_kind::native_terminal,{},{},1,1},closing};
constexpr production score_work_production{1,uint64_t{1}<<(stats_kind-1),score_work_shape,6};
constexpr syntax_description score_work_syntax{&score_work_production,1,true};
status recognize_score_work(ckit::context& context,size_t begin,size_t end,object_command_syntax& out) noexcept {
  original_arguments arguments{};
  if(compose_original_arguments(context,begin,end,arguments)!=status::matched||arguments.count!=2)return status::no_match;
  out.operation_work=arguments.ranges[1];
  const auto wrapper=context.owner().grammarlet(context.subject().handle,arguments.wrapper.index);
  argument_input input{&context,&arguments,begin,wrapper.first_token,wrapper.first_token+wrapper.token_count-1};
  while(input.first<end&&context.token_at(input.first).kind==ckit::token_kind::newline)++input.first;
  const token_stream stream{&input,input.count(),argument_token};syntax_matches matches{};
  const auto matched=match(score_work_syntax,stream,0,stream.count,matches,{argument_role,&input,2});
  if(matched!=status::matched)return matched==status::invalid||matched==status::exhausted?matched:status::native_error;
  if(matches.count!=1)return status::invalid;
  for(size_t i=0;i<2;++i){const auto& capture=matches.matches[0].captures[i];
    if(!capture.present||capture.begin!=2+2*i||capture.end!=capture.begin+1)return status::invalid;
  }
  out.kind=stats_kind;out.candidates=uint64_t{1}<<(stats_kind-1);out.name_count=1;
  out.names[0]=arguments.ranges[0];return status::matched;
}
status recognize_bank_checkpoint_work(ckit::context& context,size_t begin,size_t end,object_command_syntax& out) noexcept {
  original_arguments arguments{};
  if(compose_original_arguments(context,begin,end,arguments)!=status::matched||arguments.count!=3)return status::no_match;
  const auto third=arguments.ranges[2];
  if(third.end==third.begin+1){const auto token=context.token_at(third.begin);
    if(token.kind==ckit::token_kind::identifier&&(ckit::equal(context.text(token),ckit::literal("continuation"))||
       ckit::equal(context.text(token),ckit::literal("accumulation"))))return status::no_match;
  }
  out.operation_work=third;
  const auto wrapper=context.owner().grammarlet(context.subject().handle,arguments.wrapper.index);
  argument_input input{&context,&arguments,begin,wrapper.first_token,wrapper.first_token+wrapper.token_count-1};
  while(input.first<end&&context.token_at(input.first).kind==ckit::token_kind::newline)++input.first;
  const token_stream stream{&input,input.count(),argument_token};syntax_matches matches{};
  const auto matched=match(bank_checkpoint_work_syntax,stream,0,stream.count,matches,{conditional_argument_role,&input,3});
  if(matched!=status::matched)return matched==status::invalid||matched==status::exhausted?matched:status::native_error;
  if(matches.count!=1)return status::invalid;
  for(size_t i=0;i<3;++i){const auto& capture=matches.matches[0].captures[i];
    if(!capture.present||capture.begin!=2+2*i||capture.end!=capture.begin+1)return status::invalid;
  }
  out.kind=stats_kind;out.candidates=uint64_t{1}<<(stats_kind-1);out.name_count=1;
  out.names[0]=arguments.ranges[0];out.path=arguments.ranges[1];out.operation_work=third;
  out.path_form=context.token_at(out.path.begin).kind==ckit::token_kind::quoted?object_path::quoted:object_path::named;
  return status::matched;
}
status recognize_local_search_file_work(ckit::context& context,size_t begin,size_t end,object_command_syntax& out) noexcept {
  const bool restore=out.query==object_query::rs_locus_search_restore;
  original_arguments arguments{};const auto count=restore?size_t{4}:size_t{3};
  if(compose_original_arguments(context,begin,end,arguments)!=status::matched||arguments.count!=count)return status::no_match;
  out.operation_work=arguments.ranges[count-1];
  const atom shape[]{restore?rs_locus_search_restore_keyword:rs_locus_search_checkpoint_keyword,opening,
    {atom_kind::native_terminal,{},{},0,0},comma,
    {atom_kind::native_terminal,{},{},uint16_t(restore?0:2),1},comma,
    {atom_kind::native_terminal,{},{},uint16_t(restore?2:1),2},
    restore?comma:closing,{atom_kind::native_terminal,{},{},1,3},closing};
  const production row{1,uint64_t{1}<<(stats_kind-1),shape,uint16_t(restore?10:8)};
  const syntax_description description{&row,1,true};
  const auto wrapper=context.owner().grammarlet(context.subject().handle,arguments.wrapper.index);
  argument_input input{&context,&arguments,begin,wrapper.first_token,wrapper.first_token+wrapper.token_count-1};
  while(input.first<end&&context.token_at(input.first).kind==ckit::token_kind::newline)++input.first;
  const token_stream stream{&input,input.count(),argument_token};syntax_matches matches{};
  const auto matched=match(description,stream,0,stream.count,matches,{conditional_argument_role,&input,3});
  if(matched!=status::matched)return matched==status::invalid||matched==status::exhausted?matched:status::native_error;
  if(matches.count!=1)return status::invalid;
  for(size_t i=0;i<count;++i){const auto& capture=matches.matches[0].captures[i];
    if(!capture.present||capture.begin!=2+2*i||capture.end!=capture.begin+1)return status::invalid;}
  out.kind=stats_kind;out.candidates=uint64_t{1}<<(stats_kind-1);out.name_count=restore?2:1;
  out.names[0]=arguments.ranges[0];if(restore)out.names[1]=arguments.ranges[1];
  out.path=arguments.ranges[restore?2:1];out.operation_work=arguments.ranges[count-1];
  out.path_word=restore?9:3;out.path_owner_word=restore?11:7;
  out.path_form=context.token_at(out.path.begin).kind==ckit::token_kind::quoted?object_path::quoted:object_path::named;
  return status::matched;
}

struct object_diagnostic_input {
  token_view cells[12]{};
  token_range arguments[5]{};
  size_t count{};
};
token_view diagnostic_token(void const* opaque, size_t ordinal) noexcept {
  return static_cast<object_diagnostic_input const*>(opaque)->cells[ordinal];
}
// Read-only ERROR LOCATION only, after complete syntax rejection. Reuse coarse
// parentheses to skip nested ranges; do not validate argument types, choose a
// signature, emit facts or provide another acceptance path.
bool diagnostic_ranges(lexical_input const& input, token_stream const& stream,
                       object_diagnostic_input& output) noexcept {
  if (stream.count < 3) return false;
  const auto open = stream.at(stream.user,1), close = stream.at(stream.user,stream.count-1);
  if (open.kind != ckit::token_kind::punctuation || !ckit::equal(open.text,ckit::literal("(")) ||
      close.kind != ckit::token_kind::punctuation || !ckit::equal(close.text,ckit::literal(")"))) return false;
  const auto owner = input.context->subject().handle;
  const auto groups = input.context->owner().grammarlet_count(owner);
  const auto group_end = [&](size_t first) noexcept {
    for (size_t i = 0; i < groups; ++i) {
      const auto group = input.context->owner().grammarlet(owner,i);
      if (group.kind == ckit::grammarlet_kind::parentheses && group.closed && group.first_token == first)
        return group.first_token + group.token_count;
    }
    return size_t{};
  };
  // A trailing second call/group must not masquerade as the first wrapper.
  if (group_end(input.raw(1)) != input.raw(stream.count-1)+1) return false;
  size_t first = 2, names{};
  output.cells[output.count++] = stream.at(stream.user,0);
  output.cells[output.count++] = open;
  const auto append = [&](size_t end) noexcept {
    if (first == end || names == 5) return false;
    output.arguments[names++] = {input.raw(first),input.raw(end-1)+1,true};
    // Multi-token roles cannot be identifiers/quoted paths, but their complete
    // source range must survive as the eventual wrong-role diagnostic anchor.
    output.cells[output.count++] = end == first+1
      ? stream.at(stream.user,first) : token_view{ckit::token_kind::punctuation,{}};
    return true;
  };
  for (size_t cursor = first; cursor < stream.count-1; ++cursor) {
    const auto token = stream.at(stream.user,cursor);
    if (token.kind != ckit::token_kind::punctuation) continue;
    if (ckit::equal(token.text,ckit::literal("("))) {
      const auto after = group_end(input.raw(cursor));
      if (!after) return false;
      while (cursor+1 < stream.count-1 && input.raw(cursor+1) < after) ++cursor;
    } else if (ckit::equal(token.text,ckit::literal(","))) {
      if (!append(cursor)) return false;
      output.cells[output.count++] = token;
      first = cursor+1;
    }
  }
  if (!append(stream.count-1)) return false;
  output.cells[output.count++] = close;
  return true;
}
}

bool local_domain_query(object_query q) noexcept {
  return (q>=object_query::rs_local_domain_begin&&q<=object_query::rs_local_refine_prepared_status)||
    local_experiment_query(q)||local_continued_query(q)||local_enrichment_query(q)||local_session_query(q)||
    q==object_query::rs_local_domain_carve||q==object_query::rs_local_domain_induced||
    q==object_query::rs_local_domain_induced_optimize;
}
local_domain_policy local_domain_command_policy(object_query q) noexcept {
  if(q==object_query::rs_local_domain_induced_optimize)return local_induced_optimize_operation.policy;
  if(q==object_query::rs_local_domain_induced)return local_induced_operation.policy;
  if(q==object_query::rs_local_domain_carve)return local_carve_operation.policy;
  if(const auto* operation=local_session_operation(q))return operation->policy;
  if(const auto* operation=local_enrichment_operation(q))return operation->policy;
  if(const auto* operation=local_continued_operation(q))return operation->policy;
  if(q>=object_query::rs_local_domain_fork&&q<=object_query::rs_local_refine_prepared_status)
    return local_refinement_operations[size_t(q)-size_t(object_query::rs_local_domain_fork)].policy;
  if(q==object_query::rs_local_domain_large_experiment_from_fold||local_scaffold_query(q))return {2,7,1};
  if(local_experiment_query(q))return {1,7,2};
  return local_domain_query(q)?local_domain_operations[size_t(q)-size_t(object_query::rs_local_domain_begin)].policy:local_domain_policy{};
}
const char* local_domain_command_name(object_query q) noexcept {
  if(q==object_query::rs_local_domain_induced_optimize)return local_induced_optimize_operation.name;
  if(q==object_query::rs_local_domain_induced)return local_induced_operation.name;
  if(q==object_query::rs_local_domain_carve)return local_carve_operation.name;
  if(const auto* operation=local_session_operation(q))return operation->name;
  if(const auto* operation=local_enrichment_operation(q))return operation->name;
  if(const auto* operation=local_continued_operation(q))return operation->name;
  if(q>=object_query::rs_local_domain_fork&&q<=object_query::rs_local_refine_prepared_status)
    return local_refinement_operations[size_t(q)-size_t(object_query::rs_local_domain_fork)].name;
  if(q==object_query::rs_local_domain_experiment)return "rs_local_domain_experiment";
  if(q==object_query::rs_local_domain_large_experiment)return "rs_local_domain_large_experiment";
  if(q==object_query::rs_local_domain_large_experiment_from_fold)return "rs_local_domain_large_experiment_from_fold";
  if(q==object_query::rs_local_domain_scaffold)return "rs_local_domain_scaffold";
  if(q==object_query::rs_local_domain_scaffold_spr)return "rs_local_domain_scaffold_spr";
  return local_domain_query(q)?local_domain_operations[size_t(q)-size_t(object_query::rs_local_domain_begin)].name:"invalid_local_domain_command";
}
const char* local_domain_command_signature(object_query q) noexcept {
  if(q==object_query::rs_local_domain_induced_optimize)return local_induced_optimize_operation.signature;
  if(q==object_query::rs_local_domain_induced)return local_induced_operation.signature;
  if(q==object_query::rs_local_domain_carve)return local_carve_operation.signature;
  if(const auto* operation=local_session_operation(q))return operation->signature;
  if(const auto* operation=local_enrichment_operation(q))return operation->signature;
  if(const auto* operation=local_continued_operation(q))return operation->signature;
  if(q>=object_query::rs_local_domain_fork&&q<=object_query::rs_local_refine_prepared_status)
    return local_refinement_operations[size_t(q)-size_t(object_query::rs_local_domain_fork)].signature;
  if(q==object_query::rs_local_domain_experiment)return "expected rs_local_domain_experiment(NAME, \"PB\", \"PLAN\", PRIMARY, SEED, LOCI, W_LIMIT, P_LIMIT, W_SPENT, P_SPENT)";
  if(q==object_query::rs_local_domain_large_experiment)return "expected rs_local_domain_large_experiment(NAME, \"PB\", \"PLAN\", PRIMARY, SEED, LOCI, W_LIMIT, P_LIMIT, W_SPENT, P_SPENT)";
  if(q==object_query::rs_local_domain_large_experiment_from_fold)return "expected rs_local_domain_large_experiment_from_fold(NAME, SOURCE, \"PLAN\", PRIMARY, SEED, LOCI, W_LIMIT, P_LIMIT, W_SPENT, P_SPENT)";
  if(q==object_query::rs_local_domain_scaffold)return "expected rs_local_domain_scaffold(NAME, SOURCE, \"SPEC\", PRIMARY, SEED, LOCI, W_LIMIT, P_LIMIT, W_SPENT, P_SPENT)";
  if(q==object_query::rs_local_domain_scaffold_spr)return "expected rs_local_domain_scaffold_spr(NAME, SOURCE, \"SPEC\", PRIMARY, SEED, LOCI, W_LIMIT, P_LIMIT, W_SPENT, P_SPENT)";
  return local_domain_query(q)?local_domain_operations[size_t(q)-size_t(object_query::rs_local_domain_begin)].signature:"invalid local domain command";
}
ckit::grammar::status recognize_local_domain_command(ckit::context& context,size_t begin,size_t end,
    local_domain_syntax& out) noexcept {
  lexical_input lexical{&context,begin,end};size_t count{};
  for(size_t i=begin;i<end;++i)if(context.token_at(i).kind!=ckit::token_kind::newline)++count;
  const token_stream words{&lexical,count,token_at};syntax_matches prefixes{};
  const auto induced_optimize=match(local_induced_optimize_keywords,words,0,count,prefixes);
  if(induced_optimize==status::matched){
    out={};out.query=object_query::rs_local_domain_induced_optimize;out.problem=context.subject().source;
    if(prefixes.count!=1||prefixes.matches[0].id!=1)return status::invalid;
    original_arguments arguments{};const auto composed=compose_original_arguments(context,begin,end,arguments);
    if(composed!=status::matched){out.problem=arguments.problem;return composed;}
    const auto wrapper=context.owner().grammarlet(context.subject().handle,arguments.wrapper.index);
    argument_input input{&context,&arguments,lexical.raw(0),wrapper.first_token,wrapper.first_token+wrapper.token_count-1};
    const token_stream stream{&input,input.count(),argument_token};syntax_matches matches{};
    const syntax_description description{local_induced_optimize_productions,1,true};
    const auto matched=match(description,stream,0,stream.count,matches,{argument_role,&input,2});
    if(matched!=status::matched)return matched==status::invalid||matched==status::exhausted?matched:status::native_error;
    if(matches.count!=1||matches.matches[0].id!=1||arguments.count!=5)return status::invalid;
    for(size_t i=0;i<arguments.count;++i){const auto& capture=matches.matches[0].captures[i];
      if(!capture.present||capture.begin!=2+2*i||capture.end!=capture.begin+1)return status::invalid;}
    out.names=1;out.numbers=4;out.name_ranges[0]=arguments.ranges[0];
    for(size_t i=0;i<4;++i)out.expressions[i]=arguments.ranges[i+1];
    return status::matched;
  }
  if(induced_optimize!=status::no_match)return induced_optimize;
  prefixes={};
  const auto induced=match(local_induced_keywords,words,0,count,prefixes);
  if(induced==status::matched){
    out={};out.query=object_query::rs_local_domain_induced;out.problem=context.subject().source;
    if(prefixes.count!=1||prefixes.matches[0].id!=1)return status::invalid;
    original_arguments arguments{};const auto composed=compose_original_arguments(context,begin,end,arguments);
    if(composed!=status::matched){out.problem=arguments.problem;return composed;}
    const auto wrapper=context.owner().grammarlet(context.subject().handle,arguments.wrapper.index);
    argument_input input{&context,&arguments,lexical.raw(0),wrapper.first_token,wrapper.first_token+wrapper.token_count-1};
    const token_stream stream{&input,input.count(),argument_token};syntax_matches matches{};
    const syntax_description description{local_induced_productions,1,true};
    const auto matched=match(description,stream,0,stream.count,matches,{local_experiment_role,&input,3});
    if(matched!=status::matched)return matched==status::invalid||matched==status::exhausted?matched:status::native_error;
    if(matches.count!=1||matches.matches[0].id!=1||arguments.count!=4)return status::invalid;
    for(size_t i=0;i<arguments.count;++i){const auto& capture=matches.matches[0].captures[i];
      if(!capture.present||capture.begin!=2+2*i||capture.end!=capture.begin+1)return status::invalid;}
    out.names=1;out.numbers=2;out.strings=1;out.name_ranges[0]=arguments.ranges[0];
    out.expressions[0]=arguments.ranges[1];out.literal=arguments.ranges[2];out.expressions[1]=arguments.ranges[3];
    return status::matched;
  }
  if(induced!=status::no_match)return induced;
  prefixes={};
  const auto carve=match(local_carve_keywords,words,0,count,prefixes);
  if(carve==status::matched){
    out={};out.query=object_query::rs_local_domain_carve;out.problem=context.subject().source;
    if(prefixes.count!=1||prefixes.matches[0].id!=1)return status::invalid;
    original_arguments arguments{};const auto composed=compose_original_arguments(context,begin,end,arguments);
    if(composed!=status::matched){out.problem=arguments.problem;return composed;}
    const auto wrapper=context.owner().grammarlet(context.subject().handle,arguments.wrapper.index);
    argument_input input{&context,&arguments,lexical.raw(0),wrapper.first_token,wrapper.first_token+wrapper.token_count-1};
    const token_stream stream{&input,input.count(),argument_token};syntax_matches matches{};
    const syntax_description description{local_carve_productions,1,true};
    const auto matched=match(description,stream,0,stream.count,matches,{conditional_argument_role,&input,3});
    if(matched!=status::matched)return matched==status::invalid||matched==status::exhausted?matched:status::native_error;
    if(matches.count!=1||matches.matches[0].id!=1||arguments.count!=9)return status::invalid;
    for(size_t i=1;i<arguments.count;++i){const auto& capture=matches.matches[0].captures[i-1];
      if(!capture.present||capture.begin!=2+2*i||capture.end!=capture.begin+1)return status::invalid;}
    out.names=2;out.numbers=7;
    for(size_t i=0;i<2;++i)out.name_ranges[i]=arguments.ranges[i];
    for(size_t i=0;i<7;++i)out.expressions[i]=arguments.ranges[i+2];
    return status::matched;
  }
  if(carve!=status::no_match)return carve;
  prefixes={};
  auto refinement_status=match(local_refinement_keywords,words,0,count,prefixes);bool continued{},enrichment{},session{};
  if(refinement_status==status::no_match){
    prefixes={};refinement_status=match(local_continued_keywords,words,0,count,prefixes);
    continued=refinement_status==status::matched;
  }
  if(refinement_status==status::no_match){
    prefixes={};refinement_status=match(local_enrichment_keywords,words,0,count,prefixes);
    enrichment=refinement_status==status::matched;
  }
  if(refinement_status==status::no_match){
    prefixes={};refinement_status=match(local_session_keywords,words,0,count,prefixes);
    session=refinement_status==status::matched;
  }
  if(refinement_status==status::matched){
    if(prefixes.count!=1||!prefixes.matches[0].id||prefixes.matches[0].id>(session?5u:enrichment?6u:continued?5u:8u))return status::invalid;
    const auto which=size_t(prefixes.matches[0].id-1);
    const auto& op=session?local_session_operations[which]:enrichment?local_enrichment_operations[which]:continued?local_continued_operations[which]:local_refinement_operations[which];
    out={};out.query=op.query;out.problem=context.subject().source;
    original_arguments arguments{};
    const auto composed=op.query==object_query::rs_local_domain_enrich?
      compose_original_arguments(context,begin,end,{},arguments,9):compose_original_arguments(context,begin,end,arguments);
    if(composed!=status::matched){out.problem=arguments.problem;return composed;}
    const auto wrapper=context.owner().grammarlet(context.subject().handle,arguments.wrapper.index);
    argument_input input{&context,&arguments,lexical.raw(0),wrapper.first_token,wrapper.first_token+wrapper.token_count-1};
    const token_stream stream{&input,input.count(),argument_token};syntax_matches matches{};
    const syntax_description description{(session?local_session_productions:enrichment?local_enrichment_productions:continued?local_continued_productions:local_refinement_productions)+which,1,true};
    const auto matched=match(description,stream,0,stream.count,matches,{local_experiment_role,&input,3});
    if(matched!=status::matched)return matched==status::invalid||matched==status::exhausted?matched:status::native_error;
    const auto p=op.policy;if(matches.count!=1||arguments.count!=size_t(p.names+p.numbers+p.strings))return status::invalid;
    for(size_t i=0;i<arguments.count;++i){
      if(op.query==object_query::rs_local_domain_enrich&&i==0)continue;
      const auto& capture=matches.matches[0].captures[op.query==object_query::rs_local_domain_enrich?i-1:i];
      if(!capture.present||capture.begin!=2+2*i||capture.end!=capture.begin+1)return status::invalid;}
    out.names=p.names;out.numbers=p.numbers;out.strings=p.strings;out.name_ranges[0]=arguments.ranges[0];
    if(op.query==object_query::rs_local_domain_enrich||op.query==object_query::rs_local_domain_enrich_begin){out.name_ranges[1]=arguments.ranges[1];
      for(size_t i=0;i<p.numbers;++i)out.expressions[i]=arguments.ranges[i+2];return status::matched;}
    if(op.query==object_query::rs_local_domain_fork){out.literal=arguments.ranges[1];for(size_t i=0;i<4;++i)out.expressions[i]=arguments.ranges[i+2];}
    else if(op.query==object_query::rs_local_domain_refine||local_preparation_query(op.query)){
      out.literal=arguments.ranges[3];out.expressions[0]=arguments.ranges[1];out.expressions[1]=arguments.ranges[2];
      for(size_t i=2;i<p.numbers;++i)out.expressions[i]=arguments.ranges[i+2];}
    else for(size_t i=0;i<p.numbers;++i)out.expressions[i]=arguments.ranges[i+1];
    return status::matched;
  }
  if(refinement_status!=status::no_match)return refinement_status;
  prefixes={};
  const auto experiment_status=match(local_experiment_keywords,words,0,count,prefixes);
  if(experiment_status==status::matched){
    if(prefixes.count!=1||!prefixes.matches[0].id||prefixes.matches[0].id>5)return status::invalid;
    const auto which=size_t(prefixes.matches[0].id-1);
    const bool from_fold=which>=2;
    out={};out.query=which==4?object_query::rs_local_domain_scaffold_spr:which==3?object_query::rs_local_domain_scaffold:from_fold?object_query::rs_local_domain_large_experiment_from_fold:
      which?object_query::rs_local_domain_large_experiment:object_query::rs_local_domain_experiment;out.problem=context.subject().source;
    original_arguments arguments{};
    const auto composed=compose_original_arguments(context,begin,end,{},arguments,10);
    if(composed!=status::matched){out.problem=arguments.problem;return composed;}
    if(arguments.count!=10)return status::native_error;
    const auto wrapper=context.owner().grammarlet(context.subject().handle,arguments.wrapper.index);
    argument_input input{&context,&arguments,lexical.raw(0),wrapper.first_token,wrapper.first_token+wrapper.token_count-1};
    const token_stream stream{&input,input.count(),argument_token};syntax_matches matches{};
    const syntax_description description{local_experiment_productions+which,1,true};
    const auto matched=match(description,stream,0,stream.count,matches,{local_experiment_role,&input,3});
    if(matched!=status::matched)return matched==status::invalid||matched==status::exhausted?matched:status::native_error;
    if(matches.count!=1||matches.matches[0].id!=which+1)return status::invalid;
    for(size_t i=2;i<10;++i){const auto& capture=matches.matches[0].captures[i-2];
      if(!capture.present||capture.begin!=2+2*i||capture.end!=capture.begin+1)return status::invalid;}
    out.names=from_fold?2:1;out.numbers=7;out.strings=from_fold?1:2;out.name_ranges[0]=arguments.ranges[0];
    if(from_fold)out.name_ranges[1]=arguments.ranges[1];
    out.literal=arguments.ranges[from_fold?2:1];out.experiment_plan=arguments.ranges[2];
    for(size_t i=0;i<7;++i)out.expressions[i]=arguments.ranges[i+3];
    return status::matched;
  }
  if(experiment_status!=status::no_match)return experiment_status;
  prefixes={};
  const auto targeted=match(local_domain_keywords,words,0,count,prefixes);
  if(targeted!=status::matched)return targeted;
  if(prefixes.count!=1||!prefixes.matches[0].id||prefixes.matches[0].id>8)return status::invalid;
  const auto index=size_t(prefixes.matches[0].id-1);const auto& op=local_domain_operations[index];
  out={};out.query=op.query;out.problem=context.subject().source;
  original_arguments arguments{};const auto composed=compose_original_arguments(context,begin,end,arguments);
  if(composed!=status::matched){out.problem=arguments.problem;return composed;}
  const auto wrapper=context.owner().grammarlet(context.subject().handle,arguments.wrapper.index);
  argument_input input{&context,&arguments,lexical.raw(0),wrapper.first_token,wrapper.first_token+wrapper.token_count-1};
  const token_stream stream{&input,input.count(),argument_token};syntax_matches matches{};
  const syntax_description description{local_domain_productions+index,1,true};
  const auto matched=match(description,stream,0,stream.count,matches,{conditional_argument_role,&input,3});
  if(matched!=status::matched)return matched==status::invalid||matched==status::exhausted?matched:status::native_error;
  const auto policy=op.policy;
  if(matches.count!=1||matches.matches[0].id!=index+1||arguments.count!=size_t(policy.names+policy.numbers+policy.strings))
    return status::invalid;
  for(size_t i=0;i<arguments.count;++i){
    // The uncaptured first BEGIN name has already passed its authored role.
    if(index==0&&i==0)continue;
    const auto& capture=matches.matches[0].captures[index==0?i-1:i];
    if(!capture.present||capture.begin!=2+2*i||capture.end!=capture.begin+1)return status::invalid;
  }
  out.names=policy.names;out.numbers=policy.numbers;out.strings=policy.strings;
  for(size_t i=0;i<policy.names;++i)out.name_ranges[i]=arguments.ranges[i];
  if(policy.strings)out.literal=arguments.ranges[policy.names];
  for(size_t i=0;i<policy.numbers;++i)out.expressions[i]=arguments.ranges[policy.names+policy.strings+i];
  return status::matched;
}

const char* conditional_chart_command_name(object_query q) noexcept {
  for(const auto& op:conditional_operations)if(op.query==q)return op.name;
  return "invalid_conditional_chart_command";
}
const char* plateau_command_signature() noexcept {
  return "expected optimize(SOURCE, OUT [, SPR_SECONDS, SECONDS, MEMORY_MIB, SEED [, CPU0, CPU1, CPU2, CPU3]])";
}
ckit::grammar::status recognize_plateau_command(ckit::context& context,size_t begin,size_t end,
    plateau_command_syntax& out) noexcept {
  out={};out.problem=context.subject().source;
  if(begin==end)return status::no_match;
  lexical_input lexical{&context,begin,end};
  const token_stream lexical_stream{&lexical,1,token_at};syntax_matches prefixes{};
  const auto targeted=match(plateau_keywords,lexical_stream,0,1,prefixes);
  if(targeted!=status::matched)return targeted;
  original_arguments arguments{};
  const auto composed=compose_original_arguments(context,begin,end,{},arguments,10);
  if(composed!=status::matched){out.problem=arguments.problem;return composed;}
  const auto wrapper=context.owner().grammarlet(context.subject().handle,arguments.wrapper.index);
  argument_input input{&context,&arguments,lexical.raw(0),wrapper.first_token,wrapper.first_token+wrapper.token_count-1};
  const token_stream stream{&input,input.count(),argument_token};syntax_matches matches{};
  const auto matched=match(plateau_syntax,stream,0,stream.count,matches,{conditional_argument_role,&input,3});
  if(matched!=status::matched)return matched==status::no_match?status::native_error:matched;
  if(matches.count!=1||matches.matches[0].id!=arguments.count)return status::invalid;
  out.paths[0]=arguments.ranges[0];out.paths[1]=arguments.ranges[1];
  out.number_count=arguments.count-2;
  for(size_t i=0;i<out.number_count;++i)out.numbers[i]=arguments.ranges[i+2];
  return status::matched;
}
const char* conditional_chart_command_signature(object_query q) noexcept {
  for(const auto& op:conditional_operations)if(op.query==q)return op.signature;
  return "invalid conditional chart command";
}
ckit::grammar::status recognize_conditional_chart_command(ckit::context& context,size_t begin,size_t end,
    conditional_chart_syntax& out) noexcept {
  lexical_input lexical{&context,begin,end};size_t count{};
  for(size_t i=begin;i<end;++i)if(context.token_at(i).kind!=ckit::token_kind::newline)++count;
  const token_stream lexical_stream{&lexical,count,token_at};syntax_matches prefixes{};
  auto targeted=match(conditional_keywords,lexical_stream,0,count,prefixes);
  if(targeted==status::no_match)
    targeted=match(conditional_accumulation_keywords,lexical_stream,0,count,prefixes);
  if(targeted!=status::matched)return targeted;
  if(prefixes.count!=1||!prefixes.matches[0].id||prefixes.matches[0].id>19)return status::invalid;
  const auto& op=conditional_operations[prefixes.matches[0].id-1];
  out={};out.query=op.query;out.problem=context.subject().source;
  original_arguments arguments{};const auto composed=compose_original_arguments(context,begin,end,arguments);
  if(composed!=status::matched){out.problem=arguments.problem;return composed;}
  const auto wrapper=context.owner().grammarlet(context.subject().handle,arguments.wrapper.index);
  argument_input input{&context,&arguments,lexical.raw(0),wrapper.first_token,wrapper.first_token+wrapper.token_count-1};
  const token_stream stream{&input,input.count(),argument_token};syntax_matches matches{};
  const auto matched=match(op.syntax,stream,0,stream.count,matches,{conditional_argument_role,&input,3});
  if(matched!=status::matched)return matched==status::invalid||matched==status::exhausted?matched:status::native_error;
  if(matches.count!=1||arguments.count!=size_t(op.names+op.numbers+op.strings))return status::invalid;
  out.names=op.names;out.numbers=op.numbers;out.strings=op.strings;
  for(size_t i=0;i<arguments.count;++i){const auto& capture=matches.matches[0].captures[i];
    if(!capture.present||capture.begin!=2+2*i||capture.end!=capture.begin+1)return status::invalid;
    if(i<op.names)out.name_ranges[i]=arguments.ranges[i];
    else if(i<size_t(op.names+op.numbers))out.expressions[i-op.names]=arguments.ranges[i];
    else out.literals[i-op.names-op.numbers]=arguments.ranges[i];
  }
  return status::matched;
}

ckit::grammar::syntax_description const& argument_boundary_syntax() noexcept {
  return boundary_syntax;
}

ckit::grammar::status recognize_argument_component(token_stream const& stream,
    size_t first, uint32_t& component) noexcept {
  syntax_matches matches{};
  const auto result = match(boundary_syntax,stream,first,stream.count,matches,
                            {boundary_token,nullptr,4});
  if (result != status::matched) return result;
  if (!matches.count) return status::invalid;
  component = matches.matches[0].id; // Authored punctuation precedes OTHER.
  return status::matched;
}

ckit::grammar::status compose_original_arguments(ckit::context& context,
    size_t begin, size_t end, original_arguments& output) noexcept {
  return compose_original_arguments(context,begin,end,{},output);
}

ckit::grammar::status compose_original_arguments(ckit::context& context,
    size_t begin, size_t end, ckit::grammarlet_handle expected_parent,
    original_arguments& output) noexcept {
  return compose_original_arguments(context,begin,end,expected_parent,output,9);
}
ckit::grammar::status compose_original_arguments(ckit::context& context,
    size_t begin,size_t end,ckit::grammarlet_handle expected_parent,
    original_arguments& output,size_t maximum) noexcept {
  output = {}; output.problem = context.subject().source;
  if(!maximum||maximum>10)return status::native_error;
  if (begin >= end || end > context.token_count()) return status::native_error;
  if (expected_parent)
    output.problem = {context.token_at(begin).source.begin,context.token_at(end-1).source.end};
  const auto meaningful = [&](size_t first, size_t last) noexcept {
    while (first < last && context.token_at(first).kind == ckit::token_kind::newline) ++first;
    return first;
  };
  begin = meaningful(begin,end);
  if (begin == end) return status::native_error;
  while (end > begin && context.token_at(end-1).kind == ckit::token_kind::newline) --end;
  const auto opening_at = meaningful(begin+1,end);
  if (opening_at == end) return status::native_error;
  const auto owner = context.subject().handle;
  const auto group_count = context.owner().grammarlet_count(owner);
  if(!group_count||group_count>__UINT32_MAX__||group_count-1>context.token_count())
    return status::native_error;
  // Bounded transient parser metadata, not a scientific workspace allocation.
  // Owned arrays supply contiguous live entries; raw graph storage is read
  // solely through its checked descriptor API and has no data() assumption.
  ogi::owned_object_array<ckit::structural_group_index_entry> group_scratch;
  const ogi::byte_callback_allocator provider{nullptr,
    [](void*,size_t bytes) noexcept -> void* {return malloc(bytes);},
    [](void*,void* bytes) noexcept {free(bytes);}};
  if(!group_scratch.try_allocate(group_count,provider))return status::exhausted;
  for(size_t i=0;i<group_count;++i)if(!group_scratch.try_emplace_back())return status::exhausted;
  struct raw_groups {ckit::graph const* graph;ckit::region_handle owner;};
  const raw_groups source{&context.owner(),owner};
  const auto read_group=[](void const* opaque,size_t ordinal,
      ckit::structural_group_descriptor& out) noexcept {
    const auto& source=*static_cast<raw_groups const*>(opaque);
    const auto group=source.graph->grammarlet(source.owner,ordinal);
    if(!group.handle||group.handle.owner!=source.owner||group.handle.index!=ordinal||
       (group.parent&&group.parent.owner!=source.owner))return false;
    out={group.first_token,group.token_count,
      group.parent?group.parent.index:ckit::no_structural_group,group.kind,group.closed};
    return true;
  };
  ckit::structural_group_index groups;
  if(ckit::build_structural_group_index(context.token_count(),
       {&source,group_count,read_group},group_scratch.data(),group_scratch.size(),groups)
       !=ckit::group_index_status::ready)return status::native_error;
  const auto wrapper_id=groups.opening(opening_at,ckit::grammarlet_kind::parentheses);
  const auto* wrapper=groups.group(wrapper_id);
  if (!wrapper || !wrapper->closed || wrapper->parent==ckit::no_structural_group)
    return status::native_error;
  if (expected_parent ? !(expected_parent.owner==owner&&wrapper->parent==expected_parent.index)
      : groups.group(wrapper->parent)->kind != ckit::grammarlet_kind::region)
    return status::native_error;
  if (wrapper->first_token+wrapper->token_count != end) {
    if (wrapper->first_token+wrapper->token_count > end ||
        !boundary_token(nullptr,2,{&context,context.token_count(),raw_argument_token},end-1))
      return status::native_error;
    // A sibling suffix is NEVER accepted: the SAME traversal below encounters
    // this wrapper's depth-zero close. Earlier empty/cap failures keep their
    // original priority; no separate error walker or fabricated wrapper exists.
  }
  original_arguments prepared{}; prepared.wrapper = {owner,wrapper_id};
  const token_stream stream{&context,context.token_count(),raw_argument_token};
  const auto closing_at = end-1;
  size_t first = opening_at+1, depth{};
  auto current = wrapper_id;
  const auto append = [&](size_t last) noexcept {
    const auto start = meaningful(first,last);
    while (last > start && context.token_at(last-1).kind == ckit::token_kind::newline) --last;
    if (start == last || prepared.count == maximum) return false;
    prepared.ranges[prepared.count++] = {start,last,true};
    return true;
  };
  for (size_t cursor = first; cursor < closing_at; ++cursor) {
    uint32_t component{};
    const auto classified = recognize_argument_component(stream,cursor,component);
    if (classified != status::matched) return classified;
    switch (argument_boundary_semantics(component,depth != 0)) {
      case argument_action::keep: break;
      case argument_action::enter: {
        const auto id=groups.opening(cursor,ckit::grammarlet_kind::parentheses);
        const auto* group=groups.group(id);
        if (!group || !group->closed || group->first_token+group->token_count > closing_at ||
            groups.ancestor(id,ckit::grammarlet_kind::parentheses)!=current) return status::native_error;
        current = id; ++depth; break;
      }
      case argument_action::leave: {
        const auto* group=groups.group(current);
        if (!group || group->first_token+group->token_count != cursor+1) return status::native_error;
        current = groups.ancestor(current,ckit::grammarlet_kind::parentheses); --depth; break;
      }
      case argument_action::separate:
        if (!append(cursor)) return status::native_error;
        if (prepared.count < maximum) prepared.separators[prepared.count-1] = cursor;
        first = cursor+1; break;
      case argument_action::reject:
        output.problem = context.token_at(cursor).source; return status::native_error;
    }
  }
  if (depth || current != wrapper_id) return status::native_error;
  if (meaningful(first,closing_at) != closing_at && !append(closing_at)) return status::native_error;
  // A separator followed only by whitespace is not an empty argument list.
  if (prepared.count && meaningful(first,closing_at) == closing_at) return status::native_error;
  output = prepared;
  return status::matched;
}

bool rs_locus_round_query(object_query query) noexcept {
  return query==object_query::rs_locus_round||query==object_query::rs_locus_round_protected;
}
bool rs_locus_search_query(object_query query) noexcept {
  return query==object_query::rs_locus_search||query==object_query::rs_locus_search_begin;
}
bool rs_part_bank_begin_query(object_query query) noexcept {
  return query==object_query::rs_part_bank_begin||query==object_query::rs_part_bank_begin_partitioned;
}
bool rs_part_bank_triple_query(object_query query) noexcept {
  return query==object_query::rs_part_bank_triple||query==object_query::rs_part_bank_triple_bnb||query==object_query::rs_part_bank_triple_global_bnb;
}
bool rs_part_query(object_query query) noexcept {
  switch(query){
    case object_query::rs_locus_round_protected:
    case object_query::rs_locus_round:
    case object_query::rs_locus_search:
    case object_query::rs_locus_search_begin:
    case object_query::rs_locus_spr:
    case object_query::rs_part_display:case object_query::rs_part_joint:
    case object_query::rs_part_bnb:case object_query::rs_part_bnb_cached:
    case object_query::rs_part_bnb_cached_early:case object_query::rs_part_joint3:
    case object_query::rs_part_bnb_cached_early3:case object_query::rs_part_bnb3:
    case object_query::rs_part_bnb_cached3:case object_query::rs_part_bank_begin:
    case object_query::rs_part_bank_begin_partitioned:case object_query::rs_part_bank_pair:case object_query::rs_part_bank_pair_bnb:
    case object_query::rs_part_bank_pair_bnb_cached:case object_query::rs_part_bank_pair_bnb_cached_early:
     case object_query::rs_part_bank_add_pair:case object_query::rs_part_bank_triple:case object_query::rs_part_bank_triple_global_bnb:case object_query::rs_part_bank_triple_bnb:return true;
    default:return false;
  }
}
bool rs_part_bank_query(object_query query) noexcept {
  switch(query){
    case object_query::rs_part_bank_begin:
    case object_query::rs_part_bank_begin_partitioned:
    case object_query::rs_part_bank_add:
    case object_query::rs_part_bank_round:
    case object_query::rs_part_bank_round_continue:
    case object_query::rs_part_bank_add_pair:
    case object_query::rs_part_bank_joint:
    case object_query::rs_part_bank_pair:
     case object_query::rs_part_bank_triple:case object_query::rs_part_bank_triple_global_bnb:case object_query::rs_part_bank_triple_bnb:
    case object_query::rs_part_bank_pair_bnb:
    case object_query::rs_part_bank_pair_bnb_cached:
    case object_query::rs_part_bank_pair_bnb_cached_early:
    case object_query::rs_part_bank_bnb:
    case object_query::rs_part_bank_bnb_cached:
    case object_query::rs_part_bank_bnb_cached_early:
    case object_query::rs_part_bank_stats:
    case object_query::rs_part_bank_accumulation_status:
    case object_query::rs_part_bank_retire:
      return true;
    default:return false;
  }
}
ckit::grammar::status recognize_part_anchor(ckit::context& context,
    token_range range,ckit::grammarlet_handle expected_parent,part_anchor_syntax& output) noexcept {
  output={};output.problem=context.subject().source;
  if(!range.present||range.begin>=range.end||range.end>context.token_count())return status::native_error;
  while(range.begin<range.end&&context.token_at(range.begin).kind==ckit::token_kind::newline)++range.begin;
  while(range.end>range.begin&&context.token_at(range.end-1).kind==ckit::token_kind::newline)--range.end;
  if(range.begin==range.end)return status::no_match;
  const auto first=context.token_at(range.begin);
  if(first.kind!=ckit::token_kind::identifier||!ckit::equal(context.text(first),ckit::literal("clade")))
    return status::no_match;
  size_t opening_at=range.begin+1;
  while(opening_at<range.end&&context.token_at(opening_at).kind==ckit::token_kind::newline)++opening_at;
  if(opening_at==range.end)return status::no_match;
  const auto next=context.token_at(opening_at);
  if(next.kind!=ckit::token_kind::punctuation||!ckit::equal(context.text(next),ckit::literal("(")))
    return status::no_match;
  output.problem={first.source.begin,context.token_at(range.end-1).source.end};
  if(!expected_parent)return status::native_error;
  original_arguments arguments{};
  const auto composed=compose_original_arguments(context,range.begin,range.end,expected_parent,arguments);
  if(composed!=status::matched){output.problem=arguments.problem;return composed;}
  const auto wrapper=context.owner().grammarlet(context.subject().handle,arguments.wrapper.index);
  argument_input input{&context,&arguments,range.begin,wrapper.first_token,wrapper.first_token+wrapper.token_count-1};
  const token_stream stream{&input,input.count(),argument_token};syntax_matches matches{};
  const auto matched=match(part_anchor_inner,stream,0,stream.count,matches,{argument_role,&input,2});
  if(matched==status::invalid||matched==status::exhausted)return matched;
  if(matched!=status::matched)return status::native_error;
  if(matches.count!=1||matches.matches[0].id!=1)return status::invalid;
  for(size_t i=0;i<2;++i){const auto& capture=matches.matches[0].captures[i];
    if(!capture.present||capture.begin!=2+2*i||capture.end!=capture.begin+1)return status::invalid;}
  const auto name_range=arguments.ranges[0];
  if(name_range.end!=name_range.begin+1||context.token_at(name_range.begin).kind!=ckit::token_kind::quoted){
    output.problem={context.token_at(name_range.begin).source.begin,context.token_at(name_range.end-1).source.end};
    return status::native_error;
  }
  output.name=name_range;output.leaves=arguments.ranges[1];return status::matched;
}
const char* part_anchor_signature() noexcept {return "expected clade(\"FULL_LOGICAL_NAME\",PART_LEAVES)";}

ckit::grammar::status recognize_prepared_subdags_command(ckit::context& context,
    size_t begin, size_t end, prepared_subdags_command_syntax& output) noexcept {
  lexical_input lexical{&context,begin,end}; size_t count{};
  for (size_t i=begin;i<end;++i) if (context.token_at(i).kind!=ckit::token_kind::newline) ++count;
  const token_stream words{&lexical,count,token_at}; syntax_matches prefix{};
  const auto targeted=match(prepared_subdags_keywords,words,0,count,prefix);
  if (targeted!=status::matched) return targeted;
  output={}; output.problem=context.subject().source;
  if (prefix.count!=1) return status::invalid;
  original_arguments arguments{};
  const auto composed=compose_original_arguments(context,begin,end,arguments);
  if (composed!=status::matched) { output.problem=arguments.problem; return composed; }
  const auto wrapper=context.owner().grammarlet(context.subject().handle,arguments.wrapper.index);
  // Whole original roles only; all EDGE syntax certificates precede NAME checks.
  argument_input input{&context,&arguments,lexical.raw(0),wrapper.first_token,
    wrapper.first_token+wrapper.token_count-1,true};
  const token_stream stream{&input,input.count(),argument_token}; syntax_matches matches{};
  const auto matched=match(prepared_subdags_syntax,stream,0,stream.count,matches,{argument_role,&input,2});
  if (matched==status::invalid || matched==status::exhausted) return matched;
  if (matched!=status::matched) return status::native_error;
  if (matches.count!=1 || !matches.matches[0].id || matches.matches[0].id>3) return status::invalid;
  prepared_subdags_command_syntax prepared{};
  prepared.outer=arguments; prepared.candidates=matches.matches[0].candidates;
  prepared.edge_count=matches.matches[0].id; prepared.name_count=prepared.edge_count+2;
  const auto roles=size_t(2+2*prepared.edge_count);
  if (arguments.count!=roles) return status::invalid;
  for (size_t i=0;i<roles;++i) {
    const auto& capture=matches.matches[0].captures[i];
    if (!capture.present || capture.begin!=2+2*i || capture.end!=capture.begin+1) return status::invalid;
    if (i<3) prepared.names[i]=arguments.ranges[i];
    else if (i%2) prepared.source_edges[(i-3)/2]=arguments.ranges[i];
    else prepared.names[i/2+1]=arguments.ranges[i];
  }
  output=prepared; return status::matched;
}
const char* prepared_subdags_command_signature() noexcept {
  return "expected merge_subdags_final_prepared(DEST,BASE,D0,E0[,D1,E1[,D2,E2]])";
}
ckit::grammar::status recognize_optimize_command(ckit::context& context,
    size_t begin, size_t end, optimize_command_syntax& output) noexcept {
  lexical_input lexical{&context,begin,end}; size_t count{};
  for (size_t i=begin;i<end;++i) if (context.token_at(i).kind!=ckit::token_kind::newline) ++count;
  const token_stream words{&lexical,count,token_at}; syntax_matches prefix{};
  const auto targeted=match(optimize_keywords,words,0,count,prefix);
  if (targeted!=status::matched) return targeted;
  output={}; output.problem=context.subject().source;
  if (prefix.count!=1) return status::invalid;
  original_arguments arguments{};
  const auto composed=compose_original_arguments(context,begin,end,arguments);
  if (composed!=status::matched) { output.problem=arguments.problem; return composed; }
  const auto wrapper=context.owner().grammarlet(context.subject().handle,arguments.wrapper.index);
  // Admit only the WHOLE role structure here. NAME bytes are checked after
  // every original numeric range has its independent NO-FOLD certificate.
  argument_input input{&context,&arguments,lexical.raw(0),wrapper.first_token,
    wrapper.first_token+wrapper.token_count-1,true};
  const token_stream stream{&input,input.count(),argument_token}; syntax_matches matches{};
  const auto matched=match(optimize_outer_syntax,stream,0,stream.count,matches,{argument_role,&input,2});
  if (matched==status::invalid || matched==status::exhausted) return matched;
  if (matched!=status::matched) return status::native_error;
  if (matches.count!=1) return status::invalid;
  optimize_command_syntax prepared{}; prepared.outer=arguments; prepared.candidates=matches.matches[0].candidates;
  for (size_t i=0;i<6;++i) {
    const auto& capture=matches.matches[0].captures[i];
    if (!capture.present || capture.begin!=2+2*i || capture.end!=capture.begin+1) return status::invalid;
    if (!i) prepared.name=arguments.ranges[i];
    else if (i<4) prepared.expressions[i-1]=arguments.ranges[i];
    else if (i==4) prepared.sampling_range=arguments.ranges[i];
    else prepared.rounds_range=arguments.ranges[i];
  }
  output=prepared; return status::matched;
}
ckit::grammar::status recognize_optimize_random_command(ckit::context& context,
    size_t begin, size_t end, optimize_random_command_syntax& output) noexcept {
  lexical_input lexical{&context,begin,end}; size_t count{};
  for (size_t i=begin;i<end;++i) if (context.token_at(i).kind!=ckit::token_kind::newline) ++count;
  const token_stream words{&lexical,count,token_at}; syntax_matches prefix{};
  const auto targeted=match(optimize_random_keywords,words,0,count,prefix);
  if (targeted!=status::matched) return targeted;
  output={}; output.problem=context.subject().source;
  if (prefix.count!=1) return status::invalid;
  output.kind=prefix.matches[0].id;
  original_arguments arguments{};
  const auto composed=compose_original_arguments(context,begin,end,arguments);
  if (composed!=status::matched) { output.problem=arguments.problem; return composed; }
  const auto wrapper=context.owner().grammarlet(context.subject().handle,arguments.wrapper.index);
  // Whole original roles; each expression receives its NO-FOLD check before NAME.
  argument_input input{&context,&arguments,lexical.raw(0),wrapper.first_token,
    wrapper.first_token+wrapper.token_count-1,true};
  const token_stream stream{&input,input.count(),argument_token}; syntax_matches matches{};
  const auto matched=match(optimize_random_outer_syntax,stream,0,stream.count,matches,{argument_role,&input,2});
  if (matched==status::invalid || matched==status::exhausted) return matched;
  if (matched!=status::matched) return status::native_error;
  if (matches.count!=1) return status::invalid;
  optimize_random_command_syntax prepared{}; prepared.kind=matches.matches[0].id;
  prepared.outer=arguments; prepared.candidates=matches.matches[0].candidates;
  for (size_t i=0;i<6;++i) {
    const auto& capture=matches.matches[0].captures[i];
    if (!capture.present || capture.begin!=2+2*i || capture.end!=capture.begin+1) return status::invalid;
    if (!i) prepared.name=arguments.ranges[i];
    else if (i<4) prepared.expressions[i-1]=arguments.ranges[i];
    else if (i==4) prepared.sampling_range=arguments.ranges[i];
    else prepared.random_range=arguments.ranges[i];
  }
  output=prepared; return status::matched;
}
const char* optimize_random_command_signature(uint64_t kind) noexcept {
  return kind==merger_optimize_random_begin_kind
    ? "expected merger_optimize_random_begin(M,SAMPLE_SEED,MOVE_SEED,START,sampling,random)"
    : "expected merger_optimize_random(M,SAMPLE_SEED,MOVE_SEED,START,sampling,random)";
}
const char* optimize_random_signature(uint64_t kind) noexcept {
  return kind==merger_optimize_random_begin_kind ? "expected random(TOTAL,PATIENCE,ALTERNATIVES,TOTAL_ATTEMPTS)"
    : "expected random(ITERATIONS,PATIENCE,ALTERNATIVES,TOTAL_ATTEMPTS)";
}
ckit::grammar::status recognize_optimize_random(ckit::context& context,
    token_range range, ckit::grammarlet_handle expected_parent, optimize_random_syntax& output) noexcept {
  output={}; output.problem=context.subject().source;
  if (!range.present || range.begin>=range.end || range.end>context.token_count() || !expected_parent)
    return status::native_error;
  output.problem={context.token_at(range.begin).source.begin,context.token_at(range.end-1).source.end};
  original_arguments arguments{};
  const auto composed=compose_original_arguments(context,range.begin,range.end,expected_parent,arguments);
  if (composed!=status::matched) { output.problem=arguments.problem; return composed; }
  const auto wrapper=context.owner().grammarlet(context.subject().handle,arguments.wrapper.index);
  argument_input input{&context,&arguments,range.begin,wrapper.first_token,wrapper.first_token+wrapper.token_count-1};
  const token_stream stream{&input,input.count(),argument_token}; syntax_matches matches{};
  const auto matched=match(optimize_random_inner,stream,0,stream.count,matches,{argument_role,&input,2});
  if (matched==status::invalid || matched==status::exhausted) return matched;
  if (matched!=status::matched) return status::native_error;
  if (matches.count!=1 || matches.matches[0].id!=1) return status::invalid;
  optimize_random_syntax prepared{}; prepared.inner=arguments;
  for (size_t i=0;i<4;++i) {
    const auto& capture=matches.matches[0].captures[i];
    if (!capture.present || capture.begin!=2+2*i || capture.end!=capture.begin+1) return status::invalid;
    prepared.expressions[i]=arguments.ranges[i];
  }
  output=prepared; return status::matched;
}
ckit::grammar::status recognize_optimize_session_command(ckit::context& context,
    size_t begin, size_t end, optimize_session_command_syntax& output) noexcept {
  lexical_input lexical{&context,begin,end}; size_t count{};
  for (size_t i=begin;i<end;++i) if (context.token_at(i).kind!=ckit::token_kind::newline) ++count;
  const token_stream words{&lexical,count,token_at}; syntax_matches prefix{};
  const auto targeted=match(optimize_session_keywords,words,0,count,prefix);
  if (targeted!=status::matched) return targeted;
  output={}; output.problem=context.subject().source;
  if (prefix.count!=1) return status::invalid;
  output.kind=prefix.matches[0].id;
  original_arguments arguments{};
  const auto composed=compose_original_arguments(context,begin,end,arguments);
  if (composed!=status::matched) { output.problem=arguments.problem; return composed; }
  const auto wrapper=context.owner().grammarlet(context.subject().handle,arguments.wrapper.index);
  argument_input input{&context,&arguments,lexical.raw(0),wrapper.first_token,
    wrapper.first_token+wrapper.token_count-1,true};
  const token_stream stream{&input,input.count(),argument_token}; syntax_matches matches{};
  const auto& description=output.kind==merger_optimize_drift_begin_kind
    ? optimize_drift_session_outer : optimize_session_outer;
  const auto matched=match(description,stream,0,stream.count,matches,{argument_role,&input,2});
  if (matched==status::invalid || matched==status::exhausted) return matched;
  if (matched!=status::matched) return status::native_error;
  if (matches.count!=1) return status::invalid;
  optimize_session_command_syntax prepared{};
  prepared.kind=matches.matches[0].id; prepared.outer=arguments; prepared.candidates=matches.matches[0].candidates;
  const bool drift=prepared.kind==merger_optimize_drift_begin_kind;
  const bool counted=(prepared.kind==merger_optimize_begin_kind && arguments.count==7) || (drift && arguments.count==8);
  const size_t roles=drift ? (counted ? 8 : 7)
    : prepared.kind==merger_optimize_begin_kind ? (counted ? 7 : 6) : prepared.kind==merger_optimize_step_kind ? 2 : 1;
  for (size_t i=0;i<roles;++i) {
    const auto& capture=matches.matches[0].captures[i];
    if (!capture.present || capture.begin!=2+2*i || capture.end!=capture.begin+1) return status::invalid;
    if (!i) prepared.name=arguments.ranges[i];
    else if (i<4) prepared.expressions[i-1]=arguments.ranges[i];
    else if (i==4) prepared.sampling_range=arguments.ranges[i];
    else if (i==5) prepared.rounds_range=arguments.ranges[i];
    else if (drift && i==6) prepared.drift_range=arguments.ranges[i];
    else prepared.count_range=arguments.ranges[i];
  }
  output=prepared; return status::matched;
}
const char* optimize_session_command_signature(uint64_t kind) noexcept {
  return kind==merger_optimize_drift_begin_kind ? "expected merger_optimize_drift_begin(M,S,I,L,sampling,rounds,drift[,COUNT])"
    : kind==merger_optimize_begin_kind ? "expected merger_optimize_begin(M,S,I,L,sampling,rounds[,COUNT])"
    : kind==merger_optimize_step_kind ? "expected merger_optimize_step(M,CHUNK)"
    : "expected merger_optimize_status(M)";
}
const char* optimize_session_rounds_signature() noexcept {
  return "expected rounds([all_profitable|exhaustive_weighted|reference_weighted_best,]TOTAL,PATIENCE,STAGES,PAIR_CAP,MAX_LEAVES[,execution(...)]) (ordinary saved begin permits K after execution)";
}
ckit::grammar::status recognize_optimize_sampling(ckit::context& context,
    token_range range, ckit::grammarlet_handle expected_parent, optimize_sampling_syntax& output) noexcept {
  output={}; output.problem=context.subject().source;
  if (!range.present || range.begin>=range.end || range.end>context.token_count()) return status::native_error;
  output.problem={context.token_at(range.begin).source.begin,context.token_at(range.end-1).source.end};
  if (!expected_parent) return status::native_error;
  original_arguments arguments{};
  const auto composed=compose_original_arguments(context,range.begin,range.end,expected_parent,arguments);
  if (composed!=status::matched) { output.problem=arguments.problem; return composed; }
  const auto wrapper=context.owner().grammarlet(context.subject().handle,arguments.wrapper.index);
  argument_input input{&context,&arguments,range.begin,wrapper.first_token,wrapper.first_token+wrapper.token_count-1};
  const token_stream stream{&input,input.count(),argument_token}; syntax_matches matches{};
  const auto matched=match(optimize_sampling_inner,stream,0,stream.count,matches,{argument_role,&input,2});
  if (matched==status::invalid || matched==status::exhausted) return matched;
  if (matched!=status::matched) return status::native_error;
  if (matches.count!=1 || matches.matches[0].id!=1) return status::invalid;
  // A literal matched against a coarse role token must consume that entire
  // MODE argument, not just the first token of e.g. minimum+1.
  if (arguments.ranges[0].end!=arguments.ranges[0].begin+1) return status::native_error;
  optimize_sampling_syntax prepared{}; prepared.inner=arguments;
  for (size_t i=0;i<2;++i) {
    const auto& capture=matches.matches[0].captures[i];
    if (!capture.present || capture.begin!=4+2*i || capture.end!=capture.begin+1) return status::invalid;
    prepared.expressions[i]=arguments.ranges[i+1];
  }
  const auto mode=match(optimize_sampling_mode_syntax,stream,2,3,matches);
  if (mode==status::invalid || mode==status::exhausted) return mode;
  if (mode!=status::matched) return status::native_error;
  if (matches.count!=1 || matches.matches[0].id<1 || matches.matches[0].id>12) return status::invalid;
  prepared.mode=optimize_sampling_mode(matches.matches[0].id-1);
  output=prepared; return status::matched;
}
ckit::grammar::status recognize_optimize_rounds(ckit::context& context,
    token_range range, ckit::grammarlet_handle expected_parent, optimize_rounds_syntax& output,
    bool saved_ordinary) noexcept {
  output={}; output.problem=context.subject().source;
  if (!range.present || range.begin>=range.end || range.end>context.token_count()) return status::native_error;
  output.problem={context.token_at(range.begin).source.begin,context.token_at(range.end-1).source.end};
  if (!expected_parent) return status::native_error;
  original_arguments arguments{};
  const auto composed=compose_original_arguments(context,range.begin,range.end,expected_parent,arguments);
  if (composed!=status::matched) { output.problem=arguments.problem; return composed; }
  const auto wrapper=context.owner().grammarlet(context.subject().handle,arguments.wrapper.index);
  argument_input input{&context,&arguments,range.begin,wrapper.first_token,wrapper.first_token+wrapper.token_count-1};
  const token_stream stream{&input,input.count(),argument_token}; syntax_matches matches{};
  const auto matched=match(optimize_rounds_inner,stream,0,stream.count,matches,
    {argument_role,&input,2,saved_ordinary ? optimize_saved_rounds_families : optimize_rounds_families,2});
  if (matched==status::invalid || matched==status::exhausted) return matched;
  if (matched!=status::matched) return status::native_error;
  // A complete one-token selector wins over the generic argument tuples.
  // Multi-token first expressions retain the generic execution-form fallback.
  const syntax_match* chosen{};
  for (size_t i=0;i<matches.count;++i) {
    const auto& candidate=matches.matches[i];
    if (candidate.id<1 || candidate.id>2) return status::invalid;
    if (candidate.id==2) {
      if (arguments.ranges[0].end!=arguments.ranges[0].begin+1) continue;
      if (chosen && chosen->id==2) return status::invalid;
      chosen=&candidate;
    } else if (!chosen) chosen=&candidate;
  }
  if (!chosen) return status::native_error;
  optimize_rounds_syntax prepared{}; prepared.inner=arguments;
  const bool selected=chosen->id==2; const size_t offset=selected ? 1 : 0;
  if (arguments.count!=5+offset && arguments.count!=6+offset &&
      (!saved_ordinary || arguments.count!=7+offset)) return status::invalid;
  const bool ranked_k=arguments.count==7+offset;
  const bool execution=arguments.count>=6+offset; const size_t first=selected ? 4 : 2;
  const auto& tuple=chosen->captures[0];
  if (!tuple.present || tuple.begin!=first || tuple.end!=first+(ranked_k ? 13 : execution ? 11 : 9)) return status::invalid;
  if (selected) {
    const auto& selector=chosen->captures[6]; syntax_matches policy{};
    if (!selector.present || selector.begin!=2 || selector.end!=3 ||
        match(optimize_move_selector,stream,selector.begin,selector.end,policy)!=status::matched ||
        policy.count!=1 || policy.matches[0].id<1 || policy.matches[0].id>3) return status::invalid;
    prepared.move_policy=optimize_move_policy(policy.matches[0].id);
  }
  // Family child captures are scoped. The validated tuple's original argument
  // ranges carry the numeric roles and optional execution wrapper to callers.
  for (size_t i=0;i<5;++i) prepared.expressions[i]=arguments.ranges[offset+i];
  if (execution) prepared.execution_range=arguments.ranges[5+offset];
  if (ranked_k) prepared.ranked_k_range=arguments.ranges[6+offset];
  output=prepared; return status::matched;
}
ckit::grammar::status recognize_optimize_execution(ckit::context& context,
    token_range range,ckit::grammarlet_handle expected_parent,optimize_execution_syntax& output) noexcept {
  output={}; output.problem=context.subject().source;
  if (!range.present || range.begin>=range.end || range.end>context.token_count() || !expected_parent) return status::native_error;
  output.problem={context.token_at(range.begin).source.begin,context.token_at(range.end-1).source.end};
  original_arguments arguments{};
  const auto composed=compose_original_arguments(context,range.begin,range.end,expected_parent,arguments);
  if (composed!=status::matched) { output.problem=arguments.problem; return composed; }
  const auto wrapper=context.owner().grammarlet(context.subject().handle,arguments.wrapper.index);
  argument_input input{&context,&arguments,range.begin,wrapper.first_token,wrapper.first_token+wrapper.token_count-1};
  const token_stream stream{&input,input.count(),argument_token}; syntax_matches matches{};
  const auto matched=match(optimize_execution_inner,stream,0,stream.count,matches,{argument_role,&input,2});
  if (matched==status::invalid || matched==status::exhausted) return matched;
  if (matched!=status::matched) return status::native_error;
  if (matches.count!=1 || matches.matches[0].id<1 || matches.matches[0].id>4) return status::invalid;
  optimize_execution_syntax prepared{}; prepared.inner=arguments;
  for (size_t i=0;i<4;++i) {
    const auto& capture=matches.matches[0].captures[i];
    if (!capture.present || capture.begin!=2+2*i || capture.end!=capture.begin+1) return status::invalid;
    prepared.expressions[i]=arguments.ranges[i];
  }
  const auto selected=matches.matches[0].id;
  if (selected==2 || selected==4) {
    const auto& capture=matches.matches[0].captures[4];
    if (!capture.present || capture.begin!=10 || capture.end!=capture.begin+1) return status::invalid;
    prepared.scoring_range=arguments.ranges[4];
  }
  if (selected==3 || selected==4) {
    const size_t index=selected==3?4:5;const auto& capture=matches.matches[0].captures[index];
    if(!capture.present||capture.begin!=2+2*index||capture.end!=capture.begin+1)return status::invalid;
    prepared.routing_range=arguments.ranges[index];
  }
  output=prepared; return status::matched;
}
ckit::grammar::status recognize_optimize_routing(ckit::context& context,
    token_range range,ckit::grammarlet_handle expected_parent,optimize_routing_syntax& output) noexcept {
  output={};output.problem=context.subject().source;
  if(!range.present||range.begin>=range.end||range.end>context.token_count()||!expected_parent)return status::native_error;
  output.problem={context.token_at(range.begin).source.begin,context.token_at(range.end-1).source.end};
  original_arguments arguments{};
  const auto composed=compose_original_arguments(context,range.begin,range.end,expected_parent,arguments);
  if(composed!=status::matched){output.problem=arguments.problem;return composed;}
  const auto wrapper=context.owner().grammarlet(context.subject().handle,arguments.wrapper.index);
  argument_input input{&context,&arguments,range.begin,wrapper.first_token,wrapper.first_token+wrapper.token_count-1};
  const token_stream stream{&input,input.count(),argument_token};syntax_matches matches{};
  const auto matched=match(optimize_routing_inner,stream,0,stream.count,matches,{argument_role,&input,2});
  if(matched==status::invalid||matched==status::exhausted)return matched;
  if(matched!=status::matched)return status::native_error;
  if(matches.count!=1||matches.matches[0].id!=1)return status::invalid;
  optimize_routing_syntax prepared{};prepared.inner=arguments;
  for(size_t i=0;i<2;++i){const auto& capture=matches.matches[0].captures[i];
    if(!capture.present||capture.begin!=2+2*i||capture.end!=capture.begin+1)return status::invalid;
    prepared.expressions[i]=arguments.ranges[i];}
  output=prepared;return status::matched;
}
ckit::grammar::status recognize_optimize_scoring(ckit::context& context,
    token_range range,ckit::grammarlet_handle expected_parent,optimize_scoring_syntax& output) noexcept {
  output={}; output.problem=context.subject().source;
  if (!range.present || range.begin>=range.end || range.end>context.token_count() || !expected_parent) return status::native_error;
  output.problem={context.token_at(range.begin).source.begin,context.token_at(range.end-1).source.end};
  original_arguments arguments{};
  const auto composed=compose_original_arguments(context,range.begin,range.end,expected_parent,arguments);
  if (composed!=status::matched) { output.problem=arguments.problem; return composed; }
  const auto wrapper=context.owner().grammarlet(context.subject().handle,arguments.wrapper.index);
  argument_input input{&context,&arguments,range.begin,wrapper.first_token,wrapper.first_token+wrapper.token_count-1};
  const token_stream stream{&input,input.count(),argument_token}; syntax_matches matches{};
  const auto matched=match(optimize_scoring_inner,stream,0,stream.count,matches,{argument_role,&input,2});
  if (matched==status::invalid || matched==status::exhausted) return matched;
  if (matched!=status::matched) return status::native_error;
  if (matches.count!=1 || matches.matches[0].id!=1) return status::invalid;
  optimize_scoring_syntax prepared{}; prepared.inner=arguments;
  for (size_t i=0;i<3;++i) {
    const auto& capture=matches.matches[0].captures[i];
    if (!capture.present || capture.begin!=2+2*i || capture.end!=capture.begin+1) return status::invalid;
    prepared.expressions[i]=arguments.ranges[i];
  }
  output=prepared; return status::matched;
}
const char* optimize_execution_signature() noexcept { return "expected execution(SCAN,B,WORK,OUTPUT[,scoring(PC,NC,QUERY)][,routing(SWITCH_AFTER,REFRESH)])"; }
const char* optimize_scoring_signature() noexcept { return "expected scoring(PC,NC,QUERY)"; }
const char* optimize_routing_signature() noexcept { return "expected routing(SWITCH_AFTER,REFRESH)"; }
ckit::grammar::status recognize_optimize_drift(ckit::context& context,
    token_range range, ckit::grammarlet_handle expected_parent, optimize_drift_syntax& output) noexcept {
  output={}; output.problem=context.subject().source;
  if (!range.present || range.begin>=range.end || range.end>context.token_count() || !expected_parent)
    return status::native_error;
  output.problem={context.token_at(range.begin).source.begin,context.token_at(range.end-1).source.end};
  original_arguments arguments{};
  const auto composed=compose_original_arguments(context,range.begin,range.end,expected_parent,arguments);
  if (composed!=status::matched) { output.problem=arguments.problem; return composed; }
  const auto wrapper=context.owner().grammarlet(context.subject().handle,arguments.wrapper.index);
  argument_input input{&context,&arguments,range.begin,wrapper.first_token,wrapper.first_token+wrapper.token_count-1};
  const token_stream stream{&input,input.count(),argument_token}; syntax_matches matches{};
  const auto matched=match(optimize_drift_inner,stream,0,stream.count,matches,{argument_role,&input,2});
  if (matched==status::invalid || matched==status::exhausted) return matched;
  if (matched!=status::matched) return status::native_error;
  const syntax_match* chosen{};
  for (size_t i=0;i<matches.count;++i) {
    const auto& candidate=matches.matches[i];
    if (candidate.id<1 || candidate.id>3) return status::invalid;
    // The closed literal walk_only shape has priority over the generic ninth
    // role, just as a closed rounds selector wins its numeric tuple fallback.
    if (candidate.id==2) { if (chosen && chosen->id==2) return status::invalid; chosen=&candidate; }
    else if (!chosen) chosen=&candidate;
  }
  if (!chosen) return status::invalid;
  const bool walk_only=chosen->id==2;
  const size_t policies=walk_only ? 3 : 2;
  // Literal policies consume WHOLE original arguments, never a token prefix.
  for (size_t i=0;i<policies;++i) if (arguments.ranges[i].end!=arguments.ranges[i].begin+1) return status::native_error;
  optimize_drift_syntax prepared{}; prepared.inner=arguments;
  prepared.mode=walk_only ? optimize_drift_mode::walk_only : optimize_drift_mode::walk_fanout;
  for (size_t i=0;i<6;++i) {
    const auto& capture=chosen->captures[i];
    if (!capture.present || capture.begin!=2+2*policies+2*i || capture.end!=capture.begin+1) return status::invalid;
    prepared.expressions[i]=arguments.ranges[i+policies];
  }
  if (chosen->id==3) {
    const auto& capture=chosen->captures[6];
    if (!capture.present || capture.begin!=18 || capture.end!=19) return status::invalid;
    prepared.fanout_range=arguments.ranges[8];
  }
  const size_t first=walk_only ? 4 : 2;
  for (size_t i=0;i<2;++i) {
    syntax_matches literal{};
    const auto& description=i ? optimize_drift_emission_syntax : optimize_drift_selection_syntax;
    const auto selected=match(description,stream,first+2*i,first+2*i+1,literal);
    if (selected==status::invalid || selected==status::exhausted) return selected;
    if (selected!=status::matched) return status::native_error;
    if (literal.count!=1 || literal.matches[0].id<1 || literal.matches[0].id>2) return status::invalid;
    if (i) prepared.emission=optimize_drift_emission(literal.matches[0].id-1);
    else prepared.selection=optimize_drift_selection(literal.matches[0].id-1);
  }
  output=prepared; return status::matched;
}
const char* optimize_drift_signature() noexcept {
  return "expected drift([walk_only,]uniform|weighted,final|checkpoints,STEPS,THRESHOLD,BUDGET,TEMP_MILLI,COOL_PPM,ATTEMPTS[,fanout(K,B,WORK,OUTPUT)]) (fanout excludes walk_only)";
}
ckit::grammar::status recognize_optimize_drift_fanout(ckit::context& context,token_range range,
    ckit::grammarlet_handle expected_parent,optimize_drift_fanout_syntax& output) noexcept {
  output={}; output.problem=context.subject().source;
  if (!range.present || range.begin>=range.end || range.end>context.token_count() || !expected_parent)
    return status::native_error;
  output.problem={context.token_at(range.begin).source.begin,context.token_at(range.end-1).source.end};
  original_arguments arguments{};
  const auto composed=compose_original_arguments(context,range.begin,range.end,expected_parent,arguments);
  if (composed!=status::matched) { output.problem=arguments.problem; return composed; }
  const auto wrapper=context.owner().grammarlet(context.subject().handle,arguments.wrapper.index);
  argument_input input{&context,&arguments,range.begin,wrapper.first_token,wrapper.first_token+wrapper.token_count-1};
  const token_stream stream{&input,input.count(),argument_token}; syntax_matches matches{};
  const auto matched=match(optimize_drift_fanout_inner,stream,0,stream.count,matches,{argument_role,&input,2});
  if (matched==status::invalid || matched==status::exhausted) return matched;
  if (matched!=status::matched) return status::native_error;
  if (matches.count!=1 || matches.matches[0].id<1 || matches.matches[0].id>2 ||
      arguments.count!=(matches.matches[0].id==1?4u:5u)) return status::invalid;
  optimize_drift_fanout_syntax prepared{}; prepared.inner=arguments;
  for (size_t i=0;i<4;++i) {
    const auto& capture=matches.matches[0].captures[i];
    if (!capture.present || capture.begin!=2+2*i || capture.end!=capture.begin+1) return status::invalid;
    prepared.expressions[i]=arguments.ranges[i];
  }
  if(arguments.count==5){const auto& capture=matches.matches[0].captures[4];
    if(!capture.present||capture.begin!=10||capture.end!=11)return status::invalid;
    prepared.scan_range=arguments.ranges[4];}
  output=prepared; return status::matched;
}
const char* optimize_drift_fanout_signature() noexcept { return "expected fanout(K,B,WORK,OUTPUT[,scan(P,all_nodes|identical_sibling_leaves)])"; }
ckit::grammar::status recognize_optimize_drift_scan(ckit::context& context,token_range range,
    ckit::grammarlet_handle expected_parent,optimize_drift_scan_syntax& output) noexcept {
  output={};output.problem=context.subject().source;
  if(!range.present||range.begin>=range.end||range.end>context.token_count()||!expected_parent)return status::native_error;
  output.problem={context.token_at(range.begin).source.begin,context.token_at(range.end-1).source.end};
  original_arguments arguments{};
  const auto composed=compose_original_arguments(context,range.begin,range.end,expected_parent,arguments);
  if(composed!=status::matched){output.problem=arguments.problem;return composed;}
  const auto wrapper=context.owner().grammarlet(context.subject().handle,arguments.wrapper.index);
  argument_input input{&context,&arguments,range.begin,wrapper.first_token,wrapper.first_token+wrapper.token_count-1};
  const token_stream stream{&input,input.count(),argument_token};syntax_matches matches{};
  auto matched=match(drift_scan_inner,stream,0,stream.count,matches,{argument_role,&input,2});
  if(matched==status::invalid||matched==status::exhausted)return matched;
  if(matched!=status::matched)return status::native_error;
  if(matches.count!=1||matches.matches[0].id!=1||arguments.count!=2)return status::invalid;
  const auto& capture=matches.matches[0].captures[0];
  if(!capture.present||capture.begin!=2||capture.end!=3)return status::invalid;
  if(arguments.ranges[1].end!=arguments.ranges[1].begin+1)return status::native_error;
  syntax_matches sources{};matched=match(drift_scan_sources_syntax,stream,4,5,sources);
  if(matched==status::invalid||matched==status::exhausted)return matched;
  if(matched!=status::matched)return status::native_error;
  if(sources.count!=1||sources.matches[0].id<1||sources.matches[0].id>2)return status::invalid;
  optimize_drift_scan_syntax prepared{};prepared.inner=arguments;prepared.packet_pairs=arguments.ranges[0];
  prepared.sources=optimize_scan_sources(sources.matches[0].id-1);output=prepared;return status::matched;
}
const char* optimize_drift_scan_signature() noexcept { return "expected scan(P,all_nodes|identical_sibling_leaves)"; }
const char* optimize_command_signature() noexcept { return "expected merger_optimize(M,S,I,N,sampling(...),rounds(...))"; }
const char* optimize_sampling_signature() noexcept { return "expected sampling(MODE,SOURCE_BYTES,TREE_BYTES)"; }
const char* optimize_rounds_signature() noexcept { return "expected rounds([all_profitable|exhaustive_weighted|reference_weighted_best,]ITERATIONS,PATIENCE,STAGES,PAIR_CAP,K[,execution(...)])"; }

ckit::grammar::status recognize_budgeted_command(ckit::context& context,
    size_t begin, size_t end, budgeted_command_syntax& output) noexcept {
  lexical_input lexical{&context,begin,end};
  size_t count{};
  for (size_t i = begin; i < end; ++i)
    if (context.token_at(i).kind != ckit::token_kind::newline) ++count;
  const token_stream words{&lexical,count,token_at};
  syntax_matches prefix{};
  const auto targeted = match(budgeted_keywords,words,0,count,prefix);
  if (targeted != status::matched) return targeted;
  if (prefix.count != 1) return status::invalid;
  output = {}; output.kind = prefix.matches[0].id; output.problem = context.subject().source;
  original_arguments arguments{};
  const auto composed = compose_original_arguments(context,begin,end,arguments);
  if (composed != status::matched) { output.problem = arguments.problem; return composed; }
  const auto wrapper = context.owner().grammarlet(context.subject().handle,arguments.wrapper.index);
  // WHOLE outer arity before lexical NAME; no inner inspection or arithmetic.
  argument_input input{&context,&arguments,lexical.raw(0),wrapper.first_token,
                       wrapper.first_token+wrapper.token_count-1,true};
  const token_stream stream{&input,input.count(),argument_token};
  syntax_matches matches{};
  auto result = match(budgeted_outer_syntax,stream,0,stream.count,matches,{argument_role,&input,2});
  if (result == status::no_match) {
    matches = {};
    result = match(checkpoints_fanout_outer_syntax,stream,0,stream.count,matches,{argument_role,&input,2});
  }
  if (result == status::invalid || result == status::exhausted) return result;
  if (result != status::matched) return status::native_error;
  if (matches.count != 1) return status::invalid;
  const auto& selected = matches.matches[0];
  budgeted_command_syntax prepared{};
  prepared.kind = selected.id; prepared.candidates = selected.candidates; prepared.outer = arguments;
  for (size_t i = 0; i < 8; ++i) {
    const auto& capture = selected.captures[i];
    if (!capture.present || capture.begin != 2+2*i || capture.end != capture.begin+1)
      return status::invalid;
    const auto range = arguments.ranges[(capture.begin-2)/2];
    if (!i) prepared.name = range;
    else if (i < 7) prepared.expressions[i-1] = range;
    else prepared.budget_range = range;
  }
  input.diagnostic = false;
  if (!argument_role(&input,0,stream,2)) {
    output.problem = {context.token_at(prepared.name.begin).source.begin,
                      context.token_at(prepared.name.end-1).source.end};
    return status::native_error;
  }
  output = prepared; return status::matched;
}

ckit::grammar::status recognize_budget_literal(ckit::context& context,
    token_range range, ckit::grammarlet_handle expected_parent,
    budget_literal_syntax& output) noexcept {
  output = {}; output.problem = context.subject().source;
  if (!range.present || range.begin >= range.end || range.end > context.token_count())
    return status::native_error;
  output.problem = {context.token_at(range.begin).source.begin,context.token_at(range.end-1).source.end};
  if (!expected_parent) return status::native_error;
  original_arguments arguments{};
  const auto composed = compose_original_arguments(context,range.begin,range.end,expected_parent,arguments);
  if (composed != status::matched) { output.problem = arguments.problem; return composed; }
  const auto wrapper = context.owner().grammarlet(context.subject().handle,arguments.wrapper.index);
  argument_input input{&context,&arguments,range.begin,wrapper.first_token,
                       wrapper.first_token+wrapper.token_count-1};
  const token_stream stream{&input,input.count(),argument_token};
  syntax_matches matches{};
  const auto result = match(budget_inner_syntax,stream,0,stream.count,matches,{argument_role,&input,2});
  if (result == status::invalid || result == status::exhausted) return result;
  if (result != status::matched) return status::native_error;
  if (matches.count != 1) return status::invalid;
  budget_literal_syntax prepared{}; prepared.inner = arguments;
  for (size_t i = 0; i < 3; ++i) {
    const auto& capture = matches.matches[0].captures[i];
    if (!capture.present || capture.begin != 2+2*i || capture.end != capture.begin+1)
      return status::invalid;
    prepared.expressions[i] = arguments.ranges[(capture.begin-2)/2];
  }
  output = prepared; return status::matched;
}

ckit::grammar::status recognize_search_literal(ckit::context& context,
    token_range range, ckit::grammarlet_handle expected_parent,
    fanout_literal_syntax& output) noexcept {
  output = {}; output.problem = context.subject().source;
  if (!range.present || range.begin >= range.end || range.end > context.token_count())
    return status::native_error;
  output.problem = {context.token_at(range.begin).source.begin,context.token_at(range.end-1).source.end};
  if (!expected_parent) return status::native_error;
  original_arguments arguments{};
  const auto composed = compose_original_arguments(context,range.begin,range.end,expected_parent,arguments);
  if (composed != status::matched) { output.problem = arguments.problem; return composed; }
  const auto wrapper = context.owner().grammarlet(context.subject().handle,arguments.wrapper.index);
  argument_input input{&context,&arguments,range.begin,wrapper.first_token,
                       wrapper.first_token+wrapper.token_count-1};
  const token_stream stream{&input,input.count(),argument_token};
  syntax_matches matches{};
  const auto result = match(search_inner_syntax,stream,0,stream.count,matches,{argument_role,&input,2});
  if (result == status::invalid || result == status::exhausted) return result;
  if (result != status::matched) return status::native_error;
  if (matches.count != 1) return status::invalid;
  fanout_literal_syntax prepared{}; prepared.inner = arguments;
  for (size_t i = 0; i < 4; ++i) {
    const auto& capture = matches.matches[0].captures[i];
    if (!capture.present || capture.begin != 2+2*i || capture.end != capture.begin+1)
      return status::invalid;
    prepared.expressions[i] = arguments.ranges[(capture.begin-2)/2];
  }
  output = prepared; return status::matched;
}

ckit::grammar::status recognize_anneal_literal(ckit::context& context,
    token_range range, ckit::grammarlet_handle expected_parent,
    anneal_literal_syntax& output) noexcept {
  output = {}; output.problem = context.subject().source;
  if (!range.present || range.begin >= range.end || range.end > context.token_count())
    return status::native_error;
  output.problem = {context.token_at(range.begin).source.begin,context.token_at(range.end-1).source.end};
  if (!expected_parent) return status::native_error;
  original_arguments arguments{};
  const auto composed = compose_original_arguments(context,range.begin,range.end,expected_parent,arguments);
  if (composed != status::matched) { output.problem = arguments.problem; return composed; }
  const auto wrapper = context.owner().grammarlet(context.subject().handle,arguments.wrapper.index);
  argument_input input{&context,&arguments,range.begin,wrapper.first_token,
                       wrapper.first_token+wrapper.token_count-1};
  const token_stream stream{&input,input.count(),argument_token};
  syntax_matches matches{};
  const auto result = match(anneal_inner_syntax,stream,0,stream.count,matches,{argument_role,&input,2});
  if (result == status::invalid || result == status::exhausted) return result;
  if (result != status::matched) return status::native_error;
  if (matches.count != 1) return status::invalid;
  anneal_literal_syntax prepared{}; prepared.inner = arguments;
  for (size_t i = 0; i < 5; ++i) {
    const auto& capture = matches.matches[0].captures[i];
    if (!capture.present || capture.begin != 2+2*i || capture.end != capture.begin+1)
      return status::invalid;
    prepared.expressions[i] = arguments.ranges[(capture.begin-2)/2];
  }
  output = prepared; return status::matched;
}

char const* budgeted_command_signature() noexcept {
  return "expected merger_walk_budgeted(M,SAMPLE_SEED,MOVE_SEED,START,COUNT,RADIUS,CAP,budget(STEPS,THRESHOLD,BUDGET))";
}
char const* budgeted_command_signature(uint64_t kind) noexcept {
  if (kind == merger_walk_budgeted_kind) return budgeted_command_signature();
  if (kind == merger_walk_checkpoints_kind)
    return "expected merger_walk_checkpoints(M,SAMPLE_SEED,MOVE_SEED,START,COUNT,RADIUS,CAP,budget(STEPS,THRESHOLD,BUDGET))";
  if (kind == merger_walk_fanout_kind)
    return "expected merger_walk_fanout(M,SAMPLE_SEED,MOVE_SEED,START,COUNT,RADIUS,CAP,search(STEPS,THRESHOLD,BUDGET,K))";
  if (kind == merger_walk_checkpoints_fanout_kind)
    return "expected merger_walk_checkpoints_fanout(M,SEED,MOVE,START,COUNT,RADIUS,CAP,search(STEPS,THRESHOLD,BUDGET,K))";
  if (kind == merger_walk_weighted_kind)
    return "expected merger_walk_weighted(M,SEED,MOVE,START,COUNT,RADIUS,CAP,anneal(STEPS,THRESHOLD,BUDGET,TEMP,COOL))";
  return "unknown nested walk command grammar operation";
}
char const* budget_literal_signature() noexcept {
  return "expected budget(STEPS,THRESHOLD,BUDGET)";
}
char const* search_literal_signature() noexcept {
  return "expected search(STEPS,THRESHOLD,BUDGET,MOVES)";
}
char const* anneal_literal_signature() noexcept {
  return "expected anneal(STEPS,THRESHOLD,BUDGET,TEMP_MILLI,COOL_PPM)";
}

ckit::grammar::status recognize_rs_sampled_search_command(ckit::context& context,
    size_t begin,size_t end,rs_sampled_search_syntax& output) noexcept {
  lexical_input lexical{&context,begin,end};size_t count{};
  for(size_t i=begin;i<end;++i)if(context.token_at(i).kind!=ckit::token_kind::newline)++count;
  const token_stream words{&lexical,count,token_at};syntax_matches prefix{};
  const auto targeted=match(rs_sampled_search_keywords,words,0,count,prefix);
  if(targeted!=status::matched)return targeted;
  output={};output.problem=context.subject().source;
  if(prefix.count!=1||prefix.matches[0].id!=1)return status::invalid;
  original_arguments arguments{};
  const auto composed=compose_original_arguments(context,begin,end,arguments);
  if(composed!=status::matched){output.problem=arguments.problem;return composed;}
  const auto wrapper=context.owner().grammarlet(context.subject().handle,arguments.wrapper.index);
  argument_input input{&context,&arguments,lexical.raw(0),wrapper.first_token,
    wrapper.first_token+wrapper.token_count-1};
  const token_stream stream{&input,input.count(),argument_token};syntax_matches matches{};
  const auto result=match(rs_sampled_search_description,stream,0,stream.count,matches,{argument_role,&input,2});
  if(result==status::matched){
    if(matches.count!=1||matches.matches[0].id<1||matches.matches[0].id>2)return status::invalid;
    const bool continued=matches.matches[0].id==2;
    const auto roles=continued?size_t{3}:size_t{7};
    if(arguments.count!=roles)return status::invalid;
    rs_sampled_search_syntax prepared{};
    prepared.candidates=matches.matches[0].candidates;prepared.arguments=arguments;prepared.continued=continued;
    for(size_t i=0;i<roles;++i){
      const auto& capture=matches.matches[0].captures[i];
      if(!capture.present||capture.begin!=2+2*i||capture.end!=capture.begin+1)return status::invalid;
      if(i<2)prepared.names[i]=arguments.ranges[i];else prepared.expressions[i-2]=arguments.ranges[i];
    }
    output=prepared;return status::matched;
  }
  if(result==status::invalid||result==status::exhausted)return result;
  // Relax NAME roles solely to locate a wrong-name span after the same authored
  // whole signature rejected it. This diagnostic path never accepts a command.
  input.diagnostic=true;syntax_matches diagnostic{};
  const auto checked=match(rs_sampled_search_description,stream,0,stream.count,diagnostic,{argument_role,&input,2});
  if(checked==status::invalid||checked==status::exhausted)return checked;
  if(checked==status::matched){
    if(diagnostic.count!=1||diagnostic.matches[0].id<1||diagnostic.matches[0].id>2)return status::invalid;
    output.continued=diagnostic.matches[0].id==2;
    for(size_t i=0;i<2;++i){
      const auto& capture=diagnostic.matches[0].captures[i];
      if(!capture.present||capture.begin!=2+2*i||capture.end!=capture.begin+1)return status::invalid;
      const auto& range=arguments.ranges[i];
      if(range.end!=range.begin+1||context.token_at(range.begin).kind!=ckit::token_kind::identifier){
        output.problem={context.token_at(range.begin).source.begin,context.token_at(range.end-1).source.end};break;
      }
    }
  }
  return status::native_error;
}

static ckit::grammar::status recognize_five_numeric_chart_command(ckit::context& context,
    size_t begin,size_t end,rs_chart_fanout_syntax& output,const syntax_description& keywords,
    const syntax_description& description,uint32_t syntax_id) noexcept {
  lexical_input lexical{&context,begin,end};size_t count{};
  for(size_t i=begin;i<end;++i)if(context.token_at(i).kind!=ckit::token_kind::newline)++count;
  const token_stream words{&lexical,count,token_at};syntax_matches prefix{};
  const auto targeted=match(keywords,words,0,count,prefix);
  if(targeted!=status::matched)return targeted;
  output={};output.problem=context.subject().source;
  if(prefix.count!=1||prefix.matches[0].id!=1)return status::invalid;
  original_arguments arguments{};
  const auto composed=compose_original_arguments(context,begin,end,arguments);
  if(composed!=status::matched){output.problem=arguments.problem;return composed;}
  const auto wrapper=context.owner().grammarlet(context.subject().handle,arguments.wrapper.index);
  argument_input input{&context,&arguments,lexical.raw(0),wrapper.first_token,
    wrapper.first_token+wrapper.token_count-1};
  const token_stream stream{&input,input.count(),argument_token};syntax_matches matches{};
  const auto result=match(description,stream,0,stream.count,matches,{argument_role,&input,2});
  if(result==status::matched){
    if(matches.count!=1||matches.matches[0].id!=syntax_id||arguments.count!=7)return status::invalid;
    rs_chart_fanout_syntax prepared{};prepared.candidates=matches.matches[0].candidates;prepared.arguments=arguments;
    for(size_t i=0;i<7;++i){
      const auto& capture=matches.matches[0].captures[i];
      if(!capture.present||capture.begin!=2+2*i||capture.end!=capture.begin+1)return status::invalid;
      if(i<2)prepared.names[i]=arguments.ranges[i];else prepared.expressions[i-2]=arguments.ranges[i];
    }
    output=prepared;return status::matched;
  }
  if(result==status::invalid||result==status::exhausted)return result;
  // Only a matching authored WHOLE signature can locate a bad NAME span.
  // Diagnostic role relaxation never accepts or evaluates a command.
  input.diagnostic=true;syntax_matches diagnostic{};
  const auto checked=match(description,stream,0,stream.count,diagnostic,{argument_role,&input,2});
  if(checked==status::invalid||checked==status::exhausted)return checked;
  if(checked==status::matched){
    if(diagnostic.count!=1||diagnostic.matches[0].id!=syntax_id)return status::invalid;
    for(size_t i=0;i<2;++i){
      const auto& capture=diagnostic.matches[0].captures[i];
      if(!capture.present||capture.begin!=2+2*i||capture.end!=capture.begin+1)return status::invalid;
      const auto& range=arguments.ranges[i];
      if(range.end!=range.begin+1||context.token_at(range.begin).kind!=ckit::token_kind::identifier){
        output.problem={context.token_at(range.begin).source.begin,context.token_at(range.end-1).source.end};break;
      }
    }
  }
  return status::native_error;
}

ckit::grammar::status recognize_rs_chart_fanout_command(ckit::context& context,
    size_t begin,size_t end,rs_chart_fanout_syntax& output) noexcept {
  return recognize_five_numeric_chart_command(context,begin,end,output,rs_chart_prefix_fanout_keywords,
    rs_chart_prefix_fanout_description,rs_chart_prefix_fanout_syntax_id);
}
ckit::grammar::status recognize_rs_chart_parallel_begin(ckit::context& context,
    size_t begin,size_t end,rs_chart_parallel_begin_syntax& output) noexcept {
  return recognize_five_numeric_chart_command(context,begin,end,output,rs_chart_begin_parallel_keywords,
    rs_chart_begin_parallel_description,rs_chart_begin_parallel_syntax_id);
}

ckit::grammar::status recognize_rs_locus_trajectory_whole_command(ckit::context& context,
    size_t begin,size_t end,rs_locus_trajectory_whole_syntax& output) noexcept {
  lexical_input lexical{&context,begin,end};size_t count{};
  for(size_t i=begin;i<end;++i)if(context.token_at(i).kind!=ckit::token_kind::newline)++count;
  const token_stream words{&lexical,count,token_at};syntax_matches prefix{};
  const auto targeted=match(rs_locus_trajectory_whole_keywords,words,0,count,prefix);
  if(targeted!=status::matched)return targeted;
  output={};output.problem=context.subject().source;
  if(prefix.count!=1||prefix.matches[0].id!=1)return status::invalid;
  original_arguments arguments{};
  const auto composed=compose_original_arguments(context,begin,end,arguments);
  if(composed!=status::matched){output.problem=arguments.problem;return composed;}
  const auto wrapper=context.owner().grammarlet(context.subject().handle,arguments.wrapper.index);
  argument_input input{&context,&arguments,lexical.raw(0),wrapper.first_token,
    wrapper.first_token+wrapper.token_count-1};
  const token_stream stream{&input,input.count(),argument_token};syntax_matches matches{};
  const auto result=match(rs_locus_trajectory_whole_description,stream,0,stream.count,matches,{argument_role,&input,2});
  if(result==status::matched){
    if(matches.count!=1||matches.matches[0].id!=1||arguments.count!=8)return status::invalid;
    rs_locus_trajectory_whole_syntax prepared{};prepared.candidates=matches.matches[0].candidates;
    for(size_t i=0;i<8;++i){
      const auto& capture=matches.matches[0].captures[i];
      if(!capture.present||capture.begin!=2+2*i||capture.end!=capture.begin+1)return status::invalid;
      if(i<2)prepared.names[i]=arguments.ranges[i];else prepared.expressions[i-2]=arguments.ranges[i];
    }
    output=prepared;return status::matched;
  }
  if(result==status::invalid||result==status::exhausted)return result;
  // A relaxed NAME role only locates a diagnostic after the authored whole
  // signature rejects; it never accepts or evaluates malformed input.
  input.diagnostic=true;syntax_matches diagnostic{};
  const auto checked=match(rs_locus_trajectory_whole_description,stream,0,stream.count,diagnostic,{argument_role,&input,2});
  if(checked==status::invalid||checked==status::exhausted)return checked;
  if(checked==status::matched){
    if(diagnostic.count!=1||diagnostic.matches[0].id!=1)return status::invalid;
    for(size_t i=0;i<2;++i){
      const auto& capture=diagnostic.matches[0].captures[i];
      if(!capture.present||capture.begin!=2+2*i||capture.end!=capture.begin+1)return status::invalid;
      const auto& range=arguments.ranges[i];
      if(range.end!=range.begin+1||context.token_at(range.begin).kind!=ckit::token_kind::identifier){
        output.problem={context.token_at(range.begin).source.begin,context.token_at(range.end-1).source.end};break;
      }
    }
  }
  return status::native_error;
}

ckit::grammar::status recognize_rs_part_bank_accumulate_command(ckit::context& context,
    size_t begin,size_t end,rs_part_bank_accumulate_syntax& output) noexcept {
  lexical_input lexical{&context,begin,end};size_t count{};
  for(size_t i=begin;i<end;++i)if(context.token_at(i).kind!=ckit::token_kind::newline)++count;
  const token_stream words{&lexical,count,token_at};syntax_matches prefix{};
  const auto targeted=match(rs_part_bank_accumulate_keywords,words,0,count,prefix);
  if(targeted!=status::matched)return targeted;
  output={};output.problem=context.subject().source;
  if(prefix.count!=1||(prefix.matches[0].id!=1&&prefix.matches[0].id!=2))return status::invalid;
  output.preserving=prefix.matches[0].id==2;
  original_arguments arguments{};const auto composed=compose_original_arguments(context,begin,end,arguments);
  if(composed!=status::matched){output.problem=arguments.problem;return composed;}
  const auto wrapper=context.owner().grammarlet(context.subject().handle,arguments.wrapper.index);
  argument_input input{&context,&arguments,lexical.raw(0),wrapper.first_token,wrapper.first_token+wrapper.token_count-1};
  const token_stream stream{&input,input.count(),argument_token};syntax_matches matches{};
  const auto result=match(rs_part_bank_accumulate_description,stream,0,stream.count,matches,{argument_role,&input,2});
  if(result==status::matched){
    if(matches.count!=1||arguments.count!=6||
       matches.matches[0].id!=(output.preserving?rs_part_bank_preserving_syntax_id:rs_part_bank_accumulate_syntax_id))return status::invalid;
    rs_part_bank_accumulate_syntax prepared{};prepared.candidates=matches.matches[0].candidates;prepared.arguments=arguments;
    prepared.preserving=output.preserving;
    for(size_t i=0;i<6;++i){
      const auto& capture=matches.matches[0].captures[i];
      if(!capture.present||capture.begin!=2+2*i||capture.end!=capture.begin+1)return status::invalid;
      if(!i)prepared.name=arguments.ranges[i];else prepared.expressions[i-1]=arguments.ranges[i];
    }
    output=prepared;return status::matched;
  }
  if(result==status::invalid||result==status::exhausted)return result;
  input.diagnostic=true;syntax_matches diagnostic{};
  const auto checked=match(rs_part_bank_accumulate_description,stream,0,stream.count,diagnostic,{argument_role,&input,2});
  if(checked==status::invalid||checked==status::exhausted)return checked;
  if(checked==status::matched){
    if(diagnostic.count!=1||diagnostic.matches[0].id!=
        (output.preserving?rs_part_bank_preserving_syntax_id:rs_part_bank_accumulate_syntax_id))return status::invalid;
    const auto& capture=diagnostic.matches[0].captures[0];
    if(!capture.present||capture.begin!=2||capture.end!=3)return status::invalid;
    const auto& range=arguments.ranges[0];
    if(range.end!=range.begin+1||context.token_at(range.begin).kind!=ckit::token_kind::identifier)
      output.problem={context.token_at(range.begin).source.begin,context.token_at(range.end-1).source.end};
  }
  return status::native_error;
}

ckit::grammar::status recognize_expression_command(ckit::context& context,
    size_t begin, size_t end, expression_command_syntax& output) noexcept {
  return recognize_expression_command(context,begin,end,output,output.names,3);
}
ckit::grammar::status recognize_expression_command(ckit::context& context,size_t begin,size_t end,
    expression_command_syntax& output,token_range* names,size_t capacity) noexcept {
  return recognize_expression_command(context,begin,end,output,names,capacity,nullptr);
}
ckit::grammar::status recognize_expression_command(ckit::context& context,size_t begin,size_t end,
    expression_command_syntax& output,token_range* names,size_t capacity,rs_locus_expression_tail* local_tail) noexcept {
  if(local_tail)*local_tail={};
  lexical_input lexical{&context,begin,end};
  size_t count{};
  for (size_t i = begin; i < end; ++i)
    if (context.token_at(i).kind != ckit::token_kind::newline) ++count;
  const token_stream words{&lexical,count,token_at};
  const expression_operation* operation{};
  const auto targeted = select_expression_operation(words,operation);
  if (targeted != status::matched) return targeted;
  if(!names||operation->names>capacity)return status::invalid;
  output = {}; output.kind = operation->kind; output.query=operation->query;output.problem = context.subject().source;
  original_arguments arguments{};
  const auto composed = compose_original_arguments(context,begin,end,arguments);
  if (composed != status::matched) { output.problem = arguments.problem; return composed; }
  const auto wrapper = context.owner().grammarlet(context.subject().handle,arguments.wrapper.index);
  argument_input input{&context,&arguments,lexical.raw(0),wrapper.first_token,
                       wrapper.first_token+wrapper.token_count-1};
  const token_stream stream{&input,input.count(),argument_token};
  syntax_matches matches{};
  const auto result = match(operation->syntax,stream,0,stream.count,matches,{argument_role,&input,2});
  if (result == status::matched) {
    if (matches.count != 1) return status::invalid;
    const auto& selected = matches.matches[0];
    const bool partitioned_begin=operation->syntax_id==rs_part_bank_begin_syntax_id&&
      selected.id==rs_part_bank_begin_partitioned_syntax_id;
    const bool pair=operation->syntax_id==rs_part_bank_joint_syntax_id&&selected.id==rs_part_bank_pair_syntax_id;
    const bool triple=operation->syntax_id==rs_part_bank_joint_syntax_id&&selected.id==rs_part_bank_triple_syntax_id;
    const bool pair_bnb=operation->syntax_id==rs_part_bank_bnb_syntax_id&&selected.id==rs_part_bank_pair_bnb_syntax_id;
    const bool triple_bnb=operation->syntax_id==rs_part_bank_bnb_syntax_id&&selected.id==rs_part_bank_triple_bnb_syntax_id;
    const bool pair_cached=operation->syntax_id==rs_part_bank_bnb_cached_syntax_id&&selected.id==rs_part_bank_pair_bnb_cached_syntax_id;
    const bool pair_early=operation->syntax_id==rs_part_bank_bnb_cached_early_syntax_id&&selected.id==rs_part_bank_pair_bnb_cached_early_syntax_id;
    const bool continued=operation->syntax_id==rs_part_bank_round_syntax_id&&selected.id==rs_part_bank_round_continue_syntax_id;
    if(selected.id!=operation->syntax_id&&!partitioned_begin&&!pair&&!triple&&!pair_bnb&&!triple_bnb&&!pair_cached&&!pair_early&&!continued)return status::invalid;
    if(partitioned_begin){
      // Composed arguments expose their first token to literal matching;
      // require the policy's complete original argument to be that token.
      if(arguments.count!=4)return status::invalid;
      const auto& policy=arguments.ranges[3];
      if(!policy.present||policy.end!=policy.begin+1||
         context.token_at(policy.begin).kind!=ckit::token_kind::identifier)return status::native_error;
    }
    expression_command_syntax prepared{};
    prepared.kind = operation->kind; prepared.candidates = selected.candidates; prepared.arguments = arguments;
    prepared.name_count=operation->names;prepared.query=operation->query;
    if(partitioned_begin)prepared.query=object_query::rs_part_bank_begin_partitioned;
    if(pair)prepared.query=object_query::rs_part_bank_pair;
    if(triple)prepared.query=object_query::rs_part_bank_triple;
    if(pair_bnb)prepared.query=object_query::rs_part_bank_pair_bnb;
    if(triple_bnb)prepared.query=object_query::rs_part_bank_triple_bnb;
    if(pair_cached)prepared.query=object_query::rs_part_bank_pair_bnb_cached;
    if(pair_early)prepared.query=object_query::rs_part_bank_pair_bnb_cached_early;
    if(continued)prepared.query=object_query::rs_part_bank_round_continue;
    prepared.number_word=operation->number_word;prepared.count_word=operation->count_word;
    const auto capture_range=[&](size_t i,token_range& range) noexcept ->bool {
      const auto& capture=selected.captures[i];
      if(!capture.present)return false;
      if (capture.end != capture.begin+1 || capture.begin < 2 || capture.begin%2) return false;
      range=arguments.ranges[(capture.begin-2)/2];return true;
    };
    for(size_t i=0;i<prepared.name_count;++i){
      if(!capture_range(i,names[i]))return status::invalid;
      if(i<3)prepared.names[i]=names[i];
    }
    const bool local=operation->query==object_query::rs_locus_spr||rs_locus_search_query(operation->query)||
      rs_locus_round_query(operation->query);
    const auto captures=local?size_t{5}:size_t{4};
    for(size_t i=0;i<captures&&operation->capture_base+i<max_captures&&selected.captures[operation->capture_base+i].present;++i){
      token_range range{};
      if(!capture_range(operation->capture_base+i,range))return status::invalid;
      if(i<4)prepared.expressions[i]=range;
      else if(local_tail)local_tail->fifth=range;
      else return status::native_error;
      ++prepared.number_count;
    }
    if(local&&prepared.number_count==5&&operation->query!=object_query::rs_locus_spr)
      prepared.count_word=uint8_t(locus_parallel_count_word);
    output = prepared; return status::matched;
  }
  if (result == status::invalid || result == status::exhausted) return result;
  // Error-only relaxed roles still require an authored WHOLE arity. They
  // cannot accept, emit a fact or evaluate any captured expression.
  input.diagnostic = true;
  syntax_matches diagnostic{};
  const auto checked = match(operation->syntax,stream,0,stream.count,diagnostic,{argument_role,&input,2});
  if (checked == status::invalid || checked == status::exhausted) return checked;
  if (checked == status::matched) {
    for (size_t i = 0; i < operation->names; ++i) {
      const auto& capture=diagnostic.matches[0].captures[i];
      if(!capture.present||capture.end!=capture.begin+1||capture.begin<2||capture.begin%2)return status::invalid;
      const auto& range = arguments.ranges[(capture.begin-2)/2];
      if (range.end != range.begin+1 || context.token_at(range.begin).kind != ckit::token_kind::identifier) {
        output.problem = {context.token_at(range.begin).source.begin,context.token_at(range.end-1).source.end}; break;
      }
    }
  }
  return status::native_error;
}

char const* expression_command_signature(uint64_t kind,object_query query) noexcept {
  if(kind==stats_kind&&query==object_query::rs_chart_begin_parallel)
    return "expected rs_chart_begin_parallel(SESSION, BANK, MIN_LEAVES, MAX_LEAVES, HARD_PREFIX_CAP, HARD_WITNESS_CAP, WORKERS)";
  if(kind==stats_kind&&query==object_query::rs_part_bank_accumulate_preserving)
    return "expected rs_part_bank_accumulate_preserving(BANK, SEED, MAX_LOCI, DRAWS, MIN_LEAVES, MAX_LEAVES)";
  if(kind==stats_kind&&query==object_query::rs_part_bank_accumulate)
    return "expected rs_part_bank_accumulate(BANK, SEED, MAX_LOCI, DRAWS, MIN_LEAVES, MAX_LEAVES)";
  if(kind==stats_kind&&query==object_query::rs_chart_prefix_fanout)
    return "expected rs_chart_prefix_fanout(DEST, BANK, MIN_LEAVES, MAX_LEAVES, PARENT_COUNT, PARENT_ORDINAL, MAX_CHILDREN)";
  if(kind==stats_kind&&query==object_query::rs_sampled_search_continue)
    return "expected rs_sampled_search(DEST, SOURCE, ROUNDS)";
  if(kind==stats_kind&&query==object_query::rs_sampled_search)
    return "expected rs_sampled_search(DEST, CARRIER, SEED, ROUNDS, DRAWS, MIN_LEAVES, MAX_LEAVES)";
  if(kind==stats_kind&&query==object_query::rs_part_bank_round_continue)
    return "expected rs_part_bank_round(DEST, BANK, DRAWS)";
  if(kind==stats_kind&&query==object_query::rs_part_bank_begin_partitioned)
    return "expected rs_part_bank_begin(BANK, CARRIER, clade(\"FULL_LOGICAL_NAME\", PART_LEAVES), partitioned)";
  if(kind==stats_kind&&query==object_query::rs_part_bank_pair)
    return "expected rs_part_bank_joint(DEST, BANK, clade(\"FULL_LOGICAL_NAME\", PART_LEAVES))";
  if(kind==stats_kind&&query==object_query::rs_part_bank_triple)
    return "expected rs_part_bank_joint(DEST, BANK, clade(\"B_NAME\", B_LEAVES), clade(\"C_NAME\", C_LEAVES))";
  if(kind==stats_kind&&query==object_query::rs_part_bank_triple_bnb)
    return "expected rs_part_bank_bnb(DEST, BANK, clade(\"B_NAME\", B_LEAVES), clade(\"C_NAME\", C_LEAVES))";
  if(kind==stats_kind&&query==object_query::rs_part_bank_pair_bnb)
    return "expected rs_part_bank_bnb(DEST, BANK, clade(\"FULL_LOGICAL_NAME\", PART_LEAVES))";
  if(kind==stats_kind&&query==object_query::rs_part_bank_pair_bnb_cached)
    return "expected rs_part_bank_bnb_cached(DEST, BANK, clade(\"FULL_LOGICAL_NAME\", PART_LEAVES))";
  if(kind==stats_kind&&query==object_query::rs_part_bank_pair_bnb_cached_early)
    return "expected rs_part_bank_bnb_cached_early(DEST, BANK, clade(\"FULL_LOGICAL_NAME\", PART_LEAVES))";
  for (const auto& operation : expression_operations)
    if (operation.kind == kind&&operation.query==query) return operation.signature;
  return "unknown expression command grammar operation";
}

ckit::grammar::status recognize_remaining_command(ckit::context& context,
    size_t begin, size_t end, remaining_command_syntax& output) noexcept {
  lexical_input lexical{&context,begin,end};
  size_t count{};
  for (size_t i = begin; i < end; ++i)
    if (context.token_at(i).kind != ckit::token_kind::newline) ++count;
  const token_stream words{&lexical,count,token_at};
  syntax_matches prefix{};
  const auto targeted = match(remaining_keywords,words,0,count,prefix);
  if (targeted != status::matched) return targeted;
  if (prefix.count != 1) return status::invalid;
  const remaining_operation* operation{};
  for (const auto& candidate : remaining_operations)
    if (candidate.kind == prefix.matches[0].id) { operation = &candidate; break; }
  if (!operation) return status::invalid;
  output = {}; output.kind = operation->kind; output.problem = context.subject().source;
  original_arguments arguments{};
  const auto composed = compose_original_arguments(context,begin,end,arguments);
  if (composed != status::matched) { output.problem = arguments.problem; return composed; }
  const auto wrapper = context.owner().grammarlet(context.subject().handle,arguments.wrapper.index);
  // First certify WHOLE ARITY with all original ranges. NAME lexical failures
  // are staged below so earlier interleaved numeric syntax can win in the caller.
  argument_input input{&context,&arguments,lexical.raw(0),wrapper.first_token,
                       wrapper.first_token+wrapper.token_count-1,true};
  const token_stream stream{&input,input.count(),argument_token};
  syntax_matches matches{};
  const auto result = match(operation->syntax,stream,0,stream.count,matches,{argument_role,&input,2});
  if (result == status::invalid || result == status::exhausted) return result;
  if (result != status::matched) return status::native_error;
  if (matches.count != 1) return status::invalid;
  const auto& selected = matches.matches[0];
  const production* authored{};
  for (size_t i = 0; i < operation->syntax.count; ++i)
    if (operation->syntax.alternatives[i].id == selected.id) { authored = &operation->syntax.alternatives[i]; break; }
  if (!authored || selected.candidates != (uint64_t{1}<<(operation->kind-1))) return status::invalid;
  remaining_command_syntax prepared{};
  prepared.kind = operation->kind; prepared.candidates = selected.candidates;
  prepared.arguments = arguments; prepared.number_word = operation->number_word; prepared.count_word = operation->count_word;
  input.diagnostic = false;
  size_t ordinal{};
  for (size_t i = 0; i < authored->count; ++i) {
    const auto& role = authored->atoms[i];
    if (role.kind != atom_kind::native_terminal) continue;
    if (ordinal >= arguments.count || role.terminal > 1) return status::invalid;
    const auto component = 2+2*ordinal;
    if (role.capture != no_capture) {
      const auto& capture = selected.captures[role.capture];
      if (!capture.present || capture.begin != component || capture.end != component+1) return status::invalid;
    }
    const auto range = arguments.ranges[ordinal];
    prepared.roles[ordinal] = role.terminal ? command_role::number : command_role::name;
    if (!role.terminal) {
      if (prepared.name_count == 5) return status::invalid;
      const auto name = prepared.name_count++;
      prepared.names[name] = range; prepared.name_arguments[name] = ordinal;
      if (prepared.first_bad_name == 9 && !argument_role(&input,0,stream,component)) {
        prepared.first_bad_name = ordinal;
        prepared.problem = {context.token_at(range.begin).source.begin,context.token_at(range.end-1).source.end};
      }
    } else {
      if (prepared.number_count == 7) return status::invalid;
      const auto number = prepared.number_count++;
      prepared.expressions[number] = range; prepared.expression_arguments[number] = ordinal;
    }
    ++ordinal;
  }
  if (ordinal != arguments.count) return status::invalid;
  if (operation->tail) {
    syntax_matches tail{};
    const auto captured = match(*operation->tail,stream,operation->tail_first,stream.count,
                                tail,{argument_role,&input,2});
    if (captured != status::matched) return captured == status::exhausted ? captured : status::invalid;
    if (tail.count != 1) return status::invalid;
    for (size_t i = 0; i < prepared.number_count; ++i) {
      const auto& capture = tail.matches[0].captures[i];
      if (!capture.present || capture.end != capture.begin+1 ||
          capture.begin != 2+2*prepared.expression_arguments[i]) return status::invalid;
    }
  }
  output = prepared; return status::matched;
}

char const* remaining_command_signature(uint64_t kind) noexcept {
  for (const auto& operation : remaining_operations)
    if (operation.kind == kind) return operation.signature;
  return "unknown remaining command grammar operation";
}

ckit::grammar::status recognize_text_import_command(ckit::context& context,size_t begin,size_t end,text_import_syntax& output) noexcept {
  lexical_input input{&context,begin,end};size_t count{};
  for(size_t i=begin;i<end;++i)if(context.token_at(i).kind!=ckit::token_kind::newline)++count;
  const token_stream stream{&input,count,token_at};syntax_matches prefixes{};
  const auto targeted=match(import_keywords,stream,0,count,prefixes);
  if(targeted!=status::matched)return targeted;
  if(prefixes.count!=1)return status::invalid;
  output={};output.mode=text_import_mode(prefixes.matches[0].id);output.problem=context.subject().source;
  syntax_matches matches{};
  const auto matched=match(import_syntax,stream,0,count,matches,{nullptr,nullptr,0,import_families,1});
  if(matched!=status::matched)return matched==status::invalid||matched==status::exhausted?matched:status::native_error;
  if(matches.count!=1)return status::invalid;
  const auto& selected=matches.matches[0];
  const auto capture=[&](size_t i,token_range& range){const auto& value=selected.captures[i];
    if(!value.present||value.end!=value.begin+1)return false;
    range={input.raw(value.begin),input.raw(value.end-1)+1,true};return true;};
  const auto names=output.mode==text_import_mode::vcf?2u:1u;
  for(unsigned i=0;i<names;++i)if(!capture(i,output.names[i]))return status::invalid;
  const auto strings=output.mode==text_import_mode::fasta_newick?3u:2u;
  for(unsigned i=0;i<strings;++i)if(!capture(names+i,output.strings[i]))return status::invalid;
  return status::matched;
}
const char* text_import_signature(text_import_mode mode) noexcept {
  return mode==text_import_mode::vcf?"expected apply_vcf(DEST,SOURCE,VCF,CHROM)":
    mode==text_import_mode::usher?"expected load_usher(NAME,MAT,REFERENCE)":"expected load_fasta(NAME,FASTA,NEWICK,REFERENCE)";
}

ckit::grammar::status recognize_object_command(ckit::context& context,
    size_t begin, size_t end, object_command_syntax& output) noexcept {
  lexical_input input{&context,begin,end};
  size_t count{};
  for (size_t i = begin; i < end; ++i)
    if (context.token_at(i).kind != ckit::token_kind::newline) ++count;
  const token_stream stream{&input,count,token_at};
  syntax_matches prefixes{};
  auto prefix = match(object_keywords,stream,0,count,prefixes);
  const bool rs = prefix == status::no_match;
  if(rs){
    prefix=match(rs_keywords,stream,0,count,prefixes);
    if(prefix==status::no_match)prefix=match(rs_spr_file_keywords,stream,0,count,prefixes);
  }
  if (prefix != status::matched) return prefix;
  if (prefixes.count != 1) return status::invalid;
  output = {};
  output.kind = rs ? stats_kind : prefixes.matches[0].id;
  if(rs){
    const auto id=prefixes.matches[0].id;
    if(!id||id>sizeof(rs_signatures)/sizeof(*rs_signatures))return status::invalid;
    output.query=rs_signatures[id-1].query;
  }
  output.problem = context.subject().source;
  syntax_matches matches{};
  const bool bank_file=output.query==object_query::rs_part_bank_checkpoint||output.query==object_query::rs_part_bank_restore;
  if(output.query==object_query::rs_score){
    const auto explicit_work=recognize_score_work(context,begin,end,output);
    if(explicit_work!=status::no_match)return explicit_work;
  }
  if(output.query==object_query::rs_part_bank_checkpoint){
    const auto explicit_work=recognize_bank_checkpoint_work(context,begin,end,output);
    if(explicit_work!=status::no_match)return explicit_work;
  }
  if(output.query==object_query::rs_locus_search_checkpoint||output.query==object_query::rs_locus_search_restore){
    const auto explicit_work=recognize_local_search_file_work(context,begin,end,output);
    if(explicit_work!=status::no_match)return explicit_work;
  }
  const bool search_file=output.query==object_query::rs_checkpoint||output.query==object_query::rs_search_restore;
  const bool spr_file=output.query==object_query::rs_spr_checkpoint||output.query==object_query::rs_spr_restore||
    output.query==object_query::rs_descent_checkpoint||output.query==object_query::rs_descent_restore;
  const bool chart_file=output.query==object_query::rs_chart_checkpoint||output.query==object_query::rs_chart_restore;
  const bool builder_file=output.query==object_query::rs_chart_builder_checkpoint||output.query==object_query::rs_chart_builder_restore;
  const bool local_search_file=output.query==object_query::rs_locus_search_checkpoint||output.query==object_query::rs_locus_search_restore;
  const auto& description = rs ? (output.query==object_query::chart_free?chart_free_syntax:
                                 output.query==object_query::rs_fold_input?rs_input_syntax:
                                 output.query==object_query::rs_spr_sweep?rs_spr_syntax:bank_file?rs_bank_file_syntax:
                                 search_file?rs_search_file_syntax:chart_file?rs_chart_file_syntax:builder_file?builder_file_syntax:local_search_file?local_search_file_syntax:
                                 spr_file?rs_spr_file_syntax:rs_syntax)
                               : output.kind == save_kind ? save_syntax : object_syntax;
  const auto* signatures=rs ? rs_signatures : object_signatures;
  const auto signature_count=rs ? sizeof(rs_signatures)/sizeof(*rs_signatures)
                                : sizeof(object_signatures)/sizeof(*object_signatures);
  const auto result = match(description,stream,0,count,matches);
  if (result == status::matched) {
    if (matches.count != 1) return status::invalid;
    const auto& selected = matches.matches[0];
    if (!selected.id || selected.id > signature_count)
      return status::invalid;
    const auto& signature = signatures[selected.id - 1];
    object_command_syntax prepared{};
    prepared.kind = signature.kind;
    prepared.candidates = selected.candidates;
    prepared.name_count = signature.names;
    prepared.path_form = signature.path;
    prepared.path_word=signature.path_word;prepared.path_owner_word=signature.path_owner_word;
    prepared.format = signature.format;
    prepared.query = signature.query;
    for (size_t i = 0; i < signature.names; ++i) {
      const auto& capture = selected.captures[i];
      if (!capture.present || capture.end != capture.begin + 1) return status::invalid;
      prepared.names[i] = {input.raw(capture.begin),input.raw(capture.end - 1) + 1,true};
    }
    if (signature.path != object_path::none) {
      const auto& capture = selected.captures[signature.path_capture];
      if (!capture.present || capture.end != capture.begin + 1) return status::invalid;
      prepared.path = {input.raw(capture.begin),input.raw(capture.end - 1) + 1,true};
    }
    output = prepared;
    return status::matched;
  }
  if (result == status::invalid || result == status::exhausted) return result;
  object_diagnostic_input locations{};
  if (!diagnostic_ranges(input,stream,locations)) return status::native_error;
  const token_stream diagnostic_stream{&locations,locations.count,diagnostic_token};
  if(bank_file){
    syntax_matches policy{};
    const auto selected=match(rs_bank_accumulation_diagnostic_prefix,diagnostic_stream,0,locations.count,policy,
      {any_role_token,nullptr,1});
    if(selected==status::matched&&policy.count==1)output.query=object_query::rs_part_bank_checkpoint_accumulation;
  }
  syntax_matches probes{};
  const auto diagnostic = match(rs ? (bank_file?rs_bank_file_diagnostics:
    search_file?rs_search_file_diagnostics:builder_file?builder_file_diagnostics:(spr_file||chart_file)?rs_spr_file_diagnostics:rs_diagnostics) : object_diagnostics,
    diagnostic_stream,0,locations.count,probes,{any_role_token,nullptr,1});
  if (diagnostic == status::invalid || diagnostic == status::exhausted) return diagnostic;
  if (diagnostic == status::matched && probes.count == 1) {
    const auto& probe = probes.matches[0];
    if (probe.id >= signature_count) return status::invalid;
    const auto& signature = signatures[probe.id];
    if(search_file||bank_file||spr_file||chart_file||builder_file)output.query=signature.query;
    const auto roles = size_t(signature.names) + size_t(signature.path != object_path::none);
    for (size_t i = 0; i < roles; ++i) {
      const auto& capture = probe.captures[i];
      if (!capture.present || capture.end != capture.begin + 1) return status::invalid;
      const auto token = diagnostic_stream.at(diagnostic_stream.user,capture.begin);
      if (token.kind != ckit::token_kind::identifier &&
          (i < signature.names || token.kind != ckit::token_kind::quoted)) {
        const auto& range = locations.arguments[i];
        output.problem = {context.token_at(range.begin).source.begin,
                          context.token_at(range.end-1).source.end};
        break;
      }
    }
  }
  return status::native_error;
}

ckit::grammar::status recognize_control_command(ckit::context& context,
    size_t begin, size_t end, object_command_syntax& output) noexcept {
  lexical_input input{&context,begin,end};
  size_t count{};
  for (size_t i = begin; i < end; ++i)
    if (context.token_at(i).kind != ckit::token_kind::newline) ++count;
  const token_stream stream{&input,count,token_at};
  syntax_matches prefix{};
  const auto targeted = match(control_keywords,stream,0,count,prefix);
  if (targeted != status::matched) return targeted;
  if (prefix.count != 1) return status::invalid;
  control_operation const* operation{};
  for (const auto& candidate : control_operations)
    if (candidate.kind == prefix.matches[0].id) { operation = &candidate; break; }
  if (!operation) return status::invalid;
  output = {};
  output.kind = operation->kind;
  output.problem = context.subject().source;
  syntax_matches matches{};
  const auto result = match(control_syntax,stream,0,count,matches);
  if (result == status::matched) {
    if (matches.count != 1 || matches.matches[0].id != operation->kind) return status::invalid;
    const auto& selected = matches.matches[0];
    object_command_syntax prepared{};
    prepared.kind = selected.id; prepared.candidates = selected.candidates;
    prepared.name_count = operation->names;
    for (size_t i = 0; i < operation->names; ++i) {
      const auto& capture = selected.captures[i];
      if (!capture.present || capture.end != capture.begin+1) return status::invalid;
      prepared.names[i] = {input.raw(capture.begin),input.raw(capture.end-1)+1,true};
    }
    output = prepared;
    return status::matched;
  }
  if (result == status::invalid || result == status::exhausted) return result;
  // No-argument shape failures are always whole-subject diagnostics.
  if (!operation->names) return status::native_error;
  object_diagnostic_input locations{};
  if (!diagnostic_ranges(input,stream,locations)) return status::native_error;
  const token_stream diagnostic_stream{&locations,locations.count,diagnostic_token};
  syntax_matches probes{};
  const auto diagnostic = match(control_diagnostics,diagnostic_stream,0,locations.count,
                                probes,{any_role_token,nullptr,1});
  if (diagnostic == status::invalid || diagnostic == status::exhausted) return diagnostic;
  if (diagnostic == status::matched && probes.count == 1) {
    const auto& probe = probes.matches[0];
    if (probe.id != operation->kind) return status::invalid;
    for (size_t i = 0; i < operation->names; ++i) {
      const auto& capture = probe.captures[i];
      if (!capture.present || capture.end != capture.begin+1) return status::invalid;
      if (diagnostic_stream.at(diagnostic_stream.user,capture.begin).kind != ckit::token_kind::identifier) {
        const auto& range = locations.arguments[i];
        output.problem = {context.token_at(range.begin).source.begin,
                          context.token_at(range.end-1).source.end};
        break;
      }
    }
  }
  return status::native_error;
}

char const* control_command_signature(uint64_t kind) noexcept {
  for (const auto& operation : control_operations)
    if (operation.kind == kind) return operation.signature;
  return "unknown control command grammar operation";
}

ckit::grammar::status recognize_named_graph_command(ckit::context& context,
    size_t begin, size_t end, named_graph_command_syntax& output) noexcept {
  lexical_input input{&context,begin,end};
  size_t count{};
  for (size_t i = begin; i < end; ++i)
    if (context.token_at(i).kind != ckit::token_kind::newline) ++count;
  const token_stream stream{&input,count,token_at};
  syntax_matches prefix{};
  const auto targeted = match(named_graph_keywords,stream,0,count,prefix);
  if (targeted != status::matched) return targeted;
  if (prefix.count != 1) return status::invalid;
  named_graph_operation const* operation{};
  for (const auto& candidate : named_graph_operations)
    if (candidate.kind == prefix.matches[0].id) { operation = &candidate; break; }
  if (!operation) return status::invalid;
  output = {};
  output.kind = operation->kind;
  output.problem = context.subject().source;
  syntax_matches matches{};
  const auto result = match(operation->syntax,stream,0,count,matches);
  if (result == status::matched) {
    if (matches.count != 1) return status::invalid;
    const auto& selected = matches.matches[0];
    named_graph_command_syntax prepared{};
    prepared.kind = selected.id;
    prepared.candidates = selected.candidates;
    bool gap{};
    for (size_t i = 0; i < 5; ++i) {
      const auto& capture = selected.captures[i];
      if (!capture.present) { gap = true; continue; }
      if (gap || capture.end != capture.begin+1) return status::invalid;
      prepared.names[i] = {input.raw(capture.begin),input.raw(capture.end-1)+1,true};
      ++prepared.name_count;
    }
    if (prepared.name_count < 2) return status::invalid;
    output = prepared;
    return status::matched;
  }
  if (result == status::invalid || result == status::exhausted) return result;
  object_diagnostic_input locations{};
  if (!diagnostic_ranges(input,stream,locations)) return status::native_error;
  const token_stream diagnostic_stream{&locations,locations.count,diagnostic_token};
  syntax_matches probes{};
  const auto diagnostic = match(names_diagnostics,diagnostic_stream,0,locations.count,
                                probes,{any_role_token,nullptr,1});
  if (diagnostic == status::invalid || diagnostic == status::exhausted) return diagnostic;
  if (diagnostic == status::matched && probes.count == 1) {
    const auto& probe = probes.matches[0];
    if (probe.id < 2 || probe.id > 5) return status::invalid;
    for (size_t i = 0; i < probe.id; ++i) {
      const auto& capture = probe.captures[i];
      if (!capture.present || capture.end != capture.begin+1) return status::invalid;
      if (diagnostic_stream.at(diagnostic_stream.user,capture.begin).kind != ckit::token_kind::identifier) {
        const auto& range = locations.arguments[i];
        output.problem = {context.token_at(range.begin).source.begin,
                          context.token_at(range.end-1).source.end};
        break;
      }
    }
  }
  return status::native_error;
}

char const* named_graph_command_signature(uint64_t kind) noexcept {
  for (const auto& operation : named_graph_operations)
    if (operation.kind == kind) return operation.signature;
  return "unknown named graph command grammar operation";
}

char const* object_command_signature(uint64_t kind,object_query query) noexcept {
  if(kind==stats_kind)switch(query){
    case object_query::rs_score:return "expected rs_score(NAME[, WORK])";
    case object_query::rs_fold:return "expected rs_fold(DEST, SOURCE)";
    case object_query::rs_fold_input:return "expected rs_fold_input(DEST, SOURCE)";
    case object_query::chart_free:return "expected chart_free(DEST, SOURCE)";
    case object_query::rs_spr_sweep:return "expected rs_spr_sweep(DEST, CARRIER)";
    case object_query::rs_spr_descent:return "expected rs_spr_descent(DEST, CARRIER, MAX_SWEEPS)";
    case object_query::rs_spr_descent_reuse:return "expected rs_spr_descent_reuse(DEST, CARRIER, MAX_SWEEPS, CUT_BATCH)";
    case object_query::rs_locus_spr:return "expected rs_locus_spr(DEST, SOURCE, \"ANCHOR_NAME\", ANCHOR_LEAVES, SLOT, MAX_TRIALS)";
    case object_query::rs_locus_search:return "expected rs_locus_search(DEST, SOURCE, BUILDER, clade(\"NAME\", LEAVES), SLOT, SEED, STARTS)";
    case object_query::rs_locus_search_begin:return "expected rs_locus_search_begin(SESSION, SOURCE, BUILDER, clade(\"NAME\", LEAVES), SLOT, SEED, STARTS[, WORKERS])";
    case object_query::rs_locus_search_advance:return "expected rs_locus_search_advance(SESSION, COMPLETE_START_QUOTA)";
    case object_query::rs_locus_search_status:return "expected rs_locus_search_status(SESSION)";
    case object_query::rs_locus_search_finish:return "expected rs_locus_search_finish(OUT, SESSION)";
    case object_query::rs_locus_search_drop:return "expected rs_locus_search_drop(SESSION)";
    case object_query::rs_locus_search_checkpoint:return "expected rs_locus_search_checkpoint(SESSION, PATH[, WORK])";
    case object_query::rs_locus_search_restore:return "expected rs_locus_search_restore(SESSION, BASIS, PATH[, WORK])";
    case object_query::rs_locus_round:return "expected rs_locus_round(DEST, SOURCE, BUILDER, clade(\"NAME\", LEAVES), SLOT, SEED, STARTS)";
    case object_query::rs_locus_round_protected:return "expected rs_locus_round_protected(DEST, SOURCE, BUILDER, clade(\"NAME\", LEAVES), SLOT, SEED, STARTS)";
    case object_query::rs_locus_trajectory:return "expected rs_locus_trajectory(OUT, BUILDER, SEED, LOCI, STARTS)";
    case object_query::rs_locus_trajectory_whole:return "expected rs_locus_trajectory_whole(OUT, BUILDER, SEED, MIN, MAX, LOCI, STARTS, WORK)";
    case object_query::rs_local_domain_begin:
    case object_query::rs_local_domain_carve:
    case object_query::rs_local_domain_induced:
    case object_query::rs_local_domain_induced_optimize:
    case object_query::rs_local_domain_advance:
    case object_query::rs_local_domain_status:
    case object_query::rs_local_domain_finish:
    case object_query::rs_local_domain_drop:
    case object_query::rs_local_domain_checkpoint:
    case object_query::rs_local_domain_restore:
    case object_query::rs_local_domain_query:
    case object_query::rs_local_domain_experiment:
    case object_query::rs_local_domain_large_experiment:
    case object_query::rs_local_domain_large_experiment_from_fold:
    case object_query::rs_local_domain_scaffold:
    case object_query::rs_local_domain_scaffold_spr:
    case object_query::rs_local_domain_enrich:
    case object_query::rs_local_domain_enrich_status:
    case object_query::rs_local_domain_enrich_begin:
    case object_query::rs_local_domain_enrich_part:
    case object_query::rs_local_domain_enrich_end:
    case object_query::rs_local_domain_sweep:
    case object_query::rs_local_domain_optimize:
    case object_query::rs_local_domain_split:
    case object_query::rs_local_domain_session_begin:
    case object_query::rs_local_domain_line_begin:
    case object_query::rs_local_domain_session_advance:
    case object_query::rs_local_domain_session_status:
    case object_query::rs_local_domain_session_discard:
    case object_query::rs_local_domain_fork:
    case object_query::rs_local_domain_refine:
    case object_query::rs_local_domain_refine_status:
    case object_query::rs_local_prepare:
    case object_query::rs_local_prepare_first:
    case object_query::rs_local_domain_continue:
    case object_query::rs_local_refine_next:
    case object_query::rs_local_refine_next_cuts:
    case object_query::rs_local_refine_publish:
    case object_query::rs_local_refine_discard:
    case object_query::rs_local_refine_prepared_status:
      return local_domain_command_signature(query);
    case object_query::rs_part_bank_carrier:return "expected rs_part_bank_carrier(OUT, BANK)";
    case object_query::rs_spr_begin:return "expected rs_spr_begin(SESSION, CARRIER, CUT_BATCH)";
    case object_query::rs_spr_advance:return "expected rs_spr_advance(SESSION, MAX_BATCHES)";
    case object_query::rs_spr_status:return "expected rs_spr_status(SESSION)";
    case object_query::rs_spr_finish:return "expected rs_spr_finish(DEST, SESSION)";
    case object_query::rs_spr_drop:return "expected rs_spr_drop(SESSION)";
    case object_query::rs_spr_checkpoint:return "expected rs_spr_checkpoint(SESSION, PATH)";
    case object_query::rs_spr_restore:return "expected rs_spr_restore(SESSION, CARRIER, PATH)";
    case object_query::rs_descent_begin:return "expected rs_descent_begin(SESSION, CARRIER, CUT_BATCH, MAX_SWEEPS)";
    case object_query::rs_descent_advance:return "expected rs_descent_advance(SESSION, MAX_BATCHES)";
    case object_query::rs_descent_status:return "expected rs_descent_status(SESSION)";
    case object_query::rs_descent_finish:return "expected rs_descent_finish(SESSION, OUTPUT)";
    case object_query::rs_descent_drop:return "expected rs_descent_drop(SESSION)";
    case object_query::rs_descent_checkpoint:return "expected rs_descent_checkpoint(SESSION, PATH)";
    case object_query::rs_descent_restore:return "expected rs_descent_restore(SESSION, BASIS, PATH)";
    case object_query::rs_chart_begin_parallel:return "expected rs_chart_begin_parallel(SESSION, BANK, MIN_LEAVES, MAX_LEAVES, HARD_PREFIX_CAP, HARD_WITNESS_CAP, WORKERS)";
    case object_query::rs_spr_advance_parallel:return "expected rs_spr_advance_parallel(SESSION, MAX_BATCHES, WORKERS)";
    case object_query::rs_descent_advance_parallel:return "expected rs_descent_advance_parallel(SESSION, MAX_BATCHES, WORKERS)";
    case object_query::rs_chart_advance_parallel:return "expected rs_chart_advance_parallel(SESSION, COMPLETED_PREFIX_QUOTA, WORKERS)";
    case object_query::rs_chart_begin:return "expected rs_chart_begin(SESSION, BANK, MIN_LEAVES, MAX_LEAVES, HARD_PREFIX_CAP, HARD_WITNESS_CAP)";
    case object_query::rs_chart_advance:return "expected rs_chart_advance(SESSION, COMPLETED_PREFIX_QUOTA)";
    case object_query::rs_chart_status:return "expected rs_chart_status(SESSION)";
    case object_query::rs_chart_finish:return "expected rs_chart_finish(SESSION, OUTPUT)";
    case object_query::rs_chart_drop:return "expected rs_chart_drop(SESSION)";
    case object_query::rs_chart_builder_begin:return "expected rs_chart_builder_begin(BUILDER, BANK, MIN_LEAVES, MAX_LEAVES)";
    case object_query::rs_chart_builder_add:return "expected rs_chart_builder_add(BUILDER, DONOR)";
    case object_query::rs_chart_builder_status:return "expected rs_chart_builder_status(BUILDER)";
    case object_query::rs_chart_builder_drop:return "expected rs_chart_builder_drop(BUILDER)";
    case object_query::rs_chart_builder_search:return "expected rs_chart_builder_search(SESSION, BUILDER, HARD_PREFIX_CAP, HARD_WITNESS_CAP)";
    case object_query::rs_chart_builder_checkpoint:return "expected rs_chart_builder_checkpoint(BUILDER, PATH)";
    case object_query::rs_chart_builder_restore:return "expected rs_chart_builder_restore(BUILDER, BANK, PATH)";
    case object_query::rs_chart_checkpoint:return "expected rs_chart_checkpoint(SESSION, PATH)";
    case object_query::rs_chart_restore:return "expected rs_chart_restore(SESSION, BANK, PATH)";
    case object_query::rs_part_display:return "expected rs_part_display(DEST, CARRIER, PART_LEAVES, SOURCE0, SOURCE1, LEFT, RIGHT)";
    case object_query::rs_part_joint:return "expected rs_part_joint(DEST, CARRIER, PART_LEAVES, SOURCE0, SOURCE1)";
    case object_query::rs_part_bnb:return "expected rs_part_bnb(DEST, CARRIER, PART_LEAVES, SOURCE0, SOURCE1)";
    case object_query::rs_part_bnb_cached:return "expected rs_part_bnb_cached(DEST, CARRIER, PART_LEAVES, SOURCE0, SOURCE1)";
    case object_query::rs_part_bnb_cached_early:return "expected rs_part_bnb_cached_early(DEST, CARRIER, PART_LEAVES, SOURCE0, SOURCE1)";
    case object_query::rs_part_joint3:return "expected rs_part_joint3(DEST, CARRIER, PART_LEAVES, SOURCE0, SOURCE1, SOURCE2)";
    case object_query::rs_part_bnb_cached_early3:return "expected rs_part_bnb_cached_early3(DEST, CARRIER, PART_LEAVES, SOURCE0, SOURCE1, SOURCE2)";
    case object_query::rs_part_bnb3:return "expected rs_part_bnb3(DEST, CARRIER, PART_LEAVES, SOURCE0, SOURCE1, SOURCE2)";
    case object_query::rs_part_bnb_cached3:return "expected rs_part_bnb_cached3(DEST, CARRIER, PART_LEAVES, SOURCE0, SOURCE1, SOURCE2)";
    case object_query::rs_part_bank_begin:return "expected rs_part_bank_begin(BANK, CARRIER, clade(\"FULL_LOGICAL_NAME\", PART_LEAVES))";
    case object_query::rs_part_bank_begin_partitioned:return "expected rs_part_bank_begin(BANK, CARRIER, clade(\"FULL_LOGICAL_NAME\", PART_LEAVES), partitioned)";
    case object_query::rs_part_bank_add:return "expected rs_part_bank_add(BANK, DONOR)";
    case object_query::rs_part_bank_round:return "expected rs_part_bank_round(DEST, BANK, SEED, DRAWS)";
    case object_query::rs_part_bank_round_continue:return "expected rs_part_bank_round(DEST, BANK, DRAWS)";
    case object_query::rs_sampled_round:return "expected rs_sampled_round(DEST, BANK, CARRIER, SEED, DRAWS, MIN_LEAVES, MAX_LEAVES)";
    case object_query::rs_sampled_search:return "expected rs_sampled_search(DEST, CARRIER, SEED, ROUNDS, DRAWS, MIN_LEAVES, MAX_LEAVES)";
    case object_query::rs_sampled_search_continue:return "expected rs_sampled_search(DEST, SOURCE, ROUNDS)";
    case object_query::rs_part_bank_add_pair:return "expected rs_part_bank_add_pair(BANK, DONOR, PART_LEAVES, \"FULL_LOGICAL_NAME\")";
    case object_query::rs_part_bank_joint:return "expected rs_part_bank_joint(DEST, BANK)";
    case object_query::rs_part_bank_pair:return "expected rs_part_bank_joint(DEST, BANK, clade(\"FULL_LOGICAL_NAME\", PART_LEAVES))";
    case object_query::rs_part_bank_triple:return "expected rs_part_bank_joint(DEST, BANK, clade(\"B_NAME\", B_LEAVES), clade(\"C_NAME\", C_LEAVES))";
    case object_query::rs_part_bank_triple_global_bnb:return "expected rs_part_bank_global_bnb(DEST, BANK, clade(\"B_NAME\", B_LEAVES), clade(\"C_NAME\", C_LEAVES))";
    case object_query::rs_part_bank_triple_bnb:return "expected rs_part_bank_bnb(DEST, BANK, clade(\"B_NAME\", B_LEAVES), clade(\"C_NAME\", C_LEAVES))";
    case object_query::rs_part_bank_pair_bnb:return "expected rs_part_bank_bnb(DEST, BANK, clade(\"FULL_LOGICAL_NAME\", PART_LEAVES))";
    case object_query::rs_part_bank_pair_bnb_cached:return "expected rs_part_bank_bnb_cached(DEST, BANK, clade(\"FULL_LOGICAL_NAME\", PART_LEAVES))";
    case object_query::rs_part_bank_pair_bnb_cached_early:return "expected rs_part_bank_bnb_cached_early(DEST, BANK, clade(\"FULL_LOGICAL_NAME\", PART_LEAVES))";
    case object_query::rs_part_bank_bnb:return "expected rs_part_bank_bnb(DEST, BANK)";
    case object_query::rs_part_bank_bnb_cached:return "expected rs_part_bank_bnb_cached(DEST, BANK)";
    case object_query::rs_part_bank_bnb_cached_early:return "expected rs_part_bank_bnb_cached_early(DEST, BANK)";
    case object_query::rs_part_bank_stats:return "expected rs_part_bank_stats(BANK)";
    case object_query::rs_part_bank_retire:return "expected rs_part_bank_retire(BANK)";
    case object_query::rs_fold_stats:return "expected rs_fold_stats(FOLD)";
    case object_query::rs_drop:return "expected rs_drop(FOLD)";
    case object_query::rs_share:return "expected rs_share(DEST, FOLD)";
    case object_query::rs_compatible:return "expected rs_compatible(LEFT, RIGHT)";
    case object_query::rs_union:return "expected rs_union(DEST, LEFT, RIGHT)";
    case object_query::rs_envelopes:return "expected rs_envelopes(FOLD)";
    case object_query::rs_context:return "expected rs_context(FOLD, CUT)";
    case object_query::rs_context_envelopes:return "expected rs_context_envelopes(CARRIER, CUT, GRAMMAR, PARTITION, SLOT)";
    case object_query::rs_optimize:return "expected rs_optimize(DEST, GRAMMAR)";
    case object_query::rs_context_optimize:return "expected rs_context_optimize(DEST, CARRIER, CUT, GRAMMAR, PARTITION, SLOT)";
    case object_query::rs_checkpoint:return "expected rs_checkpoint(FOLD, \"PATH\")";
    case object_query::rs_checkpoint_continuation:return "expected rs_checkpoint(FOLD, \"PATH\", continuation)";
    case object_query::rs_search_restore:return "expected rs_search_restore(DEST, \"PATH\")";
    case object_query::rs_scaffold_bounds:return "expected rs_scaffold_bounds(DEST, BANK, MIN_LEAVES, MAX_LEAVES)";
    case object_query::rs_scaffold_optimize:return "expected rs_scaffold_optimize(DEST, BANK, MIN_LEAVES, MAX_LEAVES, MAX_EXTRA_WITNESSES)";
    case object_query::rs_scaffold_optimize_bnb:return "expected rs_scaffold_optimize_bnb(DEST, BANK, MIN_LEAVES, MAX_LEAVES, MAX_EXTRA_WITNESSES)";
    case object_query::rs_chart_bounds:return "expected rs_chart_bounds(DEST, BANK, MIN_LEAVES, MAX_LEAVES)";
    case object_query::rs_chart_prefix_bounds:return "expected rs_chart_prefix_bounds(DEST, BANK, MIN_LEAVES, MAX_LEAVES, PREFIX_COUNT, PREFIX_ORDINAL)";
    case object_query::rs_chart_prefix_fanout:return "expected rs_chart_prefix_fanout(DEST, BANK, MIN_LEAVES, MAX_LEAVES, PARENT_COUNT, PARENT_ORDINAL, MAX_CHILDREN)";
    case object_query::rs_chart_optimize:return "expected rs_chart_optimize(DEST, BANK, MIN_LEAVES, MAX_LEAVES, MAX_PREFIXES, MAX_EXTRA_WITNESSES)";
    case object_query::rs_part_bank_add_chart:return "expected rs_part_bank_add_chart(BANK, DONOR, MIN_LEAVES, MAX_LEAVES)";
    case object_query::rs_part_bank_accumulate:return "expected rs_part_bank_accumulate(BANK, SEED, MAX_LOCI, DRAWS, MIN_LEAVES, MAX_LEAVES)";
    case object_query::rs_part_bank_accumulate_preserving:return "expected rs_part_bank_accumulate_preserving(BANK, SEED, MAX_LOCI, DRAWS, MIN_LEAVES, MAX_LEAVES)";
    case object_query::rs_part_bank_accumulation_begin:return "expected rs_part_bank_accumulation_begin(BANK, SEED, DRAWS, MIN_LEAVES, MAX_LEAVES)";
    case object_query::rs_part_bank_accumulation_next:return "expected rs_part_bank_accumulation_next(BANK, MAX_LOCI)";
    case object_query::rs_part_bank_accumulation_status:return "expected rs_part_bank_accumulation_status(BANK)";
    case object_query::rs_part_bank_checkpoint:return "expected rs_part_bank_checkpoint(BANK, \"PATH\")";
    case object_query::rs_part_bank_checkpoint_continuation:return "expected rs_part_bank_checkpoint(BANK, \"PATH\", continuation)";
    case object_query::rs_part_bank_checkpoint_accumulation:return "expected rs_part_bank_checkpoint(BANK, \"PATH\", accumulation)";
    case object_query::rs_part_bank_restore:return "expected rs_part_bank_restore(BANK, \"PATH\")";
    case object_query::rs_conditional_chart_builder_begin:
    case object_query::rs_conditional_chart_builder_add:
    case object_query::rs_conditional_chart_builder_status:
    case object_query::rs_conditional_chart_builder_drop:
    case object_query::rs_conditional_chart_search:
    case object_query::rs_conditional_chart_advance:
    case object_query::rs_conditional_chart_advance_parallel:
    case object_query::rs_conditional_chart_status:
    case object_query::rs_conditional_chart_finish:
    case object_query::rs_conditional_chart_drop:
    case object_query::rs_conditional_chart_builder_checkpoint:
    case object_query::rs_conditional_chart_builder_restore:
    case object_query::rs_conditional_chart_checkpoint:
    case object_query::rs_conditional_chart_restore:
    case object_query::rs_conditional_chart_accumulation_begin:
    case object_query::rs_conditional_chart_accumulation_next:
    case object_query::rs_conditional_chart_accumulation_status:
    case object_query::rs_conditional_chart_accumulation_checkpoint:
    case object_query::rs_conditional_chart_accumulation_restore:
      return conditional_chart_command_signature(query);
    case object_query::inventory:break;
  }
  switch (kind) {
    case load_kind: return "expected load(NAME, \"PATH\")";
    case stats_kind: return "expected stats(NAME)";
    case save_kind: return "expected save(NAME, \"PATH\") or save(NAME, \"PATH\", newick)";
    case drop_kind: return "expected drop(NAME)";
    case validate_kind: return "expected validate(NAME0[, NAME1[, NAME2[, NAME3]]])";
    default: return "unknown object command grammar operation";
  }
}

bool recognize_constant(ckit::context& context, ckit::delta& delta,
                        size_t begin, size_t end, constant_syntax& output) noexcept {
  lexical_input input{&context, begin, end};
  size_t count{};
  for (size_t i = begin; i < end; ++i)
    if (context.token_at(i).kind != ckit::token_kind::newline) ++count;
  const token_stream stream{&input, count, token_at};
  syntax_matches matches{};
  const auto outcome = match(declaration, stream, 0, count, matches,
                             {numeric_token, nullptr, 1});
  if (outcome != status::matched || !matches.count) {
    delta.fail("expected const NAME = EXPR", context.subject().source);
    return false;
  }
  // Authored order makes a sole identifier an inferred alias rather than a
  // numeric coercion. Whole-production matching still accepts `alias + 1` via
  // the numeric alternative; no premature choice hides its suffix.
  auto const& selected = matches.matches[0];
  auto const& named = selected.captures[0];
  auto const& initialized = selected.captures[1];
  output = {input.raw(named.begin), input.raw(named.end - 1) + 1,
            input.raw(initialized.begin), input.raw(initialized.end - 1) + 1,
            initializer(selected.id)};
  return true;
}

static status recognize_checkpoint_group(ckit::context& context,token_range range,
    ckit::grammarlet_handle parent,bool retained,token_range* ranges,size_t& count,ckit::span& problem) noexcept {
  if(!range.present||range.begin>=range.end||range.end>context.token_count())return status::native_error;
  problem={context.token_at(range.begin).source.begin,context.token_at(range.end-1).source.end};
  original_arguments arguments{};const auto composed=compose_original_arguments(context,range.begin,range.end,parent,arguments);
  if(composed!=status::matched){problem=arguments.problem;return composed;}
  const auto wrapper=context.owner().grammarlet(context.subject().handle,arguments.wrapper.index);
  argument_input input{&context,&arguments,range.begin,wrapper.first_token,wrapper.first_token+wrapper.token_count-1};
  const token_stream stream{&input,input.count(),argument_token};syntax_matches matched{};
  const auto result=match(retained?checkpoint_retain_syntax:checkpoint_scan_syntax,stream,0,stream.count,matched,{argument_role,&input,2});
  if(result==status::invalid||result==status::exhausted)return result;
  if(result!=status::matched||matched.count!=1)return status::native_error;
  count=arguments.count;
  if((!retained&&count!=4)||(retained&&count!=2&&count!=3))return status::invalid;
  for(size_t i=0;i<count;++i){const auto& capture=matched.matches[0].captures[i];
    if(!capture.present||capture.begin!=2+2*i||capture.end!=capture.begin+1)return status::invalid;
    ranges[i]=arguments.ranges[i];
  }
  return status::matched;
}

ckit::grammar::status recognize_resident_command(ckit::context& context,
    size_t begin, size_t end, resident_command_syntax& output) noexcept {
  lexical_input input{&context, begin, end};
  size_t count{};
  for (size_t i = begin; i < end; ++i)
    if (context.token_at(i).kind != ckit::token_kind::newline) ++count;
  const token_stream stream{&input, count, token_at};
  syntax_matches prefix{};
  auto targeted = status::no_match;
  for (auto const& group : resident_prefix_groups) {
    targeted = match(group, stream, 0, count, prefix);
    if (targeted != status::no_match) break;
  }
  if (targeted != status::matched) return targeted;
  if (prefix.count != 1) return status::invalid;
  resident_operation const* operation{};
  for (auto const& candidate : resident_operations)
    if (candidate.kind == (prefix.matches[0].id&0xffffu) && candidate.prefix_variant == (prefix.matches[0].id>>16)) { operation = &candidate; break; }
  if (!operation) return status::invalid;
  output = {};
  output.kind = operation->kind;
  output.record_operation = operation->prefix_variant;
  if (operation->kind == merger_collect_all_kind || operation->kind == merger_collect_all_rounds_kind ||
      operation->kind == merger_publish_trimmed_kind) {
    // The same token-tree boundary composition used by the other expression
    // commands retains exact nested ranges and their real wrapper parent.
    output.problem = context.subject().source;
    original_arguments arguments{};
    const auto composed = compose_original_arguments(context,begin,end,arguments);
    if (composed != status::matched) { output.problem = arguments.problem; return composed; }
    const auto wrapper = context.owner().grammarlet(context.subject().handle,arguments.wrapper.index);
    argument_input roles{&context,&arguments,input.raw(0),wrapper.first_token,
                         wrapper.first_token+wrapper.token_count-1};
    const token_stream role_stream{&roles,roles.count(),argument_token};
    syntax_matches matched{};
    const auto outcome = match(operation->syntax,role_stream,0,role_stream.count,matched,
                               {argument_role,&roles,2});
    if (outcome == status::invalid || outcome == status::exhausted) return outcome;
    if (outcome != status::matched) return status::native_error;
    if (matched.count != 1 || (matched.matches[0].id & 0xffffu) != operation->kind) return status::invalid;
    const auto& selected = matched.matches[0];
    resident_command_syntax prepared{};
    prepared.kind = operation->kind; prepared.candidates = selected.candidates;
    prepared.record_operation = selected.id >> 16;
    if(prepared.record_operation==8){
      output.record_operation=8;prepared.name_count=2;
      for(size_t i=0;i<2;++i){const auto& capture=selected.captures[i];
        if(!capture.present||capture.begin!=2+2*i||capture.end!=capture.begin+1)return status::invalid;
        prepared.names[i]=arguments.ranges[i];
      }
      size_t scan_count{},retain_count{};
      auto result=recognize_checkpoint_group(context,arguments.ranges[2],arguments.wrapper,false,
        prepared.source_edges,scan_count,output.problem);
      if(result!=status::matched)return result;
      result=recognize_checkpoint_group(context,arguments.ranges[3],arguments.wrapper,true,
        prepared.source_edges+scan_count,retain_count,output.problem);
      if(result!=status::matched)return result;
      prepared.edge_count=scan_count+retain_count;output=prepared;return status::matched;
    }
    prepared.name_count = reference_rf_operation(prepared.record_operation) ? 3 : prepared.record_operation==4 ? 1 : operation->name_captures;
    prepared.edge_count = prepared.record_operation && prepared.record_operation!=6 && prepared.record_operation!=7 ? 0 : operation->edge_captures;
    if(prepared.record_operation==7)prepared.edge_count=selected.captures[7].present?6:selected.captures[6].present?5:4;
    for (size_t i = 0; i < prepared.name_count+prepared.edge_count; ++i) {
      const auto& capture = selected.captures[i];
      if (!capture.present || capture.begin != 2+2*i || capture.end != capture.begin+1)
        return status::invalid;
      if (i < prepared.name_count) prepared.names[i] = arguments.ranges[i];
      else prepared.source_edges[i-prepared.name_count] = arguments.ranges[i];
    }
    output = prepared;
    return status::matched;
  }
  syntax_matches matches{};
  const auto outcome = match(operation->syntax, stream, 0, count, matches);
  if (outcome == status::matched && matches.count == 1) {
    auto const& selected = matches.matches[0];
    resident_command_syntax prepared{};
    prepared.kind = operation->kind;
    prepared.record_operation = selected.id >> 16;
    prepared.candidates = selected.candidates;
    bool gap{};
    const auto names = reference_rf_operation(prepared.record_operation) ? size_t{3} : size_t(operation->name_captures);
    for (size_t i = 0; i < names; ++i) {
      auto const& captured = selected.captures[i];
      if (!captured.present) { gap = true; continue; }
      if (gap || captured.begin >= captured.end) return status::invalid;
      prepared.names[i] = {input.raw(captured.begin),
                           input.raw(captured.end - 1) + 1, true};
      ++prepared.name_count;
    }
    if (!prepared.name_count) return status::invalid;
    if (operation->edge_capture != no_capture) {
      bool gap{};
      for (size_t i = 0; i < operation->edge_captures; ++i) {
        auto const& edge = selected.captures[(reference_rf_operation(prepared.record_operation) ? 3 : operation->edge_capture) + i];
        if (!edge.present) { gap = true; continue; }
        if (gap || edge.end != edge.begin + 1) return status::invalid;
        prepared.source_edges[i] = {input.raw(edge.begin), input.raw(edge.end - 1) + 1, true};
        ++prepared.edge_count;
      }
      if (!prepared.edge_count) return status::invalid;
    }
    output = prepared;
    return status::matched;
  }
  if (outcome == status::invalid || outcome == status::exhausted) return outcome;
  return status::native_error;
}

char const* resident_command_signature(uint64_t kind,uint64_t variant) noexcept {
  if(kind==merger_publish_trimmed_kind&&variant==8)
    return "expected spr_checkpoint(DEST,SOURCE,scan(R,C,P,N),retain(COMMITS,ROWS[,MS]))";
  for (auto const& operation : resident_operations)
    if (operation.kind == kind && operation.prefix_variant == variant) return operation.signature;
  return "unknown resident command grammar operation";
}

ckit::grammar::binary_syntax_description const& numeric_syntax() noexcept {
  return numeric;
}

ckit::grammar::syntax_description const numeric_closing_syntax{numeric_closer,1,false};
ckit::grammar::operand_syntax_description const& numeric_operands() noexcept {
  return numeric_operand_syntax;
}

} // namespace ogi_phylo::larch3::grammar_detail
