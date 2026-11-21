#include "larch3_native_chart_join_grammar.hpp"

namespace ogi_phylo::larch3::grammar_detail {
namespace {
using namespace ckit::grammar;
constexpr uint64_t candidates=uint64_t{1}<<(stats_kind-1);
constexpr atom keyword{atom_kind::literal,{"chart_join",sizeof("chart_join")-1}};
constexpr atom opening{atom_kind::literal,{"(",1}},comma{atom_kind::literal,{",",1}},closing{atom_kind::literal,{")",1}};
constexpr atom n0{atom_kind::native_terminal,{},{},0,0},n1{atom_kind::native_terminal,{},{},0,1},n2{atom_kind::native_terminal,{},{},0,2};
constexpr atom carriers{atom_kind::native_terminal,{},{},2,3};
constexpr atom shape[]{keyword,opening,n0,comma,n1,comma,n2,comma,carriers,closing};
constexpr production prefix[]{{1,0,&keyword,1}},command[]{{1,candidates,shape,sizeof(shape)/sizeof(*shape)}};
constexpr syntax_description keywords{prefix,1,false},syntax{command,1,true};
static_assert(4<=max_captures&&sizeof(shape)/sizeof(*shape)<=max_atoms);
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
  if(!r.present||r.end!=r.begin+1)return false;
  const auto kind=in.context->token_at(r.begin).kind;
  return terminal==0?kind==ckit::token_kind::identifier:terminal==2&&kind==ckit::token_kind::quoted;
}
constexpr requirement inputs[]{{syntax_key,false},{command_key,true}};
constexpr predicate matches[]{
  {0,0,__UINT64_MAX__,stats_kind},{0,object_query_word,__UINT64_MAX__,uint64_t(object_query::chart_join)},
  {0,chart_join_count_word,__UINT64_MAX__,0},{0,15,__UINT64_MAX__,0}
};
constexpr clause clauses[]{{matches,4,uint16_t(expression_action::chart_join_names),0,{},false,true,0}};
constexpr semantic_description meaning{inputs,2,clauses,1,command_key,ckit::fact_domain::semantic};
}
const char* native_chart_join_command_signature() noexcept {
  return "expected chart_join(BEST, FAMILY, WITNESS, \"WITNESS_CARRIERS\")";
}
ckit::grammar::status recognize_native_chart_join_command(ckit::context& context,size_t begin,size_t end,native_chart_join_syntax& out) noexcept {
  lexical_input lexical{&context,begin,end};size_t count{};
  for(size_t i=begin;i<end;++i)if(context.token_at(i).kind!=ckit::token_kind::newline)++count;
  const token_stream lexical_stream{&lexical,count,lexical_token};syntax_matches targeted{};
  const auto prefix_status=match(keywords,lexical_stream,0,count,targeted);if(prefix_status!=status::matched)return prefix_status;
  out={};out.problem=context.subject().source;
  if(targeted.count!=1||targeted.matches[0].id!=1)return status::invalid;
  original_arguments arguments{};const auto composed=compose_original_arguments(context,begin,end,arguments);
  if(composed!=status::matched){out.problem=arguments.problem;return composed;}
  const auto wrapper=context.owner().grammarlet(context.subject().handle,arguments.wrapper.index);
  argument_input input{&context,&arguments,lexical.raw(0),wrapper.first_token,wrapper.first_token+wrapper.token_count-1};
  const token_stream stream{&input,input.count(),argument_token};syntax_matches selected{};
  const auto matched=match(syntax,stream,0,stream.count,selected,{argument_role,&input,3});
  if(matched!=status::matched)return matched==status::invalid||matched==status::exhausted?matched:status::native_error;
  if(selected.count!=1||selected.matches[0].id!=1||arguments.count!=4)return status::invalid;
  for(size_t i=0;i<4;++i){const auto& capture=selected.matches[0].captures[i];
    if(!capture.present||capture.begin!=2+2*i||capture.end!=capture.begin+1)return status::invalid;
    if(i<3)out.names[i]=arguments.ranges[i];else out.carriers=arguments.ranges[i];
  }
  return status::matched;
}
const ckit::grammar::semantic_description& native_chart_join_semantics() noexcept {return meaning;}
} // namespace ogi_phylo::larch3::grammar_detail
