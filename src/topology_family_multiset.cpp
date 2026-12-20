#include "topology_family_multiset.hpp"

namespace matsen::family {
namespace {

// A cell contains the minimum score and all minimizing ways for each joint
// vector of Fitch sets. Two subtrees with the same vector react identically
// to every continuation, so a higher score at that vector can never tie.
// Each named topology determines its vector uniquely, even if it admits
// several optimal internal state assignments.
struct cell {
  size_t begin{}, count{};
};
struct profile {
  uint64_t score{};
  natural ways{};
};
struct unit {
  cell source;
  size_t copies, stride, digit, split;
  uint64_t minimum;
};
struct exclusion {
  const uint64_t* mask;
  size_t next;  // 1-based index, zero ends the list
};

struct chart_engine {
  topology_bound_input input;
  uint64_t upper;
  family_math& math;
  memory_budget& memory;
  topology_bound_meter& work;
  multiset_result& result;
  error& err;
  symbolic_result tree{memory};
  natural one{};
  size_t width{}, nodes{}, side{};
  buffer<size_t> active{memory, true};
  buffer<cell> subtree{memory, true}, cells{memory, true};
  buffer<profile> rows{memory, true};
  buffer<uint8_t> states{memory, true}, candidate{memory, true};
  buffer<unit> units{memory, true};
  buffer<natural> choose{memory, true};
  buffer<uint8_t> relaxed{memory, true}, cache{memory, true}, possible{memory, true};
  buffer<uint64_t> costs{memory, true};
  buffer<uint8_t> exterior{memory, true}, retire{memory, true}, outside_ref{memory, true};
  buffer<exclusion> exclusions{memory, true};
  buffer<size_t> heads{memory, true}, representatives{memory, true};
  uint16_t hits[16]{};
  uint64_t fixed{}, floor{};
  natural factor{};

  bool overflow(uint64_t at) noexcept {
    return fail(err, errc::overflow, at, "multiset chart extent or score overflows");
  }
  bool increase(uint64_t& a, uint64_t b) noexcept { return checked_add(a, b, a) || overflow(b); }
  template <class T>
  bool append(buffer<T>& values, const T& v) noexcept {
    return work.take() && (values.size() != values.capacity() || work.take(values.size())) &&
           values.push(v, err);
  }
  static bool concrete(uint8_t m) noexcept { return m && m < 16 && !(m & (m - 1)); }

  // Each feasible new clade is a union of whole children of exactly
  // one region, its least required ancestor. A partial overlap with
  // a child there makes the exclusion vacuous. Descendant restrictions
  // are already incorporated in that child's own score and count.
  bool locate(symbolic_masks forbidden, bool& impossible) noexcept {
    if (!forbidden.data || forbidden.count > SIZE_MAX / sizeof(uint64_t) / tree.words)
      return fail(err, errc::invalid_graph, 0, "invalid multiset exclusions");
    if (!work.take(tree.regions.size()) || !heads.resize(tree.regions.size(), err)) return false;
    for (size_t i = 0; i < forbidden.count; ++i) {
      if (!work.take(tree.words)) return false;
      const auto* key = forbidden.data + i * tree.words;
      size_t size{};
      for (size_t w = 0; w < tree.words; ++w) size += __builtin_popcountll(key[w]);
      if (size < 2 || size >= tree.tips ||
          (tree.tips % 64 && (key[tree.words - 1] >> (tree.tips % 64))))
        return fail(err, errc::invalid_graph, i, "expected proper forbidden clade");
      if (impossible) continue;
      for (size_t r = 0; r < tree.regions.size(); ++r) {
        if (!work.take(tree.words)) return false;
        const auto* parent = tree.masks.data() + r * tree.words;
        uint64_t outside{}, missing{};
        for (size_t w = 0; w < tree.words; ++w) {
          outside |= key[w] & ~parent[w];
          missing |= parent[w] & ~key[w];
        }
        if (outside) continue;
        if (!missing) {
          impossible = true;
          break;
        }
        bool crosses = false;
        const auto part = tree.regions[r];
        if (!work.take(part.count)) return false;
        for (size_t j = 0; j < part.count && !crosses; ++j) {
          const auto id = tree.children[part.begin + j];
          if (id < tree.tips) continue;
          if (!work.take(tree.words)) return false;
          const auto* child = tree.masks.data() + (id - tree.tips) * tree.words;
          uint64_t both{}, extra{};
          for (size_t w = 0; w < tree.words; ++w) {
            both |= key[w] & child[w];
            extra |= child[w] & ~key[w];
          }
          crosses = both && extra;
        }
        if (!crosses) {
          if (!append(exclusions, {key, heads[r]})) return false;
          heads[r] = exclusions.size();
        }
        break;
      }
    }
    return true;
  }

