#pragma once

#include <larch3/topology_bound.hpp>

namespace matsen::family {

struct cover_row {
  size_t begin{}, count{}, paid_begin{}, paid_count{};
};

struct cover_report {
  buffer<cover_row> rows;
  buffer<uint64_t> masks;  // [clade * words + w], least significant word first
  buffer<uint64_t> sites;  // one-based representative per required clade
  buffer<uint64_t> paid;   // one-based representative per paid partition
  size_t words{};
  uint64_t baseline{}, groups{}, informative{}, edges{}, branches{};

  explicit cover_report(memory_budget& m) noexcept : rows{m}, masks{m}, sites{m}, paid{m} {}
};

// Given a verified attainable upper bound, enumerate all covers attaining
// upper - baseline. Any cheaper cover makes this decomposition unsupported.
// At equality, paid partitions must spend exactly one extra change per copy.
// Every unpaid binary partition with two repeated states forces its clade.
bool covers(topology_bound_input, uint64_t upper, memory_budget&, topology_bound_meter&,
            cover_report&, error&) noexcept;

}  // namespace matsen::family
