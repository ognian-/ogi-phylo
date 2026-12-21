#include "topology_family_cross.hpp"

namespace matsen::larch3::family_commands {

bool cross_panel::collect(size_t context, size_t box, uint64_t kept) noexcept {
  if (context >= cache.junction_memo.size()) return invalid("missing complementary chart");
  const auto& row = cache.junction_memo[context];
  uint64_t sum{};
  for (size_t j = row.first; j < row.first + row.size; ++j) {
    const auto& x = cache.alternatives[j];
    if (!work.take() || !checked_add(sum, x.ways, sum)) return false;
    if (j < compressed.size()) continue;
    if (j != compressed.size()) return invalid("nonconsecutive junction contexts");
    size_t i{};
    for (; i < unique.size(); ++i) {
      if (!work.take(input.sites)) return false;
      const auto k = unique[i].index;
      if (x.price == cache.alternatives[k].price &&
          !__builtin_memcmp(masks(j), masks(k), input.sites)) break;
    }
    if (i == unique.size() && !push(unique, key{j, box})) return false;
    if (!push(compressed, i)) return false;
  }
  return sum == kept || invalid("missing complementary response weights");
}

bool cross_panel::prepare() noexcept {
  if (input.leaves > 192 || !input.sites || input.sites > 1'000'000 || unique.empty())
    return invalid("cross-box response panel size");
  for (auto& a : unique) {
    const auto cost = cache.alternatives[a.index].price;
    for (const auto& b : unique) {
      if (!work.take()) return false;
      const auto rival = cache.alternatives[b.index].price;
      if (rival >= cost) continue;
      if (!work.take(input.sites)) return false;
      uint64_t advantage{};
      for (size_t s = 0; s < input.sites; ++s)
        advantage += (masks(a.index)[s] & ~masks(b.index)[s]) != 0;
      if (cost - rival > advantage) {
        a.rival = size_t(&b - unique.data());
        a.gap = cost - rival - advantage;
        break;
      }
    }
    if (a.gap) continue;
    if (!push(order, size_t(&a - unique.data()))) return false;
    for (size_t k = order.size() - 1; k; --k) {
      const auto j = unique[order[k - 1]].index;
      if (!work.take(input.sites)) return false;
      if (cache.alternatives[j].price < cost ||
          (cache.alternatives[j].price == cost &&
           __builtin_memcmp(masks(j), masks(a.index), input.sites) < 0)) break;
      const auto old = order[k];
      order[k] = order[k - 1];
      order[k - 1] = old;
    }
  }
  for (size_t i = 0; i < order.size(); ++i) unique[order[i]].id = i + 1;
  if (order.empty()) return invalid("empty pool");
  if (!work.take(input.sites)) return false;
  // Collapse columns only with the same named observations up to a
  // permutation. Sum the penalty of every copy in canonical coordinates.
  for (size_t s = 0; s < input.sites; ++s) {
    if (!work.take(order.size())) return false;
    bool different{};
    for (size_t i = 1; i < order.size(); ++i) different |= state(i, s) != state(0, s);
    if (!different) continue;
    const auto& col = input.columns[s];
    pattern p{};
    p.site = s + 1;
    if (!work.take(input.leaves * 2 + col.size)) return false;
    for (size_t i = 0; i < input.leaves; ++i) p.labels[i] = col.reference_mask;
    for (size_t j = 0; j < col.size; ++j) p.labels[col.deviations[j].leaf] = col.deviations[j].mask;
    for (size_t t = 0; t < input.leaves; ++t) {
      auto& v = p.labels[t];
      if (!(cut[t / 64] >> (t % 64) & 1)) { v = 0; continue; }
      if (!v || v > 8 || (v & (v - 1))) return invalid("expected concrete cut observations");
      if (!p.bases[v]) {
        p.bases[v] = p.palette + 1;
        p.palette |= p.bases[v];
      }
      v = p.bases[v];
    }
    for (unsigned m = 1; m < 16; ++m)
      p.bases[m] = p.bases[m & (m - 1)] | p.bases[m & -m];
    size_t g{};
    for (; g < patterns.size(); ++g) {
      if (!work.take(input.leaves)) return false;
      if (!__builtin_memcmp(p.labels, patterns[g].labels, input.leaves)) break;
    }
    if (g == patterns.size() && !push(patterns, p)) return false;
    column unit{ s, g, {} };
    __builtin_memcpy(unit.bases, p.bases, sizeof(p.bases));
    if (!push(columns, unit)) return false;
  }
  if (patterns.size() > limit || order.size() > SIZE_MAX / limit)
    return fail(err, errc::resource_limit, patterns.size(), "too many distinguishing patterns");
  if (!work.take(order.size() * patterns.size()) ||
      !prices.resize(order.size() * patterns.size(), err)) return false;
  for (size_t k = 0; k < order.size(); ++k) {
    if (!work.take(columns.size() * 16)) return false;
    for (const auto& col : columns) {
      auto& p = prices[k * patterns.size() + col.group];
      const auto target = col.bases[state(k, col.site)];
      if (!target) return invalid("inconsistent cross-box alphabet");
      for (unsigned m = 1; m <= patterns[col.group].palette; ++m)
        p.cost[m] += !(target & m);
    }
  }
  // With two letters Fitch addition is signed addition clamped to
  // [-1,1]. An absent oriented pair at every tip therefore forbids
  // every root pair whose oriented signs have strictly positive sum.
  for (size_t u = 0; u < patterns.size(); ++u) {
    if (patterns[u].palette != 3) continue;
    for (size_t v = u + 1; v < patterns.size(); ++v) {
      if (!work.take(input.leaves + 36)) return false;
      if (patterns[v].palette != 3) continue;
      unsigned seen{};
      for (size_t i = 0; i < input.leaves; ++i)
        if (patterns[u].labels[i]) seen |= 1u << (4 * patterns[u].labels[i] + patterns[v].labels[i]);
      const auto sign = [](unsigned a, unsigned b) noexcept { return a == 3 ? 0 : a == b ? 1 : -1; };
      unsigned possible{}, all{};
      for (unsigned x = 1; x <= 3; ++x)
        for (unsigned y = 1; y <= 3; ++y) {
          bool ok = true;
          for (unsigned a = 1; a <= 2; ++a)
            for (unsigned b = 1; b <= 2; ++b)
              if (!(seen & (1u << (4 * a + b))) && sign(x, a) + sign(y, b) > 0) ok = false;
          all |= 1u << (4 * x + y);
          if (ok) possible |= 1u << (4 * x + y);
        }
      if (possible != all && !push(relations, relation{u, v, possible})) return false;
    }
  }
  return true;
}

namespace {
struct losses {
  // Select a matching. Once the losses exceed available slack the
  // omitted pairs cannot change the strict decision.
  topology_bound_meter& work;
  uint64_t neighbors[cross_panel::limit]{};
  int value[cross_panel::limit][cross_panel::limit]{};
  bool limited{};
  bool beats(uint64_t active, int slack, int& loss, uint64_t& used) noexcept {
    if (slack < 0) return true;
    if (!work.take()) { limited = true; return false; }
    while (active && !limited) {
      const auto u = __builtin_ctzll(active);
      active &= active - 1;
      for (auto choices = active & neighbors[u]; choices && !limited; choices &= choices - 1) {
        const auto v = __builtin_ctzll(choices);
        const auto gap = value[u][v];
        if (beats(active ^ (uint64_t{1} << v), slack - gap, loss, used)) {
          loss += gap;
          used |= (uint64_t{1} << u) | (uint64_t{1} << v);
          return true;
        }
      }
    }
    return false;
  }
};
}  // namespace

bool cross_panel::support(size_t target, verdict& answer) noexcept {
  const size_t n = patterns.size();
  for (size_t g = 0; g < n; ++g) answer.required[g] = patterns[g].domain;
  for (size_t j = 0; j < order.size(); ++j) {
    if (j == target) continue;
    const int base = int(score(j)) - int(score(target));
    int delta[limit][16]{};
    for (size_t g = 0; g < n; ++g) {
      if (!work.take(16)) return false;
      for (unsigned m = 1; m <= patterns[g].palette; ++m)
        delta[g][m] = penalty(j, g, m) - penalty(target, g, m);
    }
    for (unsigned pass = 0; pass < 2; ++pass) {
      auto& result = pass ? answer.combined : answer.paired;
      if (!pass && result.margin) continue;
      int best[limit]{}, slack = base;
      uint16_t domains[limit]{};
      for (size_t g = 0; g < n; ++g) {
        const auto& p = patterns[g];
        if (!p.domain) return invalid("empty hierarchy domain");
        domains[g] = pass ? p.domain : uint16_t((2u << p.palette) - 2);
        int gain = -1'000'001;
        for (auto m = domains[g]; m; m &= m - 1) {
          const auto v = delta[g][__builtin_ctz(m)];
          if (v > gain) gain = v;
        }
        best[g] = gain;
        slack += gain;
      }
      if (pass) {
        if (slack < 0 && !answer.individual.margin)
          answer.individual = {j, 0, 0, -slack};
        for (size_t g = 0; g < n; ++g)
          for (auto m = domains[g]; m; m &= m - 1) {
            const auto v = __builtin_ctz(m);
            if (best[g] - delta[g][v] > slack) answer.required[g] &= ~(1u << v);
          }
      }
      if (result.margin) continue;
      if (slack < 0) { result = {j, 0, 0, -slack}; continue; }
      losses edges{work};
      uint64_t active{};
      for (const auto& [u, v, allowed] : relations) {
        if (!work.take(9)) return false;
        int maximum = -2'000'001;
        for (unsigned a = 1; a <= 3; ++a) {
          if (!(domains[u] & (1u << a))) continue;
          for (unsigned b = 1; b <= 3; ++b) {
            if (!(domains[v] & (1u << b)) || !(allowed & (1u << (4 * a + b)))) continue;
            const auto gain = delta[u][a] + delta[v][b];
            if (gain > maximum) maximum = gain;
          }
        }
        if (maximum == -2'000'001) return invalid("unreachable pair domain");
        const auto loss = best[u] + best[v] - maximum;
        if (loss > 0) {
          edges.neighbors[u] |= uint64_t{1} << v;
          edges.value[u][v] = loss;
          active |= uint64_t{1} << u;
        }
      }
      uint64_t used{};
      int loss{};
      if (active && edges.beats(n == 64 ? UINT64_MAX : (uint64_t{1} << n) - 1, slack, loss, used))
        result = {j, size_t(used), size_t(loss), loss - slack};
      if (edges.limited) return false;
    }
  }
  return true;
}

bool cross_panel::write(byte_sink out) noexcept {
  if (!out.write("key\tsource_box\tclass\tprice\trival_key\tstrict_margin\tjoint_masks\n")) return false;
  auto number = [out](uint64_t v) noexcept { return out.write("\t") && write_uint(out, v); };
  for (size_t i = 0; i < unique.size(); ++i) {
    const auto& k = unique[i];
    if (!work.take(input.sites) || !write_uint(out, i + 1) || !number(k.first_box) ||
        !number(k.id) || !number(cache.alternatives[k.index].price) ||
        !number(k.rival + 1) || !number(k.gap) || !out.write("\t")) return false;
    for (size_t s = 0; s < input.sites; ++s)
      if (!out.write({hex_digits + masks(k.index)[s], 1})) return false;
    if (!out.write("\n")) return false;
  }
  return out.flush();
}

}  // namespace matsen::larch3::family_commands
