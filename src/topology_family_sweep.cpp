#include "topology_family_sweep.hpp"
#include "topology_family_blocks.hpp"
#include "topology_family_boxes.hpp"
#include "topology_family_terminals.hpp"

namespace matsen::larch3::family_commands {
namespace {

struct fraction {
  natural num{}, den{};
};

struct candidate {
  size_t i{}, j{}, balanced{};
  natural mass[4]{};
  uint64_t seen[4]{}, failed[4]{};
  fraction rank{};
  unsigned heavy{};
};

struct sweep {
  priced_extension& s;
  run& job{s.job};
  family_math& math{s.totals};
  topology_bound_meter& work{s.work};
  memory_budget& memory{s.memory};
  error& err{s.err};
  string_view policy{job.opts.sweep};
  bool predict{policy == "history" || policy == "signed"};
  bool single{policy == "largest" || policy == "signed"};
  bool complete{policy == "complete"};
  bool augmented{policy == "amended" || complete};
  paired_history history{memory};
  buffer<uint8_t> focus{memory, true};
  buffer<size_t> origins{memory};
  byte_sink report{}, menu{}, cells{};

  bool compare(fraction x, fraction y, int& cmp) noexcept {
    const auto mark = math.checkpoint();
    natural l{}, r{};
    return math.mul(x.num, y.den, l) && math.mul(y.num, x.den, r) &&
           math.compare(l, r, cmp) && math.rewind(mark);
  }

  bool rank_questions(question_set& q) noexcept {
    buffer<natural> balance{memory, true};
    if (!work.take(q.rows.size()) || !balance.resize(q.rows.size(), err)) return false;
    for (size_t i = 0; i < q.rows.size(); ++i) {
      auto x = q.rows[i];
      int cmp{};
      if (!math.compare(x.yes_mass, x.no_mass, cmp)) return false;
      auto m = cmp < 0 ? x.yes_mass : x.no_mass;
      size_t j = i;
      while (j) {
        if (!work.take() || !math.compare(m, balance[j - 1], cmp)) return false;
        if (cmp <= 0) break;
        q.rows[j] = q.rows[j - 1];
        balance[j] = balance[j - 1];
        --j;
      }
      q.rows[j] = x;
      balance[j] = m;
    }
    return true;
  }

  // Match physical tip sets rather than site labels. Reversing the
  // two questions swaps YN and NY in the signed observations.
  bool lookup(const uint64_t* x, const uint64_t* y, candidate& c) noexcept {
    const auto bytes = s.width * sizeof(uint64_t);
    for (auto h : history.rows) {
      if (!work.take(4 * s.width)) return false;
      const auto* a = history.masks.data() + h.begin;
      const auto* b = a + s.width;
      const bool reversed = !__builtin_memcmp(a, y, bytes) && !__builtin_memcmp(b, x, bytes);
      if (!reversed && (__builtin_memcmp(a, x, bytes) || __builtin_memcmp(b, y, bytes))) continue;
      if (!work.take(4)) return false;
      for (unsigned i = 0; i < 4; ++i) {
        const auto j = reversed ? (i >> 1) | ((i & 1) << 1) : i;
        c.seen[i] += (h.occupied >> j) & 1;
        c.failed[i] += (h.rejected >> j) & 1;
      }
    }
    return true;
  }

  bool scores(candidate& c) noexcept {
    // All arithmetic, including comparisons, uses exact nonnegative
    // rationals. A cell never observed contributes zero to the forecast.
    fraction best{};
    natural one{};
    if (!math.one(one)) return false;
    c.rank.den = one;
    for (unsigned i = 0; i < 4; ++i) {
      fraction amount{c.mass[i], one};
      if (predict) {
        if (!math.literal(c.seen[i] ? c.seen[i] : 1, amount.den) ||
            !math.literal(c.failed[i], amount.num) ||
            !math.mul(amount.num, c.mass[i], amount.num)) return false;
        natural l{}, r{};
        if (!math.mul(c.rank.num, amount.den, l) || !math.mul(c.rank.den, amount.num, r) ||
            !math.add(l, r, c.rank.num) || !math.mul(c.rank.den, amount.den, c.rank.den)) return false;
      }
      int cmp{};
      if (i && (!compare(amount, best, cmp) ||
                (!cmp && !math.compare(c.mass[i], c.mass[c.heavy], cmp)))) return false;
      if (!i || cmp > 0) {
        c.heavy = i;
        best = amount;
      }
    }
    if (!predict) c.rank = best;
    return true;
  }

