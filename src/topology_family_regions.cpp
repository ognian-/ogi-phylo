#include "topology_family_regions.hpp"

#include "topology_family_incoming.hpp"

namespace matsen::larch3::family_commands {
namespace {

using chart = regional_cache::chart;
using entry = regional_cache::entry;
using node = regional_cache::node;
using row = regional_cache::row;
using split = regional_cache::split;

template <class T>
bool push(run& job, buffer<T>& dst, const T& value) noexcept {
  return job.work.take() && (dst.size() < dst.capacity() || job.work.take(dst.size())) &&
         dst.push(value, job.err);
}

uint8_t observed(const topology_bound_column& col, size_t rank) noexcept {
  size_t lo{}, hi{col.size};
  while (lo < hi) {
    const auto mid = lo + (hi - lo) / 2;
    if (col.deviations[mid].leaf < rank) lo = mid + 1;
    else hi = mid;
  }
  return lo < col.size && col.deviations[lo].leaf == rank ? col.deviations[lo].mask : col.reference_mask;
}

bool contains(const node& n, uint16_t mask) noexcept {
  for (size_t i = 0; i < n.count; ++i)
    if (n.must[i] == mask) return true;
  return false;
}

bool append_mask(regional_cache& cache, const chart& ch, uint16_t mask,
                 buffer<uint64_t>& out) noexcept {
  auto& job = cache.job;
  const auto pos = out.size();
  for (size_t w = 0; w < cache.words; ++w)
    if (!push(job, out, uint64_t{})) return false;
  if (!job.work.take(ch.tips)) return false;
  for (size_t k = 0; k < ch.tips; ++k)
    if ((mask >> k) & 1) out[pos + ch.ranks[k] / 64] |= uint64_t{1} << (ch.ranks[k] % 64);
  return true;
}

// The interface for a site is a set of nonzero Fitch masks, encoded by
// one bit per mask. For two letters the number of copies of each singleton
// saturates at two. Group all opponents between two copies to win outright.
// A lone copy cannot beat any opponent. Grouping by letter gives the tie.
// Wider alphabets use a safe superset of every reachable mask.
uint16_t all_subsets(unsigned states) noexcept {
  uint16_t result{};
  for (auto s = states; s; s = (s - 1) & states) result |= uint16_t(1u << s);
  return result;
}

unsigned letters(uint16_t domain) noexcept {
  unsigned result{};
  for (unsigned bits = domain; bits; bits &= bits - 1) result |= __builtin_ctz(bits);
  return result;
}

struct hierarchy_context {
  const symbolic_result& tree;
  const buffer<uint16_t>& values;
  topology_bound_meter& work;

  bool combine(size_t node_id, size_t removed, uint16_t incoming, uint16_t& result) const noexcept {
    const auto [begin, count] = tree.regions[node_id - tree.tips];
    if (!work.take(count)) return false;
    auto states = letters(incoming);
    for (size_t j = begin; j < begin + count; ++j) {
      const auto child = tree.children[j];
      if (child != removed) states |= letters(values[child]);
    }
    if (__builtin_popcount(states) != 2) {
      result = all_subsets(states);
      return true;
    }
    const auto left = states & -states, right = states ^ left;
    unsigned reachable = 1;  // bit 3*a+b for a copies of left and b copies of right
    auto accept = [&](uint16_t domain) noexcept {
      unsigned next{};
      for (auto bits = reachable; bits; bits &= bits - 1) {
        const auto i = __builtin_ctz(bits);
        if (domain & (1u << left)) next |= 1u << (i < 6 ? i + 3 : i);
        if (domain & (1u << right)) next |= 1u << (i % 3 < 2 ? i + 1 : i);
        if (domain & (1u << states)) next |= 1u << i;
      }
      reachable = next;
    };
    if (!work.take(9 * count)) return false;
    if (incoming) accept(incoming);
    for (size_t j = begin; j < begin + count; ++j) {
      const auto child = tree.children[j];
      if (child != removed) accept(values[child]);
    }
    result = 0;
    for (auto bits = reachable; bits; bits &= bits - 1) {
      const auto i = __builtin_ctz(bits), a = i / 3, b = i % 3;
      if (bool(a) == bool(b)) result |= uint16_t(1u << states);
      if (a == 2 || (a && !b)) result |= uint16_t(1u << left);
      if (b == 2 || (b && !a)) result |= uint16_t(1u << right);
    }
    return true;
  }
};

struct cell {
  size_t begin{}, count{};
  uint16_t mask{};
};

struct builder {
  regional_cache& cache;
  const uint64_t* cut;
  run& job{cache.job};
  topology_bound_input input{cache.input};
  size_t words{cache.words};
  memory_budget& memory{job.memory};
  topology_bound_meter& work{job.work};
  error& err{job.err};
  family_math math{memory, work, job.opts.max_limbs, 0, err};
  symbolic_result tree{memory};
  buffer<uint64_t> key{memory, true};
  buffer<uint16_t> allowed{memory, true};
  buffer<size_t> path{memory, true};  // cut to root
  buffer<uint8_t> candidate{memory, true};
  buffer<size_t> order{memory, true};
  chart ch{};
  size_t bans{}, index{};

