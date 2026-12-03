#pragma once

#include <ckit/grammar.hpp>

namespace ogi_phylo::larch3::numeric_grammar {
using namespace ckit::grammar;

enum class arithmetic_action : uint16_t { add, subtract, multiply };
enum class numeric_leaf_action : uint16_t { integer, name };

// Composition/precedence is syntax data, not a choice in the arithmetic leaf.
// Stable syntax IDs are deliberately independent of native arithmetic IDs.
inline constexpr atom plus[]{ {atom_kind::literal, {"+", 1}} };
inline constexpr atom minus[]{ {atom_kind::literal, {"-", 1}} };
inline constexpr atom times[]{ {atom_kind::literal, {"*", 1}} };
inline constexpr binary_operator numeric_operators[]{
  {1, plus, 1, 1, associativity::left},
  {2, minus, 1, 1, associativity::left},
  {3, times, 1, 2, associativity::left}
};
inline constexpr binary_syntax_description numeric{numeric_operators, 3};
inline constexpr atom numeric_integer_head[]{ {atom_kind::token_kind, {}, ckit::token_kind::integer} };
inline constexpr atom numeric_name_head[]{ {atom_kind::token_kind, {}, ckit::token_kind::identifier} };
inline constexpr atom numeric_punctuation{atom_kind::token_kind, {}, ckit::token_kind::punctuation,
                                   0, no_capture, true};
inline constexpr atom numeric_group_head[]{numeric_punctuation,{atom_kind::literal,{"(",1}}};
inline constexpr atom numeric_group_close[]{numeric_punctuation,{atom_kind::literal,{")",1}}};
inline constexpr production numeric_heads[]{
  {1,1,numeric_integer_head,1},{2,2,numeric_name_head,1},{3,4,numeric_group_head,2}
};
inline constexpr production numeric_closer[]{ {1,0,numeric_group_close,2} };
inline constexpr operand_syntax_description numeric_operand_syntax{{},{numeric_heads,3,false}};
inline constexpr syntax_description numeric_closing_syntax{numeric_closer,1,false};

inline constexpr binary_semantic_binding arithmetic[]{
  {1, uint16_t(arithmetic_action::add)},
  {2, uint16_t(arithmetic_action::subtract)},
  {3, uint16_t(arithmetic_action::multiply)}
};
inline constexpr binary_semantic_description numeric_arithmetic{arithmetic, 3};
inline constexpr predicate numeric_operand_routes[][2]{
  {{0,1,~uint64_t{0},uint64_t(operand_phase::primary)},{0,0,1,1}},
  {{0,1,~uint64_t{0},uint64_t(operand_phase::primary)},{0,0,2,2}},
  {{0,1,~uint64_t{0},uint64_t(operand_phase::primary)},{0,0,4,4}}
};
inline constexpr clause numeric_operand_rules[]{
  {numeric_operand_routes[0],2,0},{numeric_operand_routes[1],2,1},
  {numeric_operand_routes[2],2,2}
};
inline constexpr operand_binding numeric_operand_bindings[]{
  {operand_phase::primary,1,operand_form::atom,no_native,uint16_t(numeric_leaf_action::integer)},
  {operand_phase::primary,2,operand_form::atom,no_native,uint16_t(numeric_leaf_action::name)},
  {operand_phase::primary,3,operand_form::group,no_native,no_native,&numeric_closing_syntax}
};
inline constexpr operand_semantic_description numeric_operand_meanings{
  numeric_operand_rules,3,numeric_operand_bindings,3
};

} // namespace ogi_phylo::larch3::numeric_grammar
