// Test driver for the registered temporal bank. Read one generated forecast1
// batch, print both ordered trees and the two local exchanges per input.
// Run each mode from a fresh bank to avoid cross-policy discounts.
#include "../../src/larch3_joint_temporal.hpp"

#include <stdio.h>
#include <string.h>

using namespace matsen;
using namespace matsen::larch3::temporal;

namespace {
void value(uint64_t x) { printf("%llu ",static_cast<unsigned long long>(x)); }

void rows(const buffer<node>& tree) {
  for (const auto& pair : tree) {
    value(pair.left);
    value(pair.right);
  }
}
} // namespace

int main(int argc, char** argv) {
  if (argc != 2 || strlen(argv[1]) != 1 ||
      argv[1][0] < '2' || argv[1][0] > '7') return 2;
  const auto policy = static_cast<mode>(argv[1][0]-'0');
  unsigned n{}, sites{}, trees{};
  if (scanf("forecast1 %u %u %u",&n,&sites,&trees) != 3 || n < 2 || n > 1024 ||
      !sites || sites > 4096 || !trees || trees > 10000) return 2;
  memory_budget memory{512ULL<<20};
  topology_bound_meter meter{10'000'000'000};
  error err{};
  buffer<uint8_t> basis{memory};
  buffer<node> input{memory};
  if (!basis.resize((n+1)*sites,err) || !input.resize(n-1,err)) return 2;
  const char alphabet[] = "-ACMGRSVTWYHKDBN";
  for (auto& mask : basis) {
    char letter{};
    if (scanf(" %c",&letter) != 1) return 2;
    const auto* token = strchr(alphabet,letter);
    if (!token || token == alphabet || !*token) return 2;
    mask = static_cast<uint8_t>(token-alphabet);
  }
  bank b{memory};
  if (!b.prepare(n,sites,basis.data(),meter,err)) return 2;
  for (unsigned i = 0; i < trees; ++i) {
    for (auto& pair : input)
      if (scanf("%u %u",&pair.left,&pair.right) != 2) return 2;
    const auto prior = meter.used;
    construction c{memory};
    if (!b.construct(input.data(),policy,false,c,meter,err)) {
      fprintf(stderr,"%u: %s\n",i,err.message);
      return 2;
    }
    value(c.start); value(c.sixth); value(c.terminal);
    value(c.low); value(c.high); value(c.sum); value(c.ties);
    value(c.offers); value(c.second_offers); value(c.selected); value(c.count);
    value(c.escalated); value(c.hits); value(c.misses); value(meter.used-prior);
    for (const auto& s : c.moves) {
      value(s.parent); value(s.stay); value(s.swap); value(s.sibling);
      value(s.debit); value(s.gain);
    }
    rows(c.first);
    rows(c.final);
    value(c.scans); value(c.reserved); value(c.local_checks);
    value(c.reserve_indices[0]); value(c.reserve_indices[1]);
    value(c.far_checks); value(c.stable);
    puts("");
  }
  value(meter.used); value(memory.peak());
  puts("");
}
