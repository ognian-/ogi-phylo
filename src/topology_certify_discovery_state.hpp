#pragma once

#include "topology_certify_counter.hpp"
#include "topology_certify_spread.hpp"
#include "topology_certify_temporal_features.hpp"

namespace matsen::larch3::topology_receipt_detail {

struct claim;

// Long paired projection searches can grow past the original checkpoint
// ceiling. The file is optional, metered and bounded before allocation.
inline constexpr size_t discovery_byte_limit = 192U << 20;

// Decode hints only. In particular this neither checks the matrix pin
// nor restores a bank. Every retained row must be reconstructed before
// it can be used, including the dependencies of every cut and operand.
bool read_discovery_menu(const char*, const claim&, topology_bound_input, const topology_structure_bank&,
                         const topology_weighted_bank&, wide_recipe&, memory_budget&, topology_bound_meter&,
                         error&) noexcept;

// Search hints only. These counters do not extend any per-call limit.
struct discovery_progress {
  uint64_t pass{}, stale{}, growth_scans{}, exchange_scans{}, growth_kept{};
  uint64_t pack_n{}, pack_d{};
  temporal_memory temporal{};
};

// Full precursor pool in original ordinal order, including dormant rows.
// Bank and packing are independently reconstructed, never read from disk.
struct discovery_state {
  wide_recipe rows;
  hybrid_bank bank;
  hybrid_packing packing;
  buffer<uint8_t> keep;
  buffer<hybrid_basis_index> binding;
  spread_bank history;
  counter_points points;
  buffer<uint8_t> branch;
  discovery_progress progress{};
  bool retained{};
  explicit discovery_state(memory_budget& m) noexcept
      : rows{m}, bank{m}, packing{m}, keep{m, true}, binding{m, true}, history{m}, points{m},
        branch{m, true} {}
};

// The claim and both premise banks must already have been verified.
// Failure leaves the destination unchanged. Use a private meter and error
// for optional resumption, accounting for all work even on rejected hints.
// Optionally preserve the validated frame in private staging before a
// time-limited refit. Never reopen the original file to make this copy.
// Only retain rounded keys for a caller that reconstructs and tests the
// numerical basis independently of the already checked positive slate.
bool load_discovery(const char* path, const claim&, topology_bound_input, const topology_structure_bank&,
                    const topology_weighted_bank&, discovery_state&, memory_budget&, topology_bound_meter&,
                    error&, const char* retain_path = nullptr, bool keep_rounded_basis = false,
                    bool prefer_fast_restore = false) noexcept;

// Save only named constraints before a bank extension. The caller must
// translate all displaced row ordinals before attempting a warm restart.
bool discovery_keys(const hybrid_bank&, const hybrid_carry&, size_t primitives,
                    buffer<hybrid_basis_index>&, memory_budget&, topology_bound_meter&, error&) noexcept;

// Replace the private staged checkpoint atomically. No endpoint, certificate,
// pointer, numerical inverse or unchecked proof row is ever serialized.
// If oversize is supplied, a valid extent that would exceed the 192 MiB
// sidecar limit is reported separately so a proof can still be issued.
bool save_discovery(const char* path, const claim&, const wide_recipe&, const hybrid_bank&,
                    const hybrid_carry&, const buffer<uint8_t>& keep, const spread_bank&,
                    const counter_points&, const buffer<uint8_t>* branch, const discovery_progress&,
                    memory_budget&, topology_bound_meter&, error&, size_t weight_count,
                    bool* oversize = nullptr) noexcept;

// Final continuation snapshot only. The caller must have no live branch
// log, since it names the original bank. Preserve active, paid and basic
// rows and their dependencies. The issued proof is independent of this file.
bool save_active_discovery(const char* path, const claim&, const wide_recipe&, const hybrid_bank&,
                           const hybrid_carry&, const buffer<uint8_t>& keep, const spread_bank&,
                           const counter_points&, const discovery_progress&, memory_budget&,
                           topology_bound_meter&, error&, size_t weight_count, size_t& saved_rows) noexcept;

} // namespace matsen::larch3::topology_receipt_detail
