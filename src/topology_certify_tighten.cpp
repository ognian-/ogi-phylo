#include "topology_certify_tighten.hpp"
#include "topology_certify_block_count.hpp"
#include "topology_certify_growth.hpp"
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

namespace {

// Repricing never edits the earlier bank in place. In particular a
// previously paid operand may also be used by a cut, pair, or triple.
struct support {
  uint64_t sites[topology_block_sites_max]{};
  size_t count{};
  uint64_t debit{};
  bool connected_floor{};
};

struct opportunity {
  support s{};
  double price{}, priority{};
  uint64_t tie{}, known{}, hits{};
  hybrid_kind kind{};
  bool alias{};
};

uint64_t mix_key(uint64_t x) noexcept {
  x = (x ^ (x >> 30)) * 0xbf58476d1ce4e5b9ULL;
  x = (x ^ (x >> 27)) * 0x94d049bb133111ebULL;
  return x ^ (x >> 31);
}

uint64_t key(const support& a) noexcept {
  uint64_t h = a.count;
  for (size_t j = 0; j < a.count; ++j)
    h = mix_key(h ^ a.sites[j]);
  return h;
}

bool equal(const support& a, const support& b) noexcept {
  if (a.count != b.count)
    return false;
  for (size_t j = 0; j < a.count; ++j)
    if (a.sites[j] != b.sites[j])
      return false;
  return true;
}

struct reprice {
  topology_bound_input input;
  const topology_weighted_bank& weights;
  const hybrid_repack& fit;
  const counter_points& points;
  wide_recipe& rows;
  uint64_t pass;
  network_limits limits;
  network_report& report;
  memory_budget& memory;
  topology_bound_meter& work;
  error& err;
  const wide_recipe* offers;

  // Keep the entire canonical class, including multiplicity. Distinct
  // occurrences of one pattern must charge distinct physical coordinates.
  buffer<size_t> classes{memory, true}, first{memory, true}, used{memory, true};
  buffer<uint64_t> order{memory, true};
  const uint32_t* focal{};
  uint64_t live{};

  struct slot {
    uint64_t hash{};
    size_t ordinal{};
  };
  buffer<slot> seen{memory, true};
  buffer<opportunity> queue{memory, true}, chosen{memory, true};
  buffer<uint8_t> paid{memory, true};

  double price(size_t col) const noexcept {
    if (focal)
      return focal[col];
    const auto x = fit.dual[col];
    return x > 0 ? x : 0;
  }
  static bool compare(void* ptr, uint64_t a, uint64_t b, int& cmp) noexcept {
    auto& p = *static_cast<reprice*>(ptr);
    if (!p.work.take())
      return false;
    const auto i = p.classes[a], j = p.classes[b];
    const auto x = p.price(a), y = p.price(b);
    cmp = i != j ? (i < j ? -1 : 1) : x != y ? (x < y ? -1 : 1) : a == b ? 0 : a < b ? -1 : 1;
    return true;
  }
  static bool swap(void* ptr, ogi::u64_sort_swap_kind) noexcept {
    return static_cast<reprice*>(ptr)->work.take();
  }
  bool representatives() noexcept {
    const auto n = input.sites;
    if (!canonical_projection_classes(input, memory, work, classes, err) || !work.take(4 * n + 2) ||
        !order.resize(n, err) || !first.resize(n + 1, err) || !used.resize(n + 1, err))
      return false;
    for (size_t i = 0; i < n; ++i)
      order[i] = i;
    if (!ogi::controlled_fallible_sort_u64(order.data(), n, compare, this, {this, swap}))
      return false;
    for (size_t i = n; i; --i)
      first[classes[order[i - 1]]] = i - 1;
    return true;
  }

  bool read(const wide_recipe& owner, size_t i, support& s) noexcept {
    const auto& p = owner.primitives[i];
    s.count = 0;
    if (p.kind == hybrid_kind::weight) {
      if (&owner != &rows)
        return fail(err, errc::malformed, i, "expected raw coordinate offer");
      if (weights.basis.sites != input.sites || weights.basis.columns != input.columns ||
          weights.basis.leaves != input.leaves)
        return fail(err, errc::invalid_graph, i, "inconsistent repricing basis");
      if (!projection_anchor(weights, p.index, s.sites, s.count, s.debit, work, err))
        return false;
      if (s.count > limits.width)
        s.count = 0;
      return true;
    }
    if (!is_projection(p.kind))
      return true;
    if (p.count < 2 || p.count > topology_block_sites_max || p.first > owner.labels.size() ||
        p.count > owner.labels.size() - p.first)
      return fail(err, errc::malformed, i, "invalid repricing width");
    if (p.count > limits.width)
      return true;
    s.count = p.count;
    s.debit = p.index;
    s.connected_floor = p.kind == hybrid_kind::connector;
    if (!work.take(s.count))
      return false;
    for (size_t j = 0; j < s.count; ++j) {
      const auto q = owner.labels[p.first + j];
      if (!q.block || q.block > input.sites || q.tip != 1 || (j && q.block <= s.sites[j - 1]))
        return fail(err, errc::malformed, i, "invalid repricing coordinate");
      s.sites[j] = q.block;
    }
    return true;
  }

