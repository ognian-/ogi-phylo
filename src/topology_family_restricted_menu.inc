// Fixed named menus only. For each clade and site retain the possible
// exterior Fitch sets, then compare price functions on that domain. A
// normalized row can have multiple raw responses among its tied products.
struct restricted_menu {
  expansion_pool& p;
  struct variable { size_t site; uint16_t exterior; };
  buffer<variable> track{p.memory, true};
  buffer<range> sites{p.memory, true};
  buffer<uint64_t> all{p.memory, true}, charges{p.memory, true};
  uint16_t disjoint[16]{};

  // Optional monotone menu update. A previous price quotient is unsafe
  // after enlarging its exterior test domain, even with no new children.
  struct change { bool added{}, inner{}, outer{}, refresh{}; };
  struct counters {
    uint64_t inner{}, outer{}, direct{}, outside_only{}, repriced{}, stable{}, work{};
  };
  buffer<uint16_t> inside_domain{p.memory, true}, outside_domain{p.memory, true};
  buffer<change> changed{p.memory, true};

  static unsigned base(const uint64_t* profile, size_t k) noexcept {
    return unsigned(profile[k / 16] >> (4 * (k % 16))) & 15;
  }
  static uint16_t bit(unsigned mask) noexcept { return uint16_t(1u << mask); }
  static bool single(unsigned d) noexcept { return !(d & (d - 1)); }

  // Propagate all alternatives at one site, before cost minimization or
  // dominance. A bit position in a domain names a nonempty four-base mask.
  bool extend(uint16_t* dst, const uint16_t* a, const uint16_t* b, bool* grew = nullptr) noexcept {
    if (!p.work.take(p.active)) return false;
    for (size_t s = 0; s < p.active; ++s) {
      const unsigned x = a[s], y = b[s];
      if (!x || !y) continue;
      if (x == y && single(x)) {
        if (grew && (x & ~dst[s])) *grew = true;
        dst[s] |= uint16_t(x);
        continue;
      }
      if ((!single(x) || !single(y)) &&
          !p.work.take(uint64_t(__builtin_popcount(x)) * __builtin_popcount(y))) return false;
      unsigned additions{};
      for (auto v = x; v; v &= v - 1) {
        const auto m = unsigned(__builtin_ctz(v));
        for (auto w = y; w; w &= w - 1) {
          const auto n = unsigned(__builtin_ctz(w));
          additions |= bit(m & n ? m & n : m | n);
        }
      }
      if (grew && (additions & ~dst[s])) *grew = true;
      dst[s] |= uint16_t(additions);
    }
    return true;
  }
  bool prepare(const buffer<uint64_t>& labels) noexcept {
    for (unsigned m = 1; m < 16; ++m)
      for (unsigned q = 1; q < 16; ++q) if (!(m & q)) disjoint[m] |= bit(q);
    const auto stride = p.active ? p.active : size_t{1};
    uint64_t space{}, width{};
    if (!checked_mul(p.clades.size(), stride, space) ||
        !checked_mul(p.clades.size(), p.width, width) || space > SIZE_MAX || width > SIZE_MAX)
      return p.invalid("restricted domain size overflow");
    buffer<uint16_t> inside{p.memory, true}, outside{p.memory, true};
    if (!p.resize(inside, space) || !p.resize(outside, space) || !p.resize(sites, p.clades.size()) ||
        !p.resize(charges, p.n) || !p.resize(all, width)) return false;
    const auto inner = [&](size_t i) noexcept { return inside.data() + i * stride; };
    const auto outer = [&](size_t i) noexcept { return outside.data() + i * stride; };
    for (size_t i = 0; i <= p.n; ++i) {
      if (!p.work.take(stride)) return false;
      auto* dst = i == p.n ? outer(p.root) : inner(i);
      for (size_t k = 0; k < p.active; ++k) dst[k] = bit(base(p.tip(i), k));
    }
    for (auto m : labels) {
      for (auto j = p.clades[m].head; j != nil; j = p.splits[j].next) {
        const auto r = p.splits[j];
        if (!p.work.take() || !extend(inner(m), inner(r.a), inner(r.b))) return false;
      }
    }
    for (size_t i = labels.size(); i--;) {
      const auto m = labels[i];
      for (auto j = p.clades[m].head; j != nil; j = p.splits[j].next) {
        const auto r = p.splits[j];
        if (!p.work.take() ||
            (r.a >= p.n && !extend(outer(r.a), outer(m), inner(r.b))) ||
            (r.b >= p.n && !extend(outer(r.b), outer(m), inner(r.a)))) return false;
      }
      if (!describe(m, outer(m), stride)) return false;
    }
    if (p.job.opts.update_menu) {
      inside_domain = static_cast<buffer<uint16_t>&&>(inside);
      outside_domain = static_cast<buffer<uint16_t>&&>(outside);
    }
    return true;
  }