  bool representative(size_t child, size_t& tip) noexcept {
    if (child < tree.tips) {
      tip = child;
      return true;
    }
    const auto* mask = tree.masks.data() + (child - tree.tips) * tree.words;
    for (size_t w = 0; w < tree.words; ++w) {
      if (!work.take()) return false;
      if (mask[w]) {
        tip = w * 64 + size_t(__builtin_ctzll(mask[w]));
        return true;
      }
    }
    return fail(err, errc::invalid_graph, child, "empty multiset child");
  }

  static bool contains(const uint64_t* mask, size_t tip) noexcept {
    return (mask[tip / 64] >> (tip % 64)) & 1;
  }

  // A local exclusion contains all copies of each included type. Its
  // mixed-radix code therefore denotes just one named set. Suppress the
  // cell itself, so no enclosing split can ever reuse it as a subtree.
  bool exclude(size_t head) noexcept {
    for (; head; head = exclusions[head - 1].next) {
      if (!work.take(units.size())) return false;
      const auto* mask = exclusions[head - 1].mask;
      size_t code = 0;
      for (size_t i = 0; i < units.size(); ++i)
        if (contains(mask, representatives[i])) code += units[i].stride * units[i].copies;
      auto& c = cells[code];
      if (c.begin == SIZE_MAX) continue;  // Duplicate exclusion.
      if (!code || code == cells.size() - 1 || c.count)
        return fail(err, errc::invalid_graph, code, "invalid multiset exclusion code");
      c.begin = SIZE_MAX;
      if (!increase(result.pruned, 1)) return false;
    }
    return true;
  }

  bool observations() noexcept {
    buffer<uint64_t> mask{memory, true};
    if (!work.take(tree.words) || !mask.resize(tree.words, err)) return false;
    for (size_t s = 0; s < input.sites; ++s) {
      if (!work.take()) return false;
      const auto& col = input.columns[s];
      if (!concrete(col.reference_mask) || col.size > tree.tips || (col.size && !col.deviations))
        return fail(err, errc::invalid_graph, s + 1, "expected concrete multiset observations");
      if (!work.take(col.size)) return false;
      size_t counts[4]{};
      counts[__builtin_ctz(unsigned(col.reference_mask))] = tree.tips + 1 - col.size;
      for (size_t i = 0; i < col.size; ++i) {
        const auto d = col.deviations[i];
        if (!concrete(d.mask) || d.mask == col.reference_mask || d.leaf >= tree.tips ||
            (i && col.deviations[i - 1].leaf >= d.leaf))
          return fail(err, errc::invalid_graph, s + 1, "invalid multiset deviation");
        ++counts[__builtin_ctz(unsigned(d.mask))];
      }
      unsigned distinct = 0, repeated = 0;
      for (auto n : counts) {
        distinct += n > 0;
        repeated += n > 1;
      }
      // Include the UA among terminals. With at most one repeated state
      // every binary topology attains the palette floor. A binary site
      // whose nonreference tips form a required clade also has a fixed
      // score, since one change on the clade's stem suffices.
      bool settled = repeated <= 1;
      if (!settled && distinct == 2) {
        if (!work.take(tree.words) || !work.take(col.size)) return false;
        for (auto& m : mask) m = 0;
        for (size_t i = 0; i < col.size; ++i) {
          const auto j = col.deviations[i].leaf;
          mask[j / 64] |= uint64_t{1} << (j % 64);
        }
        for (size_t i = 0; i < tree.regions.size(); ++i) {
          if (!work.take(tree.words)) return false;
          if (!__builtin_memcmp(mask.data(), tree.masks.data() + i * tree.words,
                                tree.words * sizeof(uint64_t))) {
            settled = true;
            break;
          }
        }
      }
      if (settled) {
        if (!increase(result.constant, distinct - 1)) return false;
      } else if (!append(active, s))
        return false;
    }
    result.active = width = active.size();
    return true;
  }

