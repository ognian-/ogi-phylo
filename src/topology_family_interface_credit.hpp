#pragma once

// A local graph of split requirements. Noncrossing sets are certificates.
// A separate intersection graph is used below to count distinct trees.
using cut_mask = junction_cover::mask;
static size_t lowbit(cut_mask x) noexcept { return response_chart::first(x); }
static size_t size_of(cut_mask x) noexcept { return size_t(response_chart::pop(x)); }
static bool crosses_cut(cut_mask x, cut_mask y) noexcept { return (x & y) && (x & ~y) && (y & ~x); }

struct cut_owner {
  junction_cover& q;
  size_t id{};
  branch& b{q.b};
  memory_budget& mem{b.mem};
  topology_bound_meter& work{b.work};
  error& err{b.err};
  family_math& math{q.math};
  const size_t n{q.nodes[id].arity};
  cut_mask local(cut_mask global) const noexcept {
    const auto node = q.nodes[id].cut;
    if ((global & node) != global || global == node) return 0;
    cut_mask slots{};
    for (size_t j = 0; j < n; ++j) {
      const auto m = q.branches[q.starts[id] + j];
      if (!(global & m)) continue;
      if ((global & m) != m) return 0;
      slots |= cut_mask{1} << j;
    }
    return (slots & (slots-1)) ? slots : 0;
  }
  static size_t hash(cut_mask m) noexcept {
    uint64_t x = uint64_t(m) ^ (uint64_t(m>>64) * 0x9e3779b97f4a7c15ULL);
    x = (x ^ (x>>30)) * 0xbf58476d1ce4e5b9ULL;
    return size_t(x ^ (x>>27));
  }
  bool split(cut_mask set, const cut_mask* conflicts, cut_mask& component, size_t& pivot) noexcept {
    size_t best{};
    pivot = lowbit(set);
    component = 0;
    auto front = set & -set;
    while (front) {
      if (!work.take()) return false;
      const auto i = lowbit(front);
      component |= cut_mask{1} << i;
      const auto adj = conflicts[i] & set;
      front = (front | adj) & ~component;
      if (size_of(adj) > best) { best = size_of(adj); pivot = i; }
    }
    return true;
  }
  bool merge(natural* left, const natural* right, size_t target) noexcept {
    buffer<natural> result{mem, true};
    if (!work.take((target+1)*(target+2)) || !result.resize(target+1, err)) return false;
    for (size_t x = 0; x <= target; ++x)
      if (left[x].count)
        for (size_t y = 0; y <= target; ++y)
          if (right[y].count) {
            natural v{};
            auto& dst = result[x + y < target ? x + y : target];
            if (!math.mul(left[x], right[y], v) || !math.add(dst, v, dst)) return false;
          }
    for (size_t x = 0; x <= target; ++x) left[x] = result[x];
    return true;
  }
};

