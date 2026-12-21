#include "topology_family_absence.hpp"
#include "topology_family_inherit.hpp"
#include "topology_family_incoming.hpp"
#include "topology_family_junction.hpp"
#include "topology_family_local.hpp"
#include "topology_family_reserve.hpp"
#include "topology_family_terminals.hpp"
#include "topology_family_sweep.hpp"
#include "topology_family_blocks.hpp"
#include "topology_family_transfer.hpp"
#include "topology_family_nested.hpp"

namespace matsen::larch3::family_commands {
namespace {

enum class action { carry, single, split, pair, limited, chain };
constexpr const char* labels[] = {"carry", "single", "split", "pair", "limited", "chain"};

struct visit {
  size_t seed, parent{}, questions{}, tests{};
  action mode;
  uint64_t work{};
  bool stopped{}, closed{};
  uint64_t allowance{}, setup{}, finish{};
  protected_pool::prefix prefix{};
  uint64_t share{};
};

struct preference {
  uint64_t site, states;
};

struct box {
  natural cells{};
  multiset_result score{};
  bool rejected{};
};

struct disjoint_search : priced_extension {
  joint_pairs inherited_pairs{memory, width};
  buffer<size_t> origins{memory, true};
  buffer<preference> preferred{memory};
  byte_sink trials{}, visits{}, schedule{}, local{}, passes{}, conditional{}, inside{};
  byte_sink absent{}, absent_proof{};
  protected_pool pool{*this};
  conditional_cache diagnostics{job};
  uint64_t carry{}, debt{};
  size_t boxes{}, tests{};
  natural initial{}, inherited{};
  natural profile_upper{}, optimal_upper{};

  bool question(const question_set& menu, const clade_question& q) noexcept {
    return work.take(width) && number(trials, q.site) && number(trials, q.states) && trials.write("\t") &&
           write_mask(trials, menu.masks.data() + q.begin, width);
  }