  bool invalid(const char* msg) noexcept { return fail(err, errc::invalid_graph, index, msg); }

  // Local constraints are projected only if the entire mask is inside
  // the cut. In particular a crossing ban is never shortened into one.
  bool local(const uint64_t* mask) const noexcept {
    for (size_t w = 0; w < words; ++w)
      if (mask[w] & ~cut[w]) return false;
    return true;
  }

  uint16_t dense(const uint64_t* mask) const noexcept {
    uint16_t result{};
    for (size_t i = 0; i < ch.tips; ++i) {
      const auto rank = ch.ranks[i];
      if ((mask[rank / 64] >> (rank % 64)) & 1) result |= uint16_t(1u << i);
    }
    return result;
  }

  bool prepare(symbolic_masks required, symbolic_masks banned) noexcept {
    if (!cut || input.leaves < 2 || input.leaves > SIZE_MAX / 2 ||
        (input.sites && !input.columns) || input.sites > UINT64_MAX / 32 ||
        (banned.count && !banned.data) || banned.count > SIZE_MAX / sizeof(uint64_t) / words)
      return invalid("invalid regional dimensions");
    if (!work.take(words)) return false;
    for (size_t w = 0; w < words; ++w) {
      if (!push(job, key, cut[w])) return false;
      for (auto bits = cut[w]; bits; bits &= bits - 1) {
        const auto rank = w * 64 + size_t(__builtin_ctzll(bits));
        if (ch.tips >= 16 || rank >= input.leaves) return invalid("regional cut exceeds 16 tips or input");
        ch.ranks[ch.tips++] = rank;
      }
    }
    if (ch.tips < 2 || ch.tips >= input.leaves) return invalid("expected a proper regional cut");

    symbolic_masks empty{};
    if (!symbolic(input.leaves, &empty, 1, required, math, memory, work, tree, err)) return false;
    const auto full = (1u << ch.tips) - 1;
    for (size_t r = 0; r < tree.regions.size(); ++r) {
      if (!work.take(words + ch.tips)) return false;
      const auto* mask = tree.masks.data() + r * words;
      const auto m = dense(mask);
      if (local(mask)) {
        if (tree.regions[r].count > 10) return invalid("regional chart exceeds ten children");
        if (!push(job, key, uint64_t(m))) return false;
      }
      if (m == full && !push(job, path, input.leaves + r)) return false;
    }
    if (path.empty() || !local(tree.masks.data() + (path[0] - input.leaves) * words))
      return invalid("region is not required by the supplied hierarchy");
    // A delimiter disambiguates required and forbidden masks.
    if (!push(job, key, uint64_t{})) return false;
    bans = key.size();
    for (size_t j = 0; j < banned.count; ++j) {
      const auto* b = banned.data + j * words;
      if (!work.take(words + ch.tips)) return false;
      if (!local(b)) continue;
      const auto m = dense(b);
      if (__builtin_popcount(m) < 2 || m == full) return invalid("invalid internal ban");
      size_t k = bans;
      while (k < key.size() && key[k] < m) ++k;
      if (!work.take(key.size() - bans)) return false;
      if (k < key.size() && key[k] == m) continue;
      if (!push(job, key, uint64_t(m))) return false;
      for (size_t p = key.size() - 1; p > k; --p) key[p] = key[p - 1];
      key[k] = m;
    }
    return true;
  }

