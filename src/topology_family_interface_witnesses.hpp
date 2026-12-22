#pragma once

// Included by topology_family_interfaces.cpp inside its anonymous namespace.
// The two fixed layouts are post-hoc d2 experiments. No score, count or
// equality is imported from the archive. Every substitution is rescored.
struct witness_job {
  branch& b;
  witness_panel& out{b.panel.witnesses};
  priced_extension& e{b.e};
  memory_budget& mem{b.mem};
  topology_bound_meter& work{b.work};
  error& err{b.err};
  const size_t n{b.n}, sites{b.sites};
  size_t exterior{}, root{}, shift{88 - n};
  struct vertex {
    size_t left{}, right{};
    slots covered{};
    uint64_t cost{}, outside{};
  };
  vertex nodes[176]{};
  buffer<uint8_t> states{mem, true};
  buffer<uint64_t> prices{mem, true};
  size_t color[88]{};
  size_t used{};
  const auto& unit(size_t j) const noexcept { return b.parts[b.child(j)]; }
  bool invalid(const char* msg) noexcept { return b.invalid(msg); }
  bool start(byte_sink s) noexcept { return write_uint(s, b.box) && s.write("\t") && s.write(b.sign); }
  static slots combine(slots x, slots y) noexcept { return {{x.bits[0] | y.bits[0], x.bits[1] | y.bits[1]}}; }
  static bool contains(slots x, slots y) noexcept {
    return !(y.bits[0] & ~x.bits[0]) && !(y.bits[1] & ~x.bits[1]);
  }
  bool blocked(slots z) const noexcept {
    for (auto x : b.excluded)
      if (z.same(x)) return true;
    return false;
  }
  uint64_t join(const uint8_t* a, const uint8_t* c, uint8_t* dst) const noexcept {
    uint64_t cost{};
    for (size_t s = 0; s < sites; ++s) {
      cost += !(a[s] & c[s]);
      if (dst) dst[s] = merged(a[s], c[s]);
    }
    return cost;
  }
  uint8_t* inner(size_t i) noexcept { return states.data() + 2 * i * sites; }
  uint8_t* outer(size_t i) noexcept { return inner(i) + sites; }
  const uint8_t* raw(size_t i) const noexcept { return b.states.data() + b.rows[i].states; }
  size_t add(size_t a, size_t c) noexcept {
    const auto id = used++;
    nodes[id] = {a, c, combine(nodes[a].covered, nodes[c].covered)};
    return id;
  }
  bool layout(size_t mode) noexcept {
    if (!work.take(10 * n)) return false;
    used = n;
    for (size_t j = 0; j < n; ++j) {
      nodes[j] = {};
      nodes[j].covered.set(j);
      color[j] = 0;
    }
    auto slot = [&](size_t x) noexcept { return x - shift; };
    size_t list[9]{}, len{};
    if (mode == 0) {
      constexpr size_t triples[][3] = {{11, 51, 64}, {26, 70, 73}, {31, 14, 71}, {32, 33, 39},
                                       {35, 53, 46}, {12, 44, 52}, {42, 21, 55}, {38, 3, 4}};
      for (const auto& z : triples) list[len++] = add(add(slot(z[0]), slot(z[1])), slot(z[2]));
      list[len++] = add(add(slot(5), 0), 1);
    } else {
      // The first subtree distinguishes two sites jointly at slot 11.
      // The second places the two ambiguous responses at 214 between
      // pure copies in slots 26 and 64, keeping 190 informative at 26.
      const auto a = add(slot(11), slot(76)), c = add(slot(61), slot(33));
      list[len++] = add(add(add(a, c), slot(46)), slot(53));
      const auto x = add(slot(26), slot(31)), y = add(slot(32), slot(64));
      list[len++] = add(add(add(x, y), slot(34)), slot(36));
      list[len++] = add(add(slot(38), 0), 1);
      list[len++] = add(add(slot(5), slot(41)), slot(45));
      list[len++] = add(add(slot(42), slot(6)), slot(7));
      color[slot(32)] = 3;
    }
    root = list[0];
    for (size_t i = 1; i < len; ++i) root = add(root, list[i]);
    for (size_t i = 0; i < n; ++i)
      if (!nodes[root].covered.has(i)) root = add(root, i);
    if (used != 2 * n - 1) return invalid("incomplete witness layout");
    for (size_t i = 0; i < n; ++i) {
      if (color[i] >= unit(i).count) return invalid("missing witness response");
      const auto r = unit(i).begin + color[i];
      nodes[i].cost = b.rows[r].score;
      if (!work.take(sites)) return false;
      __builtin_memcpy(inner(i), raw(r), sites);
    }
    for (size_t i = n; i < used; ++i) {
      auto& v = nodes[i];
      if (!work.take(sites + b.excluded.size())) return false;
      const auto left = nodes[v.left].covered, right = nodes[v.right].covered;
      if ((left.bits[0] & right.bits[0]) || (left.bits[1] & right.bits[1]) || blocked(v.covered))
        return invalid("overlapping or banned witness split");
      v.cost = nodes[v.left].cost + nodes[v.right].cost + join(inner(v.left), inner(v.right), inner(i));
    }
    if (!work.take(2 * sites)) return false;
    __builtin_memcpy(outer(root), raw(exterior), sites);
    nodes[root].outside = b.rows[exterior].score;
    const auto score = nodes[root].cost + nodes[root].outside + join(inner(root), outer(root), nullptr);
    if (score < e.ceiling) return invalid("baseline score below certified minimum");
    for (size_t i = used; i-- > n;) {
      const auto& v = nodes[i];
      if (!work.take(2 * sites)) return false;
      for (size_t j = 0; j < 2; ++j) {
        const auto x = j ? v.left : v.right, y = j ? v.right : v.left;
        nodes[x].outside = v.outside + nodes[y].cost + join(outer(i), inner(y), outer(x));
      }
    }
    size_t contexts{}, scores{};
    for (size_t j = 0; j < n; ++j) {
      const auto& u = unit(j);
      if (u.count < 2) continue;
      ++contexts;
      for (size_t i = 0; i < u.count; ++i) {
        if (!work.take(sites)) return false;
        const auto r = u.begin + i;
        const auto value = nodes[j].outside + b.rows[r].score + join(outer(j), raw(r), nullptr);
        if (value < e.ceiling || (color[j] == i && value != score))
          return invalid("inconsistent witness sweep");
        prices[mode * b.outer + r] = value;
        const auto s = out.scores;
        if (!start(s) || !e.number(s, mode) || !e.number(s, j) || !e.number(s, i) || !e.number(s, value) ||
            !s.write("\n"))
          return false;
        ++scores;
      }
    }
    const auto s = out.baselines;
    return start(s) && e.number(s, mode) && e.number(s, n) && e.number(s, exterior - b.outer) &&
           e.number(s, score) && e.number(s, contexts) && e.number(s, scores) && s.write("\n");
  }