  bool order(const question_set& q, buffer<candidate>& rows) noexcept {
    for (size_t j = 1; j < q.rows.size(); ++j) {
      for (size_t i = 0; i < j; ++i) {
        auto a = q.rows[i], b = q.rows[j];
        const auto* x = q.masks.data() + a.begin;
        const auto* y = q.masks.data() + b.begin;
        const auto n = s.required.size();
        candidate c{i, j, rows.size() + 1};
        if (!s.append(s.required, x) || !s.append(s.required, y) || !s.intersect(n, c.mass[0]) ||
            !s.required.resize(n, err) || !math.sub(a.yes_mass, c.mass[0], c.mass[1]) ||
            !math.sub(b.yes_mass, c.mass[0], c.mass[2]) || !math.sub(a.no_mass, c.mass[2], c.mass[3]) ||
            (predict && !lookup(x, y, c)) || !scores(c)) return false;
        size_t pos = rows.size();
        if (!work.take() || (pos == rows.capacity() && !work.take(pos)) || !rows.push(c, err)) return false;
        while (pos && policy != "balanced" && !augmented) {
          int cmp{};
          if (!work.take() || !compare(c.rank, rows[pos - 1].rank, cmp)) return false;
          if (cmp <= 0) break;
          rows[pos] = rows[pos - 1];
          --pos;
        }
        rows[pos] = c;
      }
    }
    return true;
  }

  bool describe(size_t id, const question_set& q, const buffer<candidate>& rows) noexcept {
    size_t rank{};
    for (const auto& c : rows) {
      auto a = q.rows[c.i], b = q.rows[c.j];
      if (!work.take() || !write_uint(menu, id) || !s.number(menu, ++rank) || !s.number(menu, c.balanced) ||
          !s.number(menu, a.site) || !s.number(menu, a.states) ||
          !s.number(menu, b.site) || !s.number(menu, b.states) || !s.number(menu, c.heavy)) return false;
      for (auto m : c.mass)
        if (!s.digits(menu, m)) return false;
      for (auto n : c.seen)
        if (!s.number(menu, n)) return false;
      for (auto n : c.failed)
        if (!s.number(menu, n)) return false;
      if (!s.digits(menu, c.rank.num) || !s.digits(menu, c.rank.den) || !menu.write("\n")) return false;
    }
    return true;
  }

  bool trial(size_t id, size_t rank, const question_set& q, const candidate& c, joint_pairs& cuts) noexcept {
    const auto* x = q.masks.data() + q.rows[c.i].begin;
    const auto* y = q.masks.data() + q.rows[c.j].begin;
    for (unsigned k = 0; k < 4; ++k) {
      if (!c.mass[k].count || (single && k != c.heavy)) continue;
      const auto start = work.used;
      bool reject{};
      const bool a = !(k & 2), b = !(k & 1);
      if (!s.child(x, a, [&]() noexcept {
            return s.child(y, b, [&]() noexcept { return s.bound(reject); });
          }) ||
          (reject && !cuts.add(id, x, a, y, b, work, err)) ||
          !write_uint(cells, id) || !s.number(cells, rank) || !s.number(cells, k) ||
          !s.number(cells, s.proofs) || !s.number(cells, reject) ||
          !s.number(cells, work.used - start) || !cells.write("\n")) return false;
    }
    return true;
  }

