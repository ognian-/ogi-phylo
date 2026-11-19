#pragma once

#include "larch3_grammar.hpp"

namespace ogi_phylo::larch3::grammar_detail {
// Retained native charts use the ordinary stats command owner: name spans1..4,
// number count5, original expression ranges/values6..10, query13 and environment14.
struct native_chart_syntax {
  object_query query{};uint8_t names{},numbers{};
  ckit::grammar::token_range name_ranges[2]{},expressions[5]{};
  ckit::span problem{};
};
bool native_chart_query(object_query) noexcept;
uint8_t native_chart_command_names(object_query) noexcept;
const char* native_chart_command_name(object_query) noexcept;
const char* native_chart_command_signature(object_query) noexcept;
ckit::grammar::status recognize_native_chart_command(ckit::context&,size_t,size_t,
                                                    native_chart_syntax&) noexcept;
const ckit::grammar::semantic_description& native_chart_semantics() noexcept;
} // namespace ogi_phylo::larch3::grammar_detail
