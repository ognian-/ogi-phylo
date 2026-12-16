#include "../../src/larch3_joint_temporal.hpp"

#include <stdio.h>
#include <stdlib.h>

namespace {
using namespace matsen;
using namespace matsen::larch3::temporal;

void check(bool pass, const char* text, int line) {
  if (pass) return;
  fprintf(stderr, "temporal at line %d: %s\n", line, text);
  exit(1);
}
#define CHECK(x) check(bool(x), #x, __LINE__)

constexpr node tree[]{{0,1},{3,2}};
constexpr uint64_t allowance = 1'000'000'000;

// Exhaust the 15^4 nonempty ordered mask quartets. A direct minimization
// over both endpoints gives a reference score independent of Fitch joins.
// Add one AB and three AC votes to force a unique profitable AC move.
unsigned brute(unsigned a, unsigned b, unsigned c, unsigned d) {
  unsigned cost = 6;
  for (unsigned i = 1; i < 16; i <<= 1)
    for (unsigned j = 1; j < 16; j <<= 1) {
      auto x = unsigned(!(a&i)) + !(b&i) + !(c&j) + !(d&j) + (i != j);
      if (x < cost) cost = x;
    }
  return cost;
}

void exhaustive() {
  error err{};
  memory_budget memory{2048*1024};
  bank b{memory};
  topology_bound_meter work{allowance};
  uint8_t masks[]{1,1,1,1,0, 2,2,2,2,0, 2,1,1,1,0, 1,2,2,2,0};
  quote q{};
  for (uint8_t a = 1; a < 16; ++a)
    for (uint8_t z = 1; z < 16; ++z)
      for (uint8_t c = 1; c < 16; ++c)
        for (uint8_t d = 1; d < 16; ++d) {
          masks[4] = d; masks[9] = a; masks[14] = z; masks[19] = c;
          CHECK(b.prepare(3,5,masks,work,err));
          CHECK(b.forecast(tree,true,q,work,err));
          CHECK(q.start == 7 + brute(a,z,c,d));
          CHECK(q.sixth == 5 + brute(a,c,z,d));
          CHECK(q.ties == 1 && q.edges == 1 && q.offers == 1);
          CHECK(q.sixth == q.terminal && q.low == q.high && q.terminal == q.sum);
        }
}

void escalation() {
  // 4 votes for AB, 5 for AC. Debit four is outside the first pass.
  uint8_t masks[4*129]{};
  for (auto& v : masks) v = 1;
  for (unsigned i = 120; i < 129; ++i) {
    masks[129+i] = 8;
    masks[(i < 124 ? 2 : 3)*129+i] = 8;
  }
  error err{};
  memory_budget memory{};
  bank b{memory};
  topology_bound_meter work{allowance};
  CHECK(b.prepare(3,129,masks,work,err));
  quote q{};
  CHECK(b.forecast(tree,false,q,work,err));
  CHECK(q.start == 14 && q.sixth == 14 && q.terminal == 14 && q.deep_gain == 1);
  CHECK(!q.ties && !q.offers && !q.reused && q.misses);
  CHECK(b.forecast(tree,true,q,work,err));
  CHECK(q.reused && !q.misses && q.hits == 2);
  CHECK(q.terminal == 13 && q.sixth == 14 && q.low == 13 && q.high == 13 && q.sum == 13);
  CHECK(b.forecast(tree,false,q,work,err));
  CHECK(q.terminal == 14 && !q.misses);
}

constexpr uint8_t masks[] = {
    4,1,4,2,2,4,8,2, 4,1,8,1,8,2,4,2, 8,8,8,2,8,2,8,2,
    8,8,4,1,8,2,4,1, 8,8,4,2,2,4,8,1,
};
constexpr node balanced[]{{0,1},{2,3},{4,5}};

void ordered() {
  error err{};
  memory_budget memory{};
  bank b{memory};
  topology_bound_meter work{allowance};
  quote a{}, z{}, again{};
  CHECK(b.prepare(4,8,masks,work,err));
  CHECK(b.forecast(balanced,false,a,work,err));
  CHECK(a.start == 14 && a.sixth == 13 && a.terminal == 13);
  CHECK(a.offers == 2 && a.ties == 2 && a.second_offers == 0);
  CHECK(a.low == 12 && a.high == 13 && a.sum == 25);
  // Same topology, different ordered carrier. The second release now
  // follows the other tied first move. Preserve both answers.
  const node reversed[]{{0,1},{2,3},{5,4}};
  CHECK(b.forecast(reversed,false,z,work,err));
  CHECK(z.start == 14 && z.sixth == 13 && z.terminal == 12);
  CHECK(z.low == a.low && z.high == a.high && z.sum == a.sum);
  CHECK(z.offers == 2 && z.ties == 2 && z.second_offers == 1);
  CHECK(z.hits && !z.reused);
  // Changing internal numbering alone cannot invalidate reuse.
  const node reordered[]{{2,3},{0,1},{5,4}};
  CHECK(b.forecast(reordered,true,again,work,err));
  CHECK(again.reused && again.hits == 3 && !again.misses && again.terminal == 13);
  CHECK(b.forecast(reversed,false,again,work,err));
  CHECK(again.reused && again.hits == 3 && !again.misses && again.terminal == 12);
}

void boundaries() {
  error err{};
  memory_budget memory{};
  bank b{memory};
  topology_bound_meter work{allowance};
  quote result{};
  CHECK(!b.forecast(balanced,false,result,work,err));
  CHECK(!b.prepare(4,0,masks,work,err));
  CHECK(!b.prepare(1,8,masks,work,err));
  CHECK(!b.prepare(4,8,nullptr,work,err));
  CHECK(b.prepare(4,8,masks,work,err));
  const node duplicate[]{{0,1},{0,3},{4,5}};
  const node late[]{{0,5},{1,2},{3,4}};
  const node alias[]{{0,1},{2,3},{4,4}};
  CHECK(!b.forecast(duplicate,false,result,work,err));
  CHECK(!b.forecast(late,false,result,work,err));
  CHECK(!b.forecast(alias,false,result,work,err));
  CHECK(!b.forecast(nullptr,false,result,work,err));
  CHECK(b.forecast(balanced,false,result,work,err));
  const uint8_t bad[]{0,2,4};
  CHECK(!b.prepare(2,1,bad,work,err));
  CHECK(!b.forecast(balanced,false,result,work,err) && !result.start);

  work = {allowance};
  CHECK(b.prepare(4,8,masks,work,err));
  CHECK(b.forecast(balanced,false,result,work,err));
  const auto full = work.used;
  for (uint64_t cap = 0; cap <= full; ++cap) {
    work = {cap};
    const bool ok = b.prepare(4,8,masks,work,err) && b.forecast(balanced,false,result,work,err);
    CHECK(ok == (cap == full) && work.used <= cap);
    if (!ok) {
      CHECK(work.stop == topology_bound_stop::work_limit && err.code == errc::resource_limit);
      topology_bound_meter fresh{allowance};
      if (b.forecast(balanced,false,result,fresh,err)) CHECK(result.terminal == 13);
    }
  }
  memory_budget tight{memory.peak()-1};
  bank small{tight};
  work = {allowance};
  CHECK(small.prepare(4,8,masks,work,err));
  CHECK(!small.forecast(balanced,false,result,work,err));
  CHECK(work.stop == topology_bound_stop::memory_limit && !result.terminal);
}

// Guard against recursion proportional to tree height.
void deep_tree() {
  constexpr unsigned n = 8192;
  static uint8_t data[n+1]{};
  static node chain[n-1]{};
  for (auto& mask : data) mask = 1;
  chain[0] = {0,1};
  for (unsigned i = 1; i < n-1; ++i) chain[i] = {n+i-1,i+1};
  error err{};
  memory_budget memory{};
  bank b{memory};
  topology_bound_meter work{allowance};
  quote q{};
  CHECK(b.prepare(n,1,data,work,err));
  CHECK(b.forecast(chain,true,q,work,err) && q.edges == n-2);
  CHECK(!q.terminal && !q.offers && !q.ties && !q.reused);
  CHECK(b.forecast(chain,true,q,work,err) && q.reused && !q.misses);
}

} // namespace

int main() {
  exhaustive();
  escalation();
  ordered();
  boundaries();
  deep_tree();
}
