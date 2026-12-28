#include "../../src/topology_certify_complement_search.hpp"
#include "../../src/topology_certify_paid.hpp"
#include "../../src/topology_certify_verify_internal.hpp"
#include "../../src/topology_certify_wide_write.hpp"

#include <stdio.h>
#include <stdlib.h>

namespace {
using namespace matsen;
using namespace matsen::larch3::topology_receipt_detail;

void check(bool value, const char* text, int line) {
  if (value)
    return;
  fprintf(stderr, "complement search %d: %s\n", line, text);
  exit(1);
}
#define CHECK(x) check(bool(x), #x, __LINE__)

constexpr uint64_t full = 100000000;
struct fixture {
  topology_bound_deviation dev[4][8]{};
  topology_bound_column cols[4]{};
  // Every four-bit word, plus a duplicated all-zero named taxon and UA.
  topology_bound_input input{cols, 4, 17};
  memory_budget memory{1 << 24};
  topology_bound_meter work{full};
  error err{};
  topology_weighted_bank weights{memory};
  topology_structure_bank structure{memory};
  wide_recipe rows{memory};
  hybrid_repack fit{memory};
  counter_points points{memory};
  complement_report report{};

  explicit fixture(bool wedge = false) {
    for (unsigned s = 0; s < 4; ++s) {
      size_t used{};
      for (unsigned t = 0; t < 16; ++t)
        if (((t >> s) & 1) && !(wedge && (t & 6) == 6))
          dev[s][used++] = {t, 2};
      cols[s] = {dev[s], used, 1};
    }
    // One imported operand, two generated operands. Each observes a square
    // and costs one above baseline. The three capacities overlap at site 4.
    CHECK(initialize_topology_weighted(input, weights, memory, work, err));
    work.used = 0;
    CHECK(weights.rows.push({0, 2, {1, 1}}, err));
    CHECK(weights.coordinates.push({1}, err));
    CHECK(weights.coordinates.push({4}, err));
    CHECK(rows.primitives.push({hybrid_kind::weight, 0}, err));
    for (unsigned j = 2; j <= 3; ++j) {
      CHECK(rows.primitives.push({hybrid_kind::diversity, 1, rows.labels.size(), 2}, err));
      CHECK(rows.labels.push({j, 1}, err));
      CHECK(rows.labels.push({4, 1}, err));
    }
    for (unsigned i = 0; i < 4; ++i)
      CHECK(fit.dual.push(i == 3 ? 0.0 : 1.25, err));
  }

  bool search(size_t limit = 8, bool interacting = false) {
    return separate_complements(input, weights, fit, points, rows, 0, limit, report, memory, work, err,
                                interacting);
  }

