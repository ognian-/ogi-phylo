#pragma once

#include "larch3_grammar.hpp"

namespace matsen::larch3::grammar_detail {

struct topology_bound_syntax {
  object_query query{};
  ckit::grammar::token_range names[2]{}, expressions[2]{};
  ckit::span problem{};
};

inline constexpr bool topology_bound_query(object_query query) noexcept {
  return query == object_query::topology_bound || query == object_query::topology_bound_witness;
}

inline constexpr uint8_t topology_bound_names(object_query query) noexcept {
  return query == object_query::topology_bound_witness ? 2 : 1;
}

ckit::grammar::status recognize_topology_bound(ckit::context&,size_t,size_t,topology_bound_syntax&) noexcept;
const ckit::grammar::semantic_description& topology_bound_semantics() noexcept;

} // namespace matsen::larch3::grammar_detail
