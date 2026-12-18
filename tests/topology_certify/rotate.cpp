#include "../../src/topology_certify_plan.hpp"
#include "../../src/topology_certify_rotate.hpp"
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

  bool choose(size_t n = 1) {
    err = {};
    work.used = 0;
    const rotation_costs costs{weights, rows};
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
} // namespace

int main() {
  checked_plan();
  controls();
  selective();
  scaled_payments();
}
