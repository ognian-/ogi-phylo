#include "topology_family_junction.hpp"
#include "topology_family_incoming.hpp"

#include <ogi/parse_decimal_u64.hpp>

namespace matsen::larch3::family_commands {
namespace {

// One incoming profile stands for many named trees. Expand only the
// surrounding hierarchy, treating that entire subtree as an atomic tip.
// The second large clade remains on the other side of a single edge.
struct interval {
  size_t begin{}, count{};
  uint64_t total{};
};
struct candidate {
  size_t key{}, profile{};
  uint64_t score{}, ways{};
};
struct winner {
  uint64_t best{UINT64_MAX};
  bool excluded{};
};
using summary = conditional_cache::junction_result;

struct junction_chart {
  conditional_cache& cache;
  const conditional_cache::entry& entry;
  const symbolic_result& tree;
  size_t region, box;
  run& job{cache.job};
  const topology_bound_input input{cache.basis};
  topology_bound_meter& work{job.work};
  memory_budget& memory{job.memory};
  error& err{job.err};
  family_math math{memory, work, job.opts.max_limbs, 0, err};
  symbolic_result small{memory};
  size_t cut{SIZE_MAX}, tips{}, words{};
  uint64_t outside{}, fixed{};
  interval root{};
  buffer<size_t> rank{memory, true}, index{memory, true};
  buffer<uint64_t> need{memory, true}, ban{memory, true}, scores{memory, true};
  buffer<uint64_t> observed{memory, true}, palette{memory, true};
  buffer<uint64_t> packed{memory, true}, masks{memory, true};
  buffer<interval> nodes{memory, true}, cells{memory, true};
  buffer<uint64_t> counts{memory, true}, proposed{memory, true}, labels{memory, true};
  buffer<size_t> order{memory, true}, sites{memory, true};
  buffer<candidate> pairs{memory, true};
  buffer<winner> classes{memory, true};
  buffer<summary> results{memory, true};

  bool invalid(const char* why) noexcept { return fail(err, errc::invalid_graph, box, why); }

  template <typename T>
  bool push(buffer<T>& values, T value) noexcept {
    return work.take() && (values.size() < values.capacity() || work.take(values.size())) &&
           values.push(value, err);
  }

  const uint64_t* mask(size_t i) const noexcept {
    return tree.masks.data() + i * tree.words;
  }

  // Reserve ranks 0 and 1 for the inside subtree and the fixed UA.
  // Choose the largest disjoint required clade, breaking ties in
  // symbolic postorder. The remaining named tips use their original order.
  bool select() noexcept {
    size_t largest{};
    for (size_t r = 0; r < tree.regions.size(); ++r) {
      if (!work.take(tree.words)) return false;
      size_t n{};
      uint64_t shared{};
      for (size_t w = 0; w < tree.words; ++w) {
        const auto v = mask(r)[w];
        shared |= v & mask(region)[w];
        n += __builtin_popcountll(v);
      }
      if (!shared && n > largest) {
        largest = n;
        cut = r;
      }
    }
    if (cut == SIZE_MAX) return true;
    if (!work.take(tree.tips) || !rank.resize(tree.tips, err)) return false;
    tips = 2;
    for (size_t t = 0; t < tree.tips; ++t) {
      const auto both = mask(region)[t / 64] | mask(cut)[t / 64];
      rank[t] = (both >> (t % 64)) & 1 ? SIZE_MAX : tips++;
    }
    return true;
  }

  // Adding the UA as a leaf makes every original clade an unoriented
  // edge bipartition. Reroot at the cut, so that clades containing the
  // cut are complemented, including the UA in their new descendant set.
  // Internal restrictions stay inside their own factors. A crossing ban
  // is automatic, never a ban on the truncated clade.
  bool project(symbolic_masks rows, buffer<uint64_t>& out, bool required) noexcept {
    const auto full = (uint64_t{1} << tips) - 1;
    for (size_t i = 0; i < rows.count; ++i) {
      if (!work.take(tree.words)) return false;
      const auto* m = rows.data + i * tree.words;
      uint64_t a{}, b{}, missing_a{}, missing_b{}, extra_a{}, extra_b{};
      for (size_t w = 0; w < tree.words; ++w) {
        const auto x = mask(region)[w], y = mask(cut)[w];
        a |= x & m[w];
        b |= y & m[w];
        missing_a |= x & ~m[w];
        missing_b |= y & ~m[w];
        extra_a |= m[w] & ~x;
        extra_b |= m[w] & ~y;
      }
      if (!extra_a || !extra_b) continue;
      if ((a && missing_a) || (b && missing_b)) {
        if (required) return invalid("incompatible junction premises");
        continue;
      }
      uint64_t result = a ? 1 : 0;
      if (!work.take(tree.tips)) return false;
      for (size_t t = 0; t < tree.tips; ++t)
        if (rank[t] != SIZE_MAX && (m[t / 64] >> (t % 64) & 1))
          result |= uint64_t{1} << rank[t];
      if (b) result ^= full;
      if (__builtin_popcountll(result) < 2 || result == full)
        return invalid("trivial junction restriction");
      if (!push(out, result)) return false;
    }
    return true;
  }