  bool add_node(const node& n) noexcept {
    return cache.nodes.size() < UINT32_MAX ? push(job, cache.nodes, n) :
        fail(err, errc::overflow, cache.nodes.size(), "regional profile index overflow");
  }

  // Distinguish all raw responses, including higher costs, to recover the
  // original count and intersect a restricted chart with a common proof.
  // Local trees on <= 16 named tips are bounded by 29!! < 2^53. Every
  // product or disjoint sum here is bounded by the same quantity.
  bool join(cell& dest, size_t a, size_t b) noexcept {
    if (!work.take(1 + ch.variable)) return false;
    ++cache.joins;
    uint64_t score = cache.nodes[a].score + cache.nodes[b].score;
    for (size_t s = 0; s < ch.variable; ++s) {
      const auto x = cache.states[cache.nodes[a].states + s];
      const auto y = cache.states[cache.nodes[b].states + s];
      candidate[s] = x & y ? x & y : x | y;
      score += !(x & y);
    }
    size_t lo{}, hi{order.size()}, id = cache.nodes.size();
    while (lo < hi) {
      if (!work.take(1 + ch.variable)) return false;
      const auto mid = lo + (hi - lo) / 2;
      const auto& n = cache.nodes[order[mid]];
      const int cmp = n.score != score ? (n.score < score ? -1 : 1)
          : ch.variable ? __builtin_memcmp(cache.states.data() + n.states,
                                            candidate.data(), ch.variable) : 0;
      if (!cmp) {
        id = order[mid];
        break;
      }
      if (cmp < 0) lo = mid + 1;
      else hi = mid;
    }
    if (id == cache.nodes.size()) {
      if (!work.take(order.size() - lo) || !push(job, order, id)) return false;
      for (size_t i = order.size() - 1; i > lo; --i) order[i] = order[i - 1];
      order[lo] = id;
      node fresh{.score = score, .states = cache.states.size(), .mask = dest.mask};
      for (auto v : candidate)
        if (!push(job, cache.states, v)) return false;
      fresh.must[fresh.count++] = dest.mask;
      const node* children[] = {&cache.nodes[a], &cache.nodes[b]};
      for (const auto* child : children) {
        if (!work.take(child->count)) return false;
        for (size_t i = 0; i < child->count; ++i) fresh.must[fresh.count++] = child->must[i];
      }
      if (!add_node(fresh)) return false;
      ++dest.count;
    } else {
      auto& n = cache.nodes[id];
      if (!work.take(n.count * (cache.nodes[a].count + cache.nodes[b].count + 1))) return false;
      uint16_t kept{};
      for (size_t i = 0; i < n.count; ++i) {
        const auto m = n.must[i];
        if (m == n.mask || contains(cache.nodes[a], m) || contains(cache.nodes[b], m))
          n.must[kept++] = m;
      }
      n.count = kept;
    }
    auto& n = cache.nodes[id];
    n.trees += cache.nodes[a].trees * cache.nodes[b].trees;
    if (cache.splits.size() == UINT32_MAX)
      return fail(err, errc::overflow, id, "regional split index overflow");
    if (!push(job, cache.splits, split{uint32_t(a), uint32_t(b), n.first})) return false;
    n.first = uint32_t(cache.splits.size());
    return true;
  }