  // A single question uses the yes/yes and no/yes slots. A failed
  // singleton is represented by a clause with two identical literals.
  bool trial(visit& v, const question_set& menu, size_t i, size_t j, joint_pairs& cuts,
             const protected_pool::test* cached = nullptr) noexcept {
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
    bool survives{};
    for (unsigned k = 0; k < 4; ++k) {
      size_t id{};
      if (cell[k].count) {
        const bool yes_x = !(k & 2), yes_y = i == j ? yes_x : !(k & 1);
        bool reject{};
        if (cached) {
          if (!pool.issue(yes_x ? cached->yes : cached->no, reject)) return false;
        } else if (!child(x, yes_x, [&]() noexcept {
              if (i == j) return bound(reject);
              return child(y, yes_y, [&]() noexcept { return bound(reject); });
            })) return false;
        id = proofs;
        if (!reject) survives = true;
        else {
          rejected_cells |= 1u << k;
          if (!cuts.add(v.seed, x, yes_x, y, yes_y, work, err)) return false;
        }
      }
      if (!number(trials, id)) return false;
    }
    v.closed |= !survives;
    if (!number(trials, rejected_cells) || !totals.rewind(mark)) return false;
    const auto cost = cached ? cached->cost : work.used - start;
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

  bool preferences() noexcept {
    if (!job.opts.priority) return true;
    const string_view ids{job.opts.priority};
    if (!work.take(ids.size())) return false;
    size_t i{};
    while (true) {
      auto slash = i;
      while (slash < ids.size() && ids[slash] != '/') ++slash;
      if (slash == ids.size()) return invalid(i, "expected priority site/states");
      auto end = slash + 1;
      while (end < ids.size() && ids[end] != ',') ++end;
      preference p{};
      if (slash == i || end == slash + 1 || ids[i] == '0' || ids[slash + 1] == '0' ||
          !ogi::parse_decimal_u64(ids.substr(i, slash - i), p.site) || !p.site || p.site > input.sites ||
          !ogi::parse_decimal_u64(ids.substr(slash + 1, end - slash - 1), p.states) ||
          !p.states || p.states > 14) return invalid(i, "invalid priority site/states");
      if (!work.take(preferred.size())) return false;
      for (const auto& q : preferred)
        if (q.site == p.site && q.states == p.states) return invalid(i, "duplicate priority");
      if (!preferred.push(p, err)) return false;
      if (end == ids.size()) return true;
      i = end + 1;
    }
  }

  // Singles promote available questions in the requested order. For
  // pairs the original indices determine the order within both tiers.
  bool prioritize(question_set& menu, bool paired, buffer<uint8_t>& matches) noexcept {
    const auto n = menu.rows.size();
    if (paired && (!work.take(n) || !matches.resize(n, err))) return false;
    size_t front{};
    for (const auto& p : preferred) {
      for (size_t j = front; j < n; ++j) {
        if (!work.take()) return false;
        const auto q = menu.rows[j];
        if (p.site != q.site || p.states != q.states) continue;
        if (paired) matches[j] = 1;
        else {
          if (!work.take(j - front)) return false;
          for (size_t k = j; k > front; --k) menu.rows[k] = menu.rows[k - 1];
          menu.rows[front++] = q;
        }
        break;
      }
    }
    return true;
  }

  bool budgeted(action mode) const noexcept {
    return job.opts.probe_work && (mode == action::pair || mode == action::limited);
  }

  // Among balanced questions, minimize the largest child chart and
  // then the smaller chart. Leave exact ties in their balanced order.
  bool choose_chart(question_set& menu) noexcept {
    size_t chosen{};
    natural largest{}, smaller{};
    for (size_t j = 0; j < menu.rows.size(); ++j) {
      const auto q = menu.rows[j];
      int cmp{};
      if (!work.take() || !totals.compare(q.yes_cells, q.no_cells, cmp)) return false;
      const auto hi = cmp > 0 ? q.yes_cells : q.no_cells;
      const auto lo = cmp > 0 ? q.no_cells : q.yes_cells;
      if (j) {
        if (!totals.compare(hi, largest, cmp) || (!cmp && !totals.compare(lo, smaller, cmp))) return false;
        if (cmp >= 0) continue;
      }
      largest = hi;
      smaller = lo;
      chosen = j;
    }
    if (chosen) menu.rows[0] = menu.rows[chosen];
    return true;
  }

  bool prepare(protected_pool::prefix& p, natural mass, action mode, question_set& menu,
               buffer<uint8_t>& matches) noexcept {
    const auto start = work.used;
    if (!questions(input, state, need(), avoid(), mass, job.opts.max_limbs, totals, memory, work, menu, err))
      return false;
    p.menu = work.used - start;
    if (!rank(menu)) return false;
    if (mode == action::split) {
      if (job.opts.chart_split && !choose_chart(menu)) return false;
    } else if (!preferred.empty() && !prioritize(menu, mode == action::pair, matches)) return false;
    if (job.opts.reserve_tests && !pool.save(p, menu)) return false;
    p.order = work.used - start - p.menu;
    return true;
  }

  bool protect(const buffer<uint8_t>& limited) noexcept {
    if (!work.take(limited.size()) || !pool.entries.resize(limited.size(), err)) return false;
    size_t targets{};
    for (auto active : limited) targets += active;
    if (!checked_mul(targets, job.opts.probe_work, pool.available))
      return fail(err, errc::overflow, targets, "total protected credit overflow");
    for (size_t i = 0; i < limited.size(); ++i) {
      if (!limited[i]) continue;
      auto& p = pool.entries[i];
      question_set menu{memory};
      buffer<uint8_t> matches{memory, true};
      natural mass{};
      if (!load(seeds.roots[i]) || !intersect(required.size(), mass) ||
          !prepare(p, mass, action::limited, menu, matches) ||
          !pool.protect(p, job.opts.reserve_tests)) return false;
    }
    return true;
  }

  bool probe(visit& v, natural mass, adaptive_inputs& children, bool& replaced) noexcept {
    const auto mark = totals.checkpoint();
    question_set current{memory};
    joint_pairs cuts{memory, width};
    const bool paired = v.mode == action::pair;
    buffer<uint8_t> matches{memory, true};
    const bool reserved = job.opts.reserve_tests != 0;
    if (!reserved && !prepare(v.prefix, mass, v.mode, current, matches)) return false;
    const auto& menu = reserved ? pool.menus : current;
    v.questions = reserved ? v.prefix.count : menu.rows.size();
    if (job.opts.continuation()) v.setup = v.prefix.menu + v.prefix.order;
    if (v.mode == action::chain) {
      // The first present clade distinguishes disjoint children. Include
      // the complementary all-absent child and price every nonempty part.
      // Keep the child counts live in totals through the coverage check.
      if (!absence_audit(*this, v.seed, mass, menu, v.prefix.begin, v.questions,
                         job.opts.absence_prefix, absent, absent_proof, &children)) return false;
      replaced = !children.roots.empty();
      return true;
    }
    if (job.opts.absence_prefix &&
        !absence_audit(*this, v.seed, mass, menu, v.prefix.begin, v.questions,
                       job.opts.absence_prefix, absent, absent_proof)) return false;
    bool done{};
    const bool tiers = !matches.empty();
    for (unsigned pass = 0; pass <= unsigned(tiers) && !done; ++pass) {
      for (size_t j = 0; j < v.questions && !done; ++j) {
        // Visit all pairs among the first k questions before adding k+1.
        for (size_t i = paired ? 0 : j; i < (paired ? j : j + 1); ++i) {
          if (tiers) {
            if (!work.take()) return false;
            if ((matches[i] || matches[j]) != (pass == 0)) continue;
          }
          if (budgeted(v.mode) && v.tests >= v.prefix.first && v.setup + v.work >= v.allowance) {
            v.stopped = done = true;
            break;
          }
          const auto* cached = j < v.prefix.first ? &pool.tests[v.prefix.offset + j] : nullptr;
          if (!trial(v, menu, v.prefix.begin + i, v.prefix.begin + j, cuts, cached)) return false;
          if (job.opts.early_stop && v.closed) {
            done = true;
            break;
          }
        }
        if (v.mode == action::split) break;
      }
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
    if (job.opts.early_stop && v.closed) return true;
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

  // Carry differences as a magnitude and sign. A trial is atomic, so
  // its last cell and all resulting child proofs can overrun a quota.
  bool allocate(visit& v, size_t index) noexcept {
    if (!budgeted(v.mode)) return true;
    if (job.opts.reserve_tests) {
      v.prefix = pool.entries[index];
      const auto& p = v.prefix;
      if (!p.closed && p.first < p.count) {
        if (!pool.pending) return invalid(v.seed, "protected visit was not scheduled");
        v.share = pool.available / pool.pending--;
      }
      return checked_add(p.menu + p.order + p.trials, v.share, v.allowance) ||
             fail(err, errc::overflow, v.seed, "protected allowance overflow");
    }
    uint64_t credit{};
    if (!checked_add(job.opts.probe_work, carry, credit))
      return fail(err, errc::overflow, v.seed, "probe allowance overflow");
    if (credit >= debt) {
      v.allowance = credit - debt;
      debt = 0;
    } else debt -= credit;
    carry = 0;
    return true;
  }

  bool account(const visit& v, size_t origin) noexcept {
    const auto spent = v.setup + v.work + v.finish;
    if (job.opts.continue_boxes) {
      const auto& p = v.prefix;
      if (!write_uint(passes, v.seed) || !number(passes, p.menu) || !number(passes, p.order) ||
          !number(passes, p.first) || !number(passes, p.trials) ||
          !number(passes, pool.available) || !number(passes, pool.deficit) ||
          !number(passes, v.share) || !number(passes, v.tests - p.first) ||
          !number(passes, v.work - p.trials) || !passes.write("\n")) return false;
      if (job.opts.reserve_tests) {
        if (!pool.charge(v.work - p.trials + v.finish)) return false;
        carry = pool.available;
        debt = pool.deficit;
      }
    }
    if (job.opts.recycle && budgeted(v.mode)) {
      if (spent <= v.allowance) carry = v.allowance - spent;
      else if (!checked_add(debt, spent - v.allowance, debt))
        return fail(err, errc::overflow, v.seed, "probe debt overflow");
    }
    return write_uint(schedule, v.seed) && number(schedule, origin) && schedule.write("\t") &&
           schedule.write(labels[unsigned(v.mode)]) && number(schedule, v.allowance) &&
           number(schedule, v.setup) && number(schedule, v.work) && number(schedule, v.finish) &&
           number(schedule, spent) && number(schedule, carry) && number(schedule, debt) &&
           number(schedule, v.closed) && schedule.write("\n");
  }

  bool process(size_t index, action mode, bool diagnose) noexcept {
    const auto seed = seeds.roots[index];
    const auto id = seed.leaf, offset = boxes, before = open;
    visit v{.seed = id, .mode = mode};
    size_t clauses{};
    if (!allocate(v, index) || !work.take(inherited_pairs.rows.size())) return false;
    for (const auto& pair : inherited_pairs.rows) clauses += pair.seed == id;
    adaptive_inputs old{memory}, fresh{memory};
    natural amount{}, subtotal{}, kept{}, selected_mass{};
    if (!load(seed) || !intersect(required.size(), amount) || !totals.add(initial, amount, initial) ||
        !split_boxes(job, input.leaves, id, need(), avoid(), inherited_pairs, totals, old)) return false;
    if (!amount.count) return invalid(id, "empty inherited seed");
    conditional_cache::bounds limit{totals, amount, amount, amount};
    if (diagnose) {
      if (job.opts.continue_boxes) {
        if (!diagnostics.chart(input, need(), avoid(), id, local, conditional, inside, limit)) return false;
      } else if (!local_chart(job, input, need(), avoid(), id, local)) return false;
    }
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
    uint64_t start{};
    if (job.opts.reserve_tests && mode == action::limited && chosen == n)
      return invalid(id, "protected root failed repricing");
    if (chosen != n) {
      v.parent = offset + chosen + 1;
      if (!load(old, old.roots[chosen])) return false;
      start = work.used;
      if (!probe(v, selected_mass, fresh, replaced)) return false;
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
      if ((mode == action::split || mode == action::chain) ? order != 0 : order >= 0)
        return invalid(id, "invalid conditional partition");
      if (job.opts.partitioned) {
        const auto& expected = info[chosen].score;
        if (!totals.compare(winners.count, expected.count, order)) return false;
        if (order || winners.score != expected.score) return invalid(id, "split lost a scored optimum");
      }
    }
    if (!totals.add(residual, kept, residual) || !totals.compare(kept, subtotal, order)) return false;
    if (order > 0) return invalid(id, "terminal mass exceeds inherited count");
    // Both bounds concern the same input box. Splitting can cut across
    // the local partition, so take a minimum, never multiply fractions.
    if (job.opts.responses) {
      auto add_bound = [&](natural bound, natural& total) noexcept {
        return totals.compare(kept, bound, order) &&
               totals.add(total, order < 0 ? kept : bound, total);
      };
      if (!add_bound(limit.profile_upper, profile_upper) ||
          !add_bound(limit.upper, optimal_upper)) return false;
    }
    if (job.opts.continuation()) {
      // Protected menu and price work was charged in the first pass.
      // Replaying the saved receipts here is part of the finish cost.
      if (chosen != n) {
        const auto charged = job.opts.reserve_tests ? v.work - v.prefix.trials : v.setup + v.work;
        v.finish = work.used - start - charged;
      }
      if (!account(v, origins[index])) return false;
    }
    return write_uint(visits, id) && digits(visits, amount) && number(visits, clauses) &&
           number(visits, n) && digits(visits, subtotal) && number(visits, v.parent) &&
           visits.write("\t") && visits.write(labels[unsigned(mode)]) && number(visits, v.questions) &&
           number(visits, v.tests) && number(visits, v.work) && number(visits, v.stopped) &&
           number(visits, fresh.roots.size()) && number(visits, open - before) && digits(visits, kept) &&
           visits.write("\n");
  }

  bool solve() noexcept {
    buffer<uint8_t> local_ids{memory, true};
    if (job.opts.absence_prefix && !absence_header(absent, absent_proof)) return false;
    if (job.opts.responses) {
      if (job.opts.if_better || job.certificate_lower != ceiling)
        return invalid(0, "response bounds require a proved optimum");
      diagnostics.responses = true;
      if (!diagnostics.parents.write(parents_header) || !diagnostics.grammar.write(response_header) ||
          !diagnostics.junction.write(junction_header) ||
          !diagnostics.optimal.write("box\tsource\tcandidates\texterior\tinside\tpossible\tprofile_upper"
                                     "\tcut\tcut_trees\tcontexts\tjoint_all\tjoint_kept\tupper\n")) return false;
    }
    if (job.opts.continue_boxes &&
        (!passes.write("box\tmenu\torder\tfirst\tfirst_work\tavailable\tdeficit\tshare\textra\textra_work\n") ||
         !conditional.write("box\tmask\tsource\tvariable\tresponses\tinside\tinside_trees\treference"
                            "\treference_trees\toutside\tlower\tlower_trees\tjoins\twork\toutside_states\n") ||
         !inside.write("source\tprofile\tscore\ttrees\tstates\n"))) return false;
    if (job.opts.continuation() &&
        (!select(job.opts.local_focus, local_ids) || !preferences() ||
         !schedule.write("box\tseed\tmode\tallowance\tsetup\ttrials\tfinish\tspent\tcarry\tdebt\tclosed\n") ||
         !local.write("box\tmask\ttips\tarity\trequired\tforbidden\tactive\tscore\ttrees\trefinements"
                      "\tcells\tprofiles\tjoins\twork\n"))) return false;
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
    if (job.opts.reserve_tests && !protect(limited)) return false;
    for (size_t i = 0; i < seeds.roots.size(); ++i) {
      const auto mode = singles[i] ? action::single : pairs[i] ? action::pair :
                        splits[i] ? (job.opts.absence_prefix ? action::chain : action::split)
                        : limited[i] ? action::limited : action::carry;
      if (!process(i, mode, job.opts.continuation() && local_ids[i])) return false;
    }
    if (pool.pending) return invalid(pool.pending, "unfinished protected visits");
    if (job.opts.absence_prefix && (!absent.flush() || !absent_proof.flush())) return false;
    int order{};
    if (!totals.compare(initial, base, order)) return false;
    if (order > 0) return invalid(0, "disjoint seeds exceed the base count");
    if (job.opts.responses) {
      if (!totals.compare(optimal_upper, profile_upper, order)) return false;
      if (order > 0 || !optimal_upper.count) return invalid(0, "inconsistent optimum count bounds");
      if (!totals.compare(scored.count, optimal_upper, order)) return false;
      if (order > 0) return invalid(0, "response bounds excluded a scored optimum");
      if (!diagnostics.parents.flush() || !diagnostics.grammar.flush() ||
          !diagnostics.junction.flush() || !diagnostics.optimal.flush()) return false;
    }
    return check_score() && consensus() && families.flush() && trials.flush() &&
           visits.flush() && best.flush() && variants.flush() && common.flush() &&
           (!job.opts.continuation() || (schedule.flush() && local.flush())) &&
           (!job.opts.continue_boxes || (passes.flush() && conditional.flush() && inside.flush()));
  }

  bool report(byte_sink sink) noexcept {
    buffer<char> mass{memory, true}, cells{memory, true}, winners{memory, true}, all{memory, true};
    buffer<char> prior{memory, true}, partition{memory, true};
    if (!totals.decimal(residual, mass) || !totals.decimal(largest, cells) ||
        !totals.decimal(initial, prior) || !totals.decimal(inherited, partition)) return false;
    json_writer j{sink};
    const auto& opts = job.opts;
    j.object()
        .field("schema", opts.continue_boxes ? "larch3.continuation.v2" :
                         opts.resume_boxes ? "larch3.continuation.v1" : "larch3.disjoint.v1")
        .field("source_sha256", job.pin)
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
    if (opts.continuation())
      j.field("early_stop", opts.early_stop).field("recycle", opts.recycle)
          .field("priority", opts.priority ? opts.priority : "")
          .field("local_focus", opts.local_focus ? opts.local_focus : "");
    if (opts.continue_boxes)
      j.field("reserve_tests", opts.reserve_tests).field("chart_split", opts.chart_split);
    if (opts.absence_prefix) j.field("absence_prefix", opts.absence_prefix);
    if (opts.responses) {
      buffer<char> local_bound{memory, true}, coupled{memory, true};
      if (!totals.decimal(profile_upper, local_bound) || !totals.decimal(optimal_upper, coupled)) return false;
      j.field("responses", true)
          .field("profile_upper", string_view{local_bound.data(), local_bound.size()})
          .field("optimal_upper", string_view{coupled.data(), coupled.size()});
    }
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
                        "/variants.tsv", "/common.tsv", "/schedule.tsv", "/local.tsv",
                        "/passes.tsv", "/conditional.tsv", "/inside.tsv",
                        "/parents.tsv", "/response.tsv", "/junction.tsv", "/optimal.tsv"};
    byte_sink* sinks[]{&families, &trials, &visits, &best, &variants, &common, &schedule, &local,
                       &passes, &conditional, &inside,
                       &diagnostics.parents, &diagnostics.grammar, &diagnostics.junction, &diagnostics.optimal};
    if (i == 11 && job.opts.absence_prefix)
      return job.artifact("/absence.tsv", [&](byte_sink ledger) noexcept {
        absent = ledger;
        return job.artifact("/absence-best.tsv", [&](byte_sink witness) noexcept {
          absent_proof = witness;
          return solve();
        });
      });
    if (i == (job.opts.responses ? 15u : job.opts.continue_boxes ? 11u : job.opts.resume_boxes ? 8u : 6u))
      return solve();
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
  if (job.opts.continue_boxes) {
    if (job.opts.sweep) return sweep_pairs(s);
    if (!read_continuation(job, price.reuse, input.leaves, ceiling, s.seeds, s.origins)) return false;
    if ((job.opts.blocks || job.opts.regions) && ceiling != job.certificate_lower)
      return fail(job.err, errc::invalid_graph, 0, "subtree replacements require a proved optimum");
    if (job.opts.blocks) return blocks(s);
    if (job.opts.transfer) return transfer(s);
    if (job.opts.regions) return nested(s);
  } else if (job.opts.resume_boxes) {
    if (!read_terminals(job, price.reuse, input.leaves, ceiling, s.seeds, s.origins)) return false;
  } else if (!read_inherited(job, price.reuse, input.leaves, s.seeds, s.inherited_pairs)) return false;
  return s.tables() &&
         job.artifact("/disjoint.json", [&](byte_sink sink) noexcept { return s.report(sink); });
}

}  // namespace matsen::larch3::family_commands
