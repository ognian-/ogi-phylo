#pragma once
#include "larch3_grammar.hpp"

namespace ogi_phylo::larch3::grammar_detail {
struct native_chart_part_syntax {
  object_query query{};uint8_t names{},numbers{};
  ckit::grammar::token_range name_ranges[2]{},expressions[3]{};
  ckit::span problem{};
};
bool native_chart_part_query(object_query) noexcept;
uint8_t native_chart_part_command_names(object_query) noexcept;
uint8_t native_chart_part_command_numbers(object_query) noexcept;
const char* native_chart_part_command_name(object_query) noexcept;
const char* native_chart_part_command_signature(object_query) noexcept;
const char* native_chart_part_number_error(object_query,size_t,uint64_t) noexcept;
ckit::grammar::status recognize_native_chart_part_command(ckit::context&,size_t,size_t,native_chart_part_syntax&) noexcept;
const ckit::grammar::semantic_description& native_chart_part_semantics() noexcept;
} // namespace ogi_phylo::larch3::grammar_detail
