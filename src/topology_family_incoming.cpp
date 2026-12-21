#include "topology_family_incoming.hpp"

namespace matsen::larch3::family_commands {
namespace {

template <class T>
bool push(run& job, buffer<T>& out, T value) noexcept {
  return job.work.take() && (out.size() < out.capacity() || job.work.take(out.size())) &&
         out.push(value, job.err);
}

// A named binary topology determines exactly one response. The number
// of such topologies on at most 20 tips is bounded by 37!! < 2^73,
// including during products and the addition of disjoint tied classes.
using ways = __uint128_t;
struct profile {
  ways trees{};
  uint64_t score{};
  size_t head{};
};
struct cell {
  size_t begin{}, count{};
};
struct rule {
  size_t a, b, next;
};

bool store(family_math& math, ways count, natural& out) noexcept {
  if (!math.literal(uint64_t(count), out)) return false;
  if (const auto high = uint64_t(count >> 64)) {
    natural addend{}, radix{};
    if (!math.literal(high, addend) || !math.literal(uint64_t{1} << 32, radix) ||
        !math.mul(addend, radix, addend) || !math.mul(addend, radix, addend) ||
        !math.add(out, addend, out)) return false;
  }
  return true;
}

struct inside_chart {
  conditional_cache& cache;
  topology_bound_input input;
  symbolic_masks bans;
  uint64_t& joins;
  run& job{cache.job};
  memory_budget& memory{job.memory};
  topology_bound_meter& work{job.work};
  error& err{job.err};
  family_math math{memory, work, job.opts.max_limbs, 0, err};
  symbolic_result tree{memory};
  size_t width{}, variable{};
  buffer<uint8_t> fixed{memory, true};
  buffer<uint64_t> packed{memory, true}, candidate{memory, true}, labels{memory, true};
  buffer<cell> subtree{memory, true}, cells{memory, true};
  buffer<profile> rows{memory, true};
  buffer<size_t> index{memory, true};
  buffer<rule> rules{memory, true};

  bool invalid(const char* msg) noexcept { return fail(err, errc::invalid_graph, tree.tips, msg); }

  // With the stem open, even one private deviation can affect a response.
  // Drop only columns with the same observed base at every interior tip.
  bool prepare() noexcept {
    if (!work.take(input.sites) || !fixed.resize(input.sites, err)) return false;
    for (size_t s = 0; s < input.sites; ++s) {
      const auto& col = input.columns[s];
      if (!work.take(col.size)) return false;
      unsigned seen = col.size == tree.tips ? 0 : col.reference_mask;
      for (size_t i = 0; i < col.size; ++i) seen |= col.deviations[i].mask;
      if (__builtin_popcount(seen) == 1) fixed[s] = uint8_t(seen);
      else ++variable;
    }
    width = variable ? 1 + (variable - 1) / 16 : 1;
    const auto n = tree.tips + tree.regions.size();
    if (!work.take(width) || !candidate.resize(width, err) || !work.take(tree.tips * width) ||
        !packed.resize(tree.tips * width, err) || !work.take(n) || !subtree.resize(n, err))
      return false;
    // The unused nibbles are all A and never contribute a mismatch.
    for (auto& v : packed) v = 0x1111111111111111ULL;
    for (size_t i = 0; i < tree.tips; ++i) {
      subtree[i] = {i, 1};
      if (!push(job, rows, profile{1, 0})) return false;
    }
    size_t slot{};
    if (!work.take(input.sites)) return false;
    for (size_t s = 0; s < input.sites; ++s) {
      if (fixed[s]) continue;
      const auto& col = input.columns[s];
      if (!work.take(tree.tips) || !work.take(col.size)) return false;
      const size_t shift = 4 * (slot % 16);
      size_t next{};
      for (size_t i = 0; i < tree.tips; ++i) {
        const auto m = next < col.size && col.deviations[next].leaf == i
                           ? col.deviations[next++].mask : col.reference_mask;
        auto& dst = packed[i * width + slot / 16];
        dst = (dst & ~(uint64_t{15} << shift)) | (uint64_t{m} << shift);
      }
      ++slot;
    }
    return true;
  }

  // Retain the minimum internal cost and every named tie at each exact
  // vector of Fitch sets. A more expensive copy has the same response
  // to every possible parent state, so it cannot attain a conditional tie.
  bool link(size_t id, size_t a, size_t b) noexcept {
    if (!cache.responses) return true;
    if (!push(job, rules, rule{a, b, rows[id].head})) return false;
    rows[id].head = rules.size();
    return true;
  }

