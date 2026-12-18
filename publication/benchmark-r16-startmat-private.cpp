// Research diagnostic, independent of nomination. Count named productions
// in each checked tree before and after suppressing zero-change internal
// edges. Keep the root, all leaves and all charged edges, including UA.
#include "larch3_plateau_exchange.cpp"
#include <inttypes.h>
#include <stdio.h>
#include <stdlib.h>

namespace matsen::larch3::plateau {
namespace {
constexpr uint64_t bit(size_t i) { return uint64_t{1} << i; }

struct census {
  memory_budget& memory;
  meter& work;
  error& err;
  grammar lang{memory, work, err};
  buffer<uint64_t> sets{memory, true}, rules{memory, true};

  bool contracted(const graph& g, const buffer<uint64_t>& leaves, uint64_t flag,
                  uint64_t& total, uint64_t& ua) {
    buffer<uint64_t> mapped{memory, true}, flat{memory, true}, parts{memory, true}, key{memory, true};
    buffer<row_span> ranges{memory, true};
    if (!mapped.resize(g.nodes.size(), err) || !ranges.resize(g.nodes.size(), err)) return false;
    for (size_t i = 0; i < leaves.size(); ++i) {
      key.clear();
      if (!key.push(i, err) || !lang.intern(key, mapped[leaves[i]])) return false;
    }
    for (size_t p = g.topological.size(); p; --p) {
      const auto u = g.topological[p - 1];
      if (u == g.root) continue;
      const auto& n = g.nodes[u];
      if (n.incoming_count != 1 || !work.take(1+n.outgoing_count)) return false;
      const auto from = g.edges[g.incoming[n.incoming_begin]].parent;
      genome_difference_cursor cursor{};
      genome_difference diff{};
      if (!g.genome_storage.begin_difference(g.nodes[from].genome, n.genome, cursor, err)) return false;
      uint64_t cost = 0;
      while (g.genome_storage.next_difference(cursor, diff)) ++cost;
      if (!work.take(cost) || !checked_add(total, cost, total)) return false;
      if (from == g.root) ua = cost;
      if (n.kind == node_kind::leaf) continue;
      parts.clear();
      for (size_t i = 0; i < n.outgoing_count; ++i) {
        const auto v = g.edges[g.outgoing[n.outgoing_begin+i]].child;
        const auto span = ranges[v];
        if (!span.count) {
          if (!parts.push(mapped[v], err)) return false;
        } else {
          if (!work.take(span.count)) return false;
          for (size_t k = 0; k < span.count; ++k)
            if (!parts.push(flat[span.begin+k], err)) return false;
        }
      }
      if (parts.size() < 2) return false;
      if (from != g.root && !cost) {
        ranges[u] = {flat.size(), parts.size()};
        for (auto v : parts) if (!flat.push(v, err)) return false;
        continue;
      }
      key.clear();
      for (auto v : parts) {
        const auto cover = lang.sets[v].leaves;
        if (!work.take(20*cover.count)) return false;
        for (size_t i = 0; i < cover.count; ++i)
          if (!key.push(lang.members[cover.begin+i], err)) return false;
      }
      ogi::sort(key.begin(), key.end(), [](auto a, auto b) { return a < b; });
      ogi::sort(parts.begin(), parts.end(), [](auto a, auto b) { return a < b; });
      uint64_t rule{};
      if (!lang.intern(key, mapped[u]) || !lang.insert(mapped[u], parts, rule)) return false;
      if (from == g.root) {
        if (key.size()!=leaves.size() || (lang.root!=none && lang.root!=mapped[u])) return false;
        lang.root = mapped[u];
      }
      if (rules.size()<lang.rules.size() && !rules.resize(lang.rules.size(), err)) return false;
      if (sets.size()<lang.sets.size() && !sets.resize(lang.sets.size(), err)) return false;
      rules[rule] |= flag;
      sets[mapped[u]] |= flag;
    }
    return true;
  }

  bool print(const char* variant, size_t count, size_t parents) {
    const auto family = bit(parents)-1;
    if (!work.take(lang.sets.size()) || !work.take((count+1)*rules.size())) return false;
    for (size_t i = 0; i < parents; ++i) {
      uint64_t present = 0, owned = 0, shared = 0, retained[64]{};
      for (size_t s = 0; s < lang.sets.size(); ++s) {
        const auto cover = s == lang.root ? family : (s < sets.size() ? sets[s] & family : 0);
        for (auto r = lang.sets[s].first; r != none; r = lang.rules[r].next) {
          const auto mask = rules[r] & family;
          if (!(mask & bit(i))) continue;
          if ((cover & mask) != mask) return false;
          ++present;
          if (mask != bit(i)) continue;
          ++owned;
          if (cover != mask) ++shared;
          for (size_t j = parents; j < count; ++j) if (rules[r] & bit(j)) ++retained[j];
        }
      }
      printf("%s\t%zu\t%" PRIu64 "\t%" PRIu64 "\t%" PRIu64, variant, i+1, present, owned, shared);
      for (size_t j = parents; j < count; ++j) printf("\t%" PRIu64, retained[j]);
      puts("");
    }
    return true;
  }
};

bool profile(char** paths, size_t count, size_t parents, error& err) {
  memory_budget memory{8ULL << 30};
  meter work{6'000'000'000ULL, 0, 0, clock_ns(), nullptr, err, {}};
  census raw{memory, work, err}, flat{memory, work, err};
  graph basis{};
  buffer<uint64_t> names{memory, true};
  if (!read(paths[0], basis, memory, work) || !ranked(basis, names, work)) return false;
  for (size_t i = 0; i < count; ++i) {
    graph donor{};
    buffer<uint64_t> ids{memory, true};
    if (i && (!read(paths[i], donor, memory, work) ||
              !matching(basis, names, donor, ids, memory, work))) return false;
    const auto& g = i ? donor : basis;
    const auto& leaves = i ? ids : names;
    uint64_t score = 0, ua = 0;
    if (g.edges.size() + 1 != g.nodes.size() ||
        !raw.lang.add(g, leaves, &raw.sets, bit(i), &raw.rules) ||
        !flat.contracted(g, leaves, bit(i), score, ua)) return false;
    fprintf(stderr, "%zu\t%" PRIu64 "\t%" PRIu64 "\n", i+1, score, ua);
  }
  printf("view\tindex\tproductions\tprivate\tshared_cover");
  for (size_t j = parents; j < count; ++j) printf("\tkept_%zu", j-parents+1);
  puts("");
  if (!raw.print("raw", count, parents) || !flat.print("contracted", count, parents)) return false;
  fprintf(stderr, "work=%" PRIu64 "\n", work.spent);
  return true;
}
} // namespace
} // namespace matsen::larch3::plateau

int main(int argc, char** argv) {
  if (argc < 4 || argc > 66) return 2;
  char* end{};
  const auto n = strtoul(argv[1], &end, 10);
  if (!end || *end || n < 2 || n > size_t(argc-2) || n > 63) return 2;
  matsen::error err{};
  if (!matsen::larch3::plateau::profile(argv+2, argc-2, n, err)) {
    fprintf(stderr, "partition census failed: %s\n", err.message);
    return 1;
  }
}
