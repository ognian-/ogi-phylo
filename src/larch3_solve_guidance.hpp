#pragma once

#include "larch3_certificate_cli.hpp"
#include <larch3/site_guidance.hpp>

namespace matsen::larch3 {

// Owns original one-based ranking hints. No graph or receipt views survive.
struct solve_guidance {
  memory_budget& memory;
  buffer<uint32_t> priorities;
  certificate_result replay{};
  uint64_t covered{}, positive{}, denominator{}, peak_bytes{};
  const char* method{"none"};

  explicit solve_guidance(memory_budget& m) noexcept : memory{m}, priorities{m} {}
  site_guidance view() const noexcept {
    return positive ? site_guidance{priorities.data(), priorities.size()} : site_guidance{};
  }
};

// Replay a receipt directory and independently recount its checked literal or a physical DAG derivation.
// work charges guidance including the replay, limited further by verify_work.
// False or no signal always leaves view() inactive. No bound is admitted here.
bool build_solve_guidance(const certificate_options& receipt, topology_bound_meter& work,
                          solve_guidance& output, error& err) noexcept;

} // namespace matsen::larch3
