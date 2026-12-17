#include "topology_certify_tighten.hpp"
#include "topology_certify_block_count.hpp"
#include "topology_certify_wide.hpp"

#include <ogi/fallible_sort_u64.hpp>

namespace matsen::larch3::topology_receipt_detail {
namespace {

struct schedule {
  topology_bound_meter& work;
  buffer<uint64_t> slack;

  static bool compare(void* ptr, uint64_t i, uint64_t j, int& cmp) noexcept {
    auto& s = *static_cast<schedule*>(ptr);
    if (!s.work.take()) return false;
    const auto a = s.slack[i], b = s.slack[j];
    cmp = a != b ? (a < b ? -1 : 1) : (i < j ? -1 : int(i != j));
    return true;
  }
  static bool swap(void* ptr, ogi::u64_sort_swap_kind) noexcept {
    return static_cast<schedule*>(ptr)->work.take();
  }
};

struct search {
  topology_bound_input input;
  hybrid_bank& bank;
  wide_recipe& rows;
  const counter_points& points;
  wide_job& job;
  memory_budget& memory;
  topology_bound_meter& work;
  error& err;
  uint64_t live{};

  // All coefficients are one. At most 32 unsigned 32-bit terms fit
  // comfortably in a 64-bit total. The labels were checked on import.
  bool value(const hybrid_primitive& p, size_t k, uint64_t& total) noexcept {
    if (!work.take(p.count + 1)) return false;
    const auto* x = points.coordinates.data() + k * points.stride;
    total = 0;
    for (size_t j = 0; j < p.count; ++j) total += x[rows.labels[p.first + j].block - 1];
    return true;
  }

  bool probe(size_t i, uint64_t start) noexcept {
    auto& p = rows.primitives[i];
    uint64_t sites[topology_block_sites_max]{};
    if (!work.take(p.count)) return false;
    for (size_t j = 0; j < p.count; ++j) sites[j] = rows.labels[p.first + j].block;

    ++job.network_probes;
    const auto before = work.used, outer = work.limit;
    const bool local = job.network_budget < outer - before;
    if (local) work.limit = before + job.network_budget;
    topology_counted_block computed{memory};
    uint64_t floor = start;
    bool capped{};
    const bool ok = count_topology_block(input, sites, p.count, memory, work, computed, err) &&
                    advance_hybrid_network(computed, p.count, UINT64_MAX, memory, work, floor, capped, err);
    work.limit = outer;
    job.network_probe_work += work.used - before;
    // Only the explicit inner work slice may be exhausted harmlessly.
    // An interrupted level never excludes anything. Earlier completed
    // exclusions still advance the floor by one each.
    if (!ok) {
      if (!local || work.stop != topology_bound_stop::work_limit || err.code != errc::none) return false;
      work.stop = topology_bound_stop::none;
      ++job.network_stops;
    } else if (capped) {
      ++job.network_capped;
    }
    if (!work.take(0)) return false;
    if (floor == start) return true;

    uint64_t debit{};
    if (!checked_add(p.index, floor - start, debit))
      return fail(err, errc::overflow, i, "network projection overflows");
    // Count each newly violated (row, assignment) pair. Keep the point
    // mask frozen across this batch, even after an earlier exclusion.
    if (points.full) {
      for (auto mask = live; mask; mask &= mask - 1) {
        const auto k = __builtin_ctzll(mask);
        uint64_t total{};
        if (!value(p, k, total)) return false;
        if (total >= debit) continue;
        ++job.network_hits;
        job.network_mask |= uint64_t{1} << k;
      }
      job.network_missed = __builtin_popcountll(job.network_mask);
    }
    ++job.network_raised;
    job.network_extra += floor - start;
    p.kind = hybrid_kind::network;
    p.index = bank.rows[i].rhs = debit;
    return true;
  }

  bool run(size_t first, const buffer<uint64_t>& potential) noexcept {
    const auto n = potential.size();
    if (first > rows.primitives.size() || n != rows.primitives.size() - first ||
        rows.primitives.size() > bank.rows.size() || points.sites != input.sites)
      return fail(err, errc::invalid_graph, first, "invalid projection slice");
    // Test the whole bank before network changes. Do not retire points
    // here: exact dormant restoration still needs the original mask.
    if (!points.survivors(bank, live, work, err)) return false;
    schedule s{work, buffer<uint64_t>{memory, true}};
    buffer<uint64_t> order{memory, true};
    if (!work.take(n) || !s.slack.resize(n, err) || !order.reserve(n, err)) return false;
    for (size_t i = 0; i < n; ++i) {
      if (!work.take()) return false;
      const auto& p = rows.primitives[first + i];
      if (!potential[i] || p.count > job.network_width) continue;
      if (!is_projection(p.kind) || p.count > topology_block_sites_max || p.index != bank.rows[first + i].rhs)
        return fail(err, errc::invalid_graph, i, "inconsistent network projection");
      uint64_t best = UINT64_MAX;
      for (auto mask = live; mask; mask &= mask - 1) {
        uint64_t total{};
        if (!value(p, __builtin_ctzll(mask), total)) return false;
        if (total >= p.index && total - p.index < best) best = total - p.index;
      }
      s.slack[i] = best;
      if (!order.push(i, err)) return false;
    }
    job.network_eligible += order.size();
    if (order.empty()) return true;
    if (live && !ogi::controlled_fallible_sort_u64(order.data(), order.size(), schedule::compare,
                                                    &s, {&s, schedule::swap})) return false;
    for (const auto i : order) {
      if (job.network_probes >= job.network_limit) break;
      if (!probe(first + i, potential[i])) return false;
    }
    return true;
  }
};

} // namespace

bool tighten_networks(topology_bound_input input, hybrid_bank& bank, wide_recipe& rows, size_t first,
                      const buffer<uint64_t>& potential, const counter_points& points, wide_job& job,
                      memory_budget& memory, topology_bound_meter& work, error& err) noexcept {
  return search{input, bank, rows, points, job, memory, work, err}.run(first, potential);
}

} // namespace matsen::larch3::topology_receipt_detail
