#include "../../src/larch3_joint_five.hpp"

#include <stdio.h>
#include <stdlib.h>

namespace {
using namespace matsen;
using namespace matsen::larch3;

void check(bool pass, const char* text, int line) {
  if (pass) return;
  fprintf(stderr, "five at line %d: %s\n", line, text);
  exit(1);
}
#define CHECK(x) check(bool(x), #x, __LINE__)

constexpr uint64_t allowance = 1'000'000'000;
constexpr five::mode modes[]{five::mode::direct, five::mode::resolve, five::mode::ordinary};

// Independent Sankoff table with the reference attached above the root.
unsigned score(unsigned tips, unsigned sites, const uint8_t* masks, const five::node* rows,
               unsigned n) {
  unsigned answer{};
  for (unsigned j = 0; j < sites; ++j) {
    unsigned table[16][4]{};
    for (unsigned i = 0; i < tips; ++i)
      for (unsigned s = 0; s < 4; ++s)
        table[i][s] = (masks[(i+1)*sites+j] & (1u<<s)) ? 0 : 100;
    for (unsigned i = tips; i < n; ++i) {
      auto r = rows[i-tips];
      const unsigned children[]{r.left,r.right,r.third};
      for (auto child : children) {
        if (child == UINT32_MAX) continue;
        CHECK(child < i);
        for (unsigned s = 0; s < 4; ++s) {
          unsigned best = 100;
          for (unsigned z = 0; z < 4; ++z) {
            unsigned v = table[child][z] + (s != z);
            if (v < best) best = v;
          }
          table[i][s] += best;
        }
      }
    }
    unsigned price = 100;
    for (unsigned s = 0; s < 4; ++s) {
      unsigned v = table[n-1][s] + !(masks[j] & (1u<<s));
      if (v < price) price = v;
    }
    answer += price;
  }
  return answer;
}

// Enumerate *all* binary trees. A tree is in the one-edge search if it
// preserves every original clade except at most one. Ordering joins by
// increasing tip bitset gives one enumeration per topology.
struct oracle {
  unsigned tips, sites;
  const uint8_t* masks;
  unsigned old[16]{}, clade[16]{};
  five::node tree[8]{};
  unsigned best{UINT32_MAX}, ties{}, count{};

  void enumerate(unsigned i, unsigned forest) {
    if (i == 2*tips-1) {
      unsigned absent{};
      for (unsigned z = tips; z < 2*tips-2; ++z) {
        bool seen{};
        for (unsigned k = tips; k < i; ++k) seen |= clade[k] == old[z];
        absent += !seen;
      }
      if (absent > 1) return;
      ++count;
      unsigned v = score(tips,sites,masks,tree,i);
      if (v < best) { best = v; ties = 0; }
      ties += v == best;
      return;
    }
    for (unsigned a = 0; a < i; ++a) if (forest & (1u<<a))
      for (unsigned b = a+1; b < i; ++b) if (forest & (1u<<b)) {
        clade[i] = clade[a] | clade[b];
        if (i > tips && clade[i] <= clade[i-1]) continue;
        tree[i-tips] = {a,b};
        enumerate(i+1,forest ^ (1u<<a) ^ (1u<<b) ^ (1u<<i));
      }
  }

