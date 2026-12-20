#include "topology_family_consensus.hpp"
#include "topology_family_extension.hpp"
#include "topology_family_residual.hpp"

namespace matsen::larch3::family_commands {
namespace {

struct decision {
  size_t proof{};  // Present first, then absent.
  bool yes{}, no{}, cut_yes{}, cut_no{};
};

struct sweep : extension_base {
  symbolic_masks base_required, base_forbidden;
  natural base;
  adaptive_inputs live{memory};
  byte_sink deductions{}, cross{}, best{}, variants{}, common{};
  size_t rounds{}, tests{}, pairs{}, cuts{}, reductions{}, common_yes{}, common_no{};
  uint64_t common_work{};
  natural initial{}, removed{}, common_mass{};
  bool common_rejected{};

  bool bound(bool& exclude) noexcept {
    const auto start = work.used;
    best_stats stats{};
    if (!price_best(input, ceiling, plan, price, state, need(), avoid(), memory, work,
                    best, exclude, err, stats)) return false;
    const auto cost = work.used - start;
    pricing_work += cost;
    if (!write_uint(variants, ++proofs) || !number(variants, stats.winner)) return false;
    for (size_t i = 0; i < 4; ++i)
      if (!number(variants, stats.numerator[i]) || !number(variants, stats.denominator[i])) return false;
    return number(variants, cost) && variants.write("\n");
  }

  // The added requirements are conditions, so a crossing proves an
  // empty intersection instead of indicating a malformed input tree.
  bool intersect(size_t original, natural& result) noexcept {
    const symbolic_masks parent{required.data(), original / width};
    const auto extra = required.size() - original;
    const symbolic_masks query{extra ? required.data() + original : nullptr, extra / width};
    family_math math{memory, work, job.opts.max_limbs, 0, err};
    symbolic_result tree{memory};
    if (!symbolic(input.leaves, &parent, 1, query, math, memory, work, tree, err)) return false;
    natural mass{};
    if (tree.total.count && !residual_count(tree, avoid(), math, memory, work, mass, err)) return false;
    return totals.import_count(math, mass, result);
  }

  // Every pair is tested against the unmodified parent. Use one fresh
  // intersection and both marginals to recover the four disjoint counts.
  bool pair(const question_set& set, size_t i, size_t j, buffer<decision>& answers) noexcept {
    const auto& a = set.rows[i];
    const auto& b = set.rows[j];
    const auto* x = set.masks.data() + a.begin;
    const auto* y = set.masks.data() + b.begin;
    const auto mark = totals.checkpoint(), original = required.size();
    natural cell[4]{};
    if (!append(required, x) || !append(required, y) || !intersect(original, cell[0]) ||
        !required.resize(original, err) || !totals.sub(a.yes_mass, cell[0], cell[1]) ||
        !totals.sub(b.yes_mass, cell[0], cell[2]) || !totals.sub(a.no_mass, cell[2], cell[3])) return false;
    if (!write_uint(cross, rounds) || !number(cross, i + 1) || !number(cross, j + 1)) return false;
    for (auto mass : cell)
      if (!digits(cross, mass)) return false;

    unsigned empty{}, excluded{};
    for (unsigned k = 0; k < 4; ++k) {
      size_t proof{};
      if (!cell[k].count) {
        empty |= 1u << k;
      } else {
        bool reject{};
        if (!child(x, !(k & 2), [&]() noexcept {
              return child(y, !(k & 1), [&]() noexcept { return bound(reject); });
            })) return false;
        if (reject) excluded |= 1u << k;
        proof = proofs;
      }
      if (!number(cross, proof)) return false;
    }
    const auto possible = 15u & ~(empty | excluded);
    answers[i].cut_yes |= !(possible & 3);
    answers[i].cut_no |= !(possible & 12);
    answers[j].cut_yes |= !(possible & 5);
    answers[j].cut_no |= !(possible & 10);
    ++pairs;
    return number(cross, excluded) && cross.write("\n") && totals.rewind(mark);
  }