  // Inside each subset, keep one minimum score and all ties for each
  // *whole* Fitch vector. Higher-cost copies have exactly the same cost
  // to extend across every stem. Count all allowed contexts separately.
  bool combine(interval& cell, size_t a, size_t b) noexcept {
    if (!work.take(words)) return false;
    uint64_t cost = scores[a] + scores[b];
    const auto ties = counts[a] * counts[b];
    for (size_t w = 0; w < words; ++w) {
      const auto x = packed[a * words + w], y = packed[b * words + w];
      const auto changed = empty(x & y);
      proposed[w] = (x & y) | ((x | y) & (15 * changed));
      cost += __builtin_popcountll(changed);
    }
    size_t i{}, end = order.size();
    while (i < end) {
      if (!work.take(words)) return false;
      const auto mid = i + (end - i) / 2;
      const auto k = order[mid];
      const auto cmp = __builtin_memcmp(packed.data() + k * words, proposed.data(),
                                        words * sizeof(uint64_t));
      if (!cmp) {
        if (cost < scores[k]) {
          scores[k] = cost;
          counts[k] = ties;
        } else if (cost == scores[k]) counts[k] += ties;
        return true;
      }
      if (cmp < 0) i = mid + 1;
      else end = mid;
    }
    const auto k = scores.size();
    if (!work.take(order.size() - i) || !push(order, k) || !push(scores, cost) ||
        !push(counts, ties)) return false;
    for (auto j = order.size() - 1; j > i; --j) order[j] = order[j - 1];
    order[i] = k;
    for (auto v : proposed)
      if (!push(packed, v)) return false;
    ++cell.count;
    return true;
  }

  // The number of all refinements before bans is checked up front.
  // Any named subset and any partition into two subtrees can be
  // extended injectively into the whole hierarchy before bans. Thus
  // all multiplicity sums and products below also fit that bound.
  bool compile() noexcept {
    if (!packed.resize(tips * words, err) || !scores.resize(tips, err) ||
        !counts.resize(tips, err)) return false;
    for (size_t i = 0; i < tips; ++i) nodes[i] = {i, 1, 1};
    for (size_t r = 0; r < small.regions.size(); ++r) {
      const auto [begin, count] = small.regions[r];
      const size_t extent = size_t{1} << count;
      cells.clear();
      labels.clear();
      if (!work.take(2 * extent) || !cells.resize(extent, err) || !labels.resize(extent, err)) return false;
      for (size_t m = 1; m < extent; ++m) {
        const auto j = small.children[begin + size_t(__builtin_ctzll(m))];
        labels[m] = labels[m & (m - 1)] | (j < tips ? uint64_t{1} << j : small.masks[j - tips]);
        auto& dst = cells[m];
        if (!(m & (m - 1))) {
          dst = nodes[j];
          continue;
        }
        if (!work.take(ban.size())) return false;
        bool skip{};
        for (auto v : ban) skip |= v == labels[m];
        if (skip) continue;
        dst.begin = scores.size();
        order.clear();
        // One orientation per unordered split of this named subset.
        for (size_t a = (m - 1) & m; a > m - a; a = (a - 1) & m) {
          if (!work.take()) return false;
          const auto x = cells[a], y = cells[m - a];
          if (!y.count) continue;
          dst.total += x.total * y.total;
          for (size_t i = 0; i < x.count; ++i)
            for (size_t k = 0; k < y.count; ++k)
              if (!combine(dst, x.begin + i, y.begin + k)) return false;
        }
      }
      nodes[tips + r] = cells[extent - 1];
    }
    root = nodes[nodes.size() - 1];
    return root.count || invalid("empty projected junction");
  }

  // One nibble per site. The low bit of each empty nibble becomes one.
  static uint64_t empty(uint64_t x) noexcept {
    constexpr uint64_t low = 0x7777777777777777ULL, high = 0x8888888888888888ULL;
    return (~(x | ((x & low) + low)) & high) >> 3;
  }

