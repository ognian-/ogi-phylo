#include "topology_family_inherit.hpp"
#include "topology_family_priced.hpp"

namespace matsen::larch3::family_commands {
namespace {

enum class action { carry, single, split, pair, limited };
constexpr const char* labels[] = {"carry", "single", "split", "pair", "limited"};

struct visit {
  size_t seed, parent{}, questions{}, tests{};
  action mode;
  uint64_t work{};
  bool stopped{};
};

struct box {
  natural cells{};
  multiset_result score{};
  bool rejected{};
};

struct disjoint_search : priced_extension {
  joint_pairs inherited_pairs{memory, width};
  byte_sink trials{}, visits{};
  size_t boxes{}, tests{};
  natural initial{}, inherited{};

  bool question(const question_set& menu, const clade_question& q) noexcept {
    return work.take(width) && number(trials, q.site) && number(trials, q.states) && trials.write("\t") &&
           write_mask(trials, menu.masks.data() + q.begin, width);
  }

  // A single question uses the yes/yes and no/yes slots. A failed
  // singleton is represented by a clause with two identical literals.
  bool trial(visit& v, const question_set& menu, size_t i, size_t j, joint_pairs& cuts) noexcept {
    const auto start = work.used, mark = totals.checkpoint(), original = required.size();
    const auto& a = menu.rows[i];
    const auto& b = menu.rows[j];
    const auto* x = menu.masks.data() + a.begin;
    const auto* y = menu.masks.data() + b.begin;
    if (!write_uint(trials, v.parent) || !number(trials, ++v.tests) || !question(menu, a) ||
        !(i == j ? trials.write("\t0\t0\t-") : question(menu, b))) return false;
    natural cell[4]{a.yes_mass, {}, a.no_mass, {}};
    if (i != j &&
        (!append(required, x) || !append(required, y) || !intersect(original, cell[0]) ||
         !required.resize(original, err) || !totals.sub(a.yes_mass, cell[0], cell[1]) ||
         !totals.sub(b.yes_mass, cell[0], cell[2]) || !totals.sub(a.no_mass, cell[2], cell[3]))) return false;
    for (auto mass : cell)
      if (!digits(trials, mass)) return false;

    unsigned rejected_cells{};
    for (unsigned k = 0; k < 4; ++k) {
      size_t id{};
      if (cell[k].count) {
        const bool yes_x = !(k & 2), yes_y = i == j ? yes_x : !(k & 1);
        bool reject{};
        if (!child(x, yes_x, [&]() noexcept {
              if (i == j) return bound(reject);
              return child(y, yes_y, [&]() noexcept { return bound(reject); });
            })) return false;
        id = proofs;
        if (reject) {
          rejected_cells |= 1u << k;
          if (!cuts.add(v.seed, x, yes_x, y, yes_y, work, err)) return false;
        }
      }
      if (!number(trials, id)) return false;
    }
    if (!number(trials, rejected_cells) || !totals.rewind(mark)) return false;
    const auto cost = work.used - start;
    v.work += cost;
    ++tests;
    return number(trials, cost) && trials.write("\n");
  }

  // Stable order by decreasing mass on the smaller side. The menu
  // already resolves ties by original site, then state bits.
  bool rank(question_set& menu) noexcept {
    buffer<natural> balance{memory, true};
    if (!work.take(menu.rows.size()) || !balance.resize(menu.rows.size(), err)) return false;
    for (size_t i = 0; i < menu.rows.size(); ++i) {
      const auto q = menu.rows[i];
      int cmp{};
      if (!totals.compare(q.yes_mass, q.no_mass, cmp)) return false;
      const auto mass = cmp < 0 ? q.yes_mass : q.no_mass;
      size_t j = i;
      while (j) {
        if (!work.take() || !totals.compare(mass, balance[j - 1], cmp)) return false;
        if (cmp <= 0) break;
        menu.rows[j] = menu.rows[j - 1];
        balance[j] = balance[j - 1];
        --j;
      }
      menu.rows[j] = q;
      balance[j] = mass;
    }
    return true;
  }

