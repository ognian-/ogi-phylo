#pragma once

#include "larch3_joint_temporal.hpp"
#include <ogi/io/byte_sink.hpp>

namespace matsen::larch3::constructive {

// Both callers require a physical TREE. A quote alone never modifies a
// chart or a proof. A successful offer names an independently rebuilt TREE.
struct report {
  uint64_t literal{}, start{}, sixth{}, terminal{}, offers{}, second_offers{}, ties{}, selected{};
  uint64_t count{}, hits{}, misses{}, debit{}, low{}, high{};
  uint64_t refinements{}, refinement{}, crossings{};
  temporal::step moves[2]{};
  const char* status{"skip"};
  const char* reason{"shape"};
  bool offered{}, ternary{}, crossed{};
};

bool valid(const char* policy) noexcept;
bool propose(const char* witness, const char* policy, const char* output, report&,
             memory_budget&, topology_bound_meter&, error&) noexcept;
int cli(int argc, char** argv, ogi::io::byte_sink, ogi::io::byte_sink) noexcept;

} // namespace matsen::larch3::constructive
