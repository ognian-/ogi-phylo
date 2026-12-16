#include "topology_certify_shape_search.hpp"
#include "topology_certify_shape_prices.hpp"

#include <ogi/fallible_sort_u64.hpp>

namespace matsen::larch3::topology_receipt_detail {
namespace {

constexpr size_t max_sites = 64, max_tips = 7, max_rows = 512;
constexpr double epsilon = 1e-6;

uint64_t mix(uint64_t a) noexcept {
  a = (a ^ (a >> 30)) * 0xbf58476d1ce4e5b9ull;
  a = (a ^ (a >> 27)) * 0x94d049bb133111ebull;
  return a ^ (a >> 31);
}

struct column {
  uint64_t site{};
  double price{}, slack{};
};
struct choice {
  size_t id{};
  unsigned pattern{};
  double priority{};
};
struct offer {
  unsigned weights[max_sites]{};
  unsigned debit{};
  double gain{};
};
struct retained {
  uint64_t hash{};
  unsigned debit{};
};

struct separator {
  topology_bound_input input;
  const double* prices;
  const hybrid_packing* packing;
  size_t n;
  uint64_t limit, pass;
  memory_budget& memory;
  topology_bound_meter& work;
  wide_recipe& out;
  shape_report& report;
  error& err;

  buffer<column> active{memory, true};
  buffer<uint64_t> order{memory, true};
  buffer<retained> saved{memory, true};
  buffer<uint8_t> table{memory, true};
  buffer<unsigned> costs{memory, true};
  buffer<size_t> ties{memory, true};
  uint64_t tips[max_tips]{}, sites[max_sites]{};
  choice pool[max_sites]{};
  size_t count{};
  size_t trees{shape_count(n)};

  bool scan(bool trim, bool& skipped) noexcept {
    // All columns have been checked by the premise verifier. A character
    // needs at least two repeated states (including UA) to incur excess.
    for (size_t i = 0; i < input.sites; ++i) {
      if (!work.take()) return false;
      const auto& col = input.columns[i];
      if (!__builtin_isfinite(prices[i]) || col.size > input.leaves || (col.size && !col.deviations))
        return fail(err, errc::malformed, i, "invalid shape search column or price");
      if (col.size < 2) continue;
      if (trim && prices[i] >= double(n)) {
        skipped = true;
        continue;
      }
      auto valid = [](unsigned m) noexcept { return m && m <= 8 && !(m & (m - 1)); };
      if (!valid(col.reference_mask)) return fail(err, errc::malformed, i, "invalid shape search reference");
      uint64_t state[9]{};
      state[col.reference_mask] = input.leaves - col.size + 1;
      unsigned repeats = state[col.reference_mask] >= 2;
      for (size_t j = 0; j < col.size; ++j) {
        if (!work.take()) return false;
        const auto [tip, mask] = col.deviations[j];
        if (!valid(mask) || mask == col.reference_mask || tip >= input.leaves ||
            (j && col.deviations[j - 1].leaf >= tip))
          return fail(err, errc::malformed, i, "invalid shape search observation");
        if (++state[mask] == 2) ++repeats;
      }
      if (repeats < 2) continue;
      const double slack = packing ? double(packing->prices[i]) / double(packing->denominator) : 0;
      if (!order.push(active.size(), err) || !active.push({i + 1, prices[i] > 0 ? prices[i] : 0, slack}, err))
        return false;
    }
    return true;
  }

