#include "topology_certify_complement_search.hpp"
#include "topology_certify_block_count.hpp"
#include "topology_certify_growth.hpp"

namespace matsen::larch3::topology_receipt_detail {
namespace {

// Bound the advisory panel, not the proof. A fresh pass rotates equally
// priced operands and challengers. Every published bonus is recomputed by
// the independent cycle/triple checker on the actual named observations.
constexpr size_t max_panel = 192, max_points = 8, max_tips = 4096;
constexpr double epsilon = 1e-7;
uint64_t mix(uint64_t a) noexcept {
  a ^= a >> 30;
  a *= 0xbf58476d1ce4e5b9ULL;
  a ^= a >> 27;
  a *= 0x94d049bb133111ebULL;
  return a ^ (a >> 31);
}

struct operand {
  uint64_t id{}, tie{};
  double slack{}, priority{};
  uint64_t residual[max_points]{};
  size_t classes{};
};
struct proposal {
  uint64_t a{}, b{}, c{UINT64_MAX}, bonus{};
  double merit{};
  unsigned mask{};
};

struct search {
  topology_bound_input input;
  const topology_weighted_bank& weights;
  const hybrid_repack& opt;
  const counter_points& points;
  wide_recipe& rows;
  uint64_t pass;
  size_t limit;
  complement_report& report;
  memory_budget& memory;
  topology_bound_meter& work;
  error& err;

  size_t tips{}, live{}, challengers[max_points]{};
  buffer<operand> panel{memory, true};
  buffer<proposal> winners{memory, true};
  buffer<uint32_t> colors{memory, true}, forest{memory, true};
  buffer<uint64_t> seen{memory, true}, matrix{memory, true};
  buffer<uint32_t> pivot{memory, true};
  buffer<uint64_t> ranks{memory, true};
  size_t slots{}, stamp{};

  bool read(uint64_t id, uint64_t* sites, size_t& n, uint64_t& debit) noexcept {
    n = 0;
    if (id < weights.rows.size()) {
      if (!projection_anchor(weights, id, sites, n, debit, work, err))
        return false;
      const auto& w = weights.rows[id];
      // The cycle verifier requires canonical 1/1 coefficients.
      if (w.excess.denominator != 1)
        n = 0;
      if (!work.take(n))
        return false;
      for (size_t j = 0; j < n; ++j)
        if (weights.coordinates[w.first + j].factor.denominator != 1)
          n = 0;
      return true;
    }
    const auto& p = rows.primitives[id - weights.rows.size()];
    n = p.count;
    debit = p.index;
    if (!debit || n < 2 || n > topology_block_sites_max || p.first > rows.labels.size() ||
        n > rows.labels.size() - p.first)
      return fail(err, errc::malformed, id, "invalid projection operand extent");
    if (!work.take(n))
      return false;
    for (size_t j = 0; j < n; ++j) {
      const auto c = rows.labels[p.first + j];
      if (!c.block || c.block > input.sites || (j && c.block <= sites[j - 1]) || c.tip != 1)
        return fail(err, errc::malformed, id, "invalid projection operand site");
      sites[j] = c.block;
    }
    return true;
  }

