#include "topology_family_events.hpp"

namespace matsen::larch3::family_commands {
namespace {

using key = __uint128_t;
using range = weighted_events::range;
using slot = weighted_events::slot;
using coefficient = weighted_events::coefficient;
constexpr size_t capacity = 63;
constexpr uint64_t bit(size_t k) noexcept { return uint64_t{1} << k; }
// Six bits suffice for each of 21 active product states because every
// monomial combines at most 63 named children. Preserve existing addresses
// and work charges on the original alphabet.
template <size_t Slots>
constexpr unsigned stride = Slots == 16 ? 8 : 6;
template <class T>
bool append(run& job, buffer<T>& dst, T value) noexcept {
  return job.work.take() && (dst.size() < dst.capacity() || job.work.take(dst.size())) &&
         dst.push(value, job.err);
}

struct index {
  run& job;
  buffer<slot>& table;
  size_t& used;

  bool locate(key k, size_t& position) noexcept {
    uint64_t x = uint64_t(k) ^ (uint64_t(k >> 64) * 0x9e3779b97f4a7c15ULL);
    x = (x ^ (x >> 30)) * 0xbf58476d1ce4e5b9ULL;
    x = (x ^ (x >> 27)) * 0x94d049bb133111ebULL;
    const auto mask = table.size() - 1;
    position = (x ^ (x >> 31)) & mask;
    while (table[position].occupied && table[position].key != k) {
      if (!job.work.take()) return false;
      position = (position + 1) & mask;
    }
    return job.work.take();
  }

  bool find(key k, bool& found, range& value) noexcept {
    found = false;
    if (table.empty()) return true;
    size_t i;
    if (!locate(k, i)) return false;
    if ((found = table[i].occupied)) value = table[i].value;
    return true;
  }

  bool add(key k, range value) noexcept {
    if (used >= table.size() / 2) {
      buffer<slot> replacement{job.memory, true};
      const auto n = table.empty() ? 16 : 2 * table.size();
      if (!job.work.take(n) || !replacement.resize(n, job.err)) return false;
      index next{job, replacement, used};
      for (const auto& cell : table) {
        size_t i;
        if (cell.occupied) {
          if (!next.locate(cell.key, i)) return false;
          replacement[i] = cell;
        }
      }
      table = static_cast<buffer<slot>&&>(replacement);
    }
    size_t i;
    if (!locate(k, i)) return false;
    table[i] = {k, value, true};
    ++used;
    return true;
  }
};

// Free deterministic multiset only. Each coefficient counts at most
// (2*63-3)!! < 2^343 trees. No intermediate term can exceed that total.
// Fixed-width temporaries avoid retaining millions of arithmetic handles.
// Signed polynomial weights and final answers use budgeted family_math.
bool accumulate(coefficient& sum, const coefficient& a, const coefficient& b) noexcept {
  for (size_t i = 0; i < a.used; ++i) {
    key carry{};
    size_t p = i;
    for (size_t j = 0; j < b.used; ++j, ++p) {
      if (p >= 6) return false;
      carry += key(a.limb[i]) * b.limb[j] + sum.limb[p];
      sum.limb[p] = uint64_t(carry);
      carry >>= 64;
    }
    while (carry) {
      if (p >= 6) return false;
      carry += sum.limb[p];
      sum.limb[p++] = uint64_t(carry);
      carry >>= 64;
    }
    if (p > sum.used) sum.used = uint8_t(p);
  }
  while (sum.used && !sum.limb[sum.used - 1]) --sum.used;
  return true;
}

bool scale(coefficient& a, uint64_t factor) noexcept {
  key carry{};
  for (size_t i = 0; i < a.used; ++i) {
    carry += key(a.limb[i]) * factor;
    a.limb[i] = uint64_t(carry);
    carry >>= 64;
  }
  if (carry) {
    if (a.used >= 6) return false;
    a.limb[a.used++] = uint64_t(carry);
  }
  return true;
}

template <size_t Slots>
struct resolver {
  event_cache<Slots>& cache;
  run& job{cache.job};
  index memo{job, cache.memo, cache.cached};

  // Slots above 22 can occur as outputs of a split without appearing
  // as child labels in the free-resolution polynomial. Allocate a stable
  // digit only on first use as a child (including a contracted ban).
  unsigned digit(unsigned mask) const noexcept {
    if constexpr (Slots == 50) return cache.active[mask];
    return mask;
  }

  key variable(unsigned mask) const noexcept {
    return key{1} << (stride<Slots> * (digit(mask) - 1));
  }

