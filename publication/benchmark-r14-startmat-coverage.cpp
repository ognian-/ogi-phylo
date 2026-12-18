// Offline coverage, never fed back to any arm. Use the same partition
// convention on R13 and R14 outputs after independent score replay.
#include "../src/larch3_plateau_exchange.hpp"
#include <inttypes.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

namespace {
using namespace matsen::larch3::plateau;
struct family {
  const char* paths[64]{};
  uint64_t scores[64]{};
  size_t count{};
  uint64_t work{};

  bool measure(size_t anchor, size_t winner, clade_report& output) {
    matsen::error err{};
    const exchange_limits limits{.memory_bytes = 8ULL << 30, .work_limit = 6'000'000'000ULL};
    if (!measure_clades(paths, count, scores, anchor, winner, 0, limits, output, err, true)) {
      fprintf(stderr, "coverage failed: %s\n", err.message);
      return false;
    }
    work += output.work;
    return true;
  }
};

// Hold the anchor fixed when subtracting. With anchor in the remaining
// family, the difference counts all private entries. With the full exchange
// witness as anchor it counts private entries absent from that witness.
bool omission(const char* winning, const char* const* parents, size_t n, size_t i) {
  family f{};
  for (size_t j = 0; j < n; ++j)
    if (i != j) f.paths[f.count++] = parents[j];
  clade_report rest{}, full{}, without{}, with{};
  if (!f.measure(0, 0, rest)) return false;
  f.paths[f.count++] = parents[i];
  if (!f.measure(0, 0, full)) return false;
  f.paths[f.count - 1] = winning;
  if (!f.measure(f.count - 1, 0, without)) return false;
  f.paths[f.count++] = parents[i];
  if (!f.measure(f.count - 2, 0, with)) return false;
  if (full.novel < rest.novel || full.novel_partitions < rest.novel_partitions ||
      with.novel < without.novel || with.novel_partitions < without.novel_partitions) return false;
  const auto sets = full.novel - rest.novel, rules = full.novel_partitions - rest.novel_partitions;
  const auto unused = with.novel - without.novel, unused_rules = with.novel_partitions - without.novel_partitions;
  // A proper named set that disappears loses its single partition too.
  // Remaining lost partitions are alternatives at still available sets,
  // including the root. The full witness is assembled from these rules.
  if (sets < unused || rules < sets || rules < unused_rules ||
      unused_rules < unused || rules - sets < unused_rules - unused) return false;
  printf("%zu\t%" PRIu64 "\t%" PRIu64 "\t%" PRIu64 "\t%" PRIu64 "\t%" PRIu64 "\t%" PRIu64
         "\t%" PRIu64 "\n", i, sets, rules, rules - sets, sets - unused, rules - unused_rules,
         (rules - sets) - (unused_rules - unused), f.work);
  return true;
}
} // namespace

int main(int argc, char** argv) {
  if (argc >= 5 && !strcmp(argv[1], "omit")) {
    const auto n = size_t(argc - 3);
    if (n > 4) return 2;
    for (size_t i = 0; i < n; ++i)
      if (!omission(argv[2], argv + 3, n, i)) return 1;
    return 0;
  }
  if (argc < 4 || strcmp(argv[1], "arm") || argc % 2 || argc > 130) return 2;
  family f{};
  size_t best{};
  for (int i = 2; i < argc; i += 2) {
    char* end{};
    const auto price = strtoull(argv[i], &end, 10);
    if (!price || *end) return 2;
    f.paths[f.count] = argv[i+1];
    f.scores[f.count] = price;
    if (price < f.scores[best]) best = f.count;
    ++f.count;
  }
  clade_report r{};
  if (!f.measure(0, best, r)) return 1;
  printf("%" PRIu64 "\t%" PRIu64 "\t%" PRIu64 "\t%" PRIu64 "\t%" PRIu64 "\t%" PRIu64
         "\t%" PRIu64 "\n", r.novel, r.productive, r.retained,
         r.novel_partitions, r.productive_partitions, r.retained_partitions, f.work);
}