  bool collect() noexcept {
    if (points.count > 64 || (points.count && (points.stride < input.sites ||
                                               points.stride > points.coordinates.size() / points.count)))
      return fail(err, errc::malformed, points.count, "invalid complementary pricing points");
    if (!work.take(points.count + 1))
      return false;
    for (size_t i = 0; i < points.count && live < max_points; ++i) {
      const auto k = (pass % points.count + i) % points.count;
      if ((points.viable >> k) & 1)
        challengers[live++] = k * points.stride;
    }
    if (!work.take(input.sites))
      return false;
    for (size_t j = 0; j < input.sites; ++j)
      if (!__builtin_isfinite(opt.dual[j]))
        return fail(err, errc::malformed, j, "invalid complementary price");
    const size_t n = rows.primitives.size();
    if (n > SIZE_MAX - weights.rows.size())
      return fail(err, errc::overflow, n, "operand ordinal overflow");
    buffer<uint8_t> paid{memory, true};
    if (!work.take(n) || !paid.resize(n, err) || !work.take(rows.selection.size()))
      return false;
    for (const auto& s : rows.selection)
      if (s.row < n && s.weight.numerator)
        paid[s.row] = 1;
    const auto cap = tips > 1024 ? 40 : tips > 512 ? 80 : max_panel;
    if (!panel.reserve(cap, err))
      return false;
    for (size_t i = 0; i < n; ++i) {
      if (!work.take())
        return false;
      const auto& p = rows.primitives[i];
      if (p.kind != hybrid_kind::weight && !is_projection(p.kind))
        continue;
      if (p.kind == hybrid_kind::weight && p.index >= weights.rows.size())
        return fail(err, errc::malformed, i, "unknown projection index");
      operand a{};
      a.id = is_projection(p.kind) ? weights.rows.size() + i : p.index;
      uint64_t sites[topology_block_sites_max]{}, debit{};
      size_t width{};
      if (!read(a.id, sites, width, debit))
        return false;
      if (!width)
        continue;
      a.slack = -double(debit);
      if (!work.take(width * (1 + live)))
        return false;
      for (size_t j = 0; j < width; ++j) {
        const auto col = sites[j] - 1;
        if (col >= input.sites)
          return fail(err, errc::malformed, i, "invalid projection coordinate");
        if (opt.dual[col] > 0)
          a.slack += opt.dual[col];
        for (size_t h = 0; h < live; ++h)
          a.residual[h] += points.coordinates[challengers[h] + col];
      }
      // Never prioritize a union simply because a component is already
      // violated. Single projections have their own admission mechanism.
      if (a.slack < 0)
        a.slack = 0;
      a.priority = a.slack;
      for (size_t h = 0; h < live; ++h) {
        auto& value = a.residual[h];
        value = value > debit ? value - debit : 0;
        if (double(value) < a.priority)
          a.priority = double(value);
      }
      if (!pass || pass % 3)
        a.priority -= paid[i] ? 0.125 : 0.0;
      a.tie = mix(a.id ^ mix(pass));
      size_t at = panel.size();
      while (at) {
        if (!work.take())
          return false;
        const auto& b = panel[at - 1];
        if (b.priority < a.priority || (b.priority == a.priority && b.tie <= a.tie))
          break;
        --at;
      }
      if (at == cap)
        continue;
      if (panel.size() < cap && !panel.push({}, err))
        return false;
      for (auto k = panel.size() - 1; k > at; --k)
        panel[k] = panel[k - 1];
      panel[at] = a;
    }
    if (panel.size() < 2)
      return true;
    if (!work.take(panel.size() * tips) || !colors.resize(panel.size() * tips, err))
      return false;
    for (size_t i = 0; i < panel.size(); ++i) {
      uint64_t sites[topology_block_sites_max]{}, debit{};
      size_t width{};
      topology_counted_block obs{memory};
      if (!read(panel[i].id, sites, width, debit) ||
          !project_topology_components(input, sites, width, memory, work, obs, err))
        return false;
      if (obs.names_to_row.size() != tips || !obs.rows.size() || obs.rows.size() > tips)
        return fail(err, errc::invalid_graph, i, "inconsistent complementary observations");
      panel[i].classes = obs.rows.size();
      if (!work.take(tips))
        return false;
      for (size_t t = 0; t < tips; ++t)
        colors[i * tips + t] = uint32_t(obs.names_to_row[t]);
    }
    return true;
  }

  // Distinct tuple census. A duplicate taxon or duplicate reference gets
  // exactly one incidence column. A generation code avoids a full clear.
  bool fresh(uint64_t key, bool& distinct) noexcept {
    size_t i = mix(key) & (slots - 1);
    const auto tag = (uint64_t(stamp) << 40) | key;
    for (;;) {
      if (!work.take())
        return false;
      if (seen[i] == tag) {
        distinct = false;
        return true;
      }
      if (seen[i] >> 40 != stamp) {
        seen[i] = tag;
        distinct = true;
        return true;
      }
      i = (i + 1) & (slots - 1);
    }
  }

  // Counts the exact bipartite cycle rank, including cycles of length >4.
  bool pair(size_t i, size_t j, uint64_t& bonus) noexcept {
    ++stamp;
    ++report.pairs;
    const auto m = panel[i].classes;
    const auto width = m + panel[j].classes;
    if (!work.take(width + tips))
      return false;
    for (size_t r = 0; r < width; ++r)
      forest[r] = uint32_t(r);
    for (size_t t = 0; t < tips; ++t) {
      auto a = colors[i * tips + t], b = colors[j * tips + t];
      bool distinct{};
      if (!fresh(a * tips + b, distinct))
        return false;
      if (!distinct)
        continue;
      b += uint32_t(m);
      while (a != forest[a]) {
        if (!work.take())
          return false;
        a = forest[a] = forest[forest[a]];
      }
      while (b != forest[b]) {
        if (!work.take())
          return false;
        b = forest[b] = forest[forest[b]];
      }
      if (a == b)
        ++bonus;
      else
        forest[a] = b;
    }
    return true;
  }

