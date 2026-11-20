#pragma once
#include "larch3_grammar.hpp"

namespace ogi_phylo::larch3::grammar_detail {
// Three exact object names in words1..6, original ROOT/ENRICH/VARIANTS
// expressions/values7..9, numeric count10, query13 and predecessor environment14.
struct native_chart_context_syntax {
  ckit::grammar::token_range names[3]{},expressions[3]{};uint8_t numbers{};
  ckit::span problem{};
};
const char* native_chart_context_command_signature() noexcept;
const char* native_chart_context_number_error(size_t,uint64_t) noexcept;
ckit::grammar::status recognize_native_chart_context_command(ckit::context&,size_t,size_t,native_chart_context_syntax&) noexcept;
const ckit::grammar::semantic_description& native_chart_context_semantics() noexcept;
} // namespace ogi_phylo::larch3::grammar_detail