  // Match exact site sets, never just a hash. The preceding row of
  // highest debit is the one a fresh candidate has to improve on.
  bool lookup(const support& s, size_t ordinal, uint64_t& best) noexcept {
    if (!work.take(s.count))
      return false;
    const auto h = key(s);
    auto pos = h % seen.size();
    while (seen[pos].ordinal) {
      if (!work.take())
        return false;
      if (seen[pos].hash == h) {
        support old{};
        if (!read(rows, seen[pos].ordinal - 1, old))
          return false;
        if (equal(s, old)) {
          best = old.debit;
          if (ordinal && s.debit > best)
            seen[pos].ordinal = ordinal;
          return true;
        }
      }
      if (++pos == seen.size())
        pos = 0;
    }
    if (ordinal)
      seen[pos] = {h, ordinal};
    best = 0;
    return true;
  }

  bool insert(buffer<opportunity>& dst, size_t cap, const opportunity& item) noexcept {
    size_t i = dst.size();
    if (i == cap && item.priority < dst[i - 1].priority)
      return true;
    while (i) {
      if (!work.take())
        return false;
      const auto& old = dst[i - 1];
      if (old.tie == item.tie) {
        if (!work.take(item.s.count))
          return false;
        if (equal(old.s, item.s))
          return true;
      }
      if (old.priority > item.priority || (old.priority == item.priority && old.tie < item.tie))
        break;
      --i;
    }
    if (i == cap)
      return true;
    if (dst.size() < cap && !dst.push({}, err))
      return false;
    for (size_t k = dst.size() - 1; k > i; --k)
      dst[k] = dst[k - 1];
    dst[i] = item;
    return true;
  }

  bool nominate(const support& s, bool alias, bool selected, bool fresh) noexcept {
    opportunity item{};
    if (!lookup(s, 0, item.known))
      return false;
    if (!alias && !fresh && s.debit < item.known)
      return true;
    if (!work.take(2 * s.count))
      return false;
    item.s = s;
    item.alias = alias;
    for (size_t j = 0; j < s.count; ++j) {
      const auto x = fit.dual[s.sites[j] - 1];
      if (x > 0)
        item.price += x;
    }
    for (auto mask = live; mask; mask &= mask - 1) {
      if (!work.take(s.count + 1))
        return false;
      const auto* x = points.coordinates.data() + size_t(__builtin_ctzll(mask)) * points.stride;
      uint64_t value{};
      for (size_t j = 0; j < s.count; ++j)
        value += x[s.sites[j] - 1];
      if (double(value) < item.price)
        item.price = double(value);
    }
    ++report.candidates;
    // A one-unit tightening can only cut a row at slack below one.
    // Include a few further neighbors for multi-level exclusions.
    const auto gain = double(s.debit) - item.price;
    if (!fresh && gain <= -2.0)
      return true;
    item.tie = mix_key(key(s) ^ mix_key(pass));
    // At equal slack prioritize a known component correction. A pure
    // distinct-word row can easily have a connected terminal graph and
    // thus no prospect of a network gain. Rotate back to all rows too.
    const auto contact = s.connected_floor && pass % 3 != 2;
    item.priority = gain + (fresh ? 0.25 : 0) + (selected ? 0.125 : 0) + (contact ? 0.25 : 0);
    return insert(queue, limits.screens, item);
  }

