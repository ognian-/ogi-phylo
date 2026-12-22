#pragma once

// An optional clade of credit w contributes 1 + [present](z^w-1).
// A necessary clade contributes [present]z^w. Expand over maximal
// selected clades (which are disjoint), retaining the binary Fitch
// distribution on the same refinement. Truncate only the credit index.
struct signed_chart : cut_owner {
  struct value {
    natural count{};
    bool negative{};
  };
  struct term {
    uint64_t key{};
    value x{};
  };
  struct range {
    size_t begin{}, end{};
  };
  struct memo_entry {
    cut_mask set{};
    range data{};
    uint32_t keep{};
  };
  struct color {
    natural root[4][4]{};
    bool ready{};
  };
  struct edge {
    cut_mask cut{};
    size_t credit{};
    range data{};
    uint32_t sites{}, above{};
    bool banned{};
  };
  edge edges[127]{};
  cut_mask neighbors[127]{};
  size_t length{}, target{};
  cut_mask first{}, second{}, must{};
  buffer<term> terms{mem, true}, current{mem, true};
  buffer<size_t> positions{mem, true};
  buffer<memo_entry> cache{mem, true};
  buffer<color> colors{mem, true};
  family_math compact{mem, work, b.e.job.opts.max_limbs, 0, err};
  size_t checkpoint{}, stride{};
  uint64_t joins{};

  bool put(uint64_t k, value x) noexcept {
    if (!x.count.count) return true;
    if (2 * current.size() + 2 > positions.size()) {
      const auto capacity = positions.empty() ? size_t{16} : positions.size() * 2;
      if (!work.take(2*capacity) || !positions.resize(capacity, err)) return false;
      for (auto& i : positions) i = 0;
      for (size_t j = 0; j < current.size(); ++j) {
        size_t i = hash(current[j].key) & (capacity-1);
        while (positions[i]) {
          if (!work.take()) return false;
          i = (i+1) & (capacity-1);
        }
        positions[i] = j+1;
      }
    }
    size_t i = hash(k) & (positions.size()-1);
    while (positions[i]) {
      if (!work.take()) return false;
      auto& v = current[positions[i]-1];
      if (v.key == k) {
        auto& dst = v.x;
        if (!dst.count.count) { dst = x; return true; }
        if (dst.negative == x.negative) return math.add(dst.count, x.count, dst.count);
        int cmp{};
        if (!math.compare(dst.count, x.count, cmp)) return false;
        if (!cmp) { dst = {}; return true; }
        if (cmp > 0) return math.sub(dst.count, x.count, dst.count);
        dst.negative = x.negative;
        return math.sub(x.count, dst.count, dst.count);
      }
      i = (i+1) & (positions.size()-1);
    }
    if (!b.push(current, term{k, x})) return false;
    positions[i] = current.size();
    return true;
  }
  bool pack() noexcept {
    if (!work.take(2 * current.size())) return false;
    for (auto& t : current)
      if (!compact.import_count(math, t.x.count, t.x.count)) return false;
    if (!math.rewind(checkpoint)) return false;
    for (auto& t : current)
      if (!math.import_count(compact, t.x.count, t.x.count)) return false;
    return compact.rewind(0);
  }
  void start() noexcept { checkpoint = math.checkpoint(); }
  bool finish(range& result) noexcept {
    if (!pack() || !work.take(current.size())) return false;
    result.begin = terms.size();
    for (const auto& t : current) {
      size_t j = hash(t.key) & (positions.size()-1);
      while (current[positions[j]-1].key != t.key) {
        if (!work.take()) return false;
        j = (j+1) & (positions.size()-1);
      }
      if (t.x.count.count && !b.push(terms, t)) return false;
    }
    // A generation can be followed by many small polynomials. Drop
    // the hash directory after this one, keeping its allocated storage.
    positions.clear();
    current.clear();
    result.end = terms.size();
    return true;
  }
  bool insert(cut_mask m, size_t weight, uint32_t sites = 0, bool banned = false) noexcept {
    if (!m) return true;
    if (!work.take(length)) return false;
    size_t j = length;
    while (j && edges[j-1].cut > m) --j;
    if (j && edges[j-1].cut == m) {
      if (banned) {
        edges[j-1].banned = true;
        edges[j-1].credit = edges[j-1].sites = 0;
      }
      return true;
    }
    if (length == 127) return b.invalid("too many signed split terms");
    for (size_t i = length; i > j; --i) edges[i] = edges[i-1];
    edges[j] = edge{m, weight, {}, sites, 0, banned};
    ++length;
    return true;
  }

