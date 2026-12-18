#include "../../src/topology_certify_plan.hpp"
#include "../../src/topology_certify_rotate.hpp"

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
} // namespace

int main() {
  checked_plan();
  controls();
}
