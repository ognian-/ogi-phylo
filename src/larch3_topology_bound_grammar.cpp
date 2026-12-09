#include "larch3_topology_bound_grammar.hpp"

namespace matsen::larch3::grammar_detail {
namespace {
using namespace ckit::grammar;

constexpr uint64_t candidates = uint64_t{1} << (stats_kind - 1);
constexpr atom keyword{atom_kind::literal,{"topology_bound",sizeof("topology_bound")-1}};
constexpr atom opening{atom_kind::literal,{"(",1}};
constexpr atom comma{atom_kind::literal,{",",1}};
constexpr atom closing{atom_kind::literal,{")",1}};
constexpr atom source{atom_kind::native_terminal,{},{},0,0};
constexpr atom witness{atom_kind::native_terminal,{},{},0,1};
constexpr atom expr1{atom_kind::native_terminal,{},{},1,1};
constexpr atom expr2{atom_kind::native_terminal,{},{},1,2};
constexpr atom expr3{atom_kind::native_terminal,{},{},1,3};
constexpr atom source_form[]{keyword,opening,source,comma,expr1,comma,expr2,closing};
constexpr atom witness_form[]{keyword,opening,source,comma,witness,comma,expr2,comma,expr3,closing};
constexpr production commands[]{
  {1,candidates,source_form,sizeof(source_form)/sizeof(*source_form)},
  {2,candidates,witness_form,sizeof(witness_form)/sizeof(*witness_form)}
};
constexpr syntax_description syntax{commands,2,true};
static_assert(4 <= max_captures && sizeof(witness_form)/sizeof(*witness_form) <= max_atoms);

struct argument_input {
  ckit::context* context{};
  const original_arguments* arguments{};
  size_t first{}, opening{}, closing{};

  size_t count() const noexcept { return arguments->count ? 2*arguments->count+2 : 3; }
  size_t raw(size_t ordinal) const noexcept {
    if (!ordinal) return first;
    if (ordinal == 1) return opening;
    if (ordinal + 1 == count()) return closing;
    return ordinal % 2 ? arguments->separators[(ordinal-3)/2] : arguments->ranges[(ordinal-2)/2].begin;
  }
};

token_view argument_token(const void* opaque,size_t ordinal) noexcept {
  const auto& input = *static_cast<const argument_input*>(opaque);
  const auto token = input.context->token_at(input.raw(ordinal));
  return {token.kind,input.context->text(token)};
}

bool argument_role(const void* opaque,uint16_t terminal,const token_stream& stream,size_t ordinal) noexcept {
  const auto& input = *static_cast<const argument_input*>(opaque);
  if (ordinal < 2 || ordinal + 1 >= stream.count || ordinal % 2) return false;
  const auto& range = input.arguments->ranges[(ordinal-2)/2];
  if (!range.present || range.begin >= range.end) return false;
  return terminal == 1 || (terminal == 0 && range.end == range.begin + 1 &&
                           input.context->token_at(range.begin).kind == ckit::token_kind::identifier);
}

constexpr requirement inputs[]{{syntax_key,false},{command_key,true}};
constexpr predicate matches[][4]{
  {{0,0,__UINT64_MAX__,stats_kind},{0,object_query_word,__UINT64_MAX__,uint64_t(object_query::topology_bound)},
   {0,5,__UINT64_MAX__,2},{0,15,__UINT64_MAX__,0}},
  {{0,0,__UINT64_MAX__,stats_kind},{0,object_query_word,__UINT64_MAX__,uint64_t(object_query::topology_bound_witness)},
   {0,5,__UINT64_MAX__,2},{0,15,__UINT64_MAX__,0}}
};
constexpr clause clauses[]{
  {matches[0],4,uint16_t(expression_action::one_name),0,{},false,true,0},
  {matches[1],4,uint16_t(expression_action::plain_names),0,{},false,true,0}
};
constexpr semantic_description meaning{inputs,2,clauses,2,command_key,ckit::fact_domain::semantic};
}

status recognize_topology_bound(ckit::context& context,size_t begin,size_t end,topology_bound_syntax& out) noexcept {
  size_t first = begin;
  while (first < end && context.token_at(first).kind == ckit::token_kind::newline) ++first;
  if (first == end || !ckit::equal(context.text(context.token_at(first)),keyword.literal)) return status::no_match;

  out = {};
  out.problem = context.subject().source;
  original_arguments arguments{};
  const auto composed = compose_original_arguments(context,begin,end,arguments);
  if (composed != status::matched) {
    out.problem = arguments.problem;
    return composed;
  }
  const auto wrapper = context.owner().grammarlet(context.subject().handle,arguments.wrapper.index);
  const argument_input input{&context,&arguments,first,wrapper.first_token,wrapper.first_token+wrapper.token_count-1};
  const token_stream stream{&input,input.count(),argument_token};
  syntax_matches selected{};
  const auto matched = match(syntax,stream,0,stream.count,selected,{argument_role,&input,2});
  if (matched != status::matched)
    return matched == status::invalid || matched == status::exhausted ? matched : status::native_error;
  if (selected.count != 1 || (selected.matches[0].id != 1 && selected.matches[0].id != 2)) return status::invalid;
  out.query = selected.matches[0].id == 1 ? object_query::topology_bound : object_query::topology_bound_witness;
  const auto names = topology_bound_names(out.query);
  if (arguments.count != size_t(names + 2)) return status::invalid;
  for (size_t i = 0; i < arguments.count; ++i) {
    const auto& capture = selected.matches[0].captures[i];
    if (!capture.present || capture.begin != 2+2*i || capture.end != capture.begin+1) return status::invalid;
    if (i < names) out.names[i] = arguments.ranges[i];
    else out.expressions[i-names] = arguments.ranges[i];
  }
  return status::matched;
}

const semantic_description& topology_bound_semantics() noexcept { return meaning; }

} // namespace matsen::larch3::grammar_detail
