#include "../../src/topology_certify_shape_search.hpp"
#include <stdio.h>
#include <stdlib.h>

namespace {
using namespace matsen;
using namespace matsen::larch3::topology_receipt_detail;

void check(bool value, const char* text, int line) {
  if (value) return;
  fprintf(stderr, "production panels %d: %s\n", line, text);
  exit(1);
}
#define CHECK(x) check(bool(x), #x, __LINE__)

constexpr size_t width = 15;
constexpr uint64_t full = 1'000'000'000;

void panels(size_t tips) {
  // All nonconstant linear forms of four binary features. All pairs
  // conflict and all sampled panels omit part of the full support.
  topology_bound_deviation cells[width][8]{};
  topology_bound_column cols[width]{};
  double prices[width]{};
  for (size_t j = 0; j < width; ++j) {
    cols[j] = {cells[j], 0, 1};
    for (unsigned x = 1; x < 16; ++x)
      if (__builtin_parity(x & unsigned(j + 1))) cells[j][cols[j].size++] = {x - 1, 2};
    prices[j] = .25;
  }
  topology_bound_input input{cols, width, 15};
  memory_budget memory{1 << 24};
  wide_recipe batch{memory};
  shape_report report{};
  buffer<unsigned> debits{memory};
  error err{};
  const auto discover = [&](topology_bound_meter& work, bool targeted) {
    return discover_shapes(input, prices, width, tips, 6, 11, memory, work, batch, report, err,
                           nullptr, &debits, targeted);
  };
  topology_bound_meter ordinary{full}, work{full};
  CHECK(discover(ordinary, false));
  const auto old_count = report.candidates;
  size_t old_triples{};
  for (const auto& p : batch.primitives) old_triples += p.count == tips + 3;
  CHECK(discover(work, true));
  CHECK(report.panels == 6 && report.emitted == batch.primitives.size());
  CHECK(debits.size() == report.emitted);
  topology_structure_bank structure{memory};
  topology_weighted_bank weights{memory};
  hybrid_bank bank{memory};
  topology_bound_meter replay{full};
  CHECK(build_hybrid_rows(input, structure, weights, batch.primitives.data(), batch.primitives.size(),
                          batch.labels.data(), batch.labels.size(), memory, replay, bank, err));
  size_t triples{};
  for (size_t i = 0; i < bank.rows.size(); ++i) {
    const auto& row = bank.rows[i];
    CHECK(debits[i] == row.rhs && row.divisor == 1);
    double price{};
    for (size_t k = 0; k < row.count; ++k) {
      const auto a = bank.coefficients[row.first + k];
      CHECK(a.value > 0 && a.column < width);
      price += double(a.value) * prices[a.column];
    }
    CHECK(price + 1e-6 < double(row.rhs));
    triples += row.count == 3;
  }
  if (tips == 4) {
    CHECK(old_count == report.candidates && old_triples == triples && work.used == ordinary.used);
  } else {
    CHECK(report.candidates > old_count && triples > old_triples);
    topology_bound_meter short_run{work.used - 1};
    CHECK(!discover(short_run, true) && short_run.stop == topology_bound_stop::work_limit);
    CHECK(!report.panels && batch.primitives.empty() && batch.labels.empty() && debits.empty());
  }
}
} // namespace

int main() {
  for (size_t n = 4; n <= 7; ++n) panels(n);
}
