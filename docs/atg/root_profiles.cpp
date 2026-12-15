// Standalone history replay for root_profiles.py. Hold one provider through
// one sequence, with a new request and new graph on every generation.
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
  if (argc < 7 || (argc - 2) % 5) return false;
  const bool check = !strcmp(argv[1], "check");
  const bool adaptive = check || !strcmp(argv[1], "adaptive");
  const bool fresh = !strcmp(argv[1], "fresh");
  if (!fresh && !adaptive && strcmp(argv[1], "persistent")) return false;
  const auto capacity = fresh ? 0ULL : 64ULL << 20;
  joint_profile_bank bank{capacity, adaptive};
  joint_bundle_options query{4, 16};
  query.pricing = check ? joint_bundle_pricing::check : joint_bundle_pricing::bank;
  if (!fresh) query.persistent = &bank;
  puts("work\tscratch_peak\twall_ns\tcpu_ns\tbank_peak\tbank_live\ttrials\tTOTAL\tua\tbank_hits\tbank_misses"
       "\tbank_fallbacks\tbank_bytes\tbank_work\tdirect_work\tpersistent_hits\tpersistent_resets"
       "\tpersistent_bytes\tpersistent_work\tstatus");
  for (int first = 2; first < argc; first += 5) {
    auto* a = argv + first;
    const auto generation = number(a[2]), cutoff = number(a[3]);
    char output[4096]{}, log[4096]{};
    if (strlen(a[4]) + 6 >= sizeof(output)) return false;
    snprintf(output, sizeof(output), "%s.pb", a[4]);
    snprintf(log, sizeof(log), "%s.json", a[4]);
    memory_budget scratch{(2ULL << 30) - capacity};
    constexpr uint64_t budget = 10'000'000'000;
    topology_bound_meter work{budget};
    joint_request_report q{};
    error err{};
    const auto before = ns(CLOCK_MONOTONIC), start = ns(CLOCK_PROCESS_CPUTIME_ID);
    const auto ok = build_joint_request(a[0], a[1], output, log, generation, cutoff, scratch,
                                         work, q, err, nullptr, &query);
    const auto cpu = ns(CLOCK_PROCESS_CPUTIME_ID) - start, wall = ns(CLOCK_MONOTONIC) - before;
    if (!ok || !q.verified || q.trials != query.trials || q.bank_fallbacks ||
        scratch.current() || bank.peak_bytes() > capacity || work.used > budget ||
        q.persistent_bytes != bank.bytes() || q.persistent_hits > q.bank_hits ||
        q.persistent_work > q.bank_work || q.bank_work + q.direct_work > work.used ||
        bool(q.direct_work) != check) {
      fprintf(stderr, "%s status=%s error=%s work=%lu\n", a[4], q.status, err.message ? err.message : "-",
              (unsigned long)work.used);
      return false;
    }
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
