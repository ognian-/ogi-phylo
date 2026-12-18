#include "../../src/topology_certify_plan.hpp"
#include "../../src/topology_certify_rotate.hpp"
#include "../../src/topology_certify_rotate_growth.hpp"
#include "../../src/topology_certify_wide_recipe.hpp"

#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>

namespace {
using namespace matsen;
using namespace matsen::larch3;
using namespace matsen::larch3::topology_receipt_detail;

void check(bool value, const char* text, int line) {
  if (value) return;
  fprintf(stderr, "rotation test %d: %s\n", line, text);
  exit(1);
}
#define CHECK(x) check(bool(x), #x, __LINE__)

constexpr uint64_t full = 100'000'000;
struct fixture {
  memory_budget memory{1 << 26};
  topology_bound_meter work{full};
  error err{};
  topology_bound_deviation dev[7][8]{};
  topology_bound_column cols[7]{};
  topology_bound_input input{cols, 7, 16};
  topology_structure_bank primary{memory}, donor{memory};
  hybrid_bank bank{memory};
  buffer<double> prices{memory, true};
  rotation_report report{};

  fixture() {
    // Three identical-column pairs plus a singleton. Crossing two pairs
    // exposes all four binary states on each exchanged block. Tip order
    // deliberately disagrees with sorted packed words.
    for (size_t j = 0; j < 7; ++j) {
      cols[j] = {dev[j], 0, 1};
      for (size_t t = 0; t < 16; ++t)
        if (((15 - t) >> (j / 2)) & 1) dev[j][cols[j].size++] = {t, 2};
    }
    const topology_projected_block blocks[]{{{1, 2}, 2}, {{3, 4}, 2}, {{5, 6}, 2}};
    topology_structure_proposals hints{};
    hints.blocks = blocks;
    hints.block_count = 3;
    hints.automatic = false;
    CHECK(build_topology_structure(input, hints, memory, work, primary, err));
    CHECK(primary.available && primary.blocks.size() == 4 && primary.intrinsic == 7);
    bank.sites = bank.columns = input.sites;
    for (const auto& r : primary.blocks) bank.columns += r.distinct;
    CHECK(prices.resize(bank.columns, err));
    prices[0] = prices[7] = 0.8;
    prices[5] = 0.5;
    work.used = 0;
  }