  bool install(unsigned mask) noexcept {
    if constexpr (Slots == 50) {
      if (!cache.active[mask]) {
        if (cache.assigned == 21)
          return fail(job.err, errc::resource_limit, mask, "more than 21 free product labels");
        cache.active[mask] = ++cache.assigned;
      }
    }
    return true;
  }

  bool overflow() noexcept {
    return fail(job.err, errc::overflow, 0, "Fitch multiset coefficient overflow");
  }

  bool join(range left, range right, uint64_t factor, coefficient* ways) noexcept {
    // At most six 64-bit limbs per factor. Charge before each block.
    if (!job.work.take(left.count * (1 + right.count))) return false;
    for (size_t i = 0; i < left.count; ++i) {
      auto a = cache.counts[left.begin + i];
      if (!scale(a, factor)) return overflow();
      for (size_t j = 0; j < right.count; ++j) {
        const auto& b = cache.counts[right.begin + j];
        if (!accumulate(ways[cache.combine[a.mask][b.mask]], a, b)) return overflow();
      }
    }
    return true;
  }

  bool resolve(key counts, range& out) noexcept {
    bool found{};
    if (!memo.find(counts, found, out)) return false;
    if (found) return true;
    if (!job.work.take(Slots)) return false;
    unsigned masks[Slots-1], limits[Slots-1], n{}, anchor{};
    for (unsigned m = 1; m < Slots; ++m) {
      if (!digit(m)) continue;
      const auto k = unsigned(counts >> (stride<Slots> * (digit(m) - 1))) & ((1u << stride<Slots>) - 1);
      if (!k) continue;
      if (!n || limits[anchor] > k) anchor = n;
      masks[n] = m;
      limits[n++] = k;
    }
    coefficient ways[Slots]{};
    if (!n) return fail(job.err, errc::invalid_graph, 0, "empty Fitch multiset");
    if (n == 1) {
      auto& a = ways[masks[0]];
      a.limb[0] = a.used = 1;
      if (!job.work.take(limits[0])) return false;
      for (unsigned k = 3; k <= limits[0]; ++k)
        if (!scale(a, 2 * k - 3)) return overflow();
    } else {
      // Pin one named child of the rarest mask to the left. The other
      // choices are labelled by products of binomial coefficients. Each
      // factor product is bounded by the number of subsets of 62 names.
      key left = variable(masks[anchor]);
      --limits[anchor];
      unsigned taken[Slots-1]{};
      while (left != counts) {
        if (!job.work.take(n)) return false;
        uint64_t factor = 1;
        for (size_t i = 0; i < n; ++i)
          factor *= cache.choose[limits[i] * 64 + taken[i]];
        range a, b;
        if (!resolve(left, a) || !resolve(counts - left, b) || !join(a, b, factor, ways)) return false;
        for (size_t i = 0; i < n; ++i) {
          if (taken[i] < limits[i]) {
            ++taken[i];
            left += variable(masks[i]);
            break;
          }
          left -= variable(masks[i]) * taken[i];
          taken[i] = 0;
        }
      }
    }
    out = {cache.counts.size(), 0};
    for (unsigned mask = 1; mask < Slots; ++mask) {
      if (!ways[mask].used) continue;
      ways[mask].mask = uint8_t(mask);
      if (!append(job, cache.counts, ways[mask])) return false;
      ++out.count;
    }
    return memo.add(counts, out);
  }
};

template <size_t Slots>
struct histogram { natural ways[Slots]{}; };
struct term {
  key counts{};
  natural weight{};
  bool negative{};
};

template <size_t Slots>
struct junction {
  resolver<Slots>& free;
  run& job;
  family_math& math;
  const symbolic_result& tree;
  symbolic_region node;
  const histogram<Slots>* states{};
  uint64_t bans[capacity]{};
  size_t forbidden{};
  buffer<term> terms{job.memory, true};
  buffer<slot> slots{job.memory, true};
  size_t cached{};
  index polynomials{job, slots, cached};
  range blocks[capacity]{};
  bool complete[capacity]{};
  natural one{}, radix{};

  bool integer(const coefficient& c, natural& out) noexcept {
    if (c.used > 1 && !radix.count &&
        (!math.literal(bit(32), radix) || !math.mul(radix, radix, radix))) return false;
    if (!math.literal(c.limb[c.used - 1], out)) return false;
    for (size_t i = c.used - 1; i-- > 0;) {
      natural word;
      if (!math.mul(out, radix, out) || !math.literal(c.limb[i], word) ||
          !math.add(out, word, out)) return false;
    }
    return true;
  }