  // Online GF(2) elimination of one-hot observed triples. The independent
  // verifier sorts and deduplicates before elimination. Here an exact
  // per-candidate dictionary admits each tuple immediately, in leaf order.
  bool triple(size_t i, size_t j, size_t k, uint64_t& bonus) noexcept {
    ++stamp;
    ++report.triples;
    const auto m = panel[i].classes, n = m + panel[j].classes, width = n + panel[k].classes;
    const auto words = (width + 63) / 64;
    if (!work.take(width + tips))
      return false;
    for (size_t r = 0; r < width; ++r)
      pivot[r] = 0;
    size_t used{};
    for (size_t t = 0; t < tips; ++t) {
      const auto a = colors[i * tips + t], b = colors[j * tips + t], c = colors[k * tips + t];
      bool distinct{};
      if (!fresh((a * tips + b) * tips + c, distinct))
        return false;
      if (!distinct)
        continue;
      auto* line = matrix.data() + used * words;
      if (!work.take(words + 3))
        return false;
      for (size_t w = 0; w < words; ++w)
        line[w] = 0;
      line[a / 64] |= uint64_t{1} << (a % 64);
      line[(m + b) / 64] |= uint64_t{1} << ((m + b) % 64);
      line[(n + c) / 64] |= uint64_t{1} << ((n + c) % 64);
      size_t w{};
      while (w < words) {
        if (!work.take())
          return false;
        if (!line[w]) {
          ++w;
          continue;
        }
        auto& slot = pivot[64 * w + unsigned(__builtin_ctzll(line[w]))];
        if (!slot) {
          slot = uint32_t(++used);
          break;
        }
        if (!work.take(words - w))
          return false;
        const auto* basis = matrix.data() + (slot - 1) * words;
        for (size_t u = w; u < words; ++u)
          line[u] ^= basis[u];
      }
      if (w == words)
        ++bonus;
    }
    return true;
  }

  bool offer(size_t i, size_t j, size_t k, uint64_t bonus) noexcept {
    const bool three = k < panel.size();
    const auto& a = panel[i];
    const auto& b = panel[j];
    const auto& c = panel[three ? k : i];
    const double gain = double(bonus) - a.slack - b.slack - (three ? c.slack : 0.0);
    proposal item{a.id, b.id, three ? c.id : UINT64_MAX, bonus};
    if (!work.take(live + 1))
      return false;
    for (size_t h = 0; h < live; ++h)
      if (bonus > a.residual[h] + b.residual[h] + (three ? c.residual[h] : 0))
        item.mask |= 1U << h;
    if (!item.mask && gain <= epsilon)
      return true;
    const auto order = [](uint64_t& x, uint64_t& y) noexcept {
      if (y < x) {
        const auto tmp = x;
        x = y;
        y = tmp;
      }
    };
    order(item.a, item.b);
    order(item.b, item.c);
    order(item.a, item.b);
    if (item.a == item.b || item.b == item.c)
      return true;
    // Keep survivor-only violations competitive even at a flat LP optimum.
    item.merit = (gain > 0 ? gain : 0) + double(__builtin_popcount(item.mask));
    const auto kind = three ? hybrid_kind::triple : hybrid_kind::cycle;
    if (!work.take(rows.primitives.size()))
      return false;
    for (const auto& p : rows.primitives) {
      if (p.kind != kind || p.index < bonus)
        continue;
      if (p.count != size_t(three) + 1 || p.first > rows.labels.size() ||
          p.count > rows.labels.size() - p.first)
        return fail(err, errc::malformed, p.first, "invalid saved composition");
      const auto ab = rows.labels[p.first];
      if (ab.block == item.a && ab.tip == item.b && (!three || rows.labels[p.first + 1].tip == item.c))
        return true;
    }
    size_t at = winners.size();
    if (!work.take(at + 1))
      return false;
    for (const auto& old : winners)
      if (old.a == item.a && old.b == item.b && old.c == item.c)
        return true;
    while (at && winners[at - 1].merit < item.merit)
      --at;
    if (at == limit)
      return true;
    if (winners.size() < limit && !winners.push({}, err))
      return false;
    for (auto r = winners.size() - 1; r > at; --r)
      winners[r] = winners[r - 1];
    winners[at] = item;
    return true;
  }

