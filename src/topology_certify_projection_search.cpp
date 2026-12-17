#include "topology_certify_projection_search.hpp"

#include "topology_certify_shape_prices.hpp"

namespace matsen::larch3::topology_receipt_detail {
namespace {

// Price a small *joint* response game. A column plays a site, a row
// plays a rooted tree on the panel. Every payoff includes the UA. Keep
// integer strategies only when their worst response beats current prices.
constexpr unsigned width = 16, maximum_tips = 6, iterations = 32;
constexpr double epsilon = 1.e-7;
constexpr size_t panels = 192;

uint64_t mix(uint64_t x) noexcept {
  x = (x ^ (x >> 30)) * 0xbf58476d1ce4e5b9ULL;
  x = (x ^ (x >> 27)) * 0x94d049bb133111ebULL;
  return x ^ (x >> 31);
}

struct column {
  size_t site{};
  double price{};
};

struct offer {
  double gain{};
  uint64_t tips[maximum_tips]{};
  size_t sites[width]{};
  uint8_t factors[width]{};
  unsigned n{}, count{}, debit{};
};

struct search {
  topology_bound_input input;
  const double* prices;
  uint64_t cap, pass;
  memory_budget& memory;
  topology_bound_meter& work;
  wide_recipe& out;
  error& err;
  buffer<column> active{memory, true};
  buffer<offer> queue{memory, true};
  buffer<uint8_t> costs{memory, true};
  buffer<unsigned> total{memory, true};
  uint64_t tips[maximum_tips]{};
  column local[width]{};
  unsigned n{}, count{};

  template <class T> bool push(buffer<T>& dst, const T& value) noexcept {
    return work.take() && (dst.size() < dst.capacity() || work.take(dst.size())) && dst.push(value, err);
  }

  bool scan() noexcept {
    const auto valid = [](unsigned m) noexcept { return m && m <= 8 && !(m & (m - 1)); };
    for (size_t s = 0; s < input.sites; ++s) {
      if (!work.take()) return false;
      const auto& c = input.columns[s];
      if (!valid(c.reference_mask) || c.size > input.leaves || (c.size && !c.deviations) ||
          !__builtin_isfinite(prices[s]))
        return fail(err, errc::malformed, s, "invalid projection column or price");
      uint64_t freq[9]{};
      unsigned repeated = input.leaves > c.size;
      for (size_t j = 0; j < c.size; ++j) {
        if (!work.take()) return false;
        const auto [v, m] = c.deviations[j];
        if (!valid(m) || m == c.reference_mask || v >= input.leaves || (j && v <= c.deviations[j - 1].leaf))
          return fail(err, errc::malformed, s, "invalid projection observation");
        if (++freq[m] == 2) ++repeated;
      }
      // A character with at most one repeated state is free on every
      // topology. Restriction cannot create an additional repeated state.
      if (repeated >= 2 && prices[s] < maximum_tips && !push(active, {s + 1, prices[s] > 0 ? prices[s] : 0}))
        return false;
    }
    return true;
  }

  bool observe(const topology_bound_column& c, uint64_t tip, uint8_t& mask) noexcept {
    size_t i{}, end = c.size;
    while (i < end) {
      if (!work.take()) return false;
      const auto k = i + (end - i) / 2;
      if (c.deviations[k].leaf < tip) i = k + 1;
      else end = k;
    }
    mask = i < c.size && c.deviations[i].leaf == tip ? c.deviations[i].mask : c.reference_mask;
    return true;
  }

  bool used(uint64_t t) const noexcept {
    for (unsigned i = 0; i < n; ++i)
      if (tips[i] == t) return true;
    return false;
  }

