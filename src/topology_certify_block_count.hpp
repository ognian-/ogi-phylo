#pragma once

#include <larch3/topology_certify.hpp>

#include "topology_certify_connector_chart.hpp"

namespace matsen {

inline constexpr size_t topology_block_sites_max = topology_projected_block::capacity;

struct topology_counted_block {
  buffer<uint64_t> rows;
  buffer<uint64_t> names_to_row;
  buffer<uint64_t> row_components;
  // connectors and cover_exact describe only the contact-cover problem.
  // The connectivity bound can be stronger without raising that minimum.
  uint64_t components{}, connectors{}, connectivity_floor{}, lower{};
  uint64_t boundary_incidences{};
  bool cover_exact{};

  explicit topology_counted_block(memory_budget& m) noexcept
      : rows{m}, names_to_row{m}, row_components{m} {}
};

// Coordinates are distinct, one based, and packed in this order: the first
// coordinate occupies the low two bits. A/C/G/T are represented by 0/1/2/3.
// The fixed reference follows the named ranks. Equal projected genomes map
// to the same index in strictly sorted rows, even when one rank is the UA.
// An interrupted projection leaves the output empty.
bool project_topology_block(topology_bound_input, const uint64_t* sites, size_t count,
                            memory_budget&, topology_bound_meter&, topology_counted_block&,
                            error&) noexcept;

// A work or memory stop after projection leaves the last completed floor.
// A nonempty row_components array means the Hamming-1 census completed.
bool count_topology_block(topology_bound_input, const uint64_t* sites, size_t count,
                          memory_budget&, topology_bound_meter&, topology_counted_block&,
                          error&) noexcept;

// Advisory component census only. No unseen-genome floor is computed.
bool project_topology_components(topology_bound_input, const uint64_t* sites, size_t count,
                                 memory_budget&, topology_bound_meter&, topology_counted_block&,
                                 error&) noexcept;

// Price the unit graph on an already projected set of sorted unique rows.
// This is a local floor over those terminal genomes, without named ranks.
bool count_topology_packed_rows(const uint64_t* rows, size_t row_count, size_t width,
                                memory_budget&, topology_bound_meter&, topology_counted_block&,
                                error&) noexcept;

bool collect_topology_block_contacts(const topology_counted_block&, size_t sites, memory_budget&,
                                     topology_bound_meter&,
                                     buffer<topology_certify_detail::topology_connector_candidate>&,
                                     error&) noexcept;

} // namespace matsen