  bool sweep() noexcept {
    if (b.box != 107 || (n != 88 && n != 87) || b.t.tips != 195 || sites != 1180 || e.ceiling != 493)
      return invalid("shared baselines expect the d2 107 panel");
    exterior = b.outer;
    while (exterior < b.rows.size() && !b.kept[exterior]) ++exterior;
    if (exterior == b.rows.size() || !work.take(4 * n * sites + 2 * b.outer) ||
        !states.resize(4 * n * sites, err) || !prices.resize(2 * b.outer, err) || !layout(0) || !layout(1))
      return false;
    ++out.branches;
    for (size_t j = 0; j < n; ++j) {
      const auto& u = unit(j);
      if (u.count < 2) continue;
      bool either{}, first{}, second{};
      for (size_t i = u.begin; i < u.begin + u.count; ++i)
        for (size_t k = i + 1; k < u.begin + u.count; ++k) {
          if (!work.take(sites * 16)) return false;
          const auto x = int64_t(prices[i]) - int64_t(prices[k]);
          const auto y = int64_t(prices[b.outer + i]) - int64_t(prices[b.outer + k]);
          const auto sum = x + y, sq = x * x + y * y;
          const bool same = b.representative[i] == b.representative[k];
          if (same != (sq == 0)) return invalid("baseline did not reproduce price quotient");
          // Four different rows have at most two possible integer prices
          // apiece relative to row zero. One fixed baseline cannot suffice.
          if (j == 11 - shift && (i == u.begin || i >= u.begin + 2) && k >= u.begin + 2 && k <= u.begin + 4) {
            const auto v = b.cache.entries[u.view];
            const auto& ch = b.cache.charts[v.chart];
            int64_t lo = int64_t(b.rows[i].score) - int64_t(b.rows[k].score), hi = lo;
            for (size_t h = 0; h < ch.variable; ++h) {
              const auto s = b.cache.columns[ch.columns + h];
              int l = 1, r = -1;
              for (unsigned bits = b.cache.domains[v.domains + h]; bits; bits &= bits - 1) {
                const auto p = branch::penalty(b.at(i, s), b.at(k, s), __builtin_ctz(bits));
                if (p < l) l = p;
                if (p > r) r = p;
              }
              lo += l;
              hi += r;
            }
            if (same || lo < -1 || hi > 1) return invalid("missing one-baseline impossibility");
          }
          ++out.tests;
          out.equal += same;
          out.separated += !same;
          out.cancellations += sum == 0 && sq > 0;
          either |= sq != 0;
          first |= x && !y;
          second |= y && !x;
          const auto s = out.moments;
          if (!start(s) || !s.write("\tbaseline") || !e.number(s, j) || !e.number(s, i - u.begin) ||
              !e.number(s, k - u.begin) || !signed_field(s, sum) || !e.number(s, uint64_t(sq)) ||
              !s.write("\t-\t-\t-\t-\t-\t-\n"))
            return false;
        }
      out.retained += either + (first && second);
    }
    return unit(11 - shift).count >= 5 || invalid("missing four witness classes");
  }

