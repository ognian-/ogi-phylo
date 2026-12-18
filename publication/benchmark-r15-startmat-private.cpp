// Research-only access to the frozen R14 exact named partition dictionary.
// Parent columns precede descendant columns. The latter never participate
// in the definition of a private rule or in the parent selection.
#include "larch3_plateau_exchange.cpp"
#include <inttypes.h>
#include <stdio.h>
#include <stdlib.h>

namespace matsen::larch3::plateau {
namespace {
constexpr uint64_t bit(size_t i) { return uint64_t{1} << i; }

bool profile(char** paths, size_t count, size_t parents, error& err) {
  memory_budget memory{8ULL << 30};
  meter work{6'000'000'000ULL, 0, 0, clock_ns(), nullptr, err, {}};
  grammar lang{memory, work, err};
  graph basis{};
  buffer<uint64_t> names{memory, true}, sets{memory, true}, rules{memory, true};
  if (!read(paths[0], basis, memory, work) || !ranked(basis, names, work)) return false;
  for (size_t i = 0; i < count; ++i) {
    graph donor{};
    buffer<uint64_t> ids{memory, true};
    if (i && (!read(paths[i], donor, memory, work) ||
              !matching(basis, names, donor, ids, memory, work))) return false;
    const auto& g = i ? donor : basis;
    if (g.edges.size() + 1 != g.nodes.size() ||
        !lang.add(g, i ? ids : names, &sets, bit(i), &rules)) return false;
  }
  if (!work.take(lang.sets.size()) || !work.take((count+1)*rules.size())) return false;
  const auto family = bit(parents)-1;
  puts("rule\towner\tshared\tpresence");
  for (size_t j = 0; j < lang.sets.size(); ++j) {
    const auto cover = j == lang.root ? family : (j < sets.size() ? sets[j] & family : 0);
    for (auto k = lang.sets[j].first; k != none; k = lang.rules[k].next) {
      const auto mask = rules[k] & family;
      if (!mask || (mask & (mask-1))) continue;
      if (!(cover & mask)) return false;
      char presence[65]{};
      for (size_t i = parents; i < count; ++i)
        presence[i-parents] = (rules[k] & bit(i)) ? '1' : '0';
      printf("%" PRIu64 "\t%d\t%d\t%s\n", k, __builtin_ctzll(mask), int(cover != mask), presence);
    }
  }
  fprintf(stderr, "work=%" PRIu64 "\n", work.spent);
  return true;
}
} // namespace
} // namespace matsen::larch3::plateau

int main(int argc, char** argv) {
  if (argc < 5 || argc > 66) return 2;
  char* end{};
  const auto n = strtoul(argv[1], &end, 10);
  if (!end || *end || n < 2 || n >= size_t(argc-2)) return 2;
  matsen::error err{};
  if (!matsen::larch3::plateau::profile(argv+2, argc-2, n, err)) {
    fprintf(stderr, "private partition census failed: %s\n", err.message);
    return 1;
  }
}
