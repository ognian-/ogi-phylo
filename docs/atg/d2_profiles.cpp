// Standalone session driver for d2_profiles.py. Rebuild all request-owned
// graphs and buffers after each historical transition. Keep only the bank.
#include "../../src/larch3_joint_pricing.hpp"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

namespace {
using namespace matsen;
using namespace matsen::larch3;

uint64_t ns(clockid_t id) {
  timespec value{};
  if (clock_gettime(id, &value)) abort();
  return uint64_t(value.tv_sec) * 1'000'000'000 + uint64_t(value.tv_nsec);
}

uint64_t number(const char* arg) {
  char* end{};
  auto result = strtoull(arg, &end, 10);
  if (!*arg || *end || *arg == '-' || result == UINT64_MAX) abort();
  return result;
}

bool run(int argc, char** argv) {
  if (argc < 10 || (argc - 4) % 6) return false;
  const auto capacity = number(argv[2]);
  constexpr uint64_t total_memory = 2ULL << 30;
  if (capacity >= total_memory) return false;
  joint_profile_bank bank{capacity};
  joint_bundle_options query{4, number(argv[3])};
  if (!strcmp(argv[1], "direct")) query.pricing = joint_bundle_pricing::direct;
  else if (!strcmp(argv[1], "bank")) query.pricing = joint_bundle_pricing::bank;
  else if (!strcmp(argv[1], "check")) query.pricing = joint_bundle_pricing::check;
  else return false;
  if (capacity) query.persistent = &bank;
  puts("work\tscratch_peak\twall_ns\tcpu_ns\tbank_peak\tbank_live\ttrials\tTOTAL\tua\tbank_hits\tbank_misses"
       "\tbank_fallbacks\tbank_bytes\tbank_work\tdirect_work\tpersistent_hits\tpersistent_resets"
       "\tpersistent_bytes\tpersistent_work\tstatus");
  for (int first = 4; first < argc; first += 6) {
    auto* a = argv + first;
    const auto generation = number(a[2]), cutoff = number(a[3]), budget = number(a[4]);
    char output[4096]{}, log[4096]{};
    if (strlen(a[5]) + 6 >= sizeof(output)) return false;
    snprintf(output, sizeof(output), "%s.pb", a[5]);
    snprintf(log, sizeof(log), "%s.json", a[5]);
    memory_budget scratch{total_memory - capacity};
    topology_bound_meter work{budget};
    joint_request_report q{};
    error err{};
    const auto before = ns(CLOCK_MONOTONIC), start = ns(CLOCK_PROCESS_CPUTIME_ID);
    const auto ok = build_joint_request(a[0], a[1], output, log, generation, cutoff, scratch,
                                         work, q, err, nullptr, &query);
    const auto cpu = ns(CLOCK_PROCESS_CPUTIME_ID) - start, wall = ns(CLOCK_MONOTONIC) - before;
    const bool stop_control = budget == 1;
    if (stop_control ? ok || q.verified || err.code != errc::resource_limit : !ok || !q.verified) {
      fprintf(stderr, "%s status=%s error=%s work=%lu\n", a[5], q.status, err.message ? err.message : "-",
              (unsigned long)work.used);
      return false;
    }
    if (scratch.current() || bank.peak_bytes() > capacity || work.used > budget ||
        (!stop_control && q.persistent_bytes != bank.bytes()) || q.persistent_hits > q.bank_hits ||
        q.persistent_work > q.bank_work || q.bank_work + q.direct_work > work.used) return false;
    for (uint64_t value : {work.used, scratch.peak(), wall, cpu, bank.peak_bytes(), bank.bytes(),
                            q.trials, q.total, q.ua, q.bank_hits, q.bank_misses, q.bank_fallbacks,
                            q.bank_bytes, q.bank_work, q.direct_work, q.persistent_hits,
                            q.persistent_resets, q.persistent_bytes, q.persistent_work})
      printf("%llu\t", (unsigned long long)value);
    puts(q.status);
    fflush(stdout);
  }
  return true;
}
} // namespace

int main(int argc, char** argv) { return run(argc, argv) ? 0 : 1; }