  bool collect() noexcept {
    const auto n = rows.primitives.size();
    if (!work.take(3 * n + 1) || !seen.resize(n * 2 + 1, err) || !paid.resize(n, err) ||
        !work.take(rows.selection.size()))
      return false;
    for (const auto& k : rows.selection)
      if (k.weight.numerator && k.row < n)
        paid[k.row] = 1;
    for (size_t i = 0; i < n; ++i) {
      support s{};
      uint64_t old{};
      if (!work.take() || !read(rows, i, s) || (s.count && !lookup(s, i + 1, old)))
        return false;
    }
    if (n && !representatives())
      return false;
    for (size_t i = 0; i < n; ++i) {
      support s{};
      if (!work.take() || !read(rows, i, s))
        return false;
      if (!s.count)
        continue;
      if (!nominate(s, false, paid[i], false) || !work.take(2 * s.count))
        return false;
      support alt = s;
      double delta{};
      for (size_t j = 0; j < s.count; ++j) {
        const auto col = s.sites[j] - 1, k = classes[col];
        const auto at = first[k] + used[k]++;
        if (at >= input.sites || classes[order[at]] != k)
          return fail(err, errc::invalid_graph, j, "missing projection representative");
        alt.sites[j] = order[at] + 1;
        delta += price(col) - price(order[at]);
      }
      for (size_t j = 0; j < s.count; ++j)
        used[classes[s.sites[j] - 1]] = 0;
      if (delta <= 1e-7)
        continue;
      if (!work.take(s.count * s.count))
        return false;
      for (size_t j = 1; j < s.count; ++j) {
        const auto site = alt.sites[j];
        size_t k = j;
        while (k && alt.sites[k - 1] > site) {
          alt.sites[k] = alt.sites[k - 1];
          --k;
        }
        alt.sites[k] = site;
      }
      if (!nominate(alt, true, paid[i], false))
        return false;
    }
    if (offers) {
      for (size_t i = 0; i < offers->primitives.size(); ++i) {
        support s{};
        if (!work.take() || !read(*offers, i, s) || (s.count && !nominate(s, false, false, true)))
          return false;
      }
    }
    return true;
  }

  // Reconstruct the entire floor, even when supplied an attractive price
  // from outside the committed bank. The advisory co-occurrence screen
  // only changes the order in which the metered exclusions are tried.
  bool price_one(const opportunity& item, topology_bound_meter& local, cover_screen& filter, bool& nominate_probe,
                 topology_counted_block& block, uint64_t& baseline, uint64_t& floor) noexcept {
    const auto& s = item.s;
    if (!count_topology_block(input, s.sites, s.count, memory, local, block, err))
      return false;
    for (size_t j = 0; j < s.count; ++j) {
      const auto& c = input.columns[s.sites[j] - 1];
      if (!local.take(c.size + 1))
        return false;
      unsigned states = c.reference_mask;
      for (size_t k = 0; k < c.size; ++k)
        states |= c.deviations[k].mask;
      baseline += unsigned(__builtin_popcount(states) - 1);
    }
    uint64_t metric{};
    if (!topology_structure_detail::metric_floor(block, s.count, memory, local, metric, err))
      return false;
    floor = metric > block.lower ? metric : block.lower;
    const auto distinct = block.rows.size() - 1;
    if (block.components < 3 || block.components > topology_network_limits{}.components ||
        floor <= distinct + 1 || floor - distinct > topology_network_arity ||
        item.price >= double(floor) + 2 - double(baseline) || item.known + baseline > floor)
      return true;
    bool skipped{};
    return filter.price(block, floor, nominate_probe, skipped);
  }

  bool scan() noexcept {
    // Defer uncertain screens until all strong nominations have had
    // priority. Keep only ordinal indexes to bound memory consumption.
    buffer<size_t> deferred{memory, true};
    if (!deferred.reserve(queue.size(), err))
      return false;
    for (unsigned phase = 0; phase < 2; ++phase) {
      const auto n = phase ? deferred.size() : queue.size();
      for (size_t i = 0; i < n; ++i) {
        if (!work.take())
          return false;
        const auto j = phase ? deferred[i] : i;
        auto item = queue[j];
        bool duplicate{};
        if (!work.take(chosen.size()))
          return false;
        for (const auto& entry : chosen) {
          if (item.tie != entry.tie)
            continue;
          if (!work.take(item.s.count))
            return false;
          if (equal(entry.s, item.s)) {
            duplicate = true;
            break;
          }
        }
        if (duplicate)
          continue;
        if (phase && report.probes >= limits.probes)
          break;
        if (!phase)
          ++report.screened;
        topology_counted_block block{memory};
        topology_bound_meter local{limits.probe_work};
        const auto remaining = work.limit - work.used;
        if (local.limit > remaining)
          local.limit = remaining;
        local.cancellation = work.cancellation;
        local.deadline_ns = work.deadline_ns;
        cover_screen filter{local, memory, err};
        uint64_t base{}, floor{};
        bool nominated{}, capped{};
        bool ok = price_one(item, local, filter, nominated, block, base, floor);
        const auto original = floor;
        if (ok && report.probes < limits.probes && block.components >= 3 &&
            block.components <= topology_network_limits{}.components && floor >= block.rows.size() &&
            floor - (block.rows.size() - 1) <= topology_network_arity &&
            item.price < double(floor) + 2 - double(base) && item.known + base <= floor) {
          if (nominated || phase) {
            ++report.probes;
            // A finite next-floor request enables the same attachment
            // fallback as a replay of a paid network claim.
            const auto need = item.price >= double(floor) + 1 - double(base) ? 2 : 1;
            const auto ceiling = block.rows.size() + topology_network_arity;
            auto goal = floor + need;
            if (goal > ceiling)
              goal = ceiling;
            ok = advance_hybrid_network(block, item.s.count, goal, memory, local, floor, capped, err);
            if (floor > ceiling)
              floor = ceiling;
          } else if (!deferred.push(j, err))
            return false;
        }
        work.used += local.used;
        if (!work.take(0))
          return false;
        if (!ok) {
          if (local.limit == remaining || local.stop != topology_bound_stop::work_limit ||
              err.code != errc::none) {
            if (local.stop != topology_bound_stop::none)
              work.stop = local.stop;
            return false;
          }
          ++report.capped;
          continue;
        }
        if (capped)
          ++report.capped;
        if (floor <= base || floor - base <= item.known || double(floor - base) <= item.price + 1e-7)
          continue;
        item.kind = floor > original                ? hybrid_kind::network
                    : floor > block.rows.size() - 1 ? hybrid_kind::connector
                                                    : hybrid_kind::diversity;
        item.s.debit = floor - base;
        item.priority = double(item.s.debit) - item.price;
        for (auto mask = live; mask; mask &= mask - 1) {
          if (!work.take(item.s.count + 1))
            return false;
          const auto* x = points.coordinates.data() + size_t(__builtin_ctzll(mask)) * points.stride;
          uint64_t value{};
          for (size_t k = 0; k < item.s.count; ++k)
            value += x[item.s.sites[k] - 1];
          if (value >= item.known && value < item.s.debit)
            item.hits |= mask & (~mask + 1);
        }
        if (item.hits)
          item.priority += double(__builtin_popcountll(item.hits));
        if (!insert(chosen, limits.keep, item))
          return false;
      }
    }
    return true;
  }

