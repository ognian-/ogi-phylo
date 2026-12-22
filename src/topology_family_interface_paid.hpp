#pragma once

// d2 uses at most 256 tips, concrete four-letter columns and small
// enumerated projections. Ignore a large family altogether, never a
// subset of its spanning trees.
struct paid_projection {
  junction_cover& q;
  branch& b{q.b};
  priced_extension& e{b.e};
  memory_budget& mem{b.mem};
  topology_bound_meter& work{b.work};
  error& err{b.err};
  using mask = junction_cover::mask;
  struct named { uint64_t bits[4]{}; };
  struct block {
    size_t index{}, start{}, end{};
    uint64_t price{};
    bool tight{};
  };
  struct alternative {
    size_t start{}, end{};
    uint8_t score[31]{};
  };
  buffer<uint64_t> floors{mem, true}, extra{mem, true}, patterns{mem, true};
  buffer<block> blocks{mem, true};
  buffer<alternative> options{mem, true};
  buffer<named> cuts{mem, true}, required{mem, true}, common{mem, true};
  buffer<mask> projected{mem, true};
  uint64_t budget{};
  bool equal(const named& a, const named& c) const noexcept {
    return !__builtin_memcmp(a.bits, c.bits, sizeof(a.bits));
  }
  bool live(const named& x, bool& ok, bool& fresh) noexcept {
    ok = true;
    fresh = true;
    const auto yes = e.need(), no = e.avoid();
    for (size_t j = 0; j < yes.count; ++j) {
      uint64_t left{}, right{}, hit{};
      if (!work.take(b.words)) return false;
      for (size_t w = 0; w < b.words; ++w) {
        const auto v = yes.data[j * b.words + w];
        left |= x.bits[w] & ~v;
        right |= v & ~x.bits[w];
        hit |= x.bits[w] & v;
      }
      if (!left && !right) fresh = false;
      if (left && right && hit) { ok = false; return true; }
    }
    for (size_t j = 0; j < no.count; ++j) {
      if (!work.take(b.words)) return false;
      if (!__builtin_memcmp(x.bits, no.data + j * b.words, b.words * sizeof(uint64_t))) {
        ok = false;
        return true;
      }
    }
    return true;
  }
  bool enumerate(size_t index) noexcept {
    const auto row = e.price.rows.rows[index];
    if (!row.price || row.count < 2 || row.count > 31) return true;
    const auto n = b.t.tips;
    if (!work.take((n + 1) * (row.count + 1))) return false;
    for (auto& x : patterns) x = 0;
    uint64_t demand = row.rhs;
    for (size_t j = 0; j < row.count; ++j) {
      const auto term = e.price.rows.terms[row.first + j];
      if (term.coefficient != 1) return true;
      for (size_t k = 0; k < j; ++k)
        if (e.price.rows.terms[row.first + k].site == term.site) return true;
      demand += floors[term.site];
      const auto& col = e.input.columns[term.site];
      auto code = [](unsigned bits) noexcept { return uint64_t(__builtin_ctz(bits)); };
      if (!work.take(col.size)) return false;
      for (auto& x : patterns) x = (x << 2) | code(col.reference_mask);
      for (size_t k = 0; k < col.size; ++k) {
        const auto& d = col.deviations[k];
        patterns[d.leaf] ^= code(col.reference_mask) ^ code(d.mask);
      }
    }
    if (demand >= 32) return true;
    uint64_t labels[32]{};
    named tips[32]{};
    size_t vertices = 1;
    labels[0] = patterns[n];
    for (size_t j = 0; j < n; ++j) {
      if (!work.take(vertices)) return false;
      size_t k{};
      while (k < vertices && labels[k] != patterns[j]) ++k;
      if (k == vertices) {
        if (vertices == 32) return true;
        labels[vertices++] = patterns[j];
      }
      tips[k].bits[j / 64] |= uint64_t{1} << (j % 64);
    }
    if (vertices != demand + 1 || vertices < 2) return true;
    struct edge { size_t a{}, c{}, column{}; };
    edge list[63]{};
    size_t length{};
    if (!work.take(vertices * vertices)) return false;
    for (size_t i = 0; i < vertices; ++i)
      for (size_t j = 0; j < i; ++j) {
        const auto delta = labels[i] ^ labels[j];
        const auto bits = (delta | (delta >> 1)) & 0x5555555555555555ULL;
        if (bits & (bits - 1)) continue;
        if (length == 63) return true;
        list[length++] = {i, j, row.count - 1 - size_t(__builtin_ctzll(bits)) / 2};
      }
    if (length < demand) return b.push(blocks, block{index, options.size(), options.size(), row.price});
    uint64_t limit = 1;
    // Binomial symmetry keeps the intermediate counts monotone. Dense
    // projections can have very few omitted edges and a small final family.
    const size_t choose = demand < length - demand ? demand : length - demand;
    for (size_t k = 1; k <= choose; ++k) {
      limit = limit * (length + 1 - k) / k;
      if (limit > 5000) return true;
    }
    const size_t start = options.size();
    uint64_t subset = (uint64_t{1} << demand) - 1;
    for (uint64_t id = 0; id < limit; ++id) {
      if (!work.take(140 + 6 * vertices)) return false;
      uint64_t adjacent[32]{};
      alternative a{cuts.size()};
      for (auto z = subset; z; z &= z - 1) {
        const auto t = list[__builtin_ctzll(z)];
        adjacent[t.a] |= uint64_t{1} << t.c;
        adjacent[t.c] |= uint64_t{1} << t.a;
        ++a.score[t.column];
      }
      const auto bit = subset & -subset, next = subset + bit;
      subset = next + (((next ^ subset) / bit) >> 2);
      size_t seen[32]{}, parent[32]{}, count = 1;
      uint64_t used = 1;
      for (size_t k = 0; k < count; ++k)
        for (auto z = adjacent[seen[k]] & ~used; z; z &= z - 1) {
          const auto v = __builtin_ctzll(z);
          used |= uint64_t{1} << v;
          parent[v] = seen[k];
          seen[count++] = size_t(v);
        }
      if (count != vertices) continue;
      named groups[32]{};
      if (!work.take(8 * vertices + 128)) return false;
      for (size_t j = 0; j < vertices; ++j) groups[j] = tips[j];
      bool ok = true;
      for (size_t k = count; k-- > 1;) {
        const auto v = seen[k];
        const auto& x = groups[v];
        for (size_t w = 0; w < b.words; ++w) groups[parent[v]].bits[w] |= x.bits[w];
        const auto size = b.pop(x.bits);
        if (size < 2 || size == n) continue;
        bool fresh{};
        if (!live(x, ok, fresh)) return false;
        if (!ok) break;
        if (fresh && !b.push(cuts, x)) return false;
      }
      if (!ok) {
        if (!cuts.resize(a.start, err)) return false;
        continue;
      }
      a.end = cuts.size();
      if (!b.push(options, a)) return false;
    }
    return b.push(blocks, block{index, start, options.size(), row.price});
  }
  bool prepare() noexcept {
    const auto& price = e.price;
    const auto scaled = mask{e.ceiling} * price.base.denominator;
    if (b.words > 4 || !price.rows.ready || price.rows.sites != b.sites ||
        scaled < price.base.numerator || scaled > UINT64_MAX || price.residual.size() != b.sites)
      return b.invalid("unsupported d2 projection premises");
    budget = uint64_t(scaled) - price.base.numerator;
    state_projection probe{e};
    if (!work.take(b.words + 2 * b.sites + b.t.tips + 1) ||
        !probe.mask.resize(b.words, err) || !floors.resize(b.sites, err) ||
        !extra.resize(b.sites, err) || !patterns.resize(b.t.tips + 1, err))
      return false;
    for (size_t s = 0; s < b.sites; ++s) {
      const auto& col = e.input.columns[s];
      unsigned derived{};
      auto single = [](unsigned x) noexcept { return x && !(x & (x - 1)); };
      if (!single(col.reference_mask)) return b.invalid("ambiguous projection reference");
      if (!work.take(col.size)) return false;
      for (size_t j = 0; j < col.size; ++j) {
        const auto bits = col.deviations[j].mask;
        if (!single(bits) || bits == col.reference_mask) return b.invalid("ambiguous projection tips");
        derived |= bits;
      }
      floors[s] = size_t(__builtin_popcount(derived));
      if (!derived) continue;
      bool truth{};
      if (floors[s] == 1) {
        if (!probe.possible(derived, s+1, truth)) return false;
        extra[s] = !truth;
      } else {
        if (!probe.paid(s+1, truth)) return false;
        extra[s] = truth;
      }
    }
    if (!work.take(price.rows.rows.size())) return false;
    for (size_t i = 0; i < price.rows.rows.size(); ++i)
      if (!enumerate(i)) return false;
    return true;
  }
  bool feasible(const alternative& a, const slack_row& row) const noexcept {
    for (size_t i = 0; i < row.count; ++i) {
      const auto s = e.price.rows.terms[row.first + i].site;
      if (a.score[i] < floors[s] + extra[s]) return false;
    }
    return true;
  }
  bool test(compatible_stage& r) noexcept {
    const auto& price = e.price;
    uint64_t debit{};
    if (!slack_bound(price.rows, extra.data(), b.sites, work, debit, err) ||
        !work.take(b.sites)) return false;
    mask sum = debit;
    for (size_t i = 0; i < b.sites; ++i) sum += mask{price.residual[i]} * extra[i];
    for (auto& g : blocks) {
      const auto row = price.rows.rows[g.index];
      if (!work.take(row.count * (g.end - g.start + 1))) return false;
      g.tight = false;
      size_t lhs{};
      for (size_t k = 0; k < row.count; ++k) lhs += extra[price.rows.terms[row.first + k].site];
      if (lhs > row.rhs) continue;  // already paid in slack_bound
      for (size_t i = g.start; i < g.end; ++i)
        if (feasible(options[i], row)) { g.tight = true; break; }
      if (!g.tight) sum += g.price;
    }
    if (sum > UINT64_MAX) return b.invalid("projection debit overflow");
    r.debit = uint64_t(sum);
    r.budget = budget;
    r.graph = blocks.size();
    r.impossible = r.maximum < r.target || sum > budget;
    required.clear();
    projected.clear();
    if (r.impossible) return true;
    for (const auto& g : blocks) {
      if (!g.tight || g.price <= budget - r.debit) continue;
      ++r.firm;
      const auto row = price.rows.rows[g.index];
      bool first = true;
      common.clear();
      if (!work.take(row.count * (g.end - g.start))) return false;
      for (size_t i = g.start; i < g.end; ++i) {
        const auto a = options[i];
        if (!feasible(a, row)) continue;
        if (first) {
          for (size_t k = a.start; k < a.end; ++k)
            if (!b.push(common, cuts[k])) return false;
          first = false;
        } else {
          if (!work.take((1 + a.end - a.start) * common.size())) return false;
          size_t keep{};
          for (const auto& x : common) {
            bool yes{};
            for (size_t k = a.start; k < a.end; ++k) yes |= equal(x, cuts[k]);
            if (yes) common[keep++] = x;
          }
          if (!common.resize(keep, err)) return false;
        }
      }
      for (const auto& x : common) {
        if (!work.take(required.size() * b.words)) return false;
        bool found{};
        for (const auto& y : required) {
          uint64_t a{}, c{}, shared{};
          for (size_t w = 0; w < b.words; ++w) {
            a |= x.bits[w] & ~y.bits[w];
            c |= y.bits[w] & ~x.bits[w];
            shared |= x.bits[w] & y.bits[w];
          }
          found |= !a && !c;
          r.impossible |= a && c && shared;
        }
        if (!found && !b.push(required, x)) return false;
      }
    }
    r.cuts = required.size();
    for (const auto& x : required) {
      mask m{};
      if (!q.project(x.bits, m)) return false;
      if (m && (m & (m-1)) && !b.push(projected, m)) return false;
    }
    return true;
  }
};
