#pragma once
#include "rs_context_internal.hpp"

namespace ogi_phylo::rs_local_scaffold_detail {
class source_binding {
  struct row {uint64_t form{},prepared{};};
  memory_budget& memory_;buffer<row> rows_;buffer<uint64_t> slots_;
  bool position(uint64_t,uint64_t&,size_t&,rs_context_detail::meter&) const noexcept;
 public:
  explicit source_binding(memory_budget& memory) noexcept:memory_{memory},rows_{memory},slots_{memory}{}
  bool initialize(ogi::span<const rs_context_detail::fixed_node>,rs_context_detail::meter&) noexcept;
  bool lookup(uint64_t,uint64_t&,rs_context_detail::meter&) const noexcept;
};
}
