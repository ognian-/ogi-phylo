#include "topology_family_commands.hpp"
#include "topology_family_sample.hpp"
#include "topology_family_steer.hpp"
#include "topology_family_priority.hpp"
#include "topology_family_project.hpp"
#include "topology_certify_intake.hpp"

namespace matsen::larch3::family_commands {
namespace {

struct draw_record {
  uint64_t source, score, proposals;
};
}  // namespace

bool run::refinements() noexcept {
  buffer<uint64_t> tips{memory, true}, conditions{memory, true}, masks{memory, true};
  if (!topology_intake::collect_leaves(source, true, tips, work, err)) return false;
  if (tips.size() < 2)
    return fail(err, errc::unsupported, tips.size(), "refinements require at least two tips");
  const auto words = (tips.size() + 63) / 64;
  if (!filters(tips.size(), conditions)) return false;
  const auto n = opts.unions + 1;
  family_math math{memory, work, opts.max_limbs, opts.seed, err};
  buffer<uint64_t> locks{memory, true}, nodes{memory, true};
  release_report released{memory};
  uint64_t assignment_bound{};
  if (opts.release) {
    if (n != 1 || opts.contains || !conditions.empty() || !opts.samples)
      return fail(err, errc::invalid_graph, 0, "edge release requires one unfiltered tree and samples");
    if (!filters(tips.size(), locks, true)) return false;
    // Dropping a changing edge can invalidate the original assignment.
    // Setting every internal state to the UA gives at most one change per
    // leaf and column, on every released topology. Fitch still scores each draw.
    if (!checked_mul(tips.size(), source.reference_sequence.size, assignment_bound))
      return fail(err, errc::overflow, 0, "refinement assignment bound overflows");
  }
  hash_text pins[8]{};
  uint64_t upper[8]{};
  size_t offsets[9]{};
  for (size_t i = 0; i < n; ++i) {
    graph extra{};
    buffer<uint64_t> names{memory, true};
    if (i && (!load(opts.others[i - 1], extra, pins[i]) ||
              !topology_intake::collect_leaves(extra, true, names, work, err) ||
              !topology_intake::same_observations(source, tips, extra, names, work, err)))
      return false;
    const auto& g = i ? extra : source;
    if (!topology_intake::check_routes(g, memory, work, &upper[i], nullptr, err) ||
        !contract(g, i ? names : tips, words, masks, memory, work, err, opts.release ? &nodes : nullptr))
      return false;
    if (opts.release && !release_clades(g, nodes, words, masks, locks, opts.release, opts.random_release,
                                        math, memory, work, released, err))
      return false;
    offsets[i + 1] = masks.size();
  }
  symbolic_masks members[8]{};
  for (size_t i = 0; i < n; ++i) {
    const size_t count = (offsets[i + 1] - offsets[i]) / words;
    members[i] = {count ? masks.data() + offsets[i] : nullptr, count};
  }
  topology_bound_report basis{};
  uint64_t deviations = 0;
  buffer<topology_bound_column> columns{memory, true};
  buffer<topology_bound_deviation> entries{memory, true};
  if (!topology_intake::census(source, tips, columns, deviations, memory, work, basis, err)) return false;
  hash_text obs{}, ref{};
  format_hash(basis.observations_sha256, obs);
  format_hash(basis.reference_sha256, ref);
  symbolic_result result{memory};
  const symbolic_masks requested{conditions.data(), conditions.size() / words};
  if (!opts.contains || requested.count == tips.size() - 2) {
    if (!symbolic(tips.size(), members, n, requested, math, memory, work, result, err)) return false;
  }
  if (!artifact("/hierarchy.tsv",
                [&](byte_sink sink) noexcept {
                  for (size_t i = 0; i < n; ++i) {
                    if (!write_uint(sink, i) || !sink.write("\t")) return false;
                    for (size_t j = 0; j < members[i].count; ++j)
                      if (!work.take(words) || (j && !sink.write(",")) ||
                          !write_mask(sink, members[i].data + j * words, words))
                        return false;
                    if (!sink.write("\n")) return false;
                  }
                  return sink.flush();
                }) ||
      !artifact("/conditions.tsv", [&](byte_sink sink) noexcept {
        for (size_t i = 0; i < conditions.size(); i += words)
          if (!write_mask(sink, conditions.data() + i, words) || !sink.write("\n")) return false;
        return sink.flush();
      }))
    return false;

  if (opts.release) {
    if (!artifact("/released.tsv", [&](byte_sink sink) noexcept {
          for (size_t i = 0; i < released.costs.size(); ++i) {
            const auto row = released.costs[i];
            if (!work.take(words) || !write_mask(sink, released.masks.data() + i * words, words) || !sink.write("\t") ||
                !write_uint(sink, row.mutations) || !sink.write("\t") ||
                !write_uint(sink, row.recurrent) || !sink.write("\n")) return false;
          }
          return sink.flush();
        }) ||
        !artifact("/protected.tsv", [&](byte_sink sink) noexcept {
          for (size_t i = 0; i < locks.size(); i += words)
            if (!work.take(words) || !write_mask(sink, locks.data() + i, words) || !sink.write("\n")) return false;
          return sink.flush();
        }))
      return false;
  }
  priority_result priority{};
  if (opts.probes) {
    if (!prioritize(result, opts.probes, math, memory, work, priority, err)) return false;
    if (!artifact("/probes.tsv", [&](byte_sink sink) noexcept {
          const auto child_word = [&](size_t id, size_t w) noexcept -> uint64_t {
            if (id < tips.size()) return id / 64 == w ? uint64_t{1} << (id % 64) : 0;
            return result.masks[(id - tips.size()) * words + w];
          };
          buffer<char> digits{memory, true};
          buffer<uint64_t> mask{memory, true};
          if (!mask.resize(words, err)) return false;
          const char* labels[] = {"lexical", "marginal", "conditional"};
          for (size_t mode = 0; mode < 3; ++mode) {
            for (size_t i = 0; i < priority.probes; ++i) {
              const auto& q = priority.runs[mode][i];
              digits.clear();
              if (!work.take(words) || !math.decimal(q.numerator, digits)) return false;
              for (size_t w = 0; w < words; ++w) mask[w] = child_word(q.left, w) | child_word(q.right, w);
              if (!sink.write(labels[mode]) || !sink.write("\t") || !write_uint(sink, i + 1) ||
                  !sink.write("\t") || !write_mask(sink, mask.data(), words) || !sink.write("\t") ||
                  !write_uint(sink, q.patterns) || !sink.write("\t") ||
                  !sink.write({digits.data(), digits.size()}) || !sink.write("\n"))
                return false;
            }
          }
          return sink.flush();
        }))
      return false;
  }
  buffer<draw_record> scores{memory, true};
  uint64_t proposals{};
  if (opts.samples) {
    if (result.total.count &&
        !topology_intake::gather_columns(source, tips, columns, deviations, memory, entries, work, err))
      return false;
    const topology_bound_input input{columns.data(), columns.size(), tips.size()};
    const auto start = math.checkpoint();
    if (!artifact("/samples.tsv",
                  [&](byte_sink sink) noexcept {
                    for (uint64_t i = 0; result.total.count && i < opts.samples; ++i) {
                      sampled_tree t{memory};
                      if (!sample_union(input, result, opts.release ? &assignment_bound : upper,
                                        math, memory, work, t, err) ||
                          !math.rewind(start))
                        return false;
                      if (!i && !artifact("/sample.pb", [&](byte_sink pb) noexcept {
                            return write_sample(pb, source, tips, input, t, memory, work, err);
                          }))
                        return false;
                      if (!write_uint(sink, i) || !sink.write("\t")) return false;
                      for (size_t j = tips.size(); j + 1 < t.children.size(); ++j)
                        if (!work.take(words) || (j != tips.size() && !sink.write(",")) ||
                            !write_mask(sink, t.masks.data() + j * words, words))
                          return false;
                      if (!sink.write("\n") || !scores.push({t.source, t.score, t.draws}, err)) return false;
                      proposals += t.draws;
                    }
                    return sink.flush();
                  }) ||
        !artifact("/scores.tsv", [&](byte_sink sink) noexcept {
          for (size_t i = 0; i < scores.size(); ++i) {
            const auto row = scores[i];
            if (!work.take() || !write_uint(sink, i) || !sink.write("\t") || !write_uint(sink, row.source) ||
                !sink.write("\t") || !write_uint(sink, row.score) || !sink.write("\t") ||
                !write_uint(sink, row.proposals) || !sink.write("\n"))
              return false;
          }
          return sink.flush();
        }))
      return false;
  }
  return artifact("/RESULT.json", [&](byte_sink sink) noexcept {
    json_writer j{sink};
    buffer<char> digits{memory, true};
    const auto count = [&](natural value) noexcept {
      digits.clear();
      if (!math.decimal(value, digits)) return false;
      j.string({digits.data(), digits.size()});
      return true;
    };
    j.object()
        .field("schema", "larch3.symbolic-refinements.v1")
        .field("complete", true)
        .field("scope", opts.release ? "binary_refinements_after_edge_release" :
                                      "binary_refinements_of_contracted_witnesses")
        .field("global_coverage", false)
        .field("source_sha256", pin)
        .field("observations_sha256", obs)
        .field("reference_sha256", ref)
        .field("leaves", tips.size())
        .field("conditions", requested.count)
        .field("exact_membership", opts.contains != nullptr)
        .field("samples_requested", opts.samples)
        .field("samples", scores.size())
        .field("seed", opts.seed)
        .field("proposals", proposals);
    if (opts.release)
      j.field("released_clades", opts.release)
          .field("protected_clades", locks.size() / words)
          .field("protection_scope", "sampled_starts_only")
          .field("release_policy", opts.random_release ? "shuffle" : "mutation_tournament")
          .field("witness_bound_guaranteed", false)
          .field("assignment_bound", assignment_bound)
          .field("assignment_bound_basis", "all_internal_states_equal_reference");
    j.key("distinct_topologies");
    if (!count(result.total)) return false;
    j.key("sum_with_multiplicity");
    if (!count(result.sum)) return false;
    j.key("witnesses").array();
    for (size_t i = 0; i < n; ++i) {
      auto m = result.members[i];
      size_t width{};
      for (size_t k = m.begin; k < m.begin + m.regions; ++k)
        if (result.regions[k].count > width) width = result.regions[k].count;
      j.object()
          .field("sha256", i ? pins[i] : pin)
          .field("score", upper[i])
          .field("required_clades", members[i].count)
          .field("max_arity", width)
          .key("trees");
      if (!count(m.count)) return false;
      j.end();
    }
    j.end();
    if (opts.probes) {
      j.field("probe_candidates", priority.candidates)
          .field("probes_requested", opts.probes)
          .field("probes", priority.probes)
          .key("expected_fraction_denominator");
      if (!count(priority.denominator)) return false;
    }
    j.key("intersection_counts").array();
    for (size_t i = 1; i < (size_t{1} << n); ++i)
      if (!count(result.intersections[i])) return false;
    j.end();
    return ranks(j, tips) && j.end().finish_line();
  });
}

}  // namespace matsen::larch3::family_commands
