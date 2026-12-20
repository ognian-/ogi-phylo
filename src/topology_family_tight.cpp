#include "topology_family_commands.hpp"
#include "topology_family_covers.hpp"
#include "topology_family_multiset.hpp"
#include "topology_family_quota.hpp"
#include "topology_family_sample.hpp"
#include "topology_certify_intake.hpp"

namespace matsen::larch3::family_commands {
namespace {

struct block {
  size_t start{}, size{}, arity{};
  bool impossible{}, resolved{};
  uint64_t star{}, rounds{};
  natural trees{}, selected{};
  multiset_result dp{};
};

// Resolved stars attain every per-site quota. Every refinement can only
// lower the individual costs, and the total is already optimal. Thus
// stars with different paid patterns describe disjoint sets of optima.
// When the star test fails, the necessary clades alone need not identify
// the paid patterns. Count only minima in each nonempty intersection.
struct partition {
  topology_bound_input input;
  uint64_t upper;
  family_math& math;
  memory_budget& memory;
  topology_bound_meter& work;
  error& err;
  cover_report proof{memory};
  buffer<block> blocks{memory, true};
  buffer<uint64_t> masks{memory, true};
  natural total{}, selected{};
  bool resolved{true};
  uint64_t intersections{};

  symbolic_masks view(const block& b) const noexcept {
    return {b.size ? masks.data() + b.start : nullptr, b.size};
  }

  template <class T>
  bool append(buffer<T>& values, const T& value) noexcept {
    return work.take() && (values.size() < values.capacity() || work.take(values.size())) &&
           values.push(value, err);
  }

  // symbolic() orders siblings by least named tip. Once children are
  // interned, identical child vectors identify precisely the same product,
  // even when the covers disagree elsewhere in the hierarchy.
  bool intern(family_grammar& g, const uint64_t* mask, const size_t* children, size_t count,
              size_t& id) noexcept {
    for (size_t i = g.tips; i < g.nodes.size(); ++i) {
      if (!work.take()) return false;
      const auto& node = g.nodes[i];
      if (node.count != count) continue;
      size_t j{};
      while (j < count && g.children[node.begin + j] == children[j]) {
        if (!work.take()) return false;
        ++j;
      }
      if (j == count) {
        id = i;
        return true;
      }
    }
    id = g.nodes.size();
    const auto op = count == 2 ? grammar_op::join : grammar_op::refine;
    if (!append(g.nodes, {op, g.children.size(), count})) return false;
    for (size_t i = 0; i < count; ++i)
      if (!append(g.children, children[i])) return false;
    for (size_t w = 0; w < g.words; ++w)
      if (!append(g.masks, mask[w])) return false;
    return true;
  }

  bool compile(family_grammar& g) noexcept {
    if (!resolved)
      return fail(err, errc::unsupported, 0, "grammar requires fully resolved cover hierarchies");
    g.tips = input.leaves;
    g.words = proof.words;
    for (size_t i = 0; i < g.tips; ++i) {
      if (!append(g.nodes, {grammar_op::leaf, 0, 0})) return false;
      for (size_t w = 0; w < g.words; ++w)
        if (!append(g.masks, w == i / 64 ? uint64_t{1} << (i % 64) : 0)) return false;
    }
    buffer<size_t> roots{memory, true}, ids{memory, true};
    for (const auto& b : blocks) {
      if (!work.take()) return false;
      if (!b.trees.count) continue;
      const auto mark = math.checkpoint();
      const auto member = view(b);
      symbolic_result family{memory};
      int cmp{};
      if (!symbolic(g.tips, &member, 1, {}, math, memory, work, family, err) ||
          !math.compare(family.total, b.trees, cmp) || !math.rewind(mark))
        return false;
      if (cmp || family.regions.empty() || family.words != g.words)
        return fail(err, errc::invalid_graph, b.start, "inconsistent resolved cover count");
      ids.clear();
      if (!work.take(family.regions.size()) || !ids.resize(family.regions.size(), err)) return false;
      for (size_t i = 0; i < family.regions.size(); ++i) {
        const auto [begin, count] = family.regions[i];
        auto* children = family.children.data() + begin;
        if (!work.take(count)) return false;
        for (size_t j = 0; j < count; ++j)
          if (children[j] >= g.tips) children[j] = ids[children[j] - g.tips];
        if (!intern(g, family.masks.data() + i * g.words, children, count, ids[i])) return false;
      }
      if (!append(roots, ids[ids.size() - 1])) return false;
    }
    if (roots.empty()) return fail(err, errc::invalid_graph, upper, "empty cover grammar");
    if (roots.size() == 1) return work.take(0);
    // Every nonempty branch realizes its own distinct paid pattern.
    if (!append(g.nodes, {grammar_op::choice, g.children.size(), roots.size()})) return false;
    for (auto root : roots)
      if (!append(g.children, root)) return false;
    for (size_t w = 0; w < g.words; ++w) {
      const auto word = g.mask(roots[0])[w];
      if (!append(g.masks, word)) return false;
    }
    return work.take(0);
  }

