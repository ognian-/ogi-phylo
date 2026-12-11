#pragma once

#include "larch3_grammar.hpp"

namespace matsen::larch3::grammar_detail {

// Name spans in words 1–4, count in 5, argument ranges/values in 6–9,
// quoted plan extent in 10, and the resolved witness bit in 11.
inline constexpr size_t topology_certify_count_word = 5;
inline constexpr size_t topology_certify_numeric_word = 6;
inline constexpr size_t topology_certify_plan_word = 10;
inline constexpr size_t topology_certify_witness_word = 11;

inline constexpr bool topology_receipt_query(object_query query) noexcept {
  return query == object_query::topology_certify || query == object_query::topology_verify;
}

struct topology_certify_syntax {
  ckit::grammar::token_range source{}, arguments[4]{}, plan{};
  size_t argument_count{};
  ckit::span problem{};
  bool verify{}, witness{};
};

ckit::grammar::status recognize_topology_certify(ckit::context&,size_t,size_t,
                                                topology_certify_syntax&) noexcept;
const ckit::grammar::semantic_description& topology_certify_semantics() noexcept;
const char* topology_certify_signature(bool verify = false) noexcept;

} // namespace matsen::larch3::grammar_detail
