#include "../../src/topology_family_interface_chain.hpp"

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
template<class Chart> bool read_chart(Chart& chart) {
  unsigned prune{};
  if (!read_small(chart.n) || chart.n > radicals::max_tips || !read_small(chart.length) ||
      chart.length > chain_chart::max_events || !read_small(chart.weight_a) ||
      !read_small(chart.weight_b) || !read_small(chart.weight_c) || !read_small(chart.budget) ||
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
bool solve(bool directional) {
  uint64_t bytes{}, limit{};
  if (!read_u64(bytes) || !read_u64(limit)) return false;
  memory_budget memory{bytes};
  topology_bound_meter work{limit};
  error err{};
  meter m{memory,work,err};
  chain_chart chart{m};
  chart.directional = directional;
  if (!read_chart(chart)) return false;
  auto start = clock_ns();
  const bool ok = chart.run();
  auto elapsed = clock_ns()-start;
  fprintf(stderr,"work=%llu peak=%llu elapsed_ns=%llu terms=%zu top=%llu joins=%llu "
                 "discarded=%llu roots=%zu plans=%zu powers=%zu combinations=%llu\n",
          (unsigned long long)work.used,(unsigned long long)memory.peak(),(unsigned long long)elapsed,
          chart.terms.data.size(),(unsigned long long)chart.top_size,(unsigned long long)chart.products,
          (unsigned long long)chart.discarded,chart.roots.profiles.data.size(),
          chart.roots.plans.data.size(),chart.roots.powers.data.size(),
          (unsigned long long)chart.roots.combinations);
  if (!ok) {
    fprintf(stderr,"%s\n",work.stop != topology_bound_stop::none ? "work limit" : err.message);
    return false;
  }
  if (!chart.valid || printf("credit\tfirst\tsecond\tthird\tcount\n")<0) return false;
  for (unsigned t = 0; t <= chart.cap; ++t)
    for (unsigned i = 0; i <= chart.hi; ++i)
      for (unsigned j = 0; j <= chart.hj; ++j)
        for (unsigned k = 0; k <= chart.hk; ++k) {
          const auto& v = chart.totals[chart.cell(t,i | (j<<4) | (k<<8))];
          if (v.n && (printf("%u\t%u\t%u\t%u\t",t,i,j,k)<0 ||
                      !print(v) || putchar('\n')==EOF)) return false;
        }
  return !fflush(stdout);
}

bool small() {
  memory_budget memory{uint64_t{256}<<20};
  topology_bound_meter work{1000000000};
  error err{};
  meter m{memory,work,err};
  chain_chart chart{m};
  chart.weight_a = chart.weight_b = 1;
  chart.weight_c = 4;
  chart.n = 5;
  for (unsigned k = 0; k <= chart.n; ++k) chart.labels[k] = k;
  if (!chart.run()) { fprintf(stderr,"%s\n",err.message); return false; }
  integer total{};
  for (auto v : chart.totals)
    if (!total.plus(m,v)) return false;
  return total.n==1 && total.limb[0]==105;
}

bool profiles() {
  memory_budget memory{uint64_t{512}<<20};
  topology_bound_meter work{3000000000ULL};
  error err{};
  meter m{memory,work,err};
  chain_series roots{m};
  uint64_t number{};
  if (!read_u64(number) || number>10000 || !roots.prepare(8)) return false;
  for (uint64_t j = 0; j < number; ++j) {
    uint64_t code{};
    if (!read_u64(code) || (code>>56)) return false;
    for (unsigned i = 0; i <= 2; ++i)
      for (unsigned h = 0; h <= 2; ++h)
        for (unsigned k = 0; k <= 2; ++k) {
          range r{};
          if (!roots.counts(code,i | (h<<4) | (k<<8),r)) return false;
          for (auto x = r.begin; x < r.end; ++x) {
            const auto v = roots.values[x];
            if (printf("%llu %u %u %u %u ",(unsigned long long)code,v.mask,i,h,k)<0 ||
                !print(v.value) || putchar('\n')==EOF) return false;
          }
        }
  }
  return !fflush(stdout);
}
} // namespace

int main(int argc, char** argv) {
  if (argc == 1) return small() ? 0 : 1;
  if (argc == 2 && !strcmp(argv[1],"--profiles")) return profiles() ? 0 : 1;
  if (argc == 2 && !strcmp(argv[1],"--directional")) return solve(true) ? 0 : 1;
  return argc == 2 && !strcmp(argv[1],"--chart") && solve(false) ? 0 : 1;
}