  // Relax a multifurcation independently per character. The cheapest
  // connecting palette meets each child Fitch set and pays |palette|-1.
  // A missed set can be met by adding one state in place of its attachment
  // fee. Conversely, group children by their chosen palette state and join
  // those groups using one change per additional state. Union all optimal
  // palettes for the cheapest possible response to the parent. An exterior
  // state outside that union costs at least one additional change.
  // A 15-bit key records the distinct nonempty child sets.
  bool summarize(uint16_t key, uint8_t& set, uint64_t& score) noexcept {
    auto& packed = cache[key];
    if (!packed) {
      if (!work.take(15)) return false;
      unsigned best = 5, allowed = 0;
      for (unsigned m = 1; m <= 15; ++m) {
        if ((hits[m] & key) != key) continue;
        const auto cost = unsigned(__builtin_popcount(m)) - 1;
        if (cost < best) {
          best = cost;
          allowed = m;
        } else if (cost == best)
          allowed |= m;
      }
      packed = uint8_t((best << 4) | allowed);
    }
    set = packed & 15;
    return increase(score, packed >> 4);
  }

  // Relaxed inside and outside messages for each required block. A child
  // exterior consists of the parent exterior and all siblings.
  bool message(size_t parent, size_t omit, size_t target) noexcept {
    const auto part = tree.regions[parent - tree.tips];
    if (!work.take(part.count)) return false;
    auto& score = costs[target];
    if (omit != SIZE_MAX) score = costs[nodes + parent];
    for (size_t i = 0; i < part.count; ++i) {
      const auto id = tree.children[part.begin + i];
      if (id != omit && !increase(score, costs[id])) return false;
    }
    for (size_t s = 0; s < width; ++s) {
      if (!work.take(part.count + 1)) return false;
      uint16_t key = 0;
      if (omit != SIZE_MAX) key = uint16_t(1u << (relaxed[(nodes + parent) * width + s] - 1));
      for (size_t i = 0; i < part.count; ++i) {
        const auto id = tree.children[part.begin + i];
        if (id != omit) key |= uint16_t(1u << (relaxed[id * width + s] - 1));
      }
      if (!summarize(key, relaxed[target * width + s], score)) return false;
    }
    return true;
  }

  bool prepare() noexcept {
    nodes = tree.tips + tree.regions.size();
    if (nodes > SIZE_MAX / 2 / (width ? width : 1)) return overflow(nodes);
    const size_t keys = width ? 32768 : 0;
    if (!math.one(one) || !work.take(keys) || !cache.resize(keys, err) || !work.take(nodes * 2) ||
        !costs.resize(nodes * 2, err) || !work.take(nodes * 2 * width) ||
        !relaxed.resize(nodes * 2 * width, err) || !work.take(nodes) || !subtree.resize(nodes, err) ||
        !work.take(width * 4) || !candidate.resize(width, err) || !retire.resize(width, err) ||
        !outside_ref.resize(width, err) || !exterior.resize(width, err))
      return false;
    for (unsigned p = 1; p < 16; ++p)
      for (unsigned m = 1; m < 16; ++m)
        if (p & m) hits[p] |= uint16_t(1u << (m - 1));
    for (size_t s = 0; s < width; ++s) {
      const auto& col = input.columns[active[s]];
      if (!work.take(tree.tips) || !work.take(col.size)) return false;
      relaxed[(nodes * 2 - 1) * width + s] = col.reference_mask;
      for (size_t i = 0; i < tree.tips; ++i) relaxed[i * width + s] = col.reference_mask;
      for (size_t j = 0; j < col.size; ++j)
        relaxed[col.deviations[j].leaf * width + s] = col.deviations[j].mask;
    }
    for (size_t i = 0; i < tree.tips; ++i) {
      subtree[i] = {i, 1};
      if (!append(rows, {0, one})) return false;
      for (size_t s = 0; s < width; ++s)
        if (!append(states, relaxed[i * width + s])) return false;
    }
    for (size_t v = tree.tips; v < nodes; ++v)
      if (!message(v, SIZE_MAX, v)) return false;
    for (size_t v = nodes; v-- > tree.tips;) {
      const auto part = tree.regions[v - tree.tips];
      if (!work.take(part.count)) return false;
      for (size_t i = 0; i < part.count; ++i) {
        const auto child = tree.children[part.begin + i];
        if (child >= tree.tips && !message(v, child, nodes + child)) return false;
      }
    }
    return true;
  }