  bool combine(natural& x, bool& neg, natural y, bool minus) noexcept {
    if (neg == minus || !y.count) return math.add(x, y, x);
    int order;
    if (!math.compare(x, y, order)) return false;
    if (order >= 0) return math.sub(x, y, x);
    neg = minus;
    return math.sub(y, x, x);
  }

  bool leaf(const histogram<Slots>& h, range& out) noexcept {
    out = {terms.size(), 0};
    for (unsigned m = 1; m < Slots; ++m) {
      if (!h.ways[m].count) continue;
      if (!free.install(m) || !append(job, terms, term{free.variable(m), h.ways[m], false})) return false;
      ++out.count;
    }
    return true;
  }

  // Functional polynomials in the counts of the mask states.
  bool multiply(range a, range b, range& out) noexcept {
    out = {terms.size(), 0};
    for (size_t i = 0; i < a.count; ++i) {
      const auto x = terms[a.begin + i];
      for (size_t j = 0; j < b.count; ++j) {
        const auto y = terms[b.begin + j];
        natural z;
        if (!math.mul(x.weight, y.weight, z) ||
            !merge(out, {x.counts + y.counts, z, x.negative != y.negative})) return false;
      }
    }
    return true;
  }

  bool merge(range& out, term t) noexcept {
    if (!job.work.take()) return false;
    if (!t.weight.count) return true;
    for (size_t j = 0; j < out.count; ++j) {
      auto& current = terms[out.begin + j];
      if (!job.work.take()) return false;
      if (current.counts == t.counts)
        return combine(current.weight, current.negative, t.weight, t.negative);
    }
    ++out.count;
    return append(job, terms, t);
  }

  bool difference(range a, range b, range& out) noexcept {
    out = {terms.size(), a.count};
    for (size_t i = 0; i < a.count; ++i)
      if (!append(job, terms, terms[a.begin + i])) return false;
    for (size_t i = 0; i < b.count; ++i) {
      auto t = terms[b.begin + i];
      t.negative = !t.negative;
      if (!merge(out, t)) return false;
    }
    return true;
  }

  bool domain(uint64_t scope, histogram<Slots>& out) noexcept {
    uint64_t events{};
    if (!job.work.take(forbidden)) return false;
    for (size_t i = 0; i < forbidden; ++i)
      if (bans[i] != scope && !(bans[i] & ~scope)) events |= bit(i);
    range p;
    if (!polynomial(scope, events, p)) return false;
    bool signs[Slots]{};
    for (size_t i = 0; i < p.count; ++i) {
      const auto& t = terms[p.begin + i];
      if (!job.work.take()) return false;
      if (!t.weight.count) continue;
      range distribution;
      if (!free.resolve(t.counts, distribution)) return false;
      for (size_t k = 0; k < distribution.count; ++k) {
        const auto& c = free.cache.counts[distribution.begin + k];
        natural value;
        if (!integer(c, value) || !math.mul(t.weight, value, value) ||
            !combine(out.ways[c.mask], signs[c.mask], value, t.negative)) return false;
      }
    }
    for (size_t i = 1; i < Slots; ++i)
      if (out.ways[i].count && signs[i])
        return fail(job.err, errc::invalid_graph, i, "negative weighted root count");
    return true;
  }

  bool polynomial(uint64_t scope, uint64_t events, range& out) noexcept {
    bool found{};
    const key address = (key(events) << 64) | scope;
    if (!polynomials.find(address, found, out)) return false;
    if (found) return true;
    if (!events) {
      out = {terms.size(), 1};
      if (!append(job, terms, term{0, one, false})) return false;
      for (auto bits = scope; bits; bits &= bits - 1) {
        size_t child = tree.children[node.begin + __builtin_ctzll(bits)];
        range factor;
        if (!leaf(states[child], factor) || !multiply(out, factor, out)) return false;
      }
    } else {
      uint64_t used{};
      size_t pick{}, most{};
      for (auto bits = events; bits; bits &= bits - 1) {
        const size_t i = __builtin_ctzll(bits);
        used |= bans[i];
        if (!job.work.take(forbidden)) return false;
        size_t neighbors{};
        for (auto t = events; t; t &= t - 1)
          neighbors += (bans[i] & bans[__builtin_ctzll(t)]) != 0;
        if (neighbors > most) {
          most = neighbors;
          pick = i;
        }
      }
      range a, b;
      if (used != scope) {
        if (!polynomial(scope ^ used, 0, a) || !polynomial(used, events, b) ||
            !multiply(a, b, out)) return false;
      } else {
        // Group inclusion-exclusion by the maximal selected bans. If
        // the pivot is one of them, its interior must still see *all*
        // original nested bans, even pivots removed higher in recursion.
        if (!complete[pick]) {
          histogram<Slots> h{};
          if (!domain(bans[pick], h) || !leaf(h, blocks[pick])) return false;
          complete[pick] = true;
        }
        uint64_t disjoint{};
        for (auto t = events; t; t &= t - 1) {
          const auto i = __builtin_ctzll(t);
          if (!(bans[pick] & bans[i])) disjoint |= bit(i);
        }
        if (!polynomial(scope, events ^ bit(pick), a) ||
            !polynomial(scope ^ bans[pick], disjoint, b) ||
            !multiply(blocks[pick], b, b) || !difference(a, b, out)) return false;
      }
    }
    return polynomials.add(address, out);
  }

