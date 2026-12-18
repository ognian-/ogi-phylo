#include "../../src/topology_certify_dependencies.hpp"

#include <stdio.h>
#include <stdlib.h>

namespace {
using namespace matsen;
using namespace matsen::larch3::topology_receipt_detail;

void check(bool value, const char* text, int line) {
  if (value) return;
  fprintf(stderr, "dependency transfer %d: %s\n", line, text);
  exit(1);
}
#define CHECK(x) check(bool(x), #x, __LINE__)

constexpr uint64_t full = 100'000'000;
struct fixture {
  memory_budget memory{1 << 24};
  topology_bound_meter work{full};
  error err{};
  topology_bound_deviation deviations[5][8]{};
  topology_bound_column cols[5]{};
  topology_bound_input input{cols, 5, 16};
  topology_structure_bank a{memory}, b{memory};
  topology_weighted_bank wa{memory}, wb{memory};
  wide_recipe x{memory}, y{memory};
  dependency_transfer result{memory};
  buffer<hybrid_basis_index> binding{memory};

  void block(topology_structure_bank& bank, uint64_t u, uint64_t v, uint64_t n, uint64_t floor) {
    topology_structure_block p{};
    p.block.sites[0] = u;
    p.block.sites[1] = v;
    p.block.count = v ? 2 : 1;
    p.distinct = n;
    p.lower = floor;
    CHECK(bank.blocks.push(p, err));
    bank.intrinsic += floor;
    bank.available = true;
  }
  void weight(topology_weighted_bank& bank, uint64_t u, uint64_t v, uint64_t n, uint64_t d) {
    const topology_weight_coordinate cells[]{{u,{n,d}}, {v,{n,d}}};
    CHECK(append_topology_weighted(bank, cells, 2, {n,d}, topology_weight_kind::projection,
                                   0, 0, 0, work, err));
  }

  fixture() {
    // All four-bit strings. Sites 4 and 5 are identical patterns.
    // The target groups them. Neither donor singleton may alias that group.
    const size_t bits[]{0,2,1,3,3};
    for (size_t s = 0; s < 5; ++s) {
      size_t n{};
      for (size_t j = 0; j < 16; ++j)
        if ((j >> bits[s]) & 1) deviations[s][n++] = {j,2};
      cols[s] = {deviations[s], n, 1};
    }
    block(a,3,0,2,1);
    block(a,2,1,4,3);
    block(a,4,5,2,2);
    block(b,1,2,4,3);
    block(b,3,0,2,1);
    block(b,4,0,2,1);
    block(b,5,0,2,1);
    CHECK(initialize_topology_weighted(input, wa, memory, work, err));
    CHECK(initialize_topology_weighted(input, wb, memory, work, err));
    weight(wa,3,4,1,1);
    weight(wa,1,3,1,2);
    weight(wb,1,2,1,1); // No equal target weight. Reprice as a connector.
    weight(wb,3,4,1,1);
    weight(wb,1,3,2,4);
    weight(wb,1,3,1,3); // Same support, different factors and excess.
    CHECK(x.primitives.push({hybrid_kind::bridge,0}, err));
    CHECK(x.primitives.push({hybrid_kind::weight,0}, err));
    CHECK(x.cuts.push({0,1,2}, err) && x.inputs.push({1,1}, err));
    CHECK(x.selection.push({2,{1,1}}, err));
    CHECK(binding.push({0,0}, err) && binding.push({2,7}, err));
    const hybrid_primitive terms[]{
      {hybrid_kind::bridge,0}, {hybrid_kind::bridge,2},
      {hybrid_kind::incidence,3,0,6}, {hybrid_kind::incidence,1,6,4},
      {hybrid_kind::shape,4,10,6}, {hybrid_kind::weight,0}, {hybrid_kind::weight,1},
      {hybrid_kind::diversity,1,16,2}, {hybrid_kind::cycle,9,18,1},
      {hybrid_kind::weight,2}, {hybrid_kind::weight,3}};
    const hybrid_label labels[]{
      {0,0},{0,1},{0,4},{0,5},{1,0},{1,2}, // K(4,2) rank deficiency 3.
      {1,0},{1,2},{2,0},{2,8},
      {0,0},{0,1},{0,2},{0,3},{1,1},{3,1},
      {1,1},{2,1},{1,4+7}}; // Virtual operand relative to the DONOR weight bank.
    for (const auto& p : terms) CHECK(y.primitives.push(p, err));
    for (const auto& p : labels) CHECK(y.labels.push(p, err));
    const hybrid_multiplier inputs[]{{5,1},{2,1},{0,1},{4,1},{3,1},{1,1},{10,1},{4,1}};
    for (const auto& p : inputs) CHECK(y.inputs.push(p, err));
    CHECK(y.cuts.push({0,3,2}, err));
    CHECK(y.cuts.push({3,2,2}, err));
    CHECK(y.cuts.push({5,1,2}, err));
    CHECK(y.cuts.push({6,2,2}, err));
    CHECK(y.selection.push({5,{1,1}}, err)); // Do not add two independently checked slates.
  }