  // A one-profile block supplies a fixed score and number of realizations
  // regardless of where it is used. Factor these out once. Blocks sharing
  // that response and the same membership in every local exclusion then
  // differ only by their identities, retained by binomials.
  // Multi-profile blocks remain separate, with their own costs and counts.
  bool group(size_t v) noexcept {
    units.clear();
    fixed = 0;
    factor = one;
    const auto part = tree.regions[v - tree.tips];
    const auto head = heads.empty() ? 0 : heads[v - tree.tips];
    representatives.clear();
    for (size_t i = 0; i < part.count; ++i) {
      if (!work.take()) return false;
      const auto id = tree.children[part.begin + i];
      const auto child = subtree[id];
      size_t tip{};
      if (head && !representative(id, tip)) return false;
      if (child.count == 1) {
        const auto p = rows[child.begin];
        if (!increase(fixed, p.score) || !math.mul(factor, p.ways, factor)) return false;
        bool matched = false;
        for (size_t j = 0; j < units.size(); ++j) {
          auto& t = units[j];
          if (!work.take()) return false;
          if (t.source.count != 1) continue;
          if (!work.take(width)) return false;
          if (width && __builtin_memcmp(states.data() + t.source.begin * width,
                                        states.data() + child.begin * width, width))
            continue;
          // Local exclusions never cut a child. One tip is sufficient
          // to compare its entire membership vector with the type's.
          size_t event = head;
          for (; event; event = exclusions[event - 1].next) {
            if (!work.take()) return false;
            const auto* mask = exclusions[event - 1].mask;
            if (contains(mask, tip) != contains(mask, representatives[j])) break;
          }
          if (event) continue;
          ++t.copies;
          matched = true;
          break;
        }
        if (matched) continue;
        if (!append(units, {{rows.size(), 1}, 1, 0, 0, 0, 0}) || !append(rows, {0, one})) return false;
        for (size_t s = 0; s < width; ++s)
          if (!append(states, states[child.begin * width + s])) return false;
      } else if (!append(units, {child, 1, 0, 0, 0, UINT64_MAX}))
        return false;
      if (head && !append(representatives, tip)) return false;
    }
    // Digit i selects 0..copies[i] blocks of its type. Code zero is empty,
    // extent-1 is the full region. Every strict submultiset has smaller code.
    size_t extent = 1, largest = 0;
    if (result.max_types < units.size()) result.max_types = units.size();
    possible.clear();
    for (auto& t : units) {
      t.stride = extent;
      if (extent > SIZE_MAX / (t.copies + 1)) return overflow(extent);
      extent *= t.copies + 1;
      if (largest < t.copies) largest = t.copies;
      for (size_t s = 0; s < width; ++s) {
        if (!work.take(t.source.count)) return false;
        uint8_t mask = 0;
        for (size_t j = 0; j < t.source.count; ++j) {
          const auto k = t.source.begin + j;
          mask |= states[k * width + s];
          if (rows[k].score < t.minimum) t.minimum = rows[k].score;
        }
        if (!append(possible, mask)) return false;
      }
    }
    if (result.max_cells < extent - 1) result.max_cells = extent - 1;
    if (!increase(result.cells, extent - 1)) return false;
    cells.clear();
    if (!work.take(extent) || !cells.resize(extent, err)) return false;
    for (const auto& t : units) cells[t.stride] = t.source;
    if (head && !exclude(head)) return false;
    const auto* region = tree.masks.data() + (v - tree.tips) * tree.words;
    for (size_t s = 0; s < width; ++s) {
      const auto& col = input.columns[active[s]];
      if (!work.take(1 + col.size)) return false;
      outside_ref[s] = 1;
      for (size_t j = 0; j < col.size; ++j) {
        const auto leaf = col.deviations[j].leaf;
        if (!(region[leaf / 64] & (uint64_t{1} << (leaf % 64)))) {
          outside_ref[s] = 0;
          break;
        }
      }
    }
    if (largest + 1 <= side) return true;
    side = largest + 1;
    if (side > SIZE_MAX / side) return overflow(side);
    choose.clear();
    if (!work.take(side * side) || !choose.resize(side * side, err)) return false;
    for (size_t n = 0; n < side; ++n) {
      choose[n * side] = choose[n * side + n] = one;
      for (size_t k = 1; k < n; ++k)
        if (!math.add(choose[(n - 1) * side + k - 1], choose[(n - 1) * side + k], choose[n * side + k]))
          return false;
    }
    return true;
  }

