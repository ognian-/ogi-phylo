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

void materialize() {
  error err{};
  memory_budget memory{};
  bank b{memory};
  topology_bound_meter work{allowance};
  construction out{memory};
  CHECK(!b.construct(balanced,mode::ordered,false,out,work,err));
  CHECK(b.prepare(4,8,masks,work,err));
  const mode policies[]{mode::ordered,mode::lookahead,mode::wide};
  for (auto policy : policies) {
    CHECK(b.construct(balanced,policy,false,out,work,err));
    CHECK(out.start == 14 && out.first.size() == 3 && out.final.size() == 3);
    CHECK(out.count > 0 && out.count <= 2 && !out.escalated);
    CHECK(out.moves[0].gain == out.start-out.sixth);
    CHECK(out.moves[1].gain == out.sixth-out.terminal);
    if (policy != mode::wide) {
      CHECK(out.ties == 2 && out.offers == 2 && out.sixth == 13);
      CHECK(out.low == 12 && out.high == 13 && out.sum == 25);
      CHECK(out.selected == size_t(policy == mode::lookahead));
      CHECK(out.count == 1+out.selected && out.terminal == 13-out.selected);
    } else CHECK(out.terminal <= 12);
    quote price{};
    CHECK(b.forecast(out.first.data(),false,price,work,err) && price.start == out.sixth);
    CHECK(b.forecast(out.final.data(),false,price,work,err) && price.start == out.terminal);
  }
  CHECK(!b.construct(balanced,static_cast<mode>(99),false,out,work,err));
  CHECK(out.first.empty() && out.final.empty() && !out.count && !out.start);

  // One supported crossing, no debit. The paid policy requires an
  // existing supporting site, whereas the unrestricted NNI accepts it.
  constexpr uint8_t free[]{1,2,1,2};
  CHECK(b.prepare(3,1,free,work,err));
  CHECK(b.construct(tree,mode::ordered,true,out,work,err));
  CHECK(out.start == 2 && out.terminal == 2 && !out.count && !out.escalated);
  CHECK(b.construct(out.final.data(),mode::wide,false,out,work,err));
  CHECK(out.count == 1 && out.moves[0].debit == 0 && out.terminal == 1);
  CHECK(out.moves[0].parent == 4 && out.moves[0].stay == 1);
  CHECK(out.moves[0].swap == 0 && out.moves[0].sibling == 2);
  CHECK(out.first[0].left == 0 && out.first[0].right == 2);
  CHECK(out.first[1].left == 1 && out.first[1].right == 3);

  // A last-round fallback changes only the final tree.
  uint8_t pending[4*9]{};
  for (auto& mask : pending) mask = 1;
  for (unsigned i = 0; i < 9; ++i) {
    pending[9+i] = pending[(i<4 ? 18 : 27)+i] = 2;
  }
  CHECK(b.prepare(3,9,pending,work,err));
  CHECK(b.construct(tree,mode::lookahead,true,out,work,err));
  CHECK(out.count == 1 && out.escalated && out.terminal == 13 && out.sixth == 14);
  CHECK(out.first[0].right == 1 && out.final[0].right == 2);
  CHECK(out.moves[0].debit == 4 && out.moves[0].gain == 1);
  CHECK(b.construct(tree,mode::wide,false,out,work,err));
  CHECK(out.count == 1 && !out.escalated && out.sixth == 13);

  // A partial search may leave valid cached joins, never a partial tree.
  for (auto policy : policies) {
    work = {allowance};
    CHECK(b.prepare(4,8,masks,work,err));
    CHECK(b.construct(balanced,policy,false,out,work,err));
    const auto full = work.used;
    for (uint64_t cap = 0; cap <= full; ++cap) {
      work = {cap};
      if (!b.prepare(4,8,masks,work,err)) continue;
      const auto ok = b.construct(balanced,policy,false,out,work,err);
      CHECK(ok == (cap == full));
      if (!ok) {
        CHECK(work.stop == topology_bound_stop::work_limit);
        CHECK(out.first.empty() && out.final.empty() && !out.count && !out.start);
        topology_bound_meter again{allowance};
        CHECK(b.construct(balanced,policy,false,out,again,err) && out.terminal <= (policy == mode::ordered ? 13u : 12u));
      }
    }
  }
  memory_budget tiny{1};
  construction denied{tiny};
  work = {allowance};
  CHECK(!b.construct(balanced,mode::wide,false,denied,work,err));
  CHECK(work.stop == topology_bound_stop::memory_limit && !denied.count && !tiny.current());
}

