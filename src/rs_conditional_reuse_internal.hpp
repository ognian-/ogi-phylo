#pragma once
#include "rs_conditional_response_internal.hpp"
#include <ogi/interval.hpp>

namespace ogi_phylo::rs_conditional_chart_detail::compact {
struct dependency {uint64_t input{},consumer{};};
struct reuse_metrics {
  uint64_t dependency_arcs{},cached_operations{},classes{},capacity_bytes{},charge_bytes{};
  uint64_t dirty_operations{},dirty_arcs{},reads{},writes{},miss_tiles{},committed_tiles{};
  bool requested{},ready{},fallback{},withdrawn{};
};

// One immutable compact query only. Rows cover every class for the admitted
// compact operations, never every original carrier node. A stamp publishes
// only a complete tile under that operation's complete selector dependency.
class response_reuse {
  memory_budget& owner_;memory_budget& scratch_;
  buffer<uint64_t> offsets_,consumers_,revisions_,slots_,pending_,stamps_;
  buffer<message> rows_;
  uint64_t nodes_{},classes_{},width_{},tiles_{},epoch_{1};bool ready_{};
  reuse_metrics progress_{};
  void clear() noexcept;
 public:
  response_reuse(memory_budget&,memory_budget&) noexcept;
  bool initialize(uint64_t nodes,uint64_t classes,uint64_t width,
      ogi::span<const dependency>,ogi::span<const uint64_t> cacheable,meter&) noexcept;
  bool invalidate(ogi::span<const uint64_t> changed,meter&) noexcept;
  bool lookup(uint64_t operation,uint64_t first,uint64_t count,const message*& tile,meter&) noexcept;
  bool read(const message* tile,uint64_t column,message&,meter&) noexcept;
  bool stage(uint64_t operation,uint64_t first,uint64_t column,const message&,meter&) noexcept;
  bool commit(ogi::span<const uint64_t> active,uint64_t first,uint64_t count,meter&) noexcept;
  // Withdrawal grants no authority and cannot fail after a spent-WORK stop.
  void withdraw() noexcept {ready_=false;progress_.ready=false;progress_.withdrawn=true;}
  const reuse_metrics& metrics() const noexcept{return progress_;}
};
} // namespace ogi_phylo::rs_conditional_chart_detail::compact
