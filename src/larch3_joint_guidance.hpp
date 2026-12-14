#pragma once

#include <larch3/site_guidance.hpp>
#include <larch3/topology_certify.hpp>

namespace matsen::larch3 {

// Owns only the ranking hints. No views of the certificate or witness survive.
struct joint_guidance {
  buffer<uint32_t> priorities;
  uint64_t covered{}, positive{}, groups{};
  const char* method{"none"};

  explicit joint_guidance(memory_budget& m) noexcept : priorities{m} {}
  site_guidance view() const noexcept { return {priorities.data(), priorities.size()}; }
  void clear() noexcept {
    priorities.clear();
    covered = positive = groups = 0;
    method = "none";
  }
};

// The caller checks this whole literal TREE against the same named observations
// as the certificate. No new proof endpoints or pruning rules are derived here.
bool build_joint_guidance(const graph& literal, uint64_t total,
                          const topology_certify_certificate&, const topology_certify_report&,
                          memory_budget& scratch, topology_bound_meter&, joint_guidance&, error&) noexcept;

// Call once on a freshly built guide, after checking the v5 receipt and
// matching its observation identity. Prices use original coordinate order.
// Failure leaves the existing ranking intact.
bool apply_joint_prices(joint_guidance& guide, const uint64_t* prices, size_t count,
                        uint64_t denominator, topology_bound_meter& work, error& err) noexcept;

} // namespace matsen::larch3
