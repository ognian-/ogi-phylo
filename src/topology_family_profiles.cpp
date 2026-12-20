#include "topology_family_profiles.hpp"
#include "topology_family_residual.hpp"

namespace matsen::family {
namespace {

struct message {
  uint64_t base{};
  unsigned states{};
  uint64_t at(unsigned x) const noexcept { return base + !(states & x); }
};
struct branch {
  message lower{}, star{};
  unsigned seen{}, repeated{}, exterior{};

  bool fixed() const noexcept {
    for (auto bits = exterior; bits; bits &= bits - 1) {
      const auto x = bits & -bits;
      if (lower.at(x) != star.at(x)) return false;
    }
    return true;
  }
};

struct profiler {
  topology_bound_input input;
  const symbolic_result& tree;
  symbolic_masks forbidden;
  family_math& math;
  memory_budget& memory;
  topology_bound_meter& work;
  error& err;
  bool boxes{};
  profile_report result{memory};
  buffer<branch> nodes{memory, true};
  buffer<uint8_t> variable{memory, true};
  buffer<size_t> classes{memory, true};
  buffer<uint64_t> scratch{memory, true}, local{memory, true};
  unsigned hits[16]{};
  size_t generation{};

  template <class T>
  bool push(buffer<T>& values, const T& value) noexcept {
    return work.take() && (values.size() < values.capacity() || work.take(values.size())) &&
           values.push(value, err);
  }

  bool invalid(size_t at, const char* message) noexcept {
    return fail(err, errc::invalid_graph, at, message);
  }

  uint64_t word(size_t child, size_t w) const noexcept {
    if (child < tree.tips) return child / 64 == w ? uint64_t{1} << (child % 64) : 0;
    return tree.masks[(child - tree.tips) * tree.words + w];
  }

  bool prepare() noexcept {
    const auto n = tree.tips, regions = tree.regions.size();
    if (tree.families != 1 || n < 2 || n > SIZE_MAX / 2 || n != input.leaves || !regions || regions >= n ||
        tree.words != (n - 1) / 64 + 1 || regions > SIZE_MAX / tree.words ||
        tree.masks.size() != regions * tree.words || (input.sites && !input.columns) ||
        (forbidden.count && (!forbidden.data || forbidden.count > SIZE_MAX / sizeof(uint64_t) / tree.words)))
      return invalid(0, "invalid profile hierarchy dimensions");
    result.words = tree.words;
    if (!work.take(n + regions) || !nodes.resize(n + regions, err) ||
        !work.take(tree.children.size()) || !result.group.resize(tree.children.size(), err) ||
        !work.take(tree.children.size()) || !variable.resize(tree.children.size(), err) ||
        !work.take(regions) || !result.rows.resize(regions, err) ||
        !work.take(tree.masks.size()) || !result.masks.resize(tree.masks.size(), err))
      return false;
    size_t cursor{};
    for (size_t i = 0; i < regions; ++i) {
      const auto [begin, count] = tree.regions[i];
      if (begin != cursor || count < 2 || count > tree.children.size() - cursor)
        return invalid(i, "invalid profile child range");
      cursor += count;
      auto& row = result.rows[i];
      row.begin = begin;
      row.arity = count;
      row.types = 1;
      if (count > result.max_arity) result.max_arity = count;
      for (size_t w = 0; w < tree.words; ++w) {
        if (!work.take(count + 1)) return false;
        uint64_t covered{};
        for (size_t j = begin; j < cursor; ++j) {
          const auto child = tree.children[j];
          if (child >= n + i || (word(child, w) & covered)) return invalid(i, "invalid profile child");
          covered |= word(child, w);
        }
        const auto full = w + 1 < tree.words || !(n % 64) ? UINT64_MAX : (uint64_t{1} << (n % 64)) - 1;
        if (covered != tree.masks[i * tree.words + w] || (i + 1 == regions && covered != full))
          return invalid(i, "profile child masks disagree with parent");
        result.masks[i * tree.words + w] = covered;
      }
    }
    if (cursor != tree.children.size() || cursor != n + regions - 1)
      return invalid(cursor, "disconnected profile hierarchy");
    for (size_t i = 0; i < forbidden.count; ++i) {
      if (!work.take(tree.words)) return false;
      const auto* key = forbidden.data + i * tree.words;
      size_t size{};
      for (size_t w = 0; w < tree.words; ++w) size += __builtin_popcountll(key[w]);
      if (size < 2 || size >= n || (n % 64 && (key[tree.words - 1] >> (n % 64))))
        return invalid(i, "invalid profile exclusion");
    }
    for (unsigned s = 1; s <= 15; ++s)
      for (unsigned p = 1; p <= 15; ++p)
        if (s & p) hits[s] |= 1u << p;
    if (result.max_arity > SIZE_MAX / 16)
      return fail(err, errc::overflow, result.max_arity, "profile type table overflows");
    return work.take(16 * result.max_arity) && classes.resize(16 * result.max_arity, err) &&
           work.take(tree.words) && scratch.resize(tree.words, err);
  }

