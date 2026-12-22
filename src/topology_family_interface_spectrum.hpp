#pragma once

// Member functions of junction_cover. Project each floor-one character
// to one known binary anchor per incident branch of a required clade.
// The topology count at a marked junction is uniform after deleting
// unmarked branches. We use the unconstrained extension count, including
// banned refinements, only on the exceptional (low-score) side.
struct candidate {
  spectrum_anchor mark{};
  size_t group{}, begin{}, count{};
};
struct cluster {
  size_t first{}, size{}, limit{}, chosen{}, stage{};
  natural single{}, increment{}, mass{}, best{};
};
buffer<candidate> probes{mem, true};
buffer<cluster> groups{mem, true};
buffer<size_t> credits{mem, true}, starts{mem, true};
buffer<mask> branches{mem, true};
buffer<natural> trees{mem, true}, extensions{mem, true};

bool order_terminals() noexcept {
  // Canonical addresses use depth-first order with the first named tip
  // of each child breaking ties. Stop at each priced whole child.
  leaves.clear();
  buffer<size_t> stack{mem, true};
  if (!b.push(stack, b.wide)) return false;
  while (!stack.empty()) {
    const auto id = stack[stack.size() - 1];
    if (!work.take() || !stack.resize(stack.size() - 1, err)) return false;
    if (b.parts[id].count) {
      if (!b.push(leaves, id)) return false;
      continue;
    }
    if (id < b.t.tips) return b.invalid("incomplete spectrum partition");
    const auto& r = b.t.regions[id - b.t.tips];
    for (size_t j = r.count; j-- > 0;)
      if (!b.push(stack, b.t.children[r.begin + j])) return false;
  }
  return leaves.size() == result.terminals || b.invalid("changed spectrum terminals");
}
bool scale(natural x, uint64_t k, natural& y) noexcept {
  natural v{};
  return math.literal(k, v) && math.mul(x, v, y);
}
bool exact(natural x, uint64_t k, natural& y) noexcept {
  natural check{};
  int cmp{};
  return math.floor_divide(x, k, y) && scale(y, k, check) && math.compare(check, x, cmp) &&
         (!cmp || b.invalid("non-integral character count"));
}
bool prepare_anchors() noexcept {
  const size_t width = leaves.size() + 2;
  if (!work.take(2 * width) || !trees.resize(width, err) || !extensions.resize(width, err) ||
      !math.one(trees[1]))
    return false;
  for (size_t k = 2; k < width; ++k)
    if (!scale(trees[k - 1], 2 * k - 3, trees[k])) return false;
  auto raw = factor;
  size_t peak{};
  for (const auto& r : nodes) {
    if (!b.push(starts, branches.size())) return false;
    auto rest = r.cut;
    for (; rest;) {
      const auto bit = rest & -rest;
      mask child = bit;
      if (!work.take(nodes.size())) return false;
      // Required clades are nested or disjoint, in child-first order.
      for (const auto& q : nodes)
        if (q.cut != r.cut && (q.cut & bit) && (q.cut & r.cut) == q.cut) child = q.cut;
      if (!b.push(branches, child)) return false;
      rest ^= child;
    }
    if (branches.size() != starts[starts.size() - 1] + r.arity)
      return b.invalid("wrong spectrum arity");
    if (!b.push(branches, all ^ r.cut) || !math.mul(raw, trees[r.arity], raw)) return false;
    if (r.arity + 1 > peak) peak = r.arity + 1;
  }
  // An induced tree on k anchors has R(k-1) equiprobable resolutions.
  // Divide by those factors before multiplying by counts on its leaves.
  extensions[3] = raw;
  for (size_t k = 4; k <= peak; ++k)
    if (!exact(extensions[k - 1], 2 * k - 5, extensions[k])) return false;
  return true;
}
bool collect(size_t site, const mask* seen) noexcept {
  spectrum_anchor best{};
  natural single{};
  const auto checkpoint = math.checkpoint();
  for (unsigned color = 1; color < 8; ++color) {
    mask left = all, right = all;
    for (unsigned k = 0; k < 4; ++k)
      ((color >> k) & 1 ? left : right) &= ~seen[k];
    if (!left || !right) continue;
    if (!work.take(branches.size() * 2)) return false;
    for (size_t j = 0; j < nodes.size(); ++j) {
      mask l{}, r{};
      for (size_t k = 0; k <= nodes[j].arity; ++k) {
        const auto v = branches[starts[j] + k];
        if (v & left) l |= mask{1} << k;
        if (v & right) r |= mask{1} << k;
      }
      size_t a = response_chart::pop(l & ~r), n = response_chart::pop(l | r);
      auto free = l & r;
      l &= ~free;
      // R(a)R(n-a) is minimized at the most balanced feasible split.
      while (a < n / 2 && free) {
        l |= free & -free;
        free &= free - 1;
        ++a;
      }
      r &= ~l;
      if (a < 2 || n - a < 2) continue;
      natural one{}, estimate{};
      if (!math.mul(trees[a], trees[n - a], one) || !math.mul(one, extensions[n], one) ||
          !scale(one, 2 * n - 1, estimate))
        return false;
      if (best.mass.count) {
        int cmp{};
        if (!math.compare(estimate, best.mass, cmp)) return false;
        if (cmp > 0 || (!cmp && (best.color < color ||
            (best.color == color && best.owner <= nodes[j].cut)))) continue;
      }
      best = {b.box, 0, site + 1, color, a, n - a, 2, nodes[j].cut,
              l < r ? l : r, l < r ? r : l, estimate};
      single = one;
    }
  }
  if (!math.retain(checkpoint, single)) return false;
  if (!single.count) return true;
  best.mass = {};
  if (!work.take(groups.size() + events.size())) return false;
  size_t group{};
  for (; group < groups.size(); ++group) {
    const auto& prev = probes[groups[group].first].mark;
    if (prev.owner == best.owner && prev.first == best.first && prev.second == best.second) break;
  }
  if (group == groups.size() && !b.push(groups, cluster{probes.size(), 0, 0, 0, 0, single})) return false;
  ++groups[group].size;
  const auto begin = credits.size();
  for (size_t j = 0; j < events.size(); ++j)
    if (events[j].last == site && !b.push(credits, j)) return false;
  return b.push(probes, candidate{best, group, begin, credits.size() - begin});
}

