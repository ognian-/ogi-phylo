// Small benchmark driver for generated one-ternary carriers. Read one
// founder per process and give every tree and policy fresh work and memory.
#include "../../src/larch3_joint_five.hpp"
#include <stdio.h>
#include <string.h>

using namespace matsen;
using namespace matsen::larch3;

int main() {
  unsigned n{}, sites{}, count{};
  if (scanf("%u %u %u",&n,&sites,&count) != 3 || n < 3 || n > 1024 ||
      !sites || sites > 4096 || !count || count > 10000) return 2;
  memory_budget storage{};
  error err{};
  buffer<uint8_t> basis{storage};
  buffer<five::node> input{storage};
  buffer<temporal::node> output{storage};
  if (!basis.resize((n+1)*sites,err) || !input.resize(n-2,err) || !output.resize(n-1,err))
    return 2;
  const char alphabet[] = "-ACMGRSVTWYHKDBN";
  for (auto& mask : basis) {
    char letter{};
    if (scanf(" %c",&letter) != 1) return 2;
    const auto* token = strchr(alphabet,letter);
    if (!token || token == alphabet || !*token) return 2;
    mask = static_cast<uint8_t>(token-alphabet);
  }
  constexpr five::mode modes[]{five::mode::ordinary, five::mode::resolve, five::mode::direct};
  for (unsigned i = 0; i < count; ++i) {
    for (auto& row : input)
      if (scanf("%u %u %u",&row.left,&row.right,&row.third) != 3) return 2;
    for (auto mode : modes) {
      memory_budget memory{};
      topology_bound_meter meter{10'000'000'000};
      five::report r{};
      if (!five::construct(n,sites,basis.data(),input.data(),mode,output.data(),r,memory,meter,err)) {
        fprintf(stderr,"%u: %s\n",i,err.message);
        return 2;
      }
      const uint64_t fields[]{r.start,r.intermediate,r.total,r.debit,r.candidates,r.ties,
                              meter.used,memory.peak()};
      for (auto v : fields) printf("%llu ",static_cast<unsigned long long>(v));
      for (auto p : output) printf("%u %u ",p.left,p.right);
      puts("");
    }
  }
}