  // Splitting in the given unit order numbers each new class by first
  // occurrence. Codes are a four-bit Fitch set or one ban membership bit.
  bool reset(junction_profile& row) noexcept {
    if (boxes) {
      // Avoid clearing sixteen slots for each type on every column. Earlier
      // type IDs and the group counts written between rows are at most the
      // next generation offset. Keep room for one full row of fresh IDs.
      generation += result.max_arity;
      if (generation > SIZE_MAX - result.max_arity) {
        if (!work.take(classes.size())) return false;
        for (auto& id : classes) id = 0;
        generation = 0;
      }
      if (!work.take(row.arity)) return false;
    } else {
      const auto n = 16 * row.types;
      if (!work.take(n) || !work.take(row.arity)) return false;
      for (size_t i = 0; i < n; ++i) classes[i] = 0;
    }
    row.types = 0;
    return true;
  }

  void split(junction_profile& row, size_t slot, unsigned code) noexcept {
    auto& type = result.group[slot];
    if (variable[slot]) {
      type = row.types++;
      return;
    }
    auto& next = classes[16 * type + code];
    if (next <= generation) next = generation + ++row.types;
    type = next - generation - 1;
  }

  static message pair(const message& a, const message& b) noexcept {
    const auto common = a.states & b.states;
    return {a.base + b.base + !common, common ? common : a.states | b.states};
  }

  // The lower response lets each site choose a separate binary resolution.
  // Connecting a palette meeting every preferred child set costs at least
  // its cardinality minus one. For the upper response, copy the best star
  // assignment to all introduced vertices. Both include the incoming edge.
  void summarize(size_t i, bool binary) noexcept {
    auto& node = nodes[tree.tips + i];
    node = {};
    const auto [begin, count] = tree.regions[i];
    if (boxes && count == 2) {
      const auto& a = nodes[tree.children[begin]];
      const auto& b = nodes[tree.children[begin + 1]];
      node.lower = pair(a.lower, b.lower);
      node.star = pair(a.star, b.star);
      node.seen = a.seen | b.seen;
      node.repeated = a.seen & b.seen;
      return;
    }
    unsigned allowed = 0xfffe, common = 15;
    size_t votes[4]{};
    for (size_t j = 0; j < count; ++j) {
      const auto unit = tree.children[begin + j];
      const auto& child = nodes[unit];
      node.repeated |= node.seen & child.seen;
      node.seen |= child.seen;
      if (binary) common &= child.lower.states;
      else allowed &= hits[child.lower.states];
      if (boxes && unit < tree.tips) {
        ++votes[__builtin_ctz(child.seen)];
        continue;
      }
      node.lower.base += child.lower.base;
      node.star.base += child.star.base;
      for (unsigned b = 0; b < 4; ++b) votes[b] += (child.star.states >> b) & 1;
    }
    unsigned best = 5;
    if (binary) {
      // With two observed alleles, a common child minimum gives all
      // singleton palettes. Otherwise both alleles are necessary.
      best = common ? 1 : 2;
      node.lower.states = common ? common : node.seen;
    } else {
      for (unsigned p = 1; p <= 15; ++p) {
        if (!(allowed & (1u << p))) continue;
        const auto rank = unsigned(__builtin_popcount(p));
        if (rank < best) {
          best = rank;
          node.lower.states = 0;
        }
        if (rank == best) node.lower.states |= p;
      }
    }
    size_t most{};
    for (unsigned b = 0; b < 4; ++b) {
      if (votes[b] > most) {
        most = votes[b];
        node.star.states = 0;
      }
      if (votes[b] == most) node.star.states |= 1u << b;
    }
    // Per-column costs inside a clade are bounded by its tip count.
    node.lower.base += best - 1;
    node.star.base += count - most;
  }

