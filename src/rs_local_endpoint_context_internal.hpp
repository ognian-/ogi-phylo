#pragma once
#include "rs_context_internal.hpp"
#include "rs_local_selected_context_internal.hpp"

namespace ogi_phylo::rs_local_endpoint_detail {
// Optional immutable free-reference boundary rows. F remains in the pinned
// context; G excludes only the original reference-UA edge. These parent-side
// outside rows join a local response that ALREADY includes its incoming edge.
// Row ordinals are the pinned context's exact global class IDs. This object is
// private construction state, never a caller-supplied score/witness authority.
// Its provider and every provider retained by the context outlive this owner.
class context_profile {
  friend class ::ogi_phylo::rs_context;
  memory_budget* memory_{};
  rs_context context_{};
  buffer<rs_context_detail::cost_row> rows_{};
  uint64_t work_{},copy_bytes_{};
  bool attempted_{},ready_{};
 public:
  explicit context_profile(memory_budget&) noexcept;
  ~context_profile()=default;
  context_profile(const context_profile&)=delete;
  context_profile& operator=(const context_profile&)=delete;
  context_profile(context_profile&&) noexcept;
  context_profile& operator=(context_profile&&) noexcept;
  // Opt-in ordinary construction. Legacy public context constructors request
  // no profile and keep their original allocation/WORK path. Profile rows use
  // OUTPUT itself; QUERY is the existing separate bounded inside-tile scratch.
  bool initialize(rs_context&,const rs_fold&,uint64_t cut,memory_budget& output,
      memory_budget& query,rs_context_limits,rs_context_metrics&,error&) noexcept;
  bool initialize_cached(rs_context&,const rs_fold&,uint64_t,
      const rs_context_detail::selected_context_view&,memory_budget&,memory_budget&,
      rs_context_limits,rs_context_metrics&,error&) noexcept;
  // Both cuts keep the existing proper/disjoint paired-context guards. Null
  // profile pointers leave that side on its original construction path.
  static bool initialize_pair(rs_context&,rs_context&,const rs_fold&,uint64_t,uint64_t,
      memory_budget& output,memory_budget& query,rs_context_limits,
      rs_context_metrics&,rs_context_metrics&,error&,context_profile*,context_profile*) noexcept;
  bool usable() const noexcept;
  bool matches(const rs_context&) const noexcept;
  uint64_t row_count() const noexcept;
  const rs_context_detail::cost_row* row(uint64_t global_class) const noexcept;
  uint64_t work() const noexcept{return work_;}
  uint64_t copy_bytes() const noexcept{return copy_bytes_;}
  // Releases rows before the context/source pin. The same provider remains
  // selected for a later construction; moved-from owners are also reusable.
  void clear() noexcept;
};
} // namespace ogi_phylo::rs_local_endpoint_detail
