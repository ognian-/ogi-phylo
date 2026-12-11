#pragma once

#include <larch3/graph.hpp>
#include <larch3/topology_bound.hpp>

namespace matsen::larch3::topology_intake {

bool collect_leaves(const graph&, bool tree, buffer<uint64_t>&, topology_bound_meter&, error&) noexcept;
bool check_routes(const graph&, memory_budget&, topology_bound_meter&, uint64_t* total, uint64_t* ua, error&) noexcept;
bool same_observations(const graph&, const buffer<uint64_t>&, const graph&, const buffer<uint64_t>&,
                       topology_bound_meter&, error&) noexcept;
bool pin_literal(const graph&, const buffer<uint64_t>&, memory_budget&, topology_bound_meter&,
                 ogi::sha256_digest&, error&) noexcept;
bool census(const graph&, const buffer<uint64_t>&, buffer<topology_bound_column>&, uint64_t& entries,
            memory_budget&, topology_bound_meter&, topology_bound_report&, error&) noexcept;
bool gather_columns(const graph&, const buffer<uint64_t>&, buffer<topology_bound_column>&,
                    uint64_t entries, memory_budget&, buffer<topology_bound_deviation>&,
                    topology_bound_meter&, error&) noexcept;

} // namespace matsen::larch3::topology_intake
