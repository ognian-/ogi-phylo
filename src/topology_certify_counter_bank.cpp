#include "topology_certify_counter.hpp"
#include "topology_certify_wide.hpp"

#ifdef LARCH3_RESEARCH_CONTROLS
#include <ogi/io/owned_readonly_file.hpp>
#include <ogi/parse_decimal_u64.hpp>
#endif

namespace matsen::larch3::topology_receipt_detail {
#ifdef LARCH3_RESEARCH_CONTROLS
#include "topology_certify_research_counter_bank.inc"
#endif

bool counter_points::survivors(const hybrid_bank& bank, uint64_t& live,
                               topology_bound_meter& work, error& err) const noexcept {
  live = viable;
  if (!full) return true;
  if (stride != bank.columns || sites != bank.sites)
    return fail(err, errc::malformed, 0, "point dimensions differ from bank");
  for (auto mask = viable; mask; mask &= mask-1) {
    const auto i = __builtin_ctzll(mask);
    const auto* x = coordinates.data() + i * stride;
    for (const auto& r : bank.rows) {
      if (!work.take(r.count + 1)) return false;
      __int128_t sum{};
      for (size_t j = 0; j < r.count; ++j) {
        const auto cell = bank.coefficients[r.first + j];
        if (__builtin_add_overflow(sum, __int128_t(cell.value) * x[cell.column], &sum))
          return fail(err, errc::overflow, i, "point evaluation overflow");
      }
      if (sum < r.rhs) {
        live &= ~(uint64_t(1) << i);
        break;
      }
    }
  }
  return true;
}

bool counter_points::filter(const hybrid_bank& bank, wide_job& job, bool initial,
                            topology_bound_meter& work, error& err) noexcept {
  if (!full) return true;
  uint64_t live{};
  if (!survivors(bank, live, work, err)) return false;
  viable = live;
  job.point_live = __builtin_popcountll(viable);
  if (initial) {
    job.point_initial = job.point_live;
    job.point_stale = count - job.point_live;
  }
  job.point_eliminated = job.point_initial - job.point_live;
  return true;
}
} // namespace matsen::larch3::topology_receipt_detail