  using mask = __uint128_t;
  buffer<mask> source{mem, true};
  bool hierarchy() noexcept {
    auto& g = e.job.source;
    buffer<uint64_t> tips{mem, true};
    buffer<mask> sets{mem, true};
    buffer<size_t> sizes{mem, true};
    const auto count = g.nodes.size();
    if (!topology_intake::collect_leaves(g, true, tips, work, err) || !work.take(2 * count + tips.size()) ||
        !sets.resize(count, err) || !sizes.resize(count, err) || !source.reserve(count, err))
      return false;
    if (tips.size() != b.t.tips) return invalid("wrong witness leaf count");
    size_t weights[88]{};
    for (size_t j = 0; j < n; ++j) {
      const auto id = b.child(j);
      if (!work.take(tips.size() + b.words)) return false;
      weights[j] = id < b.t.tips ? 1 : b.pop(b.mask(id));
      for (size_t i = 0; i < tips.size(); ++i)
        if (id < b.t.tips ? id == i : ((b.mask(id)[i / 64] >> (i % 64)) & 1)) sets[tips[i]] = mask{1} << j;
    }
    // Project only complete junction units, never the truncated image of
    // an ancestor or of a clade crossing a child boundary.
    for (size_t i = count; i-- > 0;) {
      const auto v = g.topological[i];
      const auto& node = g.nodes[v];
      if (!work.take(n + node.outgoing_count + 1)) return false;
      if (!node.outgoing_count) sizes[v] = 1;
      for (size_t j = 0; j < node.outgoing_count; ++j) {
        const auto child = g.edges[g.outgoing[node.outgoing_begin + j]].child;
        sets[v] |= sets[child];
        sizes[v] += sizes[child];
      }
      const auto m = sets[v];
      if (!m || !(m & (m - 1))) continue;
      size_t size{};
      for (size_t j = 0; j < n; ++j)
        if ((m >> j) & 1) size += weights[j];
      if (size != sizes[v]) continue;
      if (!work.take(source.size()) || !source.push(m, err)) return false;
      for (size_t j = source.size() - 1; j && source[j - 1] > m; --j) {
        source[j] = source[j - 1];
        source[j - 1] = m;
      }
    }
    return (!source.empty() && source[source.size() - 1] == (mask{1} << n) - 1) ||
           invalid("missing witness junction");
  }
  bool charts() noexcept;
  size_t loss[88]{};
  byte_sink coarsened{}, directed{}, decisions{};
  struct overlap {
    natural earlier{}, current{};
  };
  buffer<overlap> accepted{mem, true};
  buffer<mask> earlier{mem, true};
  byte_sink combined{};
  bool expand() noexcept;
};

// A price key is defined on a particular named subset. Only root letters
// present in its complement can ever agree across the stem. Move a forced
// mismatch into the score. Retain one genuine representative, not the
// clipped key, for further joins. Thus two siblings can be substituted in
// sequence without changing one another's allowed palettes.
struct response_chart {
  witness_job& w;
  bool legal, release;
  const char* domain;
  unsigned policy{};
  unsigned cap{10};
  bool crossing{};
  using mask = witness_job::mask;
  struct cell {
    size_t start{}, count{};
  };
  struct state {
    uint64_t raw{}, price{}, hash{};
    size_t link{}, contexts{};
    natural count{};
  };
  struct split {
    uint32_t x{}, y{}, next{};
  };
  struct message {
    natural count{};
    size_t next{};
  };
  struct moment {
    natural contexts{}, sum{}, square{};
  };

