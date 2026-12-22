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
template<class Chart> bool read_chart(Chart& chart) {
  unsigned prune{};
  if (!read_small(chart.n) || chart.n > radicals::max_tips || !read_small(chart.length) ||
      chart.length > pair_chart::max_events || !read_small(chart.weight_a) ||
      !read_small(chart.weight_b) || !read_small(chart.budget) ||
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
template<bool compressed, bool forced = false> bool solve() {
  uint64_t bytes{}, limit{};
  if (!read_u64(bytes) || !read_u64(limit)) return false;
  memory_budget memory{bytes};
  topology_bound_meter work{limit};
  error err{};
  meter m{memory,work,err};
  pair_chart_t<true,compressed,forced> chart{m};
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
  if (!chart.valid || printf("credit\tfirst\tsecond\tpaid\tcount\n")<0) return false;
  for (unsigned t = 0; t <= chart.cap; ++t)
    for (unsigned i = 0; i <= (compressed ? 2 : chart.hi); ++i)
      for (unsigned j = 0; j <= (compressed ? 2 : chart.hj); ++j)
        for (unsigned p = 0; p <= (compressed ? chart.budget : 0); ++p) {
          const auto& v = chart.totals[chart.cell(t,i,j,p)];
          if (v.n && (printf("%u\t%u\t%u\t%u\t",t,i,j,chart.price(i,j,p))<0 ||
                      !print(v) || putchar('\n')==EOF)) return false;
        }
  return !fflush(stdout);
}

template<class Chart> bool small() {
  memory_budget memory{uint64_t{64}<<20};
  topology_bound_meter work{100000000};
  error err{};
  meter m{memory,work,err};
  Chart chart{m};
  chart.weight_a = 1;
  chart.weight_b = 2;
  chart.budget = 2;
  chart.n = 7;
  chart.length = 2;
  chart.cap = 2;
  chart.events[0] = {3,1,0};
  chart.events[1] = {7,1,0};
  for (unsigned k = 0; k <= chart.n; ++k)
    chart.labels[k] = k<3 ? 3 : k<6 ? 4 : 5;
  if (!chart.run()) return false;
  // With two weighted excess units, (4,2) and (2,3) are interchangeable
  // under every continuation. A score of one must still be distinguished.
  if (chart.key(0,4,2,1)!=chart.key(0,2,3,1) || chart.key(0,4,1,1)==chart.key(0,4,2,1))
    return false;
  price_reference full{m};
  full.weight_a = chart.weight_a;
  full.weight_b = chart.weight_b;
  full.budget = chart.budget;
  full.n = chart.n;
  full.length = chart.length;
  full.cap = chart.cap;
  full.prune = false;
  for (unsigned i = 0; i <= full.n; ++i) full.labels[i] = chart.labels[i];
  for (unsigned i = 0; i < full.length; ++i) {
    auto e = chart.events[i];
    full.events[i] = {e.cut,e.sites,e.scalar};
  }
  if (!full.run()) return false;
  unsigned occupied{};
  for (unsigned t = 0; t <= full.cap; ++t)
    for (unsigned i = 0; i <= full.hi; ++i)
      for (unsigned j = 0; j <= full.hj; ++j) {
        const auto& v = full.totals[full.cell(t,i,j)];
        if (!v.n) continue;
        ++occupied;
        if (!chart.fits(i,j,0) || !chart.totals[chart.cell(t,i,j)].plus(m,v,true))
          return false;
      }
  for (const auto& v : chart.totals) if (v.n) return false;
  return occupied > 4;
}
} // namespace

int main(int argc, char** argv) {
  if (argc == 1) return small<price_chart>() && small<forced_price_chart>() ? 0 : 1;
  if (argc == 2 && !strcmp(argv[1],"--full")) return solve<false>() ? 0 : 1;
  if (argc == 2 && !strcmp(argv[1],"--forced")) return solve<true,true>() ? 0 : 1;
  return argc == 2 && !strcmp(argv[1],"--compressed") && solve<true>() ? 0 : 1;
}
