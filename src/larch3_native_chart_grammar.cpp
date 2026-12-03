#include "larch3_native_chart_grammar.hpp"

namespace ogi_phylo::larch3::grammar_detail {
namespace {
using namespace ckit::grammar;
constexpr uint64_t candidates=uint64_t{1}<<(stats_kind-1);
constexpr atom begin_keyword{atom_kind::literal,{"chart_begin",sizeof("chart_begin")-1}};
constexpr atom advance_keyword{atom_kind::literal,{"chart_advance",sizeof("chart_advance")-1}};
constexpr atom status_keyword{atom_kind::literal,{"chart_status",sizeof("chart_status")-1}};
constexpr atom frontier_keyword{atom_kind::literal,{"chart_frontier",sizeof("chart_frontier")-1}};
constexpr atom finish_keyword{atom_kind::literal,{"chart_finish",sizeof("chart_finish")-1}};
constexpr atom end_keyword{atom_kind::literal,{"chart_end",sizeof("chart_end")-1}};
constexpr atom extend_keyword{atom_kind::literal,{"chart_extend",sizeof("chart_extend")-1}};
constexpr atom port_quote_keyword{atom_kind::literal,{"chart_port_quote",sizeof("chart_port_quote")-1}};
constexpr atom checkpoint_keyword{atom_kind::literal,{"chart_checkpoint",sizeof("chart_checkpoint")-1}};
constexpr atom opening{atom_kind::literal,{"(",1}},comma{atom_kind::literal,{",",1}},closing{atom_kind::literal,{")",1}};
constexpr atom name0{atom_kind::native_terminal,{},{},0,0};
constexpr atom name1{atom_kind::native_terminal,{},{},0,1};
constexpr atom number1{atom_kind::native_terminal,{},{},1,1};
constexpr atom number2{atom_kind::native_terminal,{},{},1,2};
constexpr atom number3{atom_kind::native_terminal,{},{},1,3};
constexpr atom number4{atom_kind::native_terminal,{},{},1,4};
constexpr atom number5{atom_kind::native_terminal,{},{},1,5};
constexpr atom begin_shape[]{begin_keyword,opening,name0,comma,name1,closing};
constexpr atom advance_shape[]{advance_keyword,opening,name0,comma,number1,closing};
constexpr atom status_shape[]{status_keyword,opening,name0,closing};
constexpr atom frontier_shape[]{frontier_keyword,opening,name0,comma,number1,closing};
constexpr atom frontier_page_shape[]{frontier_keyword,opening,name0,comma,number1,comma,number2,comma,number3,comma,number4,comma,number5,closing};
constexpr atom finish_shape[]{finish_keyword,opening,name0,comma,name1,closing};
constexpr atom end_shape[]{end_keyword,opening,name0,closing};
constexpr atom extend_shape[]{extend_keyword,opening,name0,comma,name1,closing};
constexpr atom port_quote_shape[]{port_quote_keyword,opening,name0,comma,number1,comma,number2,comma,number3,comma,number4,comma,number5,closing};
constexpr atom checkpoint_shape[]{checkpoint_keyword,opening,name0,comma,name1,closing};
constexpr production prefixes[]{
  {1,0,&begin_keyword,1},{2,0,&advance_keyword,1},{3,0,&status_keyword,1},
  {4,0,&frontier_keyword,1},{5,0,&finish_keyword,1},{6,0,&end_keyword,1},{7,0,&extend_keyword,1},
  {8,0,&port_quote_keyword,1},{9,0,&checkpoint_keyword,1}
};
constexpr production commands[]{
  {1,candidates,begin_shape,sizeof(begin_shape)/sizeof(*begin_shape)},
  {2,candidates,advance_shape,sizeof(advance_shape)/sizeof(*advance_shape)},
  {3,candidates,status_shape,sizeof(status_shape)/sizeof(*status_shape)},
  {4,candidates,frontier_shape,sizeof(frontier_shape)/sizeof(*frontier_shape)},
  {5,candidates,frontier_page_shape,sizeof(frontier_page_shape)/sizeof(*frontier_page_shape)},
  {6,candidates,finish_shape,sizeof(finish_shape)/sizeof(*finish_shape)},
  {7,candidates,end_shape,sizeof(end_shape)/sizeof(*end_shape)},
  {8,candidates,extend_shape,sizeof(extend_shape)/sizeof(*extend_shape)},
  {10,candidates,checkpoint_shape,sizeof(checkpoint_shape)/sizeof(*checkpoint_shape)}
};
// Each refined production set has its own compiled 64-atom extent.
constexpr production port_quotes[]{{9,candidates,port_quote_shape,sizeof(port_quote_shape)/sizeof(*port_quote_shape)}};
constexpr syntax_description keywords{prefixes,sizeof(prefixes)/sizeof(*prefixes),false};
constexpr syntax_description syntax{commands,sizeof(commands)/sizeof(*commands),true};
constexpr syntax_description port_syntax{port_quotes,sizeof(port_quotes)/sizeof(*port_quotes),true};
static_assert(6<=max_captures&&sizeof(frontier_page_shape)/sizeof(*frontier_page_shape)<=max_atoms);
static_assert(uint64_t(object_query::chart_checkpoint)-uint64_t(object_query::chart_begin)==8);
struct lexical_input {
  ckit::context* context{};size_t begin{},end{};
  size_t raw(size_t ordinal) const noexcept {
    size_t meaningful{};
    for(size_t i=begin;i<end;++i){
      if(context->token_at(i).kind==ckit::token_kind::newline)continue;
      if(meaningful++==ordinal)return i;
    }
    return end;
  }
};
token_view lexical_token(const void* opaque,size_t ordinal) noexcept {
  const auto& in=*static_cast<const lexical_input*>(opaque);
  const auto token=in.context->token_at(in.raw(ordinal));return {token.kind,in.context->text(token)};
}
struct argument_input {
  ckit::context* context{};const original_arguments* arguments{};
  size_t first{},opening{},closing{};
  size_t count() const noexcept {return arguments->count?2*arguments->count+2:3;}
  size_t raw(size_t ordinal) const noexcept {
    if(!ordinal)return first;
    if(ordinal==1)return opening;
    if(ordinal+1==count())return closing;
    return ordinal%2?arguments->separators[(ordinal-3)/2]:arguments->ranges[(ordinal-2)/2].begin;
  }
};
token_view argument_token(const void* opaque,size_t ordinal) noexcept {
  const auto& in=*static_cast<const argument_input*>(opaque);
  const auto token=in.context->token_at(in.raw(ordinal));return {token.kind,in.context->text(token)};
}
bool argument_role(const void* opaque,uint16_t terminal,const token_stream& stream,size_t ordinal) noexcept {
  const auto& in=*static_cast<const argument_input*>(opaque);
  if(ordinal<2||ordinal+1>=stream.count||ordinal%2)return false;
  const auto& range=in.arguments->ranges[(ordinal-2)/2];
  if(!range.present||range.begin>=range.end)return false;
  return terminal==1||(terminal==0&&range.end==range.begin+1&&
    in.context->token_at(range.begin).kind==ckit::token_kind::identifier);
}
constexpr requirement inputs[]{{syntax_key,false},{command_key,true}};
constexpr predicate matches[][4]{
  {{0,0,__UINT64_MAX__,stats_kind},{0,object_query_word,__UINT64_MAX__,uint64_t(object_query::chart_begin)},{0,5,__UINT64_MAX__,0},{0,15,__UINT64_MAX__,0}},
  {{0,0,__UINT64_MAX__,stats_kind},{0,object_query_word,__UINT64_MAX__,uint64_t(object_query::chart_advance)},{0,5,__UINT64_MAX__,1},{0,15,__UINT64_MAX__,0}},
  {{0,0,__UINT64_MAX__,stats_kind},{0,object_query_word,__UINT64_MAX__,uint64_t(object_query::chart_status)},{0,5,__UINT64_MAX__,0},{0,15,__UINT64_MAX__,0}},
  {{0,0,__UINT64_MAX__,stats_kind},{0,object_query_word,__UINT64_MAX__,uint64_t(object_query::chart_frontier)},{0,5,__UINT64_MAX__,1},{0,15,__UINT64_MAX__,0}},
  {{0,0,__UINT64_MAX__,stats_kind},{0,object_query_word,__UINT64_MAX__,uint64_t(object_query::chart_frontier)},{0,5,__UINT64_MAX__,5},{0,15,__UINT64_MAX__,0}},
  {{0,0,__UINT64_MAX__,stats_kind},{0,object_query_word,__UINT64_MAX__,uint64_t(object_query::chart_finish)},{0,5,__UINT64_MAX__,0},{0,15,__UINT64_MAX__,0}},
  {{0,0,__UINT64_MAX__,stats_kind},{0,object_query_word,__UINT64_MAX__,uint64_t(object_query::chart_end)},{0,5,__UINT64_MAX__,0},{0,15,__UINT64_MAX__,0}},
  {{0,0,__UINT64_MAX__,stats_kind},{0,object_query_word,__UINT64_MAX__,uint64_t(object_query::chart_extend)},{0,5,__UINT64_MAX__,0},{0,15,__UINT64_MAX__,0}},
  {{0,0,__UINT64_MAX__,stats_kind},{0,object_query_word,__UINT64_MAX__,uint64_t(object_query::chart_port_quote)},{0,5,__UINT64_MAX__,5},{0,15,__UINT64_MAX__,0}},
  {{0,0,__UINT64_MAX__,stats_kind},{0,object_query_word,__UINT64_MAX__,uint64_t(object_query::chart_checkpoint)},{0,5,__UINT64_MAX__,0},{0,15,__UINT64_MAX__,0}}
};
constexpr clause clauses[]{
  {matches[0],4,uint16_t(expression_action::bank_two_names),0,{},false,true,0},
  {matches[1],4,uint16_t(expression_action::one_name),0,{},false,true,0},
  {matches[2],4,uint16_t(expression_action::bank_one_name),0,{},false,true,0},
  {matches[3],4,uint16_t(expression_action::one_name),0,{},false,true,0},
  {matches[4],4,uint16_t(expression_action::one_name),0,{},false,true,0},
  {matches[5],4,uint16_t(expression_action::bank_two_names),0,{},false,true,0},
  {matches[6],4,uint16_t(expression_action::bank_one_name),0,{},false,true,0},
  {matches[7],4,uint16_t(expression_action::bank_two_names),0,{},false,true,0},
  {matches[8],4,uint16_t(expression_action::one_name),0,{},false,true,0},
  {matches[9],4,uint16_t(expression_action::bank_two_names),0,{},false,true,0}
};
constexpr semantic_description meaning{inputs,2,clauses,sizeof(clauses)/sizeof(*clauses),command_key,ckit::fact_domain::semantic};
} // namespace
bool native_chart_query(object_query q) noexcept {return q>=object_query::chart_begin&&q<=object_query::chart_checkpoint;}
uint8_t native_chart_command_names(object_query q) noexcept {
  return q==object_query::chart_begin||q==object_query::chart_finish||q==object_query::chart_extend||
    q==object_query::chart_checkpoint?2:native_chart_query(q)?1:0;
}
const char* native_chart_command_name(object_query q) noexcept {
  switch(q){
    case object_query::chart_begin:return "chart_begin";
    case object_query::chart_advance:return "chart_advance";
    case object_query::chart_status:return "chart_status";
    case object_query::chart_frontier:return "chart_frontier";
    case object_query::chart_finish:return "chart_finish";
    case object_query::chart_end:return "chart_end";
    case object_query::chart_extend:return "chart_extend";
    case object_query::chart_port_quote:return "chart_port_quote";
    case object_query::chart_checkpoint:return "chart_checkpoint";
    default:return "invalid_native_chart_command";
  }
}
const char* native_chart_command_signature(object_query q) noexcept {
  switch(q){
    case object_query::chart_begin:return "expected chart_begin(SESSION, SOURCE)";
    case object_query::chart_advance:return "expected chart_advance(SESSION, QUOTA)";
    case object_query::chart_status:return "expected chart_status(SESSION)";
    case object_query::chart_frontier:return "expected chart_frontier(SESSION, NODE[, ROW_START, ROW_COUNT, PATTERN_START, PATTERN_COUNT])";
    case object_query::chart_finish:return "expected chart_finish(OUT, SESSION)";
    case object_query::chart_end:return "expected chart_end(SESSION)";
    case object_query::chart_extend:return "expected chart_extend(SESSION, SOURCE)";
    case object_query::chart_port_quote:return "expected chart_port_quote(SESSION, SOURCE_SLOT, SOURCE_GENERATION, PARENT, CLADE, WORK)";
    case object_query::chart_checkpoint:return "expected chart_checkpoint(OUT, SESSION)";
    default:return "invalid native chart command";
  }
}
ckit::grammar::status recognize_native_chart_command(ckit::context& context,size_t begin,size_t end,native_chart_syntax& out) noexcept {
  lexical_input lexical{&context,begin,end};size_t count{};
  for(size_t i=begin;i<end;++i)if(context.token_at(i).kind!=ckit::token_kind::newline)++count;
  const token_stream lexical_stream{&lexical,count,lexical_token};syntax_matches targeted{};
  const auto prefix=match(keywords,lexical_stream,0,count,targeted);
  if(prefix!=status::matched)return prefix;
  if(targeted.count!=1||!targeted.matches[0].id||targeted.matches[0].id>sizeof(prefixes)/sizeof(*prefixes))return status::invalid;
  out={};out.query=object_query(uint64_t(object_query::chart_begin)+targeted.matches[0].id-1);
  out.problem=context.subject().source;
  original_arguments arguments{};
  const auto composed=compose_original_arguments(context,begin,end,arguments);
  if(composed!=status::matched){out.problem=arguments.problem;return composed;}
  const auto wrapper=context.owner().grammarlet(context.subject().handle,arguments.wrapper.index);
  argument_input input{&context,&arguments,lexical.raw(0),wrapper.first_token,wrapper.first_token+wrapper.token_count-1};
  const token_stream stream{&input,input.count(),argument_token};syntax_matches selected{};
  const auto& command_syntax=out.query==object_query::chart_port_quote?port_syntax:syntax;
  const auto matched=match(command_syntax,stream,0,stream.count,selected,{argument_role,&input,2});
  if(matched!=status::matched)return matched==status::invalid||matched==status::exhausted?matched:status::native_error;
  if(selected.count!=1)return status::invalid;
  out.names=native_chart_command_names(out.query);
  out.numbers=selected.matches[0].id==5||out.query==object_query::chart_port_quote?5:
    out.query==object_query::chart_advance||out.query==object_query::chart_frontier?1:0;
  if(arguments.count!=size_t(out.names+out.numbers))return status::invalid;
  for(size_t i=0;i<arguments.count;++i){const auto& capture=selected.matches[0].captures[i];
    if(!capture.present||capture.begin!=2+2*i||capture.end!=capture.begin+1)return status::invalid;
    if(i<out.names)out.name_ranges[i]=arguments.ranges[i];else out.expressions[i-out.names]=arguments.ranges[i];
  }
  return status::matched;
}
const ckit::grammar::semantic_description& native_chart_semantics() noexcept {return meaning;}
} // namespace ogi_phylo::larch3::grammar_detail
