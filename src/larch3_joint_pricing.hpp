#pragma once

#include "larch3_joint_request.hpp"
#include "larch3_plateau_pairs.hpp"

namespace matsen::larch3 {

// One immutable literal and reference per batch. A price replaces all the
// listed carriers simultaneously on that literal. It is an exact score for
// that one topology, advisory until publication and independent verification.
// The bank interns ordered child tuples, including unchanged exterior pieces.
// No layout ID or donor ID survives a call. Leaf identities belong to initial.
class joint_pricer {
  struct profile {
    plateau_detail::row_span children{}, masks{};
    uint64_t baseline{}, next{};
  };
  struct pool {
    buffer<profile> rows;
    buffer<uint64_t> head, keys;
    buffer<plateau_detail::mask_entry> masks;
    explicit pool(memory_budget& m) noexcept
        : rows{m, true}, head{m, true}, keys{m, true}, masks{m, true} {}
  };

  const plateau_detail::tree& initial;
  memory_budget& memory;
  topology_bound_meter& work;
  error& err;
  joint_bundle_pricing mode;
  memory_budget storage;
  pool retained{storage};
  uint64_t reserved{};
  bool disabled{};

  bool evaluate(pool&, bool cache, const buffer<plateau_detail::layout_node>&,
                const buffer<uint64_t>&, const buffer<plateau_detail::connector>&,
                uint64_t& total, uint64_t& actual_ua) noexcept;
  void release() noexcept;

 public:
  // Hits and misses count internal profile rows, never individual columns.
  // Work is cumulative, including failed attempts. Bytes are the retained
  // provider's peak, including overlapping old/new allocations during growth.
  uint64_t ua{}, bank_hits{}, bank_misses{}, bank_fallbacks{}, bank_bytes{},
           bank_work{}, direct_work{};

  joint_pricer(const plateau_detail::tree&, memory_budget&, topology_bound_meter&,
               error&, joint_bundle_pricing, uint64_t bank_limit = 64ULL << 20) noexcept;
  ~joint_pricer() { release(); }
  joint_pricer(const joint_pricer&) = delete;
  joint_pricer& operator=(const joint_pricer&) = delete;

  bool price(const buffer<plateau_detail::layout_node>&, const buffer<uint64_t>& links,
             const buffer<plateau_detail::connector>&, uint64_t& total) noexcept;
};

} // namespace matsen::larch3