  bool insert(cell& out, profile p, size_t a, size_t b) noexcept {
    size_t begin{}, end = index.size();
    while (begin < end) {
      if (!work.take(width)) return false;
      const auto mid = begin + (end - begin) / 2;
      const auto id = index[mid];
      const auto cmp = __builtin_memcmp(packed.data() + id * width, candidate.data(),
                                        width * sizeof(uint64_t));
      if (!cmp) {
        auto& old = rows[id];
        if (p.score > old.score) return true;
        // A better fit replaces the entire list of more costly joins.
        // No subsequent cell can refer to this one before it is final.
        if (p.score < old.score) old = p;
        else old.trees += p.trees;
        return link(id, a, b);
      }
      if (cmp < 0) begin = mid + 1;
      else end = mid;
    }
    const auto id = rows.size();
    if (!work.take(index.size() - begin) || !push(job, index, id) || !push(job, rows, p)) return false;
    for (size_t i = index.size() - 1; i > begin; --i) index[i] = index[i - 1];
    index[begin] = id;
    for (auto v : candidate)
      if (!push(job, packed, v)) return false;
    ++out.count;
    return link(id, a, b);
  }

  bool join(cell& out, size_t a, size_t b) noexcept {
    if (!work.take() || !work.take(width)) return false;
    ++joins;
    uint64_t cost = rows[a].score + rows[b].score;
    for (size_t w = 0; w < width; ++w) {
      const auto x = packed[a * width + w], y = packed[b * width + w];
      const auto common = x & y;
      // Adding seven to the low three bits cannot carry out of a nibble.
      // Its high bit then signals a match in at least one of those bits.
      constexpr uint64_t low = 0x7777777777777777ULL, high = 0x8888888888888888ULL;
      const auto changed = ~(common | ((common & low) + low)) & high;
      candidate[w] = common | ((x | y) & ((changed >> 3) * 15));
      cost += __builtin_popcountll(changed);
    }
    return insert(out, {rows[a].trees * rows[b].trees, cost}, a, b);
  }

  bool region(size_t r) noexcept {
    const auto [begin, count] = tree.regions[r];
    if (count > (cache.responses ? 12u : 11u))
      return invalid("conditional junction exceeds local arity limit");
    const auto extent = size_t{1} << count;
    cells.clear();
    labels.clear();
    if (!work.take(2 * extent) || !cells.resize(extent, err) || !labels.resize(extent, err)) return false;
    for (size_t m = 1; m < extent; ++m) {
      const auto child = tree.children[begin + size_t(__builtin_ctzll(m))];
      const auto other = m & (m - 1);
      labels[m] = labels[other] | (child < tree.tips ? uint64_t{1} << child : tree.masks[child - tree.tips]);
      auto& dest = cells[m];
      if (!other) {
        dest = subtree[child];
        continue;
      }
      if (!work.take(bans.count)) return false;
      bool banned{};
      for (size_t j = 0; j < bans.count; ++j) banned |= bans.data[j] == labels[m];
      if (banned) continue;
      index.clear();
      dest.begin = rows.size();
      // One orientation per unordered split of this named subset.
      for (size_t left = (m - 1) & m; left > m - left; left = (left - 1) & m) {
        if (!work.take()) return false;
        const auto a = cells[left], b = cells[m - left];
        if (!a.count || !b.count) continue;
        for (size_t i = 0; i < a.count; ++i)
          for (size_t j = 0; j < b.count; ++j)
            if (!join(dest, a.begin + i, b.begin + j)) return false;
      }
    }
    subtree[tree.tips + r] = cells[extent - 1];
    return true;
  }

