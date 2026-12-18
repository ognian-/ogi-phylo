#include "../../src/topology_certify_history.hpp"
#include "../../src/topology_certify_complete.hpp"
#include "../../src/topology_certify_dependencies.hpp"
#include "../../src/topology_certify_verify_internal.hpp"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

namespace {
using namespace matsen;
using namespace matsen::larch3::topology_receipt_detail;

void check(bool value, const char* text, int line) {
  if (value) return;
  fprintf(stderr, "refit history line %d: %s\n", line, text);
  exit(1);
}
#define CHECK(x) check(bool(x), #x, __LINE__)

constexpr uint64_t cap = 1'000'000;

// Synthetic local row catalogues. Each side spends half on the same
// rounded cut. Its bridge has signed occurrence coefficients.
struct fixture {
  memory_budget memory;
  verified_opening v{memory};
  hybrid_bank bank{memory};
  wide_recipe rows{memory};
  history_part part{v, rows, bank};
  error err{};
  explicit fixture(bool reverse = false) {
    auto& h = v.expected;
    h.sites = bank.sites = 2;
    h.base = bank.base = 2;
    h.leaves = 4;
    h.identity = true;
    bank.columns = 4;
    CHECK(v.receipt.push(reverse ? 'B' : 'A', err));
    topology_structure_block block{};
    block.block.count = 2;
    block.block.sites[0] = reverse ? 2 : 1;
    block.block.sites[1] = reverse ? 1 : 2;
    block.distinct = 2;
    CHECK(v.structure.blocks.push(block, err));
    CHECK(v.weights.rows.push({0, 2, {1, 1}}, err));
    CHECK(v.weights.coordinates.push({1}, err) && v.weights.coordinates.push({2}, err));
    CHECK(rows.primitives.push({hybrid_kind::bridge, 0}, err));
    CHECK(rows.primitives.push({hybrid_kind::diversity, 1, 0, 2}, err));
    CHECK(rows.labels.push({1, 1}, err) && rows.labels.push({2, 1}, err));
    CHECK(rows.cuts.push({0, 2, 2}, err));
    CHECK(rows.inputs.push({0, 1}, err) && rows.inputs.push({1, 1}, err));
    CHECK(rows.selection.push({2, {1, 2}}, err));
    CHECK(bank.rows.push({0, 4, 1}, err));
    CHECK(bank.rows.push({4, 2, 1}, err));
    CHECK(bank.rows.push({6, 2, 1}, err));
    for (size_t j = 0; j < 8; ++j)
      CHECK(bank.coefficients.push({j < 4 ? j : j % 2, j == 2 || j == 3 ? -1 : 1}, err));
  }