  bool prepare() noexcept {
    bool skipped{};
    if (!scan(true, skipped)) return false;
    // Keep every informative site on small problems. The dual can place all
    // of a block's price on one site, even when the complete support fits.
    if (skipped && active.size() <= max_sites) {
      order.clear();
      active.clear();
      if (!scan(false, skipped)) return false;
    }
    const auto compare = [](void* raw, uint64_t i, uint64_t j, int& cmp) noexcept {
      auto& s = *static_cast<separator*>(raw);
      if (!s.work.take()) return false;
      const auto& x = s.active[i];
      const auto& y = s.active[j];
      if (x.slack != y.slack)
        cmp = x.slack > y.slack ? -1 : 1;
      else if (x.price != y.price)
        cmp = x.price < y.price ? -1 : 1;
      else
        cmp = mix(i + s.pass) < mix(j + s.pass) ? -1 : i != j;
      return true;
    };
    const auto charge = [](void* raw, ogi::u64_sort_swap_kind) noexcept {
      return static_cast<topology_bound_meter*>(raw)->take();
    };
    return order.size() < 2 ||
           (ogi::controlled_fallible_sort_u64(order.data(), order.size(), compare, this, {&work, charge}) &&
            work.take(2 * trees) && costs.resize(trees, err) && ties.resize(trees, err));
  }

  // Draw a witness of a four-cycle in a pair of state partitions. Keep a
  // representative named rank per cell, except that UA already witnesses
  // the reference-reference cell. Choose extra cells before arbitrary tips.
  bool crossing(size_t a, size_t b, uint64_t seed, size_t& used) noexcept {
    const auto& x = input.columns[active[a].site - 1];
    const auto& y = input.columns[active[b].site - 1];
    if (!work.take(48)) return false;
    uint64_t cells[16]{};
    unsigned rows[4]{};
    const auto ref =
        4 * __builtin_ctz(unsigned(x.reference_mask)) + __builtin_ctz(unsigned(y.reference_mask));
    rows[ref / 4] = 1u << (ref % 4);
    size_t i{}, j{};
    while (i < x.size || j < y.size) {
      if (!work.take()) return false;
      const auto l = i < x.size ? x.deviations[i].leaf : UINT64_MAX;
      const auto r = j < y.size ? y.deviations[j].leaf : UINT64_MAX;
      const auto u = __builtin_ctz(unsigned(l <= r ? x.deviations[i++].mask : x.reference_mask));
      const auto v = __builtin_ctz(unsigned(r <= l ? y.deviations[j++].mask : y.reference_mask));
      auto& cell = cells[4 * u + v];
      const auto rank = (l <= r ? l : r) + 1;
      if (!cell || mix(rank ^ seed) < mix(cell ^ seed)) cell = rank;
      rows[u] |= 1u << v;
    }
    for (unsigned u = 0; u < 3; ++u) {
      for (unsigned v = u + 1; v < 4; ++v) {
        auto shared = rows[u] & rows[v];
        if (__builtin_popcount(shared) < 2) continue;
        for (size_t k = 0; k < 2; ++k) {
          const auto lane = unsigned(__builtin_ctz(shared));
          shared &= shared - 1;
          for (unsigned h = 0; h < 2; ++h) {
            const auto row = h ? v : u;
            auto& cell = cells[4 * row + lane];
            if (cell) tips[used++] = cell - 1;
            cell = 0;
          }
        }
        for (unsigned z = 0; used < n && z < 16; ++z) {
          const auto cell = cells[(z + seed) % 16];
          if (cell) tips[used++] = cell - 1;
        }
        return true;
      }
    }
    return true;
  }

  bool sample(size_t& first, size_t& second) noexcept {
    uint64_t seed = mix(mix(pass + 1) + report.panels);
    const auto size = order.size();
    first = order[report.panels % size];
    second = SIZE_MAX;
    size_t used{};
    for (size_t k = 0; !used && k < size && k < 64; ++k) {
      if (!work.take()) return false;
      const auto other = order[(seed % size + k) % size];
      if (other == first) continue;
      if (!crossing(first, other, seed, used)) return false;
      if (used) second = other;
    }
    while (used < n) {
      if (!work.take(1 + used)) return false;
      seed = mix(seed + 1);
      const auto t = seed % input.leaves;
      size_t i{};
      while (i < used && tips[i] != t)
        ++i;
      if (i == used) tips[used++] = t;
    }
    if (!work.take(n * n)) return false;
    for (size_t i = 1; i < n; ++i) {
      auto j = i;
      const auto t = tips[j];
      while (j && tips[j - 1] > t) {
        tips[j] = tips[j - 1];
        --j;
      }
      tips[j] = t;
    }
    return true;
  }

