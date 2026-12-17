#include "../../src/topology_certify_guards.hpp"
#include <stdio.h>
#include <stdlib.h>

namespace {
using namespace matsen;
using namespace matsen::larch3::topology_receipt_detail;

void check(bool value, const char* text, int line) {
  if (value) return;
  fprintf(stderr, "production guards %d: %s\n", line, text);
  exit(1);
}
#define CHECK(x) check(bool(x), #x, __LINE__)

constexpr uint64_t full = 100'000'000;
template<size_t capacity = 16, size_t tips = 32>
struct trial {
  memory_budget memory{1 << 24};
  topology_bound_deviation cells[capacity][tips]{};
  topology_bound_column cols[capacity]{};
  double prices[capacity]{};
  topology_bound_input input{cols, 0, 0};
  wide_recipe batch{memory};
  guard_report report{};
  error err{};

  trial(size_t sites, size_t leaves) {
    input.sites = sites;
    input.leaves = leaves;
    for (size_t s = 0; s < sites; ++s) cols[s] = {cells[s], 0, 1};
  }

  void set(size_t site, size_t tip, uint8_t mask = 2) {
    cells[site][cols[site].size++] = {tip, mask};
  }

  bool run(topology_bound_meter& work, uint64_t cap = 32, const uint64_t* counts = nullptr,
           bool partial = false) {
    return discover_guards(input, prices, input.sites, 0, cap, memory, work, batch, report, err, counts, partial);
  }