  bool probe(natural mass, bool paired, bool& used_pairs, natural& kept) noexcept {
    question_set set{memory};
    if (!questions(input, state, need(), avoid(), mass, job.opts.max_limbs, totals, memory, work, set, err))
      return false;
    buffer<decision> answers{memory, true};
    const auto n = set.rows.size();
    if (!work.take(n) || !answers.resize(n, err)) return false;
    bool changed{};
    for (size_t i = 0; i < n; ++i) {
      auto& a = answers[i];
      const auto* key = set.masks.data() + set.rows[i].begin;
      a.proof = proofs + 1;
      if (!child(key, true, [&]() noexcept { return bound(a.yes); }) ||
          !child(key, false, [&]() noexcept { return bound(a.no); })) return false;
      a.cut_yes = a.yes;
      a.cut_no = a.no;
      changed |= a.yes || a.no;
      ++tests;
    }
    // A forced singleton shrinks the next pair menu. Exhaust pairs only
    // when the cheaper pass has reached its fixed point.
    used_pairs = paired && !changed && n >= 2;
    if (used_pairs)
      for (size_t i = 0; i < n; ++i)
        for (size_t j = i + 1; j < n; ++j)
          if (!work.take() || !pair(set, i, j, answers)) return false;

    const auto original = required.size(), bans = forbidden.size();
    bool conflict{};
    for (size_t i = 0; i < n; ++i) {
      const auto& q = set.rows[i];
      const auto& a = answers[i];
      const auto* key = set.masks.data() + q.begin;
      if (!work.take(width) || !write_uint(deductions, rounds) || !number(deductions, i + 1) ||
          !number(deductions, q.site) || !number(deductions, q.states) ||
          !number(deductions, q.binary) || !deductions.write("\t") || !write_mask(deductions, key, width) ||
          !digits(deductions, q.yes_mass) || !digits(deductions, q.no_mass) ||
          !digits(deductions, q.yes_cells) || !digits(deductions, q.no_cells) ||
          !number(deductions, a.proof) || !number(deductions, a.proof + 1) ||
          !number(deductions, a.yes) || !number(deductions, a.no) ||
          !number(deductions, a.cut_yes) || !number(deductions, a.cut_no) ||
          !deductions.write("\n")) return false;
      if (!a.cut_yes && !a.cut_no) continue;
      changed = true;
      conflict |= a.cut_yes && a.cut_no;
      cuts += unsigned(a.cut_yes) + unsigned(a.cut_no);
      if (!conflict && !append(a.cut_yes ? forbidden : required, key)) return false;
    }
    if (!changed) {
      kept = mass;
      return true;
    }
    if (!conflict && !intersect(original, kept)) return false;
    if (!kept.count) {
      // The exact control, if enabled, must score the original family.
      return required.resize(original, err) && forbidden.resize(bans, err);
    }
    int order{};
    if (!totals.compare(kept, mass, order)) return false;
    return order < 0 || invalid(rounds, "a forced two-sided question did not decrease mass");
  }