  bool hist(size_t a, size_t c, natural* output) noexcept {
    if (!math.mul(q.trees[a], q.trees[c], output[1])) return false;
    if (a < 2 || c < 2) return true;
    if (!q.scale(output[1], 2*(a+c-3), output[2])) return false;
    if (a < 3 || c < 3) return true;
    return math.mul(q.trees[a-1], q.trees[c-1], output[3]) &&
           q.scale(output[3], 2*(2*(a+c)-5)*(2*(a+c)-9)*(a-2)*(c-2), output[3]);
  }
  // Rooting an unrooted tree does not change its score. Grafting a
  // new C tip raises the score exactly on roots forced to A (and
  // conversely). The two cumulative differences give both root counts.
  bool prepare(size_t a, size_t c, color& p) noexcept {
    if (p.ready) return true;
    p.ready = true;
    natural all[4]{}, add_a[4]{}, add_c[4]{};
    if (!hist(a, c, all) || !hist(a+1, c, add_a) || !hist(a, c+1, add_c)) return false;
    for (size_t k = 1; k <= 3; ++k) {
      auto* r = p.root[k];
      natural sum{}, v{};
      if (!q.scale(all[k], 2*(a+c)-3, sum) ||
          !math.add(sum, p.root[k-1][1], v) || !math.sub(v, add_c[k], r[1]) ||
          !math.add(sum, p.root[k-1][2], v) || !math.sub(v, add_a[k], r[2]) ||
          !math.sub(sum, r[1], v) || !math.sub(v, r[2], r[3])) return false;
    }
    return true;
  }
  // Keys contain five nonnegative counters in byte slots. The first
  // three count contractions of all, A and C terminals respectively.
  static uint64_t key(size_t n, size_t a, size_t c, size_t cost, size_t credit) noexcept {
    return n | (a<<8) | (c<<16) | (cost<<24) | (credit<<32);
  }
  // The top 24 bits hold only those site credits that could be granted
  // again by the current enclosing cut or one of its possible ancestors.
  // Distinct selected siblings cannot share a site after reorientation.
  uint64_t close_sites(uint64_t k, size_t credit, uint32_t sites, uint32_t keep) const noexcept {
    credit += size_t(__builtin_popcount(sites & ~keep));
    return (k & 0xffffffffULL) | (uint64_t(credit < target ? credit : target)<<32) |
           (uint64_t(sites & keep)<<40);
  }
  bool times(range x, range y, uint32_t keep) noexcept {
    for (size_t i = x.begin; i < x.end; ++i) {
      if (!work.take(y.end - y.begin)) return false;
      joins += y.end - y.begin;
      const auto u = terms[i];
      for (size_t j = y.begin; j < y.end; ++j) {
        const auto v = terms[j];
        uint64_t k = u.key + v.key;
        if (((k>>24)&255) > 3) continue;
        const uint32_t pending = uint32_t((u.key | v.key)>>40);
        if (pending) {
          if ((u.key & v.key)>>40) return b.invalid("shared sibling site credit");
          k = close_sites(k, ((u.key>>32)&255) + ((v.key>>32)&255), pending, keep);
        } else if ((k>>32) > target) k = (k & 0xffffffffULL) | (uint64_t(target)<<32);
        value product{{}, u.x.negative != v.x.negative};
        if (!math.mul(u.x.count, v.x.count, product.count) || !put(k, product)) return false;
      }
      if (math.checkpoint() - checkpoint > 4'000'000 && !pack()) return false;
    }
    return true;
  }
  bool sets(cut_mask set, range& out, uint32_t keep) noexcept {
    if (!work.take(cache.size()+1)) return false;
    for (const auto& entry : cache)
      if (entry.set == set && entry.keep == keep) { out = entry.data; return true; }
    if (!set) {
      out = {0, 1};
      return true;
    }
    cut_mask component{};
    size_t pivot{};
    if (!split(set, neighbors, component, pivot)) return false;
    if (component != set) {
      range a{}, c{};
      if (!sets(component, a, keep) || !sets(set ^ component, c, keep)) return false;
      start();
      if (!times(a, c, keep)) return false;
    } else if (set & must) {
      // The largest mandatory clade must lie in exactly one maximal
      // selected clade. Recurse on all admissible containers.
      size_t chosen{};
      for (auto bits = set & must; bits; bits &= bits-1) chosen = lowbit(bits);
      const auto m = edges[chosen].cut;
      buffer<size_t> choices{mem, true};
      buffer<range> values{mem, true};
      for (auto bits = set; bits; bits &= bits-1) {
        auto i = lowbit(bits);
        if ((edges[i].cut & m) != m) continue;
        range other{};
        if (!sets(set & ~neighbors[i], other, keep) || !b.push(choices, i) || !b.push(values, other)) return false;
      }
      start();
      for (size_t i = 0; i < choices.size(); ++i)
        if (!times(edges[choices[i]].data, values[i], keep)) return false;
    } else {
      range a{}, c{};
      if (!sets(set ^ (cut_mask{1}<<pivot), a, keep) || !sets(set & ~neighbors[pivot], c, keep)) return false;
      start();
      if (!work.take(a.end - a.begin)) return false;
      for (size_t j = a.begin; j < a.end; ++j)
        if (!put(terms[j].key, terms[j].x)) return false;
      if (!times(edges[pivot].data, c, keep)) return false;
    }
    return finish(out) && b.push(cache, memo_entry{set, out, keep});
  }

