#pragma once
#include <ogi_phylo/rs_fold.hpp>
#include <ogi/utility.hpp>

namespace ogi_phylo {
struct rs_fold::backing {
  static_assert(sizeof(backing_owner)==sizeof(backing*)&&alignof(backing_owner)==alignof(backing*));
  uint64_t references_{1};memory_budget* memory_{};
  rs_tree observations_{};storage_pool pool_{};leaf_set_store clades_{};
  buffer<rs_fold_node> nodes_{};buffer<rs_fold_partition> partitions_{};
  buffer<rs_fold_slot> slots_{};buffer<uint64_t> alternatives_{},canonical_to_observation_{};
  buffer<rs_partition_ref> root_partitions_{};
  buffer<rs_clade_ref> slot_keys_{};buffer<rs_form_ref> qualified_alternatives_{};
  rs_clade_ref root_clade_{};
  backing_owner parents_[2]{};backing* observation_owner_{};
  uint64_t root_{__UINT64_MAX__},depth_{};rs_fold_metrics metrics_{};
  rs_resolution policy_{rs_resolution::canonical_left_comb};
  bool ready_{},force_collisions_{},union_root_{};
};
} // namespace ogi_phylo