// Exact labelled binary Fitch histogram. H(1) = R(a)R(b). To price
// the first prefix use H(1)+H(2)=(2n-5)H(1), then add H(k) via the
// integer ratio below. The pilot instead pays (2n-1)H(1) for <=2.
bool advance(cluster& g, size_t arm) noexcept {
  const auto& mark = probes[g.first].mark;
  const auto a = mark.a, c = mark.b, n = a + c;
  const auto k = g.limit + 1;
  if (!g.limit) return scale(g.single, 2 * n - (arm ? 5 : 1), g.increment);
  if (arm != 2 || k >= a || k >= c) {
    g.increment = {};
    return true;
  }
  natural v{};
  if (k == 3 && !scale(g.single, 2 * (n - 3), g.single)) return false;
  const auto num = 4 * (2 * n + 1 - 2 * k) * (2 * n - 3 * k) * (a + 1 - k) * (c + 1 - k);
  const auto den = (k - 1) * (2 * n - 3 * k + 3) * (2 * a - k) * (2 * c - k);
  if (!scale(g.single, num, v) || !exact(v, den, g.single)) return false;
  g.increment = g.single;
  return true;
}
// Conditional count at one junction. After imposing k compatible cuts
// the k+1 junctions have total excess E=sum(degree-3)=N-3-k. If the
// largest has degree D=d+3, at most N-D anchors are lost there. For
// three changes the worst imbalance at fixed anchor count maximizes
// each nonzero term of the histogram when both colours exceed three.
bool conditioned(size_t n, size_t k, const spectrum_anchor* mark, natural& bound, size_t cap = SIZE_MAX) noexcept {
  const size_t a = !mark ? 0 : mark->a < mark->b ? mark->a : mark->b;
  const size_t c = mark ? mark->a + mark->b - a : 0;
  const auto excess = n - 3 - k;
  if (!excess) return math.one(bound);
  bound = {};
  for (size_t d = excess < cap ? excess : cap; d * (k + 1) >= excess; --d) {
    // At fixed d, concentrate excess into as many d's as fit, plus
    // one residue. R(2+j) has increasing consecutive ratios.
    natural rest = trees[2 + excess % d];
    for (size_t j = 1; j < excess / d; ++j)
      if (!math.mul(rest, trees[2 + d], rest)) return false;
    natural possible{};
    int cmp{};
    if (!math.mul(trees[2 + d], rest, possible) || !math.compare(possible, bound, cmp)) return false;
    // The unconstrained upper is nonincreasing as the cap decreases.
    if (cmp <= 0) break;
    const auto drop = n - 3 - d;
    if (a > drop + 3) {
      const auto x = a - drop, m = x + c;
      natural pair{}, triple{};
      if (!math.mul(trees[x], trees[c], pair) ||
          !math.mul(trees[x - 1], trees[c - 1], triple) ||
          !scale(triple, 2 * (2 * m - 9) * (x - 2) * (c - 2), triple) ||
          !math.add(pair, triple, possible) || !scale(possible, 2 * m - 5, possible))
        return false;
      for (size_t j = m; j <= 2 + d; ++j)
        if (!scale(possible, 2 * j - 3, possible)) return false;
      if (!math.mul(possible, rest, possible)) return false;
    }
    if (!math.compare(possible, bound, cmp)) return false;
    if (cmp > 0) bound = possible;
  }
  return true;
}
bool trial(size_t arm) noexcept {
  if (!work.take(groups.size() + events.size())) return false;
  for (auto& g : groups) {
    g.limit = g.chosen = g.stage = 0;
    g.mass = g.best = {};
    if (!advance(g, arm == 3 ? 0 : arm)) return false;
  }
  auto target = result.target;
  natural low{}, best{};
  if (!math.import_count(b.math, result.upper, best)) return false;
  spectrum_bound bound{b.box, arm, 0, target, result.upper, {}, result.upper, result.upper};
  size_t stage{};
  while (best.count && target && target <= 128 && (arm != 3 || stage < 5)) {
    // Select the smallest additional exceptional mass per unit of
    // guaranteed price. No independence assumption across marks.
    if (!work.take(groups.size())) return false;
    size_t index = groups.size();
    const auto checkpoint = math.checkpoint();
    for (size_t j = 0; j < groups.size(); ++j) {
      const auto& g = groups[j];
      if (!g.increment.count) continue;
      if (index == groups.size()) {
        index = j;
        continue;
      }
      const auto& old = groups[index];
      natural x{}, y{};
      int cmp{};
      if (!scale(g.increment, old.size, x) || !scale(old.increment, g.size, y) ||
          !math.compare(x, y, cmp))
        return false;
      if (cmp < 0) index = j;
    }
    if (!math.rewind(checkpoint)) return false;
    if (index == groups.size()) break;
    auto& g = groups[index];
    int cmp{};
    ++stage;
    const auto gain = g.size * (arm == 3 ? 2 : 1);
    if (arm == 3) {
      // Count this low exception subject to *all* earlier high outcomes
      // and the surviving weighted one-change obligations.
      natural part{};
      const auto start = math.checkpoint();
      if (!upper(part, target, &probes[g.first].mark) || !math.retain(start, part)) return false;
      g.increment = part;
    }
    if (!math.add(low, g.increment, low) || !math.compare(low, best, cmp)) return false;
    if (cmp >= 0 || gain > 128 - target) break;
    if (!g.limit) {
      if (!work.take(probes.size() + credits.size())) return false;
      for (const auto& p : probes)
        if (p.group == index)
          for (size_t i = 0; i < p.count; ++i) {
            auto& w = events[credits[p.begin + i]].weight;
            if (!w) return b.invalid("double removed split");
            --w;
          }
      g.limit = arm == 3 ? 3 : 2;
      g.stage = stage;
    } else {
      ++g.limit;
    }
    target += gain;
    if (!math.add(g.mass, g.increment, g.mass)) return false;
    const auto start = math.checkpoint();
    natural high{}, both{};
    if (!upper(high, target) || !math.retain(start, high) ||
        !math.add(low, high, both) || !math.compare(both, best, cmp))
      return false;
    if (cmp < 0) {
      best = both;
      bound.threshold = target;
      if (!b.math.import_count(math, high, bound.high) || !b.math.import_count(math, low, bound.low) ||
          !b.math.import_count(math, best, bound.upper) || !work.take(groups.size()))
        return false;
      for (auto& group : groups) {
        group.best = group.mass;
        group.chosen = group.limit;
      }
    }
    if (!advance(g, arm == 3 ? 0 : arm)) return false;
  }
  if (!work.take(probes.size() + credits.size())) return false;
  for (const auto& p : probes) {
    const auto& g = groups[p.group];
    if (g.limit)
      for (size_t i = 0; i < p.count; ++i) ++events[credits[p.begin + i]].weight;
    if (!g.chosen) continue;
    auto mark = p.mark;
    mark.limit = g.chosen;
    mark.arm = arm;
    mark.stage = g.stage;
    if (mark.site == probes[g.first].mark.site && !b.math.import_count(math, g.best, mark.mass))
      return false;
    if (!b.push(b.panel.anchors, mark)) return false;
    ++bound.paid;
  }
  return b.push(b.panel.bounds, bound);
}
bool spectrum() noexcept {
  const size_t order[]{0, 1, 3, 2};  // adaptive consumes its histogram state
  for (size_t arm : order) {
    const auto start = math.checkpoint();
    if (!trial(arm) || !math.rewind(start)) return false;
  }
  return true;
}
