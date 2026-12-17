#include "../../src/topology_certify_bridge.hpp"
#include <stdio.h>
#include <stdlib.h>

namespace {

using namespace matsen;
using namespace matsen::larch3::topology_receipt_detail;

void check(bool ok, const char *text, int line) {
  if (ok) return;
  fprintf(stderr, "streaming bridge test %d: %s\n", line, text);
  exit(1);
}
#define CHECK(x) check(bool(x), #x, __LINE__)

// Every proposal must stand up to a completely separate exact replay.
void replay(topology_bound_input input, const wide_recipe &rows, memory_budget &memory) {
  topology_bound_meter work{1'000'000'000};
  topology_structure_bank structure{memory};
  topology_weighted_bank weights{memory};
  hybrid_bank bank{memory};
  error err{};
  CHECK(rows.selection.empty() && rows.cuts.empty() && rows.inputs.empty());
  CHECK(build_hybrid_rows(input, structure, weights, rows.primitives.data(), rows.primitives.size(),
                          rows.labels.data(), rows.labels.size(), memory, work, bank, err));
  CHECK(bank.rows.size() == rows.primitives.size());
  for (const auto &row : bank.rows) CHECK(row.rhs > 0 && row.divisor == 1);
}

void large() {
  // All nonconstant linear functions on six bits. Full cubic separation
  // exhausts this budget. The streamed sweep retains both pairs and triples.
  topology_bound_deviation data[63][32]{};
  topology_bound_column cols[63]{};
  double prices[63]{};
  for (unsigned s = 1; s <= 63; ++s) {
    auto &c = cols[s - 1];
    c = {data[s - 1], 0, 1};
    for (unsigned i = 1; i <= 63; ++i)
      if (__builtin_parity(i & s)) data[s - 1][c.size++] = {i - 1, 2};
  }
  const topology_bound_input input{cols, 63, 63};
  memory_budget memory{1 << 24};
  wide_recipe rows{memory};
  error err{};
  bridge_report report{};
  constexpr uint64_t limit = 140'000;
  topology_bound_meter legacy{limit};
  CHECK(!discover_bridge(input, prices, 63, 8, 0, memory, legacy, rows, report, err));
  CHECK(legacy.stop == topology_bound_stop::work_limit && rows.primitives.empty());
  uint64_t previous{};
  for (unsigned pass = 0; pass < 3; ++pass) {
    topology_bound_meter work{limit};
    CHECK(discover_bridge(input, prices, 63, 8, pass, memory, work, rows, report, err, true));
    CHECK(work.stop == topology_bound_stop::none && work.used <= limit && work.limit == limit);
    CHECK(report.truncated && report.pairs && report.triples && report.pairs + report.triples == 8);
    CHECK(rows.primitives.size() == 8);
    replay(input, rows, memory);
    uint64_t sites{};
    for (const auto &label : rows.labels)
      if (label.block) sites |= uint64_t{1} << (label.block - 1);
    CHECK(sites && sites != previous);
    previous = sites;
  }
  topology_bound_meter expired{limit};
  expired.deadline_ns = 1;
  CHECK(!discover_bridge(input, prices, 63, 8, 0, memory, expired, rows, report, err, true));
  CHECK(expired.stop == topology_bound_stop::deadline && rows.primitives.empty() && rows.labels.empty());
  topology_bound_meter short_run{1};
  CHECK(!discover_bridge(input, prices, 63, 8, 0, memory, short_run, rows, report, err, true));
  CHECK(short_run.stop == topology_bound_stop::work_limit && rows.primitives.empty());
}

void weighted() {
  // Occupied words 000 (reference), 010, 011, 100, 101, 110.
  topology_bound_deviation a[]{{1, 2}, {3, 2}}, b[]{{0, 2}, {1, 2}, {4, 2}}, c[]{{2, 2}, {3, 2}, {4, 2}};
  const topology_bound_column cols[]{{a, 2, 1}, {b, 3, 1}, {c, 3, 1}};
  const topology_bound_input input{cols, 3, 5};
  const double prices[]{0, 0, 0};
  memory_budget memory{1 << 24};
  wide_recipe rows{memory};
  error err{};
  bridge_report report{};
  topology_bound_meter work{500'000};
  CHECK(discover_bridge(input, prices, 3, 2, 0, memory, work, rows, report, err, true));
  CHECK(!report.truncated && report.pairs == 1 && report.triples == 1 && report.weighted == 1);
  replay(input, rows, memory);
  a[1].leaf = 1;
  CHECK(!discover_bridge(input, prices, 3, 2, 0, memory, work, rows, report, err, true));
  CHECK(err.code == errc::malformed && !report.pairs && rows.primitives.empty() && rows.labels.empty());
}

} // namespace

int main() {
  large();
  weighted();
}