  // Allow every remaining block its cheapest cost and, independently,
  // any state in any response. Every real completion obeys this bound.
  bool lower(size_t v) noexcept {
    floor = result.constant;
    if (!increase(floor, fixed) || !increase(floor, costs[nodes + v]) || !work.take(units.size()))
      return false;
    for (const auto& t : units)
      if (t.digit < t.copies && !increase(floor, t.minimum)) return false;
    for (size_t s = 0; s < width; ++s) {
      if (!work.take(1 + units.size())) return false;
      const auto ref = input.columns[active[s]].reference_mask;
      uint16_t key = uint16_t(1u << (relaxed[(nodes + v) * width + s] - 1));
      retire[s] = outside_ref[s];
      for (size_t i = 0; i < units.size(); ++i) {
        if (units[i].digit == units[i].copies) continue;
        const auto allowed = possible[i * width + s];
        key |= uint16_t(1u << (allowed - 1));
        if (allowed != ref) retire[s] = 0;
      }
      if (!summarize(key, exterior[s], floor)) return false;
    }
    return true;
  }

  bool join(cell& dest, size_t a, size_t b, natural copies) noexcept {
    if (!work.take() || !work.take(width)) return false;
    ++result.joins;
    uint64_t score = rows[a].score;
    if (!increase(score, rows[b].score)) return false;
    uint64_t extra = 0;
    for (size_t s = 0; s < width; ++s) {
      const auto x = states[a * width + s], y = states[b * width + s];
      uint8_t z = x & y;
      if (!z) {
        z = x | y;
        if (!increase(score, 1)) return false;
      }
      // All exterior observations and unplaced block responses equal the
      // reference. Settle this attachment once, then forget the response.
      if (retire[s]) {
        const auto ref = input.columns[active[s]].reference_mask;
        if (!(z & ref) && !increase(score, 1)) return false;
        z = ref;
      }
      candidate[s] = z;
      extra += !(z & exterior[s]);
    }
    if (score > upper - floor || extra > upper - floor - score) return true;
    size_t id = dest.begin;
    for (; id < rows.size(); ++id) {
      if (!work.take(width)) return false;
      if (!width || !__builtin_memcmp(states.data() + id * width, candidate.data(), width)) break;
    }
    if (id < rows.size() && rows[id].score < score) return true;
    natural ways{};
    if (!math.mul(rows[a].ways, rows[b].ways, ways) || !math.mul(ways, copies, ways)) return false;
    if (id == rows.size()) {
      if (!append(rows, {score, ways})) return false;
      for (auto m : candidate)
        if (!append(states, m)) return false;
      ++dest.count;
    } else if (rows[id].score == score) {
      if (!math.add(rows[id].ways, ways, rows[id].ways)) return false;
    } else
      rows[id] = {score, ways};
    return true;
  }