  bool trace(size_t seed, bool focus, bool paired) noexcept {
    natural expected{};
    for (size_t step = 1; ; ++step) {
      family_math math{memory, work, job.opts.max_limbs, 0, err};
      symbolic_result tree{memory};
      profile_report profile{memory};
      const auto req = need();
      natural mass{}, cells{};
      if (!symbolic(input.leaves, &req, 1, {}, math, memory, work, tree, err) ||
          !profile_hierarchy(input, tree, avoid(), math, memory, work, profile, err) ||
          !totals.import_count(math, profile.residual, mass) ||
          !totals.import_count(math, profile.max_cells, cells)) return false;
      int order{};
      if (step == 1) {
        if (!totals.add(initial, mass, initial)) return false;
      } else if (!totals.compare(mass, expected, order)) return false;
      if (order || !mass.count) return invalid(seed, "inconsistent propagation count");

      // Serialize the parent masks before appending its deductions.
      bool reject{};
      if (!bound(reject) || !write_uint(families, ++rounds) || !number(families, seed) ||
          !number(families, step) || !list(need()) || !list(avoid()) || !digits(families, mass) ||
          !number(families, profile.max_arity) || !number(families, profile.max_types) ||
          !digits(families, cells) || !number(families, proofs) || !number(families, reject)) return false;
      bool used_pairs{};
      natural kept{}, lost{};
      if (!reject) {
        if (focus) {
          const auto mark = totals.checkpoint();
          if (!probe(mass, paired, used_pairs, kept) || !totals.retain(mark, kept)) return false;
        } else kept = mass;
      }
      // Only count the difference between successive nested families.
      // Losses at different steps and in different seeds are disjoint.
      if (!totals.sub(mass, kept, lost) || !totals.add(removed, lost, removed)) return false;
      const bool again = kept.count && lost.count;
      if (!families.write(reject || !focus ? "\troot" : used_pairs ? "\tpair" : "\tsingle") ||
          !families.write(reject ? "\trejected" : !focus ? "\tcarried" : !kept.count ? "\tclosed"
                          : again ? "\treduce" : "\tfixed") ||
          !digits(families, kept) || !digits(families, lost)) return false;
      if (again) {
        if (!families.write("\t-\t-\n")) return false;
        expected = kept;
        ++reductions;
        continue;
      }
      if (!kept.count) {
        ++rejected;
      } else {
        ++open;
        if (!live.save(seed, width, need(), avoid(), mass, work, err) ||
            !totals.add(residual, mass, residual) || !totals.compare(cells, largest, order)) return false;
        if (order > 0) largest = cells;
      }
      if (job.opts.partitioned) return control(seed, profile, math, !kept.count);
      return families.write("\t-\t-\n");
    }
  }

  bool consensus() noexcept {
    if (!open) return common.write("site\tstates\tbinary\tmask\trequired\tforbidden\n");
    const auto start = work.used;
    if (!common_clades(job, input, state, base_required, base_forbidden, base,
                       live, totals, required, forbidden, common)) return false;
    if (need().count < base_required.count || avoid().count < base_forbidden.count)
      return invalid(0, "missing base constraints");
    common_yes = need().count - base_required.count;
    common_no = avoid().count - base_forbidden.count;
    int lower{}, upper{};
    if (!intersect(required.size(), common_mass) || !totals.compare(common_mass, residual, lower) ||
        !totals.compare(common_mass, base, upper)) return false;
    if (lower < 0 || upper > 0) return invalid(0, "common clades have inconsistent mass");
    common_work = work.used - start;
    if (!bound(common_rejected)) return false;
    return !common_rejected || job.opts.if_better || invalid(0, "common proof excluded the witness");
  }

  bool solve() noexcept {
    buffer<uint8_t> focus{memory, true}, paired{memory, true};
    if (!select(job.opts.focus, focus) || !select(job.opts.pair_focus, paired) ||
        !work.take(paired.size())) return false;
    for (size_t i = 0; i < paired.size(); ++i)
      if (paired[i] && !focus[i]) return invalid(seeds.roots[i].leaf, "pair-focus must be a subset of focus");
    if (!best.write("record\ttarget\tperfect\tpositive\tbase\tdirect_n\tdirect_d\tpacked_n"
                    "\tpacked_d\trejected\twork\tpacking\n") ||
        !variants.write("proof\twinner\tn0\td0\tn1\td1\tn2\td2\tn3\td3\twork\n") ||
        !families.write("round\tseed\tstep\trequired\tforbidden\tmass\tarity\ttypes\tmax_cells\tproof"
                        "\trejected\tstage\tstatus\tkept\tremoved\tscore\ttrees\n") ||
        !deductions.write("round\tindex\tsite\tstates\tbinary\tmask\tyes_mass\tno_mass\tyes_cells\tno_cells"
                          "\tyes_proof\tno_proof\tyes_rejected\tno_rejected\tcut_yes\tcut_no\n") ||
        !cross.write("round\tfirst\tsecond\tyy_mass\tyn_mass\tny_mass\tnn_mass\tyy_proof\tyn_proof"
                     "\tny_proof\tnn_proof\trejected\n")) return false;
    for (size_t i = 0; i < seeds.roots.size(); ++i) {
      const auto seed = seeds.roots[i];
      if (!load(seed) || !trace(seed.leaf, focus[i], paired[i])) return false;
    }
    natural sum{};
    int order{};
    if (!totals.add(residual, removed, sum) || !totals.compare(initial, sum, order)) return false;
    if (order || open + rejected != seeds.roots.size()) return invalid(0, "propagation lost a family");
    return check_score() && consensus() && families.flush() && deductions.flush() &&
           cross.flush() && best.flush() && variants.flush() && common.flush();
  }

