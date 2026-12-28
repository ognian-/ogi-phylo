#pragma once

#include "topology_certify_block_count.hpp"

namespace matsen {

// A support entry belongs to every cut indicated by a set bit. Missing
// words have empty membership and zero potential. The packed order is the
// same as for project_topology_block, including its fixed reference UA.
struct dicut_mask {
  static constexpr size_t chunks = 4;
  static constexpr const char* fields[chunks]{"membership", "membership1", "membership2", "membership3"};
  uint64_t bits[chunks]{};
  bool has(size_t i) const noexcept { return (bits[i/64] >> (i%64)) & 1; }
  void add(size_t i) noexcept { bits[i/64] |= uint64_t{1} << (i%64); }
  bool any() const noexcept { return bits[0] || bits[1] || bits[2] || bits[3]; }
};

struct dicut_vertex {
  uint64_t word{};
  dicut_mask membership{};
  uint64_t potential{};
};

struct dicut_block {
  static constexpr size_t capacity = dicut_mask::chunks * 64;
  topology_projected_block block{};
  uint64_t denominator{}, mass[capacity]{};
  size_t cuts{}, first{}, vertices{};
  bool observed{}; // lift from the observed per-coordinate alphabets
  size_t chunks() const noexcept { return (cuts + 63) / 64; }
};

struct dicut_value {
  uint64_t numerator{}, lower{}, singleton{}, memberships{}, arcs{};
};

// Check the sparse certificate against sorted distinct terminals. No
// assumption about a producer's chart, tree or floating point LP is used.
bool check_dicut(const uint64_t* terminals, size_t count, uint64_t root, const dicut_block&,
                 const dicut_vertex* support, size_t vertices, topology_bound_meter&,
                 dicut_value&, error&) noexcept;

struct dicut_certificate {
  buffer<dicut_block> blocks;
  buffer<dicut_vertex> vertices;
  uint64_t prior{}, lower{};
  explicit dicut_certificate(memory_budget& m) noexcept : blocks{m, true}, vertices{m, true} {}
  size_t rows() const noexcept {
    size_t n = vertices.size();
    for (const auto& b : blocks) n += 1 + b.block.count + b.cuts;
    return n;
  }
};

// Reconstruct all terminals and the reference directly from the original
// observations. Replace the single-site floors only on disjoint blocks.
bool check_dicut_partition(topology_bound_input, uint64_t singleton, const dicut_certificate&,
                           memory_budget&, topology_bound_meter&, uint64_t& lower, error&) noexcept;

struct dicut_search_report {
  uint64_t components{}, blocks{}, charts{}, ascents{}, solves{}, pivots{}, separated{};
  uint64_t vertices{}, arcs{}, pruned{}, upper{}, lower{}, singleton{}, potentials{}, work{};
  uint64_t contracted{}, leaves{}, shortcuts{}, parts{}, small_parts{};
};

bool discover_dicut_block(topology_bound_input, const topology_projected_block&, memory_budget&,
                          topology_bound_meter&, dicut_block&, buffer<dicut_vertex>&,
                          dicut_search_report&, error&) noexcept;

bool discover_dicut_partition(topology_bound_input, uint64_t singleton, memory_budget&,
                              topology_bound_meter&, dicut_certificate&, dicut_search_report&,
                              error&, const buffer<topology_projected_block>* supplied = nullptr) noexcept;

} // namespace matsen
