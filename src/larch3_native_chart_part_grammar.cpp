#include "larch3_native_chart_part_grammar.hpp"

namespace ogi_phylo::larch3::grammar_detail {
namespace {
using namespace ckit::grammar;
constexpr uint64_t candidates=uint64_t{1}<<(stats_kind-1);
constexpr atom plan_keyword{atom_kind::literal,{"chart_part_plan",sizeof("chart_part_plan")-1}};
constexpr atom extract_keyword{atom_kind::literal,{"chart_part_extract",sizeof("chart_part_extract")-1}};
constexpr atom summary_keyword{atom_kind::literal,{"chart_part_summary",sizeof("chart_part_summary")-1}};
constexpr atom opening{atom_kind::literal,{"(",1}},comma{atom_kind::literal,{",",1}},closing{atom_kind::literal,{")",1}};
constexpr atom n0{atom_kind::native_terminal,{},{},0,0},n1{atom_kind::native_terminal,{},{},0,1};
constexpr atom a1{atom_kind::native_terminal,{},{},1,1},a2{atom_kind::native_terminal,{},{},1,2};
constexpr atom a3{atom_kind::native_terminal,{},{},1,3};
constexpr atom plan_shape[]{plan_keyword,opening,n0,comma,a1,comma,a2,comma,a3,closing};
constexpr atom extract_shape[]{extract_keyword,opening,n0,comma,n1,comma,a2,closing};
constexpr atom summary_shape[]{summary_keyword,opening,n0,comma,n1,closing};
constexpr production prefixes[]{{1,0,&plan_keyword,1},{2,0,&extract_keyword,1},{3,0,&summary_keyword,1}};
constexpr production commands[]{
  {1,candidates,plan_shape,sizeof(plan_shape)/sizeof(*plan_shape)},
  {2,candidates,extract_shape,sizeof(extract_shape)/sizeof(*extract_shape)},
  {3,candidates,summary_shape,sizeof(summary_shape)/sizeof(*summary_shape)}
};
constexpr syntax_description keywords{prefixes,3,false},syntax{commands,3,true};
static_assert(4<=max_captures&&sizeof(plan_shape)/sizeof(*plan_shape)<=max_atoms);
struct lexical_input {
  ckit::context* context{};size_t begin{},end{};
  size_t raw(size_t ordinal) const noexcept {
    size_t meaningful{};
    for(size_t i=begin;i<end;++i){if(context->token_at(i).kind==ckit::token_kind::newline)continue;
      if(meaningful++==ordinal)return i;}
    return end;
  }
};
token_view lexical_token(const void* opaque,size_t ordinal) noexcept {
  const auto& in=*static_cast<const lexical_input*>(opaque);
  const auto t=in.context->token_at(in.raw(ordinal));return {t.kind,in.context->text(t)};
}
struct argument_input {
  ckit::context* context{};const original_arguments* arguments{};size_t first{},opening{},closing{};
  size_t count() const noexcept {return arguments->count?2*arguments->count+2:3;}
  size_t raw(size_t ordinal) const noexcept {
    if(!ordinal)return first;if(ordinal==1)return opening;if(ordinal+1==count())return closing;
    return ordinal%2?arguments->separators[(ordinal-3)/2]:arguments->ranges[(ordinal-2)/2].begin;
  }
};
token_view argument_token(const void* opaque,size_t ordinal) noexcept {
  const auto& in=*static_cast<const argument_input*>(opaque);
  const auto t=in.context->token_at(in.raw(ordinal));return {t.kind,in.context->text(t)};
}
bool argument_role(const void* opaque,uint16_t terminal,const token_stream& stream,size_t ordinal) noexcept {
  const auto& in=*static_cast<const argument_input*>(opaque);
  if(ordinal<2||ordinal+1>=stream.count||ordinal%2)return false;
  const auto& r=in.arguments->ranges[(ordinal-2)/2];
  if(!r.present||r.begin>=r.end)return false;
  return terminal==1||(terminal==0&&r.end==r.begin+1&&in.context->token_at(r.begin).kind==ckit::token_kind::identifier);
}
constexpr requirement inputs[]{{syntax_key,false},{command_key,true}};
constexpr predicate matches[][4]{
  {{0,0,__UINT64_MAX__,stats_kind},{0,object_query_word,__UINT64_MAX__,uint64_t(object_query::chart_part_plan)},
   {0,5,__UINT64_MAX__,3},{0,15,__UINT64_MAX__,0}},
  {{0,0,__UINT64_MAX__,stats_kind},{0,object_query_word,__UINT64_MAX__,uint64_t(object_query::chart_part_extract)},
   {0,5,__UINT64_MAX__,1},{0,15,__UINT64_MAX__,0}},
  {{0,0,__UINT64_MAX__,stats_kind},{0,object_query_word,__UINT64_MAX__,uint64_t(object_query::chart_part_summary)},
   {0,5,__UINT64_MAX__,0},{0,15,__UINT64_MAX__,0}}
};
constexpr clause clauses[]{
  {matches[0],4,uint16_t(expression_action::one_name),0,{},false,true,0},
  {matches[1],4,uint16_t(expression_action::plain_names),0,{},false,true,0},
  {matches[2],4,uint16_t(expression_action::bank_two_names),0,{},false,true,0}
};
constexpr semantic_description meaning{inputs,2,clauses,3,command_key,ckit::fact_domain::semantic};
}
bool native_chart_part_query(object_query q) noexcept {
  return q==object_query::chart_part_plan||q==object_query::chart_part_extract||q==object_query::chart_part_summary;
}
uint8_t native_chart_part_command_names(object_query q) noexcept {
  return q==object_query::chart_part_plan?1:native_chart_part_query(q)?2:0;
}
uint8_t native_chart_part_command_numbers(object_query q) noexcept {
  return q==object_query::chart_part_plan?3:q==object_query::chart_part_extract?1:0;
}
const char* native_chart_part_command_name(object_query q) noexcept {
  switch(q){case object_query::chart_part_plan:return "chart_part_plan";
    case object_query::chart_part_extract:return "chart_part_extract";
    case object_query::chart_part_summary:return "chart_part_summary";
    default:return "invalid_native_chart_part_command";}
}
const char* native_chart_part_command_signature(object_query q) noexcept {
  switch(q){case object_query::chart_part_plan:return "expected chart_part_plan(SOURCE, MIN_LEAVES, MAX_LEAVES, PARTS)";
    case object_query::chart_part_extract:return "expected chart_part_extract(OUT, SOURCE, ROOT)";
    case object_query::chart_part_summary:return "expected chart_part_summary(PART, SESSION)";
    default:return "invalid native chart part command";}
}
const char* native_chart_part_number_error(object_query q,size_t index,uint64_t value) noexcept {
  if(q==object_query::chart_part_plan){
    if(index<2&&(!value||value==__UINT64_MAX__))return "chart part leaf bounds must be positive finite values";
    if(index==2&&(!value||value>8))return "chart PARTS must be in 1..8";
  }
  return nullptr;
}
ckit::grammar::status recognize_native_chart_part_command(ckit::context& context,size_t begin,size_t end,native_chart_part_syntax& out) noexcept {
  lexical_input lexical{&context,begin,end};size_t count{};
  for(size_t i=begin;i<end;++i)if(context.token_at(i).kind!=ckit::token_kind::newline)++count;
  const token_stream lexical_stream{&lexical,count,lexical_token};syntax_matches targeted{};
  const auto prefix=match(keywords,lexical_stream,0,count,targeted);if(prefix!=status::matched)return prefix;
  if(targeted.count!=1||!targeted.matches[0].id||targeted.matches[0].id>3)return status::invalid;
  out={};out.query=targeted.matches[0].id==1?object_query::chart_part_plan:
    targeted.matches[0].id==2?object_query::chart_part_extract:object_query::chart_part_summary;
  out.problem=context.subject().source;original_arguments arguments{};
  const auto composed=compose_original_arguments(context,begin,end,arguments);
  if(composed!=status::matched){out.problem=arguments.problem;return composed;}
  const auto wrapper=context.owner().grammarlet(context.subject().handle,arguments.wrapper.index);
  argument_input input{&context,&arguments,lexical.raw(0),wrapper.first_token,wrapper.first_token+wrapper.token_count-1};
  const token_stream stream{&input,input.count(),argument_token};syntax_matches selected{};
  const auto matched=match(syntax,stream,0,stream.count,selected,{argument_role,&input,2});
  if(matched!=status::matched)return matched==status::invalid||matched==status::exhausted?matched:status::native_error;
  if(selected.count!=1||selected.matches[0].id!=targeted.matches[0].id)return status::invalid;
  out.names=native_chart_part_command_names(out.query);out.numbers=native_chart_part_command_numbers(out.query);
  if(arguments.count!=size_t(out.names+out.numbers))return status::invalid;
  for(size_t i=0;i<arguments.count;++i){const auto& capture=selected.matches[0].captures[i];
    if(!capture.present||capture.begin!=2+2*i||capture.end!=capture.begin+1)return status::invalid;
    if(i<out.names)out.name_ranges[i]=arguments.ranges[i];else out.expressions[i-out.names]=arguments.ranges[i];
  }
  return status::matched;
}
const ckit::grammar::semantic_description& native_chart_part_semantics() noexcept {return meaning;}
} // namespace ogi_phylo::larch3::grammar_detail