  // Regional dominance may force some of the questions. On the small
  // remaining menus compare every nonempty complete answer with the
  // conjunction of the pair rejections. Never multiply these bounds.
  bool assignments(size_t id, const question_set& q, adaptive_inputs& children) noexcept {
    if (q.rows.size() > 12)
      return fail(err, errc::resource_limit, id, "complete sweep needs at most 12 free questions");
    const auto a = s.required.size(), b = s.forbidden.size();
    for (size_t code = 0; code < (size_t{1} << q.rows.size()); ++code) {
      if (!work.take(q.rows.size() + 1)) return false;
      for (size_t i = 0; i < q.rows.size(); ++i)
        if (!s.append((code >> i) & 1 ? s.required : s.forbidden, q.masks.data() + q.rows[i].begin))
          return false;
      natural count{};
      if (!s.intersect(a, count) ||
          (count.count && !children.save(id, s.width, s.need(), s.avoid(), count, work, err)) ||
          !s.required.resize(a, err) || !s.forbidden.resize(b, err)) return false;
    }
    return true;
  }

  bool visit(size_t index, uint64_t share) noexcept {
    const auto mark = math.checkpoint(), start = work.used;
    const auto seed = s.seeds.roots[index];
    const auto id = seed.leaf;
    natural mass{};
    if (!s.load(seed) || !s.intersect(s.required.size(), mass) || !mass.count)
      return s.invalid(id, "invalid initial sweep count");
    question_set q{memory};
    buffer<candidate> rows{memory, true};
    if (!questions(s.input, s.state, s.need(), s.avoid(), mass, job.opts.max_limbs,
                   math, memory, work, q, err) || !rank_questions(q) ||
        (!complete && (!order(q, rows) || !describe(id, q, rows)))) return false;
    const auto ready = work.used;
    const auto setup = ready - start + share;
    const auto cap = job.opts.probe_work;
    joint_pairs cuts{memory, s.width};
    size_t count{};
    while (count < rows.size() && (!cap || work.used - ready + setup < cap)) {
      if (!trial(id, count + 1, q, rows[count], cuts)) return false;
      ++count;
    }
    const auto finish = work.used;
    // Partial trials leave every unpriced cell in the complement.
    // Reprice every nonempty disjoint survivor of the resulting clauses.
    adaptive_inputs children{memory};
    if (complete) {
      if (!assignments(id, q, children)) return false;
    } else if (!split_boxes(job, s.input.leaves, id, s.need(), s.avoid(), cuts, math, children))
      return false;
    natural subtotal{}, kept{}, largest{};
    size_t open{};
    for (auto child : children.roots) {
      if (!s.load(children, child)) return false;
      symbolic_result tree{memory};
      family_math scratch{memory, work, job.opts.max_limbs, 0, err};
      profile_report profile{memory};
      bool reject{};
      natural size{}, chart{};
      const auto req = s.need();
      int cmp{};
      if (!symbolic(s.input.leaves, &req, 1, {}, scratch, memory, work, tree, err) ||
          !profile_hierarchy(s.input, tree, s.avoid(), scratch, memory, work, profile, err) ||
          !math.import_count(scratch, profile.residual, size) || !math.compare(size, child.mass, cmp) ||
          !math.import_count(scratch, profile.max_cells, chart) || !math.add(subtotal, size, subtotal))
        return false;
      if (cmp || !size.count) return s.invalid(id, "inconsistent sweep partition");
      if (!s.bound(reject) || !write_uint(s.families, id) || !s.list(req) || !s.list(s.avoid()) ||
          !s.digits(s.families, size) || !s.digits(s.families, chart) || !s.number(s.families, s.proofs) ||
          !s.number(s.families, reject) || !s.families.write("\n")) return false;
      if (!reject) {
        ++open;
        if (!math.add(kept, size, kept) || !math.compare(chart, largest, cmp)) return false;
        if (cmp > 0) largest = chart;
      }
    }
    int cmp{};
    if (!math.compare(subtotal, mass, cmp)) return false;
    if (cuts.rows.empty() ? cmp != 0 : cmp >= 0) return s.invalid(id, "invalid sweep coverage");
    const auto cost = work.used - finish;
    return write_uint(report, id) && s.number(report, origins[index]) && report.write("\t") &&
           report.write(policy) && s.number(report, cap) && s.number(report, share) && s.number(report, setup) &&
           s.number(report, finish - ready) && s.number(report, cost) && s.number(report, count) &&
           s.number(report, rows.size()) && s.number(report, open) && s.digits(report, mass) &&
           s.digits(report, subtotal) && s.digits(report, kept) && s.digits(report, largest) &&
           report.write("\n") && math.rewind(mark);
  }

