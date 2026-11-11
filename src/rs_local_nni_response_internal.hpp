#pragma once

#include "rs_context_internal.hpp"

namespace ogi_phylo::rs_local_nni_detail {
struct edge {uint64_t child{};};
struct patterns {
  ogi::span<const uint64_t> active{};
  bool indexed{};
  uint64_t classes{},constant_total{},constant_ua{};
};
struct metrics {
  uint64_t work{},node_class_cells{},edge_class_cells{},candidates_completed{},classes_completed{},tiles{},copy_bytes{};
  bool completed{},cancelled{};
};

// One complete serial neighborhood. The caller supplies validated current
// local geometry, exact member/factoring constants and eligible edge order.
// Inputs are borrowed only during evaluate; no whole/source/context pin is
// retained. SCRATCH owns bounded tile planes and two scalar totals per edge.
// A failed evaluation withdraws every accessor; partial sums never qualify.
// Metrics still retain the actually completed candidate prefix for trial
// accounting, including a later failed store or terminal stop gate.
class responses {
  struct dual {uint64_t total{},ua{};};
  memory_budget& memory_;
  buffer<rs_context_detail::message> inside_;
  buffer<rs_context_detail::cost_row> fixed_,free_;
  buffer<dual> totals_;
  uint64_t identity_total_{},identity_ua_{},edge_count_{};
  bool ready_{};
 public:
  explicit responses(memory_budget& scratch) noexcept
    :memory_{scratch},inside_{scratch,true},fixed_{scratch,true},free_{scratch,true},totals_{scratch,true}{}
  responses(const responses&)=delete;responses& operator=(const responses&)=delete;
  bool evaluate(const rs_fold&,const rs_context&,
      const rs_local_endpoint_detail::context_profile&,const rs_context_detail::fixed_tree&,
      patterns,ogi::span<const edge>,rs_context_limits,metrics&,error&) noexcept;
  bool completed() const noexcept{return ready_;}
  uint64_t identity_total() const noexcept{return ready_?identity_total_:rs_envelope_infinity;}
  uint64_t identity_ua() const noexcept{return ready_?identity_ua_:rs_envelope_infinity;}
  // swap0 exchanges A/C, swap1 exchanges B/C for child v=(A,B), parent p=(v,C).
  uint64_t candidate_total(uint64_t edge_ordinal,uint64_t swap) const noexcept;
  uint64_t candidate_ua(uint64_t edge_ordinal,uint64_t swap) const noexcept;
};
} // namespace ogi_phylo::rs_local_nni_detail
