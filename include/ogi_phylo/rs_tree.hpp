#pragma once

#include <ogi_phylo/graph.hpp>

namespace ogi_phylo {
namespace rs_local_ordinary_detail {struct source_access;}

enum class rs_status : uint8_t { unavailable, ready, complete, incomplete, invalid, unsupported };
// Stage 1 scores the original multiway display. Canonical binary resolution
// and alternative-display grammars are separate, later operations.
enum class rs_resolution : uint8_t { native_multiway, canonical_left_comb, fixed_binary };
struct rs_limits {
  // Adapter/scorer inspected reference/name bytes, mutation/allele records,
  // logical mask lookups, hash probes/comparisons, traversal and DP child/state
  // cells. Fold normalization also counts clade union/comparison and emitted
  // form/slot visits as units, excluding the stores' internal radix probes.
  // Each call has its own cap. Allocation/zero-fill and the existing
  // validate_semantics precondition pass are outside this kernel-work counter;
  // source graph bounds and the private byte budget separately constrain them.
  // A mask lookup is one unit, excluding its bounded sparse binary-search
  // probes; this is an algorithm-work cap, not a hard CPU-instruction cap.
  // Sparse class construction counts payload/entry, transpose, class-index
  // probe and exact deviation-pair comparison cells under the same cap.
  // Sparse row preparation counts state updates, snapshots and fallible sort
  // comparisons; sorting's constant-size ID moves are not separate units.
  uint64_t max_work{100000000};
};
struct rs_score_metrics {
  rs_status status{rs_status::unavailable};
  rs_resolution resolution{rs_resolution::native_multiway};
  uint64_t nodes{}, edges{}, physical_leaves{}, logical_leaves{}, payloads{};
  // Scores are valid only when completed; failure clears both totals.
  uint64_t sites{}, classes{}, observation_entries{}, work{}, score{}, ua_score{};
  // Initialization-only phase observations; score-only calls leave these zero.
  // row_scan_work counts dense physical-leaf/site scan cells; sparse rows leave
  // it zero. row_prepare_work includes current-reference setup, traversal,
  // mutation/undo, active maintenance, snapshots/sort and payload interning.
  // row_active_entries counts terminal deviations before payload dedup;
  // row_state_updates counts successful forward/undo calls, including no-ops.
  // The row byte fields record individual capacity charges observed during
  // the phase, including headers, not phase peaks. All row scratch retires
  // before classes; overall budget peaks include growth overlap/stack/undo.
  // pattern_entries counts unique-payload deviation records once; probes count
  // every examined class-index bucket, comparisons count exact record pairs.
  // pattern_scratch_bytes is incremental live helper scratch high-water,
  // including allocation headers, not the whole observation owner's peak.
  uint64_t row_scan_work{},pattern_work{},pattern_entries{},pattern_probes{},
           pattern_comparisons{},pattern_scratch_bytes{};
  uint64_t row_prepare_work{},row_active_entries{},row_state_updates{},
           row_sort_comparisons{},row_peak_active{},row_state_bytes{},
           row_active_bytes{},row_snapshot_bytes{};
  bool prepared{}, completed{};
};
struct rs_site_class {
  uint64_t representative_site{}, weight{}, hash{};
  uint8_t reference{}; // A,C,G,T = 0,1,2,3; part of the exact class key.
  // hash is diagnostic/private to this owner, not a persisted pattern identity.
};

// An owned, immutable observation seam for one fixed raw-observation TREE.
// Raw edge allele lists are authoritative: omission inherits the parent mask,
// an explicit four-state list is missing, and an empty list is unsupported.
// The caller must supply original observations, never a graph whose Fitch,
// merge or import pipeline has already replaced them by chosen singleton labels.
// Graph format alone cannot establish that provenance. initialize rejects DAGs,
// every explicit root_boundary option, nonreference UA and anything other than
// one UA attachment child. Reference A/C/G/T spelling is case insensitive.
//
// All complete sample names are copied. A condensed source leaf denotes a free
// star at its original attachment, with independent logical terminal labels and
// one shared immutable observation payload. The complete sample list takes
// precedence over its compatibility view; that view is only a fallback when
// the list is absent, never an additional logical leaf. Binary resolution, witnesses and serialization
// are not supplied here; native serialization currently loses condensed names.
// The private budget must outlive this owner; no source graph/view is retained.
class rs_tree {
  friend class rs_fold;
  friend struct rs_local_ordinary_detail::source_access;
  struct tree_node { uint64_t children_begin{}, children_count{}, payload{__UINT64_MAX__}, names{}; };
  struct mask_entry { uint64_t site{}; uint8_t mask{}; };
  struct observation_payload { uint64_t begin{}, count{}, hash{}; };
  struct logical_leaf { uint64_t node{}, payload{}; text_ref name{}; };
  memory_budget* memory_{};
  buffer<tree_node> nodes_{};
  buffer<uint64_t> children_{}, topological_{}, physical_{}, site_classes_{};
  buffer<mask_entry> entries_{};
  buffer<observation_payload> payloads_{};
  buffer<logical_leaf> leaves_{};
  buffer<uint8_t> names_{}, reference_{},reference_identity_{};
  buffer<rs_site_class> classes_{};
  uint64_t root_{}, ua_{}, edges_{};
  bool attempted_{}, ready_{};

  uint8_t payload_mask(uint64_t, uint64_t) const noexcept;
  bool prepare_site_classes(bool force_collisions,rs_limits,rs_score_metrics&,error&) noexcept;
  // Private exact representation copy. Class IDs and sparse observation
  // payloads retain their original identity; no graph/provider is retained.
  bool clone_exact(const rs_tree&,memory_budget&,rs_limits,uint64_t& work,
      bool& cancelled,uint64_t& copied,error&,ogi::stop_token) noexcept;
  void summary(rs_score_metrics&) const noexcept;
 public:
  rs_tree() noexcept = default;
  rs_tree(const rs_tree&) = delete;
  rs_tree& operator=(const rs_tree&) = delete;
  bool initialize(const graph&, const load_options&, rs_limits, rs_score_metrics&, error&) noexcept;
  bool score(rs_limits, rs_score_metrics&, error&) const noexcept;
  bool usable() const noexcept { return ready_; }
  uint64_t leaf_count() const noexcept { return ready_ ? leaves_.size() : 0; }
  uint64_t physical_leaf_count() const noexcept { return ready_ ? physical_.size() : 0; }
  uint64_t payload_count() const noexcept { return ready_ ? payloads_.size() : 0; }
  uint64_t site_count() const noexcept { return ready_ ? reference_.size() : 0; }
  uint64_t class_count() const noexcept { return ready_ ? classes_.size() : 0; }
  byte_view name(uint64_t logical_leaf) const noexcept;
  // Opaque original reference ID, byte-exact for compatibility. Empty differs
  // from nonempty; linear sites remain 1..site_count in that reference.
  byte_view reference_identity() const noexcept;
  uint64_t payload_id(uint64_t logical_leaf) const noexcept;
  bool mask(uint64_t logical_leaf, uint64_t one_based_site, uint8_t&, error&) const noexcept;
  // Exact sparse singleton projection check for ordinary mutable-tree intake.
  // The raw observation payload remains authoritative; ambiguity is refused.
  bool matches_genome(uint64_t,const genome_store&,genome_handle,rs_limits,uint64_t& work,bool&,error&) const noexcept;
  uint64_t site_class(uint64_t one_based_site) const noexcept;
  const rs_site_class* class_info(uint64_t) const noexcept;
};

} // namespace ogi_phylo
