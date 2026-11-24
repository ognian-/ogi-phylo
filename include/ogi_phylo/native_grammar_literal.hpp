#pragma once
#include <ogi_phylo/native_grammar_patch.hpp>

namespace ogi_phylo {
inline constexpr uint64_t native_grammar_literal_none=__UINT64_MAX__;
inline constexpr uint64_t native_grammar_literal_max_rows=128;

// An actual Current child group and one actual attached inner alternative.
// The region is proper: neither reference UA nor a full-universe unary port.
struct native_grammar_literal_port {
  uint64_t parent{},clade{},anchor{};
};
// Exactly one coordinate is present. CURRENT is an actual runtime Current node;
// ROW is a child-before-parent row ordinal in the same immutable descriptor.
struct native_grammar_literal_ref {
  uint64_t current{native_grammar_literal_none},row{native_grammar_literal_none};
};
struct native_grammar_literal_row {
  // Diagnostic literal-graph node ID, never a payload/canonical identity.
  uint64_t origin{},first{},count{};
};
struct native_grammar_literal_witness {
  uint64_t parent{},child{},clade{};
  // Optional actual edge ID for capture/creator accounting. Build validates the
  // resolved parent/group/child tuple, not this historical physical coordinate.
  uint64_t captured{native_grammar_literal_none};
};
// Borrowed immutable resolved construction descriptor. All Current coordinates
// refer to CURRENT. It is not a portable replay lease or an extensional frozen
// family: referenced nodes retain their complete Current OR alternatives.
struct native_grammar_literal_view {
  const graph* current{};
  native_grammar_literal_port port{};
  native_grammar_literal_ref root{};
  const native_grammar_literal_row* rows{};size_t row_count{};
  const native_grammar_literal_ref* children{};size_t child_count{};
  const native_grammar_literal_witness* witnesses{};size_t witness_count{};
};
enum class native_grammar_literal_refusal : uint8_t {
  none,source_canonical_duplicate,insufficient_current_family,
  repeated_literal_identity,forbidden_ancestor,unsupported_observation,
  incompatible_region,capacity
};
struct native_grammar_literal_limits {
  uint64_t max_source_nodes{1000000},max_source_edges{4000000};
  uint64_t max_literal_nodes{1000000},max_literal_edges{4000000};
  uint64_t max_output_nodes{1000128},max_output_edges{4001024};
  // Planning visits include reused frontier nodes; required child edges plus
  // the prospective attachment count against MAX_PLAN_EDGES. Neither is WORK.
  uint64_t max_plan_nodes{32},max_plan_edges{256};
  uint64_t max_work{3200000000ULL};
  // Every operative limit is positive finite. MAX_PLAN_NODES<=128 and
  // MAX_PLAN_EDGES<=1024; all allocation/count/ID arithmetic is checked.
};
struct native_grammar_literal_preparation_report {
  uint64_t nodes{},edges{},named_leaves{},work{},copy_bytes{},total_ns{};
  uint64_t validation_ns{},set_node_visits{},set_ns{};
  uint64_t plan_calls{},build_calls{},plan_work{},build_work{};
  bool attempted{},prepared{},cancelled{};
};
struct native_grammar_literal_plan_report {
  uint64_t literal_root{},planned_nodes{},productions{},reused_subtrees{},required_edges{},witness_edges{};
  uint64_t blocker_node{native_grammar_literal_none},blocker_origin{native_grammar_literal_none};
  uint64_t work{},copy_bytes{},total_ns{};
  native_grammar_literal_refusal refusal{};
  bool attempted{},completed{},changed{},cancelled{};
};
struct native_grammar_literal_build_report : native_grammar_patch_report {
  uint64_t production_nodes[native_grammar_literal_max_rows]{};
  uint64_t production_count{};
  native_grammar_literal_refusal refusal{};
  bool old_parses_preserved{},old_payload_preserved{},acyclic{};
};

class native_grammar_literal_preparation;
struct native_grammar_literal_witness_report {
  uint64_t witness_nodes{},witness_edges{},selected_edges{},work{},copy_bytes{},total_ns{};
  bool attempted{},completed{},member{},maps_ready{},observations_verified{},cancelled{};
};
// One coherent FULL rooted derivation of WITNESS in Current, not independent
// same-clade matches. Maps are owned; both immutable graphs/providers remain
// alive for every use. No genotype/score or free-exterior price is certified.
class native_grammar_literal_witness_map {
  friend class native_grammar_literal_preparation;
  memory_budget& memory_;buffer<uint64_t> nodes_,edges_;buffer<uint8_t> proper_;
  const graph* current_{};const graph* witness_{};bool ready_{};
 public:
  explicit native_grammar_literal_witness_map(memory_budget& memory) noexcept:
    memory_{memory},nodes_{memory},edges_{memory},proper_{memory}{}
  native_grammar_literal_witness_map(const native_grammar_literal_witness_map&)=delete;
  native_grammar_literal_witness_map& operator=(const native_grammar_literal_witness_map&)=delete;
  void reset() noexcept;
  bool usable() const noexcept {return ready_;}
  const uint64_t* nodes() const noexcept {return ready_?nodes_.data():nullptr;}
  size_t node_count() const noexcept {return ready_?nodes_.size():0;}
  const uint64_t* edges() const noexcept {return ready_?edges_.data():nullptr;}
  size_t edge_count() const noexcept {return ready_?edges_.size():0;}
  // Exact bound graph object identities required. A proper WITNESS carrier's
  // actual incoming selected Source edge supplies parent/group/anchor. Proper
  // eligibility is precomputed and capture-paid; this lookup is O(1). Whole-
  // universe roots/unary chains refuse. No scalar score is accepted or emitted.
  bool port(const graph& current,const graph& witness,uint64_t witness_carrier,
      native_grammar_literal_port&,error&) const noexcept;
};
// Owns only bounded descriptor data. The literal graph can retire after a
// successful plan; Current runtime references retain meaning only against their
// original immutable Current. Memory outlives the plan. No score is retained.
class native_grammar_literal_plan {
  friend class native_grammar_literal_preparation;
  memory_budget& memory_;
  buffer<native_grammar_literal_row> rows_;
  buffer<native_grammar_literal_ref> children_;
  buffer<native_grammar_literal_witness> witnesses_;
  const graph* current_{};native_grammar_literal_port port_{};
  native_grammar_literal_ref root_{};bool ready_{};
 public:
  explicit native_grammar_literal_plan(memory_budget& memory) noexcept:
    memory_{memory},rows_{memory},children_{memory},witnesses_{memory}{}
  native_grammar_literal_plan(const native_grammar_literal_plan&)=delete;
  native_grammar_literal_plan& operator=(const native_grammar_literal_plan&)=delete;
  void reset() noexcept;
  bool usable() const noexcept {return ready_;}
  native_grammar_literal_view view() const noexcept;
};

// One immutable Current epoch. Borrowed Current/provider outlive this owner and
// every joined call. OWNER and QUERY are distinct finite providers, different
// from Current; plans/literal inputs/output also use distinct mutable providers.
// Inputs/providers cannot be externally mutated or reentered during a call.
// All preparation, plans, refused prefixes and builds share MAX_WORK for this
// owner lifetime; MAX_CALL_WORK only narrows the remaining allowance. Inspect
// reports are cumulative. Validation/finalization have graph/provider caps and
// separately measured time; unexposed internal validator work is not fabricated
// as fully metered numerical WORK. Exact set radix visits are separately counted.
class native_grammar_literal_preparation {
  struct state;state* state_{};memory_budget* memory_{};
 public:
  native_grammar_literal_preparation() noexcept=default;
  ~native_grammar_literal_preparation();
  native_grammar_literal_preparation(const native_grammar_literal_preparation&)=delete;
  native_grammar_literal_preparation& operator=(const native_grammar_literal_preparation&)=delete;
  void reset() noexcept;
  bool initialize(const graph& current,memory_budget& owner,memory_budget& query,
      native_grammar_literal_limits,native_grammar_literal_preparation_report&,
      error&,ogi::stop_token={},uint64_t max_call_work=__UINT64_MAX__) noexcept;
  bool inspect(native_grammar_literal_preparation_report&,error&) const noexcept;

