#include "topology_family_commands.hpp"
#include "topology_family_adaptive.hpp"
#include "topology_family_clauses.hpp"
#include "topology_family_multiset.hpp"
#include "topology_family_pairs.hpp"
#include "topology_family_profiles.hpp"

namespace matsen::larch3::family_commands {

bool score_block(topology_bound_input input, const profile_report& report, uint64_t ceiling,
                 symbolic_masks required, symbolic_masks banned, family_math& math, memory_budget& memory,
                 topology_bound_meter& work, multiset_result& result, error& err) noexcept {
  // All resolutions pay the certified invariant columns once. Only
  // columns with a topology-dependent response reach the joint DP.
  if (report.constant > ceiling) return true;
  buffer<topology_bound_column> active{memory, true};
  if (!work.take(report.active.size()) || !active.reserve(report.active.size(), err)) return false;
  for (auto s : report.active)
    if (!active.push(input.columns[s], err)) return false;
  if (!multiset_chart({active.data(), active.size(), input.leaves}, required, ceiling - report.constant,
                      math, memory, work, result, err, banned)) return false;
  if (result.count.count) {
    if (result.score > ceiling - report.constant)
      return fail(err, errc::invalid_graph, result.score, "multiset score exceeds cutoff");
    result.score += report.constant;
  }
  result.constant += report.constant;
  return true;
}

namespace {

struct partitions {
  topology_bound_input input;
  uint64_t ceiling;
  bool score;
  family_math& math;
  memory_budget& memory;
  topology_bound_meter& work;
  error& err;
  const hierarchy_plan& plan;
  const plan_prices& price;
  const joint_state& state;
  byte_sink sink{}, proofs{};
  // The clause solver rewinds its arithmetic pool after each leaf.
  // Keep the aggregate in a separate arena with the same resource meter.
  family_math totals;
  adaptive_inputs* adaptive{};
  natural largest{}, sum{}, remaining{};
  size_t count{}, max_arity{}, max_types{}, rejected{};
  multiset_result optimum{};
  uint64_t dp_work{};

  bool masks(symbolic_masks rows, size_t width) noexcept {
    if (!sink.write("\t")) return false;
    if (!rows.count) return sink.write("-");
    for (size_t i = 0; i < rows.count; ++i)
      if (!work.take(width) || (i && !sink.write(",")) ||
          !write_mask(sink, rows.data + i * width, width)) return false;
    return true;
  }

  bool number(uint64_t value) noexcept { return sink.write("\t") && write_uint(sink, value); }

  bool digits(natural value) noexcept {
    buffer<char> text{memory, true};
    return math.decimal(value, text) && sink.write("\t") && sink.write({text.data(), text.size()});
  }

  bool add(uint64_t& total, uint64_t value) noexcept {
    return checked_add(total, value, total) || fail(err, errc::overflow, count, "partition totals overflow");
  }

  bool visit(const symbolic_result& tree, symbolic_masks forbidden, natural mass) noexcept {
    profile_report p{memory};
    int cmp{};
    if (!profile_hierarchy(input, tree, forbidden, math, memory, work, p, err) ||
        !math.compare(p.residual, mass, cmp)) return false;
    if (cmp || !mass.count)
      return fail(err, errc::invalid_graph, count, "inconsistent residual partition");
    natural size{}, amount{};
    if (!totals.import_count(math, mass, amount) || !totals.add(sum, amount, sum) ||
        !totals.import_count(math, p.max_cells, size) || !totals.compare(size, largest, cmp)) return false;
    if (cmp > 0) largest = size;
    if (p.max_arity > max_arity) max_arity = p.max_arity;
    if (p.max_types > max_types) max_types = p.max_types;
    const symbolic_masks required{tree.masks.data(), tree.regions.size() - 1};
    bool excluded{};
    if (!price_partition(input, ceiling, plan, price, state, required, forbidden, memory,
                         work, proofs, excluded, err)) return false;
    if (excluded) ++rejected;
    else if (!totals.add(remaining, amount, remaining) ||
             (adaptive && !adaptive->save(count + 1, tree.words, required, forbidden, amount, work, err)))
      return false;
    if (!work.take() || !write_uint(sink, ++count) || !masks(required, tree.words) ||
        !masks(forbidden, tree.words) || !digits(mass) || !number(p.max_arity) ||
        !number(p.max_types) || !digits(p.max_cells) || !number(p.active_sites) || !number(p.constant))
      return false;
    if (!score) return sink.write("\t-\t-\t-\t-\t-\t-\n");

    const auto start = work.used;
    multiset_result local{};
    if (!score_block(input, p, ceiling, required, forbidden, math, memory, work, local, err) ||
        !add(dp_work, work.used - start) || !add(optimum.cells, local.cells) ||
        !add(optimum.profiles, local.profiles) || !add(optimum.joins, local.joins) ||
        !add(optimum.pruned, local.pruned)) return false;
    if (excluded && local.count.count)
      return fail(err, errc::invalid_graph, count, "exclusion contradicted by a feasible partition");
    if (local.count.count && local.score <= optimum.score) {
      natural n{};
      if (!totals.import_count(math, local.count, n)) return false;
      if (local.score < optimum.score) {
        optimum.score = local.score;
        optimum.count = n;
      } else if (!totals.add(optimum.count, n, optimum.count)) return false;
    }
    return (local.count.count ? number(local.score) : sink.write("\t-")) && digits(local.count) &&
           number(local.cells) && number(local.profiles) && number(local.joins) && number(local.pruned) &&
           sink.write("\n");
  }