  // Canonical state partition of the projection. Equal partitions have
  // identical excess vectors. For large inputs vary the representative by
  // pass and panel, so the LP can still choose different original sites.
  bool collect(size_t first, size_t second) noexcept {
    count = 0;
    const auto cap = active.size() <= max_sites ? max_sites : size_t{24};
    for (size_t i = 0; i < active.size(); ++i) {
      if (!work.take(n + 1)) return false;
      const auto& item = active[i];
      const auto& col = input.columns[item.site - 1];
      unsigned names[9]{}, seen[9]{}, unique{1}, repeats{}, pattern{};
      names[col.reference_mask] = seen[col.reference_mask] = 1;
      size_t j{};
      for (size_t t = 0; t < n; ++t) {
        auto end = col.size;
        while (j < end) {
          if (!work.take()) return false;
          const auto mid = j + (end - j) / 2;
          if (col.deviations[mid].leaf < tips[t])
            j = mid + 1;
          else
            end = mid;
        }
        const auto mask =
            j < col.size && col.deviations[j].leaf == tips[t] ? col.deviations[j].mask : col.reference_mask;
        if (++seen[mask] == 2) ++repeats;
        if (!names[mask]) names[mask] = ++unique;
        pattern = (pattern << 2) | (names[mask] - 1);
      }
      if (repeats < 2) continue;
      const double tie = double(mix(mix(i + pass) + report.panels) & 65535) / 65536;
      const auto priority = (i == first || i == second ? -16. : 0.) + item.price - item.slack + 0.01 * tie;
      size_t slot = count;
      if (active.size() > max_sites) {
        if (!work.take(count)) return false;
        size_t worst{};
        for (size_t k = 0; k < count; ++k) {
          if (pool[k].pattern == pattern) {
            slot = k;
            break;
          }
          if (pool[k].priority > pool[worst].priority) worst = k;
        }
        if (slot == cap) slot = worst;
        if (slot < count && pool[slot].priority <= priority) continue;
      }
      pool[slot] = {i, pattern, priority};
      if (slot == count) ++count;
    }
    if (!work.take(count * count)) return false;
    for (size_t i = 1; i < count; ++i) {
      auto c = pool[i];
      size_t k = i;
      while (k && pool[k - 1].id > c.id) {
        pool[k] = pool[k - 1];
        --k;
      }
      pool[k] = c;
    }
    for (size_t i = 0; i < count; ++i)
      sites[i] = active[pool[i].id].site;
    return true;
  }

  bool emit(const offer& x) noexcept {
    if (x.gain <= epsilon || !x.debit || saved.size() == max_rows) return true;
    if (!work.take(count)) return false;
    size_t width{};
    uint64_t hash{};
    for (size_t i = 0; i < count; ++i) {
      if (!x.weights[i]) continue;
      ++width;
      hash = mix(hash ^ mix(sites[i]) ^ x.weights[i]);
    }
    if (width < 2) return true;
    // Keep the strongest projection of an identical inequality left side.
    // Hashes only prefilter. Equating rows requires the exact site factors.
    for (size_t k = 0; k < saved.size(); ++k) {
      if (!work.take()) return false;
      const auto& p = out.primitives[k];
      if (saved[k].hash != hash || p.count != n + width) continue;
      if (!work.take(count + n)) return false;
      auto* labels = out.labels.data() + p.first;
      size_t j = n;
      for (size_t i = 0; i < count; ++i) {
        if (!x.weights[i]) continue;
        if (labels[j].block != sites[i] || labels[j].tip != x.weights[i]) break;
        ++j;
      }
      if (j != n + width) continue;
      if (saved[k].debit < x.debit) {
        for (size_t i = 0; i < n; ++i)
          labels[i].tip = tips[i];
        saved[k].debit = x.debit;
      }
      return true;
    }
    if (!work.take(n + count) || !saved.push({hash, x.debit}, err) ||
        !out.primitives.push({hybrid_kind::shape, n, out.labels.size(), n + width}, err))
      return false;
    for (size_t i = 0; i < n; ++i)
      if (!out.labels.push({0, tips[i]}, err)) return false;
    for (size_t i = 0; i < count; ++i)
      if (x.weights[i] && !out.labels.push({sites[i], x.weights[i]}, err)) return false;
    ++report.emitted;
    if (width > report.widest) report.widest = width;
    return true;
  }

