#include "../../src/topology_certify_growth.hpp"
#include "../../src/topology_certify_paid.hpp"

#include <stdio.h>
#include <stdlib.h>

namespace {
using namespace matsen;
using namespace matsen::larch3::topology_receipt_detail;

void check(bool result, const char* text, int line) {
  if (result) return;
  fprintf(stderr, "paid projection test %d: %s\n", line, text);
  exit(1);
}
#define CHECK(x) check(bool(x), #x, __LINE__)

void widths() {
  width_report w{};
  CHECK(mutation_pass(73, nullptr) == 73);
  CHECK(mutation_pass(73, &w) == 73);
  w.cursor = 3;
  w.calls = 9;
  CHECK(mutation_pass(73, &w) == 12);
  w.period = 4;
  CHECK(mutation_pass(73, &w) == 4);
  w.cursor = 0;
  w.calls = 8;
  CHECK(mutation_pass(73, &w) == 0);
  operand_history history;
  for (size_t i = 1; i <= 80; ++i) {
    history.observe(i);
    history.observe(i);
  }
  CHECK(history.count == 31 && history.end[0] == 50 && history.end[30] == 80);
  history.observe(53);
  CHECK(history.count == 4 && history.end[3] == 53);
  history.observe(0);
  CHECK(!history.count);
  CHECK(operand_priority(0.5, 4, 4, false) == 0.5);
  CHECK(operand_priority(0.5, 4, 4, true) < operand_priority(0.5, 4, 1, true));
  CHECK(operand_priority(0.5, 4, 1, true) < operand_priority(0.5, 1, 1, true));
  CHECK(operand_priority(1.0, 15, 32, true) > 0);
  for (size_t start = 2; start < 32; ++start) {
    for (size_t w = start + 1; w <= 32; ++w)
      CHECK(mutation_probe(w, start, 4, 2, 1, false) == (w == start + 1 || !(w % 8)));
    CHECK(mutation_probe(32, start, 2, 1, 0, true));
    CHECK(mutation_probe(start + 1, start, 2, 1, 0, true));
    for (size_t w = 27; w <= 31; ++w) {
      if (w <= start) continue;
      bool exposed{};
      for (size_t pass = 0; pass < 5; ++pass)
        exposed |= mutation_probe(w, start, 2, 1, pass, true);
      CHECK(exposed);
    }
  }
}

// Each quartet position exhibits a different split of four classes.
// Product with a two-site square makes a paid interaction. All sixteen
// combinations occur, including the fixed reference.
struct fixture {
  memory_budget memory{1 << 24};
  topology_bound_meter work{100'000'000};
  topology_bound_deviation dev[5][16]{};
  topology_bound_column cols[5]{};
  topology_bound_input input{cols, 5, 15};
  topology_structure_bank structure{memory};
  topology_weighted_bank weights{memory};
  wide_recipe source{memory}, rows{memory};
  hybrid_packing result{memory};
  paid_projection_report report{};
  error err{};

  explicit fixture(bool transient) {
    constexpr unsigned word[]{0, 3, 5, 6};
    for (unsigned j = 0; j < 5; ++j) {
      size_t count{};
      for (unsigned t = 1; t < 16; ++t)
        if (((word[t % 4] + (t / 4) * 8) >> j) & 1)
          dev[j][count++] = {t - 1, 2};
      cols[j] = {dev[j], count, 1};
    }
    CHECK(initialize_topology_weighted(input, weights, memory, work, err));
    CHECK(source.primitives.push({hybrid_kind::weight, 0}, err)); // Dormant.
    if (transient) {
      CHECK(source.primitives.push({hybrid_kind::connector, 1, 0, 3}, err));
      for (uint64_t j = 1; j <= 3; ++j) CHECK(source.labels.push({j, 1}, err));
    } else {
      CHECK(weights.rows.push({0, 3, {1, 1}}, err));
      for (uint64_t j = 1; j <= 3; ++j) CHECK(weights.coordinates.push({j}, err));
    }
    CHECK(weights.rows.push({weights.coordinates.size(), 2, {1, 1}}, err));
    CHECK(weights.coordinates.push({4}, err));
    CHECK(weights.coordinates.push({5}, err));
    CHECK(source.primitives.push({hybrid_kind::cycle, 1, source.labels.size(), 1}, err));
    CHECK(source.labels.push({0, transient ? 2u : 1u}, err));
    CHECK(source.selection.push({source.primitives.size() - 1, {1, 1}}, err));
  }
  bool compact() {
    return paid_closure(source, weights.rows.size(), memory, work, rows, err);
  }
  bool price() {
    return price_paid_projections(input, structure, weights, rows, memory, work, report, result, err);
  }
};

void check_replay(bool transient) {
  fixture f{transient};
  CHECK(f.compact());
  CHECK(f.rows.primitives.size() == (transient ? 2u : 1u));
  CHECK(f.rows.labels[f.rows.labels.size() - 1].tip == 1);
  CHECK(f.price());
  CHECK(f.report.opened && f.report.payments == 1 && f.report.supports == 2 && f.report.charts == 1);
  CHECK(f.report.offers == 1 && f.report.accepted == 1);
  CHECK(f.report.before_lower == 8 && f.report.after_lower == 9);
  CHECK(f.result.numerator == 9 && f.result.denominator == 1);
  CHECK(f.rows.primitives.size() == 2 && f.rows.primitives[0].index == 2);
  CHECK(f.rows.primitives[1].kind == hybrid_kind::cycle && f.rows.primitives[1].index == 1);
  CHECK(f.rows.labels[3].block == (transient ? 0u : 1u));
  CHECK(f.rows.labels[3].tip == f.weights.rows.size());
  CHECK(f.rows.selection.size() == 1 && f.rows.selection[0].row == 1);
  CHECK(f.weights.rows[0].excess.numerator == 1);
  f.report = {};
  CHECK(f.price() && !f.report.offers && f.report.before_lower == 9);
}

void guards() {
  fixture f{true};
  f.source.labels[3].tip = 3; // Self-reference.
  CHECK(!f.compact() && f.rows.primitives.empty());
  f.source.labels[3].tip = 2;
  f.source.primitives[1].index = 99; // Reject prior debit before proposing replacements.
  CHECK(f.compact() && !f.price() && !f.report.opened && !f.report.offers);
  fixture g{false};
  g.source.selection[0].weight.numerator = 2;
  CHECK(g.compact() && !g.price() && !g.report.opened);
  fixture h{true};
  h.work.limit = h.work.used;
  CHECK(!h.compact() && h.work.stop == topology_bound_stop::work_limit && h.rows.primitives.empty());
  fixture cut{true};
  CHECK(cut.source.cuts.push({0, 1, 2}, cut.err));
  CHECK(cut.source.inputs.push({2, 1}, cut.err));
  cut.source.selection[0].row = 3;
  CHECK(cut.compact() && cut.rows.inputs[0].row == 1 && cut.rows.selection[0].row == 2);
  CHECK(cut.price() && cut.report.accepted == 1);
}
} // namespace

int main() {
  widths();
  check_replay(false);
  check_replay(true);
  guards();
}