  bool build() noexcept {
    ch.key = cache.keys.size();
    ch.length = key.size();
    for (auto m : key)
      if (!push(job, cache.keys, m)) return false;
    ch.columns = cache.columns.size();
    ch.start = cache.nodes.size();
    if (!work.take(input.sites)) return false;
    for (size_t s = 0; s < input.sites; ++s) {
      const auto& col = input.columns[s];
      if (!col.reference_mask || col.reference_mask > 15 || col.size > tree.tips ||
          (col.size && !col.deviations)) return invalid("malformed regional observations");
      if (!work.take(col.size)) return false;
      unsigned changed{}, first{};
      bool varies{};
      for (size_t i = 0; i < col.size; ++i) {
        const auto [rank, mask] = col.deviations[i];
        if (rank >= tree.tips || !mask || mask > 15 || (i && col.deviations[i - 1].leaf >= rank))
          return invalid("malformed regional deviation");
        if ((cut[rank / 64] >> (rank % 64)) & 1) {
          if (!changed++) first = mask;
          varies |= mask != first;
        }
      }
      if (varies || (changed && changed < ch.tips && col.reference_mask != first)) {
        if (!push(job, cache.columns, s)) return false;
        ++ch.variable;
      }
    }
    buffer<cell> subtrees{memory, true}, cells{memory, true};
    if (!work.take(ch.variable) || !candidate.resize(ch.variable, err) ||
        !work.take(tree.tips + tree.regions.size()) ||
        !subtrees.resize(tree.tips + tree.regions.size(), err)) return false;
    for (size_t i = 0; i < ch.tips; ++i) {
      const auto rank = ch.ranks[i];
      const auto bit = uint16_t(1u << i);
      subtrees[rank] = {cache.nodes.size(), 1, bit};
      if (!add_node(node{.trees = 1, .states = cache.states.size(), .mask = bit})) return false;
      for (size_t s = 0; s < ch.variable; ++s) {
        const auto& col = input.columns[cache.columns[ch.columns + s]];
        if (!work.take(1 + size_t(__builtin_clzll(1) - __builtin_clzll(col.size | 1))) ||
            !push(job, cache.states, observed(col, rank))) return false;
      }
    }
    for (size_t r = 0; r < tree.regions.size(); ++r) {
      if (!work.take(words)) return false;
      if (!local(tree.masks.data() + r * words)) continue;
      const auto [base, count] = tree.regions[r];
      const auto extent = size_t{1} << count;
      cells.clear();
      if (!work.take(extent) || !cells.resize(extent, err)) return false;
      for (size_t m = 1; m < extent; ++m) {
        const auto child = tree.children[base + size_t(__builtin_ctzll(m))];
        auto& dst = cells[m];
        const auto other = m & (m - 1);
        if (!other) {
          dst = subtrees[child];
          continue;
        }
        dst.mask = subtrees[child].mask | cells[other].mask;
        if (!work.take(key.size() - bans)) return false;
        bool excluded{};
        for (size_t i = bans; i < key.size(); ++i) excluded |= key[i] == dst.mask;
        if (excluded) continue;
        dst.begin = cache.nodes.size();
        order.clear();
        // One orientation of each unordered split, preserving named ties.
        for (size_t x = (m - 1) & m; x > m - x; x = (x - 1) & m) {
          const auto a = cells[x], b = cells[m - x];
          if (!work.take()) return false;
          if (!a.count || !b.count) continue;
          for (size_t i = 0; i < a.count; ++i)
            for (size_t j = 0; j < b.count; ++j)
              if (!join(dst, a.begin + i, b.begin + j)) return false;
        }
      }
      subtrees[tree.tips + r] = cells[extent - 1];
    }
    const auto& root = subtrees[path[0]];
    if (!root.count) return invalid("empty regional chart");
    ch.begin = root.begin;
    ch.count = root.count;
    if (!work.take(ch.count)) return false;
    for (size_t i = 0; i < ch.count; ++i) ch.total += cache.nodes[ch.begin + i].trees;
    return push(job, cache.charts, ch);
  }

  bool lookup() noexcept {
    for (; index < cache.charts.size(); ++index) {
      if (!work.take()) return false;
      const auto& prior = cache.charts[index];
      if (prior.length != key.size()) continue;
      if (!work.take(key.size())) return false;
      if (__builtin_memcmp(cache.keys.data() + prior.key, key.data(), sizeof(uint64_t) * key.size()))
        continue;
      ch = prior;
      return true;
    }
    return build();
  }

