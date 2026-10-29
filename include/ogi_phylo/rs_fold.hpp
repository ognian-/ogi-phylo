#pragma once

#include <ogi_phylo/rs_tree.hpp>
#include <ogi_phylo/leaf_set.hpp>

namespace ogi_phylo {
// A node FORM has a clade key and an explicit OR of partitions. A partition
// takes every slot; a slot chooses only from its listed same-clade forms.
// Equal clade keys never imply permission to use every form for that clade.
struct rs_fold_node {
  leaf_set_handle clade{};
  uint64_t partitions_begin{},partition_count{},logical_leaf{__UINT64_MAX__};
};
struct rs_fold_partition {uint64_t slots_begin{},slot_count{};};
struct rs_fold_slot {leaf_set_handle clade{};uint64_t alternatives_begin{},alternative_count{};};
struct rs_fold_metrics {
  rs_status status{rs_status::unavailable};
  rs_score_metrics observations{};
  uint64_t nodes{},partitions{},slots{},alternatives{},logical_leaves{},classes{};
  uint64_t contracted_unaries{},condensed_stars{},auxiliary_nodes{},work{};
  bool prepared{};
};
enum class rs_compatibility : uint8_t { unknown, compatible, reference_identity, reference_states, leaf_names, masks, policy };
struct rs_compat_metrics {
  rs_status status{rs_status::unavailable};
  rs_compatibility reason{rs_compatibility::unknown};
  uint64_t work{},names_checked{},payload_pairs{},entries_checked{},reference_sites{},reference_identity_bytes{},cache_hits{},cache_probes{};
  bool completed{},compatible{};
};

// Owned canonical fixed-fold carrier over original raw TREE observations.
// Logical ranks use byte-exact full-name order. Expand each condensed source
// leaf into its independent-terminal free star, order disjoint slots by their
// lexical leaf sets, then resolve by a LEFT comb. This changes the objective
// for a multifurcation; it is distinct from the native-multiway control.
// Contract transparent FREE unary forms, including a unary real display root,
// before emitting forms. The fixed reference UA is a separate retained closure
// policy and is never contracted or introduced as a free form.
//
// Stage2 ingestion produces one partition and one alternative in each slot.
// score() scores exactly that single display, rejecting genuine choices; it is
// not a joint chart or an optimizer over grammar alternatives. No serialization
// or ordinary graph merger semantics are changed. All sources may retire after
// successful initialization. The private budget outlives this owner and scores
// are serial operations on that budget.
class rs_fold {
  struct backing;
  backing* storage_{};
  // Empty accessors keep safe unavailable records without dynamic singletons;
  // these default objects allocate no payload.
  rs_tree unavailable_observations_{};
  rs_fold_metrics unavailable_metrics_{};
  bool attempted_{};
 public:
  rs_fold() noexcept=default;
  ~rs_fold();
  rs_fold(const rs_fold&)=delete;
  rs_fold& operator=(const rs_fold&)=delete;
  bool initialize(const graph&,const load_options&,rs_limits,rs_fold_metrics&,error&) noexcept;
  // O(1), no payload copy. Native backing budget outlives ALL aliases. Retain
  // and release are serial; scores can use independent private scratch.
  // A share from a borrowed workspace view stays workspace-lifetime bounded,
  // although the original named source slot may retire.
  bool share_from(const rs_fold&,error&) noexcept;
  bool shares_backing(const rs_fold&) const noexcept;
  uint64_t reference_count() const noexcept;
  // Exact canonical name/reference/mask/policy comparison, independent of
  // topology/class IDs. Query-local cache hashes never establish equality.
  bool compatible_with(const rs_fold&,memory_budget& scratch,rs_limits,rs_compat_metrics&,error&) const noexcept;
  bool score(rs_limits,rs_score_metrics&,error&,memory_budget* scratch=nullptr) const noexcept;
  bool usable() const noexcept;
  uint64_t root() const noexcept;
  const rs_fold_metrics& metrics() const noexcept;
  const rs_tree& observations() const noexcept;
  uint64_t node_count() const noexcept;
  uint64_t partition_count() const noexcept;
  uint64_t slot_count() const noexcept;
  uint64_t alternative_count() const noexcept;
  const rs_fold_node* node(uint64_t) const noexcept;
  const rs_fold_partition* partition(uint64_t) const noexcept;
  const rs_fold_slot* slot(uint64_t) const noexcept;
  uint64_t alternative(uint64_t) const noexcept;
  byte_view name(uint64_t canonical_leaf) const noexcept;
  bool mask(uint64_t canonical_leaf,uint64_t one_based_site,uint8_t&,error&) const noexcept;
  leaf_set_cursor begin_clade(uint64_t form) const noexcept;
  bool next_clade(leaf_set_cursor&,uint64_t& canonical_leaf) const noexcept;
};
} // namespace ogi_phylo