  bool prepare() noexcept {
    buffer<uint8_t> states{memory, true};
    if (!clade_response(job, input, tree, cut, states, outside)) return false;
    // Invariant columns on the small side can add a constant across
    // the boundary. Drop them only after charging that penalty. Every
    // site varying in the subtree or among its neighbors remains.
    if (!work.take(input.sites)) return false;
    for (size_t s = 0; s < input.sites; ++s) {
      const auto& col = input.columns[s];
      if (!work.take(col.size)) return false;
      bool varies{};
      for (size_t i = 0; i < col.size; ++i) {
        const auto d = col.deviations[i];
        if (!(mask(cut)[d.leaf / 64] >> (d.leaf % 64) & 1))
          varies |= d.mask != col.reference_mask;
      }
      if (varies) {
        if (!push(sites, s)) return false;
      } else fixed += !(states[s] & col.reference_mask);
    }
    words = sites.empty() ? 1 : 1 + (sites.size() - 1) / 16;
    if (tips > SIZE_MAX / words)
      return fail(err, errc::overflow, box, "junction extent overflow");
    const auto total = tips * words;
    if (!work.take(total) || !packed.resize(total, err) || !work.take(3 * words) ||
        !palette.resize(words, err) || !observed.resize(words, err) || !proposed.resize(words, err) ||
        !work.take(4 * tips) || !nodes.resize(tips + small.regions.size(), err) ||
        !scores.resize(tips, err) || !counts.resize(tips, err) ||
        !work.take(entry.count) || !results.resize(entry.count, err)) return false;
    // A on every unused site is neutral.
    constexpr uint64_t padding = 0x1111111111111111ULL;
    for (auto& v : packed) v = padding;
    for (auto& n : counts) n = 1;
    for (size_t i = 0; i < words; ++i) palette[i] = observed[i] = padding;
    size_t n{};
    if (!work.take(tree.words)) return false;
    for (size_t w = 0; w < tree.words; ++w) n += __builtin_popcountll(mask(cut)[w]);
    for (size_t i = 0; i < sites.size(); ++i) {
      const auto s = sites[i];
      const auto& col = input.columns[s];
      if (!work.take(tips + col.size)) return false;
      const auto set = [i](uint64_t* dst, uint64_t v) noexcept {
        const auto shift = 4 * (i % 16);
        auto& value = dst[i / 16];
        value = (value & ~(uint64_t{15} << shift)) | (v << shift);
      };
      for (size_t t = 1; t < tips; ++t) set(&packed[t * words], col.reference_mask);
      size_t deviating{};
      unsigned seen{};
      for (size_t j = 0; j < col.size; ++j) {
        const auto d = col.deviations[j];
        if (rank[d.leaf] != SIZE_MAX) set(&packed[rank[d.leaf] * words], d.mask);
        if (mask(cut)[d.leaf / 64] >> (d.leaf % 64) & 1) {
          ++deviating;
          seen |= d.mask;
        }
      }
      if (deviating < n) seen |= col.reference_mask;
      if (!seen || !states[s] || (states[s] & ~seen)) return invalid("invalid relaxed cut response");
      set(observed.data(), seen);
      set(palette.data(), states[s]);
    }
    return true;
  }

  // A Fitch set on the opposite side is nonempty and contained in
  // observed. Where the small response misses every observed state,
  // the stem must pay one. After charging that unit, every observed
  // state is equally good. Otherwise restricting to observed is exact.
  bool record(size_t id, size_t profile) noexcept {
    auto& r = results[profile];
    auto cost = scores[id];
    auto* response = &packed[id * words];
    uint64_t penalty{};
    if (!work.take(words)) return false;
    for (size_t w = 0; w < words; ++w) {
      auto& v = response[w];
      v &= observed[w];
      const auto disjoint = empty(v);
      cost += __builtin_popcountll(disjoint);
      v |= observed[w] & (15 * disjoint);
      penalty += __builtin_popcountll(empty(v & palette[w]));
    }
    const auto bound = cost + penalty;
    if (bound < r.lower) {
      r.lower = bound;
      r.hits = 0;
    }
    if (bound == r.lower) r.hits += counts[id];

    size_t i{}, end = index.size();
    while (i < end) {
      const auto mid = i + (end - i) / 2;
      const auto k = index[mid];
      if (!work.take(words)) return false;
      const auto cmp = __builtin_memcmp(masks.data() + k * words, response, words * sizeof(uint64_t));
      if (!cmp) {
        if (classes[k].best > cost) classes[k].best = cost;
        return push(pairs, candidate{k, profile, cost, counts[id]});
      }
      if (cmp < 0) i = mid + 1;
      else end = mid;
    }
    const auto k = classes.size();
    if (!work.take(index.size() - i) || !push(index, k) || !push(classes, winner{cost})) return false;
    for (auto j = index.size() - 1; j > i; --j) index[j] = index[j - 1];
    index[i] = k;
    for (size_t w = 0; w < words; ++w)
      if (!push(masks, response[w])) return false;
    return push(pairs, candidate{k, profile, cost, counts[id]});
  }

