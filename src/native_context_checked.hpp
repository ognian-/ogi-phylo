#pragma once
#include <larch3/native_context_boundary.hpp>

namespace matsen {
struct native_context_enrich_policy;struct native_context_enrich_report;
struct native_context_joint_policy;struct native_context_joint_report;
}
namespace matsen::native_context_detail {
// Private output diagnostics, never an input authorizing a skipped check.
struct checked_context_report {
  fitch_metrics assignment{};fitch_validation_metrics verification{};
  native_context_witness_report observations{};bool checked{};
};
// Invocation-only genuine owner. No trusted scalar/receipt constructor/setter.
// Original W and every provider remain immutable/live until reset/destruction;
// query scratch retires after joined calls. Canonical IDs may differ: selector/
// carrier IDs ALWAYS belong to original(), never canonical().
class checked_context_session {
 friend struct checked_context_access;
 const graph* original_{};const graph* source_{};
 memory_budget* observations_owner_{};memory_budget* shared_scratch_{};
 native_context_witness_limits shared_limits_{};bool shared_started_{};
 graph canonical_{};native_context_witness shared_{};checked_context_report receipt_{};
 public:
 checked_context_session() noexcept=default;
 checked_context_session(const checked_context_session&)=delete;
 checked_context_session& operator=(const checked_context_session&)=delete;
 void reset() noexcept;
 // Admission may perform only this actual baseline check and Source binding.
 // Providers/limits are captured by reference/value for the later lazy stage;
 // all captured providers outlive the session, never round-local temporaries.
 bool initialize_baseline(const graph&,const load_options& canonical_output,const load_options& query,
     fitch_options,memory_budget& observations_owner,native_context_witness_limits,
     error&,ogi::stop_token={}) noexcept;
 // Runs shared preparation at most once, under captured providers/limits. A
 // prior usable result is an observation; a refused attempt is never refilled.
 void restrict_shared_work(uint64_t left) noexcept {
   if (left < shared_limits_.max_work) shared_limits_.max_work = left;
 }
 bool prepare_shared(error&,ogi::stop_token={}) noexcept;
 // Shared resource refusal may leave checked canonical available, usablefalse.
 bool initialize(const graph&,const load_options& canonical_output,const load_options& query,
     fitch_options,memory_budget& observations_owner,native_context_witness_limits,
     error&,ogi::stop_token={}) noexcept;
 bool checked() const noexcept;bool usable() const noexcept;
 const graph* original() const noexcept;const graph* canonical() const noexcept;
 const native_context_witness* shared() const noexcept;
 const checked_context_report& receipt() const noexcept {return receipt_;}
 checked_context_report reused_receipt() const noexcept;
 // Actual Source/W observation agreement, once for this exact immutable Source.
 // A different Source refuses; RF validation belongs independently to joint.
 // Bind before selector use; checked canonical is sufficient even if shared
 // preparation refused. Actual mismatch wins over concurrent cancellation.
 // Genuine cancellation returns resource_limit; semantic errors are unchanged.
 // No caller-supplied flag can bind this pointer.
 bool bind_source(const graph&,memory_budget& query,error&,ogi::stop_token={}) noexcept;
 bool source_is(const graph&) const noexcept;
 // Includes captured observation/query roles even before shared preparation.
 bool owns_provider(const memory_budget*) const noexcept;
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
// caller-authored verification receipt. The genuine session baseline check
// establishes fresh assignment, independent verification, literal TOTAL/actual-UA
// and original observation agreement; prepare_session binds that held baseline.
struct checked_context_access {
  static const witness_data* data(const native_context_witness&) noexcept;
  static bool prepare_session(checked_context_session&,error&,ogi::stop_token) noexcept;
  static bool check_witness(const graph&,graph& canonical,const load_options& output,
      const load_options& query,fitch_options,checked_context_report&,error&,ogi::stop_token={}) noexcept;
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
// Prepared calls share genuine same-invocation ownership, no public score/flag.
// Source must be bound before enrich; joint independently checks RF scaffold/
// observations. Outputs own bytes and outlive session. Reused receipt metrics
// are diagnostics; actual baseline/shared preparation is not charged again.
bool prepared_enrich(const graph& source,const uint64_t* source_roots,size_t count,
    const checked_context_session&,graph& family,const load_options&,
    native_context_enrich_policy,native_context_enrich_report&,error&,ogi::stop_token={}) noexcept;
bool prepared_joint(const graph& family,const uint64_t* original_w_carriers,size_t count,
    const checked_context_session&,graph& best,const load_options&,
    native_context_joint_policy,native_context_joint_report&,error&,ogi::stop_token={}) noexcept;
} // namespace matsen::native_context_detail