  void run(const five::node* input) {
    for (unsigned i = 0; i < tips; ++i) clade[i] = old[i] = 1u<<i;
    for (unsigned i = tips; i < 2*tips-2; ++i) {
      auto r = input[i-tips];
      old[i] = old[r.left] | old[r.right];
      if (r.third != UINT32_MAX) old[i] |= old[r.third];
    }
    enumerate(tips,(1u<<tips)-1);
    CHECK(count && ties);
  }
};

void compare(unsigned tips, unsigned sites, const uint8_t* masks, const five::node* input) {
  oracle oracle{tips,sites,masks};
  oracle.run(input);
  const unsigned start = score(tips,sites,masks,input,2*tips-2);
  uint64_t previous{};
  for (auto policy : modes) {
    temporal::node output[8]{};
    memory_budget memory{};
    topology_bound_meter work{allowance};
    error err{};
    five::report r{};
    CHECK(five::construct(tips,sites,masks,input,policy,output,r,memory,work,err));
    CHECK(!memory.current() && work.used && err.code == errc::none);
    CHECK(r.start == start && r.total <= start && r.available == (r.total < start));
    CHECK(r.ties && r.ties <= r.candidates);
    CHECK(r.total >= previous);
    previous = r.total;
    if (policy == five::mode::direct) {
      CHECK(r.total == oracle.best);
      CHECK(r.ties == oracle.ties && r.candidates == oracle.count);
    }
    five::node binary[8]{};
    unsigned degree[16]{};
    for (unsigned i = 0; i < tips-1; ++i) {
      CHECK(output[i].left < tips+i && output[i].right < tips+i);
      binary[i] = {output[i].left,output[i].right};
      CHECK(!degree[output[i].left]++ && !degree[output[i].right]++);
    }
    CHECK(score(tips,sites,masks,binary,2*tips-1) == r.total);
  }
}

void sample(unsigned tips, const five::node* rows) {
  uint32_t seed = 91;
  uint8_t masks[8*129]{};
  for (unsigned trial = 0; trial < 16; ++trial) {
    const unsigned sizes[]{1,63,64,65,129};
    unsigned sites = sizes[trial%5];
    for (auto& mask : masks) {
      seed = seed*1664525u+1013904223u;
      mask = !trial ? 15 : trial%2 ? 1u<<(seed>>30) : (seed>>16)%15 + 1;
    }
    compare(tips,sites,masks,rows);
  }
}

constexpr five::node four[]{{0,1,2},{4,3}};

void crossings() {
  // All ways the reference can lie on the middle arm or an end arm.
  // Sankoff each of the two opposite resolutions and compare both the
  // winner and its actual emitted topology.
  const temporal::node source[][3]{
    {{0,1},{2,3},{4,5}}, {{0,1},{4,2},{5,3}}, {{1,0},{2,4},{3,5}}};
  const five::node options[][3]{
    {{0,2},{1,3},{4,5}}, {{0,3},{1,2},{4,5}},
    {{0,3},{4,2},{5,1}}, {{1,3},{4,2},{5,0}}};
  uint8_t masks[5*65]{};
  temporal::node dest[3]{};
  memory_budget memory{};
  topology_bound_meter work{allowance};
  error err{};
  five::report r{};
  uint32_t seed = 197;
  bool improved{}, worse{};
  for (unsigned trial = 0; trial < 32; ++trial) {
    for (auto& m : masks) {
      seed = seed*1664525u+1013904223u;
      m = !trial ? 1 : trial%2 ? 1u<<(seed>>30) : (seed>>16)%15 + 1;
    }
    for (unsigned i = 0; i < 3; ++i) {
      CHECK(five::cross(4,65,masks,source[i],dest,r,memory,work,err));
      five::node original[3]{}, result[3]{};
      for (unsigned j = 0; j < 3; ++j) {
        original[j] = {source[i][j].left,source[i][j].right};
        result[j] = {dest[j].left,dest[j].right};
      }
      const auto a = score(4,65,masks,options[i ? 2 : 0],7);
      const auto b = score(4,65,masks,options[i ? 3 : 1],7);
      CHECK(r.start == score(4,65,masks,original,7) && r.start == r.intermediate);
      CHECK(r.total == (a < b ? a : b) && r.total == score(4,65,masks,result,7));
      CHECK(r.candidates == 2 && r.ties == 1u+(a==b));
      CHECK(r.available == (r.total < r.start) && !memory.current());
      improved |= r.available;
      worse |= r.total > r.start;
    }
  }
  CHECK(improved && worse);
  const temporal::node small[]{{0,1},{3,2}}, bad[]{{0,1},{1,2}};
  CHECK(five::cross(3,65,masks,small,dest,r,memory,work,err));
  CHECK(!r.ties && !r.candidates && r.total == r.start && !r.available);
  CHECK(!five::cross(3,65,masks,bad,dest,r,memory,work,err));
  CHECK(!five::cross(3,65,masks,nullptr,dest,r,memory,work,err));
  work = {allowance};
  CHECK(five::cross(4,65,masks,source[0],dest,r,memory,work,err));
  work = {work.used-1};
  CHECK(!five::cross(4,65,masks,source[0],dest,r,memory,work,err));
  CHECK(work.stop == topology_bound_stop::work_limit && !r.candidates && !memory.current());
  memory_budget tight{memory.peak()-1};
  work = {allowance};
  CHECK(!five::cross(4,65,masks,source[0],dest,r,tight,work,err));
  CHECK(work.stop == topology_bound_stop::memory_limit && !r.candidates && !tight.current());
}

void bounds() {
  const uint8_t masks[]{1,2,2,4,4};
  error err{};
  temporal::node out[3]{};
  memory_budget memory{};
  topology_bound_meter work{allowance};
  five::report r{};
  const five::node duplicate[]{{0,1,2},{4,2}}, forward[]{{0,1,4},{2,3}},
                   extra[]{{0,1,2},{4,3,2}}, missing[]{{0,1},{4,3}};
  const five::node* invalid[]{duplicate,forward,extra,missing};
  for (const auto* v : invalid) {
    CHECK(!five::construct(4,1,masks,v,modes[0],out,r,memory,work,err));
    CHECK(err.code == errc::malformed && !r.candidates && !memory.current());
  }
  uint8_t bad[]{0,2,2,4,4};
  CHECK(!five::construct(4,1,bad,four,modes[0],out,r,memory,work,err));
  bad[0] = 16;
  CHECK(!five::construct(4,1,bad,four,modes[0],out,r,memory,work,err));
  CHECK(!five::construct(4,0,masks,four,modes[0],out,r,memory,work,err));
  CHECK(!five::construct(4,1,masks,four,modes[0],nullptr,r,memory,work,err));
  CHECK(!five::construct(4,1,masks,nullptr,modes[0],out,r,memory,work,err));
  for (auto mode : modes) {
    memory_budget heap{};
    work = {allowance};
    CHECK(five::construct(4,1,masks,four,mode,out,r,heap,work,err));
    const auto full = work.used;
    CHECK(full && heap.peak());
    for (auto cap = full-1; cap <= full; ++cap) {
      work = {cap};
      CHECK(five::construct(4,1,masks,four,mode,out,r,heap,work,err) == (cap == full));
      CHECK(!heap.current() && work.used <= cap);
      if (cap < full)
        CHECK(work.stop == topology_bound_stop::work_limit && !r.candidates && !r.available);
    }
    memory_budget tight{heap.peak()-1};
    work = {allowance};
    CHECK(!five::construct(4,1,masks,four,mode,out,r,tight,work,err));
    CHECK(work.stop == topology_bound_stop::memory_limit && !r.candidates && !tight.current());
  }
}

} // namespace

int main() {
  const five::node star[]{{0,1,2}}, child[]{{0,1},{2,4,3}};
  const five::node internal[]{{0,1},{2,3},{7,8,4},{5,6},{10,9}},
                   line[]{{0,1},{7,2},{3,8},{4,9,5},{10,6}},
                   all[]{{0,1},{2,3},{4,5},{8,7,9},{6,10}};
  sample(3,star);
  sample(4,four);
  sample(4,child);
  sample(7,internal);
  sample(7,line);
  sample(7,all);
  crossings();
  bounds();
  return 0;
}
