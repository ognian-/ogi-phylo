#pragma once
#include <ogi_phylo/graph.hpp>

namespace ogi_phylo {
enum class native_grammar_reassociation : uint8_t {a_with_c,b_with_c};
enum class native_grammar_patch_kind : uint8_t {three_block,four_block,donor_join,donor_fragment};
enum class native_grammar_patch_stop : uint8_t {none,source_limit,output_limit,work_limit,memory_limit,cancelled,unsupported,invalid};
enum class native_grammar_patch_root_action : uint8_t {unavailable,created,represented,family_union};
struct native_grammar_patch_block {uint64_t parent{},clade{};};
// ROOT is an actual child alternative of (PARENT,CLADE). NESTED_EDGE is an
// actual ROOT -> INNER production. ROOT is a strict proper region, excluding
// all-taxa roots and unary chains with the complete Source leaf set.
// ROOT and INNER each have exactly two child
// groups. A/B are INNER's groups in ascending stored clade order; C is ROOT's
// other group. Each letter retains every alternative of that complete family.
struct native_grammar_patch_request {
 uint64_t parent{},clade{},root{},nested_edge{};
 native_grammar_reassociation reassociation{native_grammar_reassociation::a_with_c};
 native_grammar_patch_kind kind{native_grammar_patch_kind::three_block};
 uint64_t second_nested_edge{__UINT64_MAX__},topology{};
 native_grammar_patch_block donors[3]{};
};
// DONOR_JOIN adds one binary root from two complete actual Current groups in
// DONORS. They are nonempty/disjoint and cover exactly the captured proper
// region. ROOT is an actual attached binary region root and anchors metadata
// and its absolute genome. Donors retain every alternative. Sufficient
// canonical reuse retains FULL extras. Opt-in region-local union can enlarge
// only an already attached DONOR_JOIN root whose EVERY incoming edge belongs
// to this parent/clade. Other insufficient collisions refuse.
// DONOR_FRAGMENT uses three complete actual groups DONORS[0..2]=A/B/C that
// are nonempty, pairwise disjoint and cover exactly R. TOPOLOGY0/1/2 means
// ((A,B),C)/((A,C),B)/((B,C),A). The two child-before-parent binary connectors
// BOTH use the real attached ROOT's metadata, absolute genome and Base origin.
// Donors need not form a connected old skeleton. Sufficient canonical reuse
// retains full extras; every insufficient root/intermediate collision refuses,
// even when region-local union is enabled. No partial-region H is implied.
// FOUR_BLOCK: nested_edge/second_nested_edge are an UNORDERED pair of actual
// edges forming a connected rooted skeleton on ROOT and their two distinct
// INNER children. All three connectors have two groups; selected edges occupy
// distinct (parent,clade) slots. Unexpanded whole families are A/B/C/D in DFS,
// actual child-clade ascending. Actual skeleton connector metadata/genomes in
// that DFS's postorder anchor the proposed connector postorder; root uses ROOT.
// No identity permutation, salt or canonical completion is attempted.
// Topology0..14 enumerates proper left submasks numerically, left containing
// the least block bit, then left/right form products recursively. A/B/C/D bits
// are1/2/4/8. Descriptor tokens0..3 are blocks;4..6 are postorder rows, root6.
struct native_grammar_four_block_form {uint8_t children[3][2]{};};
bool native_grammar_four_block_topology(uint64_t,native_grammar_four_block_form&,error&) noexcept;
struct native_grammar_patch_limits {
 uint64_t max_source_nodes{1000000},max_source_edges{4000000};
 uint64_t max_output_nodes{1000003},max_output_edges{4000010},max_work{200000000};
 bool allow_region_local_union{};
};
struct native_grammar_patch_report {
 native_grammar_patch_stop stop{native_grammar_patch_stop::none};
 uint64_t old_nodes{},old_edges{},output_nodes{},output_edges{},added_nodes{},added_edges{},added_mutations{};
 uint64_t parent{},clade{},old_root{},old_inner{},root{__UINT64_MAX__},inner{__UINT64_MAX__},attachment_edge{__UINT64_MAX__};
 uint64_t work{},copy_bytes{},set_node_visits{},set_ns{},source_validation_ns{},output_validation_ns{},finalization_ns{},total_ns{};
 uint64_t query_entry_bytes{},query_exit_bytes{},query_peak_bytes{},output_current_bytes{},output_peak_bytes{};
 bool attempted{},completed{},cancelled{},changed{},reused_root{},reused_inner{};
 bool prefix_preserved{},observations_preserved{},single_port{},canonical_keys_unique{};
 uint64_t connector_count{},connector_nodes[3]{},connector_anchors[3]{},connector_origins[3]{},block_count{};
 native_grammar_patch_block blocks[4]{};bool connector_reused[3]{};
 native_grammar_patch_root_action root_action{native_grammar_patch_root_action::unavailable};
 bool connector_enlarged[3]{};
};
// Fresh owned additive graph: preserve all old runtime node/edge IDs and every
// old payload/mutation/text/sample/annotation prefix. Finalization rebuilds
// adjacency/kinds/cached genomes. New identity genomes/metadata come from the
// actual old ROOT/INNER; appended records receive fresh physical source_id
// values above the old nonnegative maxima. No new leaf observations or salted
// canonical keys are introduced.
// Add ((A,C),B) or ((B,C),A) only as an alternative at the registered port.
// Same canonical kind/absolute-genome/named-leaf-partition keys reuse an old
// node only if all required whole-family alternatives already exist there.
// Insufficient/ambiguous collisions refuse by default. With the explicit union
// limit flag, DONOR_JOIN may append missing children only to an already attached
// exclusive regional root's same two typed groups. Keys/genomes/old alternatives
// remain unchanged. No shared/intermediate node is completed.
// A completed unchanged request can reuse an already attached sufficient root.
// Positive finite caps; output options require ordinary reference UA, finite
// memory/node/edge caps and an empty output. QUERY differs from both providers.
// Config/alias refusal preserves output/report. Admitted failures leave output
// destroy-only; no source borrow escapes, query allocations always retire.
// WORK counts scans/comparisons, genome cursor calls, copied records/bytes and
// set-union operands. Persistent-set radix traversal/allocation is bounded by
// Source/provider caps, outside WORK; actual union/multiway node visits and
// elapsed time (including refused prefixes) are reported in SET_NODE_VISITS/
// SET_NS. Semantic validation/finalization are separately timed and bounded by
// graph/provider caps. COPY_BYTES includes provider growth copies;
// UINT64_MAX means provider-counter saturation made that observation unknown.
bool patch_native_grammar(const graph& source,native_grammar_patch_request,
 graph& output,const load_options&,memory_budget& query,native_grammar_patch_limits,
 native_grammar_patch_report&,error&,ogi::stop_token={}) noexcept;

struct native_grammar_patch_preparation_limits {
 uint64_t max_nodes{1000000},max_edges{4000000},max_work{3200000000ULL},max_attempts{256};
 bool allow_region_local_union{};
};
struct native_grammar_patch_preparation_report {
 native_grammar_patch_stop stop{native_grammar_patch_stop::none};
 uint64_t generation{},nodes{},edges{},attempts{},adoptions{},work{},initialization_work{},build_work{};
 uint64_t preflight_attempts{},build_attempts{},preflight_work{},preflight_changed{},preflight_represented{},preflight_unsupported{};
 uint64_t trial_attempts{},trial_work{},trial_changed{},trial_represented{},trial_unsupported{};
 uint64_t catalogue_attempts{},catalogue_work{};
 uint64_t rebind_attempts{},rebind_work{},rebind_successes{};
 uint64_t copy_bytes{},set_node_visits{},set_ns{},validation_ns{},total_ns{},owner_current_bytes{},owner_peak_bytes{};
 bool attempted{},prepared{},pending{},trial{},cancelled{};
};
enum class native_grammar_patch_decision : uint8_t {unavailable,changed,represented,unsupported};
struct native_grammar_patch_preflight_report {
 native_grammar_patch_decision decision{native_grammar_patch_decision::unavailable};
 native_grammar_patch_stop stop{native_grammar_patch_stop::none};
 uint64_t generation{},revision{},nodes{},edges{},added_nodes{},added_edges{};
 // Existing actual IDs only. A newly required node is UINT64_MAX here.
 uint64_t root{__UINT64_MAX__},inner{__UINT64_MAX__},attachment_edge{__UINT64_MAX__};
 uint64_t work{},copy_bytes{},set_node_visits{},set_ns{},total_ns{};
 uint64_t owner_current_bytes{},owner_peak_bytes{},query_entry_bytes{},query_exit_bytes{},query_peak_bytes{};
 error rejection{};
 bool attempted{},completed{},cancelled{},reused_root{},reused_inner{};
 uint64_t connector_count{},connector_nodes[3]{__UINT64_MAX__,__UINT64_MAX__,__UINT64_MAX__};
 uint64_t connector_anchors[3]{},connector_origins[3]{},block_count{};native_grammar_patch_block blocks[4]{};
 bool connector_reused[3]{};
 native_grammar_patch_root_action root_action{native_grammar_patch_root_action::unavailable};
 bool connector_enlarged[3]{};
};
// Complete ranges in the ACTUAL immutable candidate's outgoing table, including
// extra alternatives on a sufficient reused node.
struct native_grammar_patch_group_plan {uint64_t clade{},outgoing_begin{},outgoing_count{};};
struct native_grammar_patch_node_plan {
 uint64_t node{},genome_origin{};native_grammar_patch_group_plan groups[2]{};bool appended{},enlarged{};
};
struct native_grammar_patch_pending_view {
 const graph* base{};const graph* previous{};const graph* candidate{};
 uint64_t generation{},revision{},previous_nodes{},previous_edges{},parent{},clade{},root{},inner{},attachment_edge{};
 // All actual chosen connectors, child-before-parent, last ROOT. Legacy has2;
 // FOUR_BLOCK has3, DONOR_JOIN has1 and DONOR_FRAGMENT has2. Reused connectors
 // expose FULL actual families.
 native_grammar_patch_node_plan nodes[3]{};uint64_t node_count{};
 bool complete{},changed{},reused_root{},reused_inner{};
 native_grammar_patch_root_action root_action{native_grammar_patch_root_action::unavailable};
};
enum class native_grammar_patch_trial_ref_kind : uint8_t {whole_family,existing_node,prior_join,whole_family_union};
struct native_grammar_patch_trial_ref {
 native_grammar_patch_trial_ref_kind kind{native_grammar_patch_trial_ref_kind::whole_family};
 // WHOLE_FAMILY: actual current parent NODE and its complete GROUP range.
 // EXISTING_NODE: actual current NODE. PRIOR_JOIN: local JOIN ordinal only.
 uint64_t node{__UINT64_MAX__},join{__UINT64_MAX__};native_grammar_patch_group_plan group{};
 // WHOLE_FAMILY_UNION is the exact child-node-set union of these TWO complete
 // actual Current families. NODE/GROUP is the old root family; UNION_NODE/
 // UNION_GROUP is the requested donor family of the same named-leaf type.
 // Duplicates do not change the function; both families retain every extra.
 uint64_t union_node{__UINT64_MAX__};native_grammar_patch_group_plan union_group{};
};
struct native_grammar_patch_trial_join {
 // NODE is actual only for REUSED; otherwise it remains UINT64_MAX. ANCHOR is
 // an actual current node; GENOME_ORIGIN is relative to immutable Base.
 uint64_t node{__UINT64_MAX__},anchor{},genome_origin{};
 native_grammar_patch_trial_ref children[2]{};
 // Complete actual current ranges, including extra alternatives, if reused.
 // Those ranges, rather than just CHILDREN, define a reused join's grammar.
 native_grammar_patch_group_plan groups[2]{};bool reused{},enlarged{};
 // REUSED && ENLARGED recomposes CHILDREN (two complete family unions), rather
 // than importing the old node frontier. GROUPS then names the old families.
};
class native_grammar_patch_preparation;
struct native_grammar_patch_trial_view {
 const native_grammar_patch_preparation* preparation{};const graph* base{};const graph* current{};
 const memory_budget* current_memory{};
 uint64_t current_nodes{},current_edges{},parent{},clade{},generation{},revision{};
 native_grammar_patch_request request{};
 native_grammar_patch_trial_join joins[3]{};uint64_t join_count{};
 // The root is the last join. No future Source node/edge IDs are exposed.
 uint64_t attachment_edge{__UINT64_MAX__};bool attachment_required{},complete{},changed{};
 native_grammar_patch_root_action root_action{native_grammar_patch_root_action::unavailable};
};
enum class native_grammar_patch_family_order : uint8_t {balanced,diverse};
struct native_grammar_patch_catalogue_limits {
 uint64_t max_families{256},max_requests{256};
 native_grammar_patch_family_order family_order{native_grammar_patch_family_order::balanced};
 uint64_t max_fragment_pairs{32640};
};
struct native_grammar_patch_catalogue_report {
 native_grammar_patch_stop stop{native_grammar_patch_stop::none};
 uint64_t generation{},revision{},seeds{},roots{},visited_nodes{},visited_groups{},families{},duplicate_hits{},pairs{},compatible_pairs{},requests{};
 uint64_t work{},copy_bytes{},set_node_visits{},set_ns{},total_ns{};
 uint64_t owner_current_bytes{},owner_peak_bytes{},query_entry_bytes{},query_exit_bytes{},query_peak_bytes{},output_current_bytes{},output_peak_bytes{};
 bool attempted{},completed{},cancelled{},family_truncated{},request_truncated{};
 uint64_t fragment_triples{},fingerprint_matches{},exact_cover_checks{};
 bool pair_truncated{};
};

// Base remains immutable/alive throughout this owner. Current snapshots are
// only Base or this owner's successfully constructed outputs. Initialization
// validates Source/observations/keys once. Build preserves all old prefixes and
// changes only the captured proper port; arbitrary clones/adoption refuse.
// Copying/finalization/output checks remain separately accounted. All numeric
// caps are finite, captured once and cumulative across failures. Owner, query,
// current and output providers differ (Base may equal current).
// One pending output stays immutable/alive through adopt/discard. Build stages
// and reserves the complete metadata delta; adopt allocates nothing and grants
// no numerical score. Retire old current after both this and any chart adoption.
// Discard leaves active metadata intact; speculative append-only set storage
// and work remain charged until reset. Failed builds grant no pending view.
class native_grammar_patch_preparation {
 struct state;state* state_{};memory_budget* memory_{};uint64_t revision_{};
 friend bool patch_native_grammar(const graph&,native_grammar_patch_request,graph&,const load_options&,
  memory_budget&,native_grammar_patch_limits,native_grammar_patch_report&,error&,ogi::stop_token) noexcept;
 static bool cold_macro(const graph&,native_grammar_patch_request,graph&,const load_options&,memory_budget&,
  native_grammar_patch_limits,native_grammar_patch_report&,error&,ogi::stop_token) noexcept;
 bool initialize_impl(const graph&,uint64_t,uint64_t,memory_budget&,memory_budget&,
  native_grammar_patch_preparation_limits,native_grammar_patch_preparation_report&,error&,ogi::stop_token,bool) noexcept;
 bool build_impl(const graph&,native_grammar_patch_request,graph&,const load_options&,memory_budget&,
  native_grammar_patch_report&,error&,ogi::stop_token,uint64_t,bool) noexcept;
 bool classify(const graph&,native_grammar_patch_request,memory_budget&,native_grammar_patch_preflight_report&,
  error&,ogi::stop_token,uint64_t,bool) noexcept;
 bool catalogue(const graph&,const uint64_t*,size_t,bool,bool,memory_budget&,memory_budget&,
  native_grammar_patch_catalogue_limits,buffer<native_grammar_patch_request>&,
  native_grammar_patch_catalogue_report&,error&,ogi::stop_token,uint64_t) noexcept;
 public:
 native_grammar_patch_preparation() noexcept=default;
 ~native_grammar_patch_preparation();
 native_grammar_patch_preparation(const native_grammar_patch_preparation&)=delete;
 native_grammar_patch_preparation& operator=(const native_grammar_patch_preparation&)=delete;
 bool initialize(const graph& base,uint64_t parent,uint64_t clade,memory_budget& owner,
  memory_budget& query,native_grammar_patch_preparation_limits,native_grammar_patch_preparation_report&,
  error&,ogi::stop_token={}) noexcept;
 // Reuse this owner's Base validation/shape/key index and append-only exact
 // set memo across serial ports. Only exact Current==Base, zero adoptions and
 // no pending/trial lease are admitted. All bank/outside borrows must retire
 // before rebind. Stage a new actual proper port and forbidden ancestor cone;
 // success changes only that binding and advances REVISION. Failure preserves
 // the old binding. Every admitted call consumes one shared attempt and WORK;
 // costs, memo growth and all lifetime limits survive success/failure. REPORT
 // is the cumulative owner snapshot (rebind_* counters identify this prefix).
 // Config/alias refusal preserves REPORT and the binding. No score authority.
 bool rebind_port(const graph& base,uint64_t parent,uint64_t clade,memory_budget& query,
  native_grammar_patch_preparation_report&,error&,ogi::stop_token={},uint64_t max_call_work=__UINT64_MAX__) noexcept;
 bool build(const graph& current,native_grammar_patch_request,graph& output,const load_options&,
  memory_budget& query,native_grammar_patch_report&,error&,ogi::stop_token={},uint64_t max_call_work=__UINT64_MAX__) noexcept;
 // Checked structural classification under captured graph caps. True means a
 // complete changed/represented/unsupported decision; unsupported detail is in
 // rejection and the error output is clear. False means cap/cancel/allocation
 // or invalid input, never an unsupported prediction. No graph is constructed,
 // finalized or staged. Existing pending leases refuse without modification.
 // Decisions grant no score/adoption authority and no future node IDs. Build
 // recomputes the shared plan and may meet narrower output/provider caps.
 // Preflight and build each consume one shared attempt and lifetime WORK;
 // scratch/interner growth and refused prefixes remain charged. An admitted
 // preflight advances revision but leaves current/adoptable metadata unchanged.
 bool preflight(const graph& current,native_grammar_patch_request,memory_budget& query,
  native_grammar_patch_preflight_report&,error&,ogi::stop_token={},uint64_t max_call_work=__UINT64_MAX__) noexcept;
 // Checked structural description before Source construction, using the same
 // planner and decision/report contract as preflight. One supported complete
 // decision retains one fixed-size trial; unsupported/unknown retains none.
 // Fresh joins use only prior-join ordinals, never future runtime Source IDs.
 // The view grants no graph, adoption, witness or numerical score authority.
 // Base/current/providers and this owner remain immutable/alive while borrowed.
 // Consumers obtain the view from this owner and check is_trial_for immediately
 // before use. Bind this owner plus its nonrepeating REVISION (also the trial
 // nonce), exact Current/provider and generation; pointer/counts alone do not
 // identify a lease. An admitted describe/preflight/build, discard or reset
 // revokes the previous trial, and adoption clears it. Config refusal preserves
 // existing leases/report. Build recomputes the plan under its output caps.
 // Each description consumes one shared attempt and lifetime WORK; distinct
 // trial counters include scratch/interner growth and refused prefixes.
 bool describe_trial(const graph& current,native_grammar_patch_request,memory_budget& query,
  native_grammar_patch_preflight_report&,error&,ogi::stop_token={},uint64_t max_call_work=__UINT64_MAX__) noexcept;
 bool is_trial_for(const graph& current,uint64_t revision) const noexcept;
 native_grammar_patch_trial_view trial_view() const noexcept;
 // Owned actual-coordinate requests, no Source construction or numerical
 // authority. ROOTS emits self-donor probes for attached proper binary roots,
 // ascending actual root ID. DONORS accepts1..4 distinct actual attached
 // binary seed roots covering captured R; the FIRST seed anchors every pair.
 // It traverses all descendants, deduplicates complete groups by exact actual
 // child sets. Default balanced order retains the best MAX_FAMILIES by
 // min(|D|,|R|-|D|) descending, then parent/clade ascending. Opt-in diverse
 // retains first distinct groups in deterministic seed-root BFS order as
 // specified below. Only nonempty proper subsets of R qualify.
 // Pair order is lexicographic retained-family ordinal, i<j; only nonempty
 // disjoint exact covers of R emit requests. Caps are positive and <=256.
 // A successful complete bounded catalogue may be truncated; flags distinguish
 // family/request truncation. Unknown work/memory/cancel/invalid failure returns
 // false and preserves OUTPUT; refused prefixes remain charged. Config refusal
 // also preserves REPORT/leases. OWNER/QUERY are finite and differ from each
 // other and preparation/Base/Current providers; OUTPUT binds OWNER on success. Every admitted call
 // revokes any trial, refuses a pending build, and consumes one shared attempt
 // and lifetime WORK. Set traversal/growth/copies follow preflight accounting.
 bool catalogue_roots(const graph& current,memory_budget& owner,memory_budget& query,
  native_grammar_patch_catalogue_limits,buffer<native_grammar_patch_request>& output,
  native_grammar_patch_catalogue_report&,error&,ogi::stop_token={},uint64_t max_call_work=__UINT64_MAX__) noexcept;
 bool catalogue_donors(const graph& current,const uint64_t* seed_roots,size_t seed_count,
  memory_budget& owner,memory_budget& query,native_grammar_patch_catalogue_limits,
  buffer<native_grammar_patch_request>& output,native_grammar_patch_catalogue_report&,
  error&,ogi::stop_token={},uint64_t max_call_work=__UINT64_MAX__) noexcept;
 // Same actual seed/owner/lease/accounting rules as DONORS, with three-family
 // donor_fragment output. FAMILY_ORDER=balanced retains the existing global
 // balance-descending order. Opt-in diverse retains the FIRST distinct actual
 // complete groups encountered by seed-root BFS, seeds in supplied order,
 // stored group/clade then outgoing-edge order; it is a heuristic breadth
 // prefix, not closure. Duplicate child sets keep the first representative.
 // Both orders retain <=MAX_FAMILIES<=256. PAIRS counts i<j in retained order,
 // scanning at most MAX_FRAGMENT_PAIRS (positive <=32640); unvisited pairs set
 // PAIR_TRUNCATED. A <=256 index of leaf-count/commutative fingerprint proposes
 // only k>j complement matches. Hashes are prefilters: every emitted triple is
 // independently checked for exact disjoint full-R coverage. No hypothetical
 // complement is interned. FINGERPRINT_MATCHES/EXACT_COVER_CHECKS count matching
 // candidates/checks; FRAGMENT_TRIPLES counts EVERY exact triple found in the
 // declared pair scan, including all triples omitted by the output cap.
 // COMPATIBLE_PAIRS counts scanned pairs having at least one exact triple.
 // Each accepted triple emits all forms0,1,2 in that order. MAX_REQUESTS must be
 // 3..256 and rounds down to a multiple3 (<=255); omitted forms set
 // REQUEST_TRUNCATED. The output cap does NOT stop the pair scan; it continues
 // counting exact triples. PAIR_TRUNCATED means only that MAX_FRAGMENT_PAIRS
 // leaves some retained-family pairs unvisited, not output truncation. A WORK/
 // memory/cancel failure instead returns false/COMPLETE=false, regardless of
 // truncation flags. COMPLETE certifies this finite declared scan, separately
 // from family/request/pair truncation; false cap/cancel preserves output and
 // charges the attempted prefix. FIRST seed anchors every request. These
 // catalogues grant no numerical, Source-construction or adoption authority.
 bool catalogue_fragments(const graph& current,const uint64_t* seed_roots,size_t seed_count,
  memory_budget& owner,memory_budget& query,native_grammar_patch_catalogue_limits,
  buffer<native_grammar_patch_request>& output,native_grammar_patch_catalogue_report&,
  error&,ogi::stop_token={},uint64_t max_call_work=__UINT64_MAX__) noexcept;
 bool adopt(const graph& candidate,error&) noexcept;
 void discard() noexcept;
 void reset() noexcept;
 bool usable() const noexcept;
 bool is_for(const graph& current) const noexcept;
 // Nonrepeating within this live owner, including reset/reinitialize and
 // discarded builds. Exhaustion refuses new leases; consumers also bind owner.
 uint64_t revision() const noexcept {return revision_;}
 memory_budget* memory() const noexcept {return memory_;}
 bool is_pending_for(const graph& previous,const graph& candidate,uint64_t revision) const noexcept;
 native_grammar_patch_pending_view pending_view() const noexcept;
 bool inspect(native_grammar_patch_preparation_report&,error&) const noexcept;
};

struct native_grammar_tree_limits {
 uint64_t max_source_nodes{1000000},max_source_edges{4000000};
 uint64_t max_output_nodes{1000000},max_output_edges{4000000},max_work{200000000};
};
struct native_grammar_tree_report {
 native_grammar_patch_stop stop{native_grammar_patch_stop::none};
 uint64_t source_nodes{},source_edges{},selected_edges{},output_nodes{},output_edges{},work{},copy_bytes{};
 uint64_t source_validation_ns{},output_validation_ns{},finalization_ns{},total_ns{};
 uint64_t query_entry_bytes{},query_exit_bytes{},query_peak_bytes{},output_current_bytes{},output_peak_bytes{};
 bool attempted{},completed{},cancelled{},observations_preserved{},maps_ready{};
};
// SELECTED_EDGES is an unordered unique list of actual runtime Source edges.
// It must describe one complete reference-UA TREE: exactly one alternative per
// reached child group, no repeated child or unused edge, every Source leaf once.
// Emits literal Source genomes/transitions, not a newly assigned score/UA proof.
// Output owns all bytes/genomes. Optional maps bind the output provider and map
// emitted runtime records to actual Source IDs; no synthetic records are added.
// Optional map buffers are distinct outputs; successful buffers bind the output
// provider. Config/alias refusal preserves report/output/maps; admitted failure clears
// maps and leaves output destroy-only. Providers/caps follow patch rules.
bool emit_native_grammar_tree(const graph& source,const uint64_t* selected_edges,size_t edge_count,
 graph& output,const load_options&,memory_budget& query,native_grammar_tree_limits,
 native_grammar_tree_report&,error&,buffer<uint64_t>* node_map=nullptr,
 buffer<uint64_t>* edge_map=nullptr,ogi::stop_token={}) noexcept;
} // namespace ogi_phylo