  bool evaluate() noexcept {
    for (size_t i = 0; i < entry.count; ++i) {
      if (!work.take(sites.size() + words + tips)) return false;
      for (size_t w = 0; w < words; ++w) packed[w] = 0x1111111111111111ULL;
      for (size_t k = 0; k < sites.size(); ++k) {
        const auto v = cache.states[(entry.begin + i) * input.sites + sites[k]];
        const auto shift = 4 * (k % 16);
        auto& dst = packed[k / 16];
        dst = (dst & ~(uint64_t{15} << shift)) | (uint64_t(v) << shift);
      }
      scores[0] = cache.rows[entry.begin + i].score;
      if (!compile()) return false;
      for (size_t j = root.begin; j < root.begin + root.count; ++j)
        if (!record(j, i)) return false;
    }

    // A strict dominator is one coherent alternative on the same side
    // of the cut. For every fixed tree on the far side the difference in
    // stem costs is bounded by the number of sites offering a private
    // matching state. A tie can belong to a globally optimal topology.
    for (size_t a = 0; a < classes.size(); ++a) {
      auto& x = classes[a];
      for (size_t b = 0; b < classes.size(); ++b) {
        if (!work.take()) return false;
        if (classes[b].best >= x.best) continue;
        const auto gap = x.best - classes[b].best;
        uint64_t advantage{};
        if (!work.take(words)) return false;
        for (size_t w = 0; w < words && advantage < gap; ++w)
          advantage += 16 - __builtin_popcountll(empty(masks[a * words + w] & ~masks[b * words + w]));
        if (gap > advantage) {
          x.excluded = true;
          break;
        }
      }
    }
    if (!work.take(pairs.size())) return false;
    for (size_t j = 0; j < pairs.size(); ++j) {
      const auto i = pairs[j].profile;
      const auto& c = classes[pairs[j].key];
      if (!c.excluded && pairs[j].score == c.best && !cache.rows[entry.begin + i].dominated)
        results[i].kept += pairs[j].ways;
    }
    return true;
  }

  // Inside cache entries already bind the selected mask, observation
  // basis and internal restrictions. The neighboring DP additionally
  // depends on the cut, its palette on retained columns, and BOTH
  // projected constraint sets. Costs independent of the small-side
  // choices (inside the cut and on omitted sites) are added on emission.
  bool reuse() noexcept {
    buffer<uint64_t> key{memory, true};
    auto append = [&](const uint64_t* src, size_t n) noexcept {
      for (size_t i = 0; i < n; ++i)
        if (!push(key, src[i])) return false;
      return true;
    };
    if (!push(key, uint64_t(entry.begin)) || !push(key, uint64_t(need.size())) ||
        !push(key, uint64_t(ban.size())) || !append(mask(cut), tree.words) ||
        !append(need.data(), need.size()) || !append(ban.data(), ban.size()) ||
        !append(palette.data(), words)) return false;
    for (const auto& item : cache.junction_memo) {
      if (!work.take()) return false;
      if (item.length != key.size()) continue;
      if (!work.take(key.size())) return false;
      if (__builtin_memcmp(key.data(), cache.junction_keys.data() + item.offset,
                           key.size() * sizeof(uint64_t))) continue;
      if (!work.take(entry.count)) return false;
      root.total = item.contexts;
      cache.context_id = size_t(&item - cache.junction_memo.data());
      for (size_t i = 0; i < entry.count; ++i) results[i] = cache.junction_results[item.result + i];
      return true;
    }
    if (!evaluate()) return false;
    cache.context_id = cache.junction_memo.size();
    const auto first = cache.alternatives.size();
    if (job.opts.regions && !capture()) return false;
    if (!push(cache.junction_memo, conditional_cache::context{
            cache.junction_keys.size(), key.size(), cache.junction_results.size(), root.total,
            first, cache.alternatives.size() - first})) return false;
    for (auto v : key)
      if (!push(cache.junction_keys, v)) return false;
    for (auto r : results)
      if (!push(cache.junction_results, r)) return false;
    return true;
  }

