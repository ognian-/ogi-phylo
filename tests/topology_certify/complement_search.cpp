#include "../../src/topology_certify_complement_search.hpp"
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

  fixture() {
    for (unsigned s = 0; s < 4; ++s) {
      size_t used{};
      for (unsigned t = 0; t < 16; ++t)
        if ((t >> s) & 1)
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

  bool search(size_t limit = 8) {
    return separate_complements(input, weights, fit, points, rows, 0, limit, report, memory, work, err);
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
  const auto verify = [&]() {
    e = {};
    frame cold{m};
    weighted_check weighted{m};
    structural_check structural{m};
    structural.complete = true;
    uint64_t floor{};
    bool done{};
    return cold.read({raw.data(), raw.size()}, "S", m, w, e) &&
           cold.counts[size_t(row_kind::weight)][0] == 3 &&
           check_weighted(cold, f.input, structural, m, w, weighted, e) && weighted.complete &&
           check_hybrid(cold, f.input, structural, weighted, m, w, floor, done, e, nullptr) && done &&
           floor == packing.lower;
  };
  CHECK(verify());
  const auto pos = ogi::string_view{raw.data(), raw.size()}.find("terms=0:1,0:2");
  CHECK(pos != ogi::string_view::npos);
  raw[pos + 12] = '3';
  CHECK(!verify());
}

} // namespace
int main() {
  kernel();
  survivors();
  limits();
  for (unsigned mask = 0; mask < 4; ++mask)
    replay(mask & 1, mask & 2);
}
