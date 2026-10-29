#pragma once
#include "rs_envelope_internal.hpp"

namespace ogi_phylo::rs_joint_detail {
struct completion_assessment {
  uint64_t lower{},skipped_classes{},skipped_tiles{};
  bool nonimproving{};
};
// One weighted prefix sum per GLOBAL CLASS TILE, not a display frontier.
// Seed collection reduces ALL original root partitions/alternatives using
// only valid root-child M rows; cached root/inside rows are never read.
class root_completion {
  memory_budget& memory_;
  buffer<uint64_t> prefix_;
  uint64_t classes_{},width_{},tiles_{},collected_{};
  bool ready_{};
 public:
  explicit root_completion(memory_budget& memory) noexcept:memory_{memory},prefix_{memory,true}{}
  bool prepare(uint64_t classes,uint64_t width,rs_envelope_detail::meter&,rs_joint_metrics&) noexcept;
  bool collect_seed_tile(const rs_envelope_detail::query&,const rs_tree&,uint64_t first,uint64_t count,
                         uint64_t stride,const buffer<rs_envelope_detail::message>&,
                         rs_envelope_detail::meter&,rs_joint_metrics&) noexcept;
  bool finish(uint64_t verified_seed,rs_envelope_detail::meter&,rs_joint_metrics&) noexcept;
  // Metered mathematical assessment only; the caller owns proper-bound versus
  // candidate coverage/counters. This is not a partial score or witness UA.
  bool assess(uint64_t processed,uint64_t conditioned,uint64_t verified_ub,completion_assessment&,
              rs_envelope_detail::meter&) const noexcept;
};
} // namespace ogi_phylo::rs_joint_detail