  bool run(uint64_t budget = full, bool shapes = false, memory_budget* storage = nullptr,
           bool deduplicate = false) {
    work = topology_bound_meter{budget};
    err = {};
    return transfer_dependencies(input, {a,wa,x}, {b,wb,y}, &binding, storage ? *storage : memory,
                                 work, result, err, shapes, deduplicate);
  }

  bool replay(hybrid_bank& bank) {
    const auto& r = result.rows;
    if (!build_hybrid_rows(input, a, wa, r.primitives.data(), r.primitives.size(), r.labels.data(),
                           r.labels.size(), memory, work, bank, err, nullptr, nullptr,
                           r.primitives.data(), r.primitives.size())) return false;
    for (const auto& c : r.cuts)
      if (!append_hybrid_cut(bank, r.inputs.data() + c.first, c.count, c.divisor, memory, work, err))
        return false;
    hybrid_packing price{memory};
    return check_hybrid_packing(bank, {r.selection.data(), r.selection.size()}, memory, work, price, err) &&
           price.lower == 6;
  }
};

void common() {
  fixture f;
  CHECK(f.run());
  const auto& r = f.result;
  CHECK(r.shared_blocks == 2 && r.blocks[0] == 1 && r.blocks[1] == 0);
  CHECK(r.blocks[2] == SIZE_MAX && r.blocks[3] == SIZE_MAX);
  CHECK(r.dropped_incidence == 1 && r.dropped_bridges == 1 && r.dropped_other == 1);
  CHECK(r.connectors == 1 && r.dropped_cuts == 3);
  const size_t ids[]{2,SIZE_MAX,3,SIZE_MAX,4,5,6,7,8,9,SIZE_MAX,11,SIZE_MAX,SIZE_MAX,SIZE_MAX};
  CHECK(r.donor_rows.size() == sizeof(ids)/sizeof(*ids));
  for (size_t i = 0; i < r.donor_rows.size(); ++i) CHECK(r.donor_rows[i] == ids[i]);
  CHECK(r.target_rows[0] == 0 && r.target_rows[1] == 1 && r.target_rows[2] == 10);
  const auto& rows = r.rows;
  CHECK(rows.primitives.size() == 10 && rows.cuts.size() == 2);
  CHECK(rows.primitives[2].index == 1);
  CHECK(rows.primitives[5].kind == hybrid_kind::connector && rows.primitives[5].index == 1);
  CHECK(rows.primitives[6].kind == hybrid_kind::weight && rows.primitives[6].index == 0);
  CHECK(rows.primitives[9].kind == hybrid_kind::weight && rows.primitives[9].index == 1);
  CHECK(rows.labels[0].block == 1 && rows.labels[2].tip == 4 && rows.labels[4].block == 0);
  const auto cycle = rows.labels[rows.primitives[8].first];
  CHECK(cycle.block == 0 && cycle.tip == 2+7);
  CHECK(rows.inputs.size() == 4 && rows.inputs[1].row == 5 && rows.inputs[2].row == 3 &&
        rows.inputs[3].row == 2);
  CHECK(rows.selection.size() == 1 && rows.selection[0].row == 10);
  CHECK(r.binding.size() == 2 && r.binding[0].row == 0 &&
        r.binding[1].row == 10 && r.binding[1].column == 7);
  hybrid_bank bank{f.memory};
  CHECK(f.replay(bank));
  CHECK(bank.rows[3].rhs == 3 && bank.rows[4].rhs == 1 && bank.rows[8].rhs == 11);
  CHECK(bank.rows[9].divisor == 2 && bank.rows[11].rhs == 3);
  CHECK(f.run(full, true));
  CHECK(r.rows.primitives.size() == 3 && r.donor_rows[4] == 2 && r.rows.cuts.size() == 1);
  CHECK(r.dropped_cuts == 4 && r.rows.selection[0].row == 3 && r.binding[1].row == 3);
  CHECK(f.replay(bank));
}

void clauses_and_missing_operands() {
  fixture f;
  // Synthetic checked clauses. A target premise in reversed block order
  // must also reverse the thresholds. A changed threshold is a different row.
  constexpr auto rule = topology_structure_rule::network_pair;
  CHECK(f.a.clauses.push({rule,0,1,1,2}, f.err));
  CHECK(f.a.clauses.push({rule,0,1,2,1}, f.err));
  CHECK(f.b.clauses.push({rule,0,1,1,2}, f.err));
  CHECK(f.b.clauses.push({rule,0,1,1,3}, f.err));
  CHECK(f.b.clauses.push({rule,0,3,1,2}, f.err));
  for (size_t j = 0; j < 3; ++j)
    CHECK(f.y.primitives.push({hybrid_kind::clause,j}, f.err));
  // Support (3,4) is still available as an ordinary weight. Its use as
  // a cycle operand requires a checked projection.
  f.wa.rows[0].kind = topology_weight_kind::intrinsic;
  CHECK(f.run());
  const auto& r = f.result;
  CHECK(r.donor_rows[8] == SIZE_MAX && r.donor_rows[6] != SIZE_MAX);
  CHECK(r.donor_rows[11] != SIZE_MAX && r.rows.primitives[r.donor_rows[11]].index == 1);
  CHECK(r.donor_rows[12] == SIZE_MAX && r.donor_rows[13] == SIZE_MAX);
  hybrid_bank bank{f.memory};
  CHECK(f.replay(bank));
}

void deduplicated() {
  fixture f;
  const auto& r = f.result;
  auto& y = f.y;
  // Match a permuted incidence term and shape, and retain two aliases
  // of a weight where combining their masses would reach the divisor.
  CHECK(y.primitives.push({hybrid_kind::incidence,3,y.labels.size(),6}, f.err));
  for (size_t j = 6; j; --j) CHECK(y.labels.push(y.labels[j-1], f.err));
  CHECK(y.primitives.push(y.primitives[6], f.err));
  CHECK(y.primitives.push(y.primitives[4], f.err));
  const hybrid_multiplier terms[]{{0,1},{2,1},{5,1}, {6,1}, {6,1},{12,1}, {0,1},{2,1},{5,2}};
  for (const auto& x : terms) CHECK(y.inputs.push(x, f.err));
  CHECK(y.cuts.push({8,3,2}, f.err));  // permuted donor cut
  CHECK(y.cuts.push({11,1,2}, f.err)); // target cut
  CHECK(y.cuts.push({12,2,2}, f.err)); // needs both aliases
  CHECK(y.cuts.push({14,3,3}, f.err)); // distinct divisor and multiplier
  CHECK(f.run());
  CHECK(!r.duplicate_primitives && !r.duplicate_cuts && !r.retained_aliases && !r.dedup_work);
  CHECK(r.rows.primitives.size() == 13 && r.rows.cuts.size() == 6);
  CHECK(f.run(full, false, nullptr, true));
  const auto needed = f.work.used;
  CHECK(r.dedup_work && r.dedup_work < needed);
  CHECK(r.duplicate_primitives == 3 && r.duplicate_cuts == 2 && r.retained_aliases == 1);
  CHECK(r.rows.primitives.size() == 10 && r.rows.cuts.size() == 4 && r.rows.inputs.size() == 9);
  CHECK(r.donor_rows[6] == 1 && r.donor_rows[12] != 1);
  CHECK(r.donor_rows[11] == r.donor_rows[2] && r.donor_rows[13] == r.donor_rows[4]);
  CHECK(r.donor_rows[18] == r.donor_rows[14] && r.donor_rows[19] == r.target_rows[2]);
  CHECK(r.donor_rows[21] != r.donor_rows[18]);
  CHECK(r.target_rows[2] == 10 && r.rows.selection[0].row == 10 && r.binding[1].row == 10);
  const auto cycle = r.rows.labels[r.rows.primitives[r.donor_rows[8]].first];
  CHECK(cycle.tip == f.wa.rows.size() + r.donor_rows[7]);
  hybrid_bank bank{f.memory};
  CHECK(f.replay(bank));
  // Reusing the same donor must leave all indices of the target fixed.
  dependency_transfer again{f.memory};
  CHECK(transfer_dependencies(f.input, {f.a,f.wa,r.rows}, {f.b,f.wb,y}, &r.binding, f.memory, f.work,
                              again, f.err, false, true));
  CHECK(again.duplicate_primitives == 11 && again.duplicate_cuts == 5 && !again.retained_aliases);
  for (size_t j = 0; j < again.target_rows.size(); ++j) CHECK(again.target_rows[j] == j);
  for (size_t j = 0; j < again.donor_rows.size(); ++j) CHECK(again.donor_rows[j] == r.donor_rows[j]);
  const auto* original = r.rows.primitives.data();
  CHECK(!f.run(needed-1, false, nullptr, true) && f.work.stop == topology_bound_stop::work_limit);
  memory_budget tiny{128};
  CHECK(!f.run(full, false, &tiny, true) && f.err.code == errc::resource_limit);
  y.inputs[8].row = 2;
  CHECK(!f.run(full, false, nullptr, true) && f.err.code == errc::malformed);
  y.inputs[8].row = 0;
  y.primitives[8].first = SIZE_MAX;
  CHECK(!f.run(full, false, nullptr, true) && f.err.code == errc::malformed);
  CHECK(original == r.rows.primitives.data());
  y.primitives[8].first = 18;
  CHECK(f.run(full, true, nullptr, true));
  CHECK(r.duplicate_primitives == 1 && !r.duplicate_cuts && !r.retained_aliases);
  CHECK(r.donor_rows[13] == r.donor_rows[4] && r.rows.primitives.size() == 3 && f.replay(bank));
}

void protected_operands() {
  fixture f;
  auto& y = f.y;
  // Both generated projections feed later cycles. Keep their virtual
  // operands distinct without consulting the target weight catalogue.
  CHECK(y.primitives.push(y.primitives[7], f.err));
  CHECK(y.primitives.push({hybrid_kind::cycle,9,y.labels.size(),1}, f.err));
  CHECK(y.labels.push({1,f.wb.rows.size() + 11}, f.err));
  // Deliberate hash collision after mapping. Row 1 with multiplier
  // 1000038 and row 2 with multiplier 1 must remain different cuts.
  CHECK(y.inputs.push({6,1000038}, f.err) && y.inputs.push({0,1}, f.err));
  CHECK(y.cuts.push({8,1,1000039}, f.err) && y.cuts.push({9,1,1000039}, f.err));
  CHECK(f.run(full, false, nullptr, true));
  const auto& r = f.result;
  CHECK(r.retained_aliases == 1 && r.donor_rows[11] != r.donor_rows[7]);
  CHECK(r.donor_rows[8] != r.donor_rows[12] && r.donor_rows[12] != SIZE_MAX);
  CHECK(r.donor_rows[6] == 1 && r.donor_rows[0] == 2);
  CHECK(!r.duplicate_cuts && r.donor_rows[17] != r.donor_rows[18]);
  hybrid_bank bank{f.memory};
  CHECK(f.replay(bank));
}

void rejection() {
  fixture f;
  CHECK(f.run());
  const auto required = f.work.used;
  const auto* original = f.result.rows.primitives.data();
  CHECK(!f.run(required-1) && f.work.stop == topology_bound_stop::work_limit);
  memory_budget tiny{1};
  CHECK(!f.run(full, false, &tiny) && f.err.code == errc::resource_limit);
  f.b.blocks[0].block.sites[0] = 2;
  CHECK(!f.run() && f.err.code == errc::malformed);
  f.b.blocks[0].block.sites[0] = 1;
  f.y.inputs[0].row = f.y.primitives.size();
  CHECK(!f.run() && f.err.code == errc::malformed);
  f.y.inputs[0].row = 5;
  f.y.labels[0].block = 4;
  CHECK(!f.run() && f.err.code == errc::malformed);
  CHECK(original == f.result.rows.primitives.data());
  // A non-first occurrence still has a legal tip ordinal. Only the target
  // row builder can accept the requested rank and occurrence assignment.
  f.y.labels[0] = {0,2};
  CHECK(f.run());
  hybrid_bank bank{f.memory};
  CHECK(!f.replay(bank) && f.err.code == errc::malformed);
  f.y.labels[0] = {0,0};
  f.y.primitives[2].index = 4;
  CHECK(f.run() && !f.replay(bank) && f.err.code == errc::malformed);
}

void warm() {
  memory_budget memory{1 << 20};
  topology_bound_meter work{full};
  error err{};
  hybrid_bank packed{memory}, expanded{memory};
  packed.sites = expanded.sites = 2;
  packed.columns = expanded.columns = 3;
  wide_recipe decoded{memory}, rows{memory};
  const auto add = [&](hybrid_bank& bank, hybrid_coefficient a, hybrid_coefficient b, uint64_t rhs,
                       uint64_t divisor) {
    CHECK(bank.rows.push({bank.coefficients.size(), 2, rhs, divisor}, err));
    CHECK(bank.coefficients.push(a, err) && bank.coefficients.push(b, err));
  };
  add(packed, {0,1}, {2,-1}, 0, 1);
  add(packed, {1,1}, {2,1}, 3, 2);
  add(packed, {1,1}, {2,1}, 3, 2);
  CHECK(decoded.selection.push({0,{1,1}}, err));
  CHECK(decoded.selection.push({1,{1,3}}, err));
  CHECK(decoded.selection.push({2,{2,3}}, err));
  // Same support with different sign, debit, divisor and association
  // between columns and values must all be ignored.
  add(expanded, {0,1}, {2,1}, 0, 1);
  add(expanded, {1,1}, {2,1}, 2, 2);
  add(expanded, {2,1}, {1,1}, 3, 2);
  add(expanded, {1,1}, {2,1}, 3, 1);
  add(expanded, {2,1}, {0,-1}, 0, 1);
  add(expanded, {2,-1}, {0,1}, 0, 1);
  const auto match = [&](uint64_t budget = full) {
    work = topology_bound_meter{budget};
    err = {};
    return restore_selection(packed, decoded, expanded, rows, memory, work, err);
  };
  CHECK(rows.selection.push({0,{1,2}}, err));
  CHECK(match() && rows.selection.empty()); // One copy too few.
  add(expanded, {1,1}, {2,1}, 3, 2);
  CHECK(match() && rows.selection.size() == 3);
  CHECK(rows.selection[0].row == 2 && rows.selection[0].weight.numerator == 1);
  CHECK(rows.selection[1].row == 5 && rows.selection[1].weight.denominator == 1);
  CHECK(rows.selection[2].row == 6 && rows.selection[2].weight.numerator == 2);
  CHECK(!match(work.used - 1) && work.stop == topology_bound_stop::work_limit);
  CHECK(rows.selection.size() == 3);
  hybrid_packing objective{memory};
  work = topology_bound_meter{full};
  CHECK(check_hybrid_packing(expanded, {rows.selection.data(), rows.selection.size()}, memory, work,
                             objective, err) && objective.lower == 2);
  expanded.coefficients[0].column = 2;
  CHECK(!match() && err.code == errc::malformed);
  expanded.coefficients[0].column = 0;
  expanded.rows[5].rhs = 1;
  CHECK(match() && rows.selection.empty());
  expanded.columns = 4;
  CHECK(!match() && err.code == errc::malformed);
  decoded.selection.clear();
  CHECK(match() && rows.selection.empty()); // v6 carries no slate.
}

} // namespace

int main() {
  common();
  deduplicated();
  protected_operands();
  clauses_and_missing_operands();
  rejection();
  warm();
}