  // An exterior Fitch set contains only states observed outside, including
  // the UA. Agreement at each such state certifies a fixed response. The
  // lower mask is a valid replacement terminal: it introduces no state
  // absent from this subtree. Thus multiple replacements remain valid.
  // Fixed base costs are additive and independent of the order of units.
  bool active(size_t site) noexcept {
    if (!push(result.active, site)) return false;
    for (size_t i = tree.regions.size(); i--;) {
      const auto& node = nodes[tree.tips + i];
      auto& row = result.rows[i];
      const bool local_site = row.arity > 2 && !node.fixed();
      if (local_site) {
        ++row.local_sites;
        if (!reset(row)) return false;
      }
      if (!work.take(1 + row.arity)) return false;
      for (size_t j = row.begin; j < row.begin + row.arity; ++j) {
        const auto unit = tree.children[j];
        auto& child = nodes[unit];
        if (boxes && unit < tree.tips) {
          if (local_site) split(row, j, child.seen);
          continue;
        }
        child.exterior = node.exterior | node.repeated | (node.seen & ~child.seen);
        if (!local_site) continue;
        if (!child.fixed() && !variable[j]) {
          variable[j] = 1;
          ++row.variable_units;
        }
        split(row, j, child.lower.states);
      }
    }
    return true;
  }

  static bool concrete(unsigned m) noexcept { return m && m < 16 && !(m & (m - 1)); }

  bool observations() noexcept {
    for (size_t s = 0; s < input.sites; ++s) {
      if (!work.take()) return false;
      const auto& col = input.columns[s];
      const auto ref = col.reference_mask;
      if (!concrete(ref) || col.size > tree.tips || (col.size && !col.deviations))
        return invalid(s + 1, "invalid profile column");
      if (!work.take(col.size)) return false;
      size_t counts[4]{};
      counts[__builtin_ctz(unsigned(ref))] = tree.tips + 1 - col.size;
      for (size_t j = 0; j < col.size; ++j) {
        const auto [tip, m] = col.deviations[j];
        if (tip >= tree.tips || !concrete(m) || m == ref || (j && col.deviations[j - 1].leaf >= tip))
          return invalid(s + 1, "invalid profile observation");
        ++counts[__builtin_ctz(unsigned(m))];
      }
      unsigned repeated{}, distinct{};
      for (auto count : counts) {
        repeated += count > 1;
        distinct += count != 0;
      }
      uint64_t fixed = distinct - 1;
      if (repeated > 1) {
        if (!work.take(tree.tips) || !work.take(col.size)) return false;
        for (size_t j = 0; j < tree.tips; ++j) nodes[j] = {{0, ref}, {0, ref}, ref};
        for (size_t j = 0; j < col.size; ++j) {
          const auto [tip, m] = col.deviations[j];
          nodes[tip] = {{0, m}, {0, m}, m};
        }
        const bool binary = boxes && distinct == 2;
        for (size_t i = 0; i < tree.regions.size(); ++i) {
          const auto count = tree.regions[i].count;
          const auto overhead = binary || (boxes && count == 2) ? 1 : 16;
          if (!work.take(overhead + count)) return false;
          summarize(i, binary);
        }
        auto& root = nodes[nodes.size() - 1];
        root.exterior = ref;
        fixed = root.lower.at(ref);
        if (!root.fixed()) {
          if (!active(s)) return false;
          continue;
        }
      }
      if (!checked_add(result.constant, fixed, result.constant))
        return fail(err, errc::overflow, s + 1, "profile invariant score overflows");
      ++result.invariant_sites;
    }
    result.active_sites = result.active.size();
    return true;
  }

