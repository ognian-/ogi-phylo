#include "../../src/topology_certify_projection_search.hpp"

#include <stdio.h>
#include <stdlib.h>

namespace {

using namespace matsen;
using namespace matsen::larch3::topology_receipt_detail;

void check(bool ok, const char* text, int line) {
  if (ok) return;
  fprintf(stderr, "production projection test %d: %s\n", line, text);
  exit(1);
}
#define CHECK(x) check(bool(x), #x, __LINE__)

constexpr uint64_t full = 1'000'000'000;

void replay(topology_bound_input input, const double* prices, const wide_recipe& rows, hybrid_bank& bank,
            memory_budget& memory) {
  topology_bound_meter work{full};
  topology_structure_bank structure{memory};
  topology_weighted_bank weights{memory};
  error err{};
  CHECK(build_hybrid_rows(input, structure, weights, rows.primitives.data(), rows.primitives.size(),
                          rows.labels.data(), rows.labels.size(), memory, work, bank, err));
  CHECK(bank.rows.size() == rows.primitives.size());
  for (const auto& r : bank.rows) {
    CHECK(r.divisor == 1 && r.count >= 2 && r.count <= 16);
    double cost{};
    for (size_t j = 0; j < r.count; ++j) {
      auto c = bank.coefficients[r.first + j];
      CHECK(c.column < input.sites && c.value > 0 && c.value <= 32);
      cost += c.value * prices[c.column];
    }
    CHECK(r.rhs > cost);
  }
}

// On a cycle of five pairs at most two can be cherries. An excess of
// one half per column pays every proper path cover but misses this cut.
// Column 6 relabels column 1. Its lower price must follow the refit.
void pentagon() {
  topology_bound_deviation data[6][2]{};
  topology_bound_column cols[6]{};
  for (unsigned j = 0; j < 6; ++j) {
    const unsigned i = j % 5;
    data[j][0] = {i < 4 ? i : 0, uint8_t(j == 5 ? 4 : 2)};
    data[j][1] = {i < 4 ? i + 1 : 4, uint8_t(j == 5 ? 4 : 2)};
    cols[j] = {data[j], 2, uint8_t(j == 5 ? 8 : 1)};
  }
  const topology_bound_input input{cols, 6, 5};
  double prices[]{0.9, 0.5, 0.5, 0.5, 0.5, 0.5};
  memory_budget memory{1 << 24};
  error err{};
  topology_bound_meter work{full};
  wide_recipe rows{memory};
  CHECK(discover_adaptive(input, prices, 6, 1, 0, memory, work, rows, err));
  const uint64_t used = work.used;
  CHECK(rows.primitives.size() == 1 && rows.labels.size() == 10);
  hybrid_bank bank{memory};
  replay(input, prices, rows, bank, memory);
  CHECK(bank.rows[0].rhs == 3 && bank.rows[0].count == 5);
  for (unsigned i = 0; i < 5; ++i) {
    CHECK(rows.labels[i].block == 0 && rows.labels[i].tip == i);
    CHECK(rows.labels[5 + i].block == i + 2 && rows.labels[5 + i].tip == 1);
  }
  const topology_weight_selection pick[]{{0, {1, 1}}};
  hybrid_packing proof{memory};
  CHECK(check_hybrid_packing(bank, {pick, 1}, memory, work, proof, err) && proof.lower == 9);
  prices[0] = 0.5;
  prices[5] = 0.9;
  CHECK(discover_adaptive(input, prices, 6, 1, 1, memory, work, rows, err));
  CHECK(rows.primitives.size() == 1 && rows.labels[5].block == 1 && rows.labels[9].block == 5);
  for (double& p : prices) p = 0.6;
  CHECK(discover_adaptive(input, prices, 6, 1, 2, memory, work, rows, err));
  CHECK(rows.primitives.empty() && rows.labels.empty());
  for (double& p : prices) p = 0.5;
  prices[0] = 0.9;
  const uint64_t stops[]{0, used / 2, used - 1};
  for (uint64_t cap : stops) {
    topology_bound_meter small{cap};
    CHECK(!discover_adaptive(input, prices, 6, 1, 0, memory, small, rows, err));
    CHECK(small.stop == topology_bound_stop::work_limit && rows.primitives.empty() && rows.labels.empty());
  }
  memory_budget starved{1};
  CHECK(!discover_adaptive(input, prices, 6, 1, 0, starved, work, rows, err));
  CHECK(err.code == errc::resource_limit && !starved.current() && rows.primitives.empty());

  ogi::stop_source stop{};
  CHECK(stop.request_stop());
  topology_bound_meter cancelled{full};
  cancelled.cancellation = stop.get_token();
  CHECK(!discover_adaptive(input, prices, 6, 1, 0, memory, cancelled, rows, err));
  CHECK(cancelled.stop == topology_bound_stop::cancelled);
  topology_bound_meter late{full};
  late.deadline_ns = 1;
  CHECK(!discover_adaptive(input, prices, 6, 1, 0, memory, late, rows, err));
  CHECK(late.stop == topology_bound_stop::deadline);
  CHECK(!discover_adaptive(input, prices, 5, 1, 0, memory, work, rows, err));
  CHECK(err.code == errc::malformed);
  data[0][1].leaf = 0;
  CHECK(!discover_adaptive(input, prices, 6, 1, 0, memory, work, rows, err));
  CHECK(err.code == errc::malformed);
  data[0][1].leaf = 1;
  prices[5] = __builtin_nan("");
  CHECK(!discover_adaptive(input, prices, 6, 1, 0, memory, work, rows, err));
  CHECK(err.code == errc::malformed);
}

void panels() {
  constexpr unsigned sites = 41;
  topology_bound_column cols[sites]{};
  topology_bound_deviation data[sites][27]{};
  double prices[sites]{};
  uint64_t state = 813777;
  for (unsigned i = 0; i < sites; ++i) {
    cols[i] = {data[i], 0, 1};
    for (unsigned v = 0; v < 27; ++v) {
      state = state * 6364136223846793005ULL + 1;
      const auto mask = uint8_t(1u << (state >> 62));
      if (mask != 1) data[i][cols[i].size++] = {5 * v, mask};
    }
    prices[i] = (i % 5) * 0.1;
  }
  memory_budget memory{1 << 26};
  const topology_bound_input input{cols, sites, 131};
  for (unsigned pass = 0; pass < 6; ++pass) {
    wide_recipe a{memory}, b{memory};
    error err{};
    topology_bound_meter w1{full}, w2{full};
    CHECK(discover_adaptive(input, prices, sites, 8, pass, memory, w1, a, err));
    CHECK(discover_adaptive(input, prices, sites, 8, pass, memory, w2, b, err));
    CHECK(!a.primitives.empty() && a.primitives.size() <= 8 && a.primitives.size() == b.primitives.size());
    CHECK(a.labels.size() == b.labels.size() && w1.used == w2.used);
    for (size_t j = 0; j < a.labels.size(); ++j)
      CHECK(a.labels[j].block == b.labels[j].block && a.labels[j].tip == b.labels[j].tip);
    hybrid_bank bank{memory};
    replay(input, prices, a, bank, memory);
  }
}

} // namespace

int main() {
  pentagon();
  panels();
}
