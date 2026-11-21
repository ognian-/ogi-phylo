#pragma once
#include "larch3_native_chart_portfolio_grammar.hpp"

namespace ogi_phylo::larch3::grammar_detail {
inline constexpr size_t chart_join_roots_word=7,chart_join_count_word=12;
struct native_chart_join_syntax {
  ckit::grammar::token_range names[3]{},carriers{};ckit::span problem{};
};
const char* native_chart_join_command_signature() noexcept;
ckit::grammar::status recognize_native_chart_join_command(ckit::context&,size_t,size_t,native_chart_join_syntax&) noexcept;
const ckit::grammar::semantic_description& native_chart_join_semantics() noexcept;
} // namespace ogi_phylo::larch3::grammar_detail
