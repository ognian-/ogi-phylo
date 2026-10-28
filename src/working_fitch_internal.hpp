#pragma once
#include <ogi_phylo/working_fitch.hpp>

namespace ogi_phylo::working_fitch_detail {
// Lexical input only; prepare maps and copies selected runtime node IDs.
// A null plan keeps global selection. An explicit empty plan caches no rows.
struct support_row_plan {const uint64_t* node_ids{};size_t count{};};
// Private to a synchronous scan or explicitly retained WORK cohort. Actual
// pending trial results are queried/promoted; no source lifetime or reusable
// cache capability escapes the enclosing native call.
class scan_index {
  memory_budget& memory_;
  const working_tree* tree_{};
  const graph* source_{};
  buffer<uint64_t> dense_, order_, parents_, costs_;
  buffer<int32_t> sites_;
  buffer<uint8_t> masks_;
  buffer<uint64_t> support_rows_,support_cache_;
  uint8_t support_planes_[fitch_support_cache_capacity]{};
  uint64_t score_{}, ua_score_{};
  bool ready_{};
  bool preparing_{};
  fitch_options preparation_algorithm_{};
  working_fitch_leaf_access preparation_access_{};
  working_fitch_metrics preparation_work_{};
  uint64_t preparation_started_{};
  const uint64_t growth_rows_{};
  void observe_preparation(working_fitch_index_metrics&) const noexcept;
  bool prepare_common(const working_tree&,const fitch_options&,working_fitch_leaf_access,
                      working_fitch_index_metrics&,error&,const support_row_plan*,bool) noexcept;
  struct support_patch {uint64_t child{};uint8_t mode{};}; // remove/add/change
  struct query_scratch {
    buffer<uint8_t> marked,cells,old_patch_masks;
    buffer<uint64_t> pending,touched,queue,support,row_costs;
    buffer<support_patch> patches;
    query_scratch() noexcept=default;
    explicit query_scratch(memory_budget& memory) noexcept : marked{memory,true},cells{memory,true},old_patch_masks{memory,true},
      pending{memory,true},touched{memory,true},queue{memory,true},support{memory,true},row_costs{memory,true},patches{memory,true} {}
    uint64_t payload_bytes() const noexcept;
  };
  bool evaluate(const working_tree&,const spr_result&,const fitch_options&,memory_budget&,
                bool include_cache,working_fitch_index_metrics&,uint64_t&,uint64_t&,error&,
                scan_index* promotion=nullptr,working_fitch_index_promotion_metrics* = nullptr,
                query_scratch* = nullptr) const noexcept;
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
    // One worker exclusively uses this binding until its task joins. Only
    // these private buffers mutate; shared index arrays remain immutable.
    mutable query_scratch scratch_{};
    query_lane(const scan_index& index,const working_tree& tree,memory_budget& memory) noexcept
      :index_{&index},tree_{&tree},memory_{&memory},scratch_{memory} {}
   public:
    query_lane() noexcept=default;
    query_lane(query_lane&&) noexcept=default;
    query_lane& operator=(query_lane&&) noexcept=default;
    query_lane(const query_lane&)=delete;
    query_lane& operator=(const query_lane&)=delete;
    // Joined queries have ended. Keep only SCORE-owned capacity, with no
    // WORK/index borrow across coordinator promotion or exact rebinding.
    void retire_binding() noexcept { index_=nullptr;tree_=nullptr; }
    bool score_trial(const working_tree&,const spr_result&,const fitch_options&,
                     working_fitch_index_metrics&,uint64_t&,uint64_t&,error&) const noexcept;
  };
  explicit scan_index(memory_budget& memory,uint64_t growth_rows=0) noexcept : memory_{memory},
    dense_{memory,true},order_{memory,true},parents_{memory,true},costs_{memory,true},
    sites_{memory,true},masks_{memory,true},support_rows_{memory,true},support_cache_{memory,true},growth_rows_{growth_rows} {}
  scan_index(const scan_index&)=delete;
  scan_index& operator=(const scan_index&)=delete;
  bool prepare(const working_tree&,const fitch_options&,working_fitch_leaf_access,
               working_fitch_index_metrics&,error&,const support_row_plan* =nullptr) noexcept;
  bool prepare_begin(const working_tree&,const fitch_options&,working_fitch_leaf_access,
                     working_fitch_index_metrics&,error&,const support_row_plan* =nullptr) noexcept;
  uint64_t preparation_sites() const noexcept {return preparing_?sites_.size():0;}
  bool prepare_range(preparation_lane&,error&,ogi::stop_token={}) noexcept;
  // Workers have joined before this call. Their private cost buffers retire
  // here on success; failures leave the shared index unbindable.
  bool prepare_finish(preparation_lane*,size_t,working_fitch_index_metrics&,error&) noexcept;
  bool baseline(const working_tree&,const fitch_options&,working_fitch_leaf_access,
                working_fitch_index_metrics&,error&) noexcept;
  bool prepared() const noexcept { return ready_; }
  // Requires the owning lane0's actual pending replay, after every query lane
  // has retired. Scratch-role rejection is staged; after replay admission,
  // failure invalidates this private index and the caller resolves its token.
  // Immutable support-cache indices reject promotion before any writes.
  // No full matrix recovery copy is retained.
  bool promote_trial(const working_tree&,const spr_result&,const fitch_options&,uint64_t expected_score,
                     uint64_t expected_ua,working_fitch_index_promotion_metrics&,error&,
                     query_lane* retired=nullptr) noexcept;
  bool score_trial(const working_tree&,const spr_result&,const fitch_options&,
                   working_fitch_index_metrics&,uint64_t& score,uint64_t& ua,error&) const noexcept;
  bool bind_lane(const working_tree&,memory_budget& scratch,query_lane&,error&) const noexcept;
  uint64_t retained_payload_bytes() const noexcept;
  uint64_t baseline_score() const noexcept { return score_; }
  uint64_t baseline_ua_score() const noexcept { return ua_score_; }
  void release() noexcept;
};
}
