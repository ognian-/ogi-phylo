#pragma once
#include <ogi_phylo/working_fitch.hpp>
#include "working_fitch_sparse_internal.hpp"
#include "working_fitch_search_internal.hpp"

namespace ogi_phylo::working_fitch_detail {
// Lexical input only; prepare maps and copies selected runtime node IDs.
// A null plan keeps global selection. An explicit empty plan caches no rows.
struct support_row_plan {const uint64_t* node_ids{};size_t count{};};
// Private to a synchronous scan or explicitly retained WORK cohort. Actual
// pending trial results are queried/promoted; no source lifetime or reusable
// cache capability escapes the enclosing native call.
class scan_index {
 public:
  // One zero-contraction rebase, with all query borrows ended. This same-SCORE
  // owner moves immutable leaf cells, never ancestral responses or authority.
  class event_leaf_reuse {
    friend class scan_index;
    struct leaf {
      uint64_t work{},source_node{},append_site{spr_no_id};
      genome_handle genome{},source_genome{};
      buffer<sparse_cell> cells;
      explicit leaf(memory_budget& memory) noexcept:cells{memory}{}
    };
    memory_budget& memory_;
    error allocation_error_{};
    ogi::owned_object_array<leaf> leaves_;
    buffer<uint64_t> by_slot_;
    buffer<int32_t> sites_;
    buffer<uint8_t> references_;
    const scan_index* issuer_{};
    const working_tree* tree_{};
    const graph* source_{};
    memory_budget* source_memory_{};
    memory_budget* work_memory_{};
    uint64_t source_nodes_{},source_root_{},reference_offset_{},reference_size_{};
    uint64_t root_{},released_epoch_{},work_{},limit_{};
    genome_handle boundary_{};
    bool attempted_{},captured_{},consumed_{};
    static void* acquire(void*,size_t) noexcept;
    static void deallocate(void*,void*) noexcept;
    bool take(error&,ogi::stop_token) noexcept;
   public:
    explicit event_leaf_reuse(memory_budget& memory) noexcept
      :memory_{memory},by_slot_{memory,true},sites_{memory,true},references_{memory}{}
    event_leaf_reuse(const event_leaf_reuse&)=delete;
    event_leaf_reuse& operator=(const event_leaf_reuse&)=delete;
    event_leaf_reuse(event_leaf_reuse&&)=delete;
    event_leaf_reuse& operator=(event_leaf_reuse&&)=delete;
    uint64_t payload_bytes() const noexcept;
  };
 private:
  memory_budget& memory_;
  const working_tree* tree_{};
  const graph* source_{};
  buffer<uint64_t> dense_, order_, parents_, costs_;
  buffer<int32_t> sites_;
  buffer<uint8_t> masks_;
  buffer<uint64_t> support_rows_,support_cache_;
  // Shared immutable physical-leaf allele counts, four entries per active
  // site. Present only on the dedicated event-baseline optimizer route.
  buffer<uint64_t> leaf_allele_counts_;
  struct leaf_interval {uint64_t first{},last{};}; // half-open fixed DFS leaf ranks
  buffer<leaf_interval> leaf_cores_,allele_hulls_;
  struct subtree_shape {uint64_t nodes{},height{};};
  // Immutable preparation snapshot. A retained nonempty Core certifies that
  // this clade's INDUCED topology has not changed; its incoming edge may move.
  buffer<subtree_shape> subtree_shapes_;
  // ON-only immutable CSR: concrete NONreference physical-leaf DFS ranks.
  // Four slices per site; the reference slice is empty (queried by complement).
  buffer<uint64_t> leaf_posting_offsets_,leaf_posting_ranks_;
  // ON-only CSR of intrinsic output-mask sites != reference, by ORIGINAL
  // stable NodeID. Retained Core/shape authority is required before use.
  buffer<uint64_t> region_site_offsets_,region_mask_sites_;
  uint64_t physical_leaves_{};
  bool leaf_allele_counts_ready_{};
  sparse_support sparse_;
  uint64_t sparse_payload_{},sparse_records_{}; // diagnostic cache, refreshed only at owned publication
  uint8_t support_planes_[fitch_support_cache_capacity]{};
  uint64_t score_{}, ua_score_{};
  bool ready_{};
  bool preparing_{};
  bool released_{true};
  fitch_options preparation_algorithm_{};
  working_fitch_leaf_access preparation_access_{};
  working_fitch_metrics preparation_work_{};
  uint64_t preparation_started_{};
  uint64_t epoch_{1}; // zero is exhausted; a released/promoted basis never reuses an epoch
  const uint64_t growth_rows_{};
  uint64_t growth_remaining_{};
  const bool wide_regions_{};
  void observe_preparation(working_fitch_index_metrics&,uint64_t concurrent_payload=0) const noexcept;
  bool initialize_sparse(working_fitch_index_metrics&,error&,ogi::stop_token={}) noexcept;
  void refresh_sparse_metrics() noexcept;
  bool initialize_leaf_allele_counts(const working_tree&,working_fitch_index_metrics&,error&,ogi::stop_token,uint64_t concurrent_payload) noexcept;
  bool invalidate_leaf_cores(const working_tree&,const spr_result&,error&,ogi::stop_token) noexcept;
  bool prepare_common(const working_tree&,const fitch_options&,working_fitch_leaf_access,
                      working_fitch_index_metrics&,error&,const support_row_plan*,bool,ogi::stop_token,bool event_sparse=false,event_leaf_reuse* =nullptr) noexcept;
  struct support_patch {uint64_t child{};uint8_t mode{};}; // remove/add/change
  struct sparse_delta {uint64_t next{spr_no_id};uint8_t old_mask{},new_mask{};};
  struct numeric_row {uint64_t row{},begin{},count{},degree{};};
  struct numeric_slot {uint64_t generation{},ordinal{};};
  struct numeric_delta {uint64_t site{};uint8_t old_mask{},new_mask{};};
  struct numeric_site_slot {uint64_t generation{},removed_cost{},added_cost{};};
  // Lazy residual outside rows. Wider lateral SEARCH may reuse admitted
  // REGION/K capacity on actual point sites; no all-site construction.
  struct region_support_slot {
    uint64_t generation{},epoch{},row{},site{},counts[4]{};
    uint8_t outside{};
  };
  // Learned completed site responses only. No support/outside preconstruction.
  struct site_response_slot {
    uint64_t generation{},epoch{},parent_row{},site{};
    uint8_t source_mask{},destination_mask{},delta{},ua_old{},ua_new{};
    bool ua_touched{};
  };
  // Kept OUTSIDE source_cohort/reset. First opt-in binds finite ceilings;
  // later requests can only narrow, and spent work survives rebind/promotion.
  struct numeric_allowance {
    bool bound{};
    uint64_t records{},bytes{},work{},spent{},generation{};
  };
  struct source_cohort {
    const scan_index* index{};
    const working_tree* tree{};
    const graph* source{};
    uint64_t epoch{},src{spr_no_id},parent{spr_no_id},cut_edge{spr_no_id},bridge{spr_no_id};
    uint64_t seed_rows[4]{};size_t seed_count{};
    bool suppressed{},ready{},direct_cut{};
    buffer<uint64_t> ancestors,parent_rows,sites;
    buffer<numeric_row> numeric_rows;
    buffer<numeric_slot> numeric_map;
    buffer<sparse_cell> numeric_cells;
    buffer<numeric_delta> numeric_previous,numeric_next;
    buffer<numeric_site_slot> numeric_site_map;
    buffer<uint64_t> numeric_savings;
    buffer<region_support_slot> region_support;
    buffer<uint64_t> region_path;
    buffer<site_response_slot> site_responses;
    buffer<uint64_t> radius2_siblings; // Current-call nonleaf residual siblings only.
    buffer<uint64_t> wide_source_sites; // Sorted nonreference source output sites, excluding current K.
    uint64_t wide_source_generation{};
    bool wide_source_ready{};
    uint64_t numeric_generation{},numeric_absent{spr_no_id},numeric_total{},numeric_ua{};
    bool numeric_ready{},numeric_priority_ready{},region_failed{},response_failed{};
    source_cohort() noexcept=default;
    explicit source_cohort(memory_budget& memory) noexcept
      :ancestors{memory,true},parent_rows{memory,true},sites{memory,true},
       numeric_rows{memory,true},numeric_map{memory,true},numeric_cells{memory,true},
       numeric_previous{memory,true},numeric_next{memory,true},numeric_site_map{memory,true},numeric_savings{memory,true},
       region_support{memory,true},region_path{memory,true},site_responses{memory,true},radius2_siblings{memory,true},wide_source_sites{memory,true} {}
    void retire() noexcept {ready=numeric_ready=numeric_priority_ready=direct_cut=region_failed=response_failed=wide_source_ready=false;index=nullptr;tree=nullptr;source=nullptr;
      ancestors.clear();parent_rows.clear();sites.clear();seed_count=0;
      numeric_rows.clear();numeric_cells.clear();numeric_previous.clear();numeric_next.clear();
      numeric_savings.clear();region_path.clear();radius2_siblings.clear();wide_source_sites.clear(); // Live map/cache tags and capacity survive.
      numeric_absent=spr_no_id;numeric_total=numeric_ua=0;}
    uint64_t payload_bytes() const noexcept;
    uint64_t numeric_payload_bytes() const noexcept;
  };
  struct query_scratch {
    buffer<uint8_t> marked,cells,old_patch_masks;
    buffer<uint64_t> pending,touched,queue,support,row_costs;
    buffer<support_patch> patches;
    buffer<uint8_t> sparse_state;
    buffer<uint64_t> sparse_heap,sparse_visited,sparse_heads;
    buffer<sparse_cell> sparse_values;
    buffer<sparse_delta> sparse_deltas;
    buffer<sparse_entry> sparse_updates;
    numeric_allowance numeric_budget;
    source_cohort cohort;
    query_scratch() noexcept=default;
    explicit query_scratch(memory_budget& memory) noexcept : marked{memory,true},cells{memory,true},old_patch_masks{memory,true},
      pending{memory,true},touched{memory,true},queue{memory,true},support{memory,true},row_costs{memory,true},patches{memory,true},
      sparse_state{memory,true},sparse_heap{memory,true},sparse_visited{memory,true},sparse_heads{memory,true},
      sparse_values{memory,true},sparse_deltas{memory,true},sparse_updates{memory,true},cohort{memory} {}
    uint64_t payload_bytes() const noexcept;
  };
  bool evaluate(const working_tree&,const spr_result&,const fitch_options&,memory_budget&,
                bool include_cache,working_fitch_index_metrics&,uint64_t&,uint64_t&,error&,
                scan_index* promotion=nullptr,working_fitch_index_promotion_metrics* = nullptr,
                query_scratch* = nullptr,uint64_t expected_score=spr_no_id,uint64_t expected_ua=spr_no_id,
                ogi::stop_token={},const source_cohort* =nullptr) const noexcept;
  bool evaluate_sparse(const working_tree&,const spr_result&,memory_budget&,working_fitch_index_metrics&,
      uint64_t&,uint64_t&,error&,scan_index*,working_fitch_index_promotion_metrics*,query_scratch&,
      uint64_t expected_score,uint64_t expected_ua,ogi::stop_token,const source_cohort*,bool) const noexcept;
  bool prepare_source(const working_tree&,const spr_result&,const fitch_options&,memory_budget&,
      source_cohort&,working_fitch_index_metrics&,error&,ogi::stop_token,bool baseline_cut=false) const noexcept;
  bool prepare_numeric_source(const fitch_options&,memory_budget&,source_cohort&,numeric_allowance&,
      working_fitch_index_metrics&,error&,ogi::stop_token) const noexcept;
  const numeric_row* numeric_row_at(const source_cohort&,uint64_t) const noexcept;
  bool numeric_value(const source_cohort&,uint64_t,uint64_t,sparse_cell&,error&) const noexcept;
 public:
  // Coordinator constructs one layout; joined workers write disjoint global
  // site ranges. Each lane exclusively owns its SCORE scratch and cost sums.
  // No query binding is allowed until prepare_finish checks complete coverage.
  struct preparation_lane {
    memory_budget* memory{};
    uint64_t begin{},end{};
    buffer<uint64_t> costs{};
    working_fitch_metrics work{};
    working_fitch_index_metrics index{};
    buffer<sparse_entry> sparse_entries{};
    error problem{};
    bool completed{};
  };
  // Private lexical borrow bound BEFORE dispatch; workers access only their
  // own exact baseline topology (fresh or forked, including inactive slots)
  // and scratch, plus immutable shared index arrays.
  class query_lane {
    friend class scan_index;
    const scan_index* index_{};
    const working_tree* tree_{};
    memory_budget* memory_{};
    uint64_t epoch_{};
    // One worker exclusively uses this binding until its task joins. Only
    // these private buffers mutate; shared index arrays remain immutable.
    mutable query_scratch scratch_{};
    bool begin_virtual_source(const working_tree&,uint64_t,const fitch_options&,
                     working_fitch_index_metrics&,error&,ogi::stop_token) const noexcept;
    bool region_outside(uint64_t region_row,uint64_t saving_site,uint8_t actual_region_mask,
                     working_fitch_index_metrics&,uint8_t& outside,error&,ogi::stop_token,bool wide_coordinate=false,
                     uint64_t region_id=spr_no_id,bool* point_ready=nullptr) const noexcept;
    bool whole_radius2_bound(const working_tree&,source_search_limits,working_fitch_index_metrics&,
                     bool& pruned,error&,ogi::stop_token) const noexcept;
    // SEARCH max_total exposes TOTAL only; its auxiliary UA may be hybrid.
    // Actual selected nullptr scoring always keeps full TOTAL/actual-UA work.
    bool evaluate_virtual_destination(const working_tree&,uint64_t,const uint64_t* max_total,
                     working_fitch_index_metrics&,uint64_t&,uint64_t&,bool& completed,
                     error&,ogi::stop_token,bool ancestor=false,source_search_result* responses=nullptr,
                     bool wide_point=false) const noexcept;
    query_lane(const scan_index& index,const working_tree& tree,memory_budget& memory) noexcept
      :index_{&index},tree_{&tree},memory_{&memory},epoch_{index.epoch_},scratch_{memory} {}
   public:
    query_lane() noexcept=default;
    query_lane(query_lane&&) noexcept=default;
    query_lane& operator=(query_lane&&) noexcept=default;
    query_lane(const query_lane&)=delete;
    query_lane& operator=(const query_lane&)=delete;
    // Joined queries have ended. Keep only SCORE-owned capacity, with no
    // WORK/index borrow across coordinator promotion or exact rebinding.
    void retire_binding() noexcept { scratch_.cohort.retire();index_=nullptr;tree_=nullptr;epoch_=0; }
    // Lazy first-valid-trial preparation preserves invalid-pair behavior.
    // The pending move supplies exact cut/suppression identity; the retained
    // baseline arrays, not recycled graft IDs, supply removal preparation.
    bool begin_source(const working_tree&,const spr_result&,const fitch_options&,
                     working_fitch_index_metrics&,error&,ogi::stop_token={},bool baseline_cut=false) const noexcept;
    void end_source() const noexcept { scratch_.cohort.retire(); }
    bool score_destination(const working_tree&,const spr_result&,const fitch_options&,
                     working_fitch_index_metrics&,uint64_t&,uint64_t&,error&,ogi::stop_token={}) const noexcept;
    bool score_trial(const working_tree&,const spr_result&,const fitch_options&,
                     working_fitch_index_metrics&,uint64_t&,uint64_t&,error&,ogi::stop_token={}) const noexcept;
    // Reads the unmodified, current MAIN and immutable index concurrently with
    // other lanes; only this lane's private scratch mutates. Requires sparse
    // source_removal_reuse+numeric_source_removal. No WORK proposal is made.
    bool search_source(const working_tree&,uint64_t src,const fitch_options&,
                     source_search_limits,working_fitch_index_metrics&,
                     source_search_result&,error&,ogi::stop_token={}) const noexcept;
    // Complete exact prescribed graft on current UNPENDING MAIN. The default
    // domain is lateral; opt-in also permits proper nonroot source ancestors.
    // Radius admission belongs to the coordinator's CURRENT relation check.
    // TOTAL and UA are staged until all coordinates and cancellation finish;
    // no cutoff, WORK edit or witness publication occurs.
    bool score_virtual_destination(const working_tree&,uint64_t src,uint64_t dst,const fitch_options&,
                     working_fitch_index_metrics&,uint64_t&,uint64_t&,error&,ogi::stop_token={},
                     bool include_ancestors=false) const noexcept;
  };
  explicit scan_index(memory_budget& memory,uint64_t growth_rows=0,bool enable_wide_regions=false) noexcept : memory_{memory},
    dense_{memory,true},order_{memory,true},parents_{memory,true},costs_{memory,true},
    sites_{memory,true},masks_{memory,true},support_rows_{memory,true},support_cache_{memory,true},
    leaf_allele_counts_{memory,true},leaf_cores_{memory,true},allele_hulls_{memory,true},subtree_shapes_{memory,true},
    leaf_posting_offsets_{memory,true},leaf_posting_ranks_{memory,true},
    region_site_offsets_{memory,true},region_mask_sites_{memory,true},sparse_{memory},
    growth_rows_{growth_rows},growth_remaining_{growth_rows},wide_regions_{enable_wide_regions} {}
  scan_index(const scan_index&)=delete;
  scan_index& operator=(const scan_index&)=delete;
  // Storage hint only, on a released index. The coordinator supplies the
  // cumulative commit allowance still unspent; a later hint cannot refill it.
  bool narrow_growth_plan(uint64_t remaining,error&) noexcept;
  bool prepare(const working_tree&,const fitch_options&,working_fitch_leaf_access,
               working_fitch_index_metrics&,error&,const support_row_plan* =nullptr,ogi::stop_token={}) noexcept;
  // Dedicated optimizer baseline: sparse genome/output events only, no full
  // node/site DP. Its caller admits original concrete observations explicitly.
  bool prepare_sparse_events(const working_tree&,const fitch_options&,working_fitch_leaf_access,
               working_fitch_index_metrics&,error&,ogi::stop_token={}) noexcept;
  // Specific zero-rebase handoff. Failure releases current index authority;
  // partial moved leases stay destructible. Capture/preparation metadata work
  // is returned even on failure and charged by the cumulative caller.
  bool detach_event_leaves(const working_tree&,event_leaf_reuse&,uint64_t max_work,
               uint64_t& work,error&,ogi::stop_token={}) noexcept;
  bool prepare_sparse_events_reusing(const working_tree&,const fitch_options&,working_fitch_leaf_access,
               event_leaf_reuse&,uint64_t max_work,uint64_t& work,
               working_fitch_index_metrics&,error&,ogi::stop_token={}) noexcept;
  bool prepare_begin(const working_tree&,const fitch_options&,working_fitch_leaf_access,
                     working_fitch_index_metrics&,error&,const support_row_plan* =nullptr,ogi::stop_token={}) noexcept;
  uint64_t preparation_sites() const noexcept {return preparing_?sites_.size():0;}
  bool prepare_range(preparation_lane&,error&,ogi::stop_token={}) noexcept;
  // Workers have joined before this call. Their private cost buffers retire
  // here on success; failures leave the shared index unbindable.
  bool prepare_finish(preparation_lane*,size_t,working_fitch_index_metrics&,error&,ogi::stop_token={}) noexcept;
  bool baseline(const working_tree&,const fitch_options&,working_fitch_leaf_access,
                working_fitch_index_metrics&,error&,ogi::stop_token={}) noexcept;
  bool prepared() const noexcept { return ready_; }
  // Requires the owning lane0's actual pending replay, after every query lane
  // has retired. Scratch-role rejection is staged; after replay admission,
  // failure invalidates this private index and the caller resolves its token.
  // Immutable support-cache indices reject promotion before any writes.
  // No full matrix recovery copy is retained.
  bool promote_trial(const working_tree&,const spr_result&,const fitch_options&,uint64_t expected_score,
                     uint64_t expected_ua,working_fitch_index_promotion_metrics&,error&,
                     query_lane* retired=nullptr,ogi::stop_token={}) noexcept;
  bool score_trial(const working_tree&,const spr_result&,const fitch_options&,
                   working_fitch_index_metrics&,uint64_t& score,uint64_t& ua,error&,ogi::stop_token={}) const noexcept;
  bool bind_lane(const working_tree&,memory_budget& scratch,query_lane&,error&) const noexcept;
  // Joined lanes may advance only from this exact owning MAIN's immediately
  // preceding promoted epoch. No fork equivalence/checksum or new allocation.
  bool rebind_promoted_lane(const working_tree&,query_lane&,error&) const noexcept;
  uint64_t epoch() const noexcept {return ready_?epoch_:0;}
  // Coordinator only, with all query lanes joined. The view is allocation-free
  // and current-epoch bound; every borrow ends before promotion/release/edit.
  bool publication_view(const working_tree&,sparse_publication_view&,error&) const noexcept;
  uint64_t retained_payload_bytes() const noexcept;
  uint64_t baseline_score() const noexcept { return score_; }
  uint64_t baseline_ua_score() const noexcept { return ua_score_; }
  void release() noexcept;
};
bool accumulate_sparse_metrics(working_fitch_index_metrics&,const working_fitch_index_metrics&,error&) noexcept;
}
