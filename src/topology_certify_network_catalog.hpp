#pragma once

#include "topology_certify_network.hpp"

namespace matsen::topology_network_detail {

inline constexpr size_t absent = SIZE_MAX;
inline constexpr size_t maximum_components = 12;
inline constexpr size_t maximum_decision_components = 8;

inline size_t words_for(size_t bits) noexcept { return bits ? (bits - 1) / 64 + 1 : 0; }

inline bool bit(const uint64_t* mask, size_t rank) noexcept {
  return bool((mask[rank / 64] >> (rank % 64)) & 1);
}

inline void set(uint64_t* mask, size_t rank) noexcept { mask[rank / 64] |= uint64_t{1} << (rank % 64); }

inline void clear(uint64_t* mask, size_t rank) noexcept { mask[rank / 64] &= ~(uint64_t{1} << (rank % 64)); }

template<class T>
bool push(buffer<T>& values, const T& value, topology_bound_meter& work, error& err) noexcept {
  return work.take(values.size() == values.capacity() ? values.size() + 1 : 1) && values.push(value, err);
}

inline unsigned hamming(uint64_t a, uint64_t b) noexcept {
  const auto changed = a ^ b;
  return unsigned(__builtin_popcountll((changed | (changed >> 1)) & 0x5555555555555555ULL));
}

struct catalog_summary {
  size_t vertices{}, prefixes{};
  topology_network_cap cap{};
};

struct catalog_vertex {
  uint64_t genome{}, contacts{};
  size_t first{}, count{};
};

bool decide_connector_graph(const catalog_vertex* vertices, size_t count, const uint32_t* neighbors,
                            size_t components, size_t unseen, memory_budget&, topology_bound_meter&,
                            bool& found, error&) noexcept;

using visit_catalog_case = bool (*)(void*, const topology_network_case&, bool&) noexcept;

bool visit_catalog(const topology_counted_block&, size_t width, size_t unseen,
                   topology_network_limits, const topology_network_family* halo,
                   memory_budget&, topology_bound_meter&, catalog_summary&, visit_catalog_case,
                   void*, bool& retained, error&) noexcept;

bool decide_catalog(const topology_counted_block&, size_t width, size_t unseen,
                    topology_network_limits, memory_budget&, topology_bound_meter&,
                    catalog_summary&, bool& found, error&) noexcept;

} // namespace matsen::topology_network_detail