  bool describe(size_t m, const uint16_t* domain, size_t stride) noexcept {
    if (!p.work.take(stride * 16)) return false;
    sites[m].begin = track.size();
    for (size_t k = 0; k < p.active; ++k) {
      const auto options = domain[k];
      unsigned u{};
      for (unsigned d = options; d; d &= d - 1) u |= unsigned(__builtin_ctz(d));
      all[m * p.width + k / 16] |= uint64_t(u) << (4 * (k % 16));
      if (!single(options) && !p.push(track, variable{k, options})) return false;
    }
    sites[m].end = track.size();
    return true;
  }

  template<class T>
  bool grow(buffer<T>& values, size_t size) noexcept {
    const auto copy = size > values.capacity() ? values.size() : 0;
    return p.work.take(size - values.size() + copy) && values.resize(size, p.err);
  }

  bool advance(const buffer<uint64_t>& labels, size_t previous, counters& counts) noexcept {
    const auto stride = p.active ? p.active : size_t{1};
    const auto old = sites.size(), n = p.clades.size();
    uint64_t space{}, width{};
    if (!checked_mul(n, stride, space) || !checked_mul(n, p.width, width) ||
        space > SIZE_MAX || width > SIZE_MAX) return p.invalid("updated domain size overflow");
    changed.clear();
    if (!p.resize(changed, n) || !grow(inside_domain, space) || !grow(outside_domain, space) ||
        !grow(all, width) || !grow(sites, n)) return false;
    const auto inner = [&](size_t i) noexcept { return inside_domain.data() + i * stride; };
    const auto outer = [&](size_t i) noexcept { return outside_domain.data() + i * stride; };
    // A site-mask fact has an acyclic justification. A new justification
    // starts at a new split or uses at least one newly derived input fact.
    for (auto m : labels) {
      auto& c = changed[m];
      if (!p.work.take()) return false;
      for (auto j = p.clades[m].head; j != nil; j = p.splits[j].next) {
        const auto r = p.splits[j];
        if (!p.work.take()) return false;
        c.added |= j >= previous;
        if ((j >= previous || changed[r.a].inner || changed[r.b].inner) &&
            !extend(inner(m), inner(r.a), inner(r.b), &c.inner)) return false;
      }
      counts.inner += c.inner;
      counts.direct += c.added;
    }
    for (size_t i = labels.size(); i--;) {
      const auto m = labels[i];
      if (!p.work.take()) return false;
      const auto grew = changed[m].outer;
      if ((grew || m >= old) && !describe(m, outer(m), stride)) return false;
      counts.outer += grew;
      counts.outside_only += grew && !changed[m].added && !changed[m].inner;
      for (auto j = p.clades[m].head; j != nil; j = p.splits[j].next) {
        const auto r = p.splits[j];
        if (!p.work.take() ||
            (r.a >= p.n && (grew || j >= previous || changed[r.b].inner) &&
             !extend(outer(r.a), outer(m), inner(r.b), &changed[r.a].outer)) ||
            (r.b >= p.n && (grew || j >= previous || changed[r.a].inner) &&
             !extend(outer(r.b), outer(m), inner(r.a), &changed[r.b].outer))) return false;
      }
    }
    return true;
  }

  // Every exterior pays one exactly when the mask misses its union.
  // Remove that common charge before comparing which alternatives pay.
  unsigned residual(const uint64_t* v, variable c) const noexcept {
    const auto bad = disjoint[base(v, c.site)] & c.exterior;
    return bad == c.exterior ? 0u : unsigned(bad);
  }
  bool key(size_t m, const uint64_t* v, uint64_t cost, uint64_t& normalized, uint64_t& hash) noexcept {
    const auto indices = sites[m];
    if (!p.work.take(p.width) || !p.work.take(2 * (indices.end - indices.begin))) return false;
    uint64_t added{};
    for (size_t w = 0; w < p.width; ++w) {
      auto q = all[m * p.width + w];
      // Padded nibbles and disconnected spans have no exterior.
      added += __builtin_popcountll(p.empty(v[w] & q) & ~p.empty(q));
    }
    if (!checked_add(cost, added, normalized)) return p.invalid("restricted price overflow");
    hash = 0;
    for (auto k = indices.begin; k < indices.end; ++k)
      hash = ogi::fnv1a_word_fold(hash, residual(v, track[k]));
    hash = mix(hash);
    return true;
  }
  bool same(size_t m, const uint64_t* x, const uint64_t* y) const noexcept {
    for (auto k = sites[m].begin; k < sites[m].end; ++k)
      if (residual(x, track[k]) != residual(y, track[k])) return false;
    return true;
  }
};
