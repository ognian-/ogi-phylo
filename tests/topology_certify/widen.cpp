#include "../../src/topology_certify_widen.hpp"

#include <stdio.h>
#include <stdlib.h>

namespace {
using namespace matsen;
constexpr uint64_t full = 30'000'000;

void check(bool ok, const char* text, int line) {
  if (ok) return;
  fprintf(stderr, "widening test %d: %s\n", line, text);
  exit(1);
}
#define CHECK(expression) check(bool(expression), #expression, __LINE__)

void block(topology_structure_bank& bank, uint64_t site, unsigned width, uint64_t distinct) {
  topology_structure_block b{};
  b.block.count = uint8_t(width);
  for (size_t j = 0; j < width; ++j) b.block.sites[j] = site + j;
  b.distinct = distinct;
  b.lower = distinct - 1;
  bank.intrinsic += b.lower;
  bank.available = true;
  error err{};
  CHECK(bank.blocks.push(b, err));
}

// The verifier uses a different elimination direction and reconstructs the
// induced row set from representative tips. It must accept every proposal.
void reconstruct(topology_bound_input input, const topology_structure_bank& bank, const widen_batch& batch,
                 memory_budget& memory) {
  topology_bound_meter work{full};
  topology_weighted_bank empty{memory};
  hybrid_bank rows{memory};
  error err{};
  CHECK(!batch.rows.empty());
  CHECK(build_hybrid_rows(input, bank, empty, batch.rows.data(), batch.rows.size(), batch.labels.data(),
                          batch.labels.size(), memory, work, rows, err));
  size_t next{};
  for (const auto& r : batch.rows) {
    CHECK(r.kind == hybrid_kind::incidence && r.index && r.first == next);
    for (size_t j = r.first + 1; j < r.first + r.count; ++j) {
      auto a = batch.labels[j - 1], b = batch.labels[j];
      CHECK(a.block < b.block || (a.block == b.block && a.tip < b.tip));
    }
    next += r.count;
  }
  CHECK(next == batch.labels.size());
}

void parity() {
  // 110, 101, 011, a duplicate 110, and 000 supplied solely by UA.
  const topology_bound_deviation a[]{{0, 4}, {1, 4}, {3, 4}};
  const topology_bound_deviation b[]{{0, 8}, {2, 8}, {3, 8}};
  const topology_bound_deviation c[]{{1, 1}, {2, 1}};
  const topology_bound_column cols[]{{a, 3, 2}, {b, 3, 1}, {c, 2, 8}};
  const topology_bound_input input{cols, 3, 4};
  memory_budget memory{1 << 20};
  topology_structure_bank bank{memory};
  for (size_t i = 0; i < 3; ++i) block(bank, i + 1, 1, 2);
  error err{};
  CHECK(bank.ranks.push({0, 1, 1}, err));
  CHECK(bank.ranks.push({1, 2, 1}, err));
  CHECK(bank.ranks.push({0, 2, 1}, err));
  widen_batch out{memory};
  const auto solve = [&](topology_bound_meter& work, memory_budget& m, widen_limits limits,
                         const double* prices = nullptr, size_t columns = 0) {
    err = {};
    return discover_widen(input, bank, prices, columns, nullptr, 0, nullptr, 0, limits, m, work, out, err);
  };
  topology_bound_meter measured{full};
  CHECK(solve(measured, memory, {3, 20, 20}));
  CHECK(!out.truncated && out.groups == 4 && out.pairs == 3 && out.widest == 3);
  CHECK(out.rows.size() == 4 && out.circuits == 4 && out.duplicates > 0);
  CHECK(out.rows[3].count == 6 && out.rows[3].index == 1);
  reconstruct(input, bank, out, memory);
  topology_bound_meter stop{measured.used - 1};
  CHECK(!solve(stop, memory, {3, 20, 20}) && stop.stop == topology_bound_stop::work_limit);
  CHECK(out.rows.empty() && out.labels.empty() && !out.groups);
  memory_budget tiny{1};
  topology_bound_meter work{full};
  CHECK(!solve(work, tiny, {3, 20, 20}) && err.code == errc::resource_limit);
  CHECK(out.rows.empty());
  CHECK(solve(work, memory, {3, 1, 20}) && out.truncated && out.groups == 1);
  CHECK(solve(work, memory, {3, 100, 2}) && out.truncated && out.rows.size() == 2);
  reconstruct(input, bank, out, memory);
  CHECK(solve(work, memory, {3, 0, 20}) && out.truncated && out.rows.empty());
  CHECK(!solve(work, memory, {17, 20, 20}) && err.code == errc::malformed);
  double prices[9]{};
  CHECK(!solve(work, memory, {3, 20, 20}, prices, 8) && err.code == errc::malformed);
  prices[3] = 1;
  CHECK(solve(work, memory, {3, 20, 20}, prices, 9));
  CHECK(out.groups == 4 && out.rows.size() == 1 && out.rows[0].count == 4);
  CHECK(out.labels[0].block == 1 && out.labels[3].block == 2);
  reconstruct(input, bank, out, memory);
  bank.blocks[1].distinct = 1;
  CHECK(!solve(work, memory, {3, 20, 20}) && err.code == errc::malformed && out.rows.empty());
}

void cube() {
  // All nonzero seven-bit words plus UA. K(64,2) has nullity 63 and
  // needs two words for its labels. Duplicating the last block changes
  // neither the tuple census nor the rank.
  topology_bound_deviation deviations[8][64]{};
  topology_bound_column cols[8]{};
  for (unsigned j = 0; j < 8; ++j) {
    cols[j] = {deviations[j], 0, 1};
    for (unsigned x = 1; x < 128; ++x)
      if ((x >> (j == 7 ? 6 : j)) & 1) deviations[j][cols[j].size++] = {x - 1, 2};
  }
  topology_bound_input input{cols, 8, 127};
  memory_budget memory{1 << 22};
  topology_structure_bank bank{memory};
  block(bank, 1, 6, 64);
  block(bank, 7, 1, 2);
  block(bank, 8, 1, 2);
  topology_bound_meter work{full};
  error err{};
  CHECK(bank.ranks.push({0, 1, 63}, err));
  widen_batch out{memory};
  CHECK(
      discover_widen(input, bank, nullptr, 0, nullptr, 0, nullptr, 0, {3, 20, 1000}, memory, work, out, err));
  CHECK(out.rows.size() == 128 && out.groups == 2 && out.widest == 3);
  CHECK(out.rows[0].count == 66 && out.rows[0].index == 63);
  CHECK(out.rows[64].count == 68 && out.rows[64].index == 63);
  reconstruct(input, bank, out, memory);
  double prices[76]{};
  for (size_t j = 8; j < 72; ++j) prices[j] = 0.75;
  CHECK(
      discover_widen(input, bank, prices, 76, nullptr, 0, nullptr, 0, {3, 20, 1000}, memory, work, out, err));
  CHECK(out.rows.size() == 2 && out.rows[0].index == 63 && out.rows[1].index == 63);
  reconstruct(input, bank, out, memory);
}

void warm() {
  topology_bound_deviation deviations[6][32]{};
  topology_bound_column cols[6]{};
  for (unsigned j = 0; j < 6; ++j) {
    cols[j] = {deviations[j], 0, 1};
    for (unsigned x = 1; x < 64; ++x)
      if (x >> j & 1) deviations[j][cols[j].size++] = {x - 1, 2};
  }
  topology_bound_input input{cols, 6, 63};
  memory_budget memory{1 << 24};
  topology_structure_bank bank{memory};
  for (size_t j = 0; j < 6; ++j) block(bank, j + 1, 1, 2);
  topology_bound_meter work{full};
  error err{};
  widen_batch out{memory};
  // Derive two intersecting three-block seeds from a genuine first batch.
  CHECK(discover_widen(input, bank, nullptr, 0, nullptr, 0, nullptr, 0, {3, 100, 1000}, memory, work, out,
                       err));
  hybrid_primitive seeds[3]{{hybrid_kind::weight, 0}};
  size_t found{};
  for (const auto& r : out.rows) {
    if (r.count != 6 || r.index != 4 || out.labels[r.first].block != 0) continue;
    seeds[++found] = r;
    if (found == 2) break;
  }
  CHECK(found == 2);
  double prices[18]{};
  for (size_t i = 6; i < 18; ++i) prices[i] = 0.4;
  widen_batch grown{memory};
  const auto refine = [&]() {
    err = {};
    return discover_widen(input, bank, prices, 18, seeds, 3, out.labels.data(), out.labels.size(),
                          {5, 1000, 1000}, memory, work, grown, err);
  };
  CHECK(refine() && grown.seeds == 2 && grown.extensions > 0 && grown.glues > 0);
  CHECK(grown.doubles > 0 && grown.widest == 5 && !grown.truncated);
  bool found_five{};
  for (const auto& r : grown.rows) {
    if (r.count == 10 && r.index == 26) found_five = true;
    CHECK(r.index > 1);
  }
  CHECK(found_five);
  reconstruct(input, bank, grown, memory);
  seeds[1].first = out.labels.size();
  CHECK(!refine() && err.code == errc::malformed && grown.rows.empty());
}

void priced_replay() {
  // Exercise sparse, nonuniform prices and several independent circuits.
  // Reconstruct columns independently of the discovery cache. All output
  // rows must be strictly violated at the supplied point.
  uint64_t state = 173;
  const auto draw = [&]() {
    state = state * 6364136223846793005ull + 1442695040888963407ull;
    return state >> 32;
  };
  for (size_t sample = 0; sample < 16; ++sample) {
    topology_bound_deviation deviations[5][21]{};
    topology_bound_column cols[5]{};
    memory_budget memory{1 << 22};
    topology_structure_bank bank{memory};
    for (size_t j = 0; j < 5; ++j) {
      cols[j] = {deviations[j], 0, 1};
      for (size_t t = 0; t < 21; ++t) {
        const auto value = t < 3 ? t : draw() % 3;
        if (value) deviations[j][cols[j].size++] = {t, uint8_t(1u << value)};
      }
      block(bank, j + 1, 1, 3);
    }
    topology_bound_input input{cols, 5, 21};
    topology_bound_meter work{full};
    error err{};
    widen_batch out{memory};
    CHECK(discover_widen(input, bank, nullptr, 0, nullptr, 0, nullptr, 0, {3, 100, 1000}, memory, work, out,
                         err));
    CHECK(!out.rows.empty());
    double prices[20]{};
    for (size_t j = 5; j < 20; ++j) prices[j] = double(draw() % 10) / 16;
    CHECK(discover_widen(input, bank, prices, 20, out.rows.data(), out.rows.size(), out.labels.data(),
                         out.labels.size(), {5, 100, 1000}, memory, work, out, err));
    CHECK(out.widest >= 3 && out.seeds && !out.truncated);
    if (out.rows.empty()) continue;
    topology_weighted_bank empty{memory};
    hybrid_bank rows{memory};
    CHECK(build_hybrid_rows(input, bank, empty, out.rows.data(), out.rows.size(), out.labels.data(),
                            out.labels.size(), memory, work, rows, err));
    for (const auto& row : rows.rows) {
      double sum{};
      for (size_t j = row.first; j < row.first + row.count; ++j) {
        const auto& c = rows.coefficients[j];
        CHECK(c.column >= 5 && c.column < 20 && c.value == 1);
        sum += prices[c.column];
      }
      CHECK(sum < double(row.rhs));
    }
  }
}
} // namespace

int main() {
  parity();
  cube();
  warm();
  priced_replay();
}