  static bool callback(void* ptr, const symbolic_result& tree, symbolic_masks banned,
                       natural mass) noexcept {
    return static_cast<partitions*>(ptr)->visit(tree, banned, mass);
  }
};

}  // namespace

bool run::premise(const char* suffix, buffer<uint8_t>& raw, string_view& text) noexcept {
  path file{};
  struct stat st{};
  if (!join(file, opts.reuse, suffix, err)) return false;
  if (::lstat(file, &st) || !S_ISREG(st.st_mode))
    return fail(err, errc::io, 0, "missing joint plan input");
  if (st.st_size && !topology_receipt_detail::load_bytes(file, raw, work, err)) return false;
  text = {raw.empty() ? "" : reinterpret_cast<const char*>(raw.data()), raw.size()};
  return true;
}

bool run::frontier(topology_bound_input input, uint64_t ceiling, const hierarchy_plan& plan,
                   const plan_prices& price, const joint_state& state, const symbolic_result& tree,
                   symbolic_masks required, symbolic_masks banned, natural left, family_math& math) noexcept {
  const auto begin = work.used;
  profile_report report{memory};
  int cmp{};
  if (!profile_hierarchy(input, tree, banned, math, memory, work, report, err) ||
      !math.compare(report.residual, left, cmp)) return false;
  if (cmp) return fail(err, errc::invalid_graph, 0, "junction counts differ from full residual count");
  const auto profiled = work.used;
  if (!artifact("/profiles.tsv", [&](byte_sink sink) noexcept {
        return write_profiles(report, math, memory, work, sink, err) && sink.flush();
      })) return false;

  multiset_result optimum{};
  buffer<char> trees{memory, true};
  const auto start = work.used;
  if (opts.multiset) {
    if (!score_block(input, report, ceiling, required, banned, math, memory, work, optimum, err))
      return false;
    if ((!optimum.count.count && !opts.if_better) || optimum.score < certificate_lower)
      return fail(err, errc::invalid_graph, ceiling, "multiset score outside verified bounds");
    if (!math.decimal(optimum.count, trees)) return false;
  }
  const auto counted = work.used;
  if (opts.disjoint || opts.continuation()) {
    if (!disjoint_partitions(*this, input, ceiling, plan, price, state, math, optimum, required, banned, left))
      return false;
  } else if (opts.propagate) {
    if (!propagate_partitions(*this, input, ceiling, plan, price, state, math, optimum, required, banned, left))
      return false;
  } else if (opts.extend && !extend_partitions(*this, input, ceiling, plan, price, state, math, optimum))
    return false;

  pair_ranking ranking{memory};
  buffer<uint8_t> rejected{memory, true};
  natural best{};
  size_t eliminated{};
  if (opts.pairs && !rank_pairs(input, state, required, banned, left, opts.pairs, math,
                               memory, work, ranking, err)) return false;
  const auto ranked = work.used;
  clause_report paired{}, closed{};
  buffer<uint64_t> need{memory, true}, avoid{memory, true};
  adaptive_inputs seeds{memory};
  partitions parts{input, ceiling, opts.partitioned, math, memory, work, err, plan, price, state, {}, {},
                   family_math{memory, work, opts.max_limbs, 0, err}, opts.adaptive ? &seeds : nullptr};
  buffer<char> raw_mass{memory, true}, final_mass{memory, true}, max_extent{memory, true}, winners{memory, true};
  buffer<char> surviving{memory, true};
  if (opts.pairs) {
    if (!artifact("/pairs.tsv", [&](byte_sink sink) noexcept {
          return probe_pairs(input, ceiling, plan, price, state, ranking.selected, memory, work,
                             sink, rejected, err) && sink.flush();
        })) return false;
    if (rejected.size() != ranking.rows.size())
      return fail(err, errc::invalid_graph, rejected.size(), "incomplete pair probes");
    if (!artifact("/masses.tsv", [&](byte_sink sink) noexcept {
          if (!sink.write("rank\tfirst\tsecond\tpp\tpx\txp\txx\trejected\tremoved\n")) return false;
          buffer<char> digits{memory, true};
          const auto field = [&](natural n) noexcept {
            digits.clear();
            return math.decimal(n, digits) && sink.write("\t") && sink.write({digits.data(), digits.size()});
          };
          for (size_t i = 0; i < ranking.rows.size(); ++i) {
            const auto& row = ranking.rows[i];
            if (!work.take() || !write_uint(sink, i + 1) || !sink.write("\t") ||
                !write_uint(sink, row.pair.first) || !sink.write("\t") || !write_uint(sink, row.pair.second))
              return false;
            natural removed{};
            for (size_t j = 0; j < 4; ++j) {
              if (!field(row.branch[j])) return false;
              if (rejected[i] & (1u << j)) {
                if (!math.add(removed, row.branch[j], removed)) return false;
                ++eliminated;
              }
            }
            if (!math.compare(removed, best, cmp)) return false;
            if (cmp > 0) best = removed;
            if (!sink.write("\t") || !write_uint(sink, rejected[i]) || !field(removed) ||
                !sink.write("\n")) return false;
          }
          return sink.flush();
        })) return false;
    if (!math.compare(best, left, cmp)) return false;
    if (cmp >= 0 && !opts.if_better)
      return fail(err, errc::invalid_graph, ceiling, "pair proof contradicts the supplied witness");

    // The branch rejections overlap. Count their union by disjoint
    // case splits, then condition on the additional implication proofs.
    if (!clause_count(input, required, banned, ranking.selected, rejected, math,
                      memory, work, paired, err) ||
        !artifact("/closure.tsv", [&](byte_sink sink) noexcept {
          return probe_closure(input, ceiling, plan, price, state, ranking.selected, rejected,
                               memory, work, sink, need, avoid, err) && sink.flush();
        })) return false;
    const clause_visitor visitor{&parts, partitions::callback};
    if (!artifact("/prices.tsv", [&](byte_sink proofs) noexcept {
          parts.proofs = proofs;
          if (!proofs.write("record\ttarget\tperfect\tpositive\tbase\tdirect_n\tdirect_d\tpacked_n"
                            "\tpacked_d\trejected\twork\tpacking\n")) return false;
          return artifact("/partitions.tsv", [&](byte_sink sink) noexcept {
            parts.sink = sink;
            return sink.write("leaf\trequired\tforbidden\tmass\tarity\ttypes\tmax_cells\tactive\tconstant"
                              "\tscore\ttrees\tcells\tprofiles\tjoins\tpruned\n") &&
                   clause_count(input, required, banned, ranking.selected, rejected, math, memory,
                                work, closed, err, &need, &avoid, &visitor) && sink.flush();
          }) && proofs.flush();
        })) return false;
    natural check{};
    if (!math.import_count(parts.totals, parts.sum, check) || !math.compare(check, closed.count, cmp))
      return false;
    if (cmp || (!opts.if_better && !parts.remaining.count))
      return fail(err, errc::invalid_graph, ceiling, "inconsistent closed partition count");
    if (!math.compare(closed.count, paired.count, cmp)) return false;
    if (cmp > 0) return fail(err, errc::invalid_graph, ceiling, "closure enlarged residual space");
    if (!math.sub(left, best, check) || !math.compare(paired.count, check, cmp)) return false;
    if (cmp > 0) return fail(err, errc::invalid_graph, ceiling, "pair union missed an exclusion");
    if (!math.decimal(paired.count, raw_mass) || !math.decimal(closed.count, final_mass) ||
        !parts.totals.decimal(parts.largest, max_extent) ||
        !parts.totals.decimal(parts.remaining, surviving)) return false;
    if (opts.partitioned) {
      auto& o = parts.optimum;
      if ((!opts.if_better && !o.count.count) || o.score < certificate_lower)
        return fail(err, errc::invalid_graph, ceiling, "partitioned score outside verified bounds");
      if (!parts.totals.decimal(o.count, winners)) return false;
      if (opts.multiset && (o.score != optimum.score ||
          string_view{winners.data(), winners.size()} != string_view{trees.data(), trees.size()}))
        return fail(err, errc::invalid_graph, ceiling, "partitioned and original charts disagree");
    }
    if (opts.adaptive &&
        !refine_partitions(*this, input, ceiling, plan, price, state, seeds, parts.totals,
                           parts.remaining, parts.optimum)) return false;
  }
  buffer<char> largest{memory, true}, total{memory, true}, maximum{memory, true};
  if (!math.decimal(report.max_cells, largest) || !math.decimal(report.total_cells, total) ||
      !math.decimal(best, maximum)) return false;
  return artifact("/frontier.json", [&](byte_sink sink) noexcept {
    json_writer j{sink};
    j.object()
        .field("schema", "larch3.frontier.v1")
        .field("source_sha256", pin)
        .field("ceiling", ceiling)
        .field("conditional", opts.if_better)
        .field("reused", bool(opts.reuse))
        .field("required_clades", required.count)
        .field("forbidden_clades", banned.count)
        .field("active_sites", report.active_sites)
        .field("invariant_sites", report.invariant_sites)
        .field("constant", report.constant)
        .field("free_regions", report.free_regions)
        .field("max_arity", report.max_arity)
        .field("max_types", report.max_types)
        .field("max_group", report.max_group)
        .field("max_local", report.max_local)
        .field("max_bans", report.max_bans)
        .field("max_cells", string_view{largest.data(), largest.size()})
        .field("total_cells", string_view{total.data(), total.size()})
        .field("profile_work", profiled - begin);
    if (opts.extend) j.field("extension_premise_sha256", opts.extend);
    if (opts.propagate) j.field("propagated", true);
    if (opts.disjoint) j.field("disjoint", true);
    if (opts.resume_boxes) j.field("resumed_boxes", true);
    if (opts.continue_boxes) j.field("continued_boxes", true);
    if (opts.multiset) {
      j.key("multiset").object();
      if (optimum.count.count) j.field("score", optimum.score);
      j.field("trees", string_view{trees.data(), trees.size()})
          .field("constant", optimum.constant).field("active", optimum.active)
          .field("max_types", optimum.max_types).field("max_cells", optimum.max_cells)
          .field("cells", optimum.cells).field("profiles", optimum.profiles)
          .field("joins", optimum.joins).field("pruned", optimum.pruned)
          .field("work", counted - start).end();
    }
    if (opts.pairs) {
      j.field("candidates", ranking.candidates)
          .field("pair_budget", opts.pairs).field("pair_count", ranking.rows.size())
          .field("ranking_work", ranked - counted)
          .field("pair_cases_rejected", eliminated)
          .field("removed_max", string_view{maximum.data(), maximum.size()})
          .field("paired_residual", string_view{raw_mass.data(), raw_mass.size()})
          .field("closure_required", need.size()).field("closure_forbidden", avoid.size())
          .field("closed_residual", string_view{final_mass.data(), final_mass.size()})
          .field("partition_count", parts.count)
          .field("partitions_rejected", parts.rejected)
          .field("priced_residual", string_view{surviving.data(), surviving.size()})
          .field("partition_max_arity", parts.max_arity)
          .field("partition_max_types", parts.max_types)
          .field("partition_max_cells", string_view{max_extent.data(), max_extent.size()});
      if (opts.adaptive) j.field("adaptive_budget", opts.adaptive);
      if (opts.partitioned) {
        const auto& o = parts.optimum;
        j.key("partitioned").object();
        if (o.count.count) j.field("score", o.score);
        j.field("trees", string_view{winners.data(), winners.size()})
            .field("cells", o.cells).field("profiles", o.profiles).field("joins", o.joins)
            .field("pruned", o.pruned).field("work", parts.dp_work).end();
      }
    }
    return j.end().finish_line();
  });
}
}  // namespace matsen::larch3::family_commands