  branch& b{w.b};
  priced_extension& e{w.e};
  memory_budget& mem{w.mem};
  topology_bound_meter& work{w.work};
  error& err{w.err};
  const size_t n{w.n};
  const mask full{(mask{1} << n) - 1};
  family_math math{mem, work, e.job.opts.max_limbs, 0, err};
  buffer<mask> required{mem, true};
  buffer<uint64_t> inputs{mem, true}, vocab{mem, true}, raw{mem, true}, keys{mem, true}, incoming{mem, true};
  buffer<uint64_t> probe{mem, true}, key{mem, true}, allowed{mem, true}, labels{mem, true};
  buffer<state> nodes{mem, true};
  buffer<split> links{mem, true};
  buffer<message> messages{mem, true};
  buffer<cell> cells{mem, true}, complete{mem, true};
  buffer<mask> subsets{mem, true};
  buffer<size_t> mapping{mem, true};
  buffer<moment> moments{mem, true};
  size_t width{}, max_degree{}, peak{}, volume{}, joins{}, terminal{}, offset[88]{};
  uint64_t optimum{UINT64_MAX};
  static constexpr uint64_t one = 0x1111111111111111ULL;
  bool invalid(const char* msg) noexcept { return w.invalid(msg); }
  static uint64_t empty(uint64_t a) noexcept { return ~(a | (a >> 1) | (a >> 2) | (a >> 3)) & one; }
  static uint64_t merge(uint64_t x, uint64_t y) noexcept {
    const auto common = x & y;
    return common | ((x | y) & (15 * empty(common)));
  }
  static int pop(mask x) noexcept {
    return __builtin_popcountll(uint64_t(x)) + __builtin_popcountll(uint64_t(x >> 64));
  }
  static size_t first(mask x) noexcept {
    return uint64_t(x) ? size_t(__builtin_ctzll(uint64_t(x)))
                       : 64 + size_t(__builtin_ctzll(uint64_t(x >> 64)));
  }
  bool banned(mask x) const noexcept { return legal && w.blocked(slots{{uint64_t(x), uint64_t(x >> 64)}}); }
  bool digits(byte_sink sink, natural v) noexcept {
    buffer<char> d{mem, true};
    return math.decimal(v, d) && sink.write("\t") && sink.write({d.data(), d.size()});
  }
  template <class T>
  bool reserve(buffer<T>& a, size_t k) noexcept {
    if (k > SIZE_MAX - a.size()) return invalid("response table overflow");
    if (k + a.size() <= a.capacity()) return true;
    return work.take(a.size()) && a.reserve(2 * (k + a.size()), err);
  }
  bool enough(buffer<uint64_t>& x, const uint64_t* values) noexcept {
    if (!reserve(x, width) || !work.take(width)) return false;
    const auto old = x.size();
    if (!x.resize(old + width, err)) return false;
    __builtin_memcpy(x.data() + old, values, width * sizeof(uint64_t));
    return true;
  }
  // Keep the address order fixed. Only the order of attempted removals
  // changes. The loss of a cut is the number of directed disagreements
  // contained in it on the earlier relaxed optimum chart.
  bool select() noexcept {
    if (w.source.size() > 88) return invalid("too many source clades");
    size_t costs[88]{}, order[88]{};
    bool include[88]{};
    const auto len = w.source.size();
    if (!work.take(8 * len * len + len * n)) return false;
    for (size_t i = 0; i < len; ++i)
      for (size_t j = 0; j < n; ++j)
        if ((w.source[i] >> j) & 1) costs[i] += w.loss[j];
    for (unsigned arm = 1; arm <= 2; ++arm) {
      if (!(arm & policy)) continue;
      bool live[88]{};
      for (size_t i = 0; i < len; ++i) {
        order[i] = i;
        live[i] = !banned(w.source[i]);
        if (arm == 2)
          for (size_t k = i; k && costs[order[k - 1]] < costs[i]; --k) {
            order[k] = order[k - 1];
            order[k - 1] = i;
          }
      }
      for (size_t z = 0; z < len; ++z) {
        const auto i = order[z];
        if (!live[i] || i + 1 == len) continue;
        const auto child = w.source[i];
        size_t k = i + 1;
        while (!live[k] || (child & w.source[k]) != child) ++k;
        auto rest = w.source[k];
        size_t count{};
        for (size_t h = k; h-- > 0;)
          if (h != i && live[h] && (rest & w.source[h]) == w.source[h]) {
            ++count;
            rest ^= w.source[h];
          }
        live[i] = count + pop(rest) > cap;
      }
      for (size_t i = 0; i < len; ++i) include[i] |= live[i];
    }
    if (crossing) {
      if (!work.take(len * (1 + w.earlier.size()))) return false;
      for (size_t i = 0; i < len; ++i) {
        for (auto v : w.earlier) include[i] |= w.source[i] == v;
        if (include[i] && !b.push(required, w.source[i])) return false;
      }
      return true;
    }
    const auto s = w.decisions;
    for (size_t i = 0; i < len; ++i) {
      auto x = w.source[i];
      if (!s.write(domain) || !e.number(s, i) || !e.number(s, uint64_t(x >> 64)) ||
          !e.number(s, uint64_t(x)) || !e.number(s, costs[i]) || !e.number(s, include[i]) || !s.write("\n") ||
          (include[i] && !b.push(required, x)))
        return false;
    }
    return true;
  }
  bool prepare() noexcept {
    if (!work.take(w.source.size() * (1 + b.excluded.size()))) return false;
    if (policy) {
      if (!select()) return false;
    } else {
      for (auto x : w.source)
        if (!banned(x) && !b.push(required, x)) return false;
    }
    // Remove source requirements in ascending address order whenever
    // splitting their children at their parent still costs at most 2^10 cells.
    if (release) {
      for (size_t j = 0; j + 1 < required.size();) {
        const auto m = required[j];
        size_t k = j + 1;
        while ((required[k] & m) != m) ++k;
        if (!work.take(3 * required.size())) return false;
        mask rest = required[k];
        size_t degree{};
        for (size_t h = k; h-- > 0;)
          if (h != j && (required[h] & rest) == required[h]) {
            ++degree;
            rest ^= required[h];
          }
        if (degree + pop(rest) > 10) {
          ++j;
          continue;
        }
        for (size_t h = j + 1; h < required.size(); ++h) required[h - 1] = required[h];
        if (!required.resize(required.size() - 1, err)) return false;
      }
    }
    buffer<size_t> sites{mem, true};
    for (size_t s = 0; s < b.sites; ++s) {
      if (!work.take(b.rows.size())) return false;
      bool diff{};
      const auto x = b.at(w.exterior, s);
      for (size_t i = 0; i < n; ++i) {
        const auto u = w.unit(i);
        for (size_t j = u.begin; j < u.begin + u.count; ++j) diff |= b.at(j, s) != x;
      }
      for (size_t j = b.outer; j < b.rows.size(); ++j)
        if (b.kept[j]) diff |= b.at(j, s) != x;
      if (diff && !b.push(sites, s)) return false;
    }
    width = (sites.size() + 15) / 16;
    if (!width || !work.take(width * (b.rows.size() * 17 + 3 * n + 7)) ||
        !inputs.resize(b.rows.size() * width, err) || !vocab.resize((n + 1) * width, err) ||
        !probe.resize(width, err) || !key.resize(width, err) || !allowed.resize(width, err) ||
        !mapping.resize(b.outer, err) || !complete.resize(required.size() + n, err) ||
        !cells.resize(size_t{1} << cap, err) || !subsets.resize(size_t{1} << cap, err))
      return false;
    for (size_t i = 0; i < b.rows.size(); ++i)
      for (size_t k = 0; k < width * 16; ++k)
        inputs[i * width + k / 16] |= uint64_t(k < sites.size() ? b.at(i, sites[k]) : 1) << (4 * (k % 16));
    for (size_t i = 0; i <= n; ++i) {
      const size_t a = i < n ? w.unit(i).begin : b.outer;
      const size_t z = i < n ? a + w.unit(i).count : b.rows.size();
      if (!work.take((z - a) * width)) return false;
      for (size_t r = a; r < z; ++r)
        if (i < n || b.kept[r])
          for (size_t k = 0; k < width; ++k) vocab[i * width + k] |= inputs[r * width + k];
    }
    size_t m{};
    for (size_t i = 0; i < n; ++i) {
      const auto u = w.unit(i);
      offset[i] = m;
      if (u.count > 32) return invalid("too many directed price comparisons");
      m += u.count * u.count;
    }
    return work.take(m) && moments.resize(m, err);
  }

