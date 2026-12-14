#pragma once

#include <larch3/topology_certify.hpp>

#include "topology_certify_structure.hpp"
#include "topology_certify_shells.hpp"
#include "topology_certify_weighted_plan.hpp"

namespace matsen::larch3 {

struct certification_weight_group {
  topology_projected_block block{};
  size_t anchor{SIZE_MAX}; // Marker sites when an original block is named.
};

struct certification_plan {
  buffer<uint8_t> complement;
  buffer<topology_joint_block> blocks;
  buffer<topology_split_request> splits;
  buffer<topology_projected_block> count_blocks;
  buffer<topology_structure_rank> ranks;
  buffer<topology_structure_clause> clauses;
  buffer<uint64_t> cuts, floors, cutoff_sites, cutoff_cuts;
  buffer<certification_weight_group> weight_groups;
  topology_weighted_plan weighted_proof;
  buffer<topology_certify_detail::topology_shell_group> shell_groups;
  uint64_t shell_radius{};
  uint64_t version{};
  bool discover{};
  explicit certification_plan(memory_budget& memory) noexcept
      : complement{memory}, blocks{memory}, splits{memory}, count_blocks{memory},
        ranks{memory}, clauses{memory}, cuts{memory}, floors{memory}, cutoff_sites{memory}, cutoff_cuts{memory},
        weight_groups{memory}, weighted_proof{memory}, shell_groups{memory} {}
  topology_certify_proposals proposals() const noexcept {
    return {blocks.data(), blocks.size(), splits.data(), splits.size(), !blocks.empty() || !splits.empty()};
  }
};

bool read_certification_plan(const char*, size_t sites, size_t leaves, memory_budget&, topology_bound_meter&,
                             certification_plan&, topology_certify_report&, error&) noexcept;

} // namespace matsen::larch3