  // If every distinct non-reference profile on informative columns fits,
  // use a representative for each one. The omitted names can attach to their
  // copies at zero extra cost, and uninformative columns attain the singleton
  // floor on every tree. Price this support with the same checker as any
  // other proposal, without granting credit for that observation.
  bool complete_panel(bool& complete) noexcept {
    if (active.size() > max_sites) return true;
    const auto width = active.size();
    size_t cursor[max_sites]{}, used{};
    uint64_t profiles[max_tips][2]{};
    for (;;) {
      if (!work.take(width)) return false;
      auto tip = input.leaves;
      for (size_t j = 0; j < width; ++j) {
        const auto& c = input.columns[active[j].site - 1];
        if (cursor[j] < c.size && c.deviations[cursor[j]].leaf < tip) tip = c.deviations[cursor[j]].leaf;
      }
      if (tip == input.leaves) break;
      if (!work.take(width + used)) return false;
      uint64_t bits[2]{};
      for (size_t j = 0; j < width; ++j) {
        const auto& c = input.columns[active[j].site - 1];
        if (cursor[j] == c.size || c.deviations[cursor[j]].leaf != tip) continue;
        const auto mask = c.deviations[cursor[j]++].mask;
        const auto code = __builtin_ctz(unsigned(mask)) ^ __builtin_ctz(unsigned(c.reference_mask));
        bits[j / 32] |= uint64_t(code) << (2 * (j % 32));
      }
      size_t k{};
      while (k < used && (bits[0] != profiles[k][0] || bits[1] != profiles[k][1]))
        ++k;
      if (k < used) continue;
      if (used == n) return true;
      profiles[used][0] = bits[0];
      profiles[used][1] = bits[1];
      tips[used++] = tip;
    }
    if (!work.take(n * n + width)) return false;
    for (size_t i = 0; used < n; ++i) {
      if (i < used && tips[i] == i) continue;
      for (size_t j = used; j > i; --j)
        tips[j] = tips[j - 1];
      tips[i] = i;
      ++used;
    }
    for (size_t j = 0; j < width; ++j)
      sites[j] = active[j].site;
    if (!shape_site_prices(input, tips, n, sites, width, memory, work, table, err) ||
        !work.take(trees * width + width))
      return false;
    offer all{};
    double cost{};
    for (size_t j = 0; j < width; ++j) {
      all.weights[j] = 1;
      cost += active[j].price;
    }
    all.debit = ~0u;
    for (size_t t = 0; t < trees; ++t) {
      unsigned value{};
      for (size_t j = 0; j < width; ++j)
        value += table[j * trees + t];
      if (value < all.debit) all.debit = value;
    }
    all.gain = double(all.debit) - cost;
    count = width;
    report.panels = report.candidates = 1;
    complete = true;
    return emit(all);
  }

