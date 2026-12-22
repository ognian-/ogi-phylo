#pragma once

// Included inside topology_family_interfaces.cpp. Treat each priced whole
// child as a terminal, retaining every intervening compulsory junction.
// A one-change character with no common state must display one of its
// feasible bipartitions. Count how many distinct events this can require.
struct junction_cover {
  branch& b;
  using mask = __uint128_t;
  struct site_event {
    mask cut{};
    size_t owner{}, last{}, weight{};
  };
  struct junction {
    mask cut{};
    size_t arity{};
  };

  priced_extension& e{b.e};
  memory_budget& mem{b.mem};
  topology_bound_meter& work{b.work};
  error& err{b.err};
  family_math math{mem, work, e.job.opts.max_limbs, 0, err};
  buffer<size_t> leaves{mem, true};
  buffer<junction> nodes{mem, true};
  buffer<mask> blocked{mem, true}, options{mem, true};
  buffer<site_event> events{mem, true};
  event_cover result{};
  natural factor{};
  mask all{};
#include "topology_family_interface_spectrum.hpp"

  bool project(const uint64_t* key, mask& x) noexcept {
    x = 0;
    size_t hits{};
    if (!work.take((2 * b.words + 1) * (1 + leaves.size()))) return false;
    for (size_t j = 0; j < leaves.size(); ++j) {
      auto id = leaves[j];
      if (!b.hit(id, key)) continue;
      x |= mask{1} << j;
      hits += id < b.t.tips ? 1 : b.pop(b.mask(id));
    }
    if (hits != b.pop(key)) x = 0;
    return true;
  }
  bool terminals() noexcept {
    result.box = b.box;
    result.exteriors = b.accepts;
    result.prior = b.upper;
    const auto* top = b.mask(b.wide);
    if (!math.literal(b.survivors, factor)) return false;
    natural prior{};
    if (!b.math.one(prior)) return false;
    for (size_t i = 0; i < b.wide; ++i) {
      if (!work.take((1 + b.wide - i) * b.words)) return false;
      const auto& u = b.parts[i];
      if (!u.count || !b.hit(i, top)) continue;
      bool inside{};
      if (i < b.t.tips)
        for (size_t j = b.t.tips; j < b.wide; ++j) inside |= b.parts[j].count && b.hit(i, b.mask(j));
      if (inside) continue;
      natural k{};
      if (!b.push(leaves, i) || !math.literal(u.kept, k) || !math.mul(factor, k, factor) ||
          !b.multiply(prior, u.kept) || !work.take(u.count))
        return false;
      auto price = b.rows[u.begin].score;
      for (size_t j = 1; j < u.count; ++j)
        if (b.rows[u.begin + j].score < price) price = b.rows[u.begin + j].score;
      result.base += price;
    }
    result.terminals = leaves.size();
    if (leaves.size() > 126 || leaves.size() < 3 || b.sites > UINT64_MAX / 1024)
      return b.invalid("unsupported event cover dimensions");
    if (e.job.opts.spectrum && !order_terminals()) return false;
    uint64_t best = UINT64_MAX;
    if (!work.take(b.rows.size() - b.outer)) return false;
    for (size_t i = b.outer; i < b.rows.size(); ++i)
      if (b.kept[i] && b.rows[i].score < best) best = b.rows[i].score;
    result.base += best;
    all = (mask{1} << (leaves.size() + 1)) - 1;
    for (size_t i = b.t.tips; i <= b.wide; ++i) {
      if (b.parts[i].count) continue;
      mask m{};
      if (!project(b.mask(i), m)) return false;
      if (!m) continue;
      auto j = i - b.t.tips;
      if (!b.push(nodes, junction{m, b.t.regions[j].count}) ||
          !b.math.mul(prior, b.p.rows[j].residual, prior))
        return false;
    }
    if (nodes.empty() || nodes[nodes.size() - 1].cut != (all >> 1))
      return b.invalid("missing event cover root");
    result.junctions = nodes.size();
    if (!b.multiply(prior, b.survivors) || !b.same(prior, b.upper, "event cover mass mismatch")) return false;
    const auto bad = e.avoid();
    for (size_t i = 0; i < bad.count; ++i) {
      mask m{};
      if (!project(bad.data + i * b.words, m) || (m && !b.push(blocked, m))) return false;
    }
    return true;
  }