  bool exterior(regional_mode mode) noexcept {
    if (!work.take(ch.variable) || !allowed.resize(ch.variable, err)) return false;
    buffer<uint16_t> values{memory, true};
    hierarchy_context context{tree, values, work};
    const bool hierarchy = mode == regional_mode::hierarchy || mode == regional_mode::match;
    if (hierarchy && (!work.take(tree.tips + tree.regions.size()) ||
                      !values.resize(tree.tips + tree.regions.size(), err))) return false;
    for (size_t s = 0; s < ch.variable; ++s) {
      const auto& col = input.columns[cache.columns[ch.columns + s]];
      if (!work.take(col.size)) return false;
      if (!hierarchy) {
        unsigned bases = mode == regional_mode::parent ? 15 : col.reference_mask;
        for (size_t i = 0; i < col.size; ++i) {
          const auto [rank, mask] = col.deviations[i];
          if (!((cut[rank / 64] >> (rank % 64)) & 1)) bases |= mask;
        }
        for (unsigned b = 1; b <= 8; b <<= 1)
          if (bases & b) allowed[s] |= uint16_t(1u << b);
        continue;
      }
      const auto ref = uint16_t(1u << col.reference_mask);
      if (!work.take(values.size())) return false;
      for (size_t k = 0; k < tree.tips; ++k) values[k] = ref;
      for (size_t i = 0; i < col.size; ++i)
        values[col.deviations[i].leaf] = uint16_t(1u << col.deviations[i].mask);
      for (size_t k = tree.tips; k < values.size(); ++k)
        if (!context.combine(k, SIZE_MAX, 0, values[k])) return false;
      // Reverse the path from the reference through every containing
      // clade. Each step replaces its path child by the incoming message.
      auto domain = ref;
      for (size_t k = path.size(); k-- > 1;)
        if (!context.combine(path[k], path[k - 1], domain, domain)) return false;
      if (!domain) return invalid("empty exterior domain");
      allowed[s] = domain;
    }
    return true;
  }

  bool match(entry& result) noexcept {
    const auto& common = cache.entries[result.common];
    const auto& original = cache.charts[common.chart];
    if (common.mode != regional_mode::hierarchy) return invalid("expected common hierarchy");
    if (!work.take(words + ch.variable)) return false;
    if (common.variable != ch.variable ||
        __builtin_memcmp(cache.keys.data() + original.key, cut, words * sizeof(uint64_t)))
      return invalid("regional filter concerns a different cut");
    for (size_t s = 0; s < ch.variable; ++s)
      if (allowed[s] & ~cache.domains[common.domains + s])
        return invalid("regional filter omits a possible continuation");
    for (size_t i = 0; i < ch.count; ++i) {
      auto& target = cache.rows[result.begin + i];
      bool found{};
      for (size_t j = 0; j < common.count; ++j) {
        if (!work.take(1 + ch.variable)) return false;
        const auto& witness = cache.rows[common.begin + j];
        if (witness.score != target.score) continue;
        if (ch.variable && __builtin_memcmp(cache.states.data() + cache.nodes[target.node].states,
                                         cache.states.data() + cache.nodes[witness.node].states,
                                         ch.variable)) continue;
        target.rival = witness.rival;
        target.gap = witness.gap;
        target.keep = witness.keep;
        found = true;
        break;
      }
      if (!found) return invalid("regional response absent from common hierarchy");
    }
    return true;
  }

  bool exact_parent(entry& result) noexcept {
    // Reuse the A13 arbitrary-parent solver for this diagnostic. Unlike
    // pairwise dominance the winning rival can vary with parent choice.
    conditional_cache test{job};
    conditional_cache::entry sample{.count = ch.count};
    test.basis.sites = ch.variable;
    if (!test.math.literal(ch.total, sample.refinements)) return false;
    for (size_t i = 0; i < ch.count; ++i) {
      const auto& n = cache.nodes[ch.begin + i];
      conditional_cache::profile profile{.score = n.score};
      if (!test.math.literal(n.trees, profile.ways) || !push(job, test.rows, profile)) return false;
      for (size_t j = 0; j < ch.variable; ++j)
        if (!push(job, test.states, cache.states[n.states + j])) return false;
    }
    if (!parent_witnesses(test, sample)) return false;
    for (size_t i = 0; i < ch.count; ++i)
      cache.rows[result.begin + i].keep = !test.rows[i].dominated;
    return true;
  }

