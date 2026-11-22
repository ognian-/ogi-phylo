#pragma once
#include <ogi_phylo/graph.hpp>

namespace ogi_phylo {
namespace native_context_detail {struct witness_data;struct checked_context_access;}
struct native_context_family_part;struct native_context_compose_limits;struct native_context_compose_report;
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
  friend struct native_context_detail::checked_context_access;
  friend bool compose_native_context_families(const native_context_witness&,const native_context_family_part*,size_t,
      graph&,const load_options&,memory_budget&,native_context_compose_limits,native_context_compose_report&,error&,ogi::stop_token) noexcept;
  native_context_detail::witness_data* data_{};memory_budget* memory_{};
  // Invocation-private binding, established only by actual fresh whole checks.
  // Public initialize never sets it and no public API consumes a trusted score.
  bool checked_baseline_{};uint64_t checked_total_{},checked_ua_{};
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
  // Read-only whole-request check on this original immutable TREE:1..8 proper
  // inner carriers, >=2 and fewer than all whole leaves, distinct and pairwise
  // nonancestor. No subset selection or new preparation. WORK is this call's
  // actual cumulative prefix (also on failure); positive finite MAX_WORK.
  // IDs are copied before WORK is reset and may alias that output.
  bool disjoint_carriers(const uint64_t*,size_t,uint64_t max_work,uint64_t& work,
      error&,ogi::stop_token={}) const noexcept;
  // Exact reference/name/absolute-genome match and deepest complete proper
  // inner carrier. Reuses owned sorted names and ancestry/count indexes; local
  // internal labels are irrelevant. LOCAL must be a finalized bounded part.
  // WORK is this call's actual metered prefix, including failed attempts.
  // QUERY differs from the shared OWNER and both input graph providers.
  bool match_clade(const graph& local,memory_budget& query,uint64_t max_work,
      uint64_t& work,uint64_t& carrier,error&,ogi::stop_token={}) const noexcept;
  // Same exact match over distinct reachable leaves below SOURCE_ROOT, without
  // extracting a local graph. SOURCE is a finalized bounded graph whose
  // ordinary observations the caller established; internal states have no
  // matching authority. QUERY is finite and differs from OWNER and both graph
  // providers. WORK includes the actual prefix on refusal or cancellation.
  bool match_clade(const graph& source,uint64_t source_root,memory_budget& query,
      uint64_t max_work,uint64_t& work,uint64_t& carrier,error&,ogi::stop_token={}) const noexcept;
};
} // namespace ogi_phylo
