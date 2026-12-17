#include "../../src/topology_certify_compose.hpp"

#include <stdio.h>
#include <stdlib.h>

namespace {
using namespace matsen;
using namespace matsen::larch3::topology_receipt_detail;

void check(bool result, const char* text, int line) {
  if (result) return;
  fprintf(stderr, "composition test %d: %s\n", line, text);
  exit(1);
}
#define CHECK(x) check(bool(x), #x, __LINE__)

// All binary pairs, with the fixed reference supplying the empty word.
// Every triple has 7 distinct cells, debit 3 and a *negative* margin
// at price 1.25/site. Every six-set has 22 cells, debit 15. The nine-set
// loses all singleton words, giving only 37 cells and a debit of 27.
void products() {
  topology_bound_column cols[10]{};
  topology_bound_deviation obs[9][8]{};
  double prices[10]{};
  unsigned tips{};
  for (unsigned i = 0; i < 9; ++i) {
    cols[i].deviations = obs[i];
    cols[i].reference_mask = 1;
    prices[i] = 1.25;
    for (unsigned j = i + 1; j < 9; ++j) {
      obs[i][cols[i].size++] = {tips, 2};
      obs[j][cols[j].size++] = {tips++, 2};
    }
  }
  cols[9] = cols[0];
  prices[9] = 1.25;
  prices[0] = 3;
  const topology_bound_input input{cols, 10, tips};
  memory_budget memory{1 << 26};
  topology_bound_meter work{500'000'000};
  error err{};
  topology_weighted_bank weights{memory};
  CHECK(initialize_topology_weighted(input, weights, memory, work, err));
  const uint64_t triple[]{1, 2, 3};
  CHECK(price_topology_weighted_projection(input, triple, 3, weights, memory, work, err));
  wide_recipe rows{memory};
  CHECK(rows.primitives.push({hybrid_kind::weight, 0}, err));
  CHECK(rows.selection.push({0, {1, 1}}, err));
  for (unsigned i = 4; i <= 9; ++i) CHECK(rows.labels.push({i, 1}, err));
  CHECK(rows.primitives.push({hybrid_kind::diversity, 15, 0, 6}, err));
  for (unsigned control = 0; control <= 1; ++control) {
    compose_report report{};
    compose_limits limits{control ? compose_mode::single_anchor : compose_mode::unions, 4096, 12, 700};
    wide_recipe out{memory};
    CHECK(compose_growth(input, prices, 10, weights, rows, 0, limits, memory, work, out, report, err));
    CHECK(report.scanned == 2048 && report.refined == 2048);
    CHECK(report.offered > 1 && report.offered <= limits.keep && report.negative);
    CHECK(control ? !report.triples && !report.sixes : report.triples && report.sixes == 1);
    CHECK(out.primitives.size() == report.offered);
    bool six{}, nine{};
    for (size_t i = 0; i < out.primitives.size(); ++i) {
      const auto& p = out.primitives[i];
      CHECK(p.kind == hybrid_kind::diversity);
      CHECK((p.count == 6 && p.index == 15) || (p.count == 9 && p.index == 27));
      six |= p.count == 6;
      nine |= p.count == 9;
      for (size_t j = 0; j < p.count; ++j) {
        const auto label = out.labels[p.first + j];
        CHECK(label.block >= 2 && label.block <= 10 && label.tip == 1);
        CHECK(!j || out.labels[p.first + j - 1].block < label.block);
      }
      for (size_t j = 0; j < i; ++j) {
        const auto& other = out.primitives[j];
        if (p.count != other.count) continue;
        bool different{};
        for (size_t k = 0; k < p.count; ++k)
          different |= out.labels[p.first + k].block != out.labels[other.first + k].block;
        CHECK(different);
      }
    }
    CHECK(six && nine);
    topology_structure_bank structure{memory};
    hybrid_bank bank{memory};
    CHECK(build_hybrid_rows(input, structure, weights, out.primitives.data(), out.primitives.size(),
                            out.labels.data(), out.labels.size(), memory, work, bank, err));
    CHECK(bank.rows.size() == report.offered);
    for (size_t i = 0; i < bank.rows.size(); ++i)
      CHECK(bank.rows[i].rhs == out.primitives[i].index);
  }

  compose_report report{};
  compose_limits limits{compose_mode::unions, 2048, 8};
  wide_recipe fresh{memory}, none{memory};
  CHECK(compose_growth(input, prices, 10, weights, none, 1, limits, memory, work, fresh, report, err));
  CHECK(report.offered && report.triples && !report.sixes);
  wide_recipe repeated{memory};
  CHECK(compose_growth(input, prices, 10, weights, none, 1, limits, memory, work, repeated, report, err));
  CHECK(fresh.labels.size() == repeated.labels.size());
  for (size_t j = 0; j < fresh.labels.size(); ++j)
    CHECK(fresh.labels[j].block == repeated.labels[j].block);
  for (unsigned side = 0; side < 2; ++side) {
    wide_recipe small{memory};
    compose_limits tiny{side ? compose_mode::single_anchor : compose_mode::unions, 3, 1};
    CHECK(compose_growth(input, prices, 10, weights, none, 1, tiny, memory, work, small, report, err));
    CHECK(report.scanned + report.refined == 3 && report.offered <= 1);
  }
  topology_bound_meter capped{400'000};
  wide_recipe interrupted{memory};
  CHECK(!compose_growth(input, prices, 10, weights, rows, 1, limits, memory, capped, interrupted, report, err));
  CHECK(capped.stop == topology_bound_stop::work_limit && interrupted.primitives.empty());
  for (auto& x : prices) x = 25;
  CHECK(compose_growth(input, prices, 10, weights, rows, 1, limits, memory, work, interrupted, report, err));
  CHECK(!report.offered && interrupted.primitives.empty());
  CHECK(!compose_growth(input, prices, 9, weights, rows, 1, limits, memory, work, interrupted, report, err));
  CHECK(err.code == errc::malformed && !report.offered);
}
} // namespace

int main() { products(); }