  bool classify(entry& result) noexcept {
    // Penalty columns are 0/1 on each exterior domain. Move a constant
    // mismatch into the price. Each remaining column now has a zero.
    buffer<uint16_t> penalties{memory, true};
    buffer<uint64_t> prices{memory, true};
    uint16_t disjoint[16]{};
    if (!work.take(225)) return false;
    for (unsigned x = 1; x < 16; ++x)
      for (unsigned y = 1; y < 16; ++y)
        if (!(x & y)) disjoint[x] |= uint16_t(1u << y);
    for (size_t i = 0; i < ch.count; ++i) {
      const auto& n = cache.nodes[ch.begin + i];
      auto price = n.score;
      for (size_t j = 0; j < ch.variable; ++j) {
        auto p = uint16_t(allowed[j] & disjoint[cache.states[n.states + j]]);
        if (p == allowed[j]) {
          ++price;
          p = 0;
        }
        if (!push(job, penalties, p)) return false;
      }
      if (!push(job, prices, price)) return false;
    }
    if (result.mode == regional_mode::match && !match(result)) return false;
    if (result.mode == regional_mode::parent && !exact_parent(result)) return false;
    for (size_t i = 0; i < ch.count; ++i) {
      auto& target = cache.rows[result.begin + i];
      bool first = true, cheap = true, first_kept = true;
      for (size_t j = 0; j < ch.count; ++j) {
        if (!work.take(1 + ch.variable)) return false;
        if (i == j) continue;
        uint64_t advantage{};
        bool equal = true;
        for (size_t s = 0; s < ch.variable; ++s) {
          const auto a = penalties[i * ch.variable + s];
          const auto b = penalties[j * ch.variable + s];
          advantage += (b & ~a) != 0;
          equal &= a == b;
        }
        if (equal) {
          first &= j > i;
          cheap &= prices[j] >= prices[i];
          first_kept &= j > i || !cache.rows[result.begin + j].keep;
        }
        // Every possible gain over this rival needs a private site. A
        // strict gap witnesses loss even in the enlarged product domain.
        if (result.mode != regional_mode::match && target.rival == SIZE_MAX &&
            prices[i] > prices[j] + advantage) {
          if (result.mode == regional_mode::parent && target.keep)
            return invalid("inconsistent parent witness");
          target.rival = result.begin + j;
          target.gap = prices[i] - prices[j] - advantage;
          target.keep = false;
        }
      }
      result.functions += first;
      result.winning_functions += first_kept && target.keep;
      if (cheap) result.cheap_trees += target.trees;
      if (target.keep) {
        result.kept += target.trees;
        ++result.winning_vectors;
      }
    }
    return result.kept || result.mode == regional_mode::match || invalid("no undominated region");
  }

