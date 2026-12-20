#pragma once

#include "topology_family_pairs.hpp"

namespace matsen::family {

struct clause_report {
  natural count{};
  size_t splits{}, leaves{}, forced{}, clauses{};
};

struct clause_visitor {
  void* ctx{};
  bool (*visit)(void*, const symbolic_result&, symbolic_masks forbidden, natural mass) noexcept{};
};

// Each rejected probe cell excludes one conjunction. Count the complement
// of their union, optionally intersecting it with extra one-based binary
// site decisions. forced counts new clade decisions before the first split.
// Each nonempty disjoint cell is borrowed for the duration of visit only.
bool clause_count(topology_bound_input input, symbolic_masks required, symbolic_masks forbidden,
                  const buffer<joint_pair>& selected, const buffer<uint8_t>& rejected, family_math&,
                  memory_budget&, topology_bound_meter&, clause_report&, error&,
                  const buffer<uint64_t>* need = nullptr, const buffer<uint64_t>* avoid = nullptr,
                  const clause_visitor* visitor = nullptr) noexcept;

}  // namespace matsen::family
