#pragma once

#include <ogi_phylo/spr.hpp>

namespace ogi_phylo {

// Stable WORK coordinates. A fresh production appears only on the after side.
inline constexpr uint64_t grammar_fresh_production = spr_no_id;
struct grammar_production_arc {
  uint64_t parent{}, child{};
};
struct grammar_production_removal {
  uint64_t edge{};
  grammar_production_arc arc{};
};
// Sparse child-production substitution. All child links outside this delta
// remain exactly as they were. The only possible retired row is the binary
// source junction. Its surviving child becomes a direct child of its parent.
struct grammar_production_edit {
  const working_tree* working{};
  uint64_t donor{}, receiver{}, source_parent{}, receiver_parent{};
  uint64_t retired{spr_no_id}, bridge{spr_no_id}, grown_under{};
  grammar_production_removal before[4]{};
  grammar_production_arc after[4]{};
  uint32_t before_count{}, after_count{};
  uint64_t ancestor_steps{};
};

// Compile an intact donor and the incoming edge of RECEIVER against the
// current rooted TREE. The reference UA stays fixed. An actual edit resolves
// fresh WORK IDs through begin_grammar_trial, which compiles on its own current
// basis. The diagnostic delta is a snapshot and has no execution authority.
// On refusal the caller's delta is unchanged.
bool plan_grammar_production_edit(const working_tree&,uint64_t donor,uint64_t receiver,
                                  grammar_production_edit&,error&) noexcept;

} // namespace ogi_phylo