  bool check_dp(symbolic_masks hierarchy, multiset_result& result) noexcept {
    if (!multiset_chart(input, hierarchy, upper, math, memory, work, result, err)) return false;
    return (result.count.count ? result.score == upper : result.score == UINT64_MAX) ||
           fail(err, errc::invalid_graph, result.score, "chart contradicts the tight cover");
  }

  bool classify(bool cross_check) noexcept {
    if (!covers(input, upper, memory, work, proof, err) || !work.take(proof.rows.size()) ||
        !blocks.resize(proof.rows.size(), err))
      return false;
    for (size_t i = 0; i < proof.rows.size(); ++i) {
      const auto& row = proof.rows[i];
      auto& b = blocks[i];
      const symbolic_masks start{row.count ? proof.masks.data() + row.begin * proof.words : nullptr,
                                 row.count};
      quota_result quota{memory};
      if (!resolve_quota(input, start, row.paid_count ? proof.paid.data() + row.paid_begin : nullptr,
                         row.paid_count, upper, math, memory, work, quota, err))
        return false;
      b.rounds = quota.rounds;
      if (quota.impossible) {
        b.impossible = true;
        continue;
      }
      b.star = quota.star_score;
      b.resolved = b.star == upper;
      b.start = masks.size();
      b.size = quota.masks.size() / proof.words;
      for (auto v : quota.masks)
        if (!work.take() || (masks.size() == masks.capacity() && !work.take(masks.size())) ||
            !masks.push(v, err))
          return false;
      const auto member = view(b);
      symbolic_result family{memory};
      if (!symbolic(input.leaves, &member, 1, {}, math, memory, work, family, err)) return false;
      for (auto region : family.regions) {
        if (!work.take()) return false;
        if (region.count > b.arity) b.arity = region.count;
      }
      if ((!b.resolved || cross_check) && !check_dp(member, b.dp)) return false;
      if (b.resolved && cross_check) {
        int cmp{};
        if (!math.compare(family.total, b.dp.count, cmp)) return false;
        if (cmp) return fail(err, errc::invalid_graph, i, "multiset and symbolic counts disagree");
      }
      b.trees = b.resolved ? family.total : b.dp.count;
      if (b.trees.count && !b.resolved) resolved = false;
      if (!math.add(total, b.trees, total)) return false;
    }
    if (!resolved && !overlap()) return false;
    return total.count || fail(err, errc::invalid_graph, upper, "no cover represents a feasible witness");
  }

  // Iterative inclusion-exclusion skips every empty intersection. The
  // stack and integer arithmetic share the caller's resource bounds.
  bool overlap() noexcept {
    struct frame {
      size_t next{}, start{};
      bool star{};
    };
    buffer<frame> frames{memory, true};
    buffer<uint64_t> rows{memory, true};
    if (!work.take(blocks.size()) || !frames.reserve(blocks.size() + 1, err) || !frames.push({}, err))
      return false;
    natural subtract{};
    while (!frames.empty()) {
      if (!work.take()) return false;
      auto& top = frames[frames.size() - 1];
      if (top.next == blocks.size()) {
        if (!rows.resize(top.start, err)) return false;
        frames.pop();
        continue;
      }
      const auto i = top.next++;
      const auto& b = blocks[i];
      if (!b.trees.count || (top.star && b.resolved)) continue;
      const auto start = rows.size();
      for (size_t j = 0; j < b.size * proof.words; ++j)
        if (!work.take() || (rows.size() == rows.capacity() && !work.take(rows.size())) ||
            !rows.push(masks[b.start + j], err))
          return false;
      const bool star = top.star || b.resolved;
      if (frames.size() > 1) {
        const symbolic_masks empty{}, query{rows.data(), rows.size() / proof.words};
        symbolic_result both{memory};
        if (!symbolic(input.leaves, &empty, 1, query, math, memory, work, both, err)) return false;
        natural count = both.total;
        if (count.count && !star) {
          multiset_result dp{};
          if (!check_dp({both.masks.data(), both.regions.size() - 1}, dp)) return false;
          count = dp.count;
        }
        if (!count.count) {
          if (!rows.resize(start, err)) return false;
          continue;
        }
        ++intersections;
        auto& dst = frames.size() % 2 ? total : subtract;
        if (!math.add(dst, count, dst)) return false;
      }
      if (!frames.push({i + 1, start, star}, err)) return false;
    }
    return math.sub(total, subtract, total);
  }

