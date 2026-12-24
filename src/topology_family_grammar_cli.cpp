#include "topology_family_direct.hpp"
#include "topology_family_decompose.hpp"
#include "topology_family_factor.hpp"
#include "topology_family_verify_direct.hpp"
#include "topology_family_commands.hpp"
#include "topology_family_grammar_check.hpp"
#include "topology_family_grammar_query.hpp"
#include "topology_certify_intake.hpp"

#include <ogi/parse_decimal_u64.hpp>

namespace matsen::larch3::family_commands {
namespace {

constexpr const char* names[] = {"leaf", "join", "choice", "refine"};

bool canonical(string_view s, uint64_t& n) noexcept {
  return !(s.size() > 1 && s[0] == '0') && ogi::parse_decimal_u64(s, n);
}

// Every field must terminate, including the last record. Only accept the
// writer's canonical number formats so that byte replay is unambiguous.
struct reader {
  string_view text;
  topology_bound_meter& work;
  error& err;
  size_t cursor{};

  bool token(char delimiter, string_view& field) noexcept {
    const auto start = cursor;
    while (cursor < text.size() && text[cursor] != delimiter) {
      if (!work.take()) return false;
      ++cursor;
    }
    if (cursor == start || cursor == text.size()) return false;
    field = text.substr(start, cursor - start);
    ++cursor;
    return true;
  }

  template <class T>
  bool push(buffer<T>& a, T v) noexcept {
    return work.take() && (a.size() < a.capacity() || work.take(a.size())) && a.push(v, err);
  }

