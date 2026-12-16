#pragma once

#include "larch3_joint_window.hpp"
#include <ogi/io/byte_sink.hpp>

namespace matsen::larch3::constructive {

// Both callers require a physical TREE. A quote alone never modifies a
// chart or a proof. A successful offer names an independently rebuilt TREE.
struct report {
  uint64_t literal{}, start{}, sixth{}, terminal{}, offers{}, second_offers{}, ties{}, selected{};
  uint64_t count{}, hits{}, misses{}, debit{}, low{}, high{};
  uint64_t refinements{}, refinement{}, crossings{};
  uint64_t scans{}, reserved{}, local_checks{}, far_checks{}, stable{};
  window::report region{};
  temporal::step moves[2]{};
  const char* status{"skip"};
  const char* reason{"shape"};
  bool offered{}, ternary{}, crossed{}, neutral{};
};

bool valid(const char* policy) noexcept;
// Active policies continue from the actual admitted neutral literal.
// Other policies do not require a separate continuation.
const char* continuation(const char* policy) noexcept;
bool propose(const char* witness, const char* policy, const char* output, report&,
             memory_budget&, topology_bound_meter&, error&) noexcept;
int cli(int argc, char** argv, ogi::io::byte_sink, ogi::io::byte_sink) noexcept;

} // namespace matsen::larch3::constructive
