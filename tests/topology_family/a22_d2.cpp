#include "../../src/topology_family_interface_joint.hpp"

#include <stdio.h>
#include <string.h>

namespace {
using namespace matsen;
using namespace matsen::family::joint_scores;

bool read_u64(uint64_t& out) {
  char s[32]{};
  if (scanf("%31s",s) != 1 || !s[0]) return false;
  out = 0;
  for (auto* p = s; *p; ++p) {
    if (*p<'0' || *p>'9' || !checked_mul(out,10,out) || !checked_add(out,uint64_t(*p-'0'),out))
      return false;
  }
  return true;
}
bool read_small(unsigned& out) {
  uint64_t x{};
  if (!read_u64(x) || x > 255) return false;
  out = unsigned(x);
  return true;
}
bool read_chart(pair_chart& chart) {
  unsigned prune{};
  if (!read_small(chart.n) || chart.n > radicals::max_tips || !read_small(chart.length) ||
      chart.length > pair_chart::max_events || !read_small(chart.hi) || !read_small(chart.hj) ||
      !read_small(chart.cap) || !read_small(prune) || prune > 1) return false;
  chart.prune = prune;
  for (unsigned j = 0; j <= chart.n; ++j)
    if (!read_small(chart.labels[j])) return false;
  for (unsigned j = 0; j < chart.length; ++j) {
    uint64_t hi{},lo{},sites{};
    auto& e = chart.events[j];
    if (!read_u64(hi) || !read_u64(lo) || !read_u64(sites) || sites>UINT32_MAX ||
        !read_small(e.scalar)) return false;
    e.cut = (bits(hi)<<64) | lo;
    e.sites = uint32_t(sites);
  }
  char extra{};
  return scanf(" %c",&extra) == EOF;
}
bool print(integer v) {
  if (v.neg) return false;
  char digits[256]{};
  unsigned n{};
  do { digits[n++] = char('0'+v.divide(10)); } while (v.n);
  while (n) if (putchar(digits[--n]) == EOF) return false;
  return true;
}
bool solve() {
  uint64_t bytes{}, limit{};
  if (!read_u64(bytes) || !read_u64(limit)) return false;
  memory_budget memory{bytes};
  topology_bound_meter work{limit};
  error err{};
  meter m{memory,work,err};
  pair_chart chart{m};
  if (!read_chart(chart)) return false;
  auto start = clock_ns();
  const bool ok = chart.run();
  auto elapsed = clock_ns()-start;
  fprintf(stderr,"work=%llu peak=%llu elapsed_ns=%llu terms=%zu top=%llu joins=%llu "
                 "discarded=%llu roots=%zu derivatives=%zu crisp=%zu combinations=%llu\n",
          (unsigned long long)work.used,(unsigned long long)memory.peak(),(unsigned long long)elapsed,
          chart.terms.data.size(),(unsigned long long)chart.top_size,(unsigned long long)chart.products,
          (unsigned long long)chart.discarded,chart.roots.profiles.data.size(),
          chart.roots.coupled.data.size(),chart.roots.coefficients.data.size(),
          (unsigned long long)chart.roots.combinations);
  if (!ok) {
    fprintf(stderr,"%s\n",work.stop != topology_bound_stop::none ? "work limit" : err.message);
    return false;
  }
  if (!chart.valid || printf("credit\tfirst\tsecond\tcount\n")<0) return false;
  for (unsigned t = 0; t <= chart.cap; ++t)
    for (unsigned i = 0; i <= chart.hi; ++i)
      for (unsigned j = 0; j <= chart.hj; ++j) {
        const auto& v = chart.totals[chart.cell(t,i,j)];
        if (v.n && (printf("%u\t%u\t%u\t",t,i,j)<0 || !print(v) || putchar('\n')==EOF))
          return false;
      }
  return !fflush(stdout);
}
bool profiles() {
  memory_budget memory{uint64_t{256}<<20};
  topology_bound_meter work{10000000000ULL};
  error err{};
  meter m{memory,work,err};
  radicals roots{m};
  uint64_t count{};
  if (!read_u64(count) || count > 10000 || !roots.prepare(8)) return false;
  for (uint64_t t = 0; t < count; ++t) {
    uint64_t code{};
    if (!read_u64(code)) return false;
    for (unsigned i = 0; i <= 4; ++i)
      for (unsigned j = 0; j <= 4; ++j) {
        range r{};
        if (!roots.counts(code,i,j,r)) return false;
        for (auto k = r.begin; k < r.end; ++k) {
          auto v = roots.values[k];
          if (printf("%llu %u %u %u ",(unsigned long long)code,v.mask,i,j)<0 ||
              !print(v.count) || putchar('\n')==EOF) return false;
        }
      }
  }
  return !fflush(stdout);
}
bool small() {
  memory_budget mem{uint64_t{64}<<20};
  topology_bound_meter work{100000000};
  error err{};
  meter m{mem,work,err};
  pair_chart chart{m};
  chart.n = 4;
  chart.hi = chart.hj = 2;
  for (unsigned j = 0; j <= 4; ++j) chart.labels[j] = j+1;
  if (!chart.run()) return false;
  integer total{};
  for (auto v : chart.totals) if (!total.plus(m,v)) return false;
  if (total.n != 1 || total.limb[0] != 15 || total.neg) return false;
  // In a four-way rooted refinement the clades 0011 and 0111 each
  // occur in three trees and co-occur once. They explain one site.
  pair_chart grants{m};
  grants.n = 4;
  grants.length = 2;
  grants.cap = 2;
  grants.events[0] = {3,1,0};
  grants.events[1] = {7,1,0};
  if (!grants.run() || grants.totals[0].limb[0]!=10 || grants.totals[1].limb[0]!=5 ||
      grants.totals[2].n) return false;
  auto x = integer::word(UINT64_MAX);
  if (!x.multiply(m,x,x) || !x.plus(m,integer::word(1),true) ||
      x.n != 2 || x.limb[0] || x.limb[1]!=UINT64_MAX-1) return false;
  integer over{};
  over.n = integer::capacity;
  over.limb[integer::capacity-1] = UINT64_MAX;
  if (over.scale(m,2) || err.code!=errc::overflow) return false;
  err = {};
  pair_chart invalid{m};
  invalid.n = 4;
  invalid.length = 2;
  invalid.events[0] = {3,1,0};
  invalid.events[1] = {12,1,0};
  return !invalid.run() && !invalid.valid && err.code==errc::invalid_graph;
}
} // namespace
int main(int argc, char** argv) {
  if (argc == 1) return small() ? 0 : 1;
  if (argc == 2 && !strcmp(argv[1],"--profiles")) return profiles() ? 0 : 1;
  return argc == 2 && !strcmp(argv[1],"--chart") && solve() ? 0 : 1;
}