  bool rotate(size_t n = 1, uint64_t seed = 0) {
    err = {};
    return rotate_structure(input, primary, bank, prices, n, seed, memory, work, donor, report, err);
  }
};

bool file_write(void* context, ogi::string_view text) noexcept {
  const auto fd = *static_cast<const int*>(context);
  return ::write(fd, text.data(), text.size()) == ssize_t(text.size());
}

void checked_plan() {
  fixture f;
  CHECK(f.rotate());
  const auto& r = f.report;
  CHECK(r.disputed == 2 && r.peak_sites == 2);
  CHECK(r.rotated == 1 && r.changed == 2 && r.before == 7 && r.after == 9);
  CHECK(r.screened == 18 && r.scored == 12);
  CHECK(f.donor.available && f.primary.intrinsic == 7 && f.donor.intrinsic == 9);
  unsigned seen{}, changed{};
  for (size_t i = 0; i < f.primary.blocks.size(); ++i) {
    const auto& a = f.primary.blocks[i].block;
    const auto& b = f.donor.blocks[i].block;
    CHECK(a.count == b.count);
    for (size_t j = 0; j < b.count; ++j) {
      CHECK(b.sites[j] && b.sites[j] <= 7 && !(seen & (1u << b.sites[j])));
      seen |= 1u << b.sites[j];
      changed += a.sites[j] != b.sites[j];
    }
  }
  CHECK(changed == 2 && seen == 254);

  char path[] = "/tmp/larch3-rotate-XXXXXX";
  int fd = ::mkstemp(path);
  CHECK(fd >= 0);
  CHECK(write_rotation_plan({&fd, file_write}, f.donor, f.work, f.err));
  CHECK(!::close(fd));
  certification_plan p{f.memory};
  topology_certify_report report{};
  CHECK(read_certification_plan(path, 7, 16, f.memory, f.work, p, report, f.err));
  CHECK(!::unlink(path));
  CHECK(p.version == 2 && !p.discover && p.count_blocks.size() == 4 && report.plan_available);
  topology_structure_bank replay{f.memory};
  topology_structure_proposals hints{};
  hints.blocks = p.count_blocks.data();
  hints.block_count = p.count_blocks.size();
  hints.automatic = p.discover;
  hints.floor_goals = p.floors.data();
  hints.floor_count = p.floors.size();
  CHECK(build_topology_structure(f.input, hints, f.memory, f.work, replay, f.err));
  CHECK(replay.available && replay.intrinsic == r.after && replay.blocks.size() == f.donor.blocks.size());
  for (size_t i = 0; i < replay.blocks.size(); ++i) {
    const auto& a = replay.blocks[i];
    const auto& b = f.donor.blocks[i];
    CHECK(a.lower == b.lower && a.distinct == b.distinct && a.block.count == b.block.count);
    for (size_t j = 0; j < a.block.count; ++j) CHECK(a.block.sites[j] == b.block.sites[j]);
  }
}

void controls() {
  fixture f, g;
  CHECK(f.rotate(100, 8) && g.rotate(100, 8));
  CHECK(f.report.rotated == 2 && f.report.changed == 4 && f.work.used == g.work.used);
  for (size_t i = 0; i < f.donor.blocks.size(); ++i) {
    const auto& a = f.donor.blocks[i].block;
    const auto& b = g.donor.blocks[i].block;
    for (size_t j = 0; j < a.count; ++j) CHECK(a.sites[j] == b.sites[j]);
  }
  fixture stopped;
  stopped.work.limit = 1;
  CHECK(!stopped.rotate() && stopped.work.stop == topology_bound_stop::work_limit);
  CHECK(stopped.donor.blocks.empty() && !stopped.donor.available && stopped.primary.intrinsic == 7);
  topology_bound_meter tiny{1};
  int fd = -1;
  CHECK(!write_rotation_plan({&fd, file_write}, g.donor, tiny, g.err));
  CHECK(tiny.stop == topology_bound_stop::work_limit);
  CHECK(!write_rotation_plan({&fd, file_write}, g.donor, g.work, g.err) && g.err.code == errc::io);
  fixture invalid;
  CHECK(!invalid.rotate(0) && invalid.err.code == errc::malformed);
  --invalid.bank.columns;
  CHECK(!invalid.rotate() && invalid.err.code == errc::malformed);
  ++invalid.bank.columns;
  invalid.prices[0] = __builtin_nan("");
  CHECK(!invalid.rotate() && invalid.err.code == errc::malformed);
  invalid.prices[0] = 0;
  invalid.primary.blocks[0].block.sites[0] = 3;
  CHECK(!invalid.rotate() && invalid.err.code == errc::malformed);
}

struct paid_fixture : fixture {
  topology_weighted_bank weights{memory};
  wide_recipe rows{memory};

  explicit paid_fixture(bool crossed = false, size_t pairs = 3) {
    if (pairs < 3) {
      const topology_projected_block blocks[]{{{1, 2}, 2}, {{3, 4}, 2}};
      topology_structure_proposals p{};
      p.automatic = false;
      p.blocks = blocks;
      p.block_count = pairs;
      CHECK(build_topology_structure(input, p, memory, work, primary, err));
      CHECK(primary.intrinsic == 7 && !primary.clauses.empty());
    }
    if (crossed) {
      // Three disjoint pairs, each spanning two independent binary
      // coordinates. Every swap preserves or loses a block floor.
      input.sites = 6;
      const topology_projected_block blocks[]{{{1, 3}, 2}, {{2, 5}, 2}, {{4, 6}, 2}};
      topology_structure_proposals p{};
      p.automatic = false;
      p.blocks = blocks;
      p.block_count = 3;
      CHECK(build_topology_structure(input, p, memory, work, primary, err));
      CHECK(primary.intrinsic == 9);
    }
    CHECK(initialize_topology_weighted(input, weights, memory, work, err));
    for (size_t i = 0; i < primary.blocks.size(); ++i) {
      CHECK(rows.primitives.push({hybrid_kind::bridge, i}, err));
      CHECK(rows.selection.push({i, {1, 2}}, err));
      CHECK(rows.inputs.push({i, 1}, err));
    }
    CHECK(build_hybrid_rows(input, primary, weights, rows.primitives.data(), rows.primitives.size(),
                            nullptr, 0, memory, work, bank, err));
    CHECK(rows.cuts.push({0, rows.inputs.size(), 2}, err));
    CHECK(rows.selection.push({rows.primitives.size(), {1, 2}}, err));
    CHECK(append_hybrid_cut(bank, rows.inputs.data(), rows.inputs.size(), 2, memory, work, err));
    CHECK(prices.resize(bank.columns, err));
    for (auto& x : prices) x = 0;
  }