  bool probe(visit& v, natural mass, adaptive_inputs& children, bool& replaced) noexcept {
    const auto mark = totals.checkpoint();
    question_set menu{memory};
    if (!questions(input, state, need(), avoid(), mass, job.opts.max_limbs, totals, memory, work, menu, err) ||
        !rank(menu)) return false;
    v.questions = menu.rows.size();
    joint_pairs cuts{memory, width};
    const bool paired = v.mode == action::pair;
    const auto limit = paired || v.mode == action::limited ? job.opts.probe_work : 0;
    for (size_t j = 0; j < v.questions && !v.stopped; ++j) {
      // Visit all pairs among the first k questions before adding k+1.
      for (size_t i = paired ? 0 : j; i < (paired ? j : j + 1); ++i) {
        if (limit && v.work >= limit) {
          v.stopped = true;
          break;
        }
        if (!trial(v, menu, i, j, cuts)) return false;
      }
      if (v.mode == action::split) break;
    }
    if (!totals.rewind(mark)) return false;
    if (v.mode == action::split && v.questions) {
      // Keep both complementary children, even if a trial rejected one.
      // Reprice and, on controls, score both actual children.
      const auto* x = menu.masks.data() + menu.rows[0].begin;
      replaced = true;
      for (int k = 0; k < 2; ++k) {
        joint_pairs unit{memory, width};
        if (!unit.add(v.seed, x, k != 0, x, k != 0, work, err) ||
            !split_boxes(job, input.leaves, v.seed, need(), avoid(), unit, totals, children)) return false;
      }
      return children.roots.size() == 2 || invalid(v.seed, "noncomplementary split");
    }
    replaced = !cuts.rows.empty();
    return !replaced || split_boxes(job, input.leaves, v.seed, need(), avoid(), cuts, totals, children);
  }

  bool evaluate(const adaptive_inputs& group, size_t i, size_t parent, box& out) noexcept {
    const auto node = group.roots[i];
    if (!load(group, node)) return false;
    family_math math{memory, work, job.opts.max_limbs, 0, err};
    symbolic_result tree{memory};
    profile_report p{memory};
    const auto req = need();
    natural mass{};
    int order{};
    if (!symbolic(input.leaves, &req, 1, {}, math, memory, work, tree, err) ||
        !profile_hierarchy(input, tree, avoid(), math, memory, work, p, err) ||
        !totals.import_count(math, p.residual, mass) || !totals.compare(mass, node.mass, order) ||
        !totals.import_count(math, p.max_cells, out.cells)) return false;
    if (order || !mass.count) return invalid(node.leaf, "incorrect disjoint family count");
    if (!bound(out.rejected) || !write_uint(families, ++boxes) || !number(families, node.leaf) ||
        !number(families, parent) || !list(need()) || !list(avoid()) || !digits(families, mass) ||
        !number(families, p.max_arity) || !number(families, p.max_types) || !digits(families, out.cells) ||
        !number(families, proofs) || !number(families, out.rejected)) return false;
    return job.opts.partitioned ? control(node.leaf, p, math, out.rejected, &out.score)
                                : families.write("\t-\t-\n");
  }

  bool merge(multiset_result& result, const multiset_result& value) noexcept {
    if (!value.count.count) return true;
    if (value.score < result.score) result = value;
    else if (value.score == result.score && !totals.add(value.count, result.count, result.count)) return false;
    return true;
  }

  bool retain(const adaptive_inputs& group, size_t i, const box& item, natural& kept) noexcept {
    if (item.rejected) return true;
    const auto r = group.roots[i];
    int order{};
    if (!load(group, r) || !live.save(r.leaf, width, need(), avoid(), r.mass, work, err) ||
        !totals.add(kept, r.mass, kept) || !totals.compare(item.cells, largest, order) ||
        !merge(scored, item.score)) return false;
    if (order > 0) largest = item.cells;
    ++open;
    return true;
  }