  bool fill(size_t v, size_t code) noexcept {
    auto& dest = cells[code];
    if (dest.count || dest.begin == SIZE_MAX) return true;
    dest.begin = rows.size();
    size_t pivot = units.size();
    if (!work.take(units.size())) return false;
    for (size_t i = 0; i < units.size(); ++i) {
      auto& t = units[i];
      t.digit = code / t.stride % (t.copies + 1);
      if (pivot == units.size() && t.digit) pivot = i;
      t.split = 0;
    }
    if (!lower(v)) return false;
    if (floor > upper) return true;
    // Orient every unordered split by one distinguished named block in
    // the first nonempty type. Even equal half-vectors need no division.
    // For left counts k from cell counts n, select the other left labels
    // in C(n[p]-1,k[p]-1) ways at the pivot p and C(n[i],k[i]) elsewhere.
    // For four equal-response blocks, left sizes 1, 2, 3 give respectively
    // 1*3, 3*1 and 3*3 binary trees, totaling 15 distinct labeled topologies.
    // The subcell counts apply to any fixed choice of labels by symmetry.
    units[pivot].split = 1;
    size_t left = units[pivot].stride;
    while (left != code) {
      if (!work.take()) return false;
      const auto a = cells[left], b = cells[code - left];
      if (a.count && b.count) {
        natural ways = one;
        if (!work.take(units.size())) return false;
        for (size_t i = pivot; i < units.size(); ++i) {
          const auto& t = units[i];
          const size_t n = t.digit - (i == pivot), k = t.split - (i == pivot);
          if (k && k < n && !math.mul(ways, choose[n * side + k], ways)) return false;
        }
        for (size_t i = 0; i < a.count; ++i)
          for (size_t j = 0; j < b.count; ++j)
            if (!join(dest, a.begin + i, b.begin + j, ways)) return false;
      }
      for (size_t i = pivot; i < units.size(); ++i) {
        if (!work.take()) return false;
        auto& t = units[i];
        if (t.split < t.digit) {
          ++t.split;
          left += t.stride;
          break;
        }
        left -= (t.split - (i == pivot)) * t.stride;
        t.split = (i == pivot);
      }
    }
    return true;
  }

  bool run(symbolic_masks required, symbolic_masks forbidden) noexcept {
    if (!symbolic(tree.tips, &required, 1, {}, math, memory, work, tree, err) || !observations())
      return false;
    bool impossible{};
    if (forbidden.count && !locate(forbidden, impossible)) return false;
    if (impossible || result.constant > upper) return true;
    // At width zero only the combinatorics remain. Local exclusions
    // still require the same split recurrence and named multiplicities.
    if (!width && exclusions.empty()) {
      result.score = result.constant;
      result.count = tree.total;
      return true;
    }
    if (!prepare()) return false;
    for (size_t v = tree.tips; v < nodes; ++v) {
      if (!group(v)) return false;
      for (size_t code = 1; code < cells.size(); ++code) {
        if (!work.take() || !fill(v, code) || !increase(result.profiles, cells[code].count)) return false;
      }
      const auto last = cells[cells.size() - 1];
      if (!last.count) return true;
      for (size_t j = 0; j < last.count; ++j) {
        auto& p = rows[last.begin + j];
        if (!increase(p.score, fixed) || !math.mul(p.ways, factor, p.ways)) return false;
      }
      subtree[v] = last;
    }
    const auto root = subtree[nodes - 1];
    if (root.count != 1) return fail(err, errc::invalid_graph, root.count, "unsettled root profile");
    const auto& best = rows[root.begin];
    result.score = result.constant;
    if (!increase(result.score, best.score)) return false;
    result.count = best.ways;
    return true;
  }
};

}  // namespace

bool multiset_chart(topology_bound_input input, symbolic_masks required, uint64_t upper, family_math& math,
                    memory_budget& memory, topology_bound_meter& work, multiset_result& out,
                    error& err, symbolic_masks forbidden) noexcept {
  if (input.leaves > SIZE_MAX || (input.sites && !input.columns))
    return fail(err, errc::invalid_graph, 0, "invalid multiset observations");
  multiset_result result{};
  chart_engine engine{input, upper, math, memory, work, result, err};
  engine.tree.tips = size_t(input.leaves);
  if (!engine.run(required, forbidden) || !work.take(0)) return false;
  out = result;
  return true;
}

}  // namespace matsen::family