  // If a cheaper row can lose at most one unit per coordinate on
  // which the expensive row offers an extra letter, every strict residual loss
  // is unavoidable. Compact only after this subset's insertions finish.
  bool prune(cell& c) noexcept {
    if (c.count < 2) return true;
    uint64_t cheapest = UINT64_MAX;
    if (!work.take(c.count * 2)) return false;
    for (size_t i = c.start; i < nodes.size(); ++i)
      if (nodes[i].price < cheapest) cheapest = nodes[i].price;
    buffer<uint8_t> dead{mem, true};
    if (!dead.resize(c.count, err)) return false;
    for (size_t i = c.start; i < nodes.size(); ++i) {
      if (nodes[i].price == cheapest) continue;
      if (!work.take(c.count)) return false;
      for (size_t j = c.start; j < nodes.size(); ++j) {
        if (nodes[j].price != cheapest) continue;
        if (!work.take(width)) return false;
        uint64_t gain = cheapest;
        for (size_t k = 0; k < width && gain < nodes[i].price; ++k)
          gain += __builtin_popcountll(one ^ empty(keys[i * width + k] & ~keys[j * width + k]));
        if (gain < nodes[i].price) {
          dead[i - c.start] = 1;
          break;
        }
      }
    }
    size_t dest = c.start;
    for (size_t i = c.start; i < nodes.size(); ++i) {
      if (dead[i - c.start]) continue;
      if (dest < i) {
        if (!work.take(2 * width)) return false;
        nodes[dest] = nodes[i];
        for (size_t k = 0; k < width; ++k) {
          keys[dest * width + k] = keys[i * width + k];
          raw[dest * width + k] = raw[i * width + k];
        }
      }
      ++dest;
    }
    c.count = dest - c.start;
    return nodes.resize(dest, err) && keys.resize(dest * width, err) && raw.resize(dest * width, err);
  }

  bool palette(mask m) noexcept {
    if (!work.take(width * (1 + n - pop(m)))) return false;
    for (size_t i = 0; i < width; ++i) allowed[i] = vocab[n * width + i];
    for (auto bits = full ^ m; bits; bits &= bits - 1) {
      const auto j = first(bits);
      for (size_t i = 0; i < width; ++i) allowed[i] |= vocab[j * width + i];
    }
    return true;
  }
  // Leaf calls use x as a global response ID. Internal calls use two
  // strictly smaller chart states. Tied binary productions are disjoint.
  bool insert(cell& dst, size_t x, size_t y = SIZE_MAX) noexcept {
    const bool leaf = y == SIZE_MAX;
    joins += !leaf;
    if (!work.take(2 * width + dst.count + 1)) return false;
    uint64_t cost = leaf ? b.rows[x].score : nodes[x].raw + nodes[y].raw;
    uint64_t constant{}, hash{};
    for (size_t j = 0; j < width; ++j) {
      if (leaf)
        probe[j] = inputs[x * width + j];
      else {
        const auto r = raw[x * width + j], s = raw[y * width + j], common = r & s, miss = empty(common);
        probe[j] = common | ((r | s) & (15 * miss));
        cost += __builtin_popcountll(miss);
      }
      const auto v = allowed[j] & probe[j], none = empty(v);
      key[j] = v | (allowed[j] & (15 * none));
      constant += __builtin_popcountll(none);
      hash = hash * 0x9e3779b97f4a7c15ULL + key[j];
    }
    const auto price = cost + constant;
    size_t id = dst.start;
    for (; id < nodes.size(); ++id) {
      if (nodes[id].hash != hash) continue;
      if (!work.take(width)) return false;
      if (!__builtin_memcmp(key.data(), keys.data() + id * width, width * sizeof(uint64_t))) break;
    }
    if (id == nodes.size()) {
      if (!enough(raw, probe.data()) || !enough(keys, key.data()) || !b.push(nodes, state{cost, price, hash}))
        return false;
      ++dst.count;
      if (dst.count > peak) peak = dst.count;
    }
    auto& target = nodes[id];
    if (leaf) mapping[x] = id;
    if (price > target.price) return true;
    if (price < target.price) {
      target = state{cost, price, hash};
      if (!work.take(width)) return false;
      __builtin_memcpy(raw.data() + id * width, probe.data(), width * sizeof(uint64_t));
    }
    if (leaf) {
      natural ways{};
      return math.literal(b.rows[x].ways, ways) && math.add(ways, target.count, target.count);
    }
    if (nodes.size() >= UINT32_MAX || links.size() >= UINT32_MAX) return invalid("chart link overflow");
    if (!b.push(links, split{uint32_t(x), uint32_t(y), uint32_t(target.link)})) return false;
    target.link = links.size();
    return true;
  }