  bool process(adaptive_inputs::root seed, action mode) noexcept {
    const auto id = seed.leaf, offset = boxes, before = open;
    visit v{.seed = id, .mode = mode};
    size_t clauses{};
    if (!work.take(inherited_pairs.rows.size())) return false;
    for (const auto& pair : inherited_pairs.rows) clauses += pair.seed == id;
    adaptive_inputs old{memory}, fresh{memory};
    natural amount{}, subtotal{}, kept{}, selected_mass{};
    if (!load(seed) || !intersect(required.size(), amount) || !totals.add(initial, amount, initial) ||
        !split_boxes(job, input.leaves, id, need(), avoid(), inherited_pairs, totals, old)) return false;
    if (!amount.count) return invalid(id, "empty inherited seed");
    const auto n = old.roots.size();
    buffer<box> info{memory, true};
    if (!work.take(n) || !info.resize(n, err)) return false;
    size_t chosen = n;
    int order{};
    for (size_t i = 0; i < n; ++i) {
      const auto mass = old.roots[i].mass;
      info[i] = box{};
      if (!totals.add(subtotal, mass, subtotal) || !evaluate(old, i, 0, info[i])) return false;
      if (mode == action::carry || info[i].rejected) continue;
      if (!totals.compare(mass, selected_mass, order)) return false;
      if (order > 0) {
        chosen = i;
        selected_mass = mass;
      }
    }
    if (!totals.compare(subtotal, amount, order) || !totals.add(inherited, subtotal, inherited)) return false;
    if (order > 0 || (!clauses && (order || n != 1))) return invalid(id, "invalid inherited partition");
    bool replaced{};
    if (chosen != n) {
      v.parent = offset + chosen + 1;
      if (!load(old, old.roots[chosen]) || !probe(v, selected_mass, fresh, replaced)) return false;
    }

    // Only terminal boxes contribute. An empty replacement eliminates
    // the selected parent. Other boxes, including untested ones, survive.
    for (size_t i = 0; i < n; ++i)
      if ((!replaced || i != chosen) && !retain(old, i, info[i], kept)) return false;
    if (replaced) {
      natural sum{};
      multiset_result winners{};
      for (size_t i = 0; i < fresh.roots.size(); ++i) {
        box item{};
        if (!totals.add(sum, fresh.roots[i].mass, sum) || !evaluate(fresh, i, v.parent, item) ||
            !merge(winners, item.score) || !retain(fresh, i, item, kept)) return false;
      }
      if (!totals.compare(sum, selected_mass, order)) return false;
      if (mode == action::split ? order != 0 : order >= 0)
        return invalid(id, "invalid conditional partition");
      if (job.opts.partitioned) {
        const auto& expected = info[chosen].score;
        if (!totals.compare(winners.count, expected.count, order)) return false;
        if (order || winners.score != expected.score) return invalid(id, "split lost a scored optimum");
      }
    }
    if (!totals.add(residual, kept, residual) || !totals.compare(kept, subtotal, order)) return false;
    if (order > 0) return invalid(id, "terminal mass exceeds inherited count");
    return write_uint(visits, id) && digits(visits, amount) && number(visits, clauses) &&
           number(visits, n) && digits(visits, subtotal) && number(visits, v.parent) &&
           visits.write("\t") && visits.write(labels[unsigned(mode)]) && number(visits, v.questions) &&
           number(visits, v.tests) && number(visits, v.work) && number(visits, v.stopped) &&
           number(visits, fresh.roots.size()) && number(visits, open - before) && digits(visits, kept) &&
           visits.write("\n");
  }

  bool solve() noexcept {
    buffer<uint8_t> singles{memory, true}, pairs{memory, true}, splits{memory, true}, limited{memory, true};
    if (!select(job.opts.focus, singles) || !select(job.opts.pair_focus, pairs) ||
        !select(job.opts.split_focus, splits) || !select(job.opts.limited_focus, limited) ||
        !work.take(seeds.roots.size())) return false;
    for (size_t i = 0; i < seeds.roots.size(); ++i)
      if (singles[i] + pairs[i] + splits[i] + limited[i] > 1)
        return invalid(seeds.roots[i].leaf, "disjoint focus lists must not overlap");
    if (!best.write("record\ttarget\tperfect\tpositive\tbase\tdirect_n\tdirect_d\tpacked_n"
                    "\tpacked_d\trejected\twork\tpacking\n") ||
        !variants.write("proof\twinner\tn0\td0\tn1\td1\tn2\td2\tn3\td3\twork\n") ||
        !families.write("id\tseed\tparent\trequired\tforbidden\tmass\tarity\ttypes\tmax_cells\tproof"
                        "\trejected\tscore\ttrees\n") ||
        !trials.write("parent\ttest\tfirst_site\tfirst_states\tfirst_mask\tsecond_site\tsecond_states"
                      "\tsecond_mask\tyy_mass\tyn_mass\tny_mass\tnn_mass\tyy_proof\tyn_proof\tny_proof"
                      "\tnn_proof\trejected\twork\n") ||
        !visits.write("seed\tinitial\tclauses\tboxes\tinherited\tparent\tmode\tquestions\ttests\twork"
                      "\tstopped\tfinal\topen\tresidual\n")) return false;
    for (size_t i = 0; i < seeds.roots.size(); ++i) {
      const auto mode = singles[i] ? action::single : pairs[i] ? action::pair : splits[i] ? action::split
                        : limited[i] ? action::limited : action::carry;
      if (!process(seeds.roots[i], mode)) return false;
    }
    int order{};
    if (!totals.compare(initial, base, order)) return false;
    if (order > 0) return invalid(0, "disjoint seeds exceed the base count");
    return check_score() && consensus() && families.flush() && trials.flush() &&
           visits.flush() && best.flush() && variants.flush() && common.flush();
  }

