#include "topology_certify_tighten.hpp"
#include "topology_certify_block_count.hpp"
#include "topology_certify_network_catalog.hpp"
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

// Advisory filter. A "yes" here only buys an ordinary metered probe.
// The verifier never consumes the cover DP or the connectivity graph.
struct cover_screen {
  struct contact { uint64_t word; unsigned mask; };
  static constexpr size_t max_contacts = 256;
  static constexpr size_t max_components = topology_network_detail::maximum_decision_components;
  static_assert(max_components <= 12);
  topology_bound_meter& work;
  memory_budget& memory;
  error& err;
  buffer<contact> multi{memory, true};
  buffer<uint8_t> cost{memory, true};

  bool add(uint64_t word, unsigned bits) noexcept {
    if (!work.take(multi.size() + 1)) return false;
    for (auto& c : multi) {
      if (c.word != word) continue;
      c.mask |= bits;
      return true;
    }
    return multi.push({word, bits}, err);
  }

  // Minimum sum of distances to a three-word median: one per
  // nonconstant site, plus one where three different states occur.
  static unsigned median(uint64_t a, uint64_t b, uint64_t c) noexcept {
    const auto changed = [](uint64_t x) noexcept {
      return (x | (x >> 1)) & 0x5555555555555555ULL;
    };
    const auto ab = changed(a ^ b), bc = changed(b ^ c);
    return unsigned(__builtin_popcountll(ab | bc) +
                    __builtin_popcountll(ab & bc & changed(a ^ c)));
  }

  // If two of four contracted components are farther apart than k+1,
  // no path through k hidden words alone can connect them. Some
  // observed component must be internal in a spanning tree. Splitting
  // there gives a pair and triple sharing that component but no hidden
  // words. The triple can branch at an observed component (two paths,
  // possibly with different attachment words) or at one hidden median.
  bool separated(const topology_counted_block& block, const unsigned (&d)[4][4],
                 unsigned budget, bool& nominate) noexcept {
    constexpr size_t limit = 128;
    const auto n = block.rows.size();
    if (n > limit) return true;
    uint64_t ordered[limit];
    size_t first[5]{};
    if (!work.take(4 * n + 4)) return false;
    for (size_t g = 0; g < 4; ++g) {
      first[g + 1] = first[g];
      for (size_t i = 0; i < n; ++i)
        if (block.row_components[i] == g) ordered[first[g + 1]++] = block.rows[i];
    }
    for (unsigned leaf = 0; leaf < 4; ++leaf) {
      const auto a = (leaf + 1) % 4, b = (leaf + 2) % 4, c = (leaf + 3) % 4;
      unsigned pair = d[leaf][a];
      if (pair > d[leaf][b]) pair = d[leaf][b];
      if (pair > d[leaf][c]) pair = d[leaf][c];
      if (pair > budget + 1) continue;
      // A path of length d uses d-1 unseen words. A three-arm tree of
      // total length t uses t-2. The same count holds for two paths.
      const auto cap = budget + 3 - pair;
      if (d[a][b] + d[b][c] <= cap || d[a][c] + d[c][b] <= cap ||
          d[b][a] + d[a][c] <= cap) return true;
      for (size_t i = first[a]; i < first[a + 1]; ++i) {
        for (size_t j = first[b]; j < first[b + 1]; ++j) {
          if (!work.take(first[c + 1] - first[c])) return false;
          for (size_t k = first[c]; k < first[c + 1]; ++k)
            if (median(ordered[i], ordered[j], ordered[k]) <= cap) return true;
        }
      }
    }
    nominate = true;
    return true;
  }

