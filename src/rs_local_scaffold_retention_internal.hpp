#pragma once
#include "rs_local_scaffold_internal.hpp"

namespace ogi_phylo::rs_local_scaffold_detail {
// A compact, exact atom-topology key. Existing slots and candidate ordinals
// name only this one synchronous reduction, never a saved source authority.
struct descriptor {
  buffer<uint64_t> key;
  uint64_t existing{none},candidate{none},target{none};score value{};
  explicit descriptor(memory_budget& memory) noexcept:key{memory,true}{}
};
class descriptor_bank {
  memory_budget& memory_;
  bool install(uint64_t,descriptor&&,rs_context_detail::meter&) noexcept;
 public:
  descriptor rows[8];uint64_t count{},limit{};
  descriptor_bank(memory_budget&,uint64_t) noexcept;
  bool wants(score value) const noexcept;
  bool existing(ogi::span<const uint64_t>,score,uint64_t,rs_context_detail::meter&) noexcept;
  bool consider(ogi::span<const uint64_t>,score,uint64_t,bool& duplicate,rs_context_detail::meter&,uint64_t target=none) noexcept;
};
} // namespace ogi_phylo::rs_local_scaffold_detail