  bool solve(symbolic_masks required, symbolic_masks banned, regional_mode mode,
             size_t& id, size_t common) noexcept {
    if ((mode == regional_mode::match ? common >= cache.entries.size() : common != SIZE_MAX))
      return invalid("wrong regional filter address");
    if (!prepare(required, banned) || !lookup() || !exterior(mode)) return false;
    // The projected domains are the complete exterior input to this
    // comparison. Changing an ancestor cannot reuse a stale response.
    for (size_t k = 0; k < cache.entries.size(); ++k) {
      if (!work.take()) return false;
      const auto& prior = cache.entries[k];
      if (prior.chart != index || prior.mode != mode || prior.common != common) continue;
      if (!work.take(ch.variable)) return false;
      if (ch.variable && __builtin_memcmp(cache.domains.data() + prior.domains,
                                         allowed.data(), sizeof(uint16_t) * ch.variable)) continue;
      id = k;
      ++cache.hits;
      return true;
    }
    entry result{index, cache.rows.size(), ch.count, ch.variable, cache.domains.size(),
                 common, mode, ch.total};
    for (auto v : allowed)
      if (!push(job, cache.domains, v)) return false;
    for (size_t i = 0; i < ch.count; ++i) {
      const auto& n = cache.nodes[ch.begin + i];
      if (!push(job, cache.rows, row{.score = n.score, .trees = n.trees, .node = ch.begin + i,
                                     .chart = index, .keep = true})) return false;
    }
    if (!classify(result)) return false;
    id = cache.entries.size();
    return push(job, cache.entries, result);
  }
};

}  // namespace

bool regional_cache::solve(symbolic_masks required, symbolic_masks banned, const uint64_t* cut,
                           regional_mode mode, size_t& id, size_t common) noexcept {
  builder b{*this, cut};
  if (!b.solve(required, banned, mode, id, common)) return false;
  // Retain every request, including hits. A reused response must be
  // checkable in each of the contexts which consumed it. Consecutive
  // requests for different cuts normally have identical input masks.
  request record{id, requests.size(), inputs.size(), required.count, banned.count};
  const auto nr = words * required.count, nb = words * banned.count;
  if (!requests.empty()) {
    const auto& prior = requests[requests.size() - 1];
    if (!job.work.take(nr + nb)) return false;
    if (prior.required == required.count && prior.banned == banned.count &&
        (!nr || !__builtin_memcmp(inputs.data() + prior.offset, required.data, nr * sizeof(uint64_t))) &&
        (!nb || !__builtin_memcmp(inputs.data() + prior.offset + nr, banned.data, nb * sizeof(uint64_t)))) {
      record.premise = prior.premise;
      record.offset = prior.offset;
      return push(job, requests, record);
    }
  }
  for (size_t i = 0; i < nr; ++i)
    if (!push(job, inputs, required.data[i])) return false;
  for (size_t i = 0; i < nb; ++i)
    if (!push(job, inputs, banned.data[i])) return false;
  return push(job, requests, record);
}

uint8_t regional_cache::root_mask(size_t row_id, size_t site) const noexcept {
  const auto& r = rows[row_id];
  const auto& ch = charts[r.chart];
  size_t lo{}, hi{ch.variable};
  while (lo < hi) {
    const auto mid = lo + (hi - lo) / 2;
    if (columns[ch.columns + mid] < site) lo = mid + 1;
    else hi = mid;
  }
  if (lo < ch.variable && columns[ch.columns + lo] == site)
    return states[nodes[r.node].states + lo];
  return observed(input.columns[site], ch.ranks[0]);
}

bool regional_cache::histogram(size_t id, size_t site, uint64_t (&out)[16]) noexcept {
  if (id >= entries.size() || site >= input.sites)
    return fail(job.err, errc::invalid_graph, id, "invalid regional histogram");
  const auto& e = entries[id];
  if (!job.work.take(16 + 130 * e.count)) return false;
  for (auto& v : out) v = 0;
  for (size_t j = e.begin; j < e.begin + e.count; ++j)
    if (rows[j].keep) out[root_mask(j, site)] += rows[j].trees;
  return true;
}

bool regional_cache::forced(size_t id, buffer<uint64_t>& out) noexcept {
  if (id >= entries.size() || !entries[id].kept)
    return fail(job.err, errc::invalid_graph, id, "no retained regional witnesses");
  const auto& e = entries[id];
  if (!job.work.take(e.count)) return false;
  size_t first = e.begin;
  while (!rows[first].keep) ++first;
  const auto& n = nodes[rows[first].node];
  for (size_t i = 0; i < n.count; ++i) {
    bool all = true;
    if (!job.work.take(16 * e.count)) return false;
    for (size_t j = first + 1; j < e.begin + e.count; ++j)
      if (rows[j].keep && !contains(nodes[rows[j].node], n.must[i])) {
        all = false;
        break;
      }
    if (all && !append_mask(*this, charts[e.chart], n.must[i], out)) return false;
  }
  return true;
}

bool regional_cache::representative(size_t row_id, buffer<uint64_t>& out) noexcept {
  if (row_id >= rows.size())
    return fail(job.err, errc::invalid_graph, row_id, "missing regional witness");
  const auto& r = rows[row_id];
  const auto& ch = charts[r.chart];
  auto walk = [&](this auto&& self, size_t index) noexcept -> bool {
    const auto& n = nodes[index];
    if (!n.first) return true;
    const auto& branch = splits[n.first - 1];
    return self(branch.left) && self(branch.right) && append_mask(*this, ch, n.mask, out);
  };
  return walk(r.node);
}

bool regional_cache::write() noexcept {
  return job.artifact("/regional-inputs.tsv", [&](byte_sink sink) noexcept {
    auto masks = [&](size_t offset, size_t n) noexcept {
      if (!sink.write("\t")) return false;
      for (size_t i = 0; i < n; ++i)
        if (!job.work.take(words) || (i && !sink.write(",")) ||
            !write_mask(sink, inputs.data() + offset + i * words, words)) return false;
      return n || sink.write("-");
    };
    if (!sink.write("call\tentry\tpremise\trequired\tbanned\n")) return false;
    for (size_t i = 0; i < requests.size(); ++i) {
      const auto& r = requests[i];
      if (!job.work.take(5) || !write_uint(sink, i + 1) || !sink.write("\t") ||
          !write_uint(sink, r.entry + 1) || !sink.write("\t") || !write_uint(sink, r.premise + 1))
        return false;
      if (r.premise == i) {
        if (!masks(r.offset, r.required) || !masks(r.offset + r.required * words, r.banned)) return false;
      } else if (!sink.write("\t-\t-")) return false;
      if (!sink.write("\n")) return false;
    }
    return true;
  }) && job.artifact("/regional.tsv", [&](byte_sink sink) noexcept {
    auto number = [&](uint64_t n) noexcept { return sink.write("\t") && write_uint(sink, n); };
    if (!sink.write("entry\tchart\tcut\tmode\tcommon\trow\tnode\tscore\ttrees\tstatus\trival\tgap\n"))
      return false;
    for (size_t k = 0; k < entries.size(); ++k) {
      const auto& e = entries[k];
      const auto& ch = charts[e.chart];
      const char* mode = e.mode == regional_mode::match ? "\tmatch" :
                         e.mode == regional_mode::parent ? "\tparent" :
                         e.mode == regional_mode::palette ? "\tpalette" : "\thierarchy";
      for (size_t i = e.begin; i < e.begin + e.count; ++i) {
        const auto& p = rows[i];
        if (!job.work.take(12 + words) || !write_uint(sink, k + 1) || !number(e.chart + 1) ||
            !sink.write("\t") || !write_mask(sink, keys.data() + ch.key, words) ||
            !sink.write(mode) || !number(e.common == SIZE_MAX ? 0 : e.common + 1) ||
            !number(i + 1) || !number(p.node + 1) || !number(p.score) || !number(p.trees) ||
            !sink.write(p.keep ? "\tkeep" : p.rival == SIZE_MAX ? "\tcovered" : "\tstrict") ||
            !number(p.rival == SIZE_MAX ? 0 : p.rival + 1) || !number(p.gap) ||
            !sink.write("\n")) return false;
      }
    }
    return true;
  }) && job.artifact("/regional-rules.tsv", [&](byte_sink sink) noexcept {
    auto number = [&](uint64_t n) noexcept { return sink.write("\t") && write_uint(sink, n); };
    if (!sink.write("chart\tnode\tmask\tscore\ttrees\tsplits\n")) return false;
    for (size_t k = 0; k < charts.size(); ++k) {
      const auto& ch = charts[k];
      for (size_t i = ch.start; i < ch.begin + ch.count; ++i) {
        const auto& n = nodes[i];
        const uint64_t mask = n.mask;
        if (!job.work.take(6) || !write_uint(sink, k + 1) || !number(i + 1) ||
            !sink.write("\t") || !write_mask(sink, &mask, 1) || !number(n.score) ||
            !number(n.trees) || !sink.write("\t")) return false;
        if (!n.first && !sink.write("-")) return false;
        for (auto j = n.first; j; j = splits[j - 1].next) {
          const auto& r = splits[j - 1];
          if (!job.work.take(3) || (j != n.first && !sink.write(",")) ||
              !write_uint(sink, r.left + 1) || !sink.write("/") || !write_uint(sink, r.right + 1))
            return false;
        }
        if (!sink.write("\n")) return false;
      }
    }
    return true;
  });
}

}  // namespace matsen::larch3::family_commands