  void grow() {
    // A primitive insertion moves the old cut's flat index, but not g0.
    CHECK(rows.primitives.push({hybrid_kind::cycle, 1, 2, 1}, err));
    CHECK(rows.labels.push({0, 2}, err)); // w0 and transient projection p1
    CHECK(bank.rows.push(bank.rows[2], err));
    bank.rows[2] = {8, 2, 3};
    CHECK(bank.coefficients.push({0, 2}, err) && bank.coefficients.push({1, 2}, err));
    rows.selection[0].row = 3;
  }
};

struct prices {
  memory_budget memory;
  hybrid_repack opt{memory};
  completion_stats stats{};
  explicit prices(bool joint) {
    error err{};
    opt.available = true;
    auto& p = opt.packing;
    p.denominator = 2;
    p.numerator = joint ? 6 : 5;
    p.lower = 3;
    CHECK(opt.dual.resize(joint ? 6 : 4, err));
    CHECK(p.prices.resize(opt.dual.size() + (joint ? 2 : 1), err));
    p.prices[0] = p.prices[1] = joint ? 0 : 1;
    opt.dual[0] = .25;
    opt.dual[1] = .75;
    if (joint) opt.dual[4] = .5;
  }
};

void inspect(const history_report& report) {
  char text[8192]{};
  auto* f = fopen("HISTORY.tsv", "rb");
  CHECK(f);
  const auto n = fread(text, 1, sizeof(text), f);
  CHECK(n == report.bytes && n < sizeof(text) && !fclose(f));
  ogi::sha256_digest hash{};
  CHECK(ogi::sha256({reinterpret_cast<const uint8_t*>(text), n}, hash));
  char encoded[65]{};
  for (size_t j = 0; j < 32; ++j) snprintf(encoded + j * 2, 3, "%02x", hash.bytes[j]);
  CHECK(!strcmp(encoded, report.sha256));
  CHECK(strstr(text, "B\t1\t0\t2\t2\t1,2\n"));
  CHECK(strstr(text, "R\t-1\t0\tp0\t2\t0\t1\t1\t0:1,1:1,2:-1,3:-1\t-\t-\n"));
  CHECK(strstr(text, "R\t-1\t0\tg0\t14\t2\t1\t1\t0:1,1:1\tp0:1,p1:1\t-\n"));
  if (report.frames == 2) {
    CHECK(strstr(text, "R\t1\t0\tp2\t8\t1\t3\t1\t0:2,1:2\tw0:1,p1:1\t0:2\n"));
    CHECK(!strstr(text, "R\t1\t0\tg0"));
    CHECK(strstr(text, "M\t1\t0\tg0\t1\t2\n"));
    CHECK(strstr(text, "D\t0\t0\t0\t4598175219545276416\t0\n"));
    CHECK(strstr(text, "D\t0\t1\t2\t4602678819172646912\t0\n"));
    CHECK(!strstr(text, "D\t0\t1\t0\t"));
    CHECK(strstr(text, "E\t2\n"));
  } else {
    CHECK(strstr(text, "X\tp0\t-\nX\tp1\tp1\nX\tg0\t-\n"));
    CHECK(strstr(text, "E\t1\n"));
  }
}

void joint() {
  fixture a, b{true};
  prices p{true};
  error err{};
  memory_budget mem;
  topology_bound_meter work{cap};
  history_report result{};
  {
    refit_history history{mem};
    CHECK(history.start(".", "joint", a.part, &b.part, work, err));
    CHECK(history.record(a.part, &b.part, p.opt, p.stats, work, err));
    CHECK(access("HISTORY.tsv", F_OK));
    a.grow();
    CHECK(work.take(30));
    CHECK(history.record(a.part, &b.part, p.opt, p.stats, work, err));
    CHECK(history.finish(result, work, err));
    CHECK(result.frames == 2 && result.work + 30 == work.used);
    inspect(result);
  }
  CHECK(!mem.current());
  {
    refit_history history{mem};
    history_report dup{};
    CHECK(history.start(".", "joint", a.part, &b.part, work, err));
    CHECK(history.record(a.part, &b.part, p.opt, p.stats, work, err));
    CHECK(!history.finish(dup, work, err) && !dup.frames);
    inspect(result);
  }
  CHECK(!mem.current() && !unlink("HISTORY.tsv"));
}

void transfer() {
  fixture a, b{true};
  prices p{false};
  error err{};
  memory_budget mem;
  topology_bound_meter work{cap};
  dependency_transfer d{mem};
  CHECK(d.target_rows.resize(3, err) && d.donor_rows.resize(3, err));
  for (size_t j = 0; j < 3; ++j) {
    d.target_rows[j] = j;
    d.donor_rows[j] = j == 1 ? j : SIZE_MAX;
  }
  CHECK(d.rows.primitives.resize(2, err) && d.rows.cuts.resize(1, err));
  refit_history history{mem};
  CHECK(history.start(".", "transfer", a.part, &b.part, work, err));
  CHECK(history.transfer(d, work, err));
  CHECK(history.record(a.part, nullptr, p.opt, p.stats, work, err));
  history_report result{};
  CHECK(history.finish(result, work, err));
  CHECK(result.frames == 1 && result.work == work.used);
  inspect(result);
  CHECK(!unlink("HISTORY.tsv"));
}

void stops() {
  fixture a, b;
  prices p{false};
  ++b.v.expected.reference.bytes[0];
  for (int stop = 0; stop < 6; ++stop) {
    memory_budget mem{stop == 0 ? 1u : cap};
    topology_bound_meter work{stop == 1 ? 1u : cap};
    error err{};
    history_report result{};
    {
      refit_history history{mem};
      if (stop == 2) {
        CHECK(!history.start(".", "joint", a.part, &b.part, work, err));
      } else if (stop < 2) {
        CHECK(!history.start(".", "full", a.part, nullptr, work, err));
      } else {
        CHECK(history.start(".", "full", a.part, nullptr, work, err));
        if (stop == 3) {
          work.deadline_ns = 1;
          CHECK(!history.record(a.part, nullptr, p.opt, p.stats, work, err));
        } else if (stop == 4) {
          CHECK(history.record(a.part, nullptr, p.opt, p.stats, work, err));
          work.limit = work.used + 20;
        }
        CHECK(!history.finish(result, work, err));
      }
    }
    CHECK(!result.frames && !mem.current() && work.used <= work.limit && access("HISTORY.tsv", F_OK));
  }
}
} // namespace

int main() {
  char dir[] = "history-XXXXXX";
  CHECK(mkdtemp(dir) && !chdir(dir));
  joint();
  transfer();
  stops();
  CHECK(!chdir("..") && !rmdir(dir));
}
