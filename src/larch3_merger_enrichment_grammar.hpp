#pragma once
#include "larch3_grammar.hpp"

namespace ogi_phylo::larch3::grammar_detail {
struct merger_enrichment_syntax {
  object_query query{};uint8_t names{},numbers{};
  ckit::grammar::token_range name_ranges[4]{},expressions[4]{};
  ckit::span problem{};
};
bool merger_enrichment_query(object_query) noexcept;
uint8_t merger_enrichment_command_names(object_query) noexcept;
uint8_t merger_enrichment_command_numbers(object_query) noexcept;
size_t merger_enrichment_number_word(object_query) noexcept;
size_t merger_enrichment_count_word(object_query) noexcept;
const char* merger_enrichment_command_name(object_query) noexcept;
const char* merger_enrichment_command_signature(object_query) noexcept;
const char* merger_enrichment_number_error(object_query,size_t,uint64_t) noexcept;
ckit::grammar::status recognize_merger_enrichment_command(ckit::context&,size_t,size_t,merger_enrichment_syntax&) noexcept;
const ckit::grammar::semantic_description& merger_enrichment_semantics() noexcept;
} // namespace ogi_phylo::larch3::grammar_detail
