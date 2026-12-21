#include "../../src/topology_family_incoming.hpp"
#include "../../src/topology_family_junction.hpp"

#include <stdio.h>
#include <stdlib.h>

namespace {

using namespace matsen;
using namespace matsen::larch3::family_commands;

void check(bool value, const char* text, int line) {
  if (value) return;
  fprintf(stderr, "conditional responses %d: %s\n", line, text);
  exit(1);
}
#define CHECK(x) check(bool(x), #x, __LINE__)

struct fixture {
  options opts{};
  run job{opts};
  conditional_cache cache{job};
  conditional_cache::entry row{};
  size_t records{};

  static bool count(void* context, string_view bytes) noexcept {
    for (char c : bytes) *static_cast<size_t*>(context) += c == '\n';
    return true;
  }
  fixture() {
    cache.responses = true;
    cache.parents = cache.grammar = {&records, count, nullptr};
    row.box = 1;
  }
  void equal(natural n, uint64_t value) {
    natural expected{};
    int cmp{};
    CHECK(cache.math.literal(value, expected));
    CHECK(cache.math.compare(expected, n, cmp) && cmp == 0);
  }
};

// For AC with cost one, every parent loses to A or C, yet neither
// cheaper row dominates by itself. CT ties only under a T parent.
void parents() {
  fixture f;
  auto& cache = f.cache;
  cache.basis.sites = 1;
  natural one{};
  CHECK(cache.math.one(one));
  const uint64_t scores[]{0, 0, 1, 1, 2, 1};
  const uint8_t bases[]{1, 2, 3, 4, 5, 10};
  f.row.count = 6;
  CHECK(cache.math.literal(6, f.row.refinements));
  for (size_t i = 0; i < 6; ++i) {
    CHECK(cache.rows.push({scores[i], one}, f.job.err));
    CHECK(cache.states.push(bases[i], f.job.err));
  }
  comparison output{"1\t1\t0\t1\tattained\t-\t-\t-\t-\n"
                    "1\t2\t0\t1\tattained\t-\t-\t-\t-\n"
                    "1\t3\t1\t1\tcovered\t-\t-\t-\t-\n"
                    "1\t4\t1\t1\tattained\t-\t-\t-\t-\n"
                    "1\t5\t2\t1\tdominated\t1\t2\t1\t-\n"
                    "1\t6\t1\t1\tattained\t-\t-\t-\t1/8\n"};
  cache.parents = {&output, comparison::consume, nullptr};
  CHECK(parent_witnesses(cache, f.row));
  CHECK(output.expected.empty());
  CHECK(f.row.survivors == 4);
  f.equal(f.row.possible, 4);
}

// Enumerating all 15 rooted binary topologies for A,A,C,C gives five
// one-change trees. Banning AA leaves two and changes the AC optimum.
void quartet(bool ban) {
  fixture f;
  auto& cache = f.cache;
  const topology_bound_deviation devs[]{{2, 2}, {3, 2}};
  const topology_bound_column col{devs, 2, 1};
  cache.basis = {&col, 1, 4};
  const uint64_t forbidden = 3;
  CHECK(cache.math.literal(ban ? 12 : 15, f.row.refinements));
  uint64_t joins{};
  CHECK(incoming_profiles(cache, cache.basis, {}, {&forbidden, size_t(ban)}, f.row, joins));
  CHECK(f.row.count == (ban ? 2u : 3u));
  unsigned seen{};
  size_t last{};
  for (size_t i = 0; i < f.row.count; ++i) {
    const auto& p = cache.rows[i];
    const unsigned mask = cache.states[i];
    CHECK(mask > 0 && mask <= 3 && !(seen & (1u << mask)));
    seen |= 1u << mask;
    CHECK(p.node > last);
    last = p.node;
    CHECK(p.score == (ban && mask == 3 ? 2u : 1u));
    f.equal(p.ways, mask == 3 ? (ban ? 10 : 1) : 2);
  }
  CHECK(seen == (ban ? 10u : 14u));
  CHECK(f.records >= last + f.row.count);
}

// The unresolved 9-tip clade contributes 15!!, the 12-way root 21!!.
// The product exceeds the exact integer range of binary64.
void wide(bool capped) {
  fixture f;
  f.cache.basis = {nullptr, 0, 20};
  const uint64_t required = (1u << 9) - 1;
  constexpr uint64_t trees = 27'870'196'268'289'375;
  CHECK(f.cache.math.literal(trees, f.row.refinements));
  if (capped) f.job.work.limit = f.job.work.used + 100;
  uint64_t joins{};
  bool ok = incoming_profiles(f.cache, f.cache.basis, {&required, 1}, {}, f.row, joins);
  if (capped) {
    CHECK(!ok && f.job.work.stop == topology_bound_stop::work_limit);
    return;
  }
  CHECK(ok && f.row.count == 1 && f.row.survivors == 1);
  f.equal(f.row.possible, trees);
  CHECK(f.records > 512);
}

// Collapse AA and CC. Reroot at CC, leaving six children including
// the UA. There are 9!! contexts. Exactly 5!! * 3!! gather all four
// A children in a single clade, attaining one change. Banning one of
// the three C cherries removes 7!! contexts and 5!! optimal contexts.
void junction() {
  fixture f;
  const topology_bound_deviation devs[]{{2, 2}, {3, 2}, {4, 2}, {5, 2}};
  const topology_bound_column local{nullptr, 0, 1}, full{devs, 4, 1};
  f.cache.basis = {&full, 1, 8};
  CHECK(f.cache.math.one(f.row.refinements));
  uint64_t joins{};
  CHECK(incoming_profiles(f.cache, {&local, 1, 2}, {}, {}, f.row, joins));
  const uint64_t clades[]{3, 12};
  const symbolic_masks required{clades, 2};
  symbolic_result tree{f.job.memory};
  CHECK(symbolic(8, &required, 1, {}, f.cache.math, f.job.memory, f.job.work, tree, f.job.err));
  CHECK(tree.regions.size() == 3);
  const size_t region = tree.masks[0] == 3 ? 0 : 1;
  auto test = [&](uint64_t ban, bool restrict) {
    comparison output{restrict ? "1\t1\tc\t1\t1\t840\t0\t1\t30\t30\n"
                               : "1\t1\tc\t1\t1\t945\t0\t1\t45\t45\n"};
    size_t cut{};
    uint64_t all{}, kept{};
    CHECK(coupled_junction(f.cache, f.row, tree, region, {&ban, size_t(ban != 0)}, 1,
                           {&output, comparison::consume, nullptr}, cut, all, kept));
    CHECK(output.expected.empty() && cut == 1 - region);
    CHECK(all == (restrict ? 840u : 945u));
    CHECK(kept == (restrict ? 30u : 45u));
  };
  test(0, false);
  test(48, true);  // two non-cut C leaves
  test(28, true);  // includes the cut, requires complement after rerooting
  test(5, false);  // crossing the cut is impossible
  CHECK(f.cache.junction_memo.size() == 3);
}

}  // namespace

int main() {
  parents();
  quartet(false);
  quartet(true);
  wide(true);
  wide(false);
  junction();
}
