#include "larch3_merger_enrichment_grammar.hpp"
#include <ogi_phylo/native_enrichment_admission.hpp>

namespace ogi_phylo::larch3::grammar_detail {
namespace {
using namespace ckit::grammar;
constexpr uint64_t candidates=uint64_t{1}<<(stats_kind-1);
constexpr atom round_keyword{atom_kind::literal,{"merger_enrich",sizeof("merger_enrich")-1}};
constexpr atom opening{atom_kind::literal,{"(",1}},comma{atom_kind::literal,{",",1}},closing{atom_kind::literal,{")",1}};
constexpr atom n0{atom_kind::native_terminal,{},{},0,0},n1{atom_kind::native_terminal,{},{},0,1};
constexpr atom n2{atom_kind::native_terminal,{},{},0,2},n3{atom_kind::native_terminal,{},{},0,3};
constexpr atom a3{atom_kind::native_terminal,{},{},1,3},a4{atom_kind::native_terminal,{},{},1,4};
constexpr atom a5{atom_kind::native_terminal,{},{},1,5},a6{atom_kind::native_terminal,{},{},1,6};
constexpr atom a7{atom_kind::native_terminal,{},{},1,7};
constexpr atom round_shape[]{round_keyword,opening,n0,comma,n1,comma,n2,comma,a3,comma,a4,comma,a5,comma,a6,closing};
constexpr atom keep_shape[]{round_keyword,opening,n0,comma,n1,comma,n2,comma,n3,comma,a4,comma,a5,comma,a6,comma,a7,closing};
constexpr production prefixes[]{{1,0,&round_keyword,1}};
constexpr production commands[]{
  {1,candidates,round_shape,sizeof(round_shape)/sizeof(*round_shape)},
  {2,candidates,keep_shape,sizeof(keep_shape)/sizeof(*keep_shape)}
};
constexpr syntax_description keywords{prefixes,1,false},syntax{commands,2,true};
static_assert(8<=max_captures&&sizeof(keep_shape)/sizeof(*keep_shape)<=max_atoms);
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
constexpr predicate normal[]{
  {0,0,__UINT64_MAX__,stats_kind},{0,object_query_word,__UINT64_MAX__,uint64_t(object_query::merger_enrich)},
  {0,sampled_round_count_word,__UINT64_MAX__,4},{0,15,__UINT64_MAX__,0}
};
constexpr predicate keep[]{
  {0,0,__UINT64_MAX__,stats_kind},{0,object_query_word,__UINT64_MAX__,uint64_t(object_query::merger_enrich_keep)},
  {0,15,__UINT64_MAX__,4}
};
constexpr clause clauses[]{
  {normal,4,uint16_t(expression_action::sampled_round_names),0,{},false,true,0},
  {keep,3,uint16_t(expression_action::enrichment_keep_names),0,{},false,true,0}
};
constexpr semantic_description meaning{inputs,2,clauses,2,command_key,ckit::fact_domain::semantic};
}
bool merger_enrichment_query(object_query q) noexcept {
  return q==object_query::merger_enrich||q==object_query::merger_enrich_keep;
}
uint8_t merger_enrichment_command_names(object_query q) noexcept {
  return q==object_query::merger_enrich?3:q==object_query::merger_enrich_keep?4:0;
}
uint8_t merger_enrichment_command_numbers(object_query q) noexcept {
  return q==object_query::merger_enrich||q==object_query::merger_enrich_keep?4:0;
}
size_t merger_enrichment_number_word(object_query q) noexcept {
  return q==object_query::merger_enrich?sampled_round_numeric_word:q==object_query::merger_enrich_keep?9:6;
}
size_t merger_enrichment_count_word(object_query q) noexcept {
  return q==object_query::merger_enrich?sampled_round_count_word:q==object_query::merger_enrich_keep?15:5;
}
const char* merger_enrichment_command_name(object_query q) noexcept {(void)q;return "merger_enrich";}
const char* merger_enrichment_command_signature(object_query q) noexcept {
  (void)q;return "expected merger_enrich(FAMILY, BEST, BUILDER[, INCUMBENT], SEED, ROUNDS, TARGETS, OUTCOMES)";
}
const char* merger_enrichment_number_error(object_query q,size_t index,uint64_t value) noexcept {
  if(q!=object_query::merger_enrich&&q!=object_query::merger_enrich_keep)return nullptr;
  if(index==1&&(!value||value>native_enrichment_max_rounds))return "merger enrichment ROUNDS must be in 1..8";
  if(index==2&&(!value||value>native_enrichment_max_targets))return "merger enrichment TARGETS must be in 1..64";
  if(index==3&&(!value||value>native_context_max_outcomes))return "merger enrichment OUTCOMES must be in 1..16";
  return nullptr;
}
ckit::grammar::status recognize_merger_enrichment_command(ckit::context& context,size_t begin,size_t end,merger_enrichment_syntax& out) noexcept {
  lexical_input lexical{&context,begin,end};size_t count{};
  for(size_t i=begin;i<end;++i)if(context.token_at(i).kind!=ckit::token_kind::newline)++count;
  const token_stream lexical_stream{&lexical,count,lexical_token};syntax_matches targeted{};
  const auto prefix=match(keywords,lexical_stream,0,count,targeted);if(prefix!=status::matched)return prefix;
  if(targeted.count!=1||!targeted.matches[0].id||targeted.matches[0].id>1)return status::invalid;
  out={};out.query=object_query::merger_enrich;
  out.problem=context.subject().source;original_arguments arguments{};
  const auto composed=compose_original_arguments(context,begin,end,arguments);
  if(composed!=status::matched){out.problem=arguments.problem;return composed;}
  const auto wrapper=context.owner().grammarlet(context.subject().handle,arguments.wrapper.index);
  argument_input input{&context,&arguments,lexical.raw(0),wrapper.first_token,wrapper.first_token+wrapper.token_count-1};
  const token_stream stream{&input,input.count(),argument_token};syntax_matches selected{};
  const auto matched=match(syntax,stream,0,stream.count,selected,{argument_role,&input,2});
  if(matched!=status::matched)return matched==status::invalid||matched==status::exhausted?matched:status::native_error;
  if(selected.count!=1)return status::invalid;
  out.query=selected.matches[0].id==1?object_query::merger_enrich:object_query::merger_enrich_keep;
  out.names=merger_enrichment_command_names(out.query);out.numbers=merger_enrichment_command_numbers(out.query);
  if(arguments.count!=size_t(out.names+out.numbers))return status::invalid;
  for(size_t i=0;i<arguments.count;++i){const auto& capture=selected.matches[0].captures[i];
    if(!capture.present||capture.begin!=2+2*i||capture.end!=capture.begin+1)return status::invalid;
    if(i<out.names)out.name_ranges[i]=arguments.ranges[i];else out.expressions[i-out.names]=arguments.ranges[i];
  }
  return status::matched;
}
const ckit::grammar::semantic_description& merger_enrichment_semantics() noexcept {return meaning;}
} // namespace ogi_phylo::larch3::grammar_detail