  bool choose(size_t n = 1, bool directional = false, bool portable = false) {
    err = {};
    work.used = 0;
    const rotation_costs costs{weights, rows, directional, portable};
    return rotate_structure(input, primary, bank, prices, n, 5, memory, work, donor, report, err, &costs);
  }
};

void selective() {
  paid_fixture fresh;
  CHECK(fresh.choose());
  const auto& r = fresh.report;
  CHECK(r.rotated == 1 && r.changed == 2 && fresh.donor.available);
  CHECK(r.before == 7 && r.after == 9 && r.split_ppm == 0 && r.evaluated == 4);
  CHECK(r.left && r.right && r.left != r.right);
  CHECK(r.lost_rows == 2 && r.lost_cuts == 1 && !r.lost_n && r.lost_d == 2);
  // Exhaustion on the last finalist must not publish the first.
  fresh.work.limit = fresh.work.used - 1;
  CHECK(!fresh.choose() && fresh.work.stop == topology_bound_stop::work_limit);
  CHECK(!fresh.donor.available && fresh.donor.blocks.empty());

  paid_fixture f{true};
  CHECK(f.choose());
  const auto& c = f.report;
  CHECK(!c.rotated && !c.changed && c.before == 9 && c.after == 9 && !f.donor.available);
  CHECK(c.scored == 12 && c.rejected_floor && c.evaluated == 4 && c.rejected_loss == 4);
  // Two unit bridges and ceil(3/2) at half mass, the cut counted
  // exactly once despite losing two prerequisites.
  CHECK(c.lost_rows == 2 && c.lost_cuts == 1 && c.lost_n == 4 && c.lost_d == 2);
  f.rows.selection.clear();
  CHECK(f.rows.selection.push({3, {1, 3}}, f.err));
  CHECK(f.choose() && !c.rotated && !c.lost_rows && c.lost_cuts == 1);
  CHECK(c.lost_n == 2 && c.lost_d == 3);
  // A protected bridge can be left alone. No charge, no split and
  // equal floors is a tie. A split can justify a neutral exchange.
  f.rows.selection[0] = {0, {1, 1}};
  CHECK(f.choose() && !c.rotated && !c.lost_n && !c.split_ppm);
  for (size_t i = f.bank.sites; i < f.bank.columns; ++i) f.prices[i] = 0.25;
  CHECK(f.choose() && c.rotated && !c.lost_rows && !c.lost_cuts && c.split_ppm);
  CHECK(f.donor.available && c.before == c.after);
  CHECK(c.left != 1 && c.left != 3 && c.right != 1 && c.right != 3);
  CHECK(!f.choose(2) && f.err.code == errc::malformed);
  f.rows.selection[0] = {3, {1, 1}};
  f.rows.inputs[0].row = 3;
  CHECK(!f.choose() && f.err.code == errc::malformed && !f.donor.available);
  f.rows.selection.clear();
  CHECK(!f.choose() && f.err.code == errc::malformed);

  // Two of the three singleton splits cross even with discovery off.
  // The chosen exchange of the other blocks retains their paid clause.
  paid_fixture crossing{false, 2};
  auto& terms = crossing.rows;
  terms.primitives.clear();
  terms.inputs.clear();
  terms.cuts.clear();
  terms.selection.clear();
  CHECK(terms.primitives.push({hybrid_kind::clause, 0}, crossing.err));
  CHECK(terms.selection.push({0, {1, 1}}, crossing.err));
  CHECK(build_hybrid_rows(crossing.input, crossing.primary, crossing.weights, terms.primitives.data(),
                          1, nullptr, 0, crossing.memory, crossing.work, crossing.bank, crossing.err));
  CHECK(crossing.choose() && crossing.report.rotated && !crossing.report.lost_rows);
  CHECK(!crossing.donor.clauses.empty() && crossing.report.after == 9);
  paid_fixture singletons{false, 0};
  CHECK(singletons.choose() && !singletons.donor.available);
  CHECK(!singletons.report.rotated && !singletons.report.evaluated && !singletons.report.left);
}

void scaled_payments() {
  paid_fixture f{true};
  auto& r = f.rows;
  r.primitives.clear();
  r.inputs.clear();
  r.cuts.clear();
  r.selection.clear();
  // Two equivalent bounds from the four combinations of binary alleles.
  // Only the unit-factor one admits the mapper's two-site connector
  // recovery. Both rows are paid at 1/3 mass. The other costs 1/6.
  for (uint64_t divisor = 1; divisor <= 2; ++divisor) {
    const topology_weight_coordinate cells[]{{1, {1, divisor}}, {3, {1, divisor}}};
    CHECK(append_topology_weighted(f.weights, cells, 2, {1, divisor}, topology_weight_kind::projection,
                                  0, 0, 0, f.work, f.err));
    CHECK(r.primitives.push({hybrid_kind::weight, divisor - 1}, f.err));
    CHECK(r.selection.push({divisor - 1, {1, 3}}, f.err));
  }
  CHECK(build_hybrid_rows(f.input, f.primary, f.weights, r.primitives.data(), 2,
                          nullptr, 0, f.memory, f.work, f.bank, f.err));
  CHECK(f.bank.rows[0].divisor == 1 && f.bank.rows[1].divisor == 2);
  CHECK(f.choose() && !f.report.rotated && f.report.lost_rows == 1);
  CHECK(f.report.lost_n == 1 && f.report.lost_d == 6);
}

void directional() {
  paid_fixture f;
  CHECK(f.choose(1, true));
  const auto& r = f.report;
  CHECK(r.rotated == 1 && r.return_hits && r.return_rows && r.return_pivots && !r.return_limited);
  CHECK(r.return_paid == 2 && r.return_n == 9 * r.return_d && r.return_work <= f.work.used);
  CHECK(r.directional_rows == 2 && !r.rescue_attempts && r.before == 7 && r.after == 9);
  wide_recipe portable{f.memory};
  const auto append = [&](const topology_structure_bank& donor) {
    return append_rotation_connectors(f.input, f.primary, donor, portable, f.memory, f.work, f.err);
  };
  CHECK(append(f.donor) && append(f.donor));
  CHECK(portable.primitives.size() == 2 && portable.labels.size() == 4);
  // Both projections are valid on the parent columns without using any
  // reassigned occurrence ordinals, and together attain the claimed total.
  hybrid_bank checked{f.memory};
  CHECK(build_hybrid_rows(f.input, f.primary, f.weights, portable.primitives.data(), 2,
                          portable.labels.data(), 4, f.memory, f.work, checked, f.err));
  const topology_weight_selection picks[]{{0, {1, 1}}, {1, {1, 1}}};
  hybrid_packing proof{f.memory};
  CHECK(check_hybrid_packing(checked, {picks, 2}, f.memory, f.work, proof, f.err));
  CHECK(proof.numerator * r.return_d == proof.denominator * r.return_n);
  CHECK(!append(f.primary) && f.err.code == errc::malformed && portable.primitives.size() == 2);
  f.err = {};
  portable = wide_recipe{f.memory};
  const auto before = f.work.used;
  CHECK(append(f.donor));
  const auto cost = f.work.used - before;
  portable = wide_recipe{f.memory};
  f.work.limit = f.work.used + cost - 1;
  CHECK(!append(f.donor) && f.work.stop == topology_bound_stop::work_limit);
  CHECK(portable.primitives.empty() && portable.labels.empty());

  paid_fixture veto{true};
  CHECK(veto.choose(1, true));
  const auto& v = veto.report;
  CHECK(v.rotated && v.return_hits && v.lost_n == 4 && v.lost_d == 2);
  CHECK(v.rescue_attempts == 2 && v.rescue_hits == 2 && !v.rescue_limited);
  CHECK(v.rescue_n == 9 * v.rescue_d && v.rescue_d && v.rescue_work);
  CHECK(v.return_work + v.rescue_work <= veto.work.used);
  // At equal charge require an actual paid substitute tight at the old
  // point. A rolled-out alternative that merely exists cannot qualify.
  veto.rows.selection.clear();
  for (size_t i = 0; i < 3; ++i) CHECK(veto.rows.selection.push({i, {1, 1}}, veto.err));
  CHECK(veto.choose(1, true) && !v.rotated && v.rejected_return && !v.return_ties);
  for (size_t i = 0; i < veto.input.sites; ++i) veto.prices[i] = 0.5;
  CHECK(veto.choose(1, true) && v.rotated && v.return_ties && !v.return_hits);
  CHECK(v.return_paid && v.rescue_hits && v.return_n == 9 * v.return_d);

  // A hard stop is distinct from an exhausted advisory slice.
  paid_fixture stopped;
  stopped.work.limit = 1;
  CHECK(!stopped.choose(1, true) && stopped.work.stop == topology_bound_stop::work_limit);
  CHECK(!stopped.donor.available);
}

void single_probe() {
  // The only safe exchange replaces A with the other copy of A in
  // block AB. Replacing B with A would decrease that block's floor.
  fixture f;
  f.input.sites = 3;
  const topology_projected_block block{{1, 3}, 2};
  topology_structure_proposals p{};
  p.blocks = &block;
  p.block_count = 1;
  p.automatic = false;
  CHECK(build_topology_structure(f.input, p, f.memory, f.work, f.primary, f.err));
  topology_weighted_bank weights{f.memory};
  CHECK(initialize_topology_weighted(f.input, weights, f.memory, f.work, f.err));
  wide_recipe rows{f.memory};
  CHECK(rows.primitives.push({hybrid_kind::bridge, 0}, f.err));
  CHECK(rows.selection.push({0, {1, 1}}, f.err));
  const auto rebuild = [&]() {
    CHECK(build_hybrid_rows(f.input, f.primary, weights, rows.primitives.data(), rows.primitives.size(),
                            rows.labels.data(), rows.labels.size(), f.memory, f.work, f.bank, f.err));
    CHECK(f.prices.resize(f.bank.columns, f.err));
    for (size_t j = 0; j < f.prices.size(); ++j) f.prices[j] = j < 3 ? 0.5 : 0;
  };
  rebuild();
  const rotation_costs costs{weights, rows, true};
  const auto choose = [&]() {
    f.work.used = 0;
    return rotate_structure(f.input, f.primary, f.bank, f.prices, 1, 5, f.memory, f.work,
                            f.donor, f.report, f.err, &costs);
  };
  const auto& r = f.report;
  CHECK(choose() && r.evaluated == 1 && r.rotated && r.return_ties == 1 && r.rescue_hits == 1);
  const auto outside = f.work.used - r.return_work - r.rescue_work;
  CHECK(8 * r.return_work <= f.work.limit - outside);
  CHECK(8 * r.rescue_work <= f.work.limit - outside - r.return_work);
  wide_recipe projections{f.memory};
  CHECK(append_rotation_connectors(f.input, f.primary, f.donor, projections, f.memory, f.work, f.err));
  f.work.limit = outside + 8;
  CHECK(choose() && r.return_limited == 1 && !r.rotated && !r.return_ties && !r.rescue_attempts);
  CHECK(f.work.stop == topology_bound_stop::none && f.err.code == errc::none);
  f.work.limit = full;
  // Once the parent already has the proposed site-only inequality, its
  // payment no longer represents a new way to earn the same charge.
  CHECK(rows.primitives.push(projections.primitives[0], f.err));
  rows.labels = static_cast<buffer<hybrid_label>&&>(projections.labels);
  rebuild();
  CHECK(choose() && !r.rotated && !r.return_rows && !r.return_paid && r.rejected_return == 1);
}

void larger_supports() {
  fixture f;
  // Four independent binary columns induce sixteen words. Each of the
  // two disjoint pair floors is three, but their union costs fifteen.
  const topology_projected_block old[]{{{1, 3}, 2}, {{5, 7}, 2}};
  const topology_projected_block fresh[]{{{1, 7}, 2}, {{5, 3}, 2}};
  topology_structure_proposals p{};
  p.automatic = false;
  p.blocks = old;
  p.block_count = 2;
  CHECK(build_topology_structure(f.input, p, f.memory, f.work, f.primary, f.err));
  p.blocks = fresh;
  CHECK(build_topology_structure(f.input, p, f.memory, f.work, f.donor, f.err));
  wide_recipe rows{f.memory};
  const auto append = [&](bool portable) {
    return append_rotation_connectors(f.input, f.primary, f.donor, rows, f.memory, f.work, f.err, portable);
  };
  CHECK(append(false) && rows.primitives.size() == 4);
  const auto initial = f.work.used;
  CHECK(append(true) && rows.primitives.size() == 5);
  const auto required = f.work.used - initial;
  CHECK(append(true) && rows.primitives.size() == 5);
  const auto& c = rows.primitives[4];
  CHECK(c.kind == hybrid_kind::connector && c.count == 4 && c.index == 11);
  for (size_t j = 0; j < c.count; ++j) CHECK(rows.labels[c.first + j].block == 1 + j * 2);
  topology_weighted_bank weights{f.memory};
  const topology_weight_selection pick{4, {1, 1}};
  for (auto* owner : {&f.primary, &f.donor}) {
    hybrid_bank bank{f.memory};
    hybrid_packing proof{f.memory};
    CHECK(build_hybrid_rows(f.input, *owner, weights, rows.primitives.data(), rows.primitives.size(),
                            rows.labels.data(), rows.labels.size(), f.memory, f.work, bank, f.err));
    CHECK(check_hybrid_packing(bank, {&pick, 1}, f.memory, f.work, proof, f.err));
    CHECK(proof.numerator == 18 * proof.denominator);
  }
  rows = wide_recipe{f.memory};
  CHECK(append(false));
  f.work.limit = f.work.used + required - 1;
  CHECK(!append(true) && f.work.stop == topology_bound_stop::work_limit);
  CHECK(rows.primitives.size() == 4 && rows.labels.size() == 8);

  paid_fixture priced{true};
  CHECK(!priced.choose(1, false, true) && priced.err.code == errc::malformed);
  CHECK(priced.choose(1, true, true));
  const auto& r = priced.report;
  CHECK(r.portable_tested && r.portable_work && r.portable_work <= r.return_work);
  CHECK(!r.portable_limited && r.rescue_attempts == r.evaluated);
}

void sparse_refinements() {
  // Compare the incremental split count with a complete census on
  // every subset. A class can lose its reference member when adding
  // a column, and several deviations may agree within one class.
  constexpr size_t n = 5, leaves = 21;
  memory_budget memory{1 << 20};
  topology_bound_meter work{full};
  error err{};
  topology_bound_column cols[n]{};
  topology_bound_deviation entries[n][leaves]{};
  uint64_t words[leaves + 1]{};
  uint32_t random{};
  for (size_t j = 0; j < n; ++j) {
    cols[j] = {entries[j], 0, 1};
    for (size_t k = 0; k < leaves; ++k) {
      random = random * 1664525 + 1013904223;
      const auto x = random >> 30;
      words[k] |= uint64_t(x) << (2 * j);
      if (x) entries[j][cols[j].size++] = {k, uint8_t(1u << x)};
    }
  }
  topology_bound_input input{cols, n, leaves};
  portable_growth growth{input, memory, work, err};
  auto count = [&](unsigned subset) {
    uint64_t mask{};
    for (size_t j = 0; j < n; ++j) if (subset & (1u << j)) mask |= 3u << (2 * j);
    size_t classes{};
    for (size_t i = 0; i <= leaves; ++i) {
      bool fresh = true;
      for (size_t k = 0; k < i; ++k) fresh &= ((words[i] ^ words[k]) & mask) != 0;
      classes += fresh;
    }
    return classes;
  };
  for (unsigned subset = 0; subset < (1u << n); ++subset) {
    CHECK(growth.reset());
    for (size_t j = 0; j < n; ++j)
      if (subset & (1u << j)) CHECK(growth.refine(j + 1));
    CHECK(growth.classes == count(subset));
    for (size_t j = 0; j < n; ++j) {
      size_t delta{};
      CHECK(growth.score(j + 1, delta));
      CHECK(growth.classes + delta == count(subset | (1u << j)));
    }
  }
}
} // namespace

int main() {
  checked_plan();
  controls();
  selective();
  scaled_payments();
  directional();
  single_probe();
  larger_supports();
  sparse_refinements();
}
