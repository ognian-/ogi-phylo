#pragma once

#include "topology_certify_network.hpp"
#include "topology_certify_reprice.hpp"

namespace matsen::topology_certify_detail {

inline constexpr size_t topology_wide_sites = 64;

struct topology_wide_genome {
  uint64_t low{}, high{};

  unsigned allele(size_t site) const noexcept {
    return unsigned(((site < 32 ? low : high) >> (2 * (site % 32))) & 3);
  }
  topology_wide_genome with(size_t site, unsigned base) const noexcept {
    auto result = *this;
    auto& word = site < 32 ? result.low : result.high;
    const auto shift = 2 * (site % 32);
    word = (word & ~(uint64_t{3} << shift)) | (uint64_t(base) << shift);
    return result;
  }
  bool operator==(const topology_wide_genome&) const noexcept = default;
  bool operator<(const topology_wide_genome& other) const noexcept {
    return high < other.high || (high == other.high && low < other.low);
  }
};

unsigned topology_wide_hamming(topology_wide_genome, topology_wide_genome) noexcept;

struct topology_wide_support {
  topology_wide_genome latent[topology_network_arity]{};
};

struct topology_wide_catalogue {
  buffer<topology_wide_genome> observed;
  buffer<size_t> names_to_row;
  buffer<topology_wide_support> supports;
  uint64_t floor{};
  size_t width{}, components{}, unseen{}, vertices{}, prefixes{};
  topology_network_cap cap{};
  bool complete{};
  explicit topology_wide_catalogue(memory_budget& m) noexcept : observed{m}, names_to_row{m}, supports{m} {}
};

struct topology_wide_bridge_result {
  size_t exact_graphs{}, repeated_graphs{};
  bool excluded{};
};

// The supplied floor must be unconditioned on named cuts. The catalogue
// covers all intrinsic-floor supports using observed allele coordinates.
bool collect_topology_wide_catalogue(topology_bound_input, const uint64_t* sites, size_t count, uint64_t floor,
                                    topology_network_limits, memory_budget&, topology_bound_meter&,
                                    topology_wide_catalogue&, error&) noexcept;

// Floor+1 is covered only when a required cut forces a repeat and thereby
// fixes the two name groups of either allowed clone. Every candidate graph
// must have a mandatory positive bridge that conflicts with the scope.
bool check_topology_wide_bridges(const topology_wide_catalogue&, topology_reprice_scope, uint64_t score,
                                 memory_budget&, topology_bound_meter&, topology_wide_bridge_result&, error&) noexcept;

} // namespace matsen::topology_certify_detail
