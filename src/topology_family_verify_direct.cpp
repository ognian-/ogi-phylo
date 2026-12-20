#include "topology_family_verify_direct.hpp"

#include "topology_family_multiset.hpp"
#include "topology_family_stars.hpp"

namespace matsen::family {
namespace {

struct decision {
  size_t child, count;
};

struct verifier {
  const family_grammar& g;
  topology_bound_input input;
  uint64_t expected;
  memory_budget& memory;
  topology_bound_meter& work;
  direct_replay& report;
  error& err;

  bool increase(uint64_t& a, uint64_t b) noexcept {
    return checked_add(a, b, a) || fail(err, errc::overflow, a, "direct replay total overflow");
  }

  // A fixed clade must occur in every alternative of a CHOICE. At a
  // partition it suffices to find it in one child. No proper union of
  // several REFINE children appears in all binary resolutions.
  bool premises(const buffer<forced_clade>& required, bool& many) noexcept {
    buffer<uint8_t> rows{memory, true};
    if (!work.take(g.nodes.size()) || !rows.resize(g.nodes.size(), err)) return false;
    for (const auto& r : required) {
      for (size_t v = 0; v < g.nodes.size(); ++v) {
        const auto& node = g.nodes[v];
        if (!work.take(g.words) || !work.take(node.count)) return false;
        const auto* key = g.mask(v);
        bool same = key[0] == r.mask && (g.words == 1 ? 0 : key[1]) == r.high;
        for (size_t w = 2; w < g.words; ++w) same &= !key[w];
        const bool choice = node.op == grammar_op::choice;
        bool contains = choice;
        for (size_t i = 0; i < node.count; ++i) {
          const bool hit = rows[g.children[node.begin + i]] != 0;
          contains = choice ? contains && hit : contains || hit;
        }
        rows[v] = same || contains;
      }
      if (!rows[rows.size() - 1])
        return fail(err, errc::invalid_graph, r.site, "grammar omits a compulsory direct chart clade");
    }

    // Count only decisions, saturating at the threshold for trying a
    // single score bound before enumerating individual hierarchies.
    constexpr unsigned threshold = 32;
    for (size_t v = 0; v < g.nodes.size(); ++v) {
      const auto& node = g.nodes[v];
      if (!work.take(1 + node.count)) return false;
      const bool choice = node.op == grammar_op::choice;
      unsigned value = choice ? 0 : 1;
      for (size_t i = 0; i < node.count && value <= threshold; ++i) {
        const auto k = rows[g.children[node.begin + i]];
        value = choice ? value + k : value * k;
      }
      rows[v] = uint8_t(value > threshold ? threshold + 1 : value);
    }
    many = rows[rows.size() - 1] > threshold;
    return true;
  }

  // For every topology generated at a node and every parent sequence x,
  // bound its score including the stem by
  //   base + number of sites where x lies outside that site's allowed set.
  // A hard star combines child bounds by voting. Its center assignment
  // extends to every resolution by copying it onto all inserted vertices.
  //
  // At a choice, an intersection of allowed sets is safe for every child.
  // If empty, use the reference singleton and charge one to each alternative
  // missing that state. Take the maximum AFTER summing these corrections
  // across sites, since a choice selects one alternative for all sites.
  bool summarize() noexcept {
    buffer<uint8_t> sets{memory, true};
    buffer<uint64_t> base{memory, true}, corrections{memory, true}, changed{memory, true};
    if (!work.take(g.nodes.size()) || !sets.resize(g.nodes.size(), err) || !work.take(g.nodes.size()) ||
        !base.resize(g.nodes.size(), err) || !work.take(g.children.size()) ||
        !corrections.resize(g.children.size(), err) || !work.take(g.words) || !changed.resize(g.words, err))
      return false;
    const auto single = [](uint8_t m) noexcept { return m && m < 16 && !(m & (m - 1)); };
    for (size_t s = 0; s < input.sites; ++s) {
      if (!work.take()) return false;
      const auto& column = input.columns[s];
      const auto ref = column.reference_mask;
      if (!single(ref) || column.size > g.tips || (column.size && !column.deviations))
        return fail(err, errc::invalid_graph, s + 1, "invalid direct replay column");
      if (!column.size) continue;
      if (!work.take(g.tips) || !work.take(column.size) || !work.take(g.words)) return false;
      for (auto& word : changed) word = 0;
      for (size_t i = 0; i < g.tips; ++i) sets[i] = ref;
      for (size_t i = 0; i < column.size; ++i) {
        const auto [v, m] = column.deviations[i];
        if (v >= g.tips || !single(m) || m == ref || (i && column.deviations[i - 1].leaf >= v))
          return fail(err, errc::invalid_graph, s + 1, "invalid direct replay observation");
        sets[v] = m;
        changed[v / 64] |= uint64_t{1} << (v % 64);
      }
      for (size_t v = g.tips; v < g.nodes.size(); ++v) {
        const auto& node = g.nodes[v];
        if (!work.take(4 * node.count) || !work.take(g.words)) return false;
        bool enclosed = true;
        for (size_t w = 0; w < g.words; ++w) enclosed &= !(changed[w] & ~g.mask(v)[w]);
        if (node.op == grammar_op::choice) {
          uint8_t common = 15;
          for (size_t i = 0; i < node.count; ++i) common &= sets[g.children[node.begin + i]];
          sets[v] = common && !enclosed ? common : ref;
          for (size_t i = 0; i < node.count; ++i) {
            const auto edge = node.begin + i;
            if (!(sets[v] & sets[g.children[edge]])) ++corrections[edge];
          }
        } else {
          size_t votes[4]{}, best = 0;
          for (size_t i = 0; i < node.count; ++i) {
            const auto m = sets[g.children[node.begin + i]];
            for (unsigned j = 0; j < 4; ++j)
              if ((m & (1u << j)) && ++votes[j] > best) best = votes[j];
          }
          uint8_t winners = 0;
          for (unsigned j = 0; j < 4; ++j)
            if (votes[j] == best) winners |= uint8_t(1u << j);
          // Pay the reference attachment when all deviations lie within
          // this clade. In particular this accounts for the fixed root UA.
          if (!increase(base[v], node.count - best + (enclosed && !(winners & ref)))) return false;
          sets[v] = enclosed ? ref : winners;
        }
      }
    }
    for (size_t v = g.tips; v < g.nodes.size(); ++v) {
      const auto& node = g.nodes[v];
      if (!work.take(node.count)) return false;
      for (size_t i = 0; i < node.count; ++i) {
        const size_t edge = node.begin + i;
        uint64_t charge = base[g.children[edge]];
        if (node.op == grammar_op::choice) {
          if (!increase(charge, corrections[edge])) return false;
          if (charge > base[v]) base[v] = charge;
        } else if (!increase(base[v], charge))
          return false;
      }
    }
    const auto bound = base[base.size() - 1];
    if (bound < expected) return fail(err, errc::invalid_graph, bound, "grammar bound beats claimed optimum");
    report.summarized = bound == expected;
    return true;
  }