  bool report(byte_sink sink) noexcept {
    buffer<char> mass{memory, true}, cells{memory, true}, winners{memory, true}, all{memory, true};
    if (!totals.decimal(residual, mass) || !totals.decimal(largest, cells)) return false;
    json_writer j{sink};
    j.object()
        .field("schema", "larch3.propagation.v1").field("source_sha256", job.pin)
        .field("ceiling", ceiling).field("conditional", job.opts.if_better)
        .field("premise_sha256", job.opts.extend).field("focus", job.opts.focus ? job.opts.focus : "")
        .field("pair_focus", job.opts.pair_focus ? job.opts.pair_focus : "")
        .field("partitioned", job.opts.partitioned).field("roots", seeds.roots.size())
        .field("rounds", rounds).field("open", open).field("excluded", rejected)
        .field("reductions", reductions).field("cuts", cuts)
        .field("questions", tests).field("pairs", pairs).field("proofs", proofs)
        .field("max_cells", string_view{cells.data(), cells.size()})
        .field("residual", string_view{mass.data(), mass.size()})
        .field("pricing_work", pricing_work);
    if (open) {
      if (!totals.decimal(common_mass, all)) return false;
      j.field("common_required", common_yes).field("common_forbidden", common_no)
          .field("common_mass", string_view{all.data(), all.size()})
          .field("common_rejected", common_rejected).field("common_work", common_work);
    }
    if (job.opts.partitioned) {
      if (!totals.decimal(scored.count, winners)) return false;
      if (scored.count.count) j.field("score", scored.score);
      j.field("trees", string_view{winners.data(), winners.size()}).field("scoring_work", scoring_work);
    }
    return j.end().finish_line();
  }

  bool tables(size_t i = 0) noexcept {
    const char* names[]{"/rounds.tsv", "/deductions.tsv", "/cross.tsv", "/best.tsv",
                        "/variants.tsv", "/common.tsv"};
    byte_sink* sinks[]{&families, &deductions, &cross, &best, &variants, &common};
    if (i == sizeof(names) / sizeof(*names)) return solve();
    return job.artifact(names[i], [&](byte_sink sink) noexcept {
      *sinks[i] = sink;
      return tables(i + 1);
    });
  }
};

}  // namespace

bool propagate_partitions(run& job, topology_bound_input input, uint64_t ceiling, const hierarchy_plan& plan,
                          const plan_prices& price, const joint_state& state, family_math& totals,
                          const multiset_result& optimum, symbolic_masks required,
                          symbolic_masks forbidden, natural base) noexcept {
  sweep s{{job, input, ceiling, plan, price, state, totals, optimum}, required, forbidden, base};
  return read_seeds(job, price.reuse, input.leaves, s.seeds) && s.tables() &&
         job.artifact("/propagation.json", [&](byte_sink sink) noexcept { return s.report(sink); });
}

}  // namespace matsen::larch3::family_commands
