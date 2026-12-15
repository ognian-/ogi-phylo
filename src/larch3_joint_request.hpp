#pragma once

#include <larch3/topology_bound.hpp>

namespace matsen::larch3 {

enum class joint_bundle_pricing : uint8_t { direct, bank, check };
enum class joint_bundle_order : uint8_t { signed_rank, random, direct, exposure, pilot, contraction, spectral };

constexpr bool uses_contact_pilot(joint_bundle_order order) noexcept {
  return order == joint_bundle_order::pilot || order == joint_bundle_order::contraction ||
         order == joint_bundle_order::spectral;
}

class joint_profile_bank;

struct joint_bundle_options {
  // At most four simultaneous contacts and 4096 fully priced layouts.
  // The unchanged single-connector algorithm gets the first trial when
  // a requested branch is missing from the incumbent.
  uint64_t contacts{1}, trials{1};
  joint_bundle_pricing pricing{joint_bundle_pricing::direct};
  joint_bundle_order order{joint_bundle_order::signed_rank};
  // Advisory rooted triple (a,b)|c in bytewise-sorted terminal ranks, a < b.
  // It steers openings and breaks price ties. It can also seed a request
  // when there is no informative named cut.
  bool triple{};
  uint64_t a{}, b{}, c{}, seed{1};
  // Keep the incumbent clade for an unforced absence question and
  // explore alternative attachments. Requires the signed control.
  bool preserve_clade{};
  // Optional single-writer cache for the lifetime of a controller. The
  // caller budgets its capacity separately from each request's scratch.
  joint_profile_bank* persistent{};
};

struct joint_span { size_t begin{}, count{}; };
struct joint_pattern { joint_span key{}; uint64_t next{}, first{}, weight{}, excess{}; };

// Advisory all-topology branch floors at an inclusive cutoff. They grant
// no certificate or pruning rights. Only verified means a TREE was saved.
struct joint_request_report {
  const char* status{"unknown"};
  bool verified{}, required{}, represented{}, forbidden{}, new_clade{};
  uint64_t present{}, absent{}, total{}, ua{}, site{}, positions{}, scanned{}, other_site{};
  // Zero when unavailable. Bit i denotes the ith bytewise-sorted terminal.
  uint64_t cut{};
  uint64_t trials{}, contacts{}, bank_hits{}, bank_misses{}, bank_fallbacks{};
  uint64_t bank_bytes{}, bank_work{}, direct_work{};
  uint64_t persistent_hits{}, persistent_resets{}, persistent_bytes{}, persistent_work{};
  const char* reuse_policy{"unused"};
  uint64_t reuse_age{};
  uint64_t pilot_triples{}, positive_triples{}, pilot_work{}, mode_iterations{};
  bool triple_realized{}, preserved_clade{};
};

// Inspect the same named-cut ranking as build_joint_request before any
// construction. On success status is "nominated" (prefer presence when
// present <= absent) or "none". A nomination may already be satisfied.
// No TREE, trace or persistent state is produced. Errors and caps return false.
bool preview_joint_request(const char* source, const char* incumbent,
                           uint64_t generation, uint64_t cutoff,
                           memory_budget& scratch, topology_bound_meter& work,
                           joint_request_report& report, error& err) noexcept;

// Source is a frozen native TREE/DAG, incumbent an independently checked TREE.
// Both outputs must be fresh paths. A null trace disables the advisory JSON.
// True includes completed queries with no construction. False covers invalid
// input, resource stops and I/O errors. An optional caller-owned mask receives
// leaves/64 + 1 words, with bit i for named rank i and the UA bit clear.
// The mask is empty on failure and when no cut is selected. With bundles
// enabled, the best completed proposal can survive the trial work cap.
// Publication and independent verification still use the caller's meter.
bool build_joint_request(const char* source, const char* incumbent, const char* output,
                         const char* trace, uint64_t generation, uint64_t cutoff,
                         memory_budget& scratch, topology_bound_meter& work,
                         joint_request_report& report, error& err,
                         buffer<uint64_t>* cut_mask = nullptr,
                         const joint_bundle_options* bundles = nullptr) noexcept;

} // namespace matsen::larch3