  // One fixed choice derivation denotes exactly the hierarchy consisting
  // of its proper JOIN and REFINE masks. Its total number of binary trees
  // is the product of (2k-3)!! over k-way nodes. A separate mixed-radix
  // Fitch chart must attain the target with that many minimizing trees.
  bool resolve(size_t max_limbs) noexcept {
    family_math math{memory, work, max_limbs, 0, err};
    buffer<decision> path{memory, true};
    buffer<size_t> stack{memory, true};
    buffer<uint64_t> masks{memory, true};
    if (g.tips - 2 > SIZE_MAX / g.words)
      return fail(err, errc::overflow, g.tips, "direct hierarchy mask extent overflow");
    if (!work.take(g.nodes.size()) || !path.reserve(g.nodes.size(), err) || !work.take(g.tips) ||
        !stack.reserve(g.tips, err) || !work.take((g.tips - 2) * g.words) ||
        !masks.reserve((g.tips - 2) * g.words, err))
      return false;
    const size_t root = g.nodes.size() - 1;
    do {
      const auto mark = math.checkpoint();
      natural total{};
      size_t cursor = 0;
      masks.clear();
      if (!math.one(total) || !stack.push(root, err)) return false;
      while (!stack.empty()) {
        if (!work.take()) return false;
        const size_t v = stack[stack.size() - 1];
        stack.pop();
        const auto& node = g.nodes[v];
        if (node.op == grammar_op::leaf) continue;
        if (node.op == grammar_op::choice) {
          if (cursor == path.size() && !path.push({0, node.count}, err)) return false;
          const auto index = path[cursor++].child;
          if (!stack.push(g.children[node.begin + index], err)) return false;
          continue;
        }
        if (!work.take(g.words) || !work.take(node.count)) return false;
        if (__builtin_memcmp(g.mask(v), g.mask(root), g.words * sizeof(uint64_t))) {
          if (!work.take(g.words)) return false;
          for (size_t w = 0; w < g.words; ++w)
            if (!masks.push(g.mask(v)[w], err)) return false;
        }
        for (size_t i = node.count; i; --i) {
          if (!stack.push(g.children[node.begin + i - 1], err)) return false;
          if (i > 2) {
            natural factor{};
            if (!math.literal(2 * i - 3, factor) || !math.mul(total, factor, total)) return false;
          }
        }
      }
      multiset_result result{};
      const symbolic_masks hierarchy{masks.data(), masks.size() / g.words};
      if (!multiset_chart(input, hierarchy, expected, math, memory, work, result, err)) return false;
      ++report.charts;
      if (!increase(report.cells, result.cells) || !increase(report.profiles, result.profiles) ||
          !increase(report.joins, result.joins))
        return false;
      int cmp{};
      if (!math.compare(total, result.count, cmp)) return false;
      if (result.score != expected || cmp)
        return fail(err, errc::invalid_graph, report.charts,
                    "binary resolutions disagree with claimed optimum");
      if (!math.rewind(mark)) return false;
      // Increment the last reachable decision with a remaining alternative.
      // The next traversal discovers the new branch's own choice suffix.
      while (!path.empty()) {
        if (!work.take()) return false;
        auto& last = path[path.size() - 1];
        if (++last.child < last.count) break;
        path.pop();
      }
    } while (!path.empty());
    return work.take(0);
  }
};

}  // namespace

bool verify_direct(const family_grammar& grammar, topology_bound_input input, uint64_t score,
                   const buffer<forced_clade>& required, size_t max_limbs, memory_budget& memory,
                   topology_bound_meter& work, direct_replay& report, error& err) noexcept {
  report = {};
  if (input.leaves != grammar.tips || grammar.tips < 2 || (input.sites && !input.columns))
    return fail(err, errc::invalid_graph, input.leaves, "inconsistent direct replay input");
  verifier check{grammar, input, score, memory, work, report, err};
  bool many{};
  if (!check.premises(required, many)) return false;
  if (many) {
    if (!check.summarize()) return false;
    if (report.summarized) return work.take(0);
  }
  error star_error{};
  if (replay_stars(grammar, input, score, required, memory, work, report.stars, star_error)) return true;
  // Only an expensive hard polytomy is inconclusive. Propagate all resource
  // stops and every other validation failure without bypassing the meter.
  if (star_error.code != errc::unsupported || work.stop != topology_bound_stop::none) {
    err = star_error;
    return false;
  }
  return check.resolve(max_limbs);
}

}  // namespace matsen::family
