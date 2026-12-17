#pragma once

#include "topology_certify_repack.hpp"
#include "topology_certify_wide_recipe.hpp"

namespace matsen::larch3::topology_receipt_detail {

struct claim;
struct transfer_report {
  uint64_t bytes{}, supports{}, proposed{}, shapes{}, violated{}, skipped{};
  bool truncated{};
  uint64_t priced{}, reused{};
};

// A single checked target and one frozen donor for the lifetime of a
// minibatch loop. The cache holds target-reconstructed proposals only.
// Discard it when that loop exits. A new search always reopens the donor.
struct transfer_session {
  explicit transfer_session(memory_budget& m) noexcept
      : owner{&m}, labels{m, true}, menu{m, true}, queue{m, true} {}

  // Optionally exclude equal or stronger rows from an already replayed
  // recipient, including transient projections absent from its weight bank.
  // Borrow the immutable recipe until the first transfer_projections call.
  void bind(const wide_recipe& rows) noexcept { if (!batches) prior = &rows; }

  // 0 requests adaptive scheduling. 32/128/512 specify a single batch.
  // A return of zero ends the donation phase.
  uint64_t next(uint64_t requested, uint64_t remaining_work) const noexcept;
  // Call once after a successful refit. Paid counts selected new donor
  // rows only. Spent includes proposal work, replay and the complete fit.
  void observe(uint64_t added, uint64_t paid, uint64_t spent,
               uint64_t before_lower, uint64_t after_lower,
               uint64_t before_n, uint64_t before_d, uint64_t after_n, uint64_t after_d) noexcept;

  struct candidate {
    size_t first{}, count{}, tips{};
    uint64_t existing{}, debit{};
    unsigned priority{};
    bool issued{};
    double margin{};
  };

private:
  friend bool transfer_projections(topology_bound_input, const claim&, const char*,
                                   const topology_weighted_bank&, const hybrid_repack&, uint64_t,
                                   memory_budget&, topology_bound_meter&, wide_recipe&, transfer_report&,
                                   error&, transfer_session*) noexcept;
  memory_budget* owner;
  const wide_recipe* prior{};
  buffer<hybrid_label> labels;
  buffer<candidate> menu;
  buffer<uint64_t> queue;
  const topology_bound_column* columns{};
  const topology_weighted_bank* weights{};
  const char* donor{};
  ogi::sha256_digest observation{}, reference{};
  uint64_t supports{}, batches{}, proposed{}, last_work{}, last_gain{}, desired{}, leaves{};
  size_t sites{};
  size_t cursor{};
  bool done{}, pending{};
};

// The target claim, observations and premise bank have already been checked.
// A sealed donor frame with matching identities supplies coordinate hints
// only. Reconstruct connector and shared-shape proposals in the target basis.
// There is no imported selection, debit, cut, occurrence or proof endpoint.
// Failure clears the proposal batch. Only subsequent native replay and exact
// joint packing can grant credit. A metered prefix may omit some supports.
bool transfer_projections(topology_bound_input, const claim& target, const char* donor_path,
                          const topology_weighted_bank&, const hybrid_repack&, uint64_t cap,
                          memory_budget&, topology_bound_meter&, wide_recipe&, transfer_report&,
                          error&, transfer_session* = nullptr) noexcept;

} // namespace matsen::larch3::topology_receipt_detail