  // Each emitted node is one (named subset, Fitch vector) at its
  // cheapest score. A binary tree uniquely determines its unordered
  // split and the two child vectors, so alternatives are disjoint.
  // The root profile index links to inside.tsv and the parent witness.
  bool grammar(cell root, const conditional_cache::entry& entry) noexcept {
    struct node {
      uint64_t mask{};
      size_t id{};
    };
    buffer<node> nodes{memory, true};
    buffer<char> digits{memory, true};
    if (!work.take(rows.size()) || !nodes.resize(rows.size(), err)) return false;
    // Drop unused intermediate responses, including any deriving only
    // superseded scores. Preserve all root responses for the audit.
    for (size_t i = rows.size(); i--;) {
      if (i < root.begin && !nodes[i].id) continue;
      nodes[i].id = 1;
      for (auto k = rows[i].head; k; k = rules[k - 1].next) {
        if (!work.take()) return false;
        const auto& r = rules[k - 1];
        if (r.a >= i || r.b >= i) return invalid("noncausal conditional production");
        nodes[r.a].id = nodes[r.b].id = 1;
      }
    }
    auto sink = cache.grammar;
    auto number = [&](uint64_t n) noexcept { return sink.write("\t") && write_uint(sink, n); };
    size_t emitted{};
    if (!work.take(rows.size())) return false;
    for (size_t i = 0; i < rows.size(); ++i) {
      auto& out = nodes[i];
      if (!out.id) continue;
      out.id = ++emitted;
      const auto root_id = i >= root.begin ? i - root.begin + 1 : 0;
      if (root_id) cache.rows[entry.begin + root_id - 1].node = out.id;
      const auto mark = math.checkpoint();
      natural n{};
      digits.clear();
      if (!store(math, rows[i].trees, n) || !math.decimal(n, digits) || !math.rewind(mark)) return false;
      auto write = [&](size_t left, size_t right) noexcept {
        return work.take(8) && write_uint(sink, entry.box) && number(out.id) && sink.write("\t") &&
               write_mask(sink, &out.mask, 1) && number(rows[i].score) && sink.write("\t") &&
               sink.write({digits.data(), digits.size()}) && number(root_id) &&
               number(left) && number(right) && sink.write("\n");
      };
      if (i < tree.tips) {
        out.mask = uint64_t{1} << i;
        if (!write(0, 0)) return false;
        continue;
      }
      ways count{};
      for (auto k = rows[i].head; k; k = rules[k - 1].next) {
        const auto& r = rules[k - 1];
        const auto a = nodes[r.a], b = nodes[r.b];
        const auto parent = a.mask | b.mask;
        if (!a.mask || !b.mask || (a.mask & b.mask) || (out.mask && parent != out.mask))
          return invalid("inconsistent conditional production");
        out.mask = parent;
        count += rows[r.a].trees * rows[r.b].trees;
        if (!write(a.id, b.id)) return false;
      }
      if (count != rows[i].trees || (root_id && out.mask != (uint64_t{1} << tree.tips) - 1))
        return invalid("inconsistent conditional subtree count");
    }
    return true;
  }

  bool solve(symbolic_masks required, conditional_cache::entry& entry) noexcept {
    if (input.leaves < 2 || input.leaves > 20 || input.sites > UINT64_MAX / 20)
      return invalid("invalid local profile dimensions");
    if (!symbolic(input.leaves, &required, 1, {}, math, memory, work, tree, err) || !prepare())
      return false;
    for (size_t r = 0; r < tree.regions.size(); ++r)
      if (!region(r)) return false;
    const auto root = subtree[subtree.size() - 1];
    if (!root.count) return invalid("empty local response family");
    entry.begin = cache.rows.size();
    entry.count = root.count;
    entry.variable = variable;
    for (size_t i = 0; i < root.count; ++i) {
      const auto id = root.begin + i;
      conditional_cache::profile row{rows[id].score};
      if (!store(cache.math, rows[id].trees, row.ways) || !push(job, cache.rows, row)) return false;
      size_t slot{};
      for (auto v : fixed) {
        if (!v) {
          v = uint8_t((packed[id * width + slot / 16] >> (4 * (slot % 16))) & 15);
          ++slot;
        }
        if (!push(job, cache.states, v)) return false;
      }
    }
    return !cache.responses || (grammar(root, entry) && parent_witnesses(cache, entry));
  }
};

struct message {
  uint64_t cost{};
  unsigned states{};
};

struct exterior_chart {
  run& job;
  const symbolic_result& tree;
  buffer<message> nodes{job.memory, true};
  buffer<size_t> path{job.memory, true};
  unsigned hits[16]{};