  bool build() noexcept {
    for (size_t i = 0; i < n; ++i) {
      auto& c = complete[i];
      c.start = nodes.size();
      if (!palette(mask{1} << i)) return false;
      const auto u = w.unit(i);
      for (size_t r = u.begin; r < u.begin + u.count; ++r)
        if (!insert(c, r)) return false;
    }
    terminal = nodes.size();
    for (size_t r = 0; r < required.size(); ++r) {
      if (!work.take(2 * r + n)) return false;
      mask rest = required[r];
      size_t children[14]{}, k{};
      for (size_t j = r; j-- > 0;)
        if ((required[j] & rest) == required[j]) {
          if (k == cap) return invalid("source junction exceeds arity cap");
          children[k++] = n + j;
          rest ^= required[j];
        }
      for (; rest; rest &= rest - 1) {
        if (k == cap) return invalid("source junction exceeds arity cap");
        children[k++] = first(rest);
      }
      if (k < 2) return invalid("invalid witness hierarchy");
      if (k > max_degree) max_degree = k;
      const auto limit = size_t{1} << k;
      if (!work.take(limit * (1 + b.excluded.size()))) return false;
      volume += limit;
      for (size_t s = 1; s < limit; ++s) {
        const auto child = children[__builtin_ctzll(s)], other = s & (s - 1);
        const auto q = child < n ? mask{1} << child : required[child - n];
        subsets[s] = q | subsets[other];
        if (!other) {
          cells[s] = complete[child];
          continue;
        }
        auto& current = cells[s];
        current = {nodes.size(), 0};
        if (banned(subsets[s])) continue;
        if (!palette(subsets[s])) return false;
        for (size_t x = (s - 1) & s; x > s - x; x = (x - 1) & s) {
          const auto left = cells[x], right = cells[s - x];
          if (!work.take()) return false;
          for (size_t i = left.start; i < left.start + left.count; ++i)
            for (size_t j = right.start; j < right.start + right.count; ++j)
              if (!insert(current, i, j)) return false;
        }
        if (policy && !crossing && !prune(current)) return false;
      }
      complete[n + r] = cells[limit - 1];
    }
    // Compute counts only on retained productions.
    for (size_t i = terminal; i < nodes.size(); ++i) {
      auto& v = nodes[i];
      const auto mark = math.checkpoint();
      for (size_t j = v.link; j;) {
        const auto l = links[j - 1];
        j = l.next;
        natural ways{};
        if (!math.mul(nodes[l.x].count, nodes[l.y].count, ways) || !math.add(v.count, ways, v.count))
          return false;
      }
      if (!math.retain(mark, v.count)) return false;
    }
    return true;
  }