  // A relevant ban is a union of whole immediate units. Map it to the
  // unique junction where it could arise. Crossing bans are impossible,
  // and a ban inside one child belongs at a lower junction.
  bool bans(size_t i, junction_profile& row) noexcept {
    const auto width = (row.arity - 1) / 64 + 1;
    const auto* parent = tree.masks.data() + i * tree.words;
    local.clear();
    bool blocked{};
    for (size_t k = 0; k < forbidden.count; ++k) {
      const auto* key = forbidden.data + k * tree.words;
      if (!work.take(tree.words)) return false;
      uint64_t extra{}, missing{};
      for (size_t w = 0; w < tree.words; ++w) {
        extra |= key[w] & ~parent[w];
        missing |= parent[w] & ~key[w];
      }
      if (extra) continue;
      if (!missing) {
        blocked = true;
        continue;
      }
      if (!work.take(width)) return false;
      for (size_t w = 0; w < width; ++w) scratch[w] = 0;
      bool crosses{};
      size_t units{};
      for (size_t j = 0; j < row.arity && !crosses; ++j) {
        const auto child = tree.children[row.begin + j];
        if (boxes && child < tree.tips) {
          if (!work.take()) return false;
          if ((key[child / 64] >> (child % 64)) & 1) {
            scratch[j / 64] |= uint64_t{1} << (j % 64);
            ++units;
          }
          continue;
        }
        if (!work.take(tree.words)) return false;
        uint64_t hit{}, outside{};
        for (size_t w = 0; w < tree.words; ++w) {
          const auto bits = word(child, w);
          hit |= key[w] & bits;
          outside |= bits & ~key[w];
        }
        if (hit && outside) crosses = true;
        if (hit) {
          scratch[j / 64] |= uint64_t{1} << (j % 64);
          ++units;
        }
      }
      if (crosses || units < 2) continue;
      bool duplicate{};
      for (size_t j = 0; j < local.size(); j += width) {
        if (!work.take(width)) return false;
        if (!__builtin_memcmp(local.data() + j, scratch.data(), width * sizeof(uint64_t))) {
          duplicate = true;
          break;
        }
      }
      if (duplicate) continue;
      if (!reset(row)) return false;
      for (size_t j = 0; j < row.arity; ++j)
        split(row, row.begin + j, unsigned((scratch[j / 64] >> (j % 64)) & 1));
      for (size_t w = 0; w < width; ++w)
        if (!push(local, scratch[w])) return false;
    }
    row.bans = local.size() / width + blocked;
    if (blocked || boxes) return true;
    const symbolic_masks empty{};
    symbolic_result star{memory};
    if (!symbolic(row.arity, &empty, 1, {}, math, memory, work, star, err)) return false;
    if (local.empty()) {
      row.residual = star.total;
      return true;
    }
    return residual_count(star, {local.data(), row.bans}, math, memory, work, row.residual, err);
  }

