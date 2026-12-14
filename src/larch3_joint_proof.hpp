#pragma once

#include <larch3/topology_certify.hpp>
#include "topology_certify_verify.hpp"

namespace matsen::larch3 {
struct joint_guidance;

struct joint_proof_request {
  const char* dir{};       // New private evidence directory.
  const char* source{};    // Source and witness snapshots each allow up to 512 MiB.
  const char* witness{};   // Optional. A literal on the same observation basis.
  const char* receipt{};   // Optional saved certificate for S, with optional W. Must fit in bytes.
  uint64_t work{}, verify_work{}, bytes{}; // Finite work allowances and scratch cap per phase.
  uint64_t produce_end{}, verify_end{};    // Absolute CLOCK_MONOTONIC nanoseconds.
  uint64_t guide_work{};
  topology_site_prices* prices{}; // Optional. Denominator stays zero unless a verified replay was saved.
};

struct joint_proof_result {
  topology_receipt_verification replay{};
  uint64_t production_work{}, production_peak{}, guide_work{}, guide_peak{};
  uint64_t production_ns{}, verification_ns{}, guidance_ns{};
  bool guided{};
  const char* stop{"unavailable"};
};

// Invalid inputs or IO failures return false. A budget stop may leave an
// unresolved receipt. Only verified replays contribute endpoints.
bool run_joint_proof(const joint_proof_request&, joint_guidance*, joint_proof_result&, error&) noexcept;
} // namespace matsen::larch3