  // Check full original reference/named-leaf observations and find ONE complete
  // whole-WITNESS rooted membership derivation at Current's actual UA root.
  // Internal WITNESS assignments are not observations. Stable node/group/edge
  // traversal selects a coherent embedding; requested regional ports are then
  // obtained from that same mapping, never independent clade lookups. Every
  // attempt revokes an older map. True completed nonmembership has member=false
  // and no usable map; cap/error/cancellation returns false without authority.
  // Map ownership is distinct from inputs/preparation/QUERY. Every attempt
  // resets the report and revokes an older map, including config refusal.
  // Shares owner WORK.
  bool capture_witness(const graph& current,const graph& witness,
      native_grammar_literal_witness_map&,memory_budget& query,
      native_grammar_literal_witness_report&,error&,ogi::stop_token={},
      uint64_t max_call_work=__UINT64_MAX__) noexcept;

  // LITERAL is an ordinary reference-UA TREE, either whole-endpoint or regional.
  // Only the descendant subtree at LITERAL_ROOT is consumed; its local UA is
  // never a production. Reference bytes and every reached singleton leaf's exact
  // name/absolute genome map bijectively to PORT's Current leaf set. Internal
  // literal genomes/labels/scores are ignored. Unary/hard-nary arities remain
  // literal. No whole-graft admission or supplied future TARGET is required.
  //
  // Sufficient Current membership preserves all OR extras and captures actual
  // witness edges, including the anchor attachment. Kind/genome/named-partition
  // identity, canonical sufficiency and ancestor exclusion stay checked; new
  // identities/payload use PORT.anchor, without salt or old-family completion.
  // Any plan attempt first resets its report and output, including an old
  // successful view and even on config/provider refusal. True means completed
  // and usable, for both changed and represented (zero-row) plans. Canonical
  // unsupported/cap/invalid/cancelled cases return false with no usable view.
  // A false/capped plan grants no usable view; reset blocker diagnostics in the
  // report identify only a concrete insufficient-key refusal, never a score.
  bool plan(const graph& current,const graph& literal,uint64_t literal_root,
      native_grammar_literal_port,native_grammar_literal_plan&,memory_budget& query,
      native_grammar_literal_plan_report&,error&,ogi::stop_token={},
      uint64_t max_call_work=__UINT64_MAX__) noexcept;

