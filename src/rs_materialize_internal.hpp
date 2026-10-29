#pragma once
#include <ogi_phylo/rs_fold.hpp>

namespace ogi_phylo::rs_materialize_detail {
// A copied, ordinary selected tree. References are used only while snapshotting;
// the emitter consumes numeric topology and retains only carrier observations.
struct node {
  rs_form_ref ref{};
  uint64_t logical_leaf{__UINT64_MAX__},children_begin{},child_count{};
  bool candidate{};
};
struct tree {
  buffer<node> nodes;buffer<uint64_t> children;
  explicit tree(memory_budget& memory) noexcept:nodes{memory,true},children{memory,true}{}
};
} // namespace ogi_phylo::rs_materialize_detail