  // Relax binary choices independently at each column and ignore exterior
  // bans. A connecting palette must visit at least one preferred state per
  // branch, paying at least its cardinality minus one. Requiring a state
  // outside every minimum palette incurs at least one more change.
  bool combine(size_t node, size_t omit, message& value) noexcept {
    const auto [begin, count] = tree.regions[node - tree.tips];
    if (!job.work.take(count + 15)) return false;
    unsigned allowed = omit == SIZE_MAX ? 0xfffe : hits[value.states];
    for (size_t j = 0; j < count; ++j) {
      const auto child = tree.children[begin + j];
      if (child == omit) continue;
      value.cost += nodes[child].cost;
      allowed &= hits[nodes[child].states];
    }
    unsigned best = 5;
    for (unsigned p = 1; p < 16; ++p) {
      if (!(allowed & (1u << p))) continue;
      const auto rank = unsigned(__builtin_popcount(p));
      if (rank < best) {
        best = rank;
        value.states = 0;
      }
      if (rank == best) value.states |= p;
    }
    value.cost += best - 1;
    return true;
  }

  bool solve(topology_bound_input input, size_t region, buffer<uint8_t>& states, uint64_t& base,
             bool interior = false) noexcept {
    auto& work = job.work;
    if (region >= tree.regions.size())
      return fail(job.err, errc::invalid_graph, region, "invalid response region");
    if (!work.take(225)) return false;
    for (unsigned s = 1; s < 16; ++s)
      for (unsigned p = 1; p < 16; ++p)
        if (s & p) hits[s] |= 1u << p;
    if (!work.take(input.sites) || !states.resize(input.sites, job.err) ||
        !work.take(tree.tips + tree.regions.size()) ||
        !nodes.resize(tree.tips + tree.regions.size(), job.err)) return false;

    const auto* key = tree.masks.data() + region * tree.words;
    for (size_t r = region; !interior && r < tree.regions.size(); ++r) {
      if (!work.take(tree.words)) return false;
      uint64_t extra{};
      for (size_t w = 0; w < tree.words; ++w) extra |= key[w] & ~tree.masks[r * tree.words + w];
      if (!extra && !push(job, path, tree.tips + r)) return false;
    }
    for (size_t s = 0; s < input.sites; ++s) {
      const auto& col = input.columns[s];
      if (!work.take(tree.tips) || !work.take(col.size)) return false;
      if (!col.reference_mask || col.reference_mask > 8 || (col.reference_mask & (col.reference_mask - 1)))
        return fail(job.err, errc::invalid_graph, s, "invalid exterior reference");
      for (size_t j = 0; j < tree.tips; ++j) nodes[j] = {0, col.reference_mask};
      for (size_t j = 0; j < col.size; ++j) {
        const auto d = col.deviations[j];
        if (d.leaf >= tree.tips || !d.mask || d.mask > 8 || (d.mask & (d.mask - 1)))
          return fail(job.err, errc::invalid_graph, s, "invalid exterior tip");
        nodes[d.leaf].states = d.mask;
      }
      const auto end = interior ? tree.tips + region + 1 : nodes.size();
      for (size_t j = tree.tips; j < end; ++j) {
        nodes[j] = {};
        if (!combine(j, SIZE_MAX, nodes[j])) return false;
      }
      // Walk from the UA toward the chosen subtree. At each ancestor
      // remove the path child and include the message from above. The
      // final vertex is the exterior endpoint. No stem is charged here.
      message above{0, col.reference_mask};
      if (interior) above = nodes[tree.tips + region];
      else
        for (size_t i = path.size(); i-- > 1;)
          if (!combine(path[i], path[i - 1], above)) return false;
      states[s] = uint8_t(above.states);
      if (!checked_add(base, above.cost, base))
        return fail(job.err, errc::overflow, s, "exterior score overflow");
    }
    return true;
  }
};

}  // namespace

bool incoming_profiles(conditional_cache& cache, topology_bound_input input, symbolic_masks required,
                       symbolic_masks banned, conditional_cache::entry& entry, uint64_t& joins) noexcept {
  inside_chart chart{cache, input, banned, joins};
  return chart.solve(required, entry);
}

bool exterior_response(run& job, topology_bound_input input, const symbolic_result& tree, size_t region,
                       buffer<uint8_t>& states, uint64_t& base) noexcept {
  exterior_chart chart{job, tree};
  return chart.solve(input, region, states, base);
}

bool clade_response(run& job, topology_bound_input input, const symbolic_result& tree, size_t region,
                    buffer<uint8_t>& states, uint64_t& base) noexcept {
  exterior_chart chart{job, tree};
  return chart.solve(input, region, states, base, true);
}

}  // namespace matsen::larch3::family_commands
