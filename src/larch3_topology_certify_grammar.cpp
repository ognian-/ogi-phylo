#include "larch3_topology_certify_grammar.hpp"

namespace matsen::larch3::grammar_detail {
namespace {
using namespace ckit::grammar;

enum role : uint16_t { object_name, expression, quoted_plan, role_count };
constexpr uint64_t candidates = uint64_t{1} << (stats_kind - 1);
constexpr atom keyword{atom_kind::literal,{"topology_certify",sizeof("topology_certify")-1}};
constexpr atom opening{atom_kind::literal,{"(",1}};
constexpr atom comma{atom_kind::literal,{",",1}};
constexpr atom closing{atom_kind::literal,{")",1}};
constexpr atom source{atom_kind::native_terminal,{},{},object_name,0};
constexpr atom witness{atom_kind::native_terminal,{},{},object_name,1};
constexpr atom arg1{atom_kind::native_terminal,{},{},expression,1};
constexpr atom arg2{atom_kind::native_terminal,{},{},expression,2};
constexpr atom arg3{atom_kind::native_terminal,{},{},expression,3};
constexpr atom arg4{atom_kind::native_terminal,{},{},expression,4};
constexpr atom path{atom_kind::native_terminal,{},{},quoted_plan,5};
constexpr atom short_form[]{keyword,opening,source,comma,arg1,comma,arg2,closing};
constexpr atom middle_form[]{keyword,opening,source,comma,arg1,comma,arg2,comma,arg3,closing};
constexpr atom long_form[]{keyword,opening,source,comma,witness,comma,arg2,comma,arg3,comma,arg4,closing};
constexpr atom short_plan[]{keyword,opening,source,comma,arg1,comma,arg2,comma,path,closing};
constexpr atom middle_plan[]{keyword,opening,source,comma,arg1,comma,arg2,comma,arg3,comma,path,closing};
constexpr atom long_plan[]{keyword,opening,source,comma,witness,comma,arg2,comma,arg3,comma,arg4,comma,path,closing};
// The production ID counts unquoted operands after SOURCE.
constexpr production commands[]{
  {2,candidates,short_form,sizeof(short_form)/sizeof(*short_form)},
  {3,candidates,middle_form,sizeof(middle_form)/sizeof(*middle_form)},
  {4,candidates,long_form,sizeof(long_form)/sizeof(*long_form)}
};
constexpr production plan_commands[]{
  {2,candidates,short_plan,sizeof(short_plan)/sizeof(*short_plan)},
  {3,candidates,middle_plan,sizeof(middle_plan)/sizeof(*middle_plan)},
  {4,candidates,long_plan,sizeof(long_plan)/sizeof(*long_plan)}
};
constexpr syntax_description plain_syntax{commands,sizeof(commands)/sizeof(*commands),true};
constexpr syntax_description plan_syntax{plan_commands,sizeof(plan_commands)/sizeof(*plan_commands),true};
static_assert(6 <= max_captures && commands[0].count + commands[1].count + commands[2].count <= max_atoms &&
              plan_commands[0].count + plan_commands[1].count + plan_commands[2].count <= max_atoms);

struct argument_input {
  ckit::context* context;
  const original_arguments* arguments;
  size_t first, opening, closing;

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
  const bool single = range.begin + 1 == range.end;
  const auto kind = input.context->token_at(range.begin).kind;
  switch (terminal) {
    case object_name: return single && kind == ckit::token_kind::identifier;
    case expression: return !single || kind != ckit::token_kind::quoted;
    case quoted_plan: return single && kind == ckit::token_kind::quoted;
    default: return false;
  }
}

constexpr requirement inputs[]{{syntax_key,false},{command_key,true}};
constexpr predicate matches[]{
  {0,0,__UINT64_MAX__,stats_kind},
  {0,object_query_word,__UINT64_MAX__,uint64_t(object_query::topology_certify)}
};
constexpr clause clauses[]{{matches,2,uint16_t(expression_action::one_name),0,{},false,true,0}};
constexpr semantic_description meaning{inputs,2,clauses,1,command_key,ckit::fact_domain::semantic};

} // namespace

status recognize_topology_certify(ckit::context& context,size_t begin,size_t end,
                                 topology_certify_syntax& out) noexcept {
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
  const auto last = arguments.count ? arguments.ranges[arguments.count-1] : token_range{};
  const bool with_plan = last.present && last.end == last.begin+1 &&
    context.token_at(last.begin).kind == ckit::token_kind::quoted;
  syntax_matches selected{};
  const auto matched = match(with_plan ? plan_syntax : plain_syntax,stream,0,stream.count,selected,
                             {argument_role,&input,role_count});
  if (matched != status::matched)
    return matched == status::invalid || matched == status::exhausted ? matched : status::native_error;
  if (selected.count != 1) return status::invalid;

  const auto& choice = selected.matches[0];
  const size_t count = choice.id;
  if (count < 2 || count > 4 || arguments.count != 1 + count + with_plan) return status::invalid;
  if (!choice.captures[0].present) return status::invalid;
  out.source = arguments.ranges[0];
  out.argument_count = count;
  for (size_t i = 0; i < count; ++i) {
    if (!choice.captures[1+i].present) return status::invalid;
    out.arguments[i] = arguments.ranges[1+i];
  }
  if (with_plan) {
    if (!choice.captures[5].present) return status::invalid;
    out.plan = arguments.ranges[1+count];
  }
  return status::matched;
}

const semantic_description& topology_certify_semantics() noexcept { return meaning; }

const char* topology_certify_signature() noexcept {
  return "expected topology_certify(SOURCE[, WITNESS], WORK, BYTES[, MILLIS][, \"PLAN\"])";
}

} // namespace matsen::larch3::grammar_detail