  bool classify(size_t s, const mask* seen) noexcept {
    // Enumerate all unordered pairs of possible letters, even when
    // different child rows expose different two-letter alphabets.
    options.clear();
    for (size_t a = 0; a < 4; ++a)
      for (size_t c = a + 1; c < 4; ++c) {
        if ((seen[a] | seen[c]) != all) continue;
        const mask need = all ^ seen[c], free = seen[a] & seen[c];
        if (response_chart::pop(need) < 2 || response_chart::pop(all ^ seen[a]) < 2 ||
            response_chart::pop(free) > 7)
          return true;  // A terminal split, or too many options to charge.
        for (auto v = free;; v = (v - 1) & free) {
          mask t = v | need;
          if (t >> leaves.size()) t ^= all;
          bool blocked_here{};
          if (!work.take(blocked.size() + nodes.size() + 1)) return false;
          for (auto z : blocked) blocked_here |= z == t;
          for (auto r : nodes) {
            if (r.cut == t) return true;
            const auto part = r.cut & t;
            blocked_here |= part && part != r.cut && part != t;
          }
          if (!blocked_here && !b.push(options, t)) return false;
          if (!v) break;
        }
      }
    if (options.empty()) {
      ++result.base;
      ++result.forced;
      return true;
    }
    ++result.sites;
    for (auto t : options) {
      if (!work.take(nodes.size() + events.size())) return false;
      size_t i{};
      while (i < events.size() && events[i].cut != t) ++i;
      if (i == events.size()) {
        size_t owner{};
        while ((t & nodes[owner].cut) != t) ++owner;
        if (!b.push(events, site_event{t, owner, s, 1})) return false;
      } else if (events[i].last != s) {
        ++events[i].weight;
        events[i].last = s;
      }
    }
    return true;
  }
  bool sites() noexcept {
    for (size_t s = 0; s < b.sites; ++s) {
      if (!work.take(5 * (leaves.size() + b.rows.size()) + 64)) return false;
      mask seen[4]{};
      for (size_t i = 0; i <= leaves.size(); ++i) {
        const auto start = i < leaves.size() ? b.parts[leaves[i]].begin : b.outer;
        const auto stop = i < leaves.size() ? start + b.parts[leaves[i]].count : b.rows.size();
        unsigned bits{};
        for (size_t j = start; j < stop; ++j)
          if (i < leaves.size() || b.kept[j]) bits |= b.at(j, s);
        for (size_t a = 0; a < 4; ++a)
          if (bits & (1u << a)) seen[a] |= mask{1} << i;
      }
      size_t floor = 5;
      for (unsigned p = 1; p < 16; ++p) {
        mask x{};
        for (size_t a = 0; a < 4; ++a)
          if (p & (1u << a)) x |= seen[a];
        const size_t cost = __builtin_popcount(p) - 1;
        if (x == all && cost < floor) floor = cost;
      }
      if (floor > 3) return b.invalid("empty child state union");
      result.base += floor;
      if (floor == 1 && !classify(s, seen)) return false;
      if (floor == 1 && e.job.opts.spectrum && !collect(s, seen)) return false;
    }
    result.events = events.size();
    if (result.base + result.sites > e.ceiling) result.target = result.base + result.sites - e.ceiling;
    return true;
  }

  // Any k distinct optional clades on h children leave at most
  // (2(h-k)-3)!! refinements. Crossing selections give zero. In a
  // compatible hierarchy moving all excess degree to one vertex
  // maximizes the product of odd double factorials.
  bool upper(natural& total, size_t target, const spectrum_anchor* mark = nullptr) noexcept {
    if (result.base > e.ceiling) return true;
    if (target > 128) return b.invalid("event threshold too large");
    const auto width = target + 1;
    buffer<natural> counts{mem, true}, global{mem, true}, next{mem, true}, ways{mem, true};
    if (!work.take(3 * width) || !global.resize(width, err) || !next.resize(width, err) ||
        !ways.resize(width, err))
      return false;
    global[0] = factor;
    for (size_t owner = 0; owner < nodes.size(); ++owner) {
      const auto g = nodes[owner].arity;
      const auto cap = target < g - 2 ? target : g - 2;
      if (!work.take((cap + 2) * width + events.size()) || !counts.resize((cap + 1) * width, err))
        return false;
      for (auto& x : counts) x = {};
      for (auto& x : next) x = {};
      if (!math.one(counts[0])) return false;
      for (const auto& event : events) {
        if (event.owner != owner || !event.weight) continue;
        if (!work.take(cap * width)) return false;
        for (size_t k = cap; k; --k)
          for (size_t j = 0; j <= target; ++j) {
            auto v = counts[(k - 1) * width + j];
            if (!v.count) continue;
            const auto weight = j + event.weight;
            auto& dst = counts[k * width + (weight < target ? weight : target)];
            if (!math.add(dst, v, dst)) return false;
          }
      }
      natural trees{};
      if (!math.one(trees)) return false;
      for (size_t h = 2; h <= g; ++h) {
        natural v{};
        if (!math.literal(2 * h - 3, v) || !math.mul(trees, v, trees)) return false;
        if (g - h <= cap) ways[g - h] = trees;
      }
      if (mark && nodes[owner].cut == mark->owner)
        for (size_t k = 0; k <= cap; ++k)
          if (!conditioned(g + 1, k, mark, ways[k])) return false;
      if (!work.take(width * width * (cap + 1))) return false;
      for (size_t k = 0; k <= cap; ++k)
        for (size_t j = 0; j <= target; ++j) {
          auto v = counts[k * width + j];
          if (!v.count) continue;
          if (!math.mul(v, ways[k], v)) return false;
          for (size_t x = 0; x <= target; ++x) {
            if (!global[x].count) continue;
            auto& dst = next[j + x < target ? j + x : target];
            natural add{};
            if (!math.mul(v, global[x], add) || !math.add(dst, add, dst)) return false;
          }
        }
      for (size_t j = 0; j <= target; ++j) global[j] = next[j];
    }
    total = global[target];
    return true;
  }
  bool run() noexcept {
    natural bound{};
    if (!terminals() || (e.job.opts.spectrum && !prepare_anchors()) ||
        !sites() || !upper(bound, result.target) || !b.math.import_count(math, bound, result.estimate))
      return false;
    int cmp{};
    if (!b.math.compare(result.estimate, b.upper, cmp)) return false;
    result.upper = cmp < 0 ? result.estimate : b.upper;
    return b.push(b.panel.covers, result) && (!e.job.opts.spectrum || spectrum());
  }
};

#include "topology_family_interface_compatible.hpp"
#include "topology_family_interface_thresholds.hpp"
#include "topology_family_interface_single.hpp"

bool branch::cover() noexcept {
  junction_cover proof{*this};
  if (!proof.run()) return false;
  if (!e.job.opts.compatible) return true;
  compatible_job chart{proof};
  if (!chart.run()) return false;
  if (!e.job.opts.thresholds) return true;
  threshold_job thresholds{proof};
  return thresholds.run(chart.result) && (!e.job.opts.single_credit || single_credit_job{thresholds}.run());
}