  bool solve() noexcept {
    if (!report.write("box\tseed\tpolicy\tbudget\thistory\tsetup\ttrials\tfinish\ttests\tpairs"
                      "\topen\tinitial\tsubtotal\tresidual\tmax_cells\n") ||
        !menu.write("box\trank\tbalanced\tsite_a\tstates_a\tsite_b\tstates_b\theavy\tyy\tyn\tny\tnn"
                    "\tyy_seen\tyn_seen\tny_seen\tnn_seen\tyy_failed\tyn_failed\tny_failed\tnn_failed\tnum\tden\n") ||
        !cells.write("box\trank\tanswer\tproof\trejected\twork\n") ||
        !s.families.write("box\trequired\tforbidden\tmass\tmax_cells\tproof\trejected\n") ||
        !s.best.write("record\ttarget\tperfect\tpositive\tbase\tdirect_n\tdirect_d\tpacked_n"
                      "\tpacked_d\trejected\twork\tpacking\n") ||
        !s.variants.write("proof\twinner\tn0\td0\tn1\td1\tn2\td2\tn3\td3\twork\n")) return false;
    size_t targets{};
    const auto start = work.used;
    for (auto hit : focus) targets += hit;
    if (!targets) return s.invalid(0, "missing pair sweep targets");
    // All targets use exactly the same held-out training partition.
    size_t kept{};
    for (auto h : history.rows) {
      bool held{};
      if (!work.take(focus.size())) return false;
      for (size_t i = 0; i < focus.size(); ++i)
        if (focus[i] && origins[i] == h.origin) held = true;
      if (!held) history.rows[kept++] = h;
    }
    if (!work.take(focus.size()) || !history.rows.resize(kept, err)) return false;
    const auto shared = history.capture + (work.used - start);
    auto remainder = shared % targets;
    for (size_t i = 0; i < focus.size(); ++i) {
      if (!focus[i]) continue;
      if (!visit(i, shared / targets + (remainder != 0))) return false;
      if (remainder) --remainder;
    }
    return report.flush() && menu.flush() && cells.flush() &&
           s.families.flush() && s.best.flush() && s.variants.flush();
  }

  bool reduce() noexcept {
    adaptive_inputs filtered{memory};
    if (!amended(s, filtered)) return false;
    if (!work.take(s.seeds.roots.size()) || !work.take(filtered.roots.size())) return false;
    size_t i{}, k{};
    for (auto r : filtered.roots) {
      while (i < s.seeds.roots.size() && s.seeds.roots[i].leaf < r.leaf) ++i;
      if (i == s.seeds.roots.size() || s.seeds.roots[i].leaf != r.leaf)
        return s.invalid(r.leaf, "unexpected amended seed");
      origins[k++] = origins[i++];
    }
    s.seeds = static_cast<adaptive_inputs&&>(filtered);
    return origins.resize(k, err);
  }

  bool files(size_t i = 0) noexcept {
    const char* names[]{"/sweep.tsv", "/sweep-menu.tsv", "/sweep-cells.tsv",
                        "/sweep-boxes.tsv", "/sweep-best.tsv", "/sweep-variants.tsv"};
    byte_sink* sinks[]{&report, &menu, &cells, &s.families, &s.best, &s.variants};
    if (i == 6) return solve();
    return job.artifact(names[i], [&](byte_sink sink) noexcept {
      *sinks[i] = sink;
      return files(i + 1);
    });
  }
};

}  // namespace

bool sweep_pairs(priced_extension& s) noexcept {
  sweep p{s};
  if (!p.predict && !p.single && !p.augmented && p.policy != "balanced" && p.policy != "mass")
    return s.invalid(0, "expected balanced, mass, history, largest, signed, amended or complete");
  if (p.augmented && s.job.opts.probe_work)
    return s.invalid(0, "amended and complete sweeps require full menus");
  return read_continuation(s.job, s.price.reuse, s.input.leaves, s.ceiling,
                           s.seeds, p.origins, p.predict ? &p.history : nullptr) &&
         (!p.augmented || p.reduce()) && s.select(s.job.opts.pair_focus, p.focus) && p.files();
}

}  // namespace matsen::larch3::family_commands
