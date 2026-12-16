#include "topology_certify_target.hpp"
#include "topology_certify_repack.hpp"
#include "topology_certify_wide.hpp"

namespace matsen::larch3::topology_receipt_detail {

bool retain_target(hybrid_bank& bank, wide_recipe& rows, size_t first, wide_job& job, memory_budget& memory,
                   topology_bound_meter& work, error& err) noexcept {
  const size_t end = rows.primitives.size();
  if (first > end || bank.rows.size() < end || bank.rows.size() - end != rows.cuts.size())
    return fail(err, errc::invalid_graph, first, "lost projection window");
  hybrid_target target{memory};
  target.first = first;
  target.end = end;
  target.numerator = job.target_n;
  target.denominator = job.target_d;
  if (!price_hybrid_target(bank, memory, work, target, err, {rows.selection.data(), rows.selection.size()},
                           job.pivot_limit(), job.converge)) return false;
  auto& full = target.full;
  job.target_full_n = full.packing.numerator;
  job.target_full_d = full.packing.denominator;
  job.target_kept = end - first;
  hybrid_repack* best{};
  hybrid_repack* options[]{&full, &target.first_pass, &target.second_pass, &target.prefix};
  for (size_t i = 0; i < 4; ++i) {
    auto& p = *options[i];
    if (i && !p.iterations) continue;
    ++job.solves;
    job.iterations += p.iterations;
    job.pivots += p.pivots;
    job.converged += p.converged;
    if (i == 1 || i == 2) {
      ++job.target_passes;
      job.target_solved += p.converged;
    }
    if (!p.available) continue;
    if (!work.take(p.selected.size())) return false;
    size_t count{};
    for (const auto& pick : p.selected)
      if (pick.row >= first && pick.row < end) ++count;
    if (i == 1) job.target_first = count;
    if (i == 2) job.target_second = count;
    const bool meets = __uint128_t(p.packing.numerator) * job.target_d >=
                       __uint128_t(job.target_n) * p.packing.denominator;
    if (i && (!meets || count >= job.target_kept)) continue;
    job.target_fallback = !meets;
    job.target_stage = i;
    job.target_kept = count;
    best = &p;
  }
  if (!best) {
    job.target_fallback = 1;
    return true;
  }

  // Old cuts and all paid ingredients survive. Rebase cut ordinals only
  // after mapping every positive multiplier of the retained packing.
  buffer<size_t> map{memory, true};
  if (!work.take(rows.inputs.size() + 2 * best->selected.size() + 2 * (end - first) + rows.cuts.size()) ||
      !map.resize(end - first, err)) return false;
  for (const auto& term : rows.inputs)
    if (term.row >= first) return fail(err, errc::invalid_graph, term.row, "cut depends on a new projection");
  for (const auto& pick : best->selected)
    if (pick.row >= first && pick.row < end) map[pick.row - first] = 1;
  size_t next = first;
  for (size_t j = first; j < end; ++j) {
    if (!map[j - first]) continue;
    map[j - first] = next;
    rows.primitives[next] = rows.primitives[j];
    bank.rows[next++] = bank.rows[j];
  }
  const auto omitted = end - next;
  for (size_t j = 0; j < rows.cuts.size(); ++j) bank.rows[next + j] = bank.rows[end + j];
  if (!rows.primitives.resize(next, err) || !bank.rows.resize(next + rows.cuts.size(), err)) return false;
  rows.selection = static_cast<buffer<topology_weight_selection>&&>(best->selected);
  for (auto& pick : rows.selection) {
    if (pick.row >= end) pick.row -= omitted;
    else if (pick.row >= first) pick.row = map[pick.row - first];
  }
  // The next ordinary solve checks this remapped packing from scratch.
  return true;
}
} // namespace matsen::larch3::topology_receipt_detail