  bool capture() noexcept {
    // The local profile multiplicity and the surrounding resolutions
    // refer to disjoint named choices. Keep a tie only once per split.
    buffer<uint64_t> weights{memory, true};
    if (!work.take(classes.size()) || !weights.resize(classes.size(), err)) return false;
    for (const auto& p : pairs) {
      if (!work.take()) return false;
      const auto& c = classes[p.key];
      const auto& local = cache.rows[entry.begin + p.profile];
      if (c.excluded || p.score != c.best || local.dominated) continue;
      buffer<char> digits{memory, true};
      uint64_t ways{}, product{};
      if (!cache.math.decimal(local.ways, digits) ||
          !ogi::parse_decimal_u64({digits.data(), digits.size()}, ways) ||
          !checked_mul(ways, p.ways, product) ||
          !checked_add(weights[p.key], product, weights[p.key]))
        return invalid("cross-box multiplicity overflow");
    }
    for (size_t i = 0; i < classes.size(); ++i) {
      if (!weights[i]) continue;
      // Omitted columns are identical for every exterior of this cut.
      // 'fixed' is a bound using THIS BOX's relaxed inner hierarchy.
      // It cancels within that box and must never enter a pooled price.
      if (!push(cache.alternatives, conditional_cache::response{classes[i].best, weights[i]}))
        return false;
      size_t k{};
      for (size_t s = 0; s < input.sites; ++s) {
        uint8_t v{};
        if (k < sites.size() && sites[k] == s) {
          v = (masks[i * words + k / 16] >> (4 * (k % 16))) & 15;
          ++k;
        }
        if (!push(cache.preferences, v)) return false;
      }
    }
    return true;
  }

  bool solve(symbolic_masks banned, byte_sink sink, size_t& output_cut, uint64_t& all,
             uint64_t& kept) noexcept {
    output_cut = SIZE_MAX;
    all = kept = 0;
    if (!select()) return false;
    if (cut == SIZE_MAX || tips > 40 || entry.count > 4096) return true;
    if (input.sites > UINT64_MAX / (tree.tips + 1))
      return fail(err, errc::overflow, box, "junction cost overflow");
    if (!project({tree.masks.data(), tree.regions.size() - 1}, need, true) ||
        !project(banned, ban, false)) return false;
    const symbolic_masks required{need.data(), need.size()};
    if (!symbolic(tips, &required, 1, {}, math, memory, work, small, err)) return false;
    if (small.regions.empty()) return invalid("incompatible projected hierarchy");
    buffer<char> digits{memory, true};
    auto amount = [&](family_math& owner, natural value, uint64_t& n) noexcept {
      digits.clear();
      return owner.decimal(value, digits) && ogi::parse_decimal_u64({digits.data(), digits.size()}, n);
    };
    uint64_t possible{}, inside{};
    if (small.total.count > 2 || entry.refinements.count > 2) return true;
    if (!amount(math, small.total, possible) || !amount(cache.math, entry.refinements, inside)) return false;
    if (possible > 100'000'000 || !checked_mul(possible, inside, all)) {
      all = 0;
      return true;
    }
    if (!prepare() || !reuse()) return false;
    if (root.total > possible || !checked_mul(root.total, inside, all))
      return invalid("junction count exceeds the projected family");
    auto number = [&](uint64_t v) noexcept { return sink.write("\t") && write_uint(sink, v); };
    for (size_t i = 0; i < entry.count; ++i) {
      const auto r = results[i];
      uint64_t count{}, weighted{};
      if (!amount(cache.math, cache.rows[entry.begin + i].ways, count)) return false;
      if (!checked_mul(count, r.kept, weighted) || !checked_add(kept, weighted, kept))
        return fail(err, errc::overflow, box, "junction count overflow");
      if (!work.take(tree.words) || !write_uint(sink, box) || !number(entry.box) || !sink.write("\t") ||
          !write_mask(sink, mask(cut), tree.words) || !number(i + 1) || !number(count) ||
          !number(root.total) || !number(outside) || !number(r.lower + fixed + outside) ||
          !number(r.hits) ||
          !number(r.kept) || !sink.write("\n")) return false;
    }
    if (!kept || kept > all) return invalid("inconsistent junction count");
    output_cut = cut;
    return work.take(0);
  }
};

}  // namespace

bool coupled_junction(conditional_cache& cache, const conditional_cache::entry& entry,
                      const symbolic_result& tree, size_t region, symbolic_masks banned, size_t box,
                      byte_sink sink, size_t& cut, uint64_t& all, uint64_t& kept) noexcept {
  junction_chart chart{cache, entry, tree, region, box};
  return chart.solve(banned, sink, cut, all, kept);
}

}  // namespace matsen::larch3::family_commands