  bool run() noexcept {
    if (!work.take(0))
      return false;
    if (!input.columns || !input.sites || opt.dual.size() < input.sites || !limit || limit > 4096)
      return fail(err, errc::malformed, limit, "invalid complementary search request");
    if (input.leaves >= max_tips || !input.leaves)
      return true;
    tips = size_t(input.leaves) + 1;
    if (!collect())
      return false;
    const auto n = panel.size();
    report.operands = n;
    if (n < 2)
      return true;
    slots = 1;
    while (slots < 2 * tips)
      slots *= 2;
    const auto cells = tips * ((3 * tips + 63) / 64);
    if (!work.take(n * n + slots + 5 * tips + cells) || !forest.resize(2 * tips, err) ||
        !pivot.resize(3 * tips, err) || !matrix.resize(cells, err) || !seen.resize(slots, err) ||
        !ranks.resize(n * n, err) || !winners.reserve(limit, err))
      return false;
    const auto left = work.limit - work.used;
    const auto pair_end = work.used + left / 2;
    const auto triple_end = work.limit - left / 8;
    for (size_t j = 1; j < n && work.used < pair_end; ++j)
      for (size_t i = 0; i < j && work.used < pair_end; ++i) {
        auto& rank = ranks[j * n + i];
        if (!pair(i, j, rank) || (rank && !offer(i, j, n, rank)))
          return false;
      }
    // Include a complete head and a rotating fringe in addition to wedges.
    const auto tries = tips > 1024 ? 128u : 2048u;
    for (size_t k = 2; k < n && report.triples < tries && work.used < triple_end; ++k)
      for (size_t j = 1; j < k && report.triples < tries && work.used < triple_end; ++j)
        for (size_t i = 0; i < j && report.triples < tries && work.used < triple_end; ++i) {
          if (!work.take())
            return false;
          const auto ab = ranks[j * n + i], ac = ranks[k * n + i], bc = ranks[k * n + j];
          if (k >= 14 && (bool(ab) + bool(ac) + bool(bc) < 2) && mix(pass ^ ((k * n + j) * n + i)) % 1024)
            continue;
          uint64_t rank{};
          if (!triple(i, j, k, rank))
            return false;
          if (rank > ab && rank > ac && rank > bc && !offer(i, j, k, rank))
            return false;
        }
    if (winners.empty())
      return work.take(0);
    if (rows.primitives.size() > SIZE_MAX - winners.size() ||
        rows.labels.size() > SIZE_MAX - 2 * winners.size())
      return fail(err, errc::overflow, winners.size(), "complementary proposal count overflow");
    if (!work.take(rows.primitives.size()) || !work.take(rows.labels.size()) ||
        !work.take(3 * winners.size()) ||
        !rows.primitives.reserve(rows.primitives.size() + winners.size(), err) ||
        !rows.labels.reserve(rows.labels.size() + 2 * winners.size(), err) || !work.take(0))
      return false;
    unsigned excluded{};
    for (const auto& p : winners) {
      const auto first = rows.labels.size();
      const bool three = p.c != UINT64_MAX;
      if (!rows.labels.push({p.a, p.b}, err) || (three && !rows.labels.push({p.a, p.c}, err)) ||
          !rows.primitives.push(
              {three ? hybrid_kind::triple : hybrid_kind::cycle, p.bonus, first, 1 + size_t(three)}, err))
        return false;
      if (three)
        ++report.triples_kept;
      else
        ++report.cycles_kept;
      excluded |= p.mask;
    }
    if (points.full)
      report.survivor_hits = unsigned(__builtin_popcount(excluded));
    return true;
  }
};
} // namespace

bool separate_complements(topology_bound_input input, const topology_weighted_bank& weights,
                          const hybrid_repack& opt, const counter_points& points, wide_recipe& rows,
                          uint64_t pass, size_t limit, complement_report& report, memory_budget& memory,
                          topology_bound_meter& work, error& err) noexcept {
  report = {};
  err = {};
  return search{input, weights, opt, points, rows, pass, limit, report, memory, work, err}.run();
}

} // namespace matsen::larch3::topology_receipt_detail
