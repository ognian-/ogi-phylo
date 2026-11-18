#pragma once
#include <ogi_phylo/rs_induced_grammar.hpp>
namespace ogi_phylo::rs_induced_search_detail {
struct access {
  static const rs_fold* observations(const rs_induced_grammar&) noexcept;
  static const memory_budget* owner(const rs_induced_grammar&) noexcept;
};
}