  bool report(byte_sink sink) noexcept {
    buffer<char> mass{memory, true}, cells{memory, true}, winners{memory, true}, all{memory, true};
    buffer<char> prior{memory, true}, partition{memory, true};
    if (!totals.decimal(residual, mass) || !totals.decimal(largest, cells) ||
        !totals.decimal(initial, prior) || !totals.decimal(inherited, partition)) return false;
    json_writer j{sink};
    const auto& opts = job.opts;
    j.object()
        .field("schema", "larch3.disjoint.v1").field("source_sha256", job.pin)
        .field("ceiling", ceiling).field("conditional", opts.if_better)
        .field("premise_sha256", opts.extend).field("focus", opts.focus ? opts.focus : "")
        .field("pair_focus", opts.pair_focus ? opts.pair_focus : "")
        .field("split_focus", opts.split_focus ? opts.split_focus : "")
        .field("limited_focus", opts.limited_focus ? opts.limited_focus : "")
        .field("probe_work", opts.probe_work).field("partitioned", opts.partitioned)
        .field("roots", seeds.roots.size()).field("clauses", inherited_pairs.rows.size())
        .field("boxes", boxes).field("open", open).field("tests", tests).field("proofs", proofs)
        .field("initial", string_view{prior.data(), prior.size()})
        .field("inherited", string_view{partition.data(), partition.size()})
        .field("residual", string_view{mass.data(), mass.size()})
        .field("max_cells", string_view{cells.data(), cells.size()})
        .field("pricing_work", pricing_work);
    if (open) {
      if (!totals.decimal(common_mass, all)) return false;
      j.field("common_required", common_yes).field("common_forbidden", common_no)
          .field("common_mass", string_view{all.data(), all.size()})
          .field("common_rejected", common_rejected).field("common_work", common_work);
    }
    if (opts.partitioned) {
      if (!totals.decimal(scored.count, winners)) return false;
      if (scored.count.count) j.field("score", scored.score);
      j.field("trees", string_view{winners.data(), winners.size()}).field("scoring_work", scoring_work);
    }
    return j.end().finish_line();
  }

  bool tables(size_t i = 0) noexcept {
    const char* names[]{"/boxes.tsv", "/trials.tsv", "/visits.tsv", "/best.tsv",
                        "/variants.tsv", "/common.tsv"};
    byte_sink* sinks[]{&families, &trials, &visits, &best, &variants, &common};
    if (i == sizeof(names) / sizeof(*names)) return solve();
    return job.artifact(names[i], [&](byte_sink sink) noexcept {
      *sinks[i] = sink;
      return tables(i + 1);
    });
  }
};

}  // namespace

bool disjoint_partitions(run& job, topology_bound_input input, uint64_t ceiling, const hierarchy_plan& plan,
                         const plan_prices& price, const joint_state& state, family_math& totals,
                         const multiset_result& optimum, symbolic_masks required,
                         symbolic_masks forbidden, natural base) noexcept {
  disjoint_search s{{{job, input, ceiling, plan, price, state, totals, optimum}, required, forbidden, base}};
  return read_inherited(job, price.reuse, input.leaves, s.seeds, s.inherited_pairs) && s.tables() &&
         job.artifact("/disjoint.json", [&](byte_sink sink) noexcept { return s.report(sink); });
}

}  // namespace matsen::larch3::family_commands
