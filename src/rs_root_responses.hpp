#pragma once
#include "rs_envelope_internal.hpp"

namespace ogi_phylo::rs_joint_detail {
// Query-local exact attached M for declared ROOT children only. A restored
// plane is NOT a complete envelope: other nodes and selected_inside are stale.
// All consumers must read only those root-child rows. Public envelopes and
// independent fixed witness scores never consume this cache.
class root_responses {
  memory_budget& memory_;
  buffer<uint64_t> ids_;
  buffer<rs_envelope_detail::message> values_;
  uint64_t classes_{},width_{},nodes_{},capacity_classes_{},filled_{};
  bool geometry(uint64_t first,uint64_t count,uint64_t stride,
                const buffer<rs_envelope_detail::message>&,error&) const noexcept;
 public:
  explicit root_responses(memory_budget& memory) noexcept
    :memory_{memory},ids_{memory,true},values_{memory,true}{}
  bool prepare(const rs_envelope_detail::query&,const rs_envelope_detail::node& root,
               uint64_t classes,uint64_t width,uint64_t cell_limit,
               rs_envelope_detail::meter&,rs_joint_metrics&) noexcept;
  bool restore(uint64_t first,uint64_t count,uint64_t stride,
               buffer<rs_envelope_detail::message>&,bool& hit,
               rs_envelope_detail::meter&,rs_joint_metrics&) noexcept;
  bool remember(uint64_t first,uint64_t count,uint64_t stride,
                const buffer<rs_envelope_detail::message>&,
                rs_envelope_detail::meter&,rs_joint_metrics&) noexcept;
};
} // namespace ogi_phylo::rs_joint_detail