  bool run() noexcept {
    const auto n = input.sites;
    if (!input.columns || !n || n > SIZE_MAX / 4 - 1 || !input.leaves || input.leaves >= SIZE_MAX ||
        fit.dual.size() < n || rows.primitives.size() > SIZE_MAX / 3 - 1 || offers == &rows ||
        limits.width < 2 || limits.width > topology_block_sites_max || !limits.screens ||
        limits.screens > 65536 || !limits.keep || limits.keep > 65536 || !limits.probe_work ||
        points.count > 64 ||
        (points.count && (points.stride < n || points.stride > points.coordinates.size() / points.count)))
      return fail(err, errc::malformed, n, "invalid network repricing request");
    if (!work.take(n))
      return false;
    for (size_t i = 0; i < n; ++i)
      if (!__builtin_isfinite(fit.dual[i]))
        return fail(err, errc::malformed, i, "invalid network price");
    if (points.count && points.full) {
      live = points.viable & (UINT64_MAX >> (64 - points.count));
      if (live) {
        auto mask = live;
        for (uint64_t j = pass % unsigned(__builtin_popcountll(live)); j; --j)
          mask &= mask - 1;
        focal = points.coordinates.data() + size_t(__builtin_ctzll(mask)) * points.stride;
      }
    }
    if (!queue.reserve(limits.screens, err) || !chosen.reserve(limits.keep, err) || !collect() || !scan())
      return false;
    if (chosen.empty())
      return work.take(0);
    size_t labels{};
    for (const auto& q : chosen)
      labels += q.s.count;
    if (rows.primitives.size() > SIZE_MAX - chosen.size() || rows.labels.size() > SIZE_MAX - labels)
      return fail(err, errc::overflow, labels, "repricing candidate count overflow");
    if (!work.take(labels + chosen.size()) || !work.take(rows.labels.size()) ||
        !work.take(rows.primitives.size()) ||
        !rows.primitives.reserve(rows.primitives.size() + chosen.size(), err) ||
        !rows.labels.reserve(rows.labels.size() + labels, err) || !work.take(0))
      return false;
    uint64_t hit{};
    for (const auto& a : chosen) {
      if (!rows.primitives.push({a.kind, a.s.debit, rows.labels.size(), a.s.count}, err))
        return false;
      for (size_t j = 0; j < a.s.count; ++j)
        if (!rows.labels.push({a.s.sites[j], 1}, err))
          return false;
      ++report.added;
      if (a.kind == hybrid_kind::network)
        ++report.raised;
      if (a.alias)
        ++report.aliases;
      hit |= a.hits;
    }
    report.hits = __builtin_popcountll(hit);
    return true;
  }
};
} // namespace

bool reprice_networks(topology_bound_input input, const topology_weighted_bank& weights,
                      const hybrid_repack& fit, const counter_points& points, wide_recipe& rows,
                      uint64_t pass, network_limits limits, network_report& report, memory_budget& memory,
                      topology_bound_meter& work, error& err, const wide_recipe* offers) noexcept {
  report = {};
  err = {};
  return reprice{input, weights, fit, points, rows, pass, limits, report, memory, work, err, offers}.run();
}

} // namespace matsen::larch3::topology_receipt_detail