  uint64_t score(size_t id, size_t ext) const noexcept {
    auto price = nodes[id].raw + b.rows[ext].score;
    for (size_t k = 0; k < width; ++k)
      price += __builtin_popcountll(empty(raw[id * width + k] & inputs[ext * width + k]));
    return price;
  }
  // Preserve only coordinates that can distinguish raw leaves below this
  // state. Outside substitutions use the same sibling production at all
  // sites. Each retained message has an exact number of named contexts.
  bool send(size_t target, const uint64_t* value, natural ways) noexcept {
    const auto* a = labels.data() + target * width;
    if (!work.take(2 * width)) return false;
    bool live{};
    for (size_t k = 0; k < width; ++k) {
      key[k] = value[k] & a[k];
      live |= bool(a[k]);
    }
    if (!live) return true;
    auto& dest = nodes[target];
    for (size_t i = dest.contexts; i;) {
      auto& v = messages[i - 1];
      if (!work.take(width + 1)) return false;
      if (!__builtin_memcmp(incoming.data() + (i - 1) * width, key.data(), width * sizeof(uint64_t)))
        return math.add(v.count, ways, v.count);
      i = v.next;
    }
    if (!enough(incoming, key.data()) || !b.push(messages, message{ways, dest.contexts})) return false;
    dest.contexts = messages.size();
    return true;
  }
  bool outside() noexcept {
    if (!work.take(nodes.size() * width) || !labels.resize(nodes.size() * width, err)) return false;
    for (size_t i = 0; i < n; ++i) {
      const auto u = w.unit(i);
      for (size_t h = 0; h < complete[i].count; ++h)
        for (size_t r = u.begin + 1; r < u.begin + u.count; ++r) {
          if (!work.take(width)) return false;
          for (size_t k = 0; k < width; ++k) {
            const auto v = inputs[u.begin * width + k] ^ inputs[r * width + k];
            labels[(complete[i].start + h) * width + k] |= 15 * (one ^ empty(v));
          }
        }
    }
    for (size_t i = terminal; i < nodes.size(); ++i) {
      const auto l = links[nodes[i].link - 1];
      for (size_t k = 0; k < width; ++k)
        labels[i * width + k] = labels[l.x * width + k] | labels[l.y * width + k];
    }
    const auto root = complete[complete.size() - 1];
    if (!root.count) return invalid("empty restricted chart");
    for (size_t r = b.outer; r < b.rows.size(); ++r)
      if (b.kept[r]) {
        if (!work.take(width * root.count)) return false;
        for (size_t i = root.start; i < root.start + root.count; ++i) {
          const auto p = score(i, r);
          if (p < optimum) optimum = p;
        }
      }
    if (optimum < e.ceiling) return invalid("chart below certified minimum");
    for (size_t r = b.outer; r < b.rows.size(); ++r)
      if (b.kept[r]) {
        natural ways{};
        if (!work.take(width * root.count) || !math.literal(b.rows[r].ways, ways)) return false;
        for (size_t i = root.start; i < root.start + root.count; ++i)
          if (score(i, r) == optimum && !send(i, inputs.data() + r * width, ways)) return false;
      }
    for (size_t i = nodes.size(); i-- > terminal;) {
      for (size_t p = nodes[i].contexts; p; p = messages[p - 1].next) {
        for (size_t j = nodes[i].link; j;) {
          const auto l = links[j - 1];
          j = l.next;
          for (size_t dir = 0; dir < 2; ++dir) {
            const auto x = dir ? l.x : l.y, y = dir ? l.y : l.x;
            if (!work.take(width)) return false;
            for (size_t k = 0; k < width; ++k)
              probe[k] = merge(incoming[(p - 1) * width + k], raw[y * width + k]);
            natural v{};
            if (!math.mul(messages[p - 1].count, nodes[y].count, v) || !send(x, probe.data(), v))
              return false;
          }
        }
      }
    }
    return true;
  }
  bool report() noexcept {
    const auto root = complete[complete.size() - 1];
    if (e.job.opts.spectrum && release && !legal)
      for (auto m : required)
        if (!b.push(w.earlier, m)) return false;
    natural total{};
    for (size_t r = b.outer; r < b.rows.size(); ++r)
      if (b.kept[r]) {
        natural count{};
        uint64_t price = UINT64_MAX;
        if (!work.take(2 * width * root.count)) return false;
        for (size_t i = root.start; i < root.start + root.count; ++i) {
          const auto z = score(i, r);
          if (z < price) {
            count = {};
            price = z;
          }
          if (z == price && !math.add(count, nodes[i].count, count)) return false;
        }
        natural ways{};
        if (!math.literal(b.rows[r].ways, ways) || !math.mul(count, ways, count)) return false;
        if (e.job.opts.spectrum && !legal && (release || policy == 3)) {
          if (price < e.ceiling) return invalid("union needs a tight score ceiling");
          auto& record = w.accepted[r - b.outer];
          natural hits{};
          if (price == e.ceiling && !b.math.import_count(math, count, hits)) return false;
          if (crossing) {
            natural distinct{};
            int ca{}, cb{};
            if (!b.math.compare(hits, record.earlier, ca) || !b.math.compare(hits, record.current, cb))
              return false;
            if (ca > 0 || cb > 0) return invalid("intersection exceeds a parent language");
            auto s = w.combined;
            if (!b.math.sub(record.earlier, hits, distinct) ||
                !b.math.add(distinct, record.current, distinct) ||
                !write_uint(s, b.box) || !e.number(s, r - b.outer) || !e.number(s, required.size()) ||
                !e.number(s, joins) || !e.number(s, e.ceiling) || !e.digits(s, record.earlier) ||
                !e.digits(s, record.current) || !e.digits(s, hits) || !e.digits(s, distinct) ||
                !s.write("\n"))
              return false;
            continue;
          }
          (release ? record.earlier : record.current) = hits;
        }
        if (price == optimum && !math.add(total, count, total)) return false;
        auto s = policy ? w.coarsened : w.out.exteriors;
        if (!s.write(domain) || !e.number(s, r - b.outer) || !e.number(s, required.size()) ||
            !e.number(s, legal ? b.excluded.size() : 0) || !e.number(s, max_degree) || !e.number(s, volume) ||
            !e.number(s, nodes.size()) || !e.number(s, peak) || !e.number(s, joins) ||
            !e.number(s, links.size()) || !e.number(s, messages.size()) || !e.number(s, price) ||
            !digits(s, count) || !s.write("\n"))
          return false;
      }
    if (crossing) return true;
    for (size_t j = 0; j < n; ++j) {
      const auto u = w.unit(j);
      if (u.count < 2) continue;
      auto entry = [&](size_t x, size_t y) noexcept -> moment& {
        return moments[offset[j] + x * u.count + y];
      };
      natural recovered{};
      for (size_t i = 0; i < u.count; ++i) {
        const auto r = u.begin + i;
        const auto id = mapping[r];
        for (size_t k = nodes[id].contexts; k; k = messages[k - 1].next) {
          const auto* ext = incoming.data() + (k - 1) * width;
          const auto delta = [&](size_t q) noexcept {
            int64_t d = int64_t(b.rows[q].score) - int64_t(nodes[id].raw);
            for (size_t h = 0; h < width; ++h)
              d += __builtin_popcountll(empty(ext[h] & inputs[q * width + h])) -
                   __builtin_popcountll(empty(ext[h] & raw[id * width + h]));
            return d;
          };
          if (!work.take(width * (1 + u.count))) return false;
          const auto base = delta(r);
          if (base < 0) return invalid("lower-scoring retained response");
          if (base) continue;
          const auto count = messages[k - 1].count;
          auto& hits = entry(i, i).contexts;
          if (!math.add(hits, count, hits)) return false;
          for (size_t y = 0; y < u.count; ++y)
            if (i != y) {
              const auto v = delta(u.begin + y);
              if (v < 0) return invalid("negative directed witness loss");
              if (!v) continue;
              natural a{}, z{};
              auto& m = entry(i, y);
              if (!math.literal(uint64_t(v), a) || !math.mul(count, a, z) || !math.add(m.sum, z, m.sum) ||
                  !math.mul(z, a, z) || !math.add(m.square, z, m.square))
                return false;
            }
        }
        natural ways{};
        if (!math.literal(b.rows[r].ways, ways) || !math.mul(entry(i, i).contexts, ways, ways) ||
            !math.add(recovered, ways, recovered))
          return false;
      }
      int cmp{};
      if (!math.compare(recovered, total, cmp)) return false;
      if (cmp) return invalid("directed contexts lost named multiplicity");
      for (size_t i = 0; i < u.count; ++i)
        for (size_t k = i + 1; k < u.count; ++k) {
          if (!policy && release && !legal && (entry(i, k).sum.count || entry(k, i).sum.count)) ++w.loss[j];
          auto s = policy ? w.directed : w.out.moments;
          if (!w.start(s) || !s.write("\t") || !s.write(domain) || !e.number(s, j) || !e.number(s, i) ||
              !e.number(s, k) || !s.write("\t-\t-") || !digits(s, entry(i, i).contexts) ||
              !digits(s, entry(i, k).sum) || !digits(s, entry(i, k).square) ||
              !digits(s, entry(k, k).contexts) || !digits(s, entry(k, i).sum) ||
              !digits(s, entry(k, i).square) || !s.write("\n"))
            return false;
        }
    }
    if (!policy) ++w.out.charts;
    return true;
  }
};

