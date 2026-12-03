#include "larch3_grammar.hpp"
#include "rs_local_experiment_internal.hpp"

namespace ogi_phylo::larch3::grammar_detail {
namespace {
using namespace ckit::grammar;
constexpr requirement inputs[]{
  {syntax_key, false}, {command_key, true}
};
struct boundary_rule { argument_component component; bool nested; argument_action action; };
constexpr boundary_rule boundary_rules[]{
  {argument_component::opening,false,argument_action::enter},
  {argument_component::opening,true,argument_action::enter},
  {argument_component::closing,false,argument_action::reject},
  {argument_component::closing,true,argument_action::leave},
  {argument_component::separator,false,argument_action::separate},
  {argument_component::separator,true,argument_action::keep},
  {argument_component::other,false,argument_action::keep},
  {argument_component::other,true,argument_action::keep}
};
constexpr predicate expression_matches[][2]{
  {{0,0,__UINT64_MAX__,sample_kind},{0,5,__UINT64_MAX__,2}},
  {{0,0,__UINT64_MAX__,sample_batch_kind},{0,5,__UINT64_MAX__,3}},
  {{0,0,__UINT64_MAX__,extract_kind},{0,5,__UINT64_MAX__,1}},
  {{0,0,__UINT64_MAX__,extract_many_kind},{0,5,__UINT64_MAX__,1}},
  {{0,0,__UINT64_MAX__,extract_many_kind},{0,5,__UINT64_MAX__,2}},
  {{0,0,__UINT64_MAX__,extract_many_kind},{0,5,__UINT64_MAX__,3}},
  {{0,0,__UINT64_MAX__,extract_many_kind},{0,5,__UINT64_MAX__,4}}
};
constexpr clause expression_clauses[]{
  {expression_matches[0],2,uint16_t(expression_action::plain_names),0,{},false,true,0},
  {expression_matches[1],2,uint16_t(expression_action::sample_batch),0,{},false,true,0},
  {expression_matches[2],2,uint16_t(expression_action::plain_names),0,{},false,true,0},
  {expression_matches[3],2,uint16_t(expression_action::prefixed_names),0,{},false,true,0},
  {expression_matches[4],2,uint16_t(expression_action::prefixed_names),0,{},false,true,0},
  {expression_matches[5],2,uint16_t(expression_action::prefixed_names),0,{},false,true,0},
  {expression_matches[6],2,uint16_t(expression_action::prefixed_names),0,{},false,true,0}
};
constexpr semantic_description expression_meaning{
  inputs,2,expression_clauses,7,command_key,ckit::fact_domain::semantic
};
constexpr expression_policy expression_policies[]{
  {2,6,5,false},{2,6,5,true},{2,6,5,true},{1,6,5,false},
  {3,uint8_t(rf_numeric_word),uint8_t(rf_numeric_count_word),false},
  {4,uint8_t(part_numeric_word),uint8_t(part_numeric_count_word),false},
  {5,uint8_t(part3_numeric_word),uint8_t(part_numeric_count_word),false},
  {2,6,5,false},{1,6,5,false},
  {3,uint8_t(sampled_round_numeric_word),uint8_t(sampled_round_count_word),false},
  {3,uint8_t(sampled_round_numeric_word),uint8_t(locus_parallel_count_word),false},
  // Four names1..8 and four expressions9..12; query13/environment14/count15.
  {4,9,15,false},
  // Three names1..6, quoted ROOTS7, expressions8..11/count12, query13/env14.
  {3,8,12,false},
  {3,8,12,false},
  // Three names1..6, quoted original-W carriers7, zero expressions/count12.
  {3,8,12,false}
};
constexpr predicate rs_context_matches[][4]{
  {{0,0,__UINT64_MAX__,stats_kind},{0,object_query_word,__UINT64_MAX__,uint64_t(object_query::rs_context)},
   {0,5,__UINT64_MAX__,1},{0,15,__UINT64_MAX__,0}},
  {{0,0,__UINT64_MAX__,stats_kind},{0,object_query_word,__UINT64_MAX__,uint64_t(object_query::rs_context_envelopes)},
   {0,5,__UINT64_MAX__,3},{0,15,__UINT64_MAX__,0}},
  {{0,0,__UINT64_MAX__,stats_kind},{0,object_query_word,__UINT64_MAX__,uint64_t(object_query::rs_context_optimize)},
   {0,rf_numeric_count_word,__UINT64_MAX__,3},{0,15,__UINT64_MAX__,0}},
  {{0,0,__UINT64_MAX__,stats_kind},{0,object_query_word,__UINT64_MAX__,uint64_t(object_query::rs_spr_descent)},
   {0,5,__UINT64_MAX__,1},{0,15,__UINT64_MAX__,0}},
  {{0,0,__UINT64_MAX__,stats_kind},{0,object_query_word,__UINT64_MAX__,uint64_t(object_query::rs_spr_descent_reuse)},
   {0,5,__UINT64_MAX__,2},{0,15,__UINT64_MAX__,0}},
  {{0,0,__UINT64_MAX__,stats_kind},{0,object_query_word,__UINT64_MAX__,uint64_t(object_query::rs_part_display)},
   {0,part_numeric_count_word,__UINT64_MAX__,3},{0,15,__UINT64_MAX__,0}},
  {{0,0,__UINT64_MAX__,stats_kind},{0,object_query_word,__UINT64_MAX__,uint64_t(object_query::rs_part_joint)},
   {0,part_numeric_count_word,__UINT64_MAX__,1},{0,15,__UINT64_MAX__,0}},
  {{0,0,__UINT64_MAX__,stats_kind},{0,object_query_word,__UINT64_MAX__,uint64_t(object_query::rs_part_bnb)},
   {0,part_numeric_count_word,__UINT64_MAX__,1},{0,15,__UINT64_MAX__,0}},
  {{0,0,__UINT64_MAX__,stats_kind},{0,object_query_word,__UINT64_MAX__,uint64_t(object_query::rs_part_bnb_cached)},
   {0,part_numeric_count_word,__UINT64_MAX__,1},{0,15,__UINT64_MAX__,0}},
  {{0,0,__UINT64_MAX__,stats_kind},{0,object_query_word,__UINT64_MAX__,uint64_t(object_query::rs_part_bnb_cached_early)},
   {0,part_numeric_count_word,__UINT64_MAX__,1},{0,15,__UINT64_MAX__,0}},
  {{0,0,__UINT64_MAX__,stats_kind},{0,object_query_word,__UINT64_MAX__,uint64_t(object_query::rs_part_joint3)},
   {0,part_numeric_count_word,__UINT64_MAX__,1},{0,15,__UINT64_MAX__,0}},
  {{0,0,__UINT64_MAX__,stats_kind},{0,object_query_word,__UINT64_MAX__,uint64_t(object_query::rs_part_bnb_cached_early3)},
   {0,part_numeric_count_word,__UINT64_MAX__,1},{0,15,__UINT64_MAX__,0}},
  {{0,0,__UINT64_MAX__,stats_kind},{0,object_query_word,__UINT64_MAX__,uint64_t(object_query::rs_part_bnb3)},
   {0,part_numeric_count_word,__UINT64_MAX__,1},{0,15,__UINT64_MAX__,0}},
  {{0,0,__UINT64_MAX__,stats_kind},{0,object_query_word,__UINT64_MAX__,uint64_t(object_query::rs_part_bnb_cached3)},
   {0,part_numeric_count_word,__UINT64_MAX__,1},{0,15,__UINT64_MAX__,0}}
};
constexpr clause rs_context_clauses[]{
  {rs_context_matches[0],4,uint16_t(expression_action::one_name),0,{},false,true,0},
  {rs_context_matches[1],4,uint16_t(expression_action::plain_names),0,{},false,true,0},
  {rs_context_matches[2],4,uint16_t(expression_action::three_names),0,{},false,true,0},
  {rs_context_matches[3],4,uint16_t(expression_action::plain_names),0,{},false,true,0},
  {rs_context_matches[4],4,uint16_t(expression_action::plain_names),0,{},false,true,0},
  {rs_context_matches[5],4,uint16_t(expression_action::four_names),0,{},false,true,0},
  {rs_context_matches[6],4,uint16_t(expression_action::four_names),0,{},false,true,0},
  {rs_context_matches[7],4,uint16_t(expression_action::four_names),0,{},false,true,0},
  {rs_context_matches[8],4,uint16_t(expression_action::four_names),0,{},false,true,0},
  {rs_context_matches[9],4,uint16_t(expression_action::four_names),0,{},false,true,0},
  {rs_context_matches[10],4,uint16_t(expression_action::five_names),0,{},false,true,0},
  {rs_context_matches[11],4,uint16_t(expression_action::five_names),0,{},false,true,0},
  {rs_context_matches[12],4,uint16_t(expression_action::five_names),0,{},false,true,0},
  {rs_context_matches[13],4,uint16_t(expression_action::five_names),0,{},false,true,0}
};
constexpr predicate rs_spr_session_matches[][4]{
  {{0,0,__UINT64_MAX__,stats_kind},{0,object_query_word,__UINT64_MAX__,uint64_t(object_query::rs_spr_begin)},
   {0,5,__UINT64_MAX__,1},{0,15,__UINT64_MAX__,0}},
  {{0,0,__UINT64_MAX__,stats_kind},{0,object_query_word,__UINT64_MAX__,uint64_t(object_query::rs_spr_advance)},
   {0,5,__UINT64_MAX__,1},{0,15,__UINT64_MAX__,0}},
  {{0,0,__UINT64_MAX__,stats_kind},{0,object_query_word,__UINT64_MAX__,uint64_t(object_query::rs_spr_status)},
   {0,5,__UINT64_MAX__,0},{0,15,__UINT64_MAX__,0}},
  {{0,0,__UINT64_MAX__,stats_kind},{0,object_query_word,__UINT64_MAX__,uint64_t(object_query::rs_spr_finish)},
   {0,5,__UINT64_MAX__,0},{0,15,__UINT64_MAX__,0}},
  {{0,0,__UINT64_MAX__,stats_kind},{0,object_query_word,__UINT64_MAX__,uint64_t(object_query::rs_spr_drop)},
   {0,5,__UINT64_MAX__,0},{0,15,__UINT64_MAX__,0}},
  {{0,0,__UINT64_MAX__,stats_kind},{0,object_query_word,__UINT64_MAX__,uint64_t(object_query::rs_descent_begin)},
   {0,5,__UINT64_MAX__,2},{0,15,__UINT64_MAX__,0}},
  {{0,0,__UINT64_MAX__,stats_kind},{0,object_query_word,__UINT64_MAX__,uint64_t(object_query::rs_descent_advance)},
   {0,5,__UINT64_MAX__,1},{0,15,__UINT64_MAX__,0}},
  {{0,0,__UINT64_MAX__,stats_kind},{0,object_query_word,__UINT64_MAX__,uint64_t(object_query::rs_descent_status)},
   {0,5,__UINT64_MAX__,0},{0,15,__UINT64_MAX__,0}},
  {{0,0,__UINT64_MAX__,stats_kind},{0,object_query_word,__UINT64_MAX__,uint64_t(object_query::rs_descent_finish)},
   {0,5,__UINT64_MAX__,0},{0,15,__UINT64_MAX__,0}},
  {{0,0,__UINT64_MAX__,stats_kind},{0,object_query_word,__UINT64_MAX__,uint64_t(object_query::rs_descent_drop)},
   {0,5,__UINT64_MAX__,0},{0,15,__UINT64_MAX__,0}},
  {{0,0,__UINT64_MAX__,stats_kind},{0,object_query_word,__UINT64_MAX__,uint64_t(object_query::rs_chart_begin)},
   {0,5,__UINT64_MAX__,4},{0,15,__UINT64_MAX__,0}},
  {{0,0,__UINT64_MAX__,stats_kind},{0,object_query_word,__UINT64_MAX__,uint64_t(object_query::rs_chart_advance)},
   {0,5,__UINT64_MAX__,1},{0,15,__UINT64_MAX__,0}},
  {{0,0,__UINT64_MAX__,stats_kind},{0,object_query_word,__UINT64_MAX__,uint64_t(object_query::rs_chart_status)},
   {0,5,__UINT64_MAX__,0},{0,15,__UINT64_MAX__,0}},
  {{0,0,__UINT64_MAX__,stats_kind},{0,object_query_word,__UINT64_MAX__,uint64_t(object_query::rs_chart_finish)},
   {0,5,__UINT64_MAX__,0},{0,15,__UINT64_MAX__,0}},
  {{0,0,__UINT64_MAX__,stats_kind},{0,object_query_word,__UINT64_MAX__,uint64_t(object_query::rs_chart_drop)},
   {0,5,__UINT64_MAX__,0},{0,15,__UINT64_MAX__,0}}
};
constexpr clause rs_spr_session_clauses[]{
  {rs_spr_session_matches[0],4,uint16_t(expression_action::plain_names),0,{},false,true,0},
  {rs_spr_session_matches[1],4,uint16_t(expression_action::one_name),0,{},false,true,0},
  {rs_spr_session_matches[2],4,uint16_t(expression_action::bank_one_name),0,{},false,true,0},
  {rs_spr_session_matches[3],4,uint16_t(expression_action::bank_two_names),0,{},false,true,0},
  {rs_spr_session_matches[4],4,uint16_t(expression_action::bank_one_name),0,{},false,true,0},
  {rs_spr_session_matches[5],4,uint16_t(expression_action::plain_names),0,{},false,true,0},
  {rs_spr_session_matches[6],4,uint16_t(expression_action::one_name),0,{},false,true,0},
  {rs_spr_session_matches[7],4,uint16_t(expression_action::bank_one_name),0,{},false,true,0},
  {rs_spr_session_matches[8],4,uint16_t(expression_action::bank_two_names),0,{},false,true,0},
  {rs_spr_session_matches[9],4,uint16_t(expression_action::bank_one_name),0,{},false,true,0},
  {rs_spr_session_matches[10],4,uint16_t(expression_action::plain_names),0,{},false,true,0},
  {rs_spr_session_matches[11],4,uint16_t(expression_action::one_name),0,{},false,true,0},
  {rs_spr_session_matches[12],4,uint16_t(expression_action::bank_one_name),0,{},false,true,0},
  {rs_spr_session_matches[13],4,uint16_t(expression_action::bank_two_names),0,{},false,true,0},
  {rs_spr_session_matches[14],4,uint16_t(expression_action::bank_one_name),0,{},false,true,0}
};
constexpr predicate local_search_session_matches[][4]{
  {{0,0,__UINT64_MAX__,stats_kind},{0,object_query_word,__UINT64_MAX__,uint64_t(object_query::rs_locus_search_advance)},{0,5,__UINT64_MAX__,1},{0,15,__UINT64_MAX__,0}},
  {{0,0,__UINT64_MAX__,stats_kind},{0,object_query_word,__UINT64_MAX__,uint64_t(object_query::rs_locus_search_status)},{0,5,__UINT64_MAX__,0},{0,15,__UINT64_MAX__,0}},
  {{0,0,__UINT64_MAX__,stats_kind},{0,object_query_word,__UINT64_MAX__,uint64_t(object_query::rs_locus_search_finish)},{0,5,__UINT64_MAX__,0},{0,15,__UINT64_MAX__,0}},
  {{0,0,__UINT64_MAX__,stats_kind},{0,object_query_word,__UINT64_MAX__,uint64_t(object_query::rs_locus_search_drop)},{0,5,__UINT64_MAX__,0},{0,15,__UINT64_MAX__,0}}
};
constexpr clause local_search_session_clauses[]{
  {local_search_session_matches[0],4,uint16_t(expression_action::one_name),0,{},false,true,0},
  {local_search_session_matches[1],4,uint16_t(expression_action::bank_one_name),0,{},false,true,0},
  {local_search_session_matches[2],4,uint16_t(expression_action::bank_two_names),0,{},false,true,0},
  {local_search_session_matches[3],4,uint16_t(expression_action::bank_one_name),0,{},false,true,0}
};
constexpr semantic_description rs_spr_session_meaning{inputs,2,rs_spr_session_clauses,15,command_key,ckit::fact_domain::semantic};
constexpr semantic_description local_search_session_meaning{inputs,2,local_search_session_clauses,4,command_key,ckit::fact_domain::semantic};
constexpr predicate conditional_matches[][4]{
{{0,0,__UINT64_MAX__,stats_kind},{0,object_query_word,__UINT64_MAX__,uint64_t(object_query::rs_conditional_chart_builder_begin)},{0,5,__UINT64_MAX__,2},{0,15,__UINT64_MAX__,0}},
{{0,0,__UINT64_MAX__,stats_kind},{0,object_query_word,__UINT64_MAX__,uint64_t(object_query::rs_conditional_chart_builder_add)},{0,5,__UINT64_MAX__,0},{0,15,__UINT64_MAX__,0}},
{{0,0,__UINT64_MAX__,stats_kind},{0,object_query_word,__UINT64_MAX__,uint64_t(object_query::rs_conditional_chart_builder_status)},{0,5,__UINT64_MAX__,0},{0,15,__UINT64_MAX__,0}},
{{0,0,__UINT64_MAX__,stats_kind},{0,object_query_word,__UINT64_MAX__,uint64_t(object_query::rs_conditional_chart_builder_drop)},{0,5,__UINT64_MAX__,0},{0,15,__UINT64_MAX__,0}},
{{0,0,__UINT64_MAX__,stats_kind},{0,object_query_word,__UINT64_MAX__,uint64_t(object_query::rs_conditional_chart_search)},{0,5,__UINT64_MAX__,2},{0,15,__UINT64_MAX__,0}},
{{0,0,__UINT64_MAX__,stats_kind},{0,object_query_word,__UINT64_MAX__,uint64_t(object_query::rs_conditional_chart_advance)},{0,5,__UINT64_MAX__,1},{0,15,__UINT64_MAX__,0}},
{{0,0,__UINT64_MAX__,stats_kind},{0,object_query_word,__UINT64_MAX__,uint64_t(object_query::rs_conditional_chart_advance_parallel)},{0,5,__UINT64_MAX__,2},{0,15,__UINT64_MAX__,0}},
{{0,0,__UINT64_MAX__,stats_kind},{0,object_query_word,__UINT64_MAX__,uint64_t(object_query::rs_conditional_chart_status)},{0,5,__UINT64_MAX__,0},{0,15,__UINT64_MAX__,0}},
{{0,0,__UINT64_MAX__,stats_kind},{0,object_query_word,__UINT64_MAX__,uint64_t(object_query::rs_conditional_chart_finish)},{0,5,__UINT64_MAX__,0},{0,15,__UINT64_MAX__,0}},
{{0,0,__UINT64_MAX__,stats_kind},{0,object_query_word,__UINT64_MAX__,uint64_t(object_query::rs_conditional_chart_drop)},{0,5,__UINT64_MAX__,0},{0,15,__UINT64_MAX__,0}},
{{0,0,__UINT64_MAX__,stats_kind},{0,object_query_word,__UINT64_MAX__,uint64_t(object_query::rs_conditional_chart_builder_checkpoint)},{0,5,__UINT64_MAX__,0},{0,15,__UINT64_MAX__,0}},
{{0,0,__UINT64_MAX__,stats_kind},{0,object_query_word,__UINT64_MAX__,uint64_t(object_query::rs_conditional_chart_builder_restore)},{0,5,__UINT64_MAX__,2},{0,15,__UINT64_MAX__,0}},
{{0,0,__UINT64_MAX__,stats_kind},{0,object_query_word,__UINT64_MAX__,uint64_t(object_query::rs_conditional_chart_checkpoint)},{0,5,__UINT64_MAX__,0},{0,15,__UINT64_MAX__,0}},
{{0,0,__UINT64_MAX__,stats_kind},{0,object_query_word,__UINT64_MAX__,uint64_t(object_query::rs_conditional_chart_restore)},{0,5,__UINT64_MAX__,2},{0,15,__UINT64_MAX__,0}},
{{0,0,__UINT64_MAX__,stats_kind},{0,object_query_word,__UINT64_MAX__,uint64_t(object_query::rs_conditional_chart_accumulation_begin)},{0,5,__UINT64_MAX__,5},{0,15,__UINT64_MAX__,0}},
{{0,0,__UINT64_MAX__,stats_kind},{0,object_query_word,__UINT64_MAX__,uint64_t(object_query::rs_conditional_chart_accumulation_next)},{0,5,__UINT64_MAX__,1},{0,15,__UINT64_MAX__,0}},
{{0,0,__UINT64_MAX__,stats_kind},{0,object_query_word,__UINT64_MAX__,uint64_t(object_query::rs_conditional_chart_accumulation_status)},{0,5,__UINT64_MAX__,0},{0,15,__UINT64_MAX__,0}},
{{0,0,__UINT64_MAX__,stats_kind},{0,object_query_word,__UINT64_MAX__,uint64_t(object_query::rs_conditional_chart_accumulation_checkpoint)},{0,5,__UINT64_MAX__,0},{0,15,__UINT64_MAX__,0}},
{{0,0,__UINT64_MAX__,stats_kind},{0,object_query_word,__UINT64_MAX__,uint64_t(object_query::rs_conditional_chart_accumulation_restore)},{0,5,__UINT64_MAX__,2},{0,15,__UINT64_MAX__,0}},
};
constexpr clause conditional_clauses[]{
{conditional_matches[0],4,0,0,{},false,true,0},
{conditional_matches[1],4,1,0,{},false,true,0},
{conditional_matches[2],4,2,0,{},false,true,0},
{conditional_matches[3],4,3,0,{},false,true,0},
{conditional_matches[4],4,4,0,{},false,true,0},
{conditional_matches[5],4,5,0,{},false,true,0},
{conditional_matches[6],4,6,0,{},false,true,0},
{conditional_matches[7],4,7,0,{},false,true,0},
{conditional_matches[8],4,8,0,{},false,true,0},
{conditional_matches[9],4,9,0,{},false,true,0},
{conditional_matches[10],4,10,0,{},false,true,0},
{conditional_matches[11],4,11,0,{},false,true,0},
{conditional_matches[12],4,12,0,{},false,true,0},
{conditional_matches[13],4,13,0,{},false,true,0},
{conditional_matches[14],4,14,0,{},false,true,0},
{conditional_matches[15],4,15,0,{},false,true,0},
{conditional_matches[16],4,16,0,{},false,true,0},
{conditional_matches[17],4,17,0,{},false,true,0},
{conditional_matches[18],4,18,0,{},false,true,0},
};
constexpr semantic_description conditional_meaning{inputs,2,conditional_clauses,14,command_key,ckit::fact_domain::semantic};
constexpr semantic_description conditional_accumulation_meaning{inputs,2,conditional_clauses+14,5,command_key,ckit::fact_domain::semantic};
static_assert(14<=max_alternatives&&5<=max_alternatives);
constexpr conditional_chart_policy conditional_policies[]{{2,2,1,true},{2,0,0,false},{1,0,0,false},{1,0,0,false},{2,2,0,false},{1,1,0,false},{1,2,0,false},{1,0,0,false},{2,0,0,false},{1,0,0,false},{1,0,1,false},{2,2,2,true},{1,0,1,false},{2,2,2,true},{1,5,0,false},{1,1,0,false},{1,0,0,false},{1,0,1,false},{2,2,2,true}};

constexpr predicate builder_matches[][4]{
  {{0,0,__UINT64_MAX__,stats_kind},{0,object_query_word,__UINT64_MAX__,uint64_t(object_query::rs_chart_builder_begin)},
   {0,5,__UINT64_MAX__,2},{0,15,__UINT64_MAX__,0}},
  {{0,0,__UINT64_MAX__,stats_kind},{0,object_query_word,__UINT64_MAX__,uint64_t(object_query::rs_chart_builder_add)},
   {0,5,__UINT64_MAX__,0},{0,15,__UINT64_MAX__,0}},
  {{0,0,__UINT64_MAX__,stats_kind},{0,object_query_word,__UINT64_MAX__,uint64_t(object_query::rs_chart_builder_status)},
   {0,5,__UINT64_MAX__,0},{0,15,__UINT64_MAX__,0}},
  {{0,0,__UINT64_MAX__,stats_kind},{0,object_query_word,__UINT64_MAX__,uint64_t(object_query::rs_chart_builder_drop)},
   {0,5,__UINT64_MAX__,0},{0,15,__UINT64_MAX__,0}},
  {{0,0,__UINT64_MAX__,stats_kind},{0,object_query_word,__UINT64_MAX__,uint64_t(object_query::rs_chart_builder_search)},
   {0,5,__UINT64_MAX__,2},{0,15,__UINT64_MAX__,0}},
};
constexpr clause chart_builder_clauses[]{
  {builder_matches[0],4,uint16_t(expression_action::plain_names),0,{},false,true,0},
  {builder_matches[1],4,uint16_t(expression_action::bank_two_names),0,{},false,true,0},
  {builder_matches[2],4,uint16_t(expression_action::bank_one_name),0,{},false,true,0},
  {builder_matches[3],4,uint16_t(expression_action::bank_one_name),0,{},false,true,0},
  {builder_matches[4],4,uint16_t(expression_action::plain_names),0,{},false,true,0},
};
constexpr semantic_description builder_meaning{inputs,2,chart_builder_clauses,5,command_key,ckit::fact_domain::semantic};
constexpr predicate rs_chart_parallel_matches[][4]{
  {{0,0,__UINT64_MAX__,stats_kind},{0,object_query_word,__UINT64_MAX__,uint64_t(object_query::rs_chart_begin_parallel)},
   {0,5,__UINT64_MAX__,5},{0,15,__UINT64_MAX__,0}},
  {{0,0,__UINT64_MAX__,stats_kind},{0,object_query_word,__UINT64_MAX__,uint64_t(object_query::rs_chart_advance_parallel)},
   {0,5,__UINT64_MAX__,2},{0,15,__UINT64_MAX__,0}},
  {{0,0,__UINT64_MAX__,stats_kind},{0,object_query_word,__UINT64_MAX__,uint64_t(object_query::rs_spr_advance_parallel)},
   {0,5,__UINT64_MAX__,2},{0,15,__UINT64_MAX__,0}},
  {{0,0,__UINT64_MAX__,stats_kind},{0,object_query_word,__UINT64_MAX__,uint64_t(object_query::rs_descent_advance_parallel)},
   {0,5,__UINT64_MAX__,2},{0,15,__UINT64_MAX__,0}}
};
constexpr clause rs_chart_parallel_clauses[]{
  {rs_chart_parallel_matches[0],4,uint16_t(expression_action::plain_names),0,{},false,true,0},
  {rs_chart_parallel_matches[1],4,uint16_t(expression_action::one_name),0,{},false,true,0},
  {rs_chart_parallel_matches[2],4,uint16_t(expression_action::one_name),0,{},false,true,0},
  {rs_chart_parallel_matches[3],4,uint16_t(expression_action::one_name),0,{},false,true,0}
};
constexpr semantic_description rs_chart_parallel_meaning{inputs,2,rs_chart_parallel_clauses,4,command_key,ckit::fact_domain::semantic};
constexpr semantic_description rs_context_meaning{inputs,2,rs_context_clauses,14,command_key,ckit::fact_domain::semantic};
constexpr predicate rs_part_bank_matches[][4]{
  {{0,0,__UINT64_MAX__,stats_kind},{0,object_query_word,__UINT64_MAX__,uint64_t(object_query::rs_part_bank_begin)},
   {0,5,__UINT64_MAX__,1},{0,15,__UINT64_MAX__,0}},
  {{0,0,__UINT64_MAX__,stats_kind},{0,object_query_word,__UINT64_MAX__,uint64_t(object_query::rs_part_bank_add)},
   {0,5,__UINT64_MAX__,0},{0,15,__UINT64_MAX__,0}},
  {{0,0,__UINT64_MAX__,stats_kind},{0,object_query_word,__UINT64_MAX__,uint64_t(object_query::rs_part_bank_joint)},
   {0,5,__UINT64_MAX__,0},{0,15,__UINT64_MAX__,0}},
  {{0,0,__UINT64_MAX__,stats_kind},{0,object_query_word,__UINT64_MAX__,uint64_t(object_query::rs_part_bank_bnb)},
   {0,5,__UINT64_MAX__,0},{0,15,__UINT64_MAX__,0}},
  {{0,0,__UINT64_MAX__,stats_kind},{0,object_query_word,__UINT64_MAX__,uint64_t(object_query::rs_part_bank_bnb_cached)},
   {0,5,__UINT64_MAX__,0},{0,15,__UINT64_MAX__,0}},
  {{0,0,__UINT64_MAX__,stats_kind},{0,object_query_word,__UINT64_MAX__,uint64_t(object_query::rs_part_bank_bnb_cached_early)},
   {0,5,__UINT64_MAX__,0},{0,15,__UINT64_MAX__,0}},
  {{0,0,__UINT64_MAX__,stats_kind},{0,object_query_word,__UINT64_MAX__,uint64_t(object_query::rs_part_bank_stats)},
   {0,5,__UINT64_MAX__,0},{0,15,__UINT64_MAX__,0}},
  {{0,0,__UINT64_MAX__,stats_kind},{0,object_query_word,__UINT64_MAX__,uint64_t(object_query::rs_part_bank_retire)},
   {0,5,__UINT64_MAX__,0},{0,15,__UINT64_MAX__,0}},
  {{0,0,__UINT64_MAX__,stats_kind},{0,object_query_word,__UINT64_MAX__,uint64_t(object_query::rs_part_bank_begin_partitioned)},
   {0,5,__UINT64_MAX__,1},{0,15,__UINT64_MAX__,0}},
  {{0,0,__UINT64_MAX__,stats_kind},{0,object_query_word,__UINT64_MAX__,uint64_t(object_query::rs_part_bank_pair)},
   {0,5,__UINT64_MAX__,1},{0,15,__UINT64_MAX__,0}},
  {{0,0,__UINT64_MAX__,stats_kind},{0,object_query_word,__UINT64_MAX__,uint64_t(object_query::rs_part_bank_pair_bnb)},
   {0,5,__UINT64_MAX__,1},{0,15,__UINT64_MAX__,0}},
  {{0,0,__UINT64_MAX__,stats_kind},{0,object_query_word,__UINT64_MAX__,uint64_t(object_query::rs_part_bank_pair_bnb_cached)},
   {0,5,__UINT64_MAX__,1},{0,15,__UINT64_MAX__,0}},
  {{0,0,__UINT64_MAX__,stats_kind},{0,object_query_word,__UINT64_MAX__,uint64_t(object_query::rs_part_bank_add_pair)},
   {0,5,__UINT64_MAX__,2},{0,15,__UINT64_MAX__,0}},
  {{0,0,__UINT64_MAX__,stats_kind},{0,object_query_word,__UINT64_MAX__,uint64_t(object_query::rs_part_bank_pair_bnb_cached_early)},
   {0,5,__UINT64_MAX__,1},{0,15,__UINT64_MAX__,0}},
  {{0,0,__UINT64_MAX__,stats_kind},{0,object_query_word,__UINT64_MAX__,uint64_t(object_query::rs_part_bank_triple)},
   {0,5,__UINT64_MAX__,2},{0,15,__UINT64_MAX__,0}},
  {{0,0,__UINT64_MAX__,stats_kind},{0,object_query_word,__UINT64_MAX__,uint64_t(object_query::rs_part_bank_triple_bnb)},
   {0,5,__UINT64_MAX__,2},{0,15,__UINT64_MAX__,0}},
  {{0,0,__UINT64_MAX__,stats_kind},{0,object_query_word,__UINT64_MAX__,uint64_t(object_query::rs_part_bank_round)},
   {0,5,__UINT64_MAX__,2},{0,15,__UINT64_MAX__,0}},
  {{0,0,__UINT64_MAX__,stats_kind},{0,object_query_word,__UINT64_MAX__,uint64_t(object_query::rs_part_bank_round_continue)},
   {0,5,__UINT64_MAX__,1},{0,15,__UINT64_MAX__,0}}
};
constexpr clause rs_part_bank_clauses[]{
  {rs_part_bank_matches[0],4,uint16_t(expression_action::plain_names),0,{},false,true,0},
  {rs_part_bank_matches[1],4,uint16_t(expression_action::bank_two_names),0,{},false,true,0},
  {rs_part_bank_matches[2],4,uint16_t(expression_action::bank_two_names),0,{},false,true,0},
  {rs_part_bank_matches[3],4,uint16_t(expression_action::bank_two_names),0,{},false,true,0},
  {rs_part_bank_matches[4],4,uint16_t(expression_action::bank_two_names),0,{},false,true,0},
  {rs_part_bank_matches[5],4,uint16_t(expression_action::bank_two_names),0,{},false,true,0},
  {rs_part_bank_matches[6],4,uint16_t(expression_action::bank_one_name),0,{},false,true,0},
  {rs_part_bank_matches[7],4,uint16_t(expression_action::bank_one_name),0,{},false,true,0},
  {rs_part_bank_matches[8],4,uint16_t(expression_action::plain_names),0,{},false,true,0},
  {rs_part_bank_matches[9],4,uint16_t(expression_action::plain_names),0,{},false,true,0},
  {rs_part_bank_matches[10],4,uint16_t(expression_action::plain_names),0,{},false,true,0},
  {rs_part_bank_matches[11],4,uint16_t(expression_action::plain_names),0,{},false,true,0},
  {rs_part_bank_matches[12],4,uint16_t(expression_action::plain_names),0,{},false,true,0},
  {rs_part_bank_matches[13],4,uint16_t(expression_action::plain_names),0,{},false,true,0},
  {rs_part_bank_matches[16],4,uint16_t(expression_action::plain_names),0,{},false,true,0},
  {rs_part_bank_matches[17],4,uint16_t(expression_action::plain_names),0,{},false,true,0}
};
static_assert(sizeof rs_part_bank_clauses/sizeof *rs_part_bank_clauses+2==sizeof rs_part_bank_matches/sizeof *rs_part_bank_matches&&
  sizeof rs_part_bank_clauses/sizeof *rs_part_bank_clauses<=max_alternatives&&4<=max_predicates);
constexpr semantic_description rs_part_bank_meaning{inputs,2,rs_part_bank_clauses,16,command_key,ckit::fact_domain::semantic};
constexpr predicate rs_part_bank_global_matches[]{
  {0,0,__UINT64_MAX__,stats_kind},{0,object_query_word,__UINT64_MAX__,uint64_t(object_query::rs_part_bank_triple_global_bnb)},
  {0,5,__UINT64_MAX__,2},{0,15,__UINT64_MAX__,0}
};
constexpr clause rs_part_bank_triple_clauses[]{
  {rs_part_bank_matches[14],4,uint16_t(expression_action::plain_names),0,{},false,true,0},
  {rs_part_bank_matches[15],4,uint16_t(expression_action::plain_names),0,{},false,true,0},
  {rs_part_bank_global_matches,4,uint16_t(expression_action::plain_names),0,{},false,true,0}
};
constexpr semantic_description rs_part_bank_triple_meaning{inputs,2,rs_part_bank_triple_clauses,3,command_key,ckit::fact_domain::semantic};
constexpr predicate rs_sampled_round_matches[]{
  {0,0,__UINT64_MAX__,stats_kind},{0,object_query_word,__UINT64_MAX__,uint64_t(object_query::rs_sampled_round)},
  {0,sampled_round_count_word,__UINT64_MAX__,4},{0,12,__UINT64_MAX__,0},{0,15,__UINT64_MAX__,0}
};
constexpr clause rs_sampled_round_clauses[]{
  {rs_sampled_round_matches,5,uint16_t(expression_action::sampled_round_names),0,{},false,true,0}
};
constexpr semantic_description rs_sampled_round_meaning{inputs,2,rs_sampled_round_clauses,1,command_key,ckit::fact_domain::semantic};
constexpr predicate rs_sampled_search_matches[]{
  {0,0,__UINT64_MAX__,stats_kind},{0,object_query_word,__UINT64_MAX__,uint64_t(object_query::rs_sampled_search)},
  {0,sampled_search_count_word,__UINT64_MAX__,5},{0,11,__UINT64_MAX__,0},{0,12,__UINT64_MAX__,0},{0,15,__UINT64_MAX__,0}
};
constexpr clause rs_sampled_search_clauses[]{
  {rs_sampled_search_matches,6,uint16_t(expression_action::plain_names),0,{},false,true,0}
};
constexpr semantic_description rs_sampled_search_meaning{inputs,2,rs_sampled_search_clauses,1,command_key,ckit::fact_domain::semantic};
constexpr predicate rs_sampled_search_continue_matches[]{
  {0,0,__UINT64_MAX__,stats_kind},{0,object_query_word,__UINT64_MAX__,uint64_t(object_query::rs_sampled_search_continue)},
  {0,sampled_search_count_word,__UINT64_MAX__,1},{0,11,__UINT64_MAX__,0},{0,12,__UINT64_MAX__,0},{0,15,__UINT64_MAX__,0}
};
constexpr clause rs_sampled_search_continue_clauses[]{
  {rs_sampled_search_continue_matches,6,uint16_t(expression_action::plain_names),0,{},false,true,0}
};
constexpr semantic_description rs_sampled_search_continue_meaning{inputs,2,rs_sampled_search_continue_clauses,1,command_key,ckit::fact_domain::semantic};
// The old two-name/four-expression form owns a quoted anchor first,
// followed by three numeric leaves. Its local fifth capture appends WORKERS.
// The compiled literal leaf retains the exact source owner before compaction.
constexpr predicate rs_locus_spr_matches[][4]{
  {{0,0,__UINT64_MAX__,stats_kind},{0,object_query_word,__UINT64_MAX__,uint64_t(object_query::rs_locus_spr)},
   {0,5,__UINT64_MAX__,4},{0,15,__UINT64_MAX__,0}},
  {{0,0,__UINT64_MAX__,stats_kind},{0,object_query_word,__UINT64_MAX__,uint64_t(object_query::rs_locus_spr)},
   {0,5,__UINT64_MAX__,5},{0,15,__UINT64_MAX__,0}}
};
constexpr clause rs_locus_spr_clauses[]{
  {rs_locus_spr_matches[0],4,uint16_t(expression_action::plain_names),0,{},false,true,0},
  {rs_locus_spr_matches[1],4,uint16_t(expression_action::plain_names),0,{},false,true,0}
};
constexpr semantic_description rs_locus_spr_meaning{inputs,2,rs_locus_spr_clauses,2,command_key,ckit::fact_domain::semantic};
constexpr predicate rs_locus_search_matches[]{
  {0,0,__UINT64_MAX__,stats_kind},{0,object_query_word,__UINT64_MAX__,uint64_t(object_query::rs_locus_search)},
  {0,sampled_round_count_word,__UINT64_MAX__,4},{0,12,__UINT64_MAX__,0},{0,15,__UINT64_MAX__,0}
};
constexpr predicate local_search_begin_matches[]{
  {0,0,__UINT64_MAX__,stats_kind},{0,object_query_word,__UINT64_MAX__,uint64_t(object_query::rs_locus_search_begin)},
  {0,sampled_round_count_word,__UINT64_MAX__,4},{0,12,__UINT64_MAX__,0},{0,15,__UINT64_MAX__,0}
};
constexpr predicate local_search_begin_parallel_matches[]{
  {0,0,__UINT64_MAX__,stats_kind},{0,object_query_word,__UINT64_MAX__,uint64_t(object_query::rs_locus_search_begin)},
  {0,locus_parallel_count_word,__UINT64_MAX__,5},{0,15,__UINT64_MAX__,0}
};
constexpr predicate rs_locus_round_matches[]{
  {0,0,__UINT64_MAX__,stats_kind},{0,object_query_word,__UINT64_MAX__,uint64_t(object_query::rs_locus_round)},
  {0,sampled_round_count_word,__UINT64_MAX__,4},{0,12,__UINT64_MAX__,0},{0,15,__UINT64_MAX__,0}
};
constexpr predicate rs_locus_round_protected_matches[]{
  {0,0,__UINT64_MAX__,stats_kind},{0,object_query_word,__UINT64_MAX__,uint64_t(object_query::rs_locus_round_protected)},
  {0,sampled_round_count_word,__UINT64_MAX__,4},{0,12,__UINT64_MAX__,0},{0,15,__UINT64_MAX__,0}
};
constexpr predicate rs_locus_parallel_matches[][4]{
  {{0,0,__UINT64_MAX__,stats_kind},{0,object_query_word,__UINT64_MAX__,uint64_t(object_query::rs_locus_search)},
   {0,locus_parallel_count_word,__UINT64_MAX__,5},{0,15,__UINT64_MAX__,0}},
  {{0,0,__UINT64_MAX__,stats_kind},{0,object_query_word,__UINT64_MAX__,uint64_t(object_query::rs_locus_round)},
   {0,locus_parallel_count_word,__UINT64_MAX__,5},{0,15,__UINT64_MAX__,0}},
  {{0,0,__UINT64_MAX__,stats_kind},{0,object_query_word,__UINT64_MAX__,uint64_t(object_query::rs_locus_round_protected)},
   {0,locus_parallel_count_word,__UINT64_MAX__,5},{0,15,__UINT64_MAX__,0}}
};
constexpr clause rs_locus_search_clauses[]{
  {rs_locus_search_matches,5,uint16_t(expression_action::sampled_round_names),0,{},false,true,0},
  {rs_locus_round_matches,5,uint16_t(expression_action::sampled_round_names),0,{},false,true,0},
  {rs_locus_round_protected_matches,5,uint16_t(expression_action::sampled_round_names),0,{},false,true,0},
  {rs_locus_parallel_matches[0],4,uint16_t(expression_action::locus_parallel_names),0,{},false,true,0},
  {rs_locus_parallel_matches[1],4,uint16_t(expression_action::locus_parallel_names),0,{},false,true,0},
  {rs_locus_parallel_matches[2],4,uint16_t(expression_action::locus_parallel_names),0,{},false,true,0},
  {local_search_begin_matches,5,uint16_t(expression_action::sampled_round_names),0,{},false,true,0},
  {local_search_begin_parallel_matches,4,uint16_t(expression_action::locus_parallel_names),0,{},false,true,0}
};
constexpr semantic_description rs_locus_search_meaning{inputs,2,rs_locus_search_clauses,8,command_key,ckit::fact_domain::semantic};
constexpr predicate rs_locus_trajectory_matches[][4]{
  {{0,0,__UINT64_MAX__,stats_kind},{0,object_query_word,__UINT64_MAX__,uint64_t(object_query::rs_locus_trajectory)},
   {0,5,__UINT64_MAX__,3},{0,15,__UINT64_MAX__,0}},
  {{0,0,__UINT64_MAX__,stats_kind},{0,object_query_word,__UINT64_MAX__,uint64_t(object_query::rs_locus_trajectory)},
   {0,5,__UINT64_MAX__,4},{0,15,__UINT64_MAX__,0}}
};
constexpr predicate rs_part_bank_carrier_matches[]{
  {0,0,__UINT64_MAX__,stats_kind},{0,object_query_word,__UINT64_MAX__,uint64_t(object_query::rs_part_bank_carrier)},
  {0,5,__UINT64_MAX__,0},{0,15,__UINT64_MAX__,0}
};
constexpr clause rs_locus_trajectory_clauses[]{
  {rs_locus_trajectory_matches[0],4,uint16_t(expression_action::plain_names),0,{},false,true,0},
  {rs_locus_trajectory_matches[1],4,uint16_t(expression_action::plain_names),0,{},false,true,0},
  {rs_part_bank_carrier_matches,4,uint16_t(expression_action::bank_two_names),0,{},false,true,0}
};
constexpr semantic_description rs_locus_trajectory_meaning{inputs,2,rs_locus_trajectory_clauses,3,command_key,ckit::fact_domain::semantic};
constexpr predicate rs_locus_trajectory_whole_matches[]{
  {0,0,__UINT64_MAX__,stats_kind},{0,object_query_word,__UINT64_MAX__,uint64_t(object_query::rs_locus_trajectory_whole)},
  {0,5,__UINT64_MAX__,6},{0,12,__UINT64_MAX__,0},{0,15,__UINT64_MAX__,0}
};
constexpr clause rs_locus_trajectory_whole_clauses[]{
  {rs_locus_trajectory_whole_matches,5,uint16_t(expression_action::plain_names),0,{},false,true,0}
};
constexpr semantic_description rs_locus_trajectory_whole_meaning{inputs,2,
  rs_locus_trajectory_whole_clauses,1,command_key,ckit::fact_domain::semantic};
constexpr predicate local_domain_matches[][4]{
  {{0,0,__UINT64_MAX__,stats_kind},{0,object_query_word,__UINT64_MAX__,uint64_t(object_query::rs_local_domain_begin)},
   {0,local_domain_count_word,__UINT64_MAX__,7},{0,15,__UINT64_MAX__,0}},
  {{0,0,__UINT64_MAX__,stats_kind},{0,object_query_word,__UINT64_MAX__,uint64_t(object_query::rs_local_domain_advance)},
   {0,local_domain_count_word,__UINT64_MAX__,1},{0,15,__UINT64_MAX__,0}},
  {{0,0,__UINT64_MAX__,stats_kind},{0,object_query_word,__UINT64_MAX__,uint64_t(object_query::rs_local_domain_status)},
   {0,local_domain_count_word,__UINT64_MAX__,0},{0,15,__UINT64_MAX__,0}},
  {{0,0,__UINT64_MAX__,stats_kind},{0,object_query_word,__UINT64_MAX__,uint64_t(object_query::rs_local_domain_finish)},
   {0,local_domain_count_word,__UINT64_MAX__,0},{0,15,__UINT64_MAX__,0}},
  {{0,0,__UINT64_MAX__,stats_kind},{0,object_query_word,__UINT64_MAX__,uint64_t(object_query::rs_local_domain_drop)},
   {0,local_domain_count_word,__UINT64_MAX__,0},{0,15,__UINT64_MAX__,0}},
  {{0,0,__UINT64_MAX__,stats_kind},{0,object_query_word,__UINT64_MAX__,uint64_t(object_query::rs_local_domain_checkpoint)},
   {0,local_domain_count_word,__UINT64_MAX__,0},{0,15,__UINT64_MAX__,0}},
  {{0,0,__UINT64_MAX__,stats_kind},{0,object_query_word,__UINT64_MAX__,uint64_t(object_query::rs_local_domain_restore)},
   {0,local_domain_count_word,__UINT64_MAX__,1},{0,15,__UINT64_MAX__,0}},
  {{0,0,__UINT64_MAX__,stats_kind},{0,object_query_word,__UINT64_MAX__,uint64_t(object_query::rs_local_domain_query)},
   {0,local_domain_count_word,__UINT64_MAX__,4},{0,15,__UINT64_MAX__,0}}
};
constexpr clause local_domain_clauses[]{
  {local_domain_matches[0],4,0,0,{},false,true,0},
  {local_domain_matches[1],4,1,0,{},false,true,0},
  {local_domain_matches[2],4,2,0,{},false,true,0},
  {local_domain_matches[3],4,3,0,{},false,true,0},
  {local_domain_matches[4],4,4,0,{},false,true,0},
  {local_domain_matches[5],4,5,0,{},false,true,0},
  {local_domain_matches[6],4,6,0,{},false,true,0},
  {local_domain_matches[7],4,7,0,{},false,true,0}
};
constexpr semantic_description local_domain_meaning{inputs,2,local_domain_clauses,8,command_key,ckit::fact_domain::semantic};
constexpr predicate local_refinement_matches[][4]{
  {{0,0,__UINT64_MAX__,stats_kind},{0,object_query_word,__UINT64_MAX__,uint64_t(object_query::rs_local_domain_fork)},
    {0,local_domain_count_word,__UINT64_MAX__,4},{0,15,__UINT64_MAX__,0}},
  {{0,0,__UINT64_MAX__,stats_kind},{0,object_query_word,__UINT64_MAX__,uint64_t(object_query::rs_local_domain_refine)},
    {0,local_domain_count_word,__UINT64_MAX__,5},{0,15,__UINT64_MAX__,0}},
  {{0,0,__UINT64_MAX__,stats_kind},{0,object_query_word,__UINT64_MAX__,uint64_t(object_query::rs_local_domain_refine_status)},
    {0,local_domain_count_word,__UINT64_MAX__,0},{0,15,__UINT64_MAX__,0}},
  {{0,0,__UINT64_MAX__,stats_kind},{0,object_query_word,__UINT64_MAX__,uint64_t(object_query::rs_local_prepare)},
    {0,local_domain_count_word,__UINT64_MAX__,6},{0,15,__UINT64_MAX__,0}},
  {{0,0,__UINT64_MAX__,stats_kind},{0,object_query_word,__UINT64_MAX__,uint64_t(object_query::rs_local_refine_next)},
    {0,local_domain_count_word,__UINT64_MAX__,3},{0,15,__UINT64_MAX__,0}},
  {{0,0,__UINT64_MAX__,stats_kind},{0,object_query_word,__UINT64_MAX__,uint64_t(object_query::rs_local_refine_publish)},
    {0,local_domain_count_word,__UINT64_MAX__,2},{0,15,__UINT64_MAX__,0}},
  {{0,0,__UINT64_MAX__,stats_kind},{0,object_query_word,__UINT64_MAX__,uint64_t(object_query::rs_local_refine_discard)},
    {0,local_domain_count_word,__UINT64_MAX__,0},{0,15,__UINT64_MAX__,0}},
  {{0,0,__UINT64_MAX__,stats_kind},{0,object_query_word,__UINT64_MAX__,uint64_t(object_query::rs_local_refine_prepared_status)},
    {0,local_domain_count_word,__UINT64_MAX__,0},{0,15,__UINT64_MAX__,0}}};
constexpr clause local_refinement_clauses[]{
  {local_refinement_matches[0],4,0,0,{},false,true,0},
  {local_refinement_matches[1],4,1,0,{},false,true,0},
  {local_refinement_matches[2],4,2,0,{},false,true,0},
  {local_refinement_matches[3],4,3,0,{},false,true,0},
  {local_refinement_matches[4],4,4,0,{},false,true,0},
  {local_refinement_matches[5],4,5,0,{},false,true,0},
  {local_refinement_matches[6],4,6,0,{},false,true,0},
  {local_refinement_matches[7],4,7,0,{},false,true,0}};
constexpr semantic_description local_refinement_meaning{inputs,2,local_refinement_clauses,8,command_key,ckit::fact_domain::semantic};
constexpr predicate local_continued_matches[][4]{
  {{0,0,__UINT64_MAX__,stats_kind},{0,object_query_word,__UINT64_MAX__,uint64_t(object_query::rs_local_domain_continue)},
    {0,local_domain_count_word,__UINT64_MAX__,6},{0,15,__UINT64_MAX__,0}},
  {{0,0,__UINT64_MAX__,stats_kind},{0,object_query_word,__UINT64_MAX__,uint64_t(object_query::rs_local_prepare_first)},
    {0,local_domain_count_word,__UINT64_MAX__,6},{0,15,__UINT64_MAX__,0}},
  {{0,0,__UINT64_MAX__,stats_kind},{0,object_query_word,__UINT64_MAX__,uint64_t(object_query::rs_local_refine_next_cuts)},
    {0,local_domain_count_word,__UINT64_MAX__,4},{0,15,__UINT64_MAX__,0}},
  {{0,0,__UINT64_MAX__,stats_kind},{0,object_query_word,__UINT64_MAX__,uint64_t(object_query::rs_local_domain_enrich)},
    {0,local_domain_count_word,__UINT64_MAX__,7},{0,15,__UINT64_MAX__,0}},
  {{0,0,__UINT64_MAX__,stats_kind},{0,object_query_word,__UINT64_MAX__,uint64_t(object_query::rs_local_domain_enrich_status)},
    {0,local_domain_count_word,__UINT64_MAX__,0},{0,15,__UINT64_MAX__,0}}};
constexpr clause local_continued_clauses[]{
  {local_continued_matches[0],4,0,0,{},false,true,0},
  {local_continued_matches[1],4,1,0,{},false,true,0},
  {local_continued_matches[2],4,2,0,{},false,true,0},
  {local_continued_matches[3],4,3,0,{},false,true,0},
  {local_continued_matches[4],4,4,0,{},false,true,0}};
constexpr semantic_description local_continued_meaning{inputs,2,local_continued_clauses,5,command_key,ckit::fact_domain::semantic};
constexpr predicate local_enrichment_matches[][4]{
  {{0,0,__UINT64_MAX__,stats_kind},{0,object_query_word,__UINT64_MAX__,uint64_t(object_query::rs_local_domain_enrich_begin)},
    {0,local_domain_count_word,__UINT64_MAX__,2},{0,15,__UINT64_MAX__,0}},
  {{0,0,__UINT64_MAX__,stats_kind},{0,object_query_word,__UINT64_MAX__,uint64_t(object_query::rs_local_domain_enrich_part)},
    {0,local_domain_count_word,__UINT64_MAX__,7},{0,15,__UINT64_MAX__,0}},
  {{0,0,__UINT64_MAX__,stats_kind},{0,object_query_word,__UINT64_MAX__,uint64_t(object_query::rs_local_domain_enrich_end)},
    {0,local_domain_count_word,__UINT64_MAX__,1},{0,15,__UINT64_MAX__,0}},
  {{0,0,__UINT64_MAX__,stats_kind},{0,object_query_word,__UINT64_MAX__,uint64_t(object_query::rs_local_domain_sweep)},
    {0,local_domain_count_word,__UINT64_MAX__,4},{0,15,__UINT64_MAX__,0}},
  {{0,0,__UINT64_MAX__,stats_kind},{0,object_query_word,__UINT64_MAX__,uint64_t(object_query::rs_local_domain_optimize)},
    {0,local_domain_count_word,__UINT64_MAX__,7},{0,15,__UINT64_MAX__,0}},
  {{0,0,__UINT64_MAX__,stats_kind},{0,object_query_word,__UINT64_MAX__,uint64_t(object_query::rs_local_domain_split)},
    {0,local_domain_count_word,__UINT64_MAX__,2},{0,15,__UINT64_MAX__,0}}};
constexpr clause local_enrichment_clauses[]{
  {local_enrichment_matches[0],4,0,0,{},false,true,0},{local_enrichment_matches[1],4,1,0,{},false,true,0},
  {local_enrichment_matches[2],4,2,0,{},false,true,0},{local_enrichment_matches[3],4,3,0,{},false,true,0},
  {local_enrichment_matches[4],4,4,0,{},false,true,0},{local_enrichment_matches[5],4,5,0,{},false,true,0}};
constexpr semantic_description local_enrichment_meaning{inputs,2,local_enrichment_clauses,6,command_key,ckit::fact_domain::semantic};
constexpr predicate local_session_matches[][4]{
  {{0,0,__UINT64_MAX__,stats_kind},{0,object_query_word,__UINT64_MAX__,uint64_t(object_query::rs_local_domain_session_begin)},
    {0,local_domain_count_word,__UINT64_MAX__,7},{0,15,__UINT64_MAX__,0}},
  {{0,0,__UINT64_MAX__,stats_kind},{0,object_query_word,__UINT64_MAX__,uint64_t(object_query::rs_local_domain_session_advance)},
    {0,local_domain_count_word,__UINT64_MAX__,1},{0,15,__UINT64_MAX__,0}},
  {{0,0,__UINT64_MAX__,stats_kind},{0,object_query_word,__UINT64_MAX__,uint64_t(object_query::rs_local_domain_session_status)},
    {0,local_domain_count_word,__UINT64_MAX__,0},{0,15,__UINT64_MAX__,0}},
  {{0,0,__UINT64_MAX__,stats_kind},{0,object_query_word,__UINT64_MAX__,uint64_t(object_query::rs_local_domain_session_discard)},
    {0,local_domain_count_word,__UINT64_MAX__,0},{0,15,__UINT64_MAX__,0}},
  {{0,0,__UINT64_MAX__,stats_kind},{0,object_query_word,__UINT64_MAX__,uint64_t(object_query::rs_local_domain_line_begin)},
    {0,local_domain_count_word,__UINT64_MAX__,7},{0,15,__UINT64_MAX__,0}}};
constexpr clause local_session_clauses[]{
  {local_session_matches[0],4,0,0,{},false,true,0},{local_session_matches[1],4,1,0,{},false,true,0},
  {local_session_matches[2],4,2,0,{},false,true,0},{local_session_matches[3],4,3,0,{},false,true,0},
  {local_session_matches[4],4,4,0,{},false,true,0}};
constexpr semantic_description local_session_meaning{inputs,2,local_session_clauses,5,command_key,ckit::fact_domain::semantic};
constexpr predicate local_carve_matches[]{
  {0,0,__UINT64_MAX__,stats_kind},
  {0,object_query_word,__UINT64_MAX__,uint64_t(object_query::rs_local_domain_carve)},
  {0,local_domain_count_word,__UINT64_MAX__,7},{0,15,__UINT64_MAX__,0}};
constexpr clause local_carve_clauses[]{{local_carve_matches,4,0,0,{},false,true,0}};
constexpr semantic_description local_carve_meaning{inputs,2,local_carve_clauses,1,command_key,ckit::fact_domain::semantic};
constexpr predicate local_induced_matches[]{
  {0,0,__UINT64_MAX__,stats_kind},
  {0,object_query_word,__UINT64_MAX__,uint64_t(object_query::rs_local_domain_induced)},
  {0,local_domain_count_word,__UINT64_MAX__,2},{0,15,__UINT64_MAX__,0}};
constexpr clause local_induced_clauses[]{{local_induced_matches,4,0,0,{},false,true,0}};
constexpr semantic_description local_induced_meaning{inputs,2,local_induced_clauses,1,command_key,ckit::fact_domain::semantic};
constexpr predicate local_induced_optimize_matches[]{
  {0,0,__UINT64_MAX__,stats_kind},
  {0,object_query_word,__UINT64_MAX__,uint64_t(object_query::rs_local_domain_induced_optimize)},
  {0,local_domain_count_word,__UINT64_MAX__,4},{0,15,__UINT64_MAX__,0}};
constexpr clause local_induced_optimize_clauses[]{{local_induced_optimize_matches,4,0,0,{},false,true,0}};
constexpr semantic_description local_induced_optimize_meaning{inputs,2,local_induced_optimize_clauses,1,command_key,ckit::fact_domain::semantic};
constexpr predicate local_experiment_matches[]{
  {0,0,__UINT64_MAX__,stats_kind},
  {0,object_query_word,__UINT64_MAX__,uint64_t(object_query::rs_local_domain_experiment)},
  {0,local_domain_count_word,__UINT64_MAX__,7},{0,15,__UINT64_MAX__,0}
};
constexpr predicate local_large_experiment_matches[]{
  {0,0,__UINT64_MAX__,stats_kind},
  {0,object_query_word,__UINT64_MAX__,uint64_t(object_query::rs_local_domain_large_experiment)},
  {0,local_domain_count_word,__UINT64_MAX__,7},{0,15,__UINT64_MAX__,0}
};
constexpr predicate local_fold_experiment_matches[]{
  {0,0,__UINT64_MAX__,stats_kind},
  {0,object_query_word,__UINT64_MAX__,uint64_t(object_query::rs_local_domain_large_experiment_from_fold)},
  {0,local_domain_count_word,__UINT64_MAX__,7},{0,15,__UINT64_MAX__,0},{0,4,__UINT64_MAX__,0}
};
constexpr predicate local_scaffold_experiment_matches[]{
  {0,0,__UINT64_MAX__,stats_kind},
  {0,object_query_word,__UINT64_MAX__,uint64_t(object_query::rs_local_domain_scaffold)},
  {0,local_domain_count_word,__UINT64_MAX__,7},{0,15,__UINT64_MAX__,0},{0,4,__UINT64_MAX__,0}
};
constexpr predicate local_scaffold_spr_experiment_matches[]{
  {0,0,__UINT64_MAX__,stats_kind},
  {0,object_query_word,__UINT64_MAX__,uint64_t(object_query::rs_local_domain_scaffold_spr)},
  {0,local_domain_count_word,__UINT64_MAX__,7},{0,15,__UINT64_MAX__,0},{0,4,__UINT64_MAX__,0}
};
constexpr clause local_experiment_clauses[]{
  {local_experiment_matches,4,0,0,{},false,true,0},{local_large_experiment_matches,4,0,0,{},false,true,0},
  {local_fold_experiment_matches,5,0,0,{},false,true,0},
  {local_scaffold_experiment_matches,5,0,0,{},false,true,0},
  {local_scaffold_spr_experiment_matches,5,0,0,{},false,true,0}};
constexpr semantic_description local_experiment_meaning{inputs,2,local_experiment_clauses,5,command_key,ckit::fact_domain::semantic};
static_assert(8<=max_alternatives);
constexpr predicate rs_scaffold_matches[]{
  {0,0,__UINT64_MAX__,stats_kind},{0,object_query_word,__UINT64_MAX__,uint64_t(object_query::rs_scaffold_bounds)},
  {0,5,__UINT64_MAX__,2},{0,15,__UINT64_MAX__,0}
};
constexpr clause rs_scaffold_clauses[]{
  {rs_scaffold_matches,4,uint16_t(expression_action::plain_names),0,{},false,true,0}
};
constexpr semantic_description rs_scaffold_meaning{inputs,2,rs_scaffold_clauses,1,command_key,ckit::fact_domain::semantic};
constexpr predicate rs_scaffold_optimize_matches[]{
  {0,0,__UINT64_MAX__,stats_kind},{0,object_query_word,__UINT64_MAX__,uint64_t(object_query::rs_scaffold_optimize)},
  {0,5,__UINT64_MAX__,3},{0,15,__UINT64_MAX__,0}
};
constexpr clause rs_scaffold_optimize_clauses[]{
  {rs_scaffold_optimize_matches,4,uint16_t(expression_action::plain_names),0,{},false,true,0}
};
constexpr semantic_description rs_scaffold_optimize_meaning{inputs,2,rs_scaffold_optimize_clauses,1,command_key,ckit::fact_domain::semantic};
constexpr predicate rs_scaffold_optimize_bnb_matches[]{
  {0,0,__UINT64_MAX__,stats_kind},{0,object_query_word,__UINT64_MAX__,uint64_t(object_query::rs_scaffold_optimize_bnb)},
  {0,5,__UINT64_MAX__,3},{0,15,__UINT64_MAX__,0}
};
constexpr clause rs_scaffold_optimize_bnb_clauses[]{
  {rs_scaffold_optimize_bnb_matches,4,uint16_t(expression_action::plain_names),0,{},false,true,0}
};
constexpr semantic_description rs_scaffold_optimize_bnb_meaning{inputs,2,rs_scaffold_optimize_bnb_clauses,1,command_key,ckit::fact_domain::semantic};
constexpr predicate rs_chart_matches[]{
  {0,0,__UINT64_MAX__,stats_kind},{0,object_query_word,__UINT64_MAX__,uint64_t(object_query::rs_chart_bounds)},
  {0,5,__UINT64_MAX__,2},{0,15,__UINT64_MAX__,0}
};
constexpr clause rs_chart_clauses[]{
  {rs_chart_matches,4,uint16_t(expression_action::plain_names),0,{},false,true,0}
};
constexpr semantic_description rs_chart_meaning{inputs,2,rs_chart_clauses,1,command_key,ckit::fact_domain::semantic};
constexpr predicate rs_chart_prefix_matches[]{
  {0,0,__UINT64_MAX__,stats_kind},{0,object_query_word,__UINT64_MAX__,uint64_t(object_query::rs_chart_prefix_bounds)},
  {0,5,__UINT64_MAX__,4},{0,15,__UINT64_MAX__,0}
};
constexpr clause rs_chart_prefix_clauses[]{
  {rs_chart_prefix_matches,4,uint16_t(expression_action::plain_names),0,{},false,true,0}
};
constexpr semantic_description rs_chart_prefix_meaning{inputs,2,rs_chart_prefix_clauses,1,command_key,ckit::fact_domain::semantic};
constexpr predicate rs_chart_fanout_matches[]{
  {0,0,__UINT64_MAX__,stats_kind},{0,object_query_word,__UINT64_MAX__,uint64_t(object_query::rs_chart_prefix_fanout)},
  {0,5,__UINT64_MAX__,5},{0,11,__UINT64_MAX__,0},{0,12,__UINT64_MAX__,0},{0,15,__UINT64_MAX__,0}
};
constexpr clause rs_chart_fanout_clauses[]{
  {rs_chart_fanout_matches,6,uint16_t(expression_action::plain_names),0,{},false,true,0}
};
constexpr semantic_description rs_chart_fanout_meaning{inputs,2,rs_chart_fanout_clauses,1,command_key,ckit::fact_domain::semantic};
constexpr predicate rs_chart_optimize_matches[]{
  {0,0,__UINT64_MAX__,stats_kind},{0,object_query_word,__UINT64_MAX__,uint64_t(object_query::rs_chart_optimize)},
  {0,5,__UINT64_MAX__,4},{0,15,__UINT64_MAX__,0}
};
constexpr clause rs_chart_optimize_clauses[]{
  {rs_chart_optimize_matches,4,uint16_t(expression_action::plain_names),0,{},false,true,0}
};
constexpr semantic_description rs_chart_optimize_meaning{inputs,2,rs_chart_optimize_clauses,1,command_key,ckit::fact_domain::semantic};
constexpr predicate rs_part_bank_chart_add_matches[]{
  {0,0,__UINT64_MAX__,stats_kind},{0,object_query_word,__UINT64_MAX__,uint64_t(object_query::rs_part_bank_add_chart)},
  {0,5,__UINT64_MAX__,2},{0,15,__UINT64_MAX__,0}
};
constexpr clause rs_part_bank_chart_add_clauses[]{
  {rs_part_bank_chart_add_matches,4,uint16_t(expression_action::plain_names),0,{},false,true,0}
};
constexpr semantic_description rs_part_bank_chart_add_meaning{inputs,2,rs_part_bank_chart_add_clauses,1,command_key,ckit::fact_domain::semantic};
constexpr predicate rs_part_bank_accumulate_matches[]{
  {0,0,__UINT64_MAX__,stats_kind},{0,object_query_word,__UINT64_MAX__,uint64_t(object_query::rs_part_bank_accumulate)},
  {0,5,__UINT64_MAX__,5},{0,11,__UINT64_MAX__,0},{0,12,__UINT64_MAX__,0},{0,15,__UINT64_MAX__,0}
};
constexpr clause rs_part_bank_accumulate_clauses[]{
  {rs_part_bank_accumulate_matches,6,uint16_t(expression_action::one_name),0,{},false,true,0}
};
constexpr semantic_description rs_part_bank_accumulate_meaning{inputs,2,rs_part_bank_accumulate_clauses,1,command_key,ckit::fact_domain::semantic};
constexpr predicate rs_part_bank_preserving_matches[]{
  {0,0,__UINT64_MAX__,stats_kind},{0,object_query_word,__UINT64_MAX__,uint64_t(object_query::rs_part_bank_accumulate_preserving)},
  {0,5,__UINT64_MAX__,5},{0,11,__UINT64_MAX__,0},{0,12,__UINT64_MAX__,0},{0,15,__UINT64_MAX__,0}
};
constexpr clause rs_part_bank_preserving_clauses[]{
  {rs_part_bank_preserving_matches,6,uint16_t(expression_action::one_name),0,{},false,true,0}
};
constexpr semantic_description rs_part_bank_preserving_meaning{inputs,2,rs_part_bank_preserving_clauses,1,command_key,ckit::fact_domain::semantic};
constexpr predicate rs_part_bank_stream_begin_matches[]{
  {0,0,__UINT64_MAX__,stats_kind},{0,object_query_word,__UINT64_MAX__,uint64_t(object_query::rs_part_bank_accumulation_begin)},
  {0,5,__UINT64_MAX__,4},{0,15,__UINT64_MAX__,0}
};
constexpr clause rs_part_bank_stream_begin_clauses[]{
  {rs_part_bank_stream_begin_matches,4,uint16_t(expression_action::one_name),0,{},false,true,0}
};
constexpr semantic_description rs_part_bank_stream_begin_meaning{inputs,2,rs_part_bank_stream_begin_clauses,1,command_key,ckit::fact_domain::semantic};
constexpr predicate rs_part_bank_stream_next_matches[]{
  {0,0,__UINT64_MAX__,stats_kind},{0,object_query_word,__UINT64_MAX__,uint64_t(object_query::rs_part_bank_accumulation_next)},
  {0,5,__UINT64_MAX__,1},{0,15,__UINT64_MAX__,0}
};
constexpr clause rs_part_bank_stream_next_clauses[]{
  {rs_part_bank_stream_next_matches,4,uint16_t(expression_action::one_name),0,{},false,true,0}
};
constexpr semantic_description rs_part_bank_stream_next_meaning{inputs,2,rs_part_bank_stream_next_clauses,1,command_key,ckit::fact_domain::semantic};
constexpr predicate rs_part_bank_stream_status_matches[]{
  {0,0,__UINT64_MAX__,stats_kind},{0,object_query_word,__UINT64_MAX__,uint64_t(object_query::rs_part_bank_accumulation_status)},
  {0,5,__UINT64_MAX__,0},{0,15,__UINT64_MAX__,0}
};
constexpr clause rs_part_bank_stream_status_clauses[]{
  {rs_part_bank_stream_status_matches,4,uint16_t(expression_action::bank_one_name),0,{},false,true,0}
};
constexpr semantic_description rs_part_bank_stream_status_meaning{inputs,2,rs_part_bank_stream_status_clauses,1,command_key,ckit::fact_domain::semantic};
constexpr predicate optimize_matches[][3]{
  {{0,0,__UINT64_MAX__,merger_optimize_kind},{0,13,optimize_sampling_match_mask,0},{0,15,__UINT64_MAX__,1}},
  {{0,0,__UINT64_MAX__,merger_optimize_kind},{0,13,optimize_sampling_match_mask,1},{0,15,__UINT64_MAX__,1}},
  {{0,0,__UINT64_MAX__,merger_optimize_kind},{0,13,optimize_sampling_match_mask,2},{0,15,__UINT64_MAX__,1}},
  {{0,0,__UINT64_MAX__,merger_optimize_kind},{0,13,optimize_sampling_match_mask,3},{0,15,__UINT64_MAX__,1}},
  {{0,0,__UINT64_MAX__,merger_optimize_kind},{0,13,optimize_sampling_match_mask,4},{0,15,__UINT64_MAX__,1}},
  {{0,0,__UINT64_MAX__,merger_optimize_kind},{0,13,optimize_sampling_match_mask,5},{0,15,__UINT64_MAX__,1}},
  {{0,0,__UINT64_MAX__,merger_optimize_kind},{0,13,optimize_sampling_match_mask,6},{0,15,__UINT64_MAX__,1}},
  {{0,0,__UINT64_MAX__,merger_optimize_kind},{0,13,optimize_sampling_match_mask,7},{0,15,__UINT64_MAX__,1}},
  {{0,0,__UINT64_MAX__,merger_optimize_kind},{0,13,optimize_sampling_match_mask,8},{0,15,__UINT64_MAX__,1}},
  {{0,0,__UINT64_MAX__,merger_optimize_kind},{0,13,optimize_sampling_match_mask,9},{0,15,__UINT64_MAX__,1}},
  {{0,0,__UINT64_MAX__,merger_optimize_kind},{0,13,optimize_sampling_match_mask,10},{0,15,__UINT64_MAX__,1}},
  {{0,0,__UINT64_MAX__,merger_optimize_kind},{0,13,optimize_sampling_match_mask,11},{0,15,__UINT64_MAX__,1}}
};
constexpr clause optimize_clauses[]{
  {optimize_matches[0],3,0,0,{},false,true,0},{optimize_matches[1],3,0,0,{},false,true,0},
  {optimize_matches[2],3,0,0,{},false,true,0},{optimize_matches[3],3,0,0,{},false,true,0},
  {optimize_matches[4],3,0,0,{},false,true,0},{optimize_matches[5],3,0,0,{},false,true,0},
  {optimize_matches[6],3,0,0,{},false,true,0},{optimize_matches[7],3,0,0,{},false,true,0},
  {optimize_matches[8],3,0,0,{},false,true,0},{optimize_matches[9],3,0,0,{},false,true,0},
  {optimize_matches[10],3,0,0,{},false,true,0},{optimize_matches[11],3,0,0,{},false,true,0}
};
constexpr semantic_description optimize_meaning{inputs,2,optimize_clauses,12,command_key,ckit::fact_domain::semantic};
// Random outer strategy has an exact source policy, with no normal-move flag.
constexpr predicate optimize_random_matches[][3]{
  {{0,0,__UINT64_MAX__,merger_optimize_random_kind},{0,13,__UINT64_MAX__,0},{0,15,__UINT64_MAX__,1}},
  {{0,0,__UINT64_MAX__,merger_optimize_random_kind},{0,13,__UINT64_MAX__,1},{0,15,__UINT64_MAX__,1}},
  {{0,0,__UINT64_MAX__,merger_optimize_random_kind},{0,13,__UINT64_MAX__,2},{0,15,__UINT64_MAX__,1}},
  {{0,0,__UINT64_MAX__,merger_optimize_random_kind},{0,13,__UINT64_MAX__,3},{0,15,__UINT64_MAX__,1}},
  {{0,0,__UINT64_MAX__,merger_optimize_random_kind},{0,13,__UINT64_MAX__,4},{0,15,__UINT64_MAX__,1}},
  {{0,0,__UINT64_MAX__,merger_optimize_random_kind},{0,13,__UINT64_MAX__,5},{0,15,__UINT64_MAX__,1}},
  {{0,0,__UINT64_MAX__,merger_optimize_random_kind},{0,13,__UINT64_MAX__,6},{0,15,__UINT64_MAX__,1}},
  {{0,0,__UINT64_MAX__,merger_optimize_random_kind},{0,13,__UINT64_MAX__,7},{0,15,__UINT64_MAX__,1}},
  {{0,0,__UINT64_MAX__,merger_optimize_random_kind},{0,13,__UINT64_MAX__,8},{0,15,__UINT64_MAX__,1}},
  {{0,0,__UINT64_MAX__,merger_optimize_random_kind},{0,13,__UINT64_MAX__,9},{0,15,__UINT64_MAX__,1}},
  {{0,0,__UINT64_MAX__,merger_optimize_random_kind},{0,13,__UINT64_MAX__,10},{0,15,__UINT64_MAX__,1}},
  {{0,0,__UINT64_MAX__,merger_optimize_random_kind},{0,13,__UINT64_MAX__,11},{0,15,__UINT64_MAX__,1}}
};
constexpr clause optimize_random_clauses[]{
  {optimize_random_matches[0],3,0,0,{},false,true,0},{optimize_random_matches[1],3,0,0,{},false,true,0},
  {optimize_random_matches[2],3,0,0,{},false,true,0},{optimize_random_matches[3],3,0,0,{},false,true,0},
  {optimize_random_matches[4],3,0,0,{},false,true,0},{optimize_random_matches[5],3,0,0,{},false,true,0},
  {optimize_random_matches[6],3,0,0,{},false,true,0},{optimize_random_matches[7],3,0,0,{},false,true,0},
  {optimize_random_matches[8],3,0,0,{},false,true,0},{optimize_random_matches[9],3,0,0,{},false,true,0},
  {optimize_random_matches[10],3,0,0,{},false,true,0},{optimize_random_matches[11],3,0,0,{},false,true,0}
};
constexpr semantic_description optimize_random_meaning{inputs,2,optimize_random_clauses,12,command_key,ckit::fact_domain::semantic};
// A separate12-clause meaning stays within the existing16-alternative bound.
constexpr predicate optimize_random_begin_matches[][3]{
  {{0,0,__UINT64_MAX__,merger_optimize_random_begin_kind},{0,13,__UINT64_MAX__,0},{0,15,__UINT64_MAX__,1}},
  {{0,0,__UINT64_MAX__,merger_optimize_random_begin_kind},{0,13,__UINT64_MAX__,1},{0,15,__UINT64_MAX__,1}},
  {{0,0,__UINT64_MAX__,merger_optimize_random_begin_kind},{0,13,__UINT64_MAX__,2},{0,15,__UINT64_MAX__,1}},
  {{0,0,__UINT64_MAX__,merger_optimize_random_begin_kind},{0,13,__UINT64_MAX__,3},{0,15,__UINT64_MAX__,1}},
  {{0,0,__UINT64_MAX__,merger_optimize_random_begin_kind},{0,13,__UINT64_MAX__,4},{0,15,__UINT64_MAX__,1}},
  {{0,0,__UINT64_MAX__,merger_optimize_random_begin_kind},{0,13,__UINT64_MAX__,5},{0,15,__UINT64_MAX__,1}},
  {{0,0,__UINT64_MAX__,merger_optimize_random_begin_kind},{0,13,__UINT64_MAX__,6},{0,15,__UINT64_MAX__,1}},
  {{0,0,__UINT64_MAX__,merger_optimize_random_begin_kind},{0,13,__UINT64_MAX__,7},{0,15,__UINT64_MAX__,1}},
  {{0,0,__UINT64_MAX__,merger_optimize_random_begin_kind},{0,13,__UINT64_MAX__,8},{0,15,__UINT64_MAX__,1}},
  {{0,0,__UINT64_MAX__,merger_optimize_random_begin_kind},{0,13,__UINT64_MAX__,9},{0,15,__UINT64_MAX__,1}},
  {{0,0,__UINT64_MAX__,merger_optimize_random_begin_kind},{0,13,__UINT64_MAX__,10},{0,15,__UINT64_MAX__,1}},
  {{0,0,__UINT64_MAX__,merger_optimize_random_begin_kind},{0,13,__UINT64_MAX__,11},{0,15,__UINT64_MAX__,1}}
};
constexpr clause optimize_random_begin_clauses[]{
  {optimize_random_begin_matches[0],3,1,0,{},false,true,0},{optimize_random_begin_matches[1],3,1,0,{},false,true,0},
  {optimize_random_begin_matches[2],3,1,0,{},false,true,0},{optimize_random_begin_matches[3],3,1,0,{},false,true,0},
  {optimize_random_begin_matches[4],3,1,0,{},false,true,0},{optimize_random_begin_matches[5],3,1,0,{},false,true,0},
  {optimize_random_begin_matches[6],3,1,0,{},false,true,0},{optimize_random_begin_matches[7],3,1,0,{},false,true,0},
  {optimize_random_begin_matches[8],3,1,0,{},false,true,0},{optimize_random_begin_matches[9],3,1,0,{},false,true,0},
  {optimize_random_begin_matches[10],3,1,0,{},false,true,0},{optimize_random_begin_matches[11],3,1,0,{},false,true,0}
};
constexpr semantic_description optimize_random_begin_meaning{inputs,2,optimize_random_begin_clauses,12,command_key,ckit::fact_domain::semantic};
constexpr optimize_number_rule optimize_random_numbers[]{
  {6,0,__UINT64_MAX__,nullptr},{7,0,__UINT64_MAX__,nullptr},{8,0,__UINT64_MAX__,nullptr},
  {9,1,__UINT64_MAX__,"SOURCE_BYTES must be positive"},{10,1,__UINT64_MAX__,"TREE_BYTES must be positive"},
  {11,1,4,"ITERATIONS must be 1..4"},{12,1,4,"PATIENCE must be 1..4"},
  {3,1,10,"ALTERNATIVES must be 1..10"},{4,1,100,"TOTAL_ATTEMPTS must be 1..100"}
};
constexpr predicate optimize_session_matches[][3]{
  {{0,0,__UINT64_MAX__,merger_optimize_begin_kind},{0,13,optimize_sampling_match_mask,0},{0,15,__UINT64_MAX__,1}},
  {{0,0,__UINT64_MAX__,merger_optimize_begin_kind},{0,13,optimize_sampling_match_mask,1},{0,15,__UINT64_MAX__,1}},
  {{0,0,__UINT64_MAX__,merger_optimize_begin_kind},{0,13,optimize_sampling_match_mask,2},{0,15,__UINT64_MAX__,1}},
  {{0,0,__UINT64_MAX__,merger_optimize_begin_kind},{0,13,optimize_sampling_match_mask,3},{0,15,__UINT64_MAX__,1}},
  {{0,0,__UINT64_MAX__,merger_optimize_step_kind},{0,15,__UINT64_MAX__,1}},
  {{0,0,__UINT64_MAX__,merger_optimize_status_kind},{0,15,__UINT64_MAX__,1}},
  {{0,0,__UINT64_MAX__,merger_optimize_begin_kind},{0,13,optimize_sampling_match_mask,4},{0,15,__UINT64_MAX__,1}},
  {{0,0,__UINT64_MAX__,merger_optimize_begin_kind},{0,13,optimize_sampling_match_mask,5},{0,15,__UINT64_MAX__,1}},
  {{0,0,__UINT64_MAX__,merger_optimize_begin_kind},{0,13,optimize_sampling_match_mask,6},{0,15,__UINT64_MAX__,1}},
  {{0,0,__UINT64_MAX__,merger_optimize_begin_kind},{0,13,optimize_sampling_match_mask,7},{0,15,__UINT64_MAX__,1}},
  {{0,0,__UINT64_MAX__,merger_optimize_begin_kind},{0,13,optimize_sampling_match_mask,8},{0,15,__UINT64_MAX__,1}},
  {{0,0,__UINT64_MAX__,merger_optimize_begin_kind},{0,13,optimize_sampling_match_mask,9},{0,15,__UINT64_MAX__,1}},
  {{0,0,__UINT64_MAX__,merger_optimize_begin_kind},{0,13,optimize_sampling_match_mask,10},{0,15,__UINT64_MAX__,1}},
  {{0,0,__UINT64_MAX__,merger_optimize_begin_kind},{0,13,optimize_sampling_match_mask,11},{0,15,__UINT64_MAX__,1}}
};
constexpr clause optimize_session_clauses[]{
  {optimize_session_matches[0],3,0,0,{},false,true,0},{optimize_session_matches[1],3,0,0,{},false,true,0},
  {optimize_session_matches[2],3,0,0,{},false,true,0},{optimize_session_matches[3],3,0,0,{},false,true,0},
  {optimize_session_matches[4],2,1,0,{},false,true,0},{optimize_session_matches[5],2,2,0,{},false,true,0},
  {optimize_session_matches[6],3,0,0,{},false,true,0},{optimize_session_matches[7],3,0,0,{},false,true,0},
  {optimize_session_matches[8],3,0,0,{},false,true,0},{optimize_session_matches[9],3,0,0,{},false,true,0},
  {optimize_session_matches[10],3,0,0,{},false,true,0},{optimize_session_matches[11],3,0,0,{},false,true,0},
  {optimize_session_matches[12],3,0,0,{},false,true,0},{optimize_session_matches[13],3,0,0,{},false,true,0}
};
constexpr semantic_description optimize_session_meaning{inputs,2,optimize_session_clauses,14,command_key,ckit::fact_domain::semantic};
constexpr predicate optimize_drift_matches[][3]{
  {{0,0,__UINT64_MAX__,merger_optimize_drift_begin_kind},{0,13,optimize_sampling_match_mask,0},{0,15,__UINT64_MAX__,1}},
  {{0,0,__UINT64_MAX__,merger_optimize_drift_begin_kind},{0,13,optimize_sampling_match_mask,1},{0,15,__UINT64_MAX__,1}},
  {{0,0,__UINT64_MAX__,merger_optimize_drift_begin_kind},{0,13,optimize_sampling_match_mask,2},{0,15,__UINT64_MAX__,1}},
  {{0,0,__UINT64_MAX__,merger_optimize_drift_begin_kind},{0,13,optimize_sampling_match_mask,3},{0,15,__UINT64_MAX__,1}},
  {{0,0,__UINT64_MAX__,merger_optimize_drift_begin_kind},{0,13,optimize_sampling_match_mask,4},{0,15,__UINT64_MAX__,1}},
  {{0,0,__UINT64_MAX__,merger_optimize_drift_begin_kind},{0,13,optimize_sampling_match_mask,5},{0,15,__UINT64_MAX__,1}},
  {{0,0,__UINT64_MAX__,merger_optimize_drift_begin_kind},{0,13,optimize_sampling_match_mask,6},{0,15,__UINT64_MAX__,1}},
  {{0,0,__UINT64_MAX__,merger_optimize_drift_begin_kind},{0,13,optimize_sampling_match_mask,7},{0,15,__UINT64_MAX__,1}},
  {{0,0,__UINT64_MAX__,merger_optimize_drift_begin_kind},{0,13,optimize_sampling_match_mask,8},{0,15,__UINT64_MAX__,1}},
  {{0,0,__UINT64_MAX__,merger_optimize_drift_begin_kind},{0,13,optimize_sampling_match_mask,9},{0,15,__UINT64_MAX__,1}},
  {{0,0,__UINT64_MAX__,merger_optimize_drift_begin_kind},{0,13,optimize_sampling_match_mask,10},{0,15,__UINT64_MAX__,1}},
  {{0,0,__UINT64_MAX__,merger_optimize_drift_begin_kind},{0,13,optimize_sampling_match_mask,11},{0,15,__UINT64_MAX__,1}}
};
constexpr clause optimize_drift_clauses[]{
  {optimize_drift_matches[0],3,0,0,{},false,true,0},{optimize_drift_matches[1],3,0,0,{},false,true,0},
  {optimize_drift_matches[2],3,0,0,{},false,true,0},{optimize_drift_matches[3],3,0,0,{},false,true,0},
  {optimize_drift_matches[4],3,0,0,{},false,true,0},{optimize_drift_matches[5],3,0,0,{},false,true,0},
  {optimize_drift_matches[6],3,0,0,{},false,true,0},{optimize_drift_matches[7],3,0,0,{},false,true,0},
  {optimize_drift_matches[8],3,0,0,{},false,true,0},{optimize_drift_matches[9],3,0,0,{},false,true,0},
  {optimize_drift_matches[10],3,0,0,{},false,true,0},{optimize_drift_matches[11],3,0,0,{},false,true,0}
};
constexpr semantic_description optimize_drift_meaning{inputs,2,optimize_drift_clauses,12,command_key,ckit::fact_domain::semantic};
constexpr optimize_number_rule optimize_drift_numbers[]{
  {3,1,64,"STEPS must be 1..64"},{4,0,__UINT64_MAX__,nullptr},{5,0,__UINT64_MAX__,nullptr},
  {6,0,__UINT64_MAX__,nullptr},{7,0,1000000,"COOL_PPM must be 0..1000000"},{8,1,4,"ATTEMPTS must be 1..4"}
};
constexpr optimize_number_rule optimize_checkpoint_steps{3,1,4,"STEPS must be 1..4"};
constexpr optimize_number_rule optimize_drift_fanout_numbers[]{
  {10,1,50,"fanout K must be 1..50"},{11,1,4,"fanout B must be 1..4"},
  {12,0,__UINT64_MAX__,nullptr},{13,0,__UINT64_MAX__,nullptr},{14,0,__UINT64_MAX__,nullptr}
};
constexpr optimize_number_rule optimize_session_numbers[]{
  {6,0,__UINT64_MAX__,nullptr},{7,0,__UINT64_MAX__,nullptr},
  {8,0,__UINT64_MAX__,nullptr},{9,1,__UINT64_MAX__,"SOURCE_BYTES must be positive"},
  {10,1,__UINT64_MAX__,"TREE_BYTES must be positive"},{11,1,__UINT64_MAX__,"TOTAL must be positive"},
  {12,0,__UINT64_MAX__,nullptr},{3,1,64,"STAGES must be 1..64"},
  {4,1,__UINT64_MAX__,"PAIR_CAP must be positive"},{5,0,__UINT64_MAX__,nullptr}
};
constexpr optimize_number_rule optimize_session_count_number{15,1,4,"COUNT must be 1..4"};
constexpr optimize_number_rule optimize_session_k_number{6,1,50,"K must be 1..50"};
constexpr predicate prepared_subdags_matches[][2]{
  {{0,0,__UINT64_MAX__,merge_subdags_final_prepared_kind},{0,15,__UINT64_MAX__,3}},
  {{0,0,__UINT64_MAX__,merge_subdags_final_prepared_kind},{0,15,__UINT64_MAX__,4}},
  {{0,0,__UINT64_MAX__,merge_subdags_final_prepared_kind},{0,15,__UINT64_MAX__,5}}
};
constexpr clause prepared_subdags_clauses[]{
  {prepared_subdags_matches[0],2,0,0,{},false,true,0},
  {prepared_subdags_matches[1],2,0,0,{},false,true,0},
  {prepared_subdags_matches[2],2,0,0,{},false,true,0}
};
constexpr semantic_description prepared_subdags_meaning{
  inputs,2,prepared_subdags_clauses,3,command_key,ckit::fact_domain::semantic
};
constexpr optimize_number_rule optimize_numbers[]{
  {6,0,__UINT64_MAX__,nullptr},{7,0,__UINT64_MAX__,nullptr},
  {8,1,4,"COUNT must be 1..4"},{9,1,__UINT64_MAX__,"SOURCE_BYTES must be positive"},
  {10,1,__UINT64_MAX__,"TREE_BYTES must be positive"},{11,1,4,"ITERATIONS must be 1..4"},
  {12,1,4,"PATIENCE must be 1..4"},{3,1,64,"STAGES must be 1..64"},
  {4,1,__UINT64_MAX__,"PAIR_CAP must be positive"},{5,1,50,"K must be 1..50"}
};
constexpr optimize_number_rule optimize_all_k{5,0,0,"ALL K must be 0"};
constexpr predicate budgeted_matches[]{
  {0,0,__UINT64_MAX__,merger_walk_budgeted_kind},
  {0,5,__UINT64_MAX__,9}, {0,15,__UINT64_MAX__,1}
};
constexpr clause budgeted_clauses[]{ {budgeted_matches,3,0,0,{},false,true,0} };
constexpr semantic_description budgeted_meaning{
  inputs,2,budgeted_clauses,1,command_key,ckit::fact_domain::semantic
};
constexpr predicate checkpoints_matches[]{
  {0,0,__UINT64_MAX__,merger_walk_checkpoints_kind},
  {0,5,__UINT64_MAX__,9}, {0,15,__UINT64_MAX__,1}
};
constexpr clause checkpoints_clauses[]{ {checkpoints_matches,3,1,0,{},false,true,0} };
constexpr semantic_description checkpoints_meaning{
  inputs,2,checkpoints_clauses,1,command_key,ckit::fact_domain::semantic
};
constexpr predicate fanout_matches[]{
  {0,0,__UINT64_MAX__,merger_walk_fanout_kind},
  {0,5,__UINT64_MAX__,10}, {0,15,__UINT64_MAX__,1}
};
constexpr clause fanout_clauses[]{ {fanout_matches,3,2,0,{},false,true,0} };
constexpr semantic_description fanout_meaning{
  inputs,2,fanout_clauses,1,command_key,ckit::fact_domain::semantic
};
constexpr predicate checkpoints_fanout_matches[]{
  {0,0,__UINT64_MAX__,merger_walk_checkpoints_fanout_kind},
  {0,5,__UINT64_MAX__,10}, {0,15,__UINT64_MAX__,1}
};
constexpr clause checkpoints_fanout_clauses[]{ {checkpoints_fanout_matches,3,3,0,{},false,true,0} };
constexpr semantic_description checkpoints_fanout_meaning{
  inputs,2,checkpoints_fanout_clauses,1,command_key,ckit::fact_domain::semantic
};
// This independently described kind has eleven FIXED roles. Its word5 is an
// original TEMP_MILLI range/value, never the older numeric-count metadata.
constexpr predicate weighted_matches[]{
  {0,0,__UINT64_MAX__,merger_walk_weighted_kind}, {0,15,__UINT64_MAX__,1}
};
constexpr clause weighted_clauses[]{ {weighted_matches,2,4,0,{},false,true,0} };
constexpr semantic_description weighted_meaning{
  inputs,2,weighted_clauses,1,command_key,ckit::fact_domain::semantic
};
constexpr semantic_description no_nested_walk_meaning{};
// Independent outer and inner recipes own source-order word mapping and the
// point at which bounded scientific constraints precede later numeric folds.
constexpr budgeted_number_rule budgeted_outer_rules[]{
  {6,budgeted_guard::none}, {7,budgeted_guard::none}, {8,budgeted_guard::none},
  {9,budgeted_guard::count}, {10,budgeted_guard::radius}, {11,budgeted_guard::cap}
};
constexpr budgeted_number_rule budgeted_inner_rules[]{
  {12,budgeted_guard::steps}, {3,budgeted_guard::none}, {4,budgeted_guard::none}
};
constexpr budgeted_number_rule checkpoint_inner_rules[]{
  {12,budgeted_guard::checkpoint_steps}, {3,budgeted_guard::none}, {4,budgeted_guard::none}
};
constexpr budgeted_number_rule fanout_inner_rules[]{
  {12,budgeted_guard::steps}, {3,budgeted_guard::none},
  {4,budgeted_guard::none}, {13,budgeted_guard::moves}
};
constexpr budgeted_number_rule checkpoint_fanout_inner_rules[]{
  {12,budgeted_guard::checkpoint_steps}, {3,budgeted_guard::none},
  {4,budgeted_guard::none}, {13,budgeted_guard::moves}
};
constexpr budgeted_number_rule weighted_inner_rules[]{
  {12,budgeted_guard::steps}, {3,budgeted_guard::none}, {4,budgeted_guard::none},
  {5,budgeted_guard::none}, {13,budgeted_guard::cooling}
};
constexpr predicate remaining_matches[][2]{
  {{0,0,__UINT64_MAX__,spr_kind},{0,15,__UINT64_MAX__,2}},
  {{0,0,__UINT64_MAX__,spr_kind},{0,15,__UINT64_MAX__,3}},
  {{0,0,__UINT64_MAX__,spr_kind},{0,15,__UINT64_MAX__,4}},
  {{0,0,__UINT64_MAX__,spr_kind},{0,15,__UINT64_MAX__,5}},
  {{0,0,__UINT64_MAX__,begin_kind},{0,5,__UINT64_MAX__,7}},
  {{0,0,__UINT64_MAX__,clades_kind},{0,5,__UINT64_MAX__,5}},
  {{0,0,__UINT64_MAX__,merge_clade_kind},{0,15,__UINT64_MAX__,0}},
  {{0,0,__UINT64_MAX__,merge_clades_kind},{0,15,__UINT64_MAX__,3}},
  {{0,0,__UINT64_MAX__,merge_clades_kind},{0,15,__UINT64_MAX__,4}},
  {{0,0,__UINT64_MAX__,merge_clades_kind},{0,15,__UINT64_MAX__,5}},
  {{0,0,__UINT64_MAX__,merge_clades_into_kind},{0,15,__UINT64_MAX__,4}},
  {{0,0,__UINT64_MAX__,merge_clades_into_kind},{0,15,__UINT64_MAX__,5}}
};
constexpr clause remaining_clauses[]{
  {remaining_matches[0],2,uint16_t(remaining_action::spr),0,{},false,true,0},
  {remaining_matches[1],2,uint16_t(remaining_action::spr),0,{},false,true,0},
  {remaining_matches[2],2,uint16_t(remaining_action::spr),0,{},false,true,0},
  {remaining_matches[3],2,uint16_t(remaining_action::spr),0,{},false,true,0},
  {remaining_matches[4],2,uint16_t(remaining_action::begin),0,{},false,true,0},
  {remaining_matches[5],2,uint16_t(remaining_action::clades),0,{},false,true,0},
  {remaining_matches[6],2,uint16_t(remaining_action::merge_clade),0,{},false,true,0},
  {remaining_matches[7],2,uint16_t(remaining_action::merge_clades),0,{},false,true,0},
  {remaining_matches[8],2,uint16_t(remaining_action::merge_clades),0,{},false,true,0},
  {remaining_matches[9],2,uint16_t(remaining_action::merge_clades),0,{},false,true,0},
  {remaining_matches[10],2,uint16_t(remaining_action::merge_clades_into),0,{},false,true,0},
  {remaining_matches[11],2,uint16_t(remaining_action::merge_clades_into),0,{},false,true,0}
};
constexpr semantic_description remaining_meaning{inputs,2,remaining_clauses,12,command_key,ckit::fact_domain::semantic};
constexpr remaining_policy remaining_policies[]{
  {0,3,11,0,true}, {2,7,6,0,false}, {1,5,6,0,false},
  {3,1,7,0,false}, {0,0,11,2,false}, {0,0,11,3,false}
};
struct remaining_numeric_rule { remaining_action action; size_t number; remaining_constraint constraint; };
constexpr remaining_numeric_rule remaining_numeric_rules[]{
  {remaining_action::spr,1,{remaining_guard::start_names,0,0,2,"START + source count - 1 exceeds uint64 range"}},
  {remaining_action::spr,2,{remaining_guard::range,1,8,0,"TRIALS must be 1..8"}},
  {remaining_action::begin,4,{remaining_guard::range,1,4,0,"WAVES must be 1..4"}},
  {remaining_action::begin,5,{remaining_guard::range,1,8,0,"TRIALS must be 1..8"}},
  {remaining_action::clades,1,{remaining_guard::range,2,__UINT64_MAX__,0,"MIN_LEAVES must be at least 2"}},
  {remaining_action::clades,2,{remaining_guard::at_least_prior,0,0,1,"MAX_LEAVES must be at least MIN_LEAVES"}},
  {remaining_action::clades,3,{remaining_guard::range,1,__UINT64_MAX__,0,"SCAN must be positive"}},
  {remaining_action::clades,4,{remaining_guard::range,1,64,0,"LIMIT must be 1..64"}}
};
constexpr predicate quoted[]{
  {0, 0, __UINT64_MAX__, constant_kind},
  {0, initializer_word, __UINT64_MAX__, uint64_t(initializer::quoted_path)}
};
constexpr predicate alias[]{
  {0, 0, __UINT64_MAX__, constant_kind},
  {0, initializer_word, __UINT64_MAX__, uint64_t(initializer::alias)}
};
constexpr predicate numeric[]{
  {0, 0, __UINT64_MAX__, constant_kind},
  {0, initializer_word, __UINT64_MAX__, uint64_t(initializer::numeric)}
};
// Native actions only prepare values. The grammar owns prerequisite reads,
// initializer/type selection and final semantic output publication. Alias is
// intentionally a separate inferred-type clause, not numeric coercion.
constexpr clause clauses[]{
  {quoted, 2, 0, 0, {}, false, true, 0},
  {alias, 2, 1, 0, {}, false, true, 0},
  {numeric, 2, 2, 0, {}, false, true, 0}
};
constexpr semantic_description declaration{
  inputs, 2, clauses, 3, command_key, ckit::fact_domain::semantic
};
constexpr predicate object_load_quoted[]{
  {0,0,__UINT64_MAX__,load_kind}, {0,15,__UINT64_MAX__,uint64_t(object_path::quoted)}
};
constexpr predicate object_load_named[]{
  {0,0,__UINT64_MAX__,load_kind}, {0,15,__UINT64_MAX__,uint64_t(object_path::named)}
};
constexpr predicate object_stats[]{
  {0,0,__UINT64_MAX__,stats_kind}, {0,15,__UINT64_MAX__,0},
  {0,object_query_word,__UINT64_MAX__,uint64_t(object_query::inventory)}
};
constexpr predicate object_drop[]{
  {0,0,__UINT64_MAX__,drop_kind}, {0,15,__UINT64_MAX__,0}
};
constexpr predicate object_save_quoted[]{
  {0,0,__UINT64_MAX__,save_kind}, {0,15,__UINT64_MAX__,uint64_t(object_path::quoted)},
  {0,8,__UINT64_MAX__,uint64_t(save_format::native)}
};
constexpr predicate object_save_named[]{
  {0,0,__UINT64_MAX__,save_kind}, {0,15,__UINT64_MAX__,uint64_t(object_path::named)},
  {0,8,__UINT64_MAX__,uint64_t(save_format::native)}
};
constexpr predicate object_save_newick_quoted[]{
  {0,0,__UINT64_MAX__,save_kind}, {0,15,__UINT64_MAX__,uint64_t(object_path::quoted)},
  {0,8,__UINT64_MAX__,uint64_t(save_format::newick)}
};
constexpr predicate object_save_newick_named[]{
  {0,0,__UINT64_MAX__,save_kind}, {0,15,__UINT64_MAX__,uint64_t(object_path::named)},
  {0,8,__UINT64_MAX__,uint64_t(save_format::newick)}
};
constexpr predicate object_validate_one[]{
  {0,0,__UINT64_MAX__,validate_kind}, {0,15,__UINT64_MAX__,1}
};
constexpr predicate object_validate_two[]{
  {0,0,__UINT64_MAX__,validate_kind}, {0,15,__UINT64_MAX__,2}
};
constexpr predicate object_validate_three[]{
  {0,0,__UINT64_MAX__,validate_kind}, {0,15,__UINT64_MAX__,3}
};
constexpr predicate object_validate_four[]{
  {0,0,__UINT64_MAX__,validate_kind}, {0,15,__UINT64_MAX__,4}
};
constexpr clause object_clauses[]{
  {object_load_quoted,2,uint16_t(object_action::input_quoted),0,{},false,true,0},
  {object_load_named,2,uint16_t(object_action::input_named),0,{},false,true,0},
  {object_stats,3,uint16_t(object_action::one_name),0,{},false,true,0},
  {object_drop,2,uint16_t(object_action::one_name),0,{},false,true,0},
  {object_save_quoted,3,uint16_t(object_action::output_quoted),0,{},false,true,0},
  {object_save_named,3,uint16_t(object_action::output_named),0,{},false,true,0},
  {object_save_newick_quoted,3,uint16_t(object_action::output_quoted),0,{},false,true,0},
  {object_save_newick_named,3,uint16_t(object_action::output_named),0,{},false,true,0},
  {object_validate_one,2,uint16_t(object_action::name_list),0,{},false,true,0},
  {object_validate_two,2,uint16_t(object_action::name_list),0,{},false,true,0},
  {object_validate_three,2,uint16_t(object_action::name_list),0,{},false,true,0},
  {object_validate_four,2,uint16_t(object_action::name_list),0,{},false,true,0}
};
// Grammar owns kind, exact arity/path tag, input/output path policy and emit.
// Six native leaves only prepare names/environment/anchored decoded paths.
constexpr semantic_description object_meaning{
  inputs,2,object_clauses,12,command_key,ckit::fact_domain::semantic
};
constexpr predicate rs_matches[][3]{
  {{0,0,__UINT64_MAX__,stats_kind},{0,15,__UINT64_MAX__,0},
   {0,object_query_word,__UINT64_MAX__,uint64_t(object_query::rs_score)}},
  {{0,0,__UINT64_MAX__,stats_kind},{0,15,__UINT64_MAX__,0},
   {0,object_query_word,__UINT64_MAX__,uint64_t(object_query::rs_fold)}},
  {{0,0,__UINT64_MAX__,stats_kind},{0,15,__UINT64_MAX__,0},
   {0,object_query_word,__UINT64_MAX__,uint64_t(object_query::rs_fold_stats)}},
  {{0,0,__UINT64_MAX__,stats_kind},{0,15,__UINT64_MAX__,0},
   {0,object_query_word,__UINT64_MAX__,uint64_t(object_query::rs_drop)}},
  {{0,0,__UINT64_MAX__,stats_kind},{0,15,__UINT64_MAX__,0},
   {0,object_query_word,__UINT64_MAX__,uint64_t(object_query::rs_share)}},
  {{0,0,__UINT64_MAX__,stats_kind},{0,15,__UINT64_MAX__,0},
   {0,object_query_word,__UINT64_MAX__,uint64_t(object_query::rs_compatible)}},
  {{0,0,__UINT64_MAX__,stats_kind},{0,15,__UINT64_MAX__,3},
   {0,object_query_word,__UINT64_MAX__,uint64_t(object_query::rs_union)}},
  {{0,0,__UINT64_MAX__,stats_kind},{0,15,__UINT64_MAX__,0},
   {0,object_query_word,__UINT64_MAX__,uint64_t(object_query::rs_envelopes)}},
  {{0,0,__UINT64_MAX__,stats_kind},{0,15,__UINT64_MAX__,0},
   {0,object_query_word,__UINT64_MAX__,uint64_t(object_query::rs_optimize)}},
  {{0,0,__UINT64_MAX__,stats_kind},{0,15,__UINT64_MAX__,uint64_t(object_path::quoted)},
   {0,object_query_word,__UINT64_MAX__,uint64_t(object_query::rs_checkpoint)}},
  {{0,0,__UINT64_MAX__,stats_kind},{0,15,__UINT64_MAX__,uint64_t(object_path::named)},
   {0,object_query_word,__UINT64_MAX__,uint64_t(object_query::rs_checkpoint)}},
  {{0,0,__UINT64_MAX__,stats_kind},{0,15,__UINT64_MAX__,0},
   {0,object_query_word,__UINT64_MAX__,uint64_t(object_query::rs_fold_input)}},
  {{0,0,__UINT64_MAX__,stats_kind},{0,15,__UINT64_MAX__,0},
   {0,object_query_word,__UINT64_MAX__,uint64_t(object_query::rs_spr_sweep)}},
  {{0,0,__UINT64_MAX__,stats_kind},{0,15,__UINT64_MAX__,0},
   {0,object_query_word,__UINT64_MAX__,uint64_t(object_query::chart_free)}}
};
constexpr clause rs_clauses[]{
  {rs_matches[0],3,uint16_t(object_action::one_name),0,{},false,true,0},
  {rs_matches[1],3,uint16_t(object_action::fixed_two_names),0,{},false,true,0},
  {rs_matches[2],3,uint16_t(object_action::one_name),0,{},false,true,0},
  {rs_matches[3],3,uint16_t(object_action::one_name),0,{},false,true,0},
  {rs_matches[4],3,uint16_t(object_action::fixed_two_names),0,{},false,true,0},
  {rs_matches[5],3,uint16_t(object_action::fixed_two_names),0,{},false,true,0},
  {rs_matches[6],3,uint16_t(object_action::name_list),0,{},false,true,0},
  {rs_matches[7],3,uint16_t(object_action::one_name),0,{},false,true,0},
  {rs_matches[8],3,uint16_t(object_action::fixed_two_names),0,{},false,true,0},
  {rs_matches[9],3,uint16_t(object_action::output_quoted),0,{},false,true,0},
  {rs_matches[10],3,uint16_t(object_action::output_named),0,{},false,true,0},
  {rs_matches[11],3,uint16_t(object_action::fixed_two_names),0,{},false,true,0},
  {rs_matches[12],3,uint16_t(object_action::fixed_two_names),0,{},false,true,0},
  {rs_matches[13],3,uint16_t(object_action::fixed_two_names),0,{},false,true,0}
};
constexpr semantic_description rs_meaning{inputs,2,rs_clauses,14,command_key,ckit::fact_domain::semantic};
constexpr predicate score_work_matches[]{
  {0,0,__UINT64_MAX__,stats_kind},{0,15,__UINT64_MAX__,0},
  {0,object_query_word,__UINT64_MAX__,uint64_t(object_query::rs_score)},{0,5,__UINT64_MAX__,1}
};
constexpr clause score_work_clauses[]{
  {score_work_matches,4,uint16_t(object_action::one_name),0,{},false,true,0}
};
constexpr semantic_description score_work_meaning{inputs,2,score_work_clauses,1,command_key,ckit::fact_domain::semantic};
constexpr predicate plateau_matches[][3]{
  {{0,0,__UINT64_MAX__,stats_kind},{0,object_query_word,__UINT64_MAX__,uint64_t(object_query::plateau_optimize)},
    {0,plateau_count_word,__UINT64_MAX__,0}},
  {{0,0,__UINT64_MAX__,stats_kind},{0,object_query_word,__UINT64_MAX__,uint64_t(object_query::plateau_optimize)},
    {0,plateau_count_word,__UINT64_MAX__,4}},
  {{0,0,__UINT64_MAX__,stats_kind},{0,object_query_word,__UINT64_MAX__,uint64_t(object_query::plateau_optimize)},
    {0,plateau_count_word,__UINT64_MAX__,8}}
};
constexpr clause plateau_clauses[]{
  {plateau_matches[0],3,uint16_t(object_action::plateau_optimize),0,{},false,true,0},
  {plateau_matches[1],3,uint16_t(object_action::plateau_optimize),0,{},false,true,0},
  {plateau_matches[2],3,uint16_t(object_action::plateau_optimize),0,{},false,true,0}
};
constexpr semantic_description plateau_meaning{inputs,2,plateau_clauses,3,command_key,ckit::fact_domain::semantic};
constexpr predicate rs_part_bank_file_matches[][3]{
  {{0,0,__UINT64_MAX__,stats_kind},{0,15,__UINT64_MAX__,uint64_t(object_path::quoted)},
   {0,object_query_word,__UINT64_MAX__,uint64_t(object_query::rs_part_bank_checkpoint)}},
  {{0,0,__UINT64_MAX__,stats_kind},{0,15,__UINT64_MAX__,uint64_t(object_path::named)},
   {0,object_query_word,__UINT64_MAX__,uint64_t(object_query::rs_part_bank_checkpoint)}},
  {{0,0,__UINT64_MAX__,stats_kind},{0,15,__UINT64_MAX__,uint64_t(object_path::quoted)},
   {0,object_query_word,__UINT64_MAX__,uint64_t(object_query::rs_part_bank_restore)}},
  {{0,0,__UINT64_MAX__,stats_kind},{0,15,__UINT64_MAX__,uint64_t(object_path::named)},
   {0,object_query_word,__UINT64_MAX__,uint64_t(object_query::rs_part_bank_restore)}},
  {{0,0,__UINT64_MAX__,stats_kind},{0,15,__UINT64_MAX__,uint64_t(object_path::quoted)},
   {0,object_query_word,__UINT64_MAX__,uint64_t(object_query::rs_part_bank_checkpoint_continuation)}},
  {{0,0,__UINT64_MAX__,stats_kind},{0,15,__UINT64_MAX__,uint64_t(object_path::named)},
   {0,object_query_word,__UINT64_MAX__,uint64_t(object_query::rs_part_bank_checkpoint_continuation)}},
  {{0,0,__UINT64_MAX__,stats_kind},{0,15,__UINT64_MAX__,uint64_t(object_path::quoted)},
   {0,object_query_word,__UINT64_MAX__,uint64_t(object_query::rs_part_bank_checkpoint_accumulation)}},
  {{0,0,__UINT64_MAX__,stats_kind},{0,15,__UINT64_MAX__,uint64_t(object_path::named)},
   {0,object_query_word,__UINT64_MAX__,uint64_t(object_query::rs_part_bank_checkpoint_accumulation)}}
};
// Reuse the checked path leaves without enlarging the existing RS clause bank.
// Restore uses the same non-dash file-path domain as checkpoint publication.
constexpr clause rs_part_bank_file_clauses[]{
  {rs_part_bank_file_matches[0],3,uint16_t(object_action::output_quoted),0,{},false,true,0},
  {rs_part_bank_file_matches[1],3,uint16_t(object_action::output_named),0,{},false,true,0},
  {rs_part_bank_file_matches[2],3,uint16_t(object_action::output_quoted),0,{},false,true,0},
  {rs_part_bank_file_matches[3],3,uint16_t(object_action::output_named),0,{},false,true,0},
  {rs_part_bank_file_matches[4],3,uint16_t(object_action::output_quoted),0,{},false,true,0},
  {rs_part_bank_file_matches[5],3,uint16_t(object_action::output_named),0,{},false,true,0},
  {rs_part_bank_file_matches[6],3,uint16_t(object_action::output_quoted),0,{},false,true,0},
  {rs_part_bank_file_matches[7],3,uint16_t(object_action::output_named),0,{},false,true,0}
};
constexpr semantic_description rs_part_bank_file_meaning{
  inputs,2,rs_part_bank_file_clauses,sizeof(rs_part_bank_file_clauses)/sizeof(*rs_part_bank_file_clauses),command_key,ckit::fact_domain::semantic
};
constexpr predicate bank_checkpoint_work_matches[][4]{
  {{0,0,__UINT64_MAX__,stats_kind},{0,15,__UINT64_MAX__,uint64_t(object_path::quoted)},
   {0,object_query_word,__UINT64_MAX__,uint64_t(object_query::rs_part_bank_checkpoint)},{0,5,__UINT64_MAX__,1}},
  {{0,0,__UINT64_MAX__,stats_kind},{0,15,__UINT64_MAX__,uint64_t(object_path::named)},
   {0,object_query_word,__UINT64_MAX__,uint64_t(object_query::rs_part_bank_checkpoint)},{0,5,__UINT64_MAX__,1}}
};
constexpr clause bank_checkpoint_work_clauses[]{
  {bank_checkpoint_work_matches[0],4,uint16_t(object_action::output_quoted),0,{},false,true,0},
  {bank_checkpoint_work_matches[1],4,uint16_t(object_action::output_named),0,{},false,true,0}
};
constexpr semantic_description bank_checkpoint_work_meaning{inputs,2,bank_checkpoint_work_clauses,2,command_key,ckit::fact_domain::semantic};
constexpr predicate rs_search_file_matches[][3]{
  {{0,0,__UINT64_MAX__,stats_kind},{0,15,__UINT64_MAX__,uint64_t(object_path::quoted)},
   {0,object_query_word,__UINT64_MAX__,uint64_t(object_query::rs_checkpoint_continuation)}},
  {{0,0,__UINT64_MAX__,stats_kind},{0,15,__UINT64_MAX__,uint64_t(object_path::named)},
   {0,object_query_word,__UINT64_MAX__,uint64_t(object_query::rs_checkpoint_continuation)}},
  {{0,0,__UINT64_MAX__,stats_kind},{0,15,__UINT64_MAX__,uint64_t(object_path::quoted)},
   {0,object_query_word,__UINT64_MAX__,uint64_t(object_query::rs_search_restore)}},
  {{0,0,__UINT64_MAX__,stats_kind},{0,15,__UINT64_MAX__,uint64_t(object_path::named)},
   {0,object_query_word,__UINT64_MAX__,uint64_t(object_query::rs_search_restore)}}
};
constexpr clause rs_search_file_clauses[]{
  {rs_search_file_matches[0],3,uint16_t(object_action::output_quoted),0,{},false,true,0},
  {rs_search_file_matches[1],3,uint16_t(object_action::output_named),0,{},false,true,0},
  {rs_search_file_matches[2],3,uint16_t(object_action::output_quoted),0,{},false,true,0},
  {rs_search_file_matches[3],3,uint16_t(object_action::output_named),0,{},false,true,0}
};
constexpr semantic_description rs_search_file_meaning{inputs,2,rs_search_file_clauses,4,command_key,ckit::fact_domain::semantic};
constexpr predicate rs_spr_file_matches[][3]{
  {{0,0,__UINT64_MAX__,stats_kind},{0,15,__UINT64_MAX__,uint64_t(object_path::quoted)},
   {0,object_query_word,__UINT64_MAX__,uint64_t(object_query::rs_spr_checkpoint)}},
  {{0,0,__UINT64_MAX__,stats_kind},{0,15,__UINT64_MAX__,uint64_t(object_path::named)},
   {0,object_query_word,__UINT64_MAX__,uint64_t(object_query::rs_spr_checkpoint)}},
  {{0,0,__UINT64_MAX__,stats_kind},{0,15,__UINT64_MAX__,uint64_t(object_path::quoted)},
   {0,object_query_word,__UINT64_MAX__,uint64_t(object_query::rs_spr_restore)}},
  {{0,0,__UINT64_MAX__,stats_kind},{0,15,__UINT64_MAX__,uint64_t(object_path::named)},
   {0,object_query_word,__UINT64_MAX__,uint64_t(object_query::rs_spr_restore)}},
  {{0,0,__UINT64_MAX__,stats_kind},{0,15,__UINT64_MAX__,uint64_t(object_path::quoted)},
   {0,object_query_word,__UINT64_MAX__,uint64_t(object_query::rs_descent_checkpoint)}},
  {{0,0,__UINT64_MAX__,stats_kind},{0,15,__UINT64_MAX__,uint64_t(object_path::named)},
   {0,object_query_word,__UINT64_MAX__,uint64_t(object_query::rs_descent_checkpoint)}},
  {{0,0,__UINT64_MAX__,stats_kind},{0,15,__UINT64_MAX__,uint64_t(object_path::quoted)},
   {0,object_query_word,__UINT64_MAX__,uint64_t(object_query::rs_descent_restore)}},
  {{0,0,__UINT64_MAX__,stats_kind},{0,15,__UINT64_MAX__,uint64_t(object_path::named)},
   {0,object_query_word,__UINT64_MAX__,uint64_t(object_query::rs_descent_restore)}},
  {{0,0,__UINT64_MAX__,stats_kind},{0,15,__UINT64_MAX__,uint64_t(object_path::quoted)},
   {0,object_query_word,__UINT64_MAX__,uint64_t(object_query::rs_chart_checkpoint)}},
  {{0,0,__UINT64_MAX__,stats_kind},{0,15,__UINT64_MAX__,uint64_t(object_path::named)},
   {0,object_query_word,__UINT64_MAX__,uint64_t(object_query::rs_chart_checkpoint)}},
  {{0,0,__UINT64_MAX__,stats_kind},{0,15,__UINT64_MAX__,uint64_t(object_path::quoted)},
   {0,object_query_word,__UINT64_MAX__,uint64_t(object_query::rs_chart_restore)}},
  {{0,0,__UINT64_MAX__,stats_kind},{0,15,__UINT64_MAX__,uint64_t(object_path::named)},
   {0,object_query_word,__UINT64_MAX__,uint64_t(object_query::rs_chart_restore)}}
};
constexpr clause rs_spr_file_clauses[]{
  {rs_spr_file_matches[0],3,uint16_t(object_action::output_quoted),0,{},false,true,0},
  {rs_spr_file_matches[1],3,uint16_t(object_action::output_named),0,{},false,true,0},
  {rs_spr_file_matches[2],3,uint16_t(object_action::two_names_output_quoted),0,{},false,true,0},
  {rs_spr_file_matches[3],3,uint16_t(object_action::two_names_output_named),0,{},false,true,0},
  {rs_spr_file_matches[4],3,uint16_t(object_action::output_quoted),0,{},false,true,0},
  {rs_spr_file_matches[5],3,uint16_t(object_action::output_named),0,{},false,true,0},
  {rs_spr_file_matches[6],3,uint16_t(object_action::two_names_output_quoted),0,{},false,true,0},
  {rs_spr_file_matches[7],3,uint16_t(object_action::two_names_output_named),0,{},false,true,0},
  {rs_spr_file_matches[8],3,uint16_t(object_action::output_quoted),0,{},false,true,0},
  {rs_spr_file_matches[9],3,uint16_t(object_action::output_named),0,{},false,true,0},
  {rs_spr_file_matches[10],3,uint16_t(object_action::two_names_output_quoted),0,{},false,true,0},
  {rs_spr_file_matches[11],3,uint16_t(object_action::two_names_output_named),0,{},false,true,0}
};
constexpr semantic_description rs_spr_file_meaning{inputs,2,rs_spr_file_clauses,12,command_key,ckit::fact_domain::semantic};
constexpr predicate local_search_file_matches[][3]{
  {{0,0,__UINT64_MAX__,stats_kind},{0,15,__UINT64_MAX__,uint64_t(object_path::quoted)},{0,object_query_word,__UINT64_MAX__,uint64_t(object_query::rs_locus_search_checkpoint)}},
  {{0,0,__UINT64_MAX__,stats_kind},{0,15,__UINT64_MAX__,uint64_t(object_path::named)},{0,object_query_word,__UINT64_MAX__,uint64_t(object_query::rs_locus_search_checkpoint)}},
  {{0,0,__UINT64_MAX__,stats_kind},{0,15,__UINT64_MAX__,uint64_t(object_path::quoted)},{0,object_query_word,__UINT64_MAX__,uint64_t(object_query::rs_locus_search_restore)}},
  {{0,0,__UINT64_MAX__,stats_kind},{0,15,__UINT64_MAX__,uint64_t(object_path::named)},{0,object_query_word,__UINT64_MAX__,uint64_t(object_query::rs_locus_search_restore)}}
};
constexpr clause local_search_file_clauses[]{
  {local_search_file_matches[0],3,uint16_t(object_action::output_quoted),0,{},false,true,0},
  {local_search_file_matches[1],3,uint16_t(object_action::output_named),0,{},false,true,0},
  {local_search_file_matches[2],3,uint16_t(object_action::two_names_output_quoted),0,{},false,true,0},
  {local_search_file_matches[3],3,uint16_t(object_action::two_names_output_named),0,{},false,true,0}
};
constexpr semantic_description local_search_file_meaning{inputs,2,local_search_file_clauses,4,command_key,ckit::fact_domain::semantic};
constexpr predicate builder_file_matches[][3]{
  {{0,0,__UINT64_MAX__,stats_kind},{0,15,__UINT64_MAX__,uint64_t(object_path::quoted)},
   {0,object_query_word,__UINT64_MAX__,uint64_t(object_query::rs_chart_builder_checkpoint)}},
  {{0,0,__UINT64_MAX__,stats_kind},{0,15,__UINT64_MAX__,uint64_t(object_path::named)},
   {0,object_query_word,__UINT64_MAX__,uint64_t(object_query::rs_chart_builder_checkpoint)}},
  {{0,0,__UINT64_MAX__,stats_kind},{0,15,__UINT64_MAX__,uint64_t(object_path::quoted)},
   {0,object_query_word,__UINT64_MAX__,uint64_t(object_query::rs_chart_builder_restore)}},
  {{0,0,__UINT64_MAX__,stats_kind},{0,15,__UINT64_MAX__,uint64_t(object_path::named)},
   {0,object_query_word,__UINT64_MAX__,uint64_t(object_query::rs_chart_builder_restore)}},
};
constexpr clause builder_file_clauses[]{
  {builder_file_matches[0],3,uint16_t(object_action::output_quoted),0,{},false,true,0},
  {builder_file_matches[1],3,uint16_t(object_action::output_named),0,{},false,true,0},
  {builder_file_matches[2],3,uint16_t(object_action::two_names_output_quoted),0,{},false,true,0},
  {builder_file_matches[3],3,uint16_t(object_action::two_names_output_named),0,{},false,true,0},
};
constexpr semantic_description builder_file_meaning{inputs,2,builder_file_clauses,4,command_key,ckit::fact_domain::semantic};
constexpr predicate import_fasta_matches[]{
  {0,0,__UINT64_MAX__,load_kind},{0,15,__UINT64_MAX__,uint64_t(text_import_mode::fasta_newick)}
};
constexpr predicate import_vcf_matches[]{
  {0,0,__UINT64_MAX__,load_kind},{0,15,__UINT64_MAX__,uint64_t(text_import_mode::vcf)}
};
constexpr predicate import_usher_matches[]{
  {0,0,__UINT64_MAX__,load_kind},{0,15,__UINT64_MAX__,uint64_t(text_import_mode::usher)}
};
constexpr clause import_clauses[]{
  {import_fasta_matches,2,uint16_t(object_action::import_fasta),0,{},false,true,0},
  {import_vcf_matches,2,uint16_t(object_action::import_vcf),0,{},false,true,0},
  {import_usher_matches,2,uint16_t(object_action::import_usher),0,{},false,true,0}
};
constexpr semantic_description import_meaning{inputs,2,import_clauses,3,command_key,ckit::fact_domain::semantic};
constexpr predicate control_matches[][2]{
  {{0,0,__UINT64_MAX__,help_kind},{0,15,__UINT64_MAX__,0}},
  {{0,0,__UINT64_MAX__,quit_kind},{0,15,__UINT64_MAX__,0}},
  {{0,0,__UINT64_MAX__,objects_kind},{0,15,__UINT64_MAX__,0}},
  {{0,0,__UINT64_MAX__,advance_kind},{0,15,__UINT64_MAX__,0}},
  {{0,0,__UINT64_MAX__,inspect_kind},{0,15,__UINT64_MAX__,0}},
  {{0,0,__UINT64_MAX__,retire_kind},{0,15,__UINT64_MAX__,0}},
  {{0,0,__UINT64_MAX__,finish_kind},{0,15,__UINT64_MAX__,0}}
};
constexpr clause control_clauses[]{
  {control_matches[0],2,uint16_t(object_action::zero_names),0,{},false,true,0},
  {control_matches[1],2,uint16_t(object_action::zero_names),0,{},false,true,0},
  {control_matches[2],2,uint16_t(object_action::zero_names),0,{},false,true,0},
  {control_matches[3],2,uint16_t(object_action::one_name),0,{},false,true,0},
  {control_matches[4],2,uint16_t(object_action::one_name),0,{},false,true,0},
  {control_matches[5],2,uint16_t(object_action::one_name),0,{},false,true,0},
  {control_matches[6],2,uint16_t(object_action::fixed_two_names),0,{},false,true,0}
};
// Zero-name commands still require/forward the actual semantic predecessor.
constexpr semantic_description control_meaning{
  inputs,2,control_clauses,7,command_key,ckit::fact_domain::semantic
};
constexpr predicate named_graph_matches[][2]{
  {{0,0,__UINT64_MAX__,merge_kind},{0,15,__UINT64_MAX__,2}},
  {{0,0,__UINT64_MAX__,merge_kind},{0,15,__UINT64_MAX__,3}},
  {{0,0,__UINT64_MAX__,merge_kind},{0,15,__UINT64_MAX__,4}},
  {{0,0,__UINT64_MAX__,merge_kind},{0,15,__UINT64_MAX__,5}},
  {{0,0,__UINT64_MAX__,fitch_kind},{0,15,__UINT64_MAX__,2}},
  {{0,0,__UINT64_MAX__,fitch_kind},{0,15,__UINT64_MAX__,3}},
  {{0,0,__UINT64_MAX__,fitch_kind},{0,15,__UINT64_MAX__,4}},
  {{0,0,__UINT64_MAX__,fitch_kind},{0,15,__UINT64_MAX__,5}},
  {{0,0,__UINT64_MAX__,merge_prepared_kind},{0,15,__UINT64_MAX__,2}},
  {{0,0,__UINT64_MAX__,merge_prepared_kind},{0,15,__UINT64_MAX__,3}},
  {{0,0,__UINT64_MAX__,merge_prepared_kind},{0,15,__UINT64_MAX__,4}},
  {{0,0,__UINT64_MAX__,merge_prepared_kind},{0,15,__UINT64_MAX__,5}},
  {{0,0,__UINT64_MAX__,merger_add_prepared_kind},{0,15,__UINT64_MAX__,2}},
  {{0,0,__UINT64_MAX__,merger_add_prepared_kind},{0,15,__UINT64_MAX__,3}},
  {{0,0,__UINT64_MAX__,merger_add_prepared_kind},{0,15,__UINT64_MAX__,4}},
  {{0,0,__UINT64_MAX__,merger_add_prepared_kind},{0,15,__UINT64_MAX__,5}}
};
constexpr clause named_graph_clauses[]{
  {named_graph_matches[0],2,uint16_t(object_action::name_list),0,{},false,true,0},
  {named_graph_matches[1],2,uint16_t(object_action::name_list),0,{},false,true,0},
  {named_graph_matches[2],2,uint16_t(object_action::name_list),0,{},false,true,0},
  {named_graph_matches[3],2,uint16_t(object_action::name_list),0,{},false,true,0},
  {named_graph_matches[4],2,uint16_t(object_action::prefixed_name_list),0,{},false,true,0},
  {named_graph_matches[5],2,uint16_t(object_action::prefixed_name_list),0,{},false,true,0},
  {named_graph_matches[6],2,uint16_t(object_action::prefixed_name_list),0,{},false,true,0},
  {named_graph_matches[7],2,uint16_t(object_action::prefixed_name_list),0,{},false,true,0},
  {named_graph_matches[8],2,uint16_t(object_action::name_list),0,{},false,true,0},
  {named_graph_matches[9],2,uint16_t(object_action::name_list),0,{},false,true,0},
  {named_graph_matches[10],2,uint16_t(object_action::name_list),0,{},false,true,0},
  {named_graph_matches[11],2,uint16_t(object_action::name_list),0,{},false,true,0},
  {named_graph_matches[12],2,uint16_t(object_action::name_list),0,{},false,true,0},
  {named_graph_matches[13],2,uint16_t(object_action::name_list),0,{},false,true,0},
  {named_graph_matches[14],2,uint16_t(object_action::name_list),0,{},false,true,0},
  {named_graph_matches[15],2,uint16_t(object_action::name_list),0,{},false,true,0}
};
constexpr semantic_description named_graph_meaning{
  inputs,2,named_graph_clauses,16,command_key,ckit::fact_domain::semantic
};
constexpr predicate resident_kind[]{
  {0, 0, __UINT64_MAX__, merge_fragment_kind},
  {0, 15, __UINT64_MAX__, 3}
};
constexpr predicate resident_one_fragment[]{
  {0, 0, __UINT64_MAX__, merge_fragments_kind},
  {0, 15, __UINT64_MAX__, 3}
};
constexpr predicate resident_two_fragments[]{
  {0, 0, __UINT64_MAX__, merge_fragments_kind},
  {0, 15, __UINT64_MAX__, 4}
};
constexpr predicate resident_three_fragments[]{
  {0, 0, __UINT64_MAX__, merge_fragments_kind},
  {0, 15, __UINT64_MAX__, 5}
};
constexpr predicate resident_final_one_fragment[]{
  {0, 0, __UINT64_MAX__, merge_fragments_final_kind},
  {0, 15, __UINT64_MAX__, 3}
};
constexpr predicate resident_final_two_fragments[]{
  {0, 0, __UINT64_MAX__, merge_fragments_final_kind},
  {0, 15, __UINT64_MAX__, 4}
};
constexpr predicate resident_final_three_fragments[]{
  {0, 0, __UINT64_MAX__, merge_fragments_final_kind},
  {0, 15, __UINT64_MAX__, 5}
};
constexpr predicate resident_subdag[]{
  {0, 0, __UINT64_MAX__, merge_subdag_kind},
  {0, 15, __UINT64_MAX__, 3}
};
constexpr predicate resident_subdags_one[]{
  {0, 0, __UINT64_MAX__, merge_subdags_final_kind},
  {0, 15, __UINT64_MAX__, 3}
};
constexpr predicate resident_subdags_two[]{
  {0, 0, __UINT64_MAX__, merge_subdags_final_kind},
  {0, 15, __UINT64_MAX__, 4}
};
constexpr predicate resident_subdags_three[]{
  {0, 0, __UINT64_MAX__, merge_subdags_final_kind},
  {0, 15, __UINT64_MAX__, 5}
};
constexpr predicate resident_merger_begin[]{
  {0, 0, __UINT64_MAX__, merger_begin_kind}, {0, 15, __UINT64_MAX__, 2}
};
constexpr predicate resident_merger_stage[]{
  {0, 0, __UINT64_MAX__, merger_stage_kind}, {0, 15, __UINT64_MAX__, 2}
};
constexpr predicate resident_merger_publish[]{
  {0, 0, __UINT64_MAX__, merger_publish_kind}, {0, 15, __UINT64_MAX__, 2}
};
constexpr predicate resident_merger_retire[]{
  {0, 0, __UINT64_MAX__, merger_retire_kind}, {0, 15, __UINT64_MAX__, 1}
};
constexpr predicate resident_merger_prepared[]{
  {0, 0, __UINT64_MAX__, merger_publish_prepared_kind}, {0, 15, __UINT64_MAX__, 2}
};
constexpr predicate resident_merger_add[]{
  {0, 0, __UINT64_MAX__, merger_add_kind}, {0, 15, __UINT64_MAX__, 2}
};
constexpr predicate resident_merger_stage_fragment[]{
  {0, 0, __UINT64_MAX__, merger_stage_fragment_kind}, {0, 15, __UINT64_MAX__, 2}
};
constexpr predicate resident_sample_min_many[]{
  {0, 0, __UINT64_MAX__, sample_min_many_kind}, {0, 15, __UINT64_MAX__, 2},
  {0,record_objective_word,~uint64_t{1},0}
};
constexpr predicate resident_spr_min_many[]{
  {0, 0, __UINT64_MAX__, spr_min_many_kind}, {0, 15, __UINT64_MAX__, 2}
};
constexpr predicate resident_spr_min_best_many[]{
  {0, 0, __UINT64_MAX__, spr_min_best_many_kind}, {0, 15, __UINT64_MAX__, 2}
};
constexpr predicate resident_spr_min_descent_many[]{
  {0, 0, __UINT64_MAX__, spr_min_descent_many_kind}, {0, 15, __UINT64_MAX__, 2}
};
constexpr predicate resident_spr_min_feedback[]{
  {0, 0, __UINT64_MAX__, spr_min_feedback_kind}, {0, 15, __UINT64_MAX__, 2}
};
constexpr predicate resident_spr_min_collect[]{
  {0, 0, __UINT64_MAX__, spr_min_collect_kind}, {0, 15, __UINT64_MAX__, 2}
};
constexpr predicate resident_merger_collect[]{
  {0, 0, __UINT64_MAX__, merger_collect_kind}, {0, 15, __UINT64_MAX__, 1}
};
constexpr predicate resident_merger_collect_neutral[]{
  {0, 0, __UINT64_MAX__, merger_collect_neutral_kind}, {0, 15, __UINT64_MAX__, 1}
};
constexpr predicate resident_merger_walk_neutral[]{
  {0, 0, __UINT64_MAX__, merger_walk_neutral_kind}, {0, 15, __UINT64_MAX__, 1}
};
constexpr predicate resident_merger_collect_all[]{
  {0, 0, __UINT64_MAX__, merger_collect_all_kind},
  {0, 5, __UINT64_MAX__, 5}, {0, 15, __UINT64_MAX__, 1}
};
constexpr predicate resident_merger_collect_all_rounds[]{
  {0, 0, __UINT64_MAX__, merger_collect_all_rounds_kind},
  {0, 5, __UINT64_MAX__, 7}, {0, 15, __UINT64_MAX__, 1}
};
constexpr predicate resident_merger_trimmed[]{
  {0,0,__UINT64_MAX__,merger_publish_trimmed_kind},
  {0,5,__UINT64_MAX__,1},{0,15,__UINT64_MAX__,2},{0,record_objective_word,__UINT64_MAX__,0}
};
constexpr predicate resident_trim_max[]{
  {0,0,__UINT64_MAX__,merger_publish_trimmed_kind},
  {0,5,__UINT64_MAX__,0},{0,15,__UINT64_MAX__,2},{0,record_objective_word,__UINT64_MAX__,1}
};
constexpr predicate resident_sample_rf_min[]{
  {0,0,__UINT64_MAX__,sample_min_many_kind},{0,15,__UINT64_MAX__,3},
  {0,record_objective_word,__UINT64_MAX__,2},{0,rf_numeric_count_word,__UINT64_MAX__,3}
};
constexpr predicate resident_sample_rf_max[]{
  {0,0,__UINT64_MAX__,sample_min_many_kind},{0,15,__UINT64_MAX__,3},
  {0,record_objective_word,__UINT64_MAX__,3},{0,rf_numeric_count_word,__UINT64_MAX__,3}
};
constexpr predicate resident_trim_rf_min[]{
  {0,0,__UINT64_MAX__,merger_publish_trimmed_kind},{0,15,__UINT64_MAX__,3},
  {0,record_objective_word,__UINT64_MAX__,2},{0,rf_numeric_count_word,__UINT64_MAX__,0}
};
constexpr predicate resident_trim_rf_max[]{
  {0,0,__UINT64_MAX__,merger_publish_trimmed_kind},{0,15,__UINT64_MAX__,3},
  {0,record_objective_word,__UINT64_MAX__,3},{0,rf_numeric_count_word,__UINT64_MAX__,0}
};
constexpr predicate resident_diverse_default[]{
  {0,0,__UINT64_MAX__,sample_min_many_kind},{0,15,__UINT64_MAX__,2},
  {0,record_objective_word,__UINT64_MAX__,4},{0,5,__UINT64_MAX__,4}
};
constexpr predicate resident_diverse_keep[]{
  {0,0,__UINT64_MAX__,sample_min_many_kind},{0,15,__UINT64_MAX__,2},
  {0,record_objective_word,__UINT64_MAX__,4},{0,5,__UINT64_MAX__,5}
};
constexpr predicate resident_edge_penalties[]{
  {0,0,__UINT64_MAX__,merger_publish_trimmed_kind},{0,15,__UINT64_MAX__,1},
  {0,record_objective_word,__UINT64_MAX__,4},{0,5,__UINT64_MAX__,0}
};
constexpr predicate resident_penalty_graph[]{
  {0,0,__UINT64_MAX__,merger_publish_trimmed_kind},{0,15,__UINT64_MAX__,2},
  {0,record_objective_word,__UINT64_MAX__,5},{0,5,__UINT64_MAX__,0}
};
constexpr predicate resident_score_histogram[]{
  {0,0,__UINT64_MAX__,merger_publish_trimmed_kind},{0,15,__UINT64_MAX__,1},
  {0,record_objective_word,__UINT64_MAX__,6},{0,5,__UINT64_MAX__,2}
};
constexpr predicate resident_spr_checkpoint[]{
  {0,0,__UINT64_MAX__,merger_publish_trimmed_kind},{0,15,__UINT64_MAX__,2},
  {0,record_objective_word,__UINT64_MAX__,7},{0,5,__UINT64_MAX__,4}
};
constexpr predicate resident_spr_checkpoint_cached[]{
  {0,0,__UINT64_MAX__,merger_publish_trimmed_kind},{0,15,__UINT64_MAX__,2},
  {0,record_objective_word,__UINT64_MAX__,7},{0,5,__UINT64_MAX__,5}
};
constexpr predicate resident_spr_checkpoint_budget[]{
  {0,0,__UINT64_MAX__,merger_publish_trimmed_kind},{0,15,__UINT64_MAX__,2},
  {0,record_objective_word,__UINT64_MAX__,7},{0,5,__UINT64_MAX__,6}
};
constexpr predicate resident_spr_checkpoint_grouped[]{
  {0,0,__UINT64_MAX__,merger_publish_trimmed_kind},{0,15,__UINT64_MAX__,2},
  {0,record_objective_word,__UINT64_MAX__,8},{0,5,__UINT64_MAX__,6}
};
constexpr predicate resident_spr_checkpoint_grouped_budget[]{
  {0,0,__UINT64_MAX__,merger_publish_trimmed_kind},{0,15,__UINT64_MAX__,2},
  {0,record_objective_word,__UINT64_MAX__,8},{0,5,__UINT64_MAX__,7}
};
// Own syntax and the real immediate source predecessor must both be captured
// before the staging-only name/environment/literal leaf runs. This grammar, not that
// native leaf, selects command kind/arity/action and publishes its semantic
// output. The plural action preserves the capture-authored name count.
constexpr clause context_clauses[]{
  {resident_kind, 2, 0, 0, {}, false, true, 0},
  {resident_one_fragment, 2, 1, 0, {}, false, true, 0},
  {resident_two_fragments, 2, 1, 0, {}, false, true, 0},
  {resident_three_fragments, 2, 1, 0, {}, false, true, 0},
  {resident_final_one_fragment, 2, 2, 0, {}, false, true, 0},
  {resident_final_two_fragments, 2, 2, 0, {}, false, true, 0},
  {resident_final_three_fragments, 2, 2, 0, {}, false, true, 0},
  {resident_subdag, 2, 3, 0, {}, false, true, 0},
  {resident_subdags_one, 2, 4, 0, {}, false, true, 0},
  {resident_subdags_two, 2, 4, 0, {}, false, true, 0},
  {resident_subdags_three, 2, 4, 0, {}, false, true, 0}
};
constexpr clause builder_clauses[]{
  {resident_merger_begin, 2, 5, 0, {}, false, true, 0},
  {resident_merger_stage, 2, 6, 0, {}, false, true, 0},
  {resident_merger_publish, 2, 7, 0, {}, false, true, 0},
  {resident_merger_retire, 2, 8, 0, {}, false, true, 0},
  {resident_merger_prepared, 2, 9, 0, {}, false, true, 0},
  {resident_merger_add, 2, 10, 0, {}, false, true, 0},
  {resident_merger_stage_fragment, 2, 11, 0, {}, false, true, 0},
  {resident_sample_min_many, 3, 12, 0, {}, false, true, 0},
  {resident_spr_min_many, 2, 13, 0, {}, false, true, 0},
  {resident_spr_min_best_many, 2, 14, 0, {}, false, true, 0},
  {resident_spr_min_descent_many, 2, 15, 0, {}, false, true, 0},
  {resident_spr_min_feedback, 2, 16, 0, {}, false, true, 0},
  {resident_spr_min_collect, 2, 17, 0, {}, false, true, 0},
  {resident_merger_collect, 2, 18, 0, {}, false, true, 0},
  {resident_merger_collect_neutral, 2, 19, 0, {}, false, true, 0},
  {resident_merger_walk_neutral, 2, 20, 0, {}, false, true, 0}
};
constexpr clause all_collect_clauses[]{
  {resident_merger_collect_all, 3, 21, 0, {}, false, true, 0},
  {resident_merger_collect_all_rounds, 3, 22, 0, {}, false, true, 0},
  {resident_merger_trimmed,4,23,0,{},false,true,0},
  {resident_trim_max,4,24,0,{},false,true,0},
  {resident_sample_rf_min,4,25,0,{},false,true,0},
  {resident_sample_rf_max,4,25,0,{},false,true,0},
  {resident_trim_rf_min,4,26,0,{},false,true,0},
  {resident_trim_rf_max,4,26,0,{},false,true,0},
  {resident_diverse_default,4,27,0,{},false,true,0},
  {resident_diverse_keep,4,27,0,{},false,true,0},
  {resident_edge_penalties,4,28,0,{},false,true,0},
  {resident_penalty_graph,4,29,0,{},false,true,0},
  {resident_score_histogram,4,30,0,{},false,true,0},
  {resident_spr_checkpoint,4,31,0,{},false,true,0},
  {resident_spr_checkpoint_cached,4,31,0,{},false,true,0},
  {resident_spr_checkpoint_budget,4,31,0,{},false,true,0}
};
// All independently authored groups require the same own syntax and actual
// predecessor. Their exact kind predicates are disjoint; this is ordered
// consumer composition, not a flattened global-table validation mechanism.
constexpr clause grouped_checkpoint_clauses[]{
  {resident_spr_checkpoint_grouped,4,32,0,{},false,true,0},
  {resident_spr_checkpoint_grouped_budget,4,32,0,{},false,true,0}
};
constexpr semantic_description resident_groups[]{
  {inputs, 2, context_clauses, 11, command_key, ckit::fact_domain::semantic},
  {inputs, 2, builder_clauses, 16, command_key, ckit::fact_domain::semantic},
  {inputs, 2, all_collect_clauses, 16, command_key, ckit::fact_domain::semantic},
  {inputs, 2, grouped_checkpoint_clauses, 2, command_key, ckit::fact_domain::semantic}
};
constexpr binary_semantic_binding arithmetic[]{
  {1, uint16_t(arithmetic_action::add)},
  {2, uint16_t(arithmetic_action::subtract)},
  {3, uint16_t(arithmetic_action::multiply)}
};
constexpr binary_semantic_description numeric_arithmetic{arithmetic, 3};
constexpr predicate numeric_operand_routes[][2]{
  {{0,1,~uint64_t{0},uint64_t(operand_phase::primary)},{0,0,1,1}},
  {{0,1,~uint64_t{0},uint64_t(operand_phase::primary)},{0,0,2,2}},
  {{0,1,~uint64_t{0},uint64_t(operand_phase::primary)},{0,0,4,4}}
};
constexpr clause numeric_operand_rules[]{
  {numeric_operand_routes[0],2,0},{numeric_operand_routes[1],2,1},
  {numeric_operand_routes[2],2,2}
};
constexpr operand_binding numeric_operand_bindings[]{
  {operand_phase::primary,1,operand_form::atom,no_native,uint16_t(numeric_leaf_action::integer)},
  {operand_phase::primary,2,operand_form::atom,no_native,uint16_t(numeric_leaf_action::name)},
  {operand_phase::primary,3,operand_form::group,no_native,no_native,&numeric_closing_syntax}
};
constexpr operand_semantic_description numeric_operand_meanings{
  numeric_operand_rules,3,numeric_operand_bindings,3
};
}

ckit::grammar::semantic_description const& constant_semantics() noexcept {
  return declaration;
}

argument_action argument_boundary_semantics(uint32_t component, bool nested) noexcept {
  for (const auto& rule : boundary_rules)
    if (uint32_t(rule.component) == component && rule.nested == nested) return rule.action;
  return argument_action::reject;
}

remaining_policy remaining_command_policy(uint16_t action) noexcept {
  return action < sizeof(remaining_policies)/sizeof(*remaining_policies) ? remaining_policies[action] : remaining_policy{};
}

remaining_constraint remaining_numeric_constraint(uint16_t action, size_t number) noexcept {
  for (const auto& rule : remaining_numeric_rules)
    if (uint16_t(rule.action) == action && rule.number == number) return rule.constraint;
  return {};
}

const ckit::grammar::semantic_description& optimize_command_semantics() noexcept { return optimize_meaning; }
const ckit::grammar::semantic_description& optimize_random_command_semantics() noexcept { return optimize_random_meaning; }
const ckit::grammar::semantic_description& optimize_random_begin_command_semantics() noexcept { return optimize_random_begin_meaning; }
optimize_number_rule optimize_random_begin_numeric_rule(size_t number) noexcept {
  if (number==5) return {11,1,__UINT64_MAX__,"TOTAL must be positive"};
  if (number==6) return {12,0,__UINT64_MAX__,nullptr};
  return optimize_random_numeric_rule(number);
}
optimize_number_rule optimize_random_numeric_rule(size_t number) noexcept {
  return number<9 ? optimize_random_numbers[number] : optimize_number_rule{};
}
const ckit::grammar::semantic_description& optimize_session_command_semantics() noexcept { return optimize_session_meaning; }
const ckit::grammar::semantic_description& optimize_drift_command_semantics() noexcept { return optimize_drift_meaning; }
optimize_number_rule optimize_drift_numeric_rule(size_t number,optimize_drift_emission emission) noexcept {
  if (!number && emission==optimize_drift_emission::checkpoints) return optimize_checkpoint_steps;
  return number<6 ? optimize_drift_numbers[number] : optimize_number_rule{};
}
optimize_number_rule optimize_drift_fanout_numeric_rule(size_t number) noexcept {
  return number<5 ? optimize_drift_fanout_numbers[number] : optimize_number_rule{};
}

optimize_number_rule optimize_session_numeric_rule(size_t number) noexcept {
  return number<10 ? optimize_session_numbers[number] : optimize_number_rule{};
}
optimize_number_rule optimize_session_count_numeric_rule() noexcept {
  return optimize_session_count_number;
}
optimize_number_rule optimize_session_k_numeric_rule() noexcept {
  return optimize_session_k_number;
}
const ckit::grammar::semantic_description& prepared_subdags_command_semantics() noexcept {
  return prepared_subdags_meaning;
}
optimize_number_rule optimize_numeric_rule(size_t number,optimize_move_policy policy) noexcept {
  if (number==9 && policy==optimize_move_policy::all_profitable) return optimize_all_k;
  return number<10 ? optimize_numbers[number] : optimize_number_rule{};
}
optimize_number_rule optimize_execution_numeric_rule(size_t number) noexcept {
  static constexpr optimize_number_rule rules[]{
    {1,1,64,"SCAN must be 1..64"}, {2,1,4,"B must be 1..4"},
    {3,0,__UINT64_MAX__,"WORK exceeds uint64"}, {4,0,__UINT64_MAX__,"OUTPUT exceeds uint64"}
  };
  return number<4 ? rules[number] : optimize_number_rule{};
}
optimize_number_rule optimize_scoring_numeric_rule(size_t number) noexcept {
  static constexpr optimize_number_rule rules[]{
    {1,0,uint64_t(__INT32_MAX__),"PC must be 0..2147483647"},
    {2,0,uint64_t(__INT32_MAX__),"NC must be 0..2147483647"},
    {3,0,__UINT64_MAX__,"QUERY exceeds uint64"}
  };
  return number<3 ? rules[number] : optimize_number_rule{};
}
optimize_number_rule optimize_routing_numeric_rule(size_t number) noexcept {
  static constexpr optimize_number_rule rules[]{
    {8,0,__UINT64_MAX__,"SWITCH_AFTER exceeds uint64"},
    {9,0,1,"REFRESH must be 0 or 1"}
  };
  return number<2 ? rules[number] : optimize_number_rule{};
}
ckit::grammar::semantic_description const& remaining_command_semantics() noexcept { return remaining_meaning; }

ckit::grammar::semantic_description const& expression_command_semantics() noexcept {
  return expression_meaning;
}
expression_policy expression_command_policy(expression_action action) noexcept {
  const auto index=size_t(action);return index<sizeof(expression_policies)/sizeof(*expression_policies)?expression_policies[index]:expression_policy{};
}
ckit::grammar::semantic_description const& rs_context_semantics() noexcept {return rs_context_meaning;}
ckit::grammar::semantic_description const& plateau_command_semantics() noexcept {return plateau_meaning;}
ckit::grammar::semantic_description const& rs_spr_session_semantics() noexcept {return rs_spr_session_meaning;}
ckit::grammar::semantic_description const& rs_local_spr_session_semantics() noexcept {return local_search_session_meaning;}
ckit::grammar::semantic_description const& rs_local_spr_file_semantics() noexcept {return local_search_file_meaning;}
ckit::grammar::semantic_description const& rs_chart_parallel_semantics() noexcept {return rs_chart_parallel_meaning;}
bool conditional_chart_query(object_query q) noexcept {
  return q>=object_query::rs_conditional_chart_builder_begin&&q<=object_query::rs_conditional_chart_accumulation_restore;
}
conditional_chart_policy conditional_chart_command_policy(object_query q) noexcept {
  return conditional_chart_query(q)?conditional_policies[size_t(q)-size_t(object_query::rs_conditional_chart_builder_begin)]:conditional_chart_policy{};
}
ckit::grammar::semantic_description const& conditional_chart_semantics(object_query q) noexcept {
  return q>=object_query::rs_conditional_chart_accumulation_begin?conditional_accumulation_meaning:conditional_meaning;
}

ckit::grammar::semantic_description const& rs_chart_builder_semantics() noexcept {return builder_meaning;}
ckit::grammar::semantic_description const& rs_chart_builder_file_semantics() noexcept {return builder_file_meaning;}
const char* rs_chart_builder_numbers_error(object_query query,const uint64_t* numbers,size_t count) noexcept {
  if(query!=object_query::rs_chart_builder_begin)return nullptr;
  if(!numbers||count!=2)return "invalid RS chart builder numeric grammar binding";
  if(!numbers[0]||!numbers[1])return "RS chart builder leaf counts must be positive";
  return numbers[0]>numbers[1]?"RS chart builder minimum leaves exceeds maximum":nullptr;
}

const char* rs_chart_parallel_number_error(object_query query,size_t source_order,uint64_t value) noexcept {
  struct worker_rule {object_query query;size_t source_order;const char* error;};
  static constexpr worker_rule rules[]{
    {object_query::rs_chart_begin_parallel,4,"RS chart workers must be in 1..64"},
    {object_query::rs_chart_advance_parallel,1,"RS chart workers must be in 1..64"},
    {object_query::rs_spr_advance_parallel,1,"RS SPR workers must be in 1..64"},
    {object_query::rs_descent_advance_parallel,1,"RS SPR workers must be in 1..64"}
  };
  for(const auto& rule:rules)
    if(query==rule.query&&source_order==rule.source_order&&(!value||value>64))
      return rule.error;
  return nullptr;
}
ckit::grammar::semantic_description const& rs_spr_file_semantics() noexcept {return rs_spr_file_meaning;}
ckit::grammar::semantic_description const& rs_part_bank_semantics() noexcept {return rs_part_bank_meaning;}
ckit::grammar::semantic_description const& rs_part_bank_triple_semantics() noexcept {return rs_part_bank_triple_meaning;}
ckit::grammar::semantic_description const& rs_sampled_round_semantics() noexcept {return rs_sampled_round_meaning;}
ckit::grammar::semantic_description const& rs_sampled_search_semantics() noexcept {return rs_sampled_search_meaning;}
ckit::grammar::semantic_description const& rs_sampled_search_continue_semantics() noexcept {return rs_sampled_search_continue_meaning;}
ckit::grammar::semantic_description const& rs_locus_spr_semantics() noexcept {return rs_locus_spr_meaning;}
ckit::grammar::semantic_description const& rs_locus_search_semantics() noexcept {return rs_locus_search_meaning;}
ckit::grammar::semantic_description const& rs_locus_trajectory_semantics() noexcept {return rs_locus_trajectory_meaning;}
ckit::grammar::semantic_description const& rs_locus_trajectory_whole_semantics() noexcept {return rs_locus_trajectory_whole_meaning;}
const ckit::grammar::semantic_description& local_domain_semantics() noexcept {return local_domain_meaning;}
const ckit::grammar::semantic_description& local_refinement_semantics() noexcept {return local_refinement_meaning;}
const ckit::grammar::semantic_description& local_continued_semantics() noexcept {return local_continued_meaning;}
const ckit::grammar::semantic_description& local_enrichment_semantics() noexcept {return local_enrichment_meaning;}
const ckit::grammar::semantic_description& local_session_semantics() noexcept {return local_session_meaning;}
const ckit::grammar::semantic_description& local_carve_semantics() noexcept {return local_carve_meaning;}
const ckit::grammar::semantic_description& local_induced_semantics() noexcept {return local_induced_meaning;}
const ckit::grammar::semantic_description& local_induced_optimize_semantics() noexcept {return local_induced_optimize_meaning;}
const ckit::grammar::semantic_description& local_experiment_semantics() noexcept {return local_experiment_meaning;}
const char* local_domain_number_error(object_query query,size_t source_order,uint64_t value) noexcept {
  constexpr uint64_t maximum_work=600000000000ULL;
  if(query==object_query::rs_local_domain_induced_optimize){
    if(source_order==0&&!value)return "RS induced optimization REV must be positive";
    if(source_order==2&&(!value||value>maximum_work))return "RS induced optimization WORK must be1..600000000000";
    if(source_order==3&&(!value||value==__UINT64_MAX__))return "RS induced optimization PREFIXES must be positive finite";
    return nullptr;
  }
  if(query==object_query::rs_local_domain_induced){
    if(source_order==0&&!value)return "RS induced restriction REV must be positive";
    if(source_order==1&&(!value||value>maximum_work))return "RS induced restriction WORK must be1..600000000000";
    return nullptr;
  }
  if(query==object_query::rs_local_domain_carve){
    if(source_order==0&&value>2)return "RS carve NORM must be0..2";
    if((source_order==1||source_order==2)&&!value)return "RS carve MIN and MAX must be positive";
    if((source_order==4||source_order==5)&&(!value||value>maximum_work))return "RS carve W_LIMIT and P_LIMIT must be1..600000000000";
    if(source_order==6&&(!value||value==__UINT64_MAX__))return "RS carve J_LIMIT must be positive finite";
    return nullptr;
  }
  if(local_preparation_query(query)){
    if(source_order==0&&!value)return "RS local preparation REV must be positive";
    if(source_order==2&&(!value||value>512))return "RS local preparation NEIGHBORHOODS must be1..512";
    if(source_order==3&&value>128)return "RS local preparation SPR_SCANS must be0..128";
    if(source_order==4&&(!value||value>16))return "RS local preparation RETAIN must be1..16";
    if(source_order==5&&(!value||value>maximum_work))return "RS local preparation WORK must be1..600000000000";
  }else if(query==object_query::rs_local_domain_continue){
    constexpr auto ceiling=rs_local_contributor_detail::continued_trial_ceiling;
    if(source_order==0&&!value)return "RS continuation REV must be positive";
    if(source_order==1&&!value)return "RS continuation QUERY must be positive";
    if((source_order==2||source_order==3)&&value>ceiling)
      return "RS continuation JOINT/OLD_CAP exceeds50689280";
    if(source_order==4&&(!value||value>ceiling))return "RS continuation NEW_CAP must be1..50689280";
    if(source_order==5&&(!value||value>maximum_work))return "RS continuation WORK must be1..600000000000";
  }else if(query==object_query::rs_local_refine_next){
    if(source_order==0&&!value)return "RS local prepared refinement REV must be positive";
    if(source_order==1&&(!value||value>512))return "RS local prepared refinement NEIGHBORHOODS must be1..512";
    if(source_order==2&&(!value||value>maximum_work))return "RS local prepared refinement WORK must be1..600000000000";
  }else if(query==object_query::rs_local_refine_next_cuts){
    if(source_order==0&&!value)return "RS local prepared refinement REV must be positive";
    if(source_order==1&&(!value||value>512))return "RS local prepared refinement NEIGHBORHOODS must be1..512";
    if(source_order==2&&(!value||value>100000))return "RS local prepared refinement CUTS must be1..100000";
    if(source_order==3&&(!value||value>maximum_work))return "RS local prepared refinement WORK must be1..600000000000";
  }else if(query==object_query::rs_local_refine_publish){
    if(source_order==0&&!value)return "RS local prepared publication REV must be positive";
    if(source_order==1&&(!value||value>maximum_work))return "RS local prepared publication WORK must be1..600000000000";
  }else if(query==object_query::rs_local_domain_session_begin||query==object_query::rs_local_domain_line_begin){
    if(source_order==0&&!value)return "RS session REV must be positive";
    if(source_order==1&&(!value||value>maximum_work))return "RS session WORK must be1..600000000000";
    if(source_order==2&&(!value||value==__UINT64_MAX__))return "RS session TRIALS must be positive finite";
    if(source_order==3&&(!value||value>4))return "RS session ROUNDS must be1..4";
    if(source_order==4&&(!value||value>4096))return "RS session QUANTA must be1..4096";
    if(source_order==6&&value>7)return "RS session TIERS must be0..7";
  }else if(query==object_query::rs_local_domain_session_advance){
    if(value==__UINT64_MAX__)return "RS session STEPS must be zero or positive finite";
  }else if(query==object_query::rs_local_domain_fork){
    if(source_order==0&&(!value||value>maximum_work))return "RS local fork ADDED_W must be 1..600000000000";
    if(source_order==1&&value>12672320)return "RS local fork INHERITED_TRIALS exceeds12672320";
    if(source_order>=2&&value>maximum_work)return "RS local fork EXTRA_W/P exceeds600000000000";
  }else if(query==object_query::rs_local_domain_enrich||query==object_query::rs_local_domain_enrich_part){
    if(source_order==0&&!value)return "RS enrichment REV must be positive";
    if((source_order==2||source_order==3)&&!value)return "RS enrichment RADIUS/CAP must be positive";
    if((source_order==4||source_order==5)&&value>128)return "RS enrichment quota exceeds128";
    if(source_order==6&&(!value||value>maximum_work))return "RS enrichment WORK must be1..600000000000";
  }else if(query==object_query::rs_local_domain_enrich_begin){
    if(source_order==0&&!value)return "RS enrichment REV must be positive";
    if(source_order==1&&(!value||value>maximum_work))return "RS enrichment WORK must be1..600000000000";
  }else if(query==object_query::rs_local_domain_enrich_end){
    if(source_order==0&&!value)return "RS enrichment REV must be positive";
  }else if(query==object_query::rs_local_domain_sweep){
    if(source_order==0&&!value)return "RS one-away sweep REV must be positive";
    if(source_order==1&&!value)return "RS one-away sweep POOL must be positive";
    if(source_order==2&&!value)return "RS one-away sweep SWEEPS must be positive";
    if(source_order==3&&(!value||value>maximum_work))return "RS one-away sweep WORK must be1..600000000000";
  }else if(query==object_query::rs_local_domain_optimize){
    if(source_order==0&&!value)return "RS part optimization REV must be positive";
    if(source_order==1&&(!value||value>8))return "RS part optimization STARTS must be1..8";
    if(source_order==2&&value>64)return "RS part optimization DEPTH must be0..64";
    if(source_order==3&&(!value||value>4096))return "RS part optimization QUANTA must be1..4096";
    if(source_order==4&&(!value||value>100000))return "RS part optimization CUTS must be1..100000";
    if(source_order==5&&!value)return "RS part optimization POOL must be positive";
    if(source_order==6&&(!value||value>maximum_work))return "RS part optimization WORK must be1..600000000000";
  }else if(query==object_query::rs_local_domain_split){
    if(source_order==0&&!value)return "RS part diagnostic REV must be positive";
    if(source_order==1&&(!value||value>maximum_work))return "RS part diagnostic WORK must be1..600000000000";
  }else if(query==object_query::rs_local_domain_refine){
    if(source_order==0&&!value)return "RS local refinement EXPECTED_REVISION must be positive";
    if(source_order==2&&(!value||value>64))return "RS local refinement NEIGHBORHOODS must be1..64";
    if(source_order==3&&value>3)return "RS local refinement SPR_ESCAPES must be0..3";
    if(source_order==4&&(!value||value>maximum_work))return "RS local refinement WORK must be1..600000000000";
  }
  if(query==object_query::rs_local_domain_large_experiment||query==object_query::rs_local_domain_large_experiment_from_fold||
      local_scaffold_query(query)){
    constexpr uint64_t maximum_large=2000000000000ULL;
    if(source_order==2&&(!value||value>16))return "RS large experiment LOCI must be1..16";
    if((source_order==3||source_order==4)&&(!value||value>maximum_large))return "RS large experiment W/P_LIMIT must be1..2000000000000";
    if((source_order==5||source_order==6)&&value>maximum_large)return "RS large experiment W/P_SPENT exceeds2000000000000";
  }else if(query==object_query::rs_local_domain_experiment){
    if(source_order==2&&(!value||value>16))return "RS local experiment LOCI must be 1..16";
    if((source_order==3||source_order==4)&&(!value||value>maximum_work))return "RS local experiment W/P_LIMIT must be 1..600000000000";
    if((source_order==5||source_order==6)&&value>maximum_work)return "RS local experiment W/P_SPENT exceeds600000000000";
  }else if(query==object_query::rs_local_domain_begin){
    struct rule {size_t order;uint64_t minimum,maximum;const char* message;};
    static constexpr rule rules[]{
      {1,1,16,"RS local domain LOCI must be 1..16"},
      {2,1,10,"RS local domain STARTS must be 1..10"},
      {3,1,maximum_work,"RS local domain W_LIMIT must be 1..600000000000"},
      {4,1,maximum_work,"RS local domain P_LIMIT must be 1..600000000000"},
      {5,0,maximum_work,"RS local domain W_SPENT exceeds600000000000"},
      {6,0,maximum_work,"RS local domain P_SPENT exceeds600000000000"}
    };
    for(const auto& rule:rules)if(source_order==rule.order&&(value<rule.minimum||value>rule.maximum))return rule.message;
  }else if(query==object_query::rs_local_domain_advance&&source_order==0&&(!value||value>16))
    return "RS local domain advance LOCI must be 1..16";
  else if(query==object_query::rs_local_domain_restore&&source_order==0&&value>maximum_work)
    return "RS local domain restore EXTRA_P exceeds600000000000";
  else if(query==object_query::rs_local_domain_query){
    if(source_order==0&&!value)return "RS local domain query EXPECTED_REVISION must be positive";
    if(source_order==1&&(!value||value>maximum_work))return "RS local domain query WORK must be 1..600000000000";
  }
  return nullptr;
}
const char* local_domain_numbers_error(object_query query,const uint64_t* numbers,size_t count) noexcept {
  if(!local_domain_query(query))return "invalid RS local domain query";
  const auto policy=local_domain_command_policy(query);
  if(count!=policy.numbers||(count&&!numbers))return "invalid RS local domain numeric grammar binding";
  for(size_t i=0;i<count;++i)if(const auto* problem=local_domain_number_error(query,i,numbers[i]))return problem;
  if(query==object_query::rs_local_domain_carve&&numbers[1]>numbers[2])return "RS carve MIN must not exceed MAX";
  if(query==object_query::rs_local_domain_continue){
    if(numbers[2]!=numbers[3])return "RS continuation JOINT must equal exhausted OLD_CAP";
    if(numbers[4]<=numbers[3])return "RS continuation NEW_CAP must exceed OLD_CAP";
  }
  if((query==object_query::rs_local_domain_enrich||query==object_query::rs_local_domain_enrich_part)&&(!numbers[4]&&!numbers[5]))
    return "RS enrichment needs a positive NEUTRAL or IMPROVING quota";
  if((query==object_query::rs_local_domain_enrich||query==object_query::rs_local_domain_enrich_part)&&numbers[4]+numbers[5]>128)
    return "RS enrichment combined quotas exceed the authored cumulative retention128";
  if(query==object_query::rs_local_domain_optimize&&numbers[1]>1&&!numbers[2])
    return "RS part optimization multiple STARTS require DEPTH1..64";
  if(query==object_query::rs_local_domain_optimize&&numbers[1]==1&&numbers[2]!=0)
    return "RS part optimization STARTS1 requires DEPTH0";
  if(query==object_query::rs_local_domain_begin||local_experiment_query(query)){
    if(numbers[5]>numbers[3])return "RS local domain W_SPENT exceeds W_LIMIT";
    if(numbers[6]>numbers[4])return "RS local domain P_SPENT exceeds P_LIMIT";
  }
  return nullptr;
}
const char* rs_locus_trajectory_whole_number_error(size_t source_order,uint64_t value) noexcept {
  struct rule {size_t source_order;uint64_t minimum,maximum;const char* message;};
  static constexpr rule rules[]{
    {1,3,__UINT64_MAX__,"RS whole-locus MIN must be at least3"},
    {2,3,__UINT64_MAX__,"RS whole-locus MAX must be at least3"},
    {3,1,16,"RS whole-locus LOCI must be 1..16"},
    {4,1,16,"RS whole-locus STARTS must be 1..16"},
    {5,1,__UINT64_MAX__,"RS whole-locus WORK must be positive"}
  };
  for(const auto& entry:rules)
    if(source_order==entry.source_order&&(value<entry.minimum||value>entry.maximum))return entry.message;
  return nullptr;
}
const char* rs_locus_trajectory_number_error(size_t source_order,uint64_t value) noexcept {
  struct rule {size_t source_order;uint64_t minimum,maximum;const char* message;};
  static constexpr rule rules[]{
    {1,1,16,"RS locus trajectory LOCI must be 1..16"},
    {2,1,16,"RS locus trajectory STARTS must be 1..16"},
    {3,1,64,"RS locus trajectory WORKERS must be 1..64"}
  };
  for(const auto& entry:rules)
    if(source_order==entry.source_order&&(value<entry.minimum||value>entry.maximum))return entry.message;
  return nullptr;
}
const char* rs_locus_search_number_error(size_t source_order,uint64_t value) noexcept {
  struct rule {size_t source_order;uint64_t minimum,maximum;const char* message;};
  static constexpr rule rules[]{
    {0,1,__UINT64_MAX__,"RS local search anchor leaves must be positive"},
    {1,0,1,"RS local search slot must be 0 or 1"},
    {3,1,16,"RS local search starts must be 1..16"},
    {4,1,64,"RS local search WORKERS must be 1..64"}
  };
  for(const auto& entry:rules)
    if(source_order==entry.source_order&&(value<entry.minimum||value>entry.maximum))return entry.message;
  return nullptr;
}
const char* rs_locus_spr_number_error(size_t source_order,uint64_t value) noexcept {
  struct rule {size_t source_order;uint64_t minimum,maximum;const char* message;};
  static constexpr rule rules[]{
    {1,1,__UINT64_MAX__,"RS local SPR anchor leaves must be positive"},
    {2,0,1,"RS local SPR slot must be 0 or 1"},
    {4,1,64,"RS local SPR WORKERS must be 1..64"}
  };
  for(const auto& entry:rules)
    if(source_order==entry.source_order&&(value<entry.minimum||value>entry.maximum))return entry.message;
  return nullptr;
}
ckit::grammar::semantic_description const& rs_search_file_semantics() noexcept {return rs_search_file_meaning;}
ckit::grammar::semantic_description const& rs_scaffold_semantics() noexcept {return rs_scaffold_meaning;}
ckit::grammar::semantic_description const& rs_scaffold_optimize_semantics() noexcept {return rs_scaffold_optimize_meaning;}
ckit::grammar::semantic_description const& rs_scaffold_optimize_bnb_semantics() noexcept {return rs_scaffold_optimize_bnb_meaning;}
ckit::grammar::semantic_description const& rs_chart_semantics() noexcept {return rs_chart_meaning;}
ckit::grammar::semantic_description const& rs_chart_prefix_semantics() noexcept {return rs_chart_prefix_meaning;}
ckit::grammar::semantic_description const& rs_chart_fanout_semantics() noexcept {return rs_chart_fanout_meaning;}
ckit::grammar::semantic_description const& rs_chart_optimize_semantics() noexcept {return rs_chart_optimize_meaning;}
ckit::grammar::semantic_description const& rs_part_bank_chart_add_semantics() noexcept {return rs_part_bank_chart_add_meaning;}
ckit::grammar::semantic_description const& rs_part_bank_accumulate_semantics() noexcept {return rs_part_bank_accumulate_meaning;}
ckit::grammar::semantic_description const& rs_part_bank_preserving_semantics() noexcept {return rs_part_bank_preserving_meaning;}
ckit::grammar::semantic_description const& rs_part_bank_stream_begin_semantics() noexcept {return rs_part_bank_stream_begin_meaning;}
ckit::grammar::semantic_description const& rs_part_bank_stream_next_semantics() noexcept {return rs_part_bank_stream_next_meaning;}
ckit::grammar::semantic_description const& rs_part_bank_stream_status_semantics() noexcept {return rs_part_bank_stream_status_meaning;}

ckit::grammar::semantic_description const& budgeted_command_semantics() noexcept {
  return budgeted_meaning;
}

ckit::grammar::semantic_description const& budgeted_command_semantics(uint64_t kind) noexcept {
  return kind == merger_walk_budgeted_kind ? budgeted_meaning
       : kind == merger_walk_checkpoints_kind ? checkpoints_meaning
       : kind == merger_walk_fanout_kind ? fanout_meaning
       : kind == merger_walk_checkpoints_fanout_kind ? checkpoints_fanout_meaning
       : kind == merger_walk_weighted_kind ? weighted_meaning : no_nested_walk_meaning;
}

budgeted_number_rule budgeted_numeric_rule(size_t number) noexcept {
  if (number < 6) return budgeted_outer_rules[number];
  return number < 9 ? budgeted_inner_rules[number-6] : budgeted_number_rule{};
}
budgeted_number_rule budgeted_numeric_rule(uint64_t kind, size_t number) noexcept {
  if (kind == merger_walk_checkpoints_kind) {
    if (number < 6) return budgeted_outer_rules[number];
    return number < 9 ? checkpoint_inner_rules[number-6] : budgeted_number_rule{};
  }
  if (kind == merger_walk_weighted_kind) {
    if (number < 6) return budgeted_outer_rules[number];
    return number < 11 ? weighted_inner_rules[number-6] : budgeted_number_rule{};
  }
  if (kind != merger_walk_fanout_kind && kind != merger_walk_checkpoints_fanout_kind)
    return budgeted_numeric_rule(number);
  if (number < 6) return budgeted_outer_rules[number];
  if (kind == merger_walk_checkpoints_fanout_kind)
    return number < 10 ? checkpoint_fanout_inner_rules[number-6] : budgeted_number_rule{};
  return number < 10 ? fanout_inner_rules[number-6] : budgeted_number_rule{};
}

ckit::grammar::semantic_description const& object_command_semantics() noexcept {
  return object_meaning;
}
ckit::grammar::semantic_description const& rs_command_semantics() noexcept {return rs_meaning;}
ckit::grammar::semantic_description const& rs_score_work_semantics() noexcept {return score_work_meaning;}
ckit::grammar::semantic_description const& rs_part_bank_file_semantics() noexcept {return rs_part_bank_file_meaning;}
ckit::grammar::semantic_description const& rs_part_bank_checkpoint_work_semantics() noexcept {return bank_checkpoint_work_meaning;}
ckit::grammar::semantic_description const& text_import_semantics() noexcept {return import_meaning;}

ckit::grammar::semantic_description const& control_command_semantics() noexcept {
  return control_meaning;
}

ckit::grammar::semantic_description const& name_list_command_semantics() noexcept {
  return named_graph_meaning;
}

ckit::grammar::status apply_resident_command_semantics(
    ckit::grammar::semantic_bindings const& bindings, ckit::context& context,
    ckit::delta& output) noexcept {
  for (auto const& group : resident_groups) {
    const auto outcome = ckit::grammar::apply(group, bindings, context, output);
    if (outcome != ckit::grammar::status::no_match) return outcome;
  }
  return ckit::grammar::status::no_match;
}

ckit::grammar::binary_semantic_description const& numeric_semantics() noexcept {
  return numeric_arithmetic;
}
ckit::grammar::operand_semantic_description const& numeric_operand_semantics() noexcept {
  return numeric_operand_meanings;
}

} // namespace ogi_phylo::larch3::grammar_detail
