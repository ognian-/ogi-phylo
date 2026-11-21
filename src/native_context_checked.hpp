#pragma once
#include <ogi_phylo/native_context_boundary.hpp>

namespace ogi_phylo::native_context_detail {
// Private output diagnostics, never an input authorizing a skipped check.
struct checked_context_report {
  fitch_metrics assignment{};fitch_validation_metrics verification{};
  native_context_witness_report observations{};bool checked{};
};
// Joined active ORIGINAL-class row. Costs are UNWEIGHTED; caller applies the
// original WEIGHT exactly once. Minima/masks correspond to requested original
// W runtime nodes in their input order, and expire after the sink returns.
struct active_class_view {
  uint64_t original_class{},representative_site{},weight{},whole_identity_cost{};
  uint8_t reference{};const uint64_t* minima{};const uint8_t* masks{};size_t count{};
};
using active_class_sink=bool(*)(void*,const active_class_view&,error&) noexcept;
struct active_profile_request {
  const uint64_t* nodes{};size_t count{};uint64_t max_nodes{8192};
  active_class_sink sink{};void* context{};
};
// Non-installed compiled seam. No method accepts a trusted baseline scalar or
// caller-authored verification receipt. Only initialize_witness can bind the
// hidden baseline, after actual same-invocation fresh assignment, independent
// verification, literal TOTAL/actual-UA and original observation agreement.
struct checked_context_access {
  static const witness_data* data(const native_context_witness&) noexcept;
  static bool check_witness(const graph&,graph& canonical,const load_options& output,
      const load_options& query,fitch_options,checked_context_report&,error&,ogi::stop_token={}) noexcept;
  static bool initialize_witness(native_context_witness&,const graph&,graph& canonical,
      const load_options& output,const load_options& query,fitch_options,memory_budget& observations_owner,
      native_context_witness_limits,checked_context_report&,error&,ogi::stop_token={}) noexcept;
  // True grants only complete boundary preparation. A resource-refused profile
  // sink is separate: profile_ready=false/profile_error set, while valid local
  // boundaries survive. Semantic contradiction/cancellation refuses all outputs.
  // Unbound W or unsupported concrete-observation admission uses full fallback
  // under the SAME remaining allowance, never a refill. Full-reference mode
  // also keeps the public raw response available. Active mode retains no raw
  // inactive masks; response() is unavailable there, including zero-active cases.
  // Profile rows cover union-active original classes only. The ONE joint fixed
  // inactive TOTAL is U-sum(weight*whole_identity_cost); no per-carrier Q addition.
  static bool initialize_batch(const native_context_witness&,const uint64_t* carriers,
      native_context_boundary* const*,size_t,memory_budget& owner,memory_budget& scratch,
      native_context_boundary_limits,native_context_preparation_mode,const active_profile_request&,
      native_context_boundary_report*,native_context_boundary_batch_report&,error&,ogi::stop_token={}) noexcept;
};
} // namespace ogi_phylo::native_context_detail
