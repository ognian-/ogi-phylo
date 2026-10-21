#include "larch3_grammar.hpp"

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

ckit::grammar::binary_syntax_description const& numeric_syntax() noexcept {
  return numeric;
}

} // namespace ogi_phylo::larch3::grammar_detail
