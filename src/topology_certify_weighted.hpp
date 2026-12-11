#pragma once

#include <larch3/topology_certify.hpp>

namespace matsen {

struct topology_weight_fraction {
  uint64_t numerator{}, denominator{1};
};

struct topology_weight_coordinate {
  uint64_t site{};
  topology_weight_fraction factor{1, 1};
};

enum class topology_weight_kind : uint8_t {
  projection, intrinsic, incidence, threshold, markers, integral_triangle, component
};

struct topology_weight_row {
  size_t first{}, count{};
  topology_weight_fraction excess{};
  topology_weight_kind kind{};
  uint64_t left{}, right{}, witness{};
};

struct topology_weight_selection {
  size_t row{};
  topology_weight_fraction weight{};
};

struct topology_weight_congruence {
  size_t row{};
  int64_t multiplier{};
};

// Each parity bank is a view into a complete, independently checked slate.
struct topology_weight_slate_view {
  const topology_weight_selection* data{};
  size_t size{};
};
struct topology_weight_slate_range { size_t first{}, size{}; };

struct topology_weighted_bank {
  buffer<uint8_t> singleton;
  buffer<topology_weight_coordinate> coordinates;
  buffer<topology_weight_row> rows;
  buffer<uint64_t> marker_sites;
  buffer<uint64_t> component_blocks;
  topology_bound_input basis{};
  uint64_t baseline{};
  bool initialized{};
  explicit topology_weighted_bank(memory_budget& m) noexcept
      : singleton{m}, coordinates{m}, rows{m}, marker_sites{m}, component_blocks{m} {}
};

struct topology_weighted_certificate {
  topology_weighted_bank bank;
  buffer<topology_weight_selection> selected;
  buffer<topology_weight_fraction> dual_prices;
  buffer<topology_weight_selection> parity_picks;
  buffer<topology_weight_slate_range> parity_slates;
  buffer<topology_weight_congruence> parity_equations;
  uint64_t parity_modulus{}, parity_target{};
  explicit topology_weighted_certificate(memory_budget& m) noexcept
      : bank{m}, selected{m}, dual_prices{m}, parity_picks{m}, parity_slates{m}, parity_equations{m} {}
};

struct topology_weighted_report {
  topology_weight_fraction rational{}, dual{};
  uint64_t lower{}, parities{}, projected_groups{}, trials{};
  bool available{}, complete{}, dual_available{}, portfolio_optimal{};
};

bool initialize_topology_weighted(topology_bound_input, topology_weighted_bank&,
                                 memory_budget&, topology_bound_meter&, error&) noexcept;

// Append a row proved by a typed numerical stage. Coordinates must be
// strictly increasing. Proposal data must pass through its row producer.
bool append_topology_weighted(topology_weighted_bank&, const topology_weight_coordinate*, size_t,
                             topology_weight_fraction excess, topology_weight_kind, uint64_t left,
                             uint64_t right, uint64_t witness, topology_bound_meter&, error&) noexcept;
bool append_topology_weighted_block(topology_weighted_bank&, const uint64_t*, size_t, uint64_t lower,
                                   topology_weight_kind, uint64_t left, topology_bound_meter&, error&) noexcept;
bool append_topology_weighted_rank(topology_weighted_bank&, const topology_projected_block&, uint64_t,
                                  const topology_projected_block&, uint64_t, uint64_t rank,
                                  uint64_t left, uint64_t right, topology_bound_meter&, error&) noexcept;
bool append_topology_weighted_threshold(topology_weighted_bank&, const topology_projected_block&, uint64_t,
                                       uint64_t threshold, const topology_projected_block*, uint64_t,
                                       uint64_t other_threshold, uint64_t left, uint64_t right,
                                       topology_bound_meter&, error&, uint64_t clause = UINT64_MAX) noexcept;
bool price_topology_weighted_projection(topology_bound_input, const uint64_t*, size_t, topology_weighted_bank&,
                                       memory_budget&, topology_bound_meter&, error&) noexcept;
bool price_topology_weighted_triangle(topology_bound_input, const uint64_t (&sites)[3], topology_weighted_bank&,
                                     topology_bound_meter&, error&) noexcept;
bool cross_topology_weighted_binary(const topology_weighted_bank&, uint64_t, uint64_t, topology_bound_meter&,
                                   bool& crosses, error&) noexcept;
// In a marker row, left records the caller's anchor block identity, right is
// the start in bank.marker_sites, and witness is the number of marker sites.
bool price_topology_weighted_markers(topology_bound_input, const topology_projected_block& anchor,
                                    uint64_t anchor_floor, const uint64_t* markers, size_t count,
                                    uint64_t anchor_id, topology_weighted_bank&, memory_budget&,
                                    topology_bound_meter&, error&, uint64_t goal = 0) noexcept;

// The optional dual is dense over the original sites, including zero prices.
bool check_topology_weighted(const topology_weighted_bank&, topology_weight_slate_view,
                            const topology_weight_fraction* dual, memory_budget&, topology_bound_meter&,
                            topology_weighted_report&, error&) noexcept;
bool inspect_topology_weighted_slate(const topology_weighted_bank&, topology_weight_slate_view,
                                    uint8_t* live, uint8_t* tight, topology_weight_fraction& total,
                                    memory_budget&, topology_bound_meter&, error&) noexcept;
bool check_topology_weighted_parity(const topology_weighted_bank&, const topology_weight_slate_view*, size_t,
                                   const topology_weight_congruence*, size_t, uint64_t modulus,
                                   memory_budget&, topology_bound_meter&, uint64_t& excluded, error&) noexcept;

// Search computes slates over a preverified bank. Discovery of fresh groups
// and selection are separately metered. Any sealed slate survives a stop.
bool extend_topology_weighted(topology_bound_input, const topology_projected_block*, size_t,
                             topology_weighted_certificate&, topology_weighted_report&,
                             memory_budget&, topology_bound_meter&, error&) noexcept;
bool select_topology_weighted(topology_weighted_certificate&, topology_weighted_report&,
                             memory_budget&, topology_bound_meter&, error&) noexcept;
bool polish_topology_weighted(topology_weighted_certificate&, topology_weighted_report&,
                             memory_budget&, topology_bound_meter&, error&) noexcept;
bool prove_topology_weighted(topology_bound_input, const topology_projected_block*, size_t,
                            memory_budget&, topology_bound_meter&, topology_weighted_certificate&,
                            topology_weighted_report&, error&) noexcept;

} // namespace matsen