  void replay() {
    topology_structure_bank structure{memory};
    topology_weighted_bank weights{memory};
    hybrid_bank bank{memory};
    topology_bound_meter work{full};
    CHECK(build_hybrid_rows(input, structure, weights, batch.primitives.data(), batch.primitives.size(),
                            batch.labels.data(), batch.labels.size(), memory, work, bank, err));
    CHECK(bank.rows.size() == report.offered);
    for (const auto& r : bank.rows) {
      double cost{};
      for (size_t j = 0; j < r.count; ++j) cost += prices[bank.coefficients[r.first + j].column];
      CHECK(cost < double(r.rhs) && r.divisor == 1);
    }
  }
};

void width() {
  // All 32 guards help. Keeping 31 gives exactly 31 units of excess.
  trial<33, 65> t{33, 65};
  for (size_t s = 0; s < 32; ++s) {
    t.set(s, 2 * s);
    t.set(s, 2 * s + 1);
  }
  for (size_t j = 0; j < 65; j += 2) t.set(32, j);
  t.prices[32] = 30.5;
  topology_bound_meter work{full};
  CHECK(t.run(work) && t.report.truncated == 1 && t.report.offered == 1);
  CHECK(t.batch.primitives[0].index == 31 && t.batch.primitives[0].count == 32);
  t.replay();
  t.prices[32] = 31;
  CHECK(t.run(work) && !t.report.offered);

  // A nested chain with three cells {00,11} and thirty full four-word
  // cells, plus a full root. Dropping the three cheapest edges keeps
  // 31 full cells. Their excess is 31*3 - 2 = 91, not the old 94.
  trial<35, 129> p{35, 129};
  for (size_t s = 0; s < 33; ++s)
    for (size_t j = s < 3 ? 2 * s : 6 + 4 * (s - 3); j < 126; ++j) p.set(s, j);
  for (size_t j = 0; j < 129; ++j) {
    const auto word = j < 6 ? (j % 2) * 3 : j < 126 ? (j - 6) % 4 : j - 125;
    if (word & 1) p.set(33, j);
    if (word & 2) p.set(34, j);
  }
  p.prices[33] = p.prices[34] = 40;
  CHECK(p.run(work) && p.report.truncated == 3 && p.report.offered == 1);
  CHECK(p.batch.primitives[0].index == 91 && p.batch.primitives[0].count == 32);
  CHECK(p.batch.labels[0].block == 4 && p.batch.labels[31].block == 35);
  p.replay();
}

void private_limit() {
  // Seventeen crossing pairs cause both labels and primitives to
  // reallocate on the last row. Interrupt each copy independently.
  trial<18, 19> t{18, 19};
  for (size_t s = 0; s < 18; ++s) {
    t.set(s, 0);
    t.set(s, s + 1);
  }
  topology_bound_meter work{full};
  CHECK(t.run(work) && t.report.offered == 17);
  t.replay();
  for (size_t i = 0; i < 2; ++i) {
    topology_bound_meter stop{work.used - 1 - i * 16};
    CHECK(!t.run(stop) && stop.stop == topology_bound_stop::work_limit && !t.report.offered);
    CHECK(t.batch.primitives.empty() && t.batch.labels.empty());
    topology_bound_meter lease{stop.limit};
    CHECK(t.run(lease, 32, nullptr, true) && lease.stop == topology_bound_stop::work_limit);
    CHECK(lease.used == work.used - 16 - i * 32);
    CHECK(t.report.offered == 16 && t.report.truncated == 1);
    CHECK(t.batch.primitives.size() == 16 && t.batch.labels.size() == 32);
    t.replay();
  }
}

void disjoint() {
  // Ten guard edges, each with a mixed pair of leaves. The remaining
  // named leaf and the reference give the eleventh mixed component.
  trial t{12, 21};
  for (size_t i = 0; i < 10; ++i) {
    t.set(i, 2 * i);
    t.set(i, 2 * i + 1);
  }
  for (size_t i = 0; i <= 20; i += 2) {
    t.set(10, i);
    t.set(11, i, 8);
  }
  t.prices[10] = 10;
  t.prices[11] = 9;
  topology_bound_meter work{full};
  CHECK(t.run(work));
  CHECK(t.report.guards == 10 && t.report.cores == 1 && t.report.offered == 1 && !t.report.truncated);
  const auto& row = t.batch.primitives[0];
  CHECK(row.index == 10 && row.count == 11 && t.batch.labels[10].block == 12);
  t.replay();
  topology_bound_meter short_run{work.used - 1};
  CHECK(!t.run(short_run) && short_run.stop == topology_bound_stop::work_limit);
  CHECK(!t.report.offered && t.batch.labels.empty() && t.batch.primitives.empty());
  t.prices[11] = 10;
  CHECK(t.run(work) && !t.report.offered);
  t.prices[11] = __builtin_nan("");
  CHECK(!t.run(work) && t.err.code == errc::malformed && !t.report.offered);
}

void nested() {
  // Check all guard choices on two nested levels against an independent
  // direct enumeration of distinct tuples. A cut may produce an empty
  // internal component when both children are also cut.
  for (unsigned seed = 0; seed < 10; ++seed) {
    trial t{8, 24};
    unsigned words[25]{};
    unsigned state = 101 + seed;
    for (size_t j = 0; j < 24; ++j) {
      t.set(j / 12, j);
      t.set(2 + j / 6, j);
      words[j] = (1U << (j / 12)) | (1U << (2 + j / 6));
      for (size_t s = 6; s < 8; ++s) {
        state = 1664525 * state + 1013904223;
        if (state >> 31) {
          t.set(s, j);
          words[j] |= 1U << s;
        }
      }
    }
    t.prices[6] = t.prices[7] = .25;
    topology_bound_meter work{full};
    CHECK(t.run(work) && !t.report.truncated && t.report.guards == 6 && t.report.cores == 3);
    t.replay();
    for (unsigned core = 1; core < 4; ++core) {
      int expected = 0;
      for (unsigned mask = 0; mask < 64; ++mask) {
        bool seen[256]{};
        const auto all = mask | (core << 6);
        int score = -1 - __builtin_popcount(all);
        for (auto v : words)
          if (!seen[v & all]) {
            ++score;
            seen[v & all] = true;
          }
        if (score > expected) expected = score;
      }
      int found{};
      for (const auto& p : t.batch.primitives) {
        unsigned mask{};
        for (size_t j = 0; j < p.count; ++j) mask |= 1U << (t.batch.labels[p.first + j].block - 1);
        if ((mask >> 6) == core) found = int(p.index);
      }
      CHECK(found == expected);
    }
  }
}

void priorities() {
  // One disjoint binary guard, then eleven distinct cores. Only cores
  // zero and five together are affordable and their separation in the
  // order puts them outside the four cyclic fallback offsets.
  trial t{12, 20};
  t.set(0, 0);
  t.set(0, 1);
  uint64_t counts[12]{};
  for (size_t j = 1; j < 12; ++j) {
    t.set(j, 2);
    t.set(j, j + 2);
    t.prices[j] = j == 1 || j == 6 ? .25 : 100.;
    counts[j] = 1;
  }
  topology_bound_meter ordinary{full}, neutral{full}, single{full}, both{full};
  CHECK(t.run(ordinary) && !t.report.offered && t.report.cores == 55);
  // A raw count of one already pays the binary singleton floor.
  CHECK(t.run(neutral, 32, counts) && !t.report.anchors && !t.report.offered);
  counts[1] = 2;
  CHECK(t.run(single, 32, counts) && t.report.anchors == 1 && t.report.priority_pairs == 10);
  CHECK(t.report.offered == 1 && t.batch.labels.size() == 2);
  CHECK(t.batch.labels[0].block == 2 && t.batch.labels[1].block == 7);
  t.replay();
  counts[6] = 2;
  CHECK(t.run(both, 32, counts) && t.report.anchors == 2 && t.report.priority_pairs == 19);
  CHECK(t.report.offered == 1 && t.report.cores == 30);
  t.replay();
  topology_bound_meter short_run{both.used - 1};
  CHECK(!t.run(short_run, 32, counts) && short_run.stop == topology_bound_stop::work_limit);
  CHECK(!t.report.offered && t.batch.primitives.empty() && t.batch.labels.empty());
  // Even arbitrary saturated advice can neither invent a debit nor
  // expand the preferred anchor budget beyond eight distinct patterns.
  for (auto& x : counts) x = UINT64_MAX;
  CHECK(t.run(both, 32, counts) && t.report.anchors == 8 && t.report.priority_pairs == 52);
  CHECK(t.report.offered == 1);
  t.replay();
  t.prices[1] = t.prices[6] = 1;
  CHECK(t.run(both, 32, counts) && !t.report.offered && t.report.cores <= 66);

  // A third core now crosses the guard. With just two slots, its
  // profitable extensions must leave room for the original pair.
  t.cols[3].size = 0;
  t.set(3, 0);
  t.set(3, 2);
  t.set(3, 5);
  t.prices[1] = t.prices[3] = t.prices[6] = .25;
  for (auto& x : counts) x = 1;
  counts[1] = counts[6] = 2;
  counts[3] = 3;
  CHECK(t.run(both, 2, counts) && t.report.offered == 2);
  const auto& pair = t.batch.primitives[1];
  CHECK(pair.count == 2 && t.batch.labels[pair.first].block == 2 &&
        t.batch.labels[pair.first + 1].block == 7);
  t.replay();
}

void crossing() {
  trial t{2, 3};
  t.set(0, 0);
  t.set(0, 1);
  t.set(1, 1);
  t.set(1, 2);
  topology_bound_meter work{full};
  CHECK(t.run(work, 1) && t.report.offered == 1 && t.batch.primitives[0].index == 1);
  t.replay();
}
} // namespace

int main() {
  disjoint();
  width();
  private_limit();
  nested();
  priorities();
  crossing();
}