  bool solve(histogram<Slots>& out) noexcept {
    return math.one(one) && domain(bit(node.count) - 1, out);
  }
};

template <size_t Slots>
struct evaluator {
  event_cache<Slots>& cache;
  run& job{cache.job};
  family_math math{job.memory, job.work, job.opts.max_limbs, 0, job.err};
  resolver<Slots> free{cache};
  symbolic_result tree{job.memory};
  buffer<histogram<Slots>> states{job.memory, true};
  size_t words{};
  bool subset(const uint64_t* a, const uint64_t* b) const noexcept {
    for (size_t w = 0; w < words; ++w)
      if (a[w] & ~b[w]) return false;
    return true;
  }
  bool intersects(const uint64_t* a, const uint64_t* b) const noexcept {
    for (size_t w = 0; w < words; ++w)
      if (a[w] & b[w]) return true;
    return false;
  }
  const uint64_t* mask(size_t i) const noexcept { return tree.masks.data() + words * i; }
  bool invalid(const char* msg) noexcept {
    return fail(job.err, errc::invalid_graph, 0, msg);
  }

  bool project(junction<Slots>& here, const uint64_t* ban) noexcept {
    uint64_t projected{};
    for (size_t i = 0; i < here.node.count; ++i) {
      const auto id = tree.children[here.node.begin + i];
      if (!job.work.take(words)) return false;
      if (id < tree.tips) {
        if (ban[id / 64] & bit(id % 64)) projected |= bit(i);
      } else {
        const auto* child = mask(id - tree.tips);
        if (!intersects(child, ban)) continue;
        // A ban that overlaps just part of a child is either internal
        // to that child or impossible under the required hierarchy.
        if (!subset(child, ban)) return true;
        projected |= bit(i);
      }
    }
    if (!projected || !(projected & (projected - 1)) || projected == bit(here.node.count) - 1)
      return invalid("weighted ban contradicts a required child or junction");
    if (!job.work.take(here.forbidden)) return false;
    for (size_t i = 0; i < here.forbidden; ++i)
      if (here.bans[i] == projected) return true;
    if (here.forbidden >= capacity)
      return fail(job.err, errc::resource_limit, here.forbidden, "too many weighted junction bans");
    here.bans[here.forbidden++] = projected;
    return true;
  }

  bool initialize(topology_bound_input input, size_t site) noexcept {
    if (!job.work.take(tree.tips + tree.regions.size()) ||
        !states.resize(tree.tips + tree.regions.size(), job.err)) return false;
    const auto* col = site ? input.columns + site - 1 : nullptr;
    const unsigned base = col ? col->reference_mask : 1;
    if (Slots != 16 && !cache.paired) return invalid("expected mixed paired states");
    const unsigned limit = Slots != 16 ? Slots - 1 : cache.paired ? 9 : 15;
    if (!base || base > limit) return invalid("invalid Fitch reference mask");
    natural one;
    if (!math.one(one)) return false;
    for (size_t i = 0; i < tree.tips; ++i) states[i].ways[base] = one;
    if (col) {
      if (col->size && !col->deviations) return invalid("missing Fitch observations");
      if (!job.work.take(col->size)) return false;
      for (size_t i = 0; i < col->size; ++i) {
        const auto d = col->deviations[i];
        if (d.leaf >= input.leaves || !d.mask || d.mask > limit ||
            (i && d.leaf <= col->deviations[i - 1].leaf))
          return invalid("invalid Fitch deviation");
        states[d.leaf].ways[base] = {};
        states[d.leaf].ways[d.mask] = one;
      }
    }
    if (cache.choose.empty()) {
      if (!job.work.take(4096) || !cache.choose.resize(4096, job.err)) return false;
      auto join = [](unsigned a, unsigned b) noexcept { return (a & b) ? a & b : a | b; };
      constexpr unsigned radix = Slots == 50 ? 7 : 3;
      for (unsigned i = 1; i <= limit; ++i)
        for (unsigned j = 1; j <= limit; ++j) {
          const auto a = i - 1, b = j - 1;
          cache.combine[i][j] = cache.paired
              ? radix * (join(1 + a / radix, 1 + b / radix) - 1) + join(1 + a % radix, 1 + b % radix)
              : join(i, j);
        }
      for (size_t n = 0; n < 64; ++n) {
        cache.choose[64 * n] = cache.choose[64 * n + n] = 1;
        for (size_t k = 1; k < n; ++k)
          cache.choose[64 * n + k] = cache.choose[64 * (n - 1) + k - 1] + cache.choose[64 * (n - 1) + k];
      }
    }
    return true;
  }