struct credit_chart : cut_owner {
  struct item {
    cut_mask original{};
    size_t weight{}, size{};
  };
  struct term {
    uint32_t key{};
    cut_mask count{};
  };
  struct node {
    cut_mask set{};
    size_t start{}, length{}, left{}, right{}, pivot{SIZE_MAX}, best{}, omitted{}, included{};
  };
  item cuts[127]{};
  cut_mask conflicts[127]{};
  size_t length{}, target{};
  buffer<node> states{mem, true};
  buffer<term> values{mem, true};
  buffer<size_t> memo{mem, true}, index{mem, true};
  buffer<natural> refinements{mem, true};
  static uint32_t key(size_t k, size_t t, size_t s) noexcept {
    return uint32_t(k | (t << 8) | (s << 16));
  }
  bool prepare(size_t demand) noexcept {
    target = demand;
    if (target > 128) return b.invalid("unsupported compatible target");
    if (!work.take(q.events.size() * (n + 1))) return false;
    for (const auto& event : q.events) {
      if (!event.weight || event.owner != id) continue;
      if (length == 127) return b.invalid("too many event credits");
      const auto a = size_of(local(event.cut));
      if (a < 2 || a >= n) return b.invalid("invalid event owner");
      cuts[length] = {event.cut, event.weight, a < n+1-a ? a : n+1-a};
      if (!work.take(length)) return false;
      for (size_t j = 0; j < length; ++j)
        if (crosses_cut(cuts[j].original, event.cut)) {
          conflicts[j] |= cut_mask{1} << length;
          conflicts[length] |= cut_mask{1} << j;
        }
      ++length;
    }
    const size_t cap = (target + 1) * (target + 1) * (n + 2);
    return work.take(cap) && index.resize(cap, err);
  }
  size_t address(uint32_t key) const noexcept {
    return ((key >> 16) * (target+1) + ((key >> 8)&255)) * (target+1) + (key & 255);
  }
  bool add(uint32_t k, cut_mask value) noexcept {
    if ((k & 255) > target) return true;
    auto& offset = index[address(k)];
    if (offset) {
      // There are at most 2^127 subsets in any chart.
      values[offset-1].count += value;
      return true;
    }
    if (!b.push(values, term{k, value})) return false;
    offset = values.size();
    return true;
  }
  bool slot(cut_mask set, size_t& pos) noexcept {
    if (2 * (states.size() + 1) > memo.size()) {
      const auto cap = memo.size() ? 2 * memo.size() : 256;
      if (!work.take(2*cap) || !memo.resize(cap, err)) return false;
      for (auto& i : memo) i = 0;
      for (size_t i = 0; i < states.size(); ++i) {
        size_t k = hash(states[i].set) & (cap-1);
        while (memo[k]) {
          if (!work.take()) return false;
          k = (k+1) & (cap-1);
        }
        memo[k] = i+1;
      }
    }
    pos = hash(set) & (memo.size()-1);
    while (memo[pos] && states[memo[pos]-1].set != set) {
      if (!work.take()) return false;
      pos = (pos+1) & (memo.size()-1);
    }
    return true;
  }
  bool solve(cut_mask set, size_t& out) noexcept {
    size_t place{};
    if (!slot(set, place)) return false;
    if (memo[place]) { out = memo[place] - 1; return true; }
    node v{set};
    if (!set) {
      v.start = values.size();
      if (!add(key(0,0,1), 1)) return false;
    } else {
      cut_mask part{};
      size_t pivot{};
      if (!split(set, conflicts, part, pivot)) return false;
      if (part != set) {
        if (!solve(part, v.left) || !solve(set ^ part, v.right)) return false;
      } else {
        const auto rest = set ^ (cut_mask{1} << pivot);
        v.pivot = pivot;
        if (!solve(rest, v.left) || !solve(rest & ~conflicts[pivot], v.right)) return false;
      }
      v.start = values.size();
      const auto a = states[v.left], c = states[v.right];
      if (part != set) {
        v.best = a.best + c.best;
        if (!work.take(a.length*c.length)) return false;
        for (size_t i = a.start; i < a.start + a.length; ++i)
          for (size_t j = c.start; j < c.start + c.length; ++j) {
            const auto x = values[i], y = values[j];
            const size_t k = (x.key&255) + (y.key&255);
            const size_t t = ((x.key>>8)&255) + ((y.key>>8)&255);
            const size_t s = (x.key > y.key ? x.key : y.key) >> 16;
            if (k <= target && !add(key(k, t < target ? t : target, s), x.count*y.count)) return false;
          }
      } else {
        const auto& hit = cuts[pivot];
        v.best = c.best + hit.weight;
        if (a.best > v.best) v.best = a.best;
        if (!work.take(a.length + c.length)) return false;
        for (size_t i = a.start; i < a.start + a.length; ++i)
          if (!add(values[i].key, values[i].count)) return false;
        for (size_t i = c.start; i < c.start + c.length; ++i) {
          const auto x = values[i];
          const size_t t = ((x.key>>8)&255) + hit.weight;
          const size_t s = x.key>>16;
          if (!add(key((x.key&255)+1, t < target ? t : target, s < hit.size ? hit.size : s), x.count))
            return false;
        }
      }
    }
    v.length = values.size() - v.start;
    if (!work.take(v.length)) return false;
    for (size_t i = v.start; i < values.size(); ++i) index[address(values[i].key)] = 0;
    if (!slot(set, place) || !b.push(states, v)) return false;
    memo[place] = states.size();
    out = states.size()-1;
    return true;
  }
  // Evaluate the optimum of the same decision DAG under each literal.
  // Scores are never clipped at the coefficient truncation threshold.
  bool sensitivity(size_t root, compatible_stage& row, buffer<compatible_test>& out) noexcept {
    const auto base = states[root].best;
    if (!work.take(length*states.size())) return false;
    for (size_t j = 0; j < length; ++j) {
      const auto bit = cut_mask{1} << j;
      for (auto& v : states) {
        if (!(bit & v.set)) { v.omitted = v.best; v.included = 0; continue; }
        const auto& a = states[v.left];
        const auto& c = states[v.right];
        if (v.pivot == SIZE_MAX) {
          v.omitted = a.omitted + c.omitted;
          v.included = (a.set & bit) ? a.included + c.best : a.best + c.included;
        } else if (v.pivot == j) {
          v.omitted = a.best;
          v.included = c.best + cuts[j].weight;
        } else {
          const auto paid = cuts[v.pivot].weight;
          v.omitted = c.omitted + paid;
          if (a.omitted > v.omitted) v.omitted = a.omitted;
          v.included = a.included;
          if ((c.set & bit) && c.included + paid > v.included) v.included = c.included + paid;
        }
      }
      const auto& z = states[root];
      // Temporarily store deficits from the unconstrained maximum.
      if (!b.push(out, compatible_test{b.box, row.stage, cuts[j].original, cuts[j].weight,
                                                   base - z.omitted, base - z.included})) return false;
    }
    row.maximum += base;
    return true;
  }
  bool count(const spectrum_anchor* mark, compatible_stage& r, natural* global) noexcept {
    size_t root{};
    if (!prepare(r.target) || !solve((cut_mask{1} << length)-1, root) || !sensitivity(root, r, b.panel.removals)) return false;
    const auto size = (n+1)*(n+1);
    if (!work.take(size) || !refinements.resize(size, err)) return false;
    buffer<natural> totals{mem, true};
    if (!totals.resize(target+1, err)) return false;
    const auto top = states[root];
    for (size_t j = top.start; j < top.start + top.length; ++j) {
      const auto x = values[j];
      const size_t k = x.key & 255, s = x.key>>16, t = (x.key>>8)&255;
      if (k > n-2 || s > n) return b.invalid("inconsistent compatible histogram");
      auto& ways = refinements[k*(n+1) + s];
      if (!ways.count && !q.conditioned(n+1, k, mark, ways, n-s-1)) return false;
      natural amount{}, product{};
      if (!math.literal(uint64_t(x.count), amount)) return false;
      if (uint64_t(x.count >> 64)) {
        natural high{};
        if (!math.literal(uint64_t(x.count>>64), high) || !q.scale(high, uint64_t{1}<<32, high) ||
            !q.scale(high, uint64_t{1}<<32, high) || !math.add(amount, high, amount)) return false;
      }
      if (!math.mul(ways, amount, product) || !math.add(totals[t], product, totals[t])) return false;
    }
    return merge(global, totals.data(), target);
  }
};