  // Follow a walk through the sparse tip/site incidence graph. Favor
  // cheap alternatives at the last tip, rotating ties on later passes.
  // Choosing a fixed rank for every allele would repeatedly expose the
  // same induced trees even when the cover changes.
  bool panel(size_t round, size_t trials) noexcept {
    n = 0;
    const auto m = active.size();
    uint64_t seed = mix((pass + 1) * 0x9e3779b97f4a7c15ULL + round);
    if (input.leaves > maximum_tips) {
      const auto start = ((m / trials) * round + (m % trials) * round / trials + pass % m) % m;
      const auto& a = input.columns[active[start].site - 1];
      const size_t j = seed % a.size;
      tips[n++] = a.deviations[j].leaf;
      tips[n++] = a.deviations[j + 1 == a.size ? 0 : j + 1].leaf;
      const unsigned target = (round + pass) % 3 == 0 ? maximum_tips : maximum_tips - 1;
      while (n < target) {
        seed = mix(seed + 1);
        size_t k = seed % m;
        uint64_t next = input.leaves;
        double best = 100;
        for (size_t l = 0; l < 192 && l < m; ++l) {
          if (!work.take()) return false;
          const auto& c = active[k];
          k = k + 1 == m ? 0 : k + 1;
          const auto& sites = input.columns[c.site - 1];
          if (c.price >= best) continue;
          uint8_t mask{};
          if (!observe(sites, tips[n - 1], mask)) return false;
          const bool incident = mask != sites.reference_mask;
          const double rank = c.price + (incident ? 0. : 8.) + double(sites.size) / double(input.leaves);
          if (rank >= best) continue;
          size_t p = mix(seed + c.site) % sites.size;
          // At most n occupied ranks can precede a fresh one.
          for (size_t z = 0; z < sites.size && z <= n; ++z) {
            if (!work.take(1 + n)) return false;
            const auto v = sites.deviations[p].leaf;
            if (!used(v)) {
              best = rank;
              next = v;
              break;
            }
            p = p + 1 == sites.size ? 0 : p + 1;
          }
        }
        if (next == input.leaves) break;
        tips[n++] = next;
      }
    }
    if (!work.take(3 * maximum_tips * maximum_tips)) return false;
    for (uint64_t j = 0; n < 4 || (input.leaves <= maximum_tips && n < input.leaves); ++j)
      if (!used(j)) tips[n++] = j;
    for (unsigned i = 1; i < n; ++i) {
      const auto v = tips[i];
      unsigned j = i;
      while (j && tips[j - 1] > v) {
        tips[j] = tips[j - 1];
        --j;
      }
      tips[j] = v;
    }
    return true;
  }

  // Canonicalize only inside this panel. Two columns with the same
  // restricted partition have identical costs on every response tree.
  // At these prices the cheaper original coordinate dominates the other.
  bool restrict_sites(size_t round) noexcept {
    count = 0;
    unsigned codes[width]{};
    const auto m = active.size();
    size_t k = mix(pass + round + 1) % m;
    for (size_t a = 0; a < m && a < 1024; ++a) {
      if (!work.take(n + 1)) return false;
      const auto v = active[k];
      k = k + 1 == m ? 0 : k + 1;
      const auto& c = input.columns[v.site - 1];
      unsigned ids[9]{}, seen = 1, repeated{}, code{};
      unsigned frequencies[9]{};
      frequencies[c.reference_mask] = 1;
      for (unsigned i = 0; i < n; ++i) {
        uint8_t mask{};
        if (!observe(c, tips[i], mask)) return false;
        if (++frequencies[mask] == 2) ++repeated;
        if (mask != c.reference_mask && !ids[mask]) ids[mask] = seen++;
        code = (code << 2) | ids[mask];
      }
      if (repeated < 2) continue;
      if (!work.take(1 + count)) return false;
      unsigned j = 0, worst = 0;
      for (; j < count && codes[j] != code; ++j)
        if (local[j].price > local[worst].price) worst = j;
      if (j == count) {
        if (count < width) ++count;
        else {
          if (v.price >= local[worst].price) continue;
          j = worst;
        }
        codes[j] = code;
        local[j] = v;
      } else if (v.price < local[j].price || (v.price == local[j].price && v.site < local[j].site))
        local[j] = v;
    }
    if (!work.take(count * count)) return false;
    for (unsigned i = 1; i < count; ++i) {
      auto v = local[i];
      unsigned j = i;
      while (j && local[j - 1].site > v.site) {
        local[j] = local[j - 1];
        --j;
      }
      local[j] = v;
    }
    return true;
  }

  bool consider(const unsigned* factors, unsigned debit, offer& best) noexcept {
    if (!debit) return true;
    if (!work.take(2 * count + n)) return false;
    double gap = debit;
    unsigned mass{}, nonzero{};
    for (unsigned i = 0; i < count; ++i) {
      gap -= factors[i] * local[i].price;
      mass += factors[i];
      nonzero += factors[i] > 0;
    }
    if (nonzero < 2 || gap <= epsilon) return true;
    const auto gain = gap / mass;
    if (gain < best.gain - epsilon || (gain <= best.gain + epsilon && best.count && nonzero >= best.count))
      return true;
    unsigned divisor{};
    for (unsigned i = 0; i < count; ++i) {
      auto a = factors[i];
      while (a) {
        const auto b = divisor % a;
        divisor = a;
        a = b;
      }
    }
    best.gain = gain;
    best.debit = debit / divisor;
    best.n = n;
    best.count = 0;
    for (unsigned i = 0; i < n; ++i)
      best.tips[i] = tips[i];
    for (unsigned i = 0; i < count; ++i)
      if (factors[i]) {
        best.sites[best.count] = local[i].site;
        best.factors[best.count++] = uint8_t(factors[i] / divisor);
      }
    return true;
  }

