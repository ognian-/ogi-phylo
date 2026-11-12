#pragma once

#include "rs_local_contributor_internal.hpp"
#include <ogi_phylo/rs_local_prepared_refinement.hpp>
#include <ogi/intrusive_owner.hpp>
#include <ogi/owned_object_array.hpp>

namespace ogi_phylo::rs_locus_trajectory_detail {struct access;}
namespace ogi_phylo::rs_local_refinement_detail {struct access;}

namespace ogi_phylo::rs_local_contributor_detail {
struct endpoint_backing;
struct endpoint_policy {
  static bool try_retain(endpoint_backing*) noexcept;
  static void release(endpoint_backing*) noexcept;
};
using endpoint_handle=ogi::intrusive_owner<endpoint_backing,endpoint_policy>;
const endpoint* endpoint_payload(const endpoint_handle&) noexcept;
// Constructs a private bounded wire payload without another key/member copy.
// Caller validates complete structure before owner publication. Both banks
// were constructed under STAGED.memory's stable provider, which outlives every
// handle. Failure leaves STAGED and the empty OUT unchanged.
bool restore_endpoint(endpoint_handle& out,endpoint& staged,rs_context_limits,
    uint64_t& work,bool& cancelled,error&) noexcept;
struct terminal_entry {
  endpoint_handle value;
  rs_local_prepared_terminal provenance{};
};
// Embedded bounded metadata, with payload release bound only to the external
// stable provider. No allocator callback points at a bank or prepared session.
struct terminal_bank {
  uint64_t attempt{},input_revision{},result_revision{},part{},count{};
  rs_local_prepared_spr_policy spr_policy{rs_local_prepared_spr_policy::best_complete};
  terminal_entry entries[8];
};
// One structural multistart result. Its provider context is this immovable
// owner; entries and their exact key/member buffers retire before that context.
// There is no whole fold, accepted score receipt or donor-fold view here.
class collection {
  friend struct ::ogi_phylo::rs_locus_trajectory_detail::access;
  friend struct ::ogi_phylo::rs_local_refinement_detail::access;
  memory_budget& memory_;
  error allocation_error_{};
  ogi::owned_object_array<endpoint> entries_;
  ogi::owned_object_array<endpoint_handle> shared_entries_;
  uint64_t best_{none},score_work_{},actual_trials_{};
  bool attempted_{},ready_{};
  static void* acquire(void*,size_t) noexcept;
  static void release(void*,void*) noexcept;
  bool prepare(uint64_t,error&) noexcept;
  bool prepare_shared(uint64_t,meter&,error&) noexcept;
 public:
  explicit collection(memory_budget& m) noexcept:memory_{m}{}
  ~collection()=default;
  collection(const collection&)=delete;collection& operator=(const collection&)=delete;
  collection(collection&&)=delete;collection& operator=(collection&&)=delete;
  bool usable() const noexcept{return ready_;}
  uint64_t count() const noexcept{return ready_?(shared_entries_.size()?shared_entries_.size():entries_.size()):0;}
  const endpoint* at(uint64_t,error&) const noexcept;
  // MAX retains the strict-first seed. A finite index is contextual-exact
  // only; the caller must materialize and freshly verify any adopted winner.
  uint64_t best_index() const noexcept{return ready_?best_:none;}
  // Literal full fixed-carrier DP cost, not spent/reserved by structural
  // finalization. The outer caller admits its own fresh publication gates.
  uint64_t score_work() const noexcept{return ready_?score_work_:0;}
  // Diagnostic actual full-pattern candidate completions, even when a later
  // stop withdrew endpoints. No key/objective/publication authority follows.
  uint64_t actual_trials() const noexcept{return actual_trials_;}
};
} // namespace ogi_phylo::rs_local_contributor_detail
