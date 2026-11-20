#pragma once
#include <ogi_phylo/graph.hpp>

namespace ogi_phylo {
namespace native_context_detail {struct witness_data;}
struct native_context_witness_limits {
  uint64_t max_nodes{1000000},max_classes{1000000},max_work{600000000000ULL};
};
struct native_context_witness_report {
  uint64_t nodes{},leaves{},columns{},classes{},work{},observation_work{},join_work{},index_work{},prepare_ns{};
  bool attempted{},prepared{},cancelled{};
};
// Immutable observation/name/ancestry preparation for one fixed ordinary whole
// witness. This is not a verification receipt: caller establishes original
// observations and performs any required whole verification. The original
// graph and its provider remain immutable/alive through this owner AND every
// boundary borrowing it. OWNER, SCRATCH and the original graph provider are
// pairwise distinct. No external mutation/reentry is permitted during a call.
// All copied observations and indexes use finite OWNER; call scratch retires.
// Failed initialization releases partial ownership and permits another attempt.
class native_context_witness {
  friend class native_context_boundary;
  native_context_detail::witness_data* data_{};memory_budget* memory_{};
 public:
  native_context_witness() noexcept=default;
  ~native_context_witness();
  native_context_witness(const native_context_witness&)=delete;
  native_context_witness& operator=(const native_context_witness&)=delete;
  void reset() noexcept;
  bool initialize(const graph&,memory_budget& owner,memory_budget& scratch,
      native_context_witness_limits,native_context_witness_report&,error&,ogi::stop_token={}) noexcept;
  bool usable() const noexcept;
  // Exact borrowed graph-object identity, never payload-ID or clone equality.
  bool is_for(const graph&) const noexcept;
  // Exact reference/name/absolute-genome match and deepest complete proper
  // inner carrier. Reuses owned sorted names and ancestry/count indexes; local
  // internal labels are irrelevant. LOCAL must be a finalized bounded part.
  // WORK is this call's actual metered prefix, including failed attempts.
  // QUERY differs from the shared OWNER and both input graph providers.
  bool match_clade(const graph& local,memory_budget& query,uint64_t max_work,
      uint64_t& work,uint64_t& carrier,error&,ogi::stop_token={}) const noexcept;
};
} // namespace ogi_phylo
