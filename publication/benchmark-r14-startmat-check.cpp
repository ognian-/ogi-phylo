// Research driver linked against frozen R12. Reopen every literal and
// compare its original-coordinate observations to the raw Startmat source.
#include "larch3_joint_profile.hpp"
#include <inttypes.h>
#include <stdio.h>

namespace {
void digest(const ogi::sha256_digest& hash) {
  putchar('\t');
  for (auto byte : hash.bytes) printf("%02x", unsigned(byte));
}
} // namespace

int main(int argc, char** argv) {
  if (argc < 3) return 2;
  for (int i = 2; i < argc; ++i) {
    matsen::memory_budget memory{4ULL << 30};
    matsen::topology_bound_meter work{4'000'000'000ULL};
    matsen::error err{};
    matsen::larch3::joint_profile p{memory};
    if (!matsen::larch3::profile_joint_input(argv[i], argv[1], false, memory, work, p, err) ||
        !p.tree || p.leaves != 33039 || p.scores.size() != 29903) {
      fprintf(stderr, "cannot check %s: %s\n", argv[i], err.message);
      return 1;
    }
    uint64_t sum{};
    for (auto value : p.scores) {
      if (!matsen::checked_add(sum, value, sum)) return 1;
    }
    if (sum != p.total) return 1;
    printf("%d\t%" PRIu64 "\t%" PRIu64 "\t%" PRIu64, i - 2, p.total, p.ua, work.used);
    digest(p.observations);
    digest(p.reference);
    digest(p.literal);
    digest(p.topology);
    if (putchar('\n') == EOF || fflush(stdout)) return 1;
  }
}