  bool condition(symbolic_masks query, bool membership) noexcept {
    if (!resolved) return fail(err, errc::unsupported, 0, "queries require fully resolved cover hierarchies");
    if (membership && query.count != input.leaves - 2) return true;
    for (auto& b : blocks) {
      if (!work.take()) return false;
      if (!b.trees.count) continue;
      b.selected = b.trees;
      if (query.count) {
        symbolic_result family{memory};
        const auto member = view(b);
        if (!symbolic(input.leaves, &member, 1, query, math, memory, work, family, err)) return false;
        b.selected = family.total;
      }
      if (!math.add(selected, b.selected, selected)) return false;
    }
    return true;
  }

  bool draw(symbolic_masks query, sampled_tree& result) noexcept {
    natural key{};
    if (!math.random_below(selected, key)) return false;
    for (size_t i = 0; i < blocks.size(); ++i) {
      if (!work.take()) return false;
      const auto& b = blocks[i];
      int cmp{};
      if (!math.compare(key, b.selected, cmp)) return false;
      if (cmp >= 0) {
        if (!math.sub(key, b.selected, key)) return false;
        continue;
      }
      symbolic_result family{memory};
      const auto member = view(b);
      if (!symbolic(input.leaves, &member, 1, query, math, memory, work, family, err) ||
          !sample_union(input, family, &upper, math, memory, work, result, err))
        return false;
      result.source = i;
      return result.score == upper ||
             fail(err, errc::invalid_graph, i, "cover draw score disagrees with bound");
    }
    return fail(err, errc::invalid_graph, 0, "cover sampling weights disagree");
  }
};

}  // namespace

bool run::tight_covers() noexcept {
  buffer<uint64_t> tips{memory, true}, filters_in{memory, true};
  buffer<topology_bound_column> columns{memory, true};
  buffer<topology_bound_deviation> entries{memory, true};
  topology_bound_report basis{};
  uint64_t deviations{}, upper{};
  if (!topology_intake::collect_leaves(source, true, tips, work, err) ||
      !topology_intake::check_routes(source, memory, work, &upper, nullptr, err) ||
      !topology_intake::census(source, tips, columns, deviations, memory, work, basis, err) ||
      !topology_intake::gather_columns(source, tips, columns, deviations, memory, entries, work, err))
    return false;
  const topology_bound_input input{columns.data(), columns.size(), tips.size()};
  family_math math{memory, work, opts.max_limbs, opts.seed, err};
  partition result{input, upper, math, memory, work, err};
  if (!result.classify(opts.multiset)) return false;
  if (opts.grammar) {
    family_grammar g{memory};
    buffer<char> digits{memory, true};
    if (!result.compile(g) || !math.decimal(result.total, digits) ||
        !emit_grammar(g, tips, basis, upper, {digits.data(), digits.size()}))
      return false;
  }
  if (!filters(tips.size(), filters_in)) return false;
  const auto& proof = result.proof;
  const symbolic_masks query{filters_in.data(), filters_in.size() / proof.words};
  const bool filtered = opts.filters || opts.contains;
  if ((filtered || opts.samples) && !result.condition(query, opts.contains != nullptr)) return false;

  if (!artifact("/hierarchy.tsv", [&](byte_sink sink) noexcept {
        for (size_t i = 0; i < result.blocks.size(); ++i) {
          const auto r = result.view(result.blocks[i]);
          for (size_t k = 0; k < r.count; ++k)
            if (!work.take(proof.words) || !write_uint(sink, i) || !sink.write("\t") ||
                !write_mask(sink, r.data + k * proof.words, proof.words) || !sink.write("\n"))
              return false;
        }
        return sink.flush();
      }))
    return false;
  if (filtered && !artifact("/conditions.tsv", [&](byte_sink sink) noexcept {
        for (size_t i = 0; i < query.count; ++i)
          if (!work.take(proof.words) || !write_mask(sink, query.data + i * proof.words, proof.words) ||
              !sink.write("\n"))
            return false;
        return sink.flush();
      }))
    return false;

  buffer<uint64_t> draws{memory, true};
  if (opts.samples) {
    const auto mark = math.checkpoint();
    if (!artifact("/samples.tsv",
                  [&](byte_sink sink) noexcept {
                    for (uint64_t i = 0; result.selected.count && i < opts.samples; ++i) {
                      sampled_tree t{memory};
                      if (!result.draw(query, t) || !math.rewind(mark) || !draws.push(t.source, err))
                        return false;
                      if (!i && !artifact("/sample.pb", [&](byte_sink pb) noexcept {
                            return write_sample(pb, source, tips, input, t, memory, work, err);
                          }))
                        return false;
                      if (!write_uint(sink, i) || !sink.write("\t")) return false;
                      for (size_t j = tips.size(); j + 1 < t.children.size(); ++j)
                        if (!work.take(t.words) || (j != tips.size() && !sink.write(",")) ||
                            !write_mask(sink, t.masks.data() + j * t.words, t.words))
                          return false;
                      if (!sink.write("\n")) return false;
                    }
                    return sink.flush();
                  }) ||
        !artifact("/scores.tsv", [&](byte_sink sink) noexcept {
          for (size_t i = 0; i < draws.size(); ++i)
            if (!work.take() || !write_uint(sink, i) || !sink.write("\t") || !write_uint(sink, draws[i]) ||
                !sink.write("\t") || !write_uint(sink, upper) || !sink.write("\n"))
              return false;
          return sink.flush();
        }))
      return false;
  }

  hash_text ref{}, obs{};
  format_hash(basis.reference_sha256, ref);
  format_hash(basis.observations_sha256, obs);
  return artifact("/RESULT.json", [&](byte_sink sink) noexcept {
    json_writer j{sink};
    buffer<char> digits{memory, true};
    const auto count = [&](natural n) noexcept {
      digits.clear();
      if (!math.decimal(n, digits)) return false;
      j.string({digits.data(), digits.size()});
      return true;
    };
    j.object()
        .field("schema", "larch3.optimal-covers.v1")
        .field("complete", true)
        .field("global_coverage", true)
        .field("scope", "named_rooted_binary")
        .field("scoring", "unit_free_internal_fixed_reference_ua")
        .field("source_sha256", pin)
        .field("observations_sha256", obs)
        .field("reference_sha256", ref)
        .field("leaves", input.leaves)
        .field("sites", input.sites)
        .field("minimum_changes", upper)
        .field("distinct_floor", proof.baseline)
        .field("cover_cost", upper - proof.baseline)
        .field("informative_patterns", proof.informative)
        .field("conflicts", proof.edges)
        .field("branches", proof.branches)
        .field("all_resolved", result.resolved)
        .field("intersections", result.intersections)
        .field("multiset_check", opts.multiset)
        .key("represented_trees");
    if (!count(result.total)) return false;
    if (filtered || opts.samples) {
      j.field("conditions", query.count)
          .field("exact_membership", opts.contains != nullptr)
          .field("samples_requested", opts.samples)
          .field("samples", draws.size())
          .field("seed", opts.seed)
          .key("selected_trees");
      if (!count(result.selected)) return false;
    }
    j.key("covers").array();
    for (size_t i = 0; i < result.blocks.size(); ++i) {
      const auto& b = result.blocks[i];
      const auto& row = proof.rows[i];
      if (!work.take(row.paid_count + 1)) return false;
      j.object()
          .field("status", b.impossible ? "impossible"
                           : b.resolved ? "resolved"
                                        : "counted")
          .key("paid_sites")
          .array();
      for (size_t k = 0; k < row.paid_count; ++k) j.number(proof.paid[row.paid_begin + k]);
      j.end().field("initial", row.count).field("rounds", b.rounds);
      if (!b.impossible) {
        j.field("star_score", b.star).field("forced_clades", b.size).field("max_arity", b.arity);
        if (!b.resolved || opts.multiset) {
          j.key("multiset")
              .object()
              .field("constant", b.dp.constant)
              .field("active", b.dp.active)
              .field("max_types", b.dp.max_types)
              .field("max_cells", b.dp.max_cells)
              .field("cells", b.dp.cells)
              .field("profiles", b.dp.profiles)
              .field("joins", b.dp.joins)
              .end();
        }
      }
      j.key("represented_trees");
      if (!count(b.trees)) return false;
      j.end();
    }
    j.end();
    return ranks(j, tips) && j.end().finish_line();
  });
}

}  // namespace matsen::larch3::family_commands