  bool price(const topology_counted_block& block, uint64_t floor,
             bool& nominate, bool& skipped) noexcept {
    using topology_network_detail::hamming;
    const auto& words = block.rows;
    const auto& label = block.row_components;
    const auto m = block.components, n = words.size();
    if (m < 3 || n != label.size() || floor < n - 1)
      return fail(err, errc::invalid_graph, n, "invalid projection for network screening");
    // The packed decision chart used to justify P7 would always stop
    // at its component cap here, even with unlimited per-probe work.
    if (m > max_components) {
      skipped = true;
      return true;
    }
    const auto budget = floor - (n - 1);
    if (budget <= 1) return true;
    unsigned near[max_components]{};
    unsigned distance[4][4]{};
    bool distant{};
    if (m == 4)
      for (auto& row : distance)
        for (auto& v : row) v = topology_block_sites_max + 1;
    multi.clear();
    if (!multi.reserve(max_contacts + 2, err)) return false;

    // A word touching two observed components must be one of the two
    // midpoints of a distance-two pair. Merge hits by actual packed word.
    for (size_t i = 1; i < n; ++i) {
      if (!work.take(i)) return false;
      for (size_t j = 0; j < i; ++j) {
        const auto a = label[i], b = label[j];
        if (a == b) continue;
        const auto d = hamming(words[i], words[j]);
        if (m == 4 && d < distance[a][b]) distance[a][b] = distance[b][a] = d;
        if (d > 3) continue;
        near[a] |= 1u << b;
        near[b] |= 1u << a;
        if (d != 2) continue;
        const auto diff = words[i] ^ words[j];
        const auto flip = diff & (uint64_t{3} << (__builtin_ctzll(diff) & ~1));
        const auto mask = (1u << a) | (1u << b);
        if (!add(words[i] ^ flip, mask) || !add(words[j] ^ flip, mask)) return false;
        if (multi.size() > max_contacts) {
          skipped = true;
          return true;
        }
      }
    }
    if (m == 4) {
      for (size_t i = 1; i < 4; ++i)
        for (size_t j = 0; j < i; ++j)
          if (distance[i][j] > budget + 1) distant = true;
      if (distant) {
        if (!separated(block, distance, unsigned(budget), nominate)) return false;
        if (nominate) return true;
      }
    }
    // Residual cover prices. A singleton is always allowed in this
    // relaxation. Connectivity below requires every unseen word to touch
    // an observed component, valid only at the minimum cover size.
    const unsigned full = (1u << m) - 1;
    if (!work.take(full + 1) || !cost.resize(full + 1, err)) return false;
    cost[0] = 0;
    for (unsigned mask = 1; mask <= full; ++mask) {
      if (!work.take(multi.size() + 1)) return false;
      const auto pivot = mask & (0u - mask);
      auto best = cost[mask ^ pivot];
      for (const auto& c : multi)
        if ((c.mask & pivot) && cost[mask & ~c.mask] < best) best = cost[mask & ~c.mask];
      cost[mask] = uint8_t(best + 1);
    }
    if (cost[full] != budget) {
      skipped = true;
      return true;
    }
    unsigned solo{}, links[max_components]{};
    if (!work.take(m)) return false;
    for (size_t i = 0; i < m; ++i)
      if (1u + cost[full ^ (1u << i)] == budget) solo |= 1u << i;
    // Join only pairs that can co-occur in one minimum cover. A
    // connected cover of size >= 2 has no isolated contact. Edges can
    // pass through a shared component or a one-step contact adjacency.
    // Different pairs can still assume incompatible completions.
    auto join = [&](unsigned mask) noexcept {
      if (2u + cost[full & ~mask] != budget) return;
      for (auto t = mask; t; t &= t - 1) links[__builtin_ctz(t)] |= mask;
    };
    for (auto t = solo; t; t &= t - 1) {
      if (!work.take(m)) return false;
      for (auto r = near[__builtin_ctz(t)] & solo; r; r &= r - 1)
        join((t & (0u - t)) | (r & (0u - r)));
    }
    size_t accepted = 0;
    for (const auto c : multi) {
      if (!work.take()) return false;
      if (1u + cost[full & ~c.mask] != budget) continue;
      if (!work.take(n + accepted)) return false;
      for (size_t i = 0; i < n; ++i) {
        const auto b = 1u << label[i];
        if ((solo & b) && hamming(c.word, words[i]) <= 2) join(c.mask | b);
      }
      for (size_t j = 0; j < accepted; ++j) {
        const auto& other = multi[j];
        if ((c.mask & other.mask) || hamming(c.word, other.word) == 1) join(c.mask | other.mask);
      }
      multi[accepted++] = c;
    }
    unsigned seen = 1, pending = 1;
    while (pending) {
      if (!work.take()) return false;
      const auto more = links[__builtin_ctz(pending)] & ~seen;
      seen |= more;
      pending = (pending & (pending - 1)) | more;
    }
    nominate = seen != full;
    return true;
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

  bool screen(cover_screen& filter, size_t i, uint64_t floor, bool& nominate) noexcept {
    const auto& p = rows.primitives[i];
    uint64_t sites[topology_block_sites_max]{};
    if (!work.take(p.count)) return false;
    for (size_t j = 0; j < p.count; ++j) sites[j] = rows.labels[p.first + j].block;
    topology_counted_block block{memory};
    bool skipped{};
    if (!project_topology_components(input, sites, p.count, memory, work, block, err) ||
        !filter.price(block, floor, nominate, skipped)) return false;
    ++job.network_screened;
    if (skipped) ++job.network_screen_skipped;
    if (nominate) ++job.network_nominated;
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
    cover_screen filter{work, memory, err};
    for (const auto i : order) {
      if (job.network_probes >= job.network_limit) break;
      if (job.network_screen_limit) {
        if (job.network_screened >= job.network_screen_limit) break;
        const auto before = work.used;
        bool nominate{};
        const auto ok = screen(filter, first + i, potential[i], nominate);
        job.network_screen_work += work.used - before;
        if (!ok) return false;
        if (!s.slack[i]) ++job.network_screen_tight;
        if (!nominate) continue;
      }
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
