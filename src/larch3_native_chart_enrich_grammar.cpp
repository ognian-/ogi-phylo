#include "larch3_native_chart_enrich_grammar.hpp"

namespace ogi_phylo::larch3::grammar_detail {
namespace {
using namespace ckit::grammar;
constexpr uint64_t candidates=uint64_t{1}<<(stats_kind-1);
constexpr atom keyword{atom_kind::literal,{"chart_enrich",sizeof("chart_enrich")-1}};
constexpr atom opening{atom_kind::literal,{"(",1}},comma{atom_kind::literal,{",",1}},closing{atom_kind::literal,{")",1}};
constexpr atom n0{atom_kind::native_terminal,{},{},0,0},n1{atom_kind::native_terminal,{},{},0,1},n2{atom_kind::native_terminal,{},{},0,2};
constexpr atom roots{atom_kind::native_terminal,{},{},2,3},seed{atom_kind::native_terminal,{},{},1,4},mode{atom_kind::native_terminal,{},{},1,5};
constexpr atom starts{atom_kind::native_terminal,{},{},1,6},variants{atom_kind::native_terminal,{},{},1,7};
constexpr atom response_file{atom_kind::native_terminal,{},{},2,no_capture};
constexpr atom shape[]{keyword,opening,n0,comma,n1,comma,n2,comma,roots,comma,seed,comma,mode,closing};
constexpr atom starts_shape[]{keyword,opening,n0,comma,n1,comma,n2,comma,roots,comma,seed,comma,mode,comma,starts,closing};
constexpr atom variants_shape[]{keyword,opening,n0,comma,n1,comma,n2,comma,roots,comma,seed,comma,mode,comma,starts,comma,variants,closing};
constexpr atom response_shape[]{keyword,opening,n0,comma,n1,comma,n2,comma,roots,comma,seed,comma,mode,comma,response_file,closing};
constexpr atom starts_response_shape[]{keyword,opening,n0,comma,n1,comma,n2,comma,roots,comma,seed,comma,mode,comma,starts,comma,response_file,closing};
constexpr atom variants_response_shape[]{keyword,opening,n0,comma,n1,comma,n2,comma,roots,comma,seed,comma,mode,comma,starts,comma,variants,comma,response_file,closing};
constexpr production prefix[]{{1,0,&keyword,1}},command[]{
  {1,candidates,shape,sizeof(shape)/sizeof(*shape)},
  {2,candidates,starts_shape,sizeof(starts_shape)/sizeof(*starts_shape)},
  {3,candidates,variants_shape,sizeof(variants_shape)/sizeof(*variants_shape)},
  {4,candidates,response_shape,sizeof(response_shape)/sizeof(*response_shape)},
  {5,candidates,starts_response_shape,sizeof(starts_response_shape)/sizeof(*starts_response_shape)},
  {6,candidates,variants_response_shape,sizeof(variants_response_shape)/sizeof(*variants_response_shape)}
};
constexpr syntax_description keywords{prefix,1,false};
static_assert(8<=max_captures&&sizeof(variants_response_shape)/sizeof(*variants_response_shape)<=max_atoms);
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
  if(terminal==1)return r.end!=r.begin+1||in.context->token_at(r.begin).kind!=ckit::token_kind::quoted;
  if(r.end!=r.begin+1)return false;
  const auto kind=in.context->token_at(r.begin).kind;
  return terminal==0?kind==ckit::token_kind::identifier:terminal==2&&kind==ckit::token_kind::quoted;
}
constexpr requirement inputs[]{{syntax_key,false},{command_key,true}};
constexpr predicate matches[][4]{
  {{0,0,__UINT64_MAX__,stats_kind},{0,object_query_word,__UINT64_MAX__,uint64_t(object_query::chart_enrich)},
   {0,chart_enrich_count_word,__UINT64_MAX__,2},{0,15,__UINT64_MAX__,0}},
  {{0,0,__UINT64_MAX__,stats_kind},{0,object_query_word,__UINT64_MAX__,uint64_t(object_query::chart_enrich)},
   {0,chart_enrich_count_word,__UINT64_MAX__,3},{0,15,__UINT64_MAX__,0}},
  {{0,0,__UINT64_MAX__,stats_kind},{0,object_query_word,__UINT64_MAX__,uint64_t(object_query::chart_enrich)},
   {0,chart_enrich_count_word,__UINT64_MAX__,4},{0,15,__UINT64_MAX__,0}}
};
constexpr clause clauses[]{
  {matches[0],4,uint16_t(expression_action::chart_enrich_names),0,{},false,true,0},
  {matches[1],4,uint16_t(expression_action::chart_enrich_names),0,{},false,true,0},
  {matches[2],4,uint16_t(expression_action::chart_enrich_names),0,{},false,true,0}
};
constexpr semantic_description meaning{inputs,2,clauses,3,command_key,ckit::fact_domain::semantic};
}
const char* native_chart_enrich_command_signature() noexcept {
  return "expected chart_enrich(FAMILY, SOURCE, WITNESS, \"ROOTS\", SEED, MODE[, STARTS[, VARIANTS]][, \"RESPONSE_FILE\"])";
}
const char* native_chart_enrich_number_error(size_t index,uint64_t value) noexcept {
  if(index==1&&value>2)return "chart enrich MODE must be 0 (Source and witness only), 1 (random only) or 2 (warm and random)";
  if(index==2&&(!value||value>8))return "chart enrich STARTS must be in 1..8 including identity, warm and random starts";
  if(index==3&&(!value||value>16))return "chart enrich VARIANTS must be in 1..16";
  return nullptr;
}
ckit::grammar::status recognize_native_chart_enrich_command(ckit::context& context,size_t begin,size_t end,native_chart_enrich_syntax& out) noexcept {
  lexical_input lexical{&context,begin,end};size_t count{};
  for(size_t i=begin;i<end;++i)if(context.token_at(i).kind!=ckit::token_kind::newline)++count;
  const token_stream lexical_stream{&lexical,count,lexical_token};syntax_matches targeted{};
  const auto prefix_status=match(keywords,lexical_stream,0,count,targeted);if(prefix_status!=status::matched)return prefix_status;
  out={};out.problem=context.subject().source;
  if(targeted.count!=1||targeted.matches[0].id!=1)return status::invalid;
  original_arguments arguments{};const auto composed=compose_original_arguments(context,begin,end,arguments);
  if(composed!=status::matched){out.problem=arguments.problem;return composed;}
  if(arguments.count<6||arguments.count>9)return status::invalid;
  const auto& last=arguments.ranges[arguments.count-1];
  const bool with_response=arguments.count>=7&&last.present&&last.begin<last.end&&last.end-last.begin==1&&
    context.token_at(last.begin).kind==ckit::token_kind::quoted;
  const auto number_count=arguments.count-4-size_t(with_response);
  if(number_count<2||number_count>4)return status::invalid;
  // max_atoms bounds the SUM across a description's alternatives. Select the
  // unique authored whole shape before matching, using only composed arity
  // and the exact quoted-file role. Numeric identifiers/expressions retain
  // their original ranges and are checked by the existing no-fold grammar.
  const auto shape_index=number_count-2+(with_response?3:0);
  const syntax_description syntax{command+shape_index,1,true};
  const auto wrapper=context.owner().grammarlet(context.subject().handle,arguments.wrapper.index);
  argument_input input{&context,&arguments,lexical.raw(0),wrapper.first_token,wrapper.first_token+wrapper.token_count-1};
  const token_stream stream{&input,input.count(),argument_token};syntax_matches selected{};
  const auto matched=match(syntax,stream,0,stream.count,selected,{argument_role,&input,3});
  if(matched!=status::matched)return matched==status::invalid||matched==status::exhausted?matched:status::native_error;
  if(selected.count!=1||!selected.matches[0].id||selected.matches[0].id>6)return status::invalid;
  const auto id=selected.matches[0].id;const bool response=id>=4;
  out.numbers=uint8_t(response?id-2:id+1);
  if(arguments.count!=size_t{4}+out.numbers+size_t(response))return status::invalid;
  for(size_t i=0;i<arguments.count;++i){const bool file=response&&i+1==arguments.count;
    if(file){out.response_file=arguments.ranges[i];continue;}
    const auto& capture=selected.matches[0].captures[i];
    if(!capture.present||capture.begin!=2+2*i||capture.end!=capture.begin+1)return status::invalid;
    if(i<3)out.names[i]=arguments.ranges[i];else if(i==3)out.roots=arguments.ranges[i];else out.expressions[i-4]=arguments.ranges[i];
  }
  return status::matched;
}
const ckit::grammar::semantic_description& native_chart_enrich_semantics() noexcept {return meaning;}
} // namespace ogi_phylo::larch3::grammar_detail
