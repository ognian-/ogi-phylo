#include "../../src/topology_certify_hybrid_rows.hpp"

#include <stdio.h>
#include <stdlib.h>

namespace {
using namespace matsen;
constexpr uint64_t full = 10'000'000;

void check(bool passed, const char* expression, int line) {
  if (passed) return;
  fprintf(stderr, "hybrid row test %d: %s\n", line, expression);
  exit(1);
}
#define CHECK(expression) check(bool(expression), #expression, __LINE__)

void add_block(topology_structure_bank& bank, uint64_t first, unsigned width,
               uint64_t distinct, uint64_t lower) {
  topology_structure_block block{};
  block.block.count = uint8_t(width);
  for (size_t j = 0; j < width; ++j) block.block.sites[j] = first + j;
  block.lower = lower;
  block.distinct = distinct;
  error err{};
  CHECK(bank.blocks.push(block, err));
  bank.available = true;
  bank.intrinsic += lower;
}

void connector() {
  // 000, 110, 101, 011. Every terminal is isolated in the unit
  // graph. Two missing vertices suffice and at least two are required.
  const topology_bound_deviation a[]{{0, 2}, {1, 2}};
  const topology_bound_deviation b[]{{0, 2}, {2, 2}};
  const topology_bound_deviation c[]{{1, 2}, {2, 2}};
  const topology_bound_column cols[]{{a, 2, 1}, {b, 2, 1}, {c, 2, 1}};
  const topology_bound_input input{cols, 3, 3};
  memory_budget memory{1 << 20};
  topology_structure_bank structure{memory};
  topology_weighted_bank empty{memory};
  hybrid_label labels[]{{1, 1}, {2, 1}, {3, 1}};
  hybrid_bank bank{memory};
  buffer<uint64_t> upgrades{memory, true};
  topology_bound_meter work{full};
  error err{};
  const auto build = [&](hybrid_kind kind, uint64_t debit) {
    err = {};
    hybrid_primitive p{kind, debit, 0, 3};
    return build_hybrid_rows(input, structure, empty, &p, 1, labels, 3, memory, work, bank, err, &upgrades);
  };
  CHECK(!build(hybrid_kind::diversity, 1) && err.code == errc::malformed && bank.rows.empty());
  CHECK(build(hybrid_kind::connector, 2) && bank.rows[0].rhs == 2 && upgrades[0] == 0);
  CHECK(!build(hybrid_kind::connector, 3) && err.code == errc::malformed && bank.rows.empty());
  labels[1].tip = 2;
  CHECK(!build(hybrid_kind::connector, 1) && err.code == errc::malformed);
}

void operand_restore() {
  // Repeat each of the three incompatible quartet splits twice. One
  // split can attain its site floor and the other four columns each
  // need a second change. Two singleton branches keep that excess.
  const topology_bound_deviation a[]{{0, 2}, {1, 2}};
  const topology_bound_deviation b[]{{0, 2}, {2, 2}};
  const topology_bound_deviation c[]{{1, 2}, {2, 2}};
  const topology_bound_deviation d[]{{3, 2}}, e[]{{4, 2}};
  const topology_bound_column cols[]{{a, 2, 1}, {b, 2, 1}, {c, 2, 1}, {a, 2, 1},
                                     {b, 2, 1}, {c, 2, 1}, {d, 1, 1}, {e, 1, 1}};
  const topology_bound_input input{cols, 8, 5};
  memory_budget memory{1 << 24};
  topology_structure_bank structure{memory};
  topology_weighted_bank empty{memory};
  hybrid_label labels[]{{1, 1}, {2, 1}, {3, 1}, {4, 1}, {5, 1}, {6, 1}, {7, 1}, {8, 1}};
  hybrid_primitive terms[]{{hybrid_kind::connector, 2, 0, 3}, {hybrid_kind::network, 4, 0, 8}};
  hybrid_bank bank{memory};
  error err{};
  const auto build = [&](bool fast, topology_bound_meter& work) {
    err = {};
    return build_hybrid_rows(input, structure, empty, terms, 2, labels, 8, memory, work, bank, err,
                             nullptr, nullptr, terms, 2, fast);
  };
  // The chart fits in this grant for a fresh proposal. Enumerating
  // all smaller networks first would exceed it.
  topology_bound_meter ordinary{10'000}, fast{full};
  CHECK(build(false, ordinary) && bank.rows[1].rhs == 4);
  topology_bound_meter fresh_limit{ordinary.used - 1};
  CHECK(!build(false, fresh_limit) && fresh_limit.stop == topology_bound_stop::work_limit && bank.rows.empty());
  CHECK(build(true, fast) && fast.used < ordinary.used);
  CHECK(bank.rows[0].rhs == 2 && bank.rows[1].rhs == 4 && bank.coefficients.size() == 11);
  topology_bound_meter short_work{fast.used - 1};
  CHECK(!build(true, short_work) && short_work.stop == topology_bound_stop::work_limit && bank.rows.empty());
  terms[1].index = 5;
  topology_bound_meter retry{full};
  CHECK(!build(false, retry) && err.code == errc::malformed && bank.rows.empty());
  CHECK(!build(true, fast) && err.code == errc::malformed && bank.rows.empty());
  terms[1].index = 4;
  labels[4].block = 4;
  CHECK(!build(true, fast) && err.code == errc::malformed && bank.rows.empty());
}

void parity() {
  // 110, 101, 011, a second copy of 110 and the fixed reference 000.
  // The four distinct one-hot columns have binary rank three. The second
  // copy must never contribute an extra dependency.
  const topology_bound_deviation a[]{{0, 4}, {1, 4}, {3, 4}};
  const topology_bound_deviation b[]{{0, 8}, {2, 8}, {3, 8}};
  const topology_bound_deviation c[]{{1, 1}, {2, 1}};
  const topology_bound_column cols[]{{a, 3, 2}, {b, 3, 1}, {c, 2, 8}};
  const topology_bound_input input{cols, 3, 4};
  memory_budget memory{1 << 20};
  topology_structure_bank structure{memory};
  topology_weighted_bank empty{memory};
  for (size_t i = 0; i < 3; ++i) add_block(structure, i + 1, 1, 2, 1);
  hybrid_primitive terms[]{{hybrid_kind::bridge, 0}, {hybrid_kind::bridge, 1},
                           {hybrid_kind::bridge, 2}, {hybrid_kind::incidence, 1, 0, 6}};
  hybrid_label labels[]{{2, 0}, {0, 2}, {1, 1}, {0, 0}, {1, 0}, {2, 1}};
  hybrid_bank bank{memory};
  error err{};
  const auto build = [&](topology_bound_meter& work, memory_budget& limit) {
    err = {};
    return build_hybrid_rows(input, structure, empty, terms, 4, labels, 6, limit, work, bank, err);
  };
  topology_bound_meter measured{full};
  CHECK(build(measured, memory));
  CHECK(bank.sites == 3 && bank.columns == 9 && bank.base == 3 && bank.rows.size() == 4);
  for (size_t b = 0; b < 3; ++b) {
    const auto& row = bank.rows[b];
    CHECK(!row.rhs && row.divisor == 1 && row.count == 3);
    const auto* cells = bank.coefficients.data() + row.first;
    CHECK(cells[0].column == b && cells[0].value == 1);
    for (size_t j = 0; j < 2; ++j)
      CHECK(cells[j+1].column == 3 + 2*b + j && cells[j+1].value == -1);
  }
  CHECK(bank.rows[3].count == 6 && bank.rows[3].rhs == 1 && bank.rows[3].divisor == 1);
  const topology_weight_selection picks[]{{0,{1,1}}, {1,{1,1}}, {2,{1,1}}, {3,{1,1}}};
  hybrid_packing result{memory};
  topology_bound_meter work{full};
  CHECK(check_hybrid_packing(bank, {picks, 4}, memory, work, result, err));
  CHECK(result.lower == 4);
  for (size_t i = 0; i < bank.columns; ++i) CHECK(result.prices[i] == 0);

  topology_bound_meter stop{measured.used - 1};
  CHECK(!build(stop, memory) && stop.stop == topology_bound_stop::work_limit);
  CHECK(bank.rows.empty() && bank.coefficients.empty() && !bank.base);
  memory_budget tiny{1};
  CHECK(!build(work, tiny) && err.code == errc::resource_limit && bank.rows.empty());

  terms[3].index = 2;
  CHECK(!build(work, memory) && err.code == errc::malformed); // Duplicate tuple.
  terms[3].index = 1;
  terms[3].count = 5;
  CHECK(!build(work, memory) && err.code == errc::malformed); // Induced subset.
  terms[3].count = 6;
  labels[5].tip = 2;
  CHECK(!build(work, memory) && err.code == errc::malformed); // Non-representative.
  labels[5].tip = 0;
  CHECK(!build(work, memory) && err.code == errc::malformed); // Duplicate label.
  labels[5].tip = 5;
  CHECK(!build(work, memory) && err.code == errc::malformed);
  terms[3] = {hybrid_kind::weight, 0};
  CHECK(!build(work, memory) && err.code == errc::malformed); // Missing premise.
}

void reference_only() {
  // The last lane in a full-width block separates two named genotypes.
  // Only the UA represents its all-reference genotype. The other block
  // gives a four-cycle on the named tips and a pendant edge to the UA.
  const topology_bound_deviation all[]{{0,2}, {1,2}, {2,2}, {3,2}};
  const topology_bound_deviation high[]{{0,8}, {1,8}};
  const topology_bound_deviation low[]{{0,4}, {2,4}};
  topology_bound_column cols[33]{};
  for (size_t j = 0; j < 31; ++j) cols[j] = {all, 4, 1};
  cols[31] = {high, 2, 1};
  cols[32] = {low, 2, 1};
  memory_budget memory{1 << 20};
  topology_bound_meter work{full};
  topology_structure_bank structure{memory};
  add_block(structure, 1, 32, 3, 32);
  add_block(structure, 33, 1, 2, 1);
  topology_weighted_bank empty{memory};
  const hybrid_label labels[]{{0,4}, {0,0}, {0,2}, {1,0}, {1,1}};
  const hybrid_primitive term{hybrid_kind::incidence, 1, 0, 5};
  hybrid_bank bank{memory};
  error err{};
  CHECK(build_hybrid_rows({cols, 33, 4}, structure, empty, &term, 1, labels, 5,
                          memory, work, bank, err));
  CHECK(bank.base == 33 && bank.columns == 38 && bank.coefficients[0].column == 35);
}

void cube() {
  // All nonzero seven-bit words, with the fixed UA supplying zero.
  // The two projected blocks yield K(64,2), binary nullity 63. Its
  // 66 charged occurrence cells span two machine words.
  topology_bound_deviation deviations[7][64]{};
  topology_bound_column columns[7]{};
  for (unsigned j = 0; j < 7; ++j) {
    auto& col = columns[j];
    col.reference_mask = 1;
    col.deviations = deviations[j];
    for (unsigned x = 1; x < 128; ++x)
      if (x >> j & 1) deviations[j][col.size++] = {x - 1, 2};
  }
  topology_bound_input input{columns, 7, 127};
  memory_budget memory{1 << 20};
  topology_bound_meter work{full};
  topology_structure_bank structure{memory};
  add_block(structure, 1, 6, 64, 63);
  add_block(structure, 7, 1, 2, 1);
  // Synthetic checked premises for testing denominators and original
  // weight ordinals. The first, zero-excess ordinal must not be skipped.
  topology_weighted_bank weights{memory};
  error err{};
  CHECK(initialize_topology_weighted(input, weights, memory, work, err));
  const topology_weight_coordinate cells[]{{1,{2,4}}, {7,{3,9}}};
  CHECK(append_topology_weighted(weights, cells, 1, {0,1}, topology_weight_kind::projection,
                                  0, 0, 0, work, err));
  CHECK(append_topology_weighted(weights, cells, 2, {2,12}, topology_weight_kind::projection,
                                  0, 0, 0, work, err));
  CHECK(structure.clauses.push({topology_structure_rule::network_pair, 0, 1, 3, 2}, err));
  hybrid_label labels[66]{};
  for (size_t j = 0; j < 64; ++j) labels[j] = {0, j};
  labels[64] = {1, 0};
  labels[65] = {1, 63};
  hybrid_primitive terms[]{{hybrid_kind::weight, 1}, {hybrid_kind::clause, 0},
                           {hybrid_kind::bridge, 0}, {hybrid_kind::incidence, 63, 0, 66}};
  hybrid_bank bank{memory};
  const auto build = [&]() {
    err = {};
    return build_hybrid_rows(input, structure, weights, terms, 4, labels, 66, memory, work, bank, err);
  };
  CHECK(build());
  CHECK(bank.base == 7 && bank.columns == 73);
  const auto& w = bank.rows[0];
  CHECK(w.count == 2 && w.divisor == 6 && w.rhs == 1);
  CHECK(bank.coefficients[w.first].column == 0 && bank.coefficients[w.first].value == 3);
  CHECK(bank.coefficients[w.first+1].column == 6 && bank.coefficients[w.first+1].value == 2);
  const auto& c = bank.rows[1];
  CHECK(c.count == 7 && c.divisor == 6 && c.rhs == 6 + 2 * 57);
  for (size_t j = 0; j < 7; ++j) CHECK(bank.coefficients[c.first+j].value == (j == 6 ? 3 : 2));
  CHECK(bank.rows[2].count == 70 && bank.rows[2].rhs == 57 && bank.rows[2].divisor == 1);
  CHECK(bank.rows[3].count == 66 && bank.rows[3].rhs == 63 && bank.rows[3].divisor == 1);
  terms[3].index = 64;
  CHECK(!build() && err.code == errc::malformed);
  terms[3].index = 63;
  terms[3].first = 1;
  terms[3].count = 65;
  CHECK(!build() && err.code == errc::malformed);
  terms[3].index = 62;
  CHECK(build());
  weights.coordinates[1].factor = {1,UINT64_MAX};
  CHECK(!build() && err.code == errc::overflow && bank.rows.empty());
}
} // namespace

int main() {
  connector();
  operand_restore();
  parity();
  reference_only();
  cube();
}
