#pragma once

#include <ogi_phylo/rs_part_family.hpp>

namespace ogi_phylo::rs_scaffold_detail {
struct option {const rs_fold* source{};uint64_t node{};};
struct partition {
  uint64_t begin[2]{},count[2]{};
  rs_part_partition_metrics metrics{};
};
struct port {
  rs_scaffold_part requested{};
  uint64_t leaves{},partition_begin{},partition_count{},derivations{};
};
// Families own stable thin pins. All pointer-valued compiled bindings below
// remain private and retire before these owners; public trace copies values.
struct domain {
  memory_budget& memory;
  buffer<rs_part_family*> families;
  buffer<port> ports;
  buffer<partition> partitions;
  buffer<option> options;
  explicit domain(memory_budget& owner) noexcept
    :memory{owner},families{owner},ports{owner},partitions{owner},options{owner}{}
  ~domain(){for(auto* family:families){family->~rs_part_family();memory.deallocate(family);}}
};
} // namespace ogi_phylo::rs_scaffold_detail