  bool evaluate(size_t i, natural* totals, bool separate = false) noexcept {
    const bool top = i == length;
    const auto m = top ? (cut_mask{1}<<n)-1 : edges[i].cut;
    const auto slots = size_of(m), a = size_of(m & first), c = size_of(m & second);
    cut_mask inner{};
    if (!work.take(i)) return false;
    for (size_t j = 0; j < i; ++j)
      if ((edges[j].cut & m) == edges[j].cut) inner |= cut_mask{1}<<j;
    range inputs{};
    const auto keep = top ? 0u : (edges[i].sites | edges[i].above);
    if (!sets(inner, inputs, keep)) return false;
    // Build the rooted profile cache before rolling back local products.
    if (!work.take(inputs.end-inputs.begin)) return false;
    for (size_t j = inputs.begin; j < inputs.end; ++j) {
      const auto t = terms[j];
      const size_t x = a-((t.key>>8)&255), y = c-((t.key>>16)&255);
      if (x > a || y > c) return b.invalid("invalid color contraction");
      if (x && y && !prepare(x, y, colors[x*stride+y])) return false;
    }
    start();
    if (!work.take(inputs.end-inputs.begin)) return false;
    for (size_t j = inputs.begin; j < inputs.end; ++j) {
      const auto t = terms[j];
      const size_t left = slots-(t.key&255);
      const size_t x = a-((t.key>>8)&255), y = c-((t.key>>16)&255);
      const size_t cost = (t.key>>24)&255, credit = t.key>>32;
      if (!left || left > slots || x+y > left) return b.invalid("invalid marked profile");
      if (!x || !y) {
        const auto state = x ? 1u : y ? 2u : 3u;
        natural w{};
        if (!math.mul(t.x.count, q.trees[left], w) ||
            !put(key(state,0,0,cost,credit), {w,t.x.negative})) return false;
      } else {
        natural v = t.x.count;
        for (size_t h = x+y+1; h <= left; ++h)
          if (!q.scale(v, 2*h-3, v)) return false;
        const auto& p = colors[x*stride+y];
        for (size_t s = 1; s+cost <= 3; ++s)
          for (size_t state = 1; state <= 3; ++state) {
            natural w{};
            if (!math.mul(v, p.root[s][state], w) ||
                !put(key(state,0,0,s+cost,credit), {w,t.x.negative})) return false;
          }
      }
      if (math.checkpoint() - checkpoint > 4'000'000 && !pack()) return false;
    }
    range distribution{};
    if (!finish(distribution) || !work.take(distribution.end - distribution.begin)) return false;
    start();
    for (size_t j = distribution.begin; j < distribution.end; ++j) {
      const auto t = terms[j];
      if (t.x.negative) return b.invalid("negative marked histogram");
      const size_t state = t.key&255, cost = (t.key>>24)&255, credit = (t.key>>32)&255;
      const uint32_t pending = uint32_t(t.key>>40);
      if (top) {
        if (pending) return b.invalid("unclosed site credit");
        const size_t ext = (first>>n)&1 ? 1 : (second>>n)&1 ? 2 : 3;
        const size_t score = cost + !(ext & state);
        if (score <= 3) {
          auto& dst = totals[credit + (separate ? (target + 1) * score : 0)];
          if (!math.add(dst, t.x.count, dst)) return false;
        }
        continue;
      }
      const auto k = key(slots-1, a-(state == 1), c-(state == 2), cost, 0);
      const auto& edge = edges[i];
      if (!((must>>i)&1) &&
          !put(close_sites(k,credit,pending,edge.above), {t.x.count, true})) return false;
      if (!edge.banned && !put(close_sites(k,credit+edge.credit,pending | edge.sites,edge.above),t.x))
        return false;
    }
    return top || finish(edges[i].data);
  }
  bool count(const spectrum_anchor* mark, size_t demand, const buffer<cut_mask>& required,
             natural* global, bool separate = false) noexcept {
    target = demand;
    stride = n+1;
    if (mark) {
      first = mark->first;
      second = mark->second;
    }
    if (!work.take(stride*stride + (required.size()+n+1)*(q.events.size()+required.size())) ||
        !colors.resize(stride*stride, err)) return false;
    for (const auto& event : q.events)
      if (event.owner == id && event.weight) {
        bool incompatible{};
        for (auto m : required) incompatible |= crosses_cut(event.cut, m);
        if (!incompatible && !insert(local(event.cut), event.weight)) return false;
      }
    for (auto m : required)
      if (!insert(local(m), 0)) return false;
    if (!work.take(length*(length+n*required.size()))) return false;
    for (size_t i = 0; i < length; ++i) {
      for (auto m : required)
        if (local(m) == edges[i].cut) must |= cut_mask{1}<<i;
      for (size_t j = 0; j < length; ++j)
        if (edges[i].cut & edges[j].cut) neighbors[i] |= cut_mask{1}<<j;
    }
    return resolve(global, separate);
  }
  bool resolve(natural* global, bool separate) noexcept {
    natural one{};
    if (!math.one(one) || !b.push(terms, term{0,{one,false}})) return false;
    for (size_t i = 0; i < length; ++i)
      if (!evaluate(i, nullptr)) return false;
    if (separate) return evaluate(length, global, true);
    buffer<natural> counts{mem, true};
    return counts.resize(target+1, err) && evaluate(length, counts.data()) &&
           merge(global, counts.data(), target);
  }
};
