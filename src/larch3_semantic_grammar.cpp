#include "larch3_grammar.hpp"

namespace ogi_phylo::larch3::grammar_detail {
namespace {
using namespace ckit::grammar;
constexpr requirement inputs[]{
  {syntax_key, false}, {command_key, true}
};
constexpr predicate quoted[]{
  {0, 0, __UINT64_MAX__, constant_kind},
  {0, initializer_word, __UINT64_MAX__, uint64_t(initializer::quoted_path)}
};
constexpr predicate alias[]{
  {0, 0, __UINT64_MAX__, constant_kind},
  {0, initializer_word, __UINT64_MAX__, uint64_t(initializer::alias)}
};
constexpr predicate numeric[]{
  {0, 0, __UINT64_MAX__, constant_kind},
  {0, initializer_word, __UINT64_MAX__, uint64_t(initializer::numeric)}
};
// Native actions only prepare values. The grammar owns prerequisite reads,
// initializer/type selection and final semantic output publication. Alias is
// intentionally a separate inferred-type clause, not numeric coercion.
constexpr clause clauses[]{
  {quoted, 2, 0, 0, {}, false, true, 0},
  {alias, 2, 1, 0, {}, false, true, 0},
  {numeric, 2, 2, 0, {}, false, true, 0}
};
constexpr semantic_description declaration{
  inputs, 2, clauses, 3, command_key, ckit::fact_domain::semantic
};
constexpr binary_semantic_binding arithmetic[]{
  {1, uint16_t(arithmetic_action::add)},
  {2, uint16_t(arithmetic_action::subtract)},
  {3, uint16_t(arithmetic_action::multiply)}
};
constexpr binary_semantic_description numeric_arithmetic{arithmetic, 3};
}

ckit::grammar::semantic_description const& constant_semantics() noexcept {
  return declaration;
}

ckit::grammar::binary_semantic_description const& numeric_semantics() noexcept {
  return numeric_arithmetic;
}

} // namespace ogi_phylo::larch3::grammar_detail