bool witness_job::charts() noexcept {
  if (e.job.opts.spectrum &&
      (!work.take(b.rows.size() - b.outer) || !accepted.resize(b.rows.size() - b.outer, err)))
    return false;
  for (size_t m = 0; m < 4; ++m) {
    const char* names[] = {"source", "repair", "relaxed", "released"};
    response_chart chart{*this, bool(m & 1), bool(m & 2), names[m]};
    if (!chart.prepare() || !chart.build() || !chart.outside() || !chart.report()) return false;
  }
  if (e.job.opts.coarsen && !expand()) return false;
  return !e.job.opts.spectrum || e.job.artifact("/spectrum-union.tsv", [&](byte_sink s) noexcept {
    combined = s;
    // Both families use the same terminals, exteriors and local menus.
    // Conjoin their requirements, without dominance pruning, to count
    // precisely their intersection at the certified score.
    response_chart chart{*this, false, false, "cross", 3, 12, true};
    return s.write("box\texterior\trequired\tjoins\tscore\tA16\tA17\tintersection\tunion\n") &&
           chart.prepare() && chart.build() && chart.report();
  });
}

bool witness_job::expand() noexcept {
  const auto solve = [&](byte_sink s) noexcept {
    decisions = s;
    if (!s.write("domain\tclade\thigh\tlow\tloss\tkept\n")) return false;
    const char* labels[] = {"address", "loss", "meet", "banned"};
    for (unsigned i = 0; i < 4; ++i) {
      response_chart chart{*this, i == 3, false, labels[i], i == 3 ? 2u : i + 1, 12};
      if (!chart.prepare() || !chart.build() || !chart.outside() || !chart.report()) return false;
    }
    return true;
  };
  const auto moments = [&](byte_sink s) noexcept {
    directed = s;
    return s.write(
               "box\tbranch\tdomain\tslot\tfirst\tsecond\tsigned\tsquare\tfirst_contexts\tloss_to_second\t"
               "square_to_second\tsecond_contexts\tloss_to_first\tsquare_to_first\n") &&
           e.job.artifact("/coarsen-requirements.tsv", solve);
  };
  return e.job.artifact("/coarsen-exteriors.tsv", [&](byte_sink s) noexcept {
    coarsened = s;
    return s.write(
               "domain\texterior\trequired\tbanned\tarity\tcells\tstates\tpeak\tjoins\tlinks\tcontexts\tscore\tcount\n") &&
           e.job.artifact("/coarsen-moments.tsv", moments);
  });
}

bool branch::probe() noexcept {
  witness_job job{*this};
  return job.sweep() && (parent || (job.hierarchy() && job.charts()));
}