  bool parse(family_grammar& g, size_t tips, string_view ref, string_view obs, uint64_t& score) noexcept {
    string_view f{};
    uint64_t n{};
    if (!token('\t', f) || f != "L3G1" || !token('\t', f) || !canonical(f, n) || n != tips ||
        n < 2 || !token('\t', f) || f != ref || !token('\t', f) || f != obs ||
        !token('\n', f) || !canonical(f, score))
      return fail(err, errc::malformed, cursor, "grammar header or observation identity mismatch");
    g.tips = tips;
    g.words = tips / 64 + (tips % 64 != 0);
    while (cursor < text.size()) {
      if (!token('\t', f) || !canonical(f, n) || n != g.nodes.size() || !token('\t', f)) return false;
      size_t op{};
      while (op < 4 && f != names[op]) ++op;
      if (op == 4 || !token('\t', f) || f[0] == '0' || f.size() > 16 * g.words) return false;
      const auto begin = g.masks.size();
      for (size_t w = 0; w < g.words; ++w)
        if (!push(g.masks, uint64_t{})) return false;
      for (size_t i = 0; i < f.size(); ++i) {
        const auto c = f[f.size() - i - 1];
        const unsigned x = c >= '0' && c <= '9' ? c - '0' : c >= 'a' && c <= 'f' ? c - 'a' + 10 : 16;
        if (x == 16) return false;
        g.masks[begin + i / 16] |= uint64_t{x} << (4 * (i % 16));
      }
      grammar_node node{grammar_op(op), g.children.size(), 0};
      if (!token('\n', f)) return false;
      if (node.op == grammar_op::leaf) {
        if (f != "-") return false;
      } else {
        size_t first{};
        for (size_t i = 0; i <= f.size(); ++i) {
          if (i != f.size() && f[i] != ',') continue;
          if (!canonical(f.substr(first, i - first), n) || n >= g.nodes.size() ||
              !push(g.children, size_t(n))) return false;
          ++node.count;
          first = i + 1;
        }
      }
      if (!push(g.nodes, node)) return false;
    }
    return true;
  }
};

}  // namespace

bool run::emit_grammar(const family_grammar& g, const buffer<uint64_t>& tips,
                       const topology_bound_report& basis, uint64_t score, string_view expected) noexcept {
  buffer<uint64_t> common{memory, true};
  family_math math{memory, work, opts.max_limbs, 0, err};
  buffer<natural> inside{memory, true};
  buffer<char> digits{memory, true};
  if (!check_grammar(g, memory, work, common, err) ||
      !grammar_count(g, {}, math, memory, work, inside, err) ||
      !math.decimal(inside[inside.size() - 1], digits))
    return false;
  if (expected != string_view{digits.data(), digits.size()})
    return fail(err, errc::invalid_graph, 0, "grammar count disagrees with proved family");
  digits.clear();
  const symbolic_masks required{common.data(), common.size() / g.words};
  symbolic_result consensus{memory};
  if (!symbolic(tips.size(), &required, 1, {}, math, memory, work, consensus, err) ||
      !math.decimal(consensus.total, digits)) return false;

  hash_text ref{}, obs{};
  format_hash(basis.reference_sha256, ref);
  format_hash(basis.observations_sha256, obs);
  size_t counts[4]{};
  if (!artifact("/grammar.tsv", [&](byte_sink sink) noexcept {
        if (!sink.write("L3G1\t") || !write_uint(sink, g.tips) || !sink.write("\t") ||
            !sink.write(ref) || !sink.write("\t") || !sink.write(obs) || !sink.write("\t") ||
            !write_uint(sink, score) || !sink.write("\n")) return false;
        for (size_t i = 0; i < g.nodes.size(); ++i) {
          const auto [op, begin, count] = g.nodes[i];
          ++counts[size_t(op)];
          if (!work.take(g.words) || !write_uint(sink, i) || !sink.write("\t") ||
              !sink.write(names[size_t(op)]) || !sink.write("\t") ||
              !write_mask(sink, g.mask(i), g.words) || !sink.write("\t")) return false;
          if (!count && !sink.write("-")) return false;
          for (size_t k = 0; k < count; ++k)
            if (!work.take() || (k && !sink.write(",")) || !write_uint(sink, g.children[begin + k]))
              return false;
          if (!sink.write("\n")) return false;
        }
        return sink.flush();
      })) return false;
  return artifact("/grammar.json", [&](byte_sink sink) noexcept {
    json_writer j{sink};
    j.object()
        .field("schema", opts.refactor ? "larch3.display-grammar.v1" : "larch3.optimal-grammar.v1")
        .field("global_coverage", !opts.refactor)
        .field("source_sha256", pin)
        .field("reference_sha256", ref)
        .field("observations_sha256", obs)
        .field("score", score)
        .field("distinct_topologies", expected)
        .field("universal_clades", required.count)
        .field("consensus_refinements", string_view{digits.data(), digits.size()})
        .field("nodes", g.nodes.size())
        .field("edges", g.children.size())
        .key("operations").object();
    for (size_t i = 0; i < 4; ++i) j.field(names[i], counts[i]);
    j.end();
    return ranks(j, tips) && j.end().finish_line();
  });
}

namespace {
void write_factor(json_writer& j, const family_grammar& before, const family_grammar& after,
                  const factor_report& f) noexcept {
  j.key("factor").object()
      .field("input_nodes", before.nodes.size())
      .field("input_edges", before.children.size())
      .field("nodes", after.nodes.size())
      .field("edges", after.children.size())
      .field("max_arity", f.max_arity)
      .field("covers", f.covers)
      .field("splits", f.splits)
      .field("fallback", f.fallback).end();
}
}  // namespace

bool run::direct_optimal(topology_bound_input input, uint64_t upper, const buffer<uint64_t>& tips,
                         const topology_bound_report& basis, const buffer<forced_clade>& initial,
                         const dual_report& evidence, const hierarchy_plan& plan, size_t joint_clades,
                         symbolic_masks forbidden) noexcept {
  direct_result result{memory};
  const auto& original = result.grammar;
  const auto start = work.used;
  buffer<forced_clade> augmented{memory};
  decomposition proof{memory};
  if (opts.decompose &&
      !decompose_family(input, upper, initial, augmented, memory, work, result, proof, err)) return false;
  const auto& required = opts.decompose ? augmented : initial;
  const auto prepass = work.used - start;
  if (!proof.compiled && !direct_chart(input, upper, required, memory, work, result, err, forbidden))
    return false;
  const auto chart_work = work.used - start;
  if (result.score > upper || result.score < certificate_lower)
    return fail(err, errc::invalid_graph, result.score, "direct minimum outside verified bounds");
  family_math math{memory, work, opts.max_limbs, 0, err};
  buffer<natural> counts{memory, true};
  buffer<char> digits{memory, true};
  if (!check_grammar(original, memory, work, err) ||
      !grammar_count(original, {}, math, memory, work, counts, err) ||
      !math.decimal(counts[counts.size() - 1], digits)) return false;
  const string_view count{digits.data(), digits.size()};
  family_grammar reduced{memory};
  factor_report stats{};
  const auto before_factor = work.used;
  if (opts.factor && !factor_grammar(original, math, memory, work, reduced, stats, err)) return false;
  const auto factor_work = work.used - before_factor;
  const auto& g = opts.factor ? reduced : original;
  if (!emit_grammar(g, tips, basis, result.score, count)) return false;
  direct_replay replay{};
  const auto before_replay = work.used;
  if (!verify_direct(g, input, result.score, required, opts.max_limbs, memory, work, replay, err)) return false;
  // An implicit clade inside REFINE also counts as a violation.
  for (size_t i = 0; i < forbidden.count; ++i) {
    const symbolic_masks query{forbidden.data + i * g.words, 1};
    const auto mark = math.checkpoint();
    buffer<natural> hits{memory, true};
    if (!grammar_count(g, query, math, memory, work, hits, err)) return false;
    if (hits[hits.size() - 1].count)
      return fail(err, errc::invalid_graph, i, "grammar displays a forbidden clade");
    if (!math.rewind(mark)) return false;
  }
  const auto replay_work = work.used - before_replay;
  hash_text ref{}, obs{};
  format_hash(basis.reference_sha256, ref);
  format_hash(basis.observations_sha256, obs);
  return artifact("/RESULT.json", [&](byte_sink sink) noexcept {
    json_writer j{sink};
    j.object()
        .field("schema", "larch3.direct-topologies.v1")
        .field("complete", true)
        .field("global_coverage", true)
        .field("scope", "named_rooted_binary")
        .field("scoring", "unit_free_internal_fixed_reference_ua")
        .field("source_sha256", pin)
        .field("reference_sha256", ref)
        .field("observations_sha256", obs)
        .field("leaves", tips.size())
        .field("sites", input.sites)
        .field(opts.certificate ? "witness_upper" : "insertion_upper", upper)
        .field("minimum_changes", result.score)
        .field("represented_trees", count)
        .field("forced_clades", required.size())
        .field("retired_informative_sites", result.retired_sites)
        .field("active_sites", result.active_sites)
        .field("free_regions", result.free_regions)
        .field("max_free", result.max_free)
        .field("max_arity", result.max_arity)
        .field("max_table_arity", result.max_table)
        .field("table_cells", result.cells)
        .field("profiles", result.profiles)
        .field("joins", result.joins)
        .field("pruned", result.pruned)
        .field("chart_work", chart_work)
        .field("factor_work", factor_work)
        .field("replay_work", replay_work)
        .key("replay").object()
        .field("summarized", replay.summarized)
        .field("stars", replay.stars)
        .field("charts", replay.charts)
        .field("cells", replay.cells)
        .field("profiles", replay.profiles)
        .field("joins", replay.joins).end();
    if (opts.factor) write_factor(j, original, reduced, stats);
    if (opts.decompose) {
      j.key("decomposition").object()
          .field("work", prepass)
          .field("site_floor", proof.floor)
          .field("packed_floor", proof.packed)
          .field("relaxed_floor", proof.relaxed)
          .field("markers", proof.markers)
          .field("grid_clades", proof.grid_clades)
          .field("added_clades", required.size() - initial.size())
          .field("active_tips", proof.active)
          .field("compiled", proof.compiled)
          .field("partitions", proof.partitions)
          .key("pairs").array();
      for (const auto& pair : proof.pairs) {
        if (!work.take()) return false;
        j.object().field("left", pair.left).field("right", pair.right)
            .field("copies", pair.copies).field("extra", pair.extra).end();
      }
      j.end().end();
    }
    if (opts.joint) j.field("joint_clades", joint_clades);
    if (opts.frontier)
      j.field("forbidden_clades", forbidden.count)
          .field("skipped_subsets", result.skipped_subsets)
          .field("bypassed_free", result.bypassed_free)
          .field("reused", bool(opts.reuse));
    if (opts.certificate) write_dual(j, evidence);
    if (opts.repack && !write_repacking(j, plan)) return false;
    j.key("exclusions").array();
    for (size_t i = 0; i < required.size(); ++i) {
      const auto r = required[i];
      if (!work.take()) return false;
      j.object().field("mask", r.mask).field("mask_high", r.high).field("site", r.site);
      if (i >= required.size() - joint_clades) {
        j.field("joint", true);
      } else {
        j.field("weight", r.weight).field("round", r.round);
        if (r.omission) j.field("omission_floor", r.omission);
        else j.field("exchange", true);
      }
      j.end();
    }
    return j.end().end().finish_line();
  });
}

bool run::grammar_query() noexcept {
  buffer<uint64_t> tips{memory, true}, masks{memory, true};
  buffer<topology_bound_column> columns{memory, true};
  buffer<topology_bound_deviation> entries{memory, true};
  topology_bound_report basis{};
  uint64_t deviations{}, score{};
  if (!topology_intake::collect_leaves(source, false, tips, work, err) ||
      !topology_intake::check_routes(source, memory, work, nullptr, nullptr, err) ||
      !topology_intake::census(source, tips, columns, deviations, memory, work, basis, err)) return false;
  hash_text ref{}, obs{}, program{};
  format_hash(basis.reference_sha256, ref);
  format_hash(basis.observations_sha256, obs);
  family_grammar g{memory};
  {
    buffer<uint8_t> bytes{memory, true};
    if (!topology_receipt_detail::load_bytes(opts.program, bytes, work, err) || !work.take(bytes.size()))
      return false;
    ogi::sha256_digest hash{};
    if (!ogi::sha256({bytes.data(), bytes.size()}, hash))
      return fail(err, errc::overflow, 0, "grammar hash extent overflows");
    format_hash(hash, program);
    reader r{{reinterpret_cast<const char*>(bytes.data()), bytes.size()}, work, err};
    if (!r.parse(g, tips.size(), ref, obs, score)) {
      if (err.code != errc::none) return false;
      return fail(err, errc::malformed, r.cursor, "invalid grammar record");
    }
  }
  if (!check_grammar(g, memory, work, err) || !filters(tips.size(), masks)) return false;
  const symbolic_masks required{masks.data(), masks.size() / g.words};
  family_math math{memory, work, opts.max_limbs, opts.seed, err};
  buffer<natural> inside{memory, true};
  if (!grammar_count(g, required, math, memory, work, inside, err)) return false;
  const bool partial = opts.contains && required.count != tips.size() - 2;
  const natural total = partial ? natural{} : inside[inside.size() - 1];
  buffer<char> digits{memory, true};
  if (!math.decimal(total, digits)) return false;
  if (opts.refactor) {
    family_grammar reduced{memory};
    factor_report stats{};
    const string_view count{digits.data(), digits.size()};
    if (!factor_grammar(g, math, memory, work, reduced, stats, err) ||
        !emit_grammar(reduced, tips, basis, score, count)) return false;
    return artifact("/RESULT.json", [&](byte_sink sink) noexcept {
      json_writer j{sink};
      j.object()
          .field("schema", "larch3.factor-grammar.v1")
          .field("complete", true)
          .field("scope", "displayed_named_rooted_binary")
          .field("global_coverage", false)
          .field("source_sha256", pin)
          .field("grammar_sha256", program)
          .field("reference_sha256", ref)
          .field("observations_sha256", obs)
          .field("declared_score", score)
          .field("represented_trees", count);
      write_factor(j, g, reduced, stats);
      return j.end().finish_line();
    });
  }
  if ((opts.filters || opts.contains) && !artifact("/conditions.tsv", [&](byte_sink sink) noexcept {
        for (size_t i = 0; i < required.count; ++i)
          if (!work.take(g.words) || !write_mask(sink, required.data + i * g.words, g.words) ||
              !sink.write("\n")) return false;
        return sink.flush();
      })) return false;

  const uint64_t samples = total.count ? opts.samples : 0;
  if (opts.samples) {
    if (samples && !topology_intake::gather_columns(source, tips, columns, deviations, memory, entries,
                                                    work, err)) return false;
    const topology_bound_input input{columns.data(), columns.size(), tips.size()};
    const auto mark = math.checkpoint();
    if (!artifact("/samples.tsv", [&](byte_sink sink) noexcept {
          for (uint64_t i = 0; i < samples; ++i) {
            sampled_tree t{memory};
            if (!grammar_sample(g, required, inside, input, score, math, memory, work, t, err) ||
                !math.rewind(mark)) return false;
            if (!i && !artifact("/sample.pb", [&](byte_sink pb) noexcept {
                  return write_sample(pb, source, tips, input, t, memory, work, err);
                })) return false;
            if (!write_uint(sink, i) || !sink.write("\t")) return false;
            for (size_t j = tips.size(); j + 1 < t.children.size(); ++j)
              if (!work.take(t.words) || (j != tips.size() && !sink.write(",")) ||
                  !write_mask(sink, t.masks.data() + j * t.words, t.words)) return false;
            if (!sink.write("\n")) return false;
          }
          return sink.flush();
        }) ||
        !artifact("/scores.tsv", [&](byte_sink sink) noexcept {
          for (uint64_t i = 0; i < samples; ++i)
            if (!work.take() || !write_uint(sink, i) || !sink.write("\t") || !write_uint(sink, score) ||
                !sink.write("\n")) return false;
          return sink.flush();
        })) return false;
  }
  // An arbitrary input file can describe a strict subset or have an
  // unproved score. Global coverage requires replay of its producer.
  return artifact("/RESULT.json", [&](byte_sink sink) noexcept {
    json_writer j{sink};
    j.object()
        .field("schema", "larch3.grammar-query.v1")
        .field("complete", true)
        .field("scope", "displayed_named_rooted_binary")
        .field("source_sha256", pin)
        .field("grammar_sha256", program)
        .field("reference_sha256", ref)
        .field("observations_sha256", obs)
        .field("declared_score", score)
        .field("membership", opts.contains != nullptr)
        .field("required_clades", required.count)
        .field("distinct_topologies", string_view{digits.data(), digits.size()})
        .field("samples_requested", opts.samples)
        .field("samples", samples)
        .field("seed", opts.seed);
    return ranks(j, tips) && j.end().finish_line();
  });
}

}  // namespace matsen::larch3::family_commands