  // RESOLVED.current must equal &CURRENT by exact graph-object identity.
  // Build the explicit RESOLVED rows, without replanning a different donor or
  // rediscovering a different witness. This seam lets endpoint fixed recipes
  // resolve their own Base/creator coordinates before calling the same builder.
  // Validate proper actual port/anchor, every required witness tuple, disjoint
  // exact child coverage, row ordering and canonical/cycle guards again. Row
  // extents must exactly cover CHILDREN without gaps/overlap; all rows must be
  // reachable from ROOT, whose named leaf set equals the actual port region.
  // Preserve old IDs/payload/observations/span; new rows copy Current anchor
  // genome/metadata and encode consistent transitions. No shared/intermediate
  // canonical completion, whole assignment, value/prediction or publication is
  // performed. Completed flags certify old span/literal payload and acyclicity.
  // Complete unchanged admission leaves fresh OUTPUT empty and sets
  // completed=true/changed=false; Current supplies that unchanged result.
  // Partial admitted output is destroy-only. Fresh OUTPUT/provider differs from every input/preparation,
  // plan storage and QUERY; all descriptor borrows remain live/immutable.
  bool build(const graph& current,const native_grammar_literal_view& resolved,
      graph& output,const load_options&,memory_budget& query,
      native_grammar_literal_build_report&,error&,ogi::stop_token={},
      uint64_t max_call_work=__UINT64_MAX__) noexcept;
};
} // namespace ogi_phylo