  bool separate() noexcept {
    if (count < 2) return true;
    const auto trees = shape_count(n);
    uint64_t sites[width]{};
    for (unsigned j = 0; j < count; ++j)
      sites[j] = local[j].site;
    if (!shape_site_prices(input, tips, n, sites, count, memory, work, costs, err) ||
        !work.take(trees * (count + 1)) || !total.resize(trees, err))
      return false;
    offer best{};
    unsigned factors[width]{};
    // Start with the uniform local strategy. Odd incompatibility cycles
    // can separate a cover even when every pair is exactly tight.
    unsigned low = UINT32_MAX;
    for (size_t t = 0; t < trees; ++t) {
      unsigned value{};
      for (unsigned i = 0; i < count; ++i)
        value += costs[i * trees + t];
      if (value < low) low = value;
      total[t] = 0;
    }
    for (unsigned i = 0; i < count; ++i)
      factors[i] = 1;
    if (!consider(factors, low, best)) return false;

    // Fictitious play on the actual named response table. The adversary
    // minimizes total weighted excess. Each new site maximizes cumulative
    // excess above its current cover price against those replies.
    unsigned regret[width]{};
    for (auto& f : factors)
      f = 0;
    size_t worst = pass % trees;
    for (unsigned r = 0; r < iterations; ++r) {
      if (!work.take(count + trees)) return false;
      double advantage{};
      unsigned site{};
      for (unsigned i = 0; i < count; ++i) {
        regret[i] += costs[i * trees + worst];
        const double score = regret[i] - (r + 1) * local[i].price;
        if (!i || score > advantage) {
          site = i;
          advantage = score;
        }
      }
      if (advantage <= epsilon) break;
      ++factors[site];
      low = UINT32_MAX;
      for (size_t t = 0; t < trees; ++t) {
        total[t] += costs[site * trees + t];
        if (total[t] < low) {
          low = total[t];
          worst = t;
        }
      }
      if (!consider(factors, low, best)) return false;
    }
    if (!best.count) return true;
    for (auto& other : queue) {
      if (!work.take(1 + best.count)) return false;
      if (other.count != best.count) continue;
      unsigned j{};
      while (j < best.count && best.sites[j] == other.sites[j] && best.factors[j] == other.factors[j])
        ++j;
      if (j == best.count) {
        if (best.debit > other.debit || (best.debit == other.debit && best.n < other.n)) other = best;
        return true;
      }
    }
    return push(queue, best);
  }

  bool run() noexcept {
    if (!scan()) return false;
    if (active.size() < 2) return true;
    const size_t trials =
        input.leaves <= maximum_tips ? 1 : (cap >= panels / 2 ? panels : size_t{2} * size_t(cap));
    for (size_t j = 0; j < trials; ++j)
      if (!panel(j, trials) || !restrict_sites(j) || !separate()) return false;
    for (size_t j = 0; j < queue.size() && j < cap; ++j) {
      if (!work.take(queue.size() - j)) return false;
      size_t pick = j;
      for (size_t i = j + 1; i < queue.size(); ++i)
        if (queue[i].gain > queue[pick].gain) pick = i;
      const auto b = queue[pick];
      queue[pick] = queue[j];
      const auto first = out.labels.size();
      for (unsigned i = 0; i < b.n; ++i)
        if (!push(out.labels, {0, b.tips[i]})) return false;
      for (unsigned i = 0; i < b.count; ++i)
        if (!push(out.labels, {b.sites[i], b.factors[i]})) return false;
      if (!push(out.primitives, {hybrid_kind::shape, b.n, first, b.n + b.count})) return false;
    }
    return work.take(0);
  }
};

} // namespace

bool discover_adaptive(topology_bound_input input, const double* prices, size_t columns, uint64_t limit,
                       uint64_t pass, memory_budget& memory, topology_bound_meter& work, wide_recipe& out,
                       error& err) noexcept {
  out = wide_recipe{memory};
  err = {};
  if (!work.take(0)) return false;
  if (!input.columns || !input.sites || input.leaves == UINT64_MAX || !prices || columns < input.sites)
    return fail(err, errc::malformed, columns, "invalid adaptive projection request");
  if (input.leaves < 4 || !limit) return true;
  search job{input, prices, limit, pass, memory, work, out, err};
  if (job.run()) return true;
  out = wide_recipe{memory};
  return false;
}
} // namespace matsen::larch3::topology_receipt_detail