  // With the current weights, take a uniform distribution on the cheapest
  // trees. Choose a site by expected excess minus its LP price. Recompute the
  // true minimum after each addition. The slope can overestimate the gain
  // when the worst tree switches. Only the recomputed gap can nominate a row.
  bool price() noexcept {
    if (!shape_site_prices(input, tips, n, sites, count, memory, work, table, err) || !work.take(trees))
      return false;
    for (size_t t = 0; t < trees; ++t) {
      costs[t] = 0;
      ties[t] = t;
    }
    size_t tied = trees;
    offer best{}, compact{}, now{};
    double paid{};
    unsigned scale{1};
    for (size_t step = 0; step < 2 * count; ++step) {
      if (!work.take(count)) return false;
      size_t take = SIZE_MAX;
      double max_slope{};
      for (size_t j = 0; j < count; ++j) {
        if (now.weights[j] == 2) continue;
        if (!work.take(tied)) return false;
        const auto* row = table.data() + j * trees;
        unsigned sum{};
        for (size_t k = 0; k < tied; ++k)
          sum += row[ties[k]];
        const auto& col = active[pool[j].id];
        const double slope = double(sum) / double(tied) - col.price;
        if (slope <= epsilon) continue;
        // The first two steps prefer a sampled conflicting pair. Favor
        // unused capacity and avoid a second copy until it helps with ties.
        const double score = slope + (pool[j].priority < -8 && !now.weights[j] && step < 2 ? 10. : 0.) +
                             0.1 * col.slack - (now.weights[j] ? 0.5 : 0.);
        if (take == SIZE_MAX || score > max_slope) {
          take = j;
          max_slope = score;
        }
      }
      if (take == SIZE_MAX) break;
      if (!work.take(trees + 2 * max_sites)) return false;
      if (++now.weights[take] == 2) scale = 2;
      paid += active[pool[take].id].price;
      now.debit = ~0u;
      const auto* row = table.data() + take * trees;
      for (size_t t = 0; t < trees; ++t) {
        costs[t] += row[t];
        if (costs[t] < now.debit) {
          now.debit = costs[t];
          tied = 0;
        }
        if (costs[t] == now.debit) ties[tied++] = t;
      }
      ++report.candidates;
      now.gain = (double(now.debit) - paid) / scale;
      if (now.gain > best.gain + epsilon) best = now;
      if (step < 4 && now.gain > compact.gain + epsilon) compact = now;
    }
    return emit(compact) && emit(best);
  }

  bool run() noexcept {
    if (!prepare()) return false;
    if (order.size() < 2) return true;
    bool complete{};
    if (!complete_panel(complete)) return false;
    if (complete) return work.take(0);
    // Small cases can afford the entire projection family. Stop computing
    // binomials at the budget, before the next multiplication could overflow.
    __uint128_t subsets = 1;
    for (size_t i = 1; i <= n && subsets <= limit; ++i)
      subsets = subsets * (input.leaves - n + i) / i;
    const bool all = subsets <= limit;
    for (size_t i = 0; i < n; ++i)
      tips[i] = i;
    while (report.panels < limit && saved.size() < max_rows) {
      if (!work.take(n)) return false;
      size_t first = SIZE_MAX, second = SIZE_MAX;
      if (!all && !sample(first, second)) return false;
      if (!collect(first, second) || (count >= 2 && !price())) return false;
      ++report.panels;
      if (!all) continue;
      size_t i = n;
      while (i && tips[i - 1] == input.leaves - n + i - 1)
        --i;
      if (!i) break;
      ++tips[i - 1];
      while (i < n) {
        tips[i] = tips[i - 1] + 1;
        ++i;
      }
    }
    return work.take(0);
  }
};

} // namespace

bool discover_shapes(topology_bound_input input, const double* prices, size_t columns, size_t tips,
                     uint64_t panels, uint64_t pass, memory_budget& memory, topology_bound_meter& work,
                     wide_recipe& batch, shape_report& report, error& err,
                     const hybrid_packing* packing, buffer<unsigned>* debits) noexcept {
  if (debits) debits->clear();
  batch = wide_recipe{memory};
  report = {};
  if (!input.columns || !input.sites || input.leaves == UINT64_MAX || !prices || columns < input.sites ||
      !shape_count(tips) || (packing && (packing->prices.size() < input.sites || !packing->denominator)))
    return fail(err, errc::malformed, tips, "invalid shape search request");
  if (input.leaves < tips || !panels) return true;
  wide_recipe result{memory};
  shape_report counts{};
  separator search{input, prices, packing, tips, panels, pass, memory, work, result, counts, err};
  if (!search.run()) return false;
  if (debits) {
    if (!work.take(search.saved.size()) || !debits->resize(search.saved.size(), err)) return false;
    for (size_t j = 0; j < search.saved.size(); ++j) (*debits)[j] = search.saved[j].debit;
  }
  batch = static_cast<wide_recipe&&>(result);
  report = counts;
  return true;
}

} // namespace matsen::larch3::topology_receipt_detail
