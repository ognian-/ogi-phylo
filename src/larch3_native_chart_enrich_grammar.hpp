#pragma once
#include "larch3_native_chart_portfolio_grammar.hpp"

namespace ogi_phylo::larch3::grammar_detail {
using native_chart_enrich_syntax=native_chart_portfolio_syntax;
inline constexpr size_t chart_enrich_numeric_word=chart_portfolio_numeric_word,
  chart_enrich_count_word=chart_portfolio_count_word,chart_enrich_roots_word=chart_portfolio_roots_word;
const char* native_chart_enrich_command_signature() noexcept;
const char* native_chart_enrich_number_error(size_t,uint64_t) noexcept;
ckit::grammar::status recognize_native_chart_enrich_command(ckit::context&,size_t,size_t,native_chart_enrich_syntax&) noexcept;
const ckit::grammar::semantic_description& native_chart_enrich_semantics() noexcept;
} // namespace ogi_phylo::larch3::grammar_detail