void band() {
  // Seven strict NNIs, three in the gain band. Only a gain-one start
  // followed by a newly available gain-six reply reaches 71.
  constexpr node shape[]{{6,3},{4,7},{0,5},{9,2},{8,10},{11,1}};
  constexpr char rows[] =
      "CACCACAAACACCCCCAAACCAAACCCACCA"
      "CAACAACCACCCCCAAACCCCCACACCACCA"
      "ACACACCACCCCAACCCAACCCAAACAAACC"
      "AAAAAACAAACACCCCCACACCCCACCCACA"
      "ACCCCCCACACCCCAACCCCAAAACACCCCA"
      "CCCCAAACAAACAACAAAACCAAAACCACAC"
      "CAAAAAACCACCCCCCCCCCAACCCCAAAAA"
      "ACAACCACCAAAACCCAACACCAAAAACAAA";
  static_assert(sizeof(rows) == 8*31+1);
  uint8_t input[8*31]{};
  for (size_t i = 0; i < sizeof(input); ++i) input[i] = rows[i] == 'A' ? 1 : 2;
  memory_budget memory{};
  bank b{memory};
  construction out{memory};
  error err{};
  constexpr mode policies[]{mode::band_only,mode::band_direct,mode::band_uniform,mode::band,mode::wide};
  for (auto policy : policies) {
    topology_bound_meter work{allowance};
    CHECK(b.prepare(7,31,input,work,err));
    CHECK(b.construct(shape,policy,false,out,work,err));
    CHECK(out.start == 78 && out.count == 2 && out.offers == 7 && out.ties == 1);
    CHECK(out.scans == (policy == mode::wide ? 7u : policy == mode::band_only ? 3u : 5u));
    CHECK(out.reserved == (out.scans == 5 ? 2u : 0u));
    CHECK(out.local_checks == (policy == mode::band ? 9u : 0u));
    if (policy == mode::band || policy == mode::wide) {
      CHECK(out.sixth == 77 && out.terminal == 71 && out.selected == 3);
      if (policy == mode::band) CHECK(out.reserve_indices[0] == 3 && out.sum == 363);
    } else CHECK(out.sixth == 73 && out.terminal == 72 && out.selected == 1);
  }
  // A partial reserve calculation grants no selection. Retrying with a
  // partially populated bank must recover the same path.
  for (uint64_t cap = 300; cap < 800; cap += 13) {
    topology_bound_meter work{cap};
    CHECK(b.prepare(7,31,input,work,err));
    if (b.construct(shape,mode::band,false,out,work,err)) continue;
    CHECK(work.stop == topology_bound_stop::work_limit && out.first.empty() && !out.reserved);
    topology_bound_meter again{allowance};
    CHECK(b.construct(shape,mode::band,false,out,again,err));
    CHECK(out.sixth == 77 && out.terminal == 71 && out.selected == 3);
  }
}

void propagation() {
  // Reduced historical miss. Both policies take three reply scans.
  // The farther message exposes a gain-six reply instead of gain five.
  constexpr node shape[]{{1,7},{4,0},{10,11},{5,2},{13,8},{9,3},{14,15},{6,16},{12,17}};
  constexpr char rows[] =
      "GCCGTGATATTTATGTAGGTGAT"
      "TCCTCTCTACTGATGCAGTCGCT"
      "TCCGTTAGCTTGGGTTGTGTTAT"
      "GGTTCGAGCTCGGGGTGGTCGAC"
      "GCTTTGATACTTATGCAGTTGAT"
      "TGCTTTCTACCGGTTCGTTTTCC"
      "TGTGCTAGCCCGGGTCGTGCTAC"
      "GGTGCGCGCTTTGGGTGGGCGCT"
      "GCCGCGCGCTCGAGGTAGGCGCC"
      "TGTTCTAGACCTAGTCATTCTAC"
      "GCCTTGATACCGATTCATTTTAC";
  static_assert(sizeof(rows) == 11*23+1);
  uint8_t input[11*23]{};
  for (size_t i=0; i<sizeof(input); ++i) {
    const auto c=rows[i];
    input[i]=c=='A' ? 1 : c=='C' ? 2 : c=='G' ? 4 : 8;
  }
  memory_budget memory{};
  bank b{memory};
  construction out{memory};
  error err{};
  topology_bound_meter work{allowance};
  CHECK(b.prepare(10,23,input,work,err));
  CHECK(b.construct(shape,mode::band,false,out,work,err));
  CHECK(out.start==82 && out.scans==3 && !out.far_checks && out.terminal==76);
  CHECK(b.construct(shape,mode::propagate,false,out,work,err));
  CHECK(out.scans==3 && out.reserved==2 && out.selected==4);
  CHECK(out.local_checks==24 && out.far_checks==11);
  CHECK(out.sixth==81 && out.terminal==75 && out.moves[1].gain==6);
  CHECK(b.construct(shape,mode::wide,false,out,work,err));
  CHECK(out.terminal==75 && out.scans==7 && out.selected==4);
  for (uint64_t cap=420; cap<1900; cap+=23) {
    work={cap};
    CHECK(b.prepare(10,23,input,work,err));
    if (b.construct(shape,mode::propagate,false,out,work,err)) continue;
    CHECK(work.stop==topology_bound_stop::work_limit && out.final.empty() && !out.far_checks);
    topology_bound_meter retry{allowance};
    CHECK(b.construct(shape,mode::propagate,false,out,retry,err));
    CHECK(out.terminal==75 && out.selected==4 && out.far_checks==11);
  }
}
} // namespace

int main() {
  exhaustive();
  escalation();
  ordered();
  boundaries();
  deep_tree();
  materialize();
  band();
  propagation();
}