  bool compute(topology_bound_input input, symbolic_masks required, symbolic_masks banned,
               const uint64_t* cut, size_t site, const event_child<Slots>* replacements,
               size_t n, natural (&out)[Slots]) noexcept {
    if (!cut || input.leaves < 2 || site > input.sites || (site && !input.columns) ||
        (n && !replacements) || (banned.count && !banned.data))
      return invalid("missing weighted cut data");
    symbolic_masks empty{};
    if (!symbolic(input.leaves, &empty, 1, required, math, job.memory, job.work, tree, job.err))
      return false;
    if (!tree.total.count) return invalid("incompatible weighted hierarchy");
    words = tree.words;
    if (!initialize(input, site)) return false;
    if (banned.count > SIZE_MAX / words / sizeof(uint64_t)) return invalid("weighted ban extent overflow");
    for (size_t i = 0; i < required.count; ++i) {
      if (!job.work.take(words)) return false;
      if (!subset(required.data + i * words, cut)) return invalid("requirement outside weighted cut");
    }
    for (size_t i = 0; i < banned.count; ++i) {
      if (!job.work.take(words)) return false;
      const auto* ban = banned.data + i * words;
      if (!subset(ban, cut)) return invalid("ban outside weighted cut");
      if (subset(cut, ban)) return invalid("weighted cut is forbidden");
    }
    for (size_t i = 0; i < n; ++i) {
      const auto& r = replacements[i];
      if (!r.mask || r.ways[0]) return invalid("invalid weighted replacement");
      for (size_t j = 0; j < i; ++j) {
        if (!job.work.take(words)) return false;
        if (intersects(r.mask, replacements[j].mask)) return invalid("overlapping weighted replacements");
      }
    }
    size_t found{};
    for (size_t i = 0; i < tree.regions.size(); ++i) {
      if (!job.work.take(words)) return false;
      const auto* current = mask(i);
      if (!subset(current, cut)) continue;
      auto& state = states[tree.tips + i];
      bool replaced{};
      for (size_t j = 0; j < n; ++j) {
        const auto& r = replacements[j];
        if (!job.work.take(words)) return false;
        if (!subset(current, r.mask)) continue;
        replaced = true;
        if (!subset(r.mask, current)) break;
        ++found;
        for (size_t k = 1; k < Slots; ++k) {
          if (!site && k > 1 && r.ways[k]) return invalid("nonconstant weighted replacement");
          if (cache.paired && Slots == 16 && k > 9 && r.ways[k]) return invalid("invalid pair mask");
          if (!math.literal(r.ways[k], state.ways[k])) return false;
        }
        break;
      }
      if (!replaced) {
        junction<Slots> here{free, job, math, tree, tree.regions[i], states.data()};
        if (here.node.count > capacity)
          return fail(job.err, errc::resource_limit, here.node.count, "weighted junction arity exceeds 63");
        for (size_t j = 0; j < banned.count; ++j) {
          const auto* ban = banned.data + words * j;
          if (!job.work.take(words)) return false;
          if (subset(ban, current) && !project(here, ban)) return false;
        }
        if (!here.solve(state)) return false;
      }
      if (!subset(cut, current)) continue;
      if (found != n) return invalid("replacement is not a required clade inside cut");
      for (size_t k = 0; k < Slots; ++k)
        if (!cache.math.import_count(math, state.ways[k], out[k])) return false;
      return true;
    }
    return invalid("weighted cut is not required");
  }
};

}  // namespace

template <size_t Slots>
bool event_cache<Slots>::distribution(topology_bound_input input, symbolic_masks required,
                                   symbolic_masks banned, const uint64_t* cut, size_t site,
                                   const event_child<Slots>* replacements, size_t n,
                                   natural (&out)[Slots]) noexcept {
  evaluator<Slots> engine{*this};
  return engine.compute(input, required, banned, cut, site, replacements, n, out);
}

template struct event_cache<16>;
template struct event_cache<22>;
template struct event_cache<50>;

}  // namespace matsen::larch3::family_commands
