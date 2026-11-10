#pragma once
#include <ogi_phylo/rs_context.hpp>
namespace ogi_phylo::rs_local_contributor_detail {
// Call-local owner observation only; never persisted or accepted as authority.
struct backing_record {
  const void* identity{};const memory_budget* provider{};
  uint64_t references{},nodes{},partitions{},slots{},alternatives{},record_capacity_bytes{},provider_owned_bytes{};
  bool topology_bearing{},observation_delegate{};
};
}