  bool rebuild(hybrid_bank& bank, size_t first, size_t prior) {
    err = {};
    return build_hybrid_rows(input, structure, weights, rows.primitives.data() + first,
                             rows.primitives.size() - first, rows.labels.data(), rows.labels.size(), memory,
                             work, bank, err, nullptr, nullptr, prior ? rows.primitives.data() : nullptr,
                             prior);
  }
};

void kernel() {
  fixture f;
  CHECK(f.search());
  CHECK(f.report.operands == 3 && f.report.pairs == 3 && f.report.triples == 1);
  CHECK(f.report.cycles_kept == 3 && f.report.triples_kept == 1 && !f.report.survivor_hits);
  auto& r = f.rows;
  CHECK(r.primitives.size() == 7);
  CHECK(r.primitives[3].kind == hybrid_kind::triple && r.primitives[3].index == 8);
  CHECK(r.labels[4].block == 0 && r.labels[4].tip == 2 && r.labels[5].tip == 3);
  hybrid_bank bank{f.memory};
  CHECK(f.rebuild(bank, 3, 3));
  CHECK(bank.rows[0].rhs == 11 && bank.rows[0].count == 4);
  for (size_t i = 0; i < 4; ++i)
    CHECK(bank.coefficients[i].value == (i == 3 ? 3 : 1));
  for (size_t i = 1; i < 4; ++i) {
    const auto& p = bank.rows[i];
    CHECK(p.rhs == 4 && p.count == 3 && bank.coefficients[p.first + 2].value == 2);
  }
  CHECK(f.search() && !f.report.cycles_kept && !f.report.triples_kept && r.primitives.size() == 7);
  CHECK(f.rebuild(bank, 0, 7) && bank.rows.size() == 7);
  CHECK(!f.rebuild(bank, 0, 0) && bank.rows.empty()); // No virtual operands on wire.
  CHECK(!f.rebuild(bank, 3, 2) && bank.rows.empty());
  r.primitives[3].index++;
  CHECK(!f.rebuild(bank, 3, 3) && bank.rows.empty());
  r.primitives[3].index--;
  r.labels[5].tip = 4; // Reject self-reference in saved search data.
  CHECK(!f.rebuild(bank, 0, 7) && bank.rows.empty());
}

// A ring on two sets of k labels, with one chord and duplicates of
// the reference and chord. Test both mask boundaries and the fallback.
void long_cycles(unsigned k) {
  topology_bound_deviation dev[16][264]{};
  topology_bound_column cols[16]{};
  for (unsigned j = 0; j < 16; ++j) cols[j] = {dev[j], 0, 1};
  size_t tips{};
  const auto edge = [&](unsigned a, unsigned b) {
    const auto word = a | (b << 8);
    for (unsigned j = 0; j < 16; ++j)
      if ((word >> j) & 1) dev[j][cols[j].size++] = {tips, 2};
    ++tips;
  };
  for (unsigned i = 0; i < k; ++i) {
    edge(i, i);
    edge(i, (i + 1) % k);
  }
  edge(0, k - 1);
  edge(0, k - 1);
  const topology_bound_input input{cols, 16, tips};
  for (unsigned wide = 0; wide < 2; ++wide) {
    memory_budget memory{1 << 25};
    topology_bound_meter work{full};
    error err{};
    topology_weighted_bank weights{memory};
    topology_structure_bank structure{memory};
    wide_recipe rows{memory};
    hybrid_repack fit{memory};
    counter_points points{memory};
    complement_report report{};
    width_report widths{};
    widths.wide_edits = wide;
    CHECK(initialize_topology_weighted(input, weights, memory, work, err));
    for (unsigned i = 0; i < 2; ++i) {
      CHECK(rows.primitives.push({hybrid_kind::diversity, k - 9, rows.labels.size(), 8}, err));
      for (unsigned j = 1; j <= 8; ++j) {
        CHECK(rows.labels.push({8 * i + j, 1}, err));
        CHECK(fit.dual.push(0, err));
      }
    }
    CHECK(separate_complements(input, weights, fit, points, rows, 0, 1, report, memory, work,
                               err, false, &widths));
    CHECK(report.pairs == 1 && report.cycles_kept == 1 && rows.primitives.size() == 3);
    CHECK(rows.primitives[2].index == 2);
    hybrid_bank bank{memory};
    CHECK(build_hybrid_rows(input, structure, weights, rows.primitives.data() + 2, 1,
                            rows.labels.data(), rows.labels.size(), memory, work, bank, err,
                            nullptr, nullptr, rows.primitives.data(), 2));
    CHECK(bank.rows[0].rhs == 2 * (k - 9) + 2);
  }
}

void survivors() {
  fixture f;
  for (auto& x : f.fit.dual)
    x = 20;
  CHECK(f.search() && f.rows.primitives.size() == 3);
  CHECK(f.points.parse("POINTS2 2 4 1 1 1 0 9 9 9 9", 4, f.work, f.err));
  f.points.viable = 2;
  CHECK(f.search() && f.rows.primitives.size() == 3);
  f.points.viable = 1;
  CHECK(f.search(1) && f.rows.primitives.size() == 4 && f.report.survivor_hits == 1);
  CHECK(f.search() && f.rows.primitives.size() == 7 && f.report.survivor_hits == 1);
  fixture hints;
  CHECK(hints.points.parse("POINTS1 1 4 1 1 1 0", 4, hints.work, hints.err));
  CHECK(hints.search() && hints.rows.primitives.size() == 7 && !hints.report.survivor_hits);
}

void limits() {
  fixture f;
  CHECK(f.search());
  const uint64_t cuts[]{0, f.work.used / 2, f.work.used - 1};
  for (auto cap : cuts) {
    fixture g;
    g.work.limit = cap;
    CHECK(!g.search() && g.work.stop == topology_bound_stop::work_limit);
    CHECK(g.rows.primitives.size() == 3 && g.rows.labels.size() == 4);
  }
  fixture g;
  memory_budget tiny{1};
  CHECK(!separate_complements(g.input, g.weights, g.fit, g.points, g.rows, 0, 8, g.report, tiny, g.work,
                              g.err));
  CHECK(g.err.code == errc::resource_limit && !tiny.current() && g.rows.primitives.size() == 3);
  g.work.deadline_ns = 1;
  CHECK(!g.search() && g.work.stop == topology_bound_stop::deadline);
  g.work = topology_bound_meter{full};
  g.fit.dual[0] = __builtin_nan("");
  CHECK(!g.search() && g.err.code == errc::malformed);
}

void interactions() {
  fixture f;
  for (auto& x : f.fit.dual) x = 0.25;
  CHECK(f.search(32, true));
  CHECK(f.report.parents == 3 && f.report.mutations && f.report.edited_pairs);
  auto& r = f.rows;
  const auto original = 3u;
  CHECK(is_projection(r.primitives[original].kind));
  hybrid_bank bank{f.memory};
  // The incremental path checks each new operand before using it. A
  // virtual ID for a later row or the composition itself must fail.
  CHECK(f.rebuild(bank, original, original));
  bool checked{};
  for (size_t i = original; i < r.primitives.size(); ++i) {
    const auto& p = r.primitives[i];
    if (p.kind != hybrid_kind::cycle || r.labels[p.first].tip < original + 1) continue;
    const auto saved = r.labels[p.first].tip;
    for (auto bad : {i + 1, i + 2}) {
      r.labels[p.first].tip = bad;
      CHECK(!f.rebuild(bank, original, original) && bank.rows.empty());
    }
    r.labels[p.first].tip = saved;
    checked = true;
    break;
  }
  CHECK(checked && f.rebuild(bank, 0, r.primitives.size()));
  // Further rounds can mutate new parents. At a fixed point there can
  // be no further duplicate projections or repeated compositions.
  bool stable{};
  for (size_t j = 0; j < 12 && !stable; ++j) {
    const auto size = r.primitives.size();
    CHECK(f.search(32, true));
    stable = r.primitives.size() == size;
  }
  CHECK(stable);

  fixture g;
  for (auto& x : g.fit.dual) x = 0.25;
  g.work.limit = f.report.parents; // Fail before forming the local slate.
  CHECK(!g.search(32, true) && g.work.stop == topology_bound_stop::work_limit);
  CHECK(g.rows.primitives.size() == original && g.rows.labels.size() == 4);

  // The full four-site projection costs 11.2 at this LP and earns 11.
  // Keep the near-tight operand even with no profitable interaction yet.
  fixture h;
  for (auto& x : h.fit.dual) x = 2.8;
  CHECK(h.search(8, true));
  CHECK(h.report.near_kept == 1 && h.rows.primitives.size() == original + 1);
  CHECK(h.rows.primitives[original].count == 4 && h.rows.primitives[original].index == 11);
  fixture interrupted;
  for (auto& x : interrupted.fit.dual) x = 2.8;
  interrupted.work.limit = h.work.used - 1;
  // The local mutation lease stops early. The remaining work can still
  // price the original panel without emitting a partial projection.
  CHECK(interrupted.search(8, true));
  CHECK(interrupted.work.stop == topology_bound_stop::none);
  CHECK(interrupted.report.mutations < h.report.mutations);
  const auto retained = interrupted.report.near_kept;
  CHECK(retained <= 1 && interrupted.rows.primitives.size() == original + retained);
  CHECK(interrupted.rows.labels.size() == 4 + 4 * retained);
  hybrid_bank checked_rows{interrupted.memory};
  interrupted.work = topology_bound_meter{full};
  CHECK(interrupted.rebuild(checked_rows, 0, interrupted.rows.primitives.size()));
}

void reserve() {
  for (unsigned mode = 1; mode <= 3; ++mode) {
    fixture f;
    auto& r = f.rows;
    // Include all six squares. One member of the pair sharing expensive
    // site 1 is outside the first five parents. Its cycle rank is two.
    for (unsigned x = 1; x <= 2; ++x)
      for (unsigned y = x + 1; y <= 3; ++y) {
        CHECK(r.primitives.push({hybrid_kind::diversity, 1, r.labels.size(), 2}, f.err));
        CHECK(r.labels.push({x, 1}, f.err) && r.labels.push({y, 1}, f.err));
      }
    CHECK(r.primitives.push({hybrid_kind::cycle, 2, r.labels.size(), 1}, f.err));
    CHECK(r.labels.push({0, 4}, f.err));
    f.fit.dual[0] = 20;
    f.fit.dual[1] = 8;
    if (mode == 1) {
      // Payment is indirect through the rounded cut.
      CHECK(r.inputs.push({6, 1}, f.err) && r.cuts.push({0, 1, 2}, f.err));
      CHECK(r.selection.push({7, {1, 1}}, f.err));
    }
    hybrid_bank bank{f.memory};
    CHECK(f.rebuild(bank, 0, r.primitives.size()));
    width_report w{};
    w.reserve = mode;
    CHECK(separate_complements(f.input, f.weights, f.fit, f.points, r, 0, 8, f.report, f.memory, f.work,
                               f.err, true, &w));
    CHECK(w.reserve_candidates == 2 && w.reserved_parents == 1);
    CHECK(w.reserve_unpaid == (mode != 1) && w.reserve_work && w.reserve_work < f.work.used);
    CHECK(w.history.count == 1 && w.history.end[0] == 7 && f.report.parents == 6);
    CHECK(f.rebuild(bank, 0, r.primitives.size()));
  }
}

void leaf_menu() {
  fixture f;
  frame proof{f.memory};
  CHECK(proof.header.parse("proof_version=6", 0, f.work, f.err));
  auto row = [&](string_view text) {
    CHECK(proof.rows.push({row_kind::hybrid, 0, 0, text}, f.err));
  };
  row("ordinal=0 kind=r index=2 n=0 d=1 terms=0:1");
  row("ordinal=1 kind=t index=3 n=0 d=1 terms=0:2,0:3");
  row("ordinal=2 kind=r index=1 n=0 d=1 terms=1:4");
  row("ordinal=3 kind=g index=2 n=0 d=1 terms=1:1");
  row("ordinal=4 kind=leaf d=1 terms=0:1,3:2");
  buffer<uint8_t> ids{f.memory, true};
  width_report stats{};
  CHECK(leaf_operand_ids(proof, 5, f.memory, f.work, ids, stats, f.err));
  CHECK(stats.leaf_rows == 2 && stats.leaf_supports == 4 && !ids[4]);
  CHECK(!leaf_operand_ids(proof, 3, f.memory, f.work, ids, stats, f.err));
  CHECK(f.err.code == errc::malformed);
  f.err = {};
  CHECK(ids.resize(1, f.err));
  ids[0] = 1;
  stats = {};
  stats.staggered = stats.edited_partners = stats.leaf_operands = stats.wide_edits = true;
  stats.bundle_slots = 3;
  CHECK(separate_complements(f.input, f.weights, f.fit, f.points, f.rows, 0, 8, f.report, f.memory,
                             f.work, f.err, true, &stats, nullptr, &ids));
  CHECK(stats.leaf_kept == 1 && stats.leaf_parents == 1 && stats.bundle_peak <= 3);
  CHECK(stats.wide_probes && stats.wide_offers && stats.wide_kept && stats.wide_kept <= stats.wide_offers);
  // Every raw offer is priced against the initial three pivots even if
  // it is absent from the final pair scan after deduplication.
  const auto n = f.report.operands;
  CHECK(n >= 3 && f.report.pairs == n * (n - 1) / 2 + stats.wide_offers * 3);
  hybrid_bank bank{f.memory};
  CHECK(f.rebuild(bank, 0, f.rows.primitives.size()));
  frame direct{f.memory};
  CHECK(direct.header.parse("proof_version=5", 0, f.work, f.err));
  CHECK(leaf_operand_ids(direct, 1, f.memory, f.work, ids, stats, f.err) && ids.empty());
}

void partners() {
  fixture f;
  auto& r = f.rows;
  CHECK(f.search());
  for (auto& x : f.fit.dual) x = 0.25;
  CHECK(r.selection.push({4, {1, 2}}, f.err));
  buffer<uint64_t> retained{f.memory, true};
  width_report w{};
  w.staggered = w.edited_partners = true;
  w.bundle_slots = 3;
  CHECK(separate_complements(f.input, f.weights, f.fit, f.points, r, 0, 32, f.report, f.memory, f.work,
                             f.err, true, &w, &retained));
  CHECK(w.partner_seeds == 1 && w.partner_checks && w.partner_kept && w.partner_checks >= w.partner_kept);
  CHECK(w.bundle_paid == 2 && w.bundle_kept == 3 && retained.size() == 3);
  hybrid_bank bank{f.memory};
  CHECK(f.rebuild(bank, 0, r.primitives.size()));
}

void bundles() {
  // The imported operand names site 4. Reject a shorter input before
  // reading its price or modifying the retained slate.
  fixture shorter;
  shorter.input.sites = 3;
  CHECK(shorter.fit.dual.resize(3, shorter.err));
  width_report invalid{};
  invalid.bundle_slots = 2;
  CHECK(!separate_complements(shorter.input, shorter.weights, shorter.fit, shorter.points,
                              shorter.rows, 0, 8, shorter.report, shorter.memory, shorter.work,
                              shorter.err, true, &invalid));
  CHECK(shorter.err.code == errc::malformed && !invalid.bundle_work);

  fixture f;
  auto& r = f.rows;
  CHECK(f.search() && r.primitives.size() == 7);
  for (auto& x : f.fit.dual) x = 100;
  buffer<uint64_t> retained{f.memory, true};
  width_report w{};
  const auto attempt = [&](size_t slots) {
    w.bundle_slots = slots;
    return separate_complements(f.input, f.weights, f.fit, f.points, r, 0, 8, f.report, f.memory, f.work,
                                f.err, true, &w, &retained);
  };
  // The best triple cannot fit in two slots. An intact pair can.
  CHECK(attempt(2) && retained.size() == 2 && f.report.parents == 2);
  CHECK(w.bundle_pairs == 1 && !w.bundle_triples && !w.bundle_singles);
  CHECK(w.bundle_peak == 2 && !w.bundle_paid && w.bundle_work);
  CHECK(attempt(3) && retained.size() == 3 && w.bundle_reused == 2);
  CHECK(w.bundle_triples == 1 && w.bundle_kept == 5 && w.bundle_rounds == 2);
  CHECK(r.primitives.size() == 7);
  // A selected cut references the whole triple. A separately paid alias
  // of its first operand must not consume a fourth physical support slot.
  CHECK(r.primitives.push({hybrid_kind::diversity, 1, r.labels.size(), 2}, f.err));
  CHECK(r.labels.push({1, 1}, f.err) && r.labels.push({4, 1}, f.err));
  CHECK(r.inputs.push({3, 1}, f.err) && r.cuts.push({0, 1, 2}, f.err));
  CHECK(r.selection.push({8, {1, 4}}, f.err) && r.selection.push({7, {1, 4}}, f.err));
  CHECK(attempt(3) && w.bundle_paid == 3 && w.bundle_paid_peak == 3);
  CHECK(w.bundle_rounds == 3 && retained.size() == 3 && w.bundle_reused == 5);
  CHECK(retained[0] == 0 && retained[1] == 2 && retained[2] == 3);
  // A tight work limit preserves the previous slate and original recipe.
  f.work = topology_bound_meter{8};
  CHECK(!attempt(2) && f.work.stop == topology_bound_stop::work_limit && retained.size() == 3);
  f.work = topology_bound_meter{full};
  CHECK(attempt(2) && w.bundle_overfull == 1 && retained.empty());
  CHECK(w.bundle_rounds == 3 && f.report.parents == 4 && r.primitives.size() == 8);
  CHECK(r.selection.size() == 2 && r.selection[0].row == 8 && r.selection[1].row == 7);
  hybrid_bank bank{f.memory};
  CHECK(f.rebuild(bank, 0, r.primitives.size()));
  CHECK(append_hybrid_cut(bank, r.inputs.data(), 1, 2, f.memory, f.work, f.err));
  hybrid_packing packing{f.memory};
  CHECK(check_hybrid_packing(bank, {r.selection.data(), r.selection.size()},
                             f.memory, f.work, packing, f.err));
}

void residual_center() {
  // Conditional on site 4, site 1 crosses the three states of (2,3)
  // 00,01,10. Both incident pair bonuses are two. The other pair has
  // no cycle, and the full triple has nullity four.
  fixture f{true};
  auto& r = f.rows;
  for (auto& x : f.fit.dual) x = 20;
  // Remove the physical weight from the standalone panel. Only two
  // checked pair ingredients of a paid cut now identify that center.
  r.primitives[0] = r.primitives[1];
  r.primitives[1] = r.primitives[2];
  r.primitives.pop();
  for (size_t j = 1; j <= 2; ++j) {
    CHECK(r.inputs.push({r.primitives.size(), 1}, f.err));
    CHECK(r.primitives.push({hybrid_kind::cycle, 2, r.labels.size(), 1}, f.err));
    CHECK(r.labels.push({0, j}, f.err));
  }
  CHECK(r.cuts.push({0, 2, 2}, f.err));
  CHECK(r.selection.push({4, {1, 1}}, f.err));
  CHECK(f.points.parse("POINTS2 2 4 20 20 20 20 3 1 1 0", 4, f.work, f.err));
  CHECK(f.search(24, true));
  CHECK(f.report.parents == 3 && f.report.survivor_wedges && f.report.survivor_hits == 1);
  CHECK(f.report.integer_kept && f.report.triples_kept);
  bool found{};
  for (const auto& p : r.primitives) {
    if (p.kind == hybrid_kind::triple && r.labels[p.first].block == 0 &&
        r.labels[p.first].tip == 1 && r.labels[p.first+1].tip == 2) {
      CHECK(p.index == 4);
      found = true;
    }
  }
  hybrid_bank bank{f.memory};
  CHECK(found && f.rebuild(bank, 0, r.primitives.size()));

  // Only the first ordinary pair attacks this assignment. A stronger
  // fractional-only competitor must not fill a one-slot integer quota.
  fixture q;
  q.fit.dual[0] = q.fit.dual[1] = 2;
  q.fit.dual[2] = 1;
  CHECK(q.points.parse("POINTS2 1 4 1 1 20 0", 4, q.work, q.err));
  CHECK(q.search(1, true) && q.report.integer_kept == 1 && q.report.survivor_hits == 1);
}

bool append(void* dst, ogi::string_view text) noexcept {
  auto& bytes = *static_cast<buffer<char>*>(dst);
  error err{};
  for (size_t i = 0; i < text.size(); ++i)
    if (!bytes.push(text[i], err))
      return false;
  return true;
}

// Recreate ordinary weighted and hybrid evidence from a sparse payment,
// including zero-mass operands used only by a cut or a split leaf.
void replay(bool cut, bool split) {
  fixture f;
  CHECK(f.search());
  auto& r = f.rows;
  auto& e = f.err;
  auto& m = f.memory;
  auto& w = f.work;
  hybrid_bank bank{m};
  CHECK(f.rebuild(bank, 0, r.primitives.size()));
  size_t selected = 3;
  if (cut) {
    CHECK(r.inputs.push({3, 1}, e) && r.cuts.push({0, 1, 2}, e));
    CHECK(append_hybrid_cut(bank, r.inputs.data(), 1, 2, m, w, e));
    selected = 7;
  }
  CHECK(r.selection.push({selected, {1, cut ? 2u : 3u}}, e));
  hybrid_packing packing{m};
  CHECK(check_hybrid_packing(bank, {r.selection.data(), 1}, m, w, packing, e));
  frame start{m};
  CHECK(start.read(
      "topology_certify S work=1 distinct_floor=4 weight_rows=1 weighted_lower=4 "
      "weighted_numerator=4 weighted_denominator=1 weighted_dual_numerator=0 weighted_dual_denominator=1 "
      "weighted_optimal=0 weight_modulus=0 weight_excluded_score=0\n"
      "topology_certify_weight_row S ordinal=0 count=2 kind=0 left=0 right=0 witness=0 numerator=1 "
      "denominator=1\n"
      "topology_certify_weight_site S row=0 ordinal=0 site=1 numerator=1 denominator=1\n"
      "topology_certify_weight_site S row=0 ordinal=1 site=4 numerator=1 denominator=1\n"
      "topology_certify_end S work=1\n",
      "S", m, w, e));
  start.counts[size_t(row_kind::structure)][0] = 1;
  claim old{};
  old.version = 3;
  old.have_lower = true;
  old.lower = old.base = 4;
  split_plan tree{m};
  if (split) {
    CHECK(tree.terms.push({selected, 1}, e) && tree.nodes.push({0, 0, 0, 1, cut ? 2u : 3u}, e));
    packing.numerator = packing.lower;
    packing.denominator = 1;
  }
  buffer<char> raw{m, true};
  CHECK(write_widened({&raw, append}, start, old, r, packing, 0, 0, m, w, e, split ? &tree : nullptr));
  const auto verify = [&](size_t expected_weights = 3) {
    e = {};
    frame cold{m};
    weighted_check weighted{m};
    structural_check structural{m};
    structural.complete = true;
    uint64_t floor{};
    bool done{};
    return cold.read({raw.data(), raw.size()}, "S", m, w, e) &&
           cold.counts[size_t(row_kind::weight)][0] == expected_weights &&
           check_weighted(cold, f.input, structural, m, w, weighted, e) && weighted.complete &&
           check_hybrid(cold, f.input, structural, weighted, m, w, floor, done, e, nullptr) && done &&
           floor == packing.lower;
  };
  CHECK(verify());
  const auto pos = ogi::string_view{raw.data(), raw.size()}.find("terms=0:1,0:2");
  CHECK(pos != ogi::string_view::npos);
  raw[pos + 12] = '3';
  CHECK(!verify());
  if (split && !cut) {
    // A single leaf using the original square no longer needs either
    // generated operand. A compact continuation can still price both.
    tree.terms[0].row = 0;
    tree.nodes[0].denominator = 1;
    packing.numerator = packing.lower = 5;
    const auto emit = [&](bool retain) {
      e = {};
      raw.clear();
      return write_widened({&raw, append}, start, old, r, packing, 0, 0, m, w, e, &tree, retain);
    };
    CHECK(emit(false) && verify(1));
    CHECK(emit(true) && verify(3));
    r.primitives[3].first = SIZE_MAX;
    CHECK(!emit(true) && e.code == errc::malformed && raw.empty());
  }
}

} // namespace
int main() {
  constexpr unsigned sizes[]{63, 64, 65, 127, 128, 129};
  for (auto k : sizes) long_cycles(k);
  kernel();
  survivors();
  limits();
  interactions();
  reserve();
  partners();
  leaf_menu();
  bundles();
  residual_center();
  for (unsigned mask = 0; mask < 4; ++mask)
    replay(mask & 1, mask & 2);
}
