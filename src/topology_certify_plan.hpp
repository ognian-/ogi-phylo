#pragma once

#include <larch3/topology_certify.hpp>

namespace matsen::larch3 {

struct certification_plan {
  buffer<uint8_t> complement;
  buffer<topology_joint_block> blocks;
  buffer<topology_split_request> splits;
  buffer<topology_projected_block> count_blocks;
  explicit certification_plan(memory_budget& memory) noexcept
      : complement{memory}, blocks{memory}, splits{memory}, count_blocks{memory} {}
  topology_certify_proposals proposals() const noexcept {
    return {blocks.data(), blocks.size(), splits.data(), splits.size(), !blocks.empty() || !splits.empty()};
  }
};

bool read_certification_plan(const char*, size_t sites, memory_budget&, topology_bound_meter&,
                             certification_plan&, topology_certify_report&, error&) noexcept;

} // namespace matsen::larch3
