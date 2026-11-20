#pragma once
#include "larch3_grammar.hpp"

namespace ogi_phylo::larch3::grammar_detail {
inline constexpr size_t chart_portfolio_numeric_word=8,chart_portfolio_count_word=12,chart_portfolio_roots_word=7;
struct native_chart_portfolio_syntax {
  ckit::grammar::token_range names[3]{},roots{},expressions[4]{};uint8_t numbers{};
  ckit::span problem{};
};
struct native_chart_portfolio_root_list {uint64_t values[8]{};size_t count{};};
const char* native_chart_portfolio_command_signature() noexcept;
const char* native_chart_portfolio_number_error(size_t,uint64_t) noexcept;
// Quoted 1..8 comma-separated decimal runtime IDs, with optional whitespace.
// Order and repeated roots remain explicit. Failure preserves OUT.
const char* decode_native_chart_portfolio_roots(ckit::text_view,native_chart_portfolio_root_list&) noexcept;
ckit::grammar::status recognize_native_chart_portfolio_command(ckit::context&,size_t,size_t,native_chart_portfolio_syntax&) noexcept;
const ckit::grammar::semantic_description& native_chart_portfolio_semantics() noexcept;
} // namespace ogi_phylo::larch3::grammar_detail