  bool run() noexcept {
    if (!prepare() || !observations() || (!boxes && !math.one(result.residual))) return false;
    for (size_t i = 0; i < result.rows.size(); ++i) {
      auto& row = result.rows[i];
      if (!bans(i, row) || !work.take(row.types) || !work.take(row.arity)) return false;
      for (size_t j = 0; j < row.types; ++j) classes[j] = 0;
      for (size_t j = row.begin; j < row.begin + row.arity; ++j) ++classes[result.group[j]];
      if (!math.one(row.cells)) return false;
      uint64_t packed = 1;
      for (size_t j = 0; j < row.types; ++j) {
        if (classes[j] > row.largest) row.largest = classes[j];
        // Most types in candidate boxes are singletons. Pack several
        // factors per immutable integer without changing the product.
        if (boxes) {
          packed *= classes[j] + 1;
          if (j + 1 < row.types && packed <= UINT64_MAX / (classes[j + 1] + 1)) continue;
        }
        natural radix{};
        if (!math.literal(boxes ? packed : classes[j] + 1, radix) ||
            !math.mul(row.cells, radix, row.cells))
          return false;
        packed = 1;
      }
      int cmp{};
      if (!math.compare(row.cells, result.max_cells, cmp)) return false;
      if (!boxes && (!math.add(result.total_cells, row.cells, result.total_cells) ||
                     !math.mul(result.residual, row.residual, result.residual)))
        return false;
      if (cmp > 0) result.max_cells = row.cells;
      if (row.local_sites > result.max_local) result.max_local = row.local_sites;
      if (row.types > result.max_types) result.max_types = row.types;
      if (row.largest > result.max_group) result.max_group = row.largest;
      if (row.bans > result.max_bans) result.max_bans = row.bans;
      row.free = !row.local_sites && !row.bans;
      result.free_regions += row.free;
    }
    return work.take(0);
  }
};

bool write_word(ogi::io::byte_sink sink, uint64_t x, unsigned radix = 10, size_t width = 1) noexcept {
  char text[20];
  size_t cursor = sizeof(text);
  do {
    text[--cursor] = "0123456789abcdef"[x % radix];
    x /= radix;
  } while (x || sizeof(text) - cursor < width);
  return sink.write({text + cursor, sizeof(text) - cursor});
}

}  // namespace

bool profile_hierarchy(topology_bound_input input, const symbolic_result& tree, symbolic_masks forbidden,
                       family_math& math, memory_budget& memory, topology_bound_meter& work,
                       profile_report& out, error& err) noexcept {
  profiler run{input, tree, forbidden, math, memory, work, err};
  if (!run.run()) return false;
  out = static_cast<profile_report&&>(run.result);
  return true;
}

bool profile_boxes(topology_bound_input input, const symbolic_result& tree, symbolic_masks forbidden,
                   family_math& math, memory_budget& memory, topology_bound_meter& work,
                   profile_report& out, error& err) noexcept {
  profiler run{input, tree, forbidden, math, memory, work, err, true};
  if (!run.run()) return false;
  out = static_cast<profile_report&&>(run.result);
  return true;
}

bool write_profiles(const profile_report& report, family_math& math, memory_budget& memory,
                    topology_bound_meter& work, ogi::io::byte_sink sink, error& err) noexcept {
  buffer<char> digits{memory, true};
  const auto small = [&](uint64_t x) noexcept { return write_word(sink, x) && sink.write("\t"); };
  const auto large = [&](natural x) noexcept {
    digits.clear();
    return math.decimal(x, digits) && sink.write({digits.data(), digits.size()}) && sink.write("\t");
  };
  if (!work.take() ||
      !sink.write("region\tmask\tarity\tlocal_sites\tvariable_units\tbans\ttypes\tlargest\tcells\tresidual\tfree\tgroups\n"))
    return false;
  for (size_t i = 0; i < report.rows.size(); ++i) {
    const auto& row = report.rows[i];
    if (!work.take(report.words) || !small(i)) return false;
    const auto* key = report.masks.data() + i * report.words;
    size_t words = report.words;
    while (words > 1 && !key[words - 1]) --words;
    if (!write_word(sink, key[--words], 16)) return false;
    while (words)
      if (!write_word(sink, key[--words], 16, 16)) return false;
    if (!sink.write("\t") || !small(row.arity) || !small(row.local_sites) || !small(row.variable_units) ||
        !small(row.bans) || !small(row.types) || !small(row.largest) || !large(row.cells) ||
        !large(row.residual) || !small(row.free))
      return false;
    for (size_t j = 0; j < row.arity; ++j)
      if (!work.take() || (j && !sink.write(",")) || !write_word(sink, report.group[row.begin + j]))
        return false;
    if (!sink.write("\n")) return false;
  }
  return work.take(0) && sink.flush();
}

}  // namespace matsen::family
