// Read-only replay of one opening sweep after both d1 runs are sealed.
// Use the actual separator and its winner slots. No instrumentation in the
// production binary and no historical support passed to the generator.
#include "../src/larch3_certificate_cli.hpp"
#include "../src/topology_certify_verify_internal.hpp"
#include "../src/topology_certify_discovery_state.hpp"
#include "../src/topology_certify_bridge.cpp"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

using namespace matsen;
using namespace matsen::larch3;
using namespace matsen::larch3::topology_receipt_detail;

#define CHECK(x) do { if (!(x)) { fprintf(stderr, "replay line %d failed: %s\n", __LINE__, #x); exit(1); } } while (0)
using U = unsigned long long;
static char line[1 << 20];

struct target {
  U site[3]{};
  bool viable{}, wedge{}, priced{}, facet_match{}, evidence{}, sampled{}, residual{}, ranked{}, emitted{};
};

bool same(const target& t, const bid& b) {
  return b.width == 3 && t.site[0] == b.sites[0] && t.site[1] == b.sites[1] && t.site[2] == b.sites[2];
}

unsigned occupancy(const separator& s, size_t i, size_t j, size_t k) {
  unsigned occupied = 1;
  for (unsigned m = 1; m < 8; ++m) {
    auto x = s.side(i, m & 1), y = s.side(j, m & 2), z = s.side(k, m & 4);
    for (size_t w = 0; w < s.words; ++w)
      if (x[w] & y[w] & z[w]) {
        occupied |= 1u << m;
        break;
      }
  }
  return occupied;
}

// Enumerate just the three requested sites with the frozen opening prices.
// Compare the whole neighborhood with the actual retained contacts. Each
// site set earns at most one hit per stage across all orientations.
void inspect(separator& s, target& t, const buffer<double>& live) {
  const bool contact = s.live;
  for (size_t x = 0; x < 3; ++x) {
    const auto a = t.site[x], b = t.site[(x + 1) % 3], c = t.site[(x + 2) % 3];
    for (size_t i = 0; i < s.splits.size(); ++i) {
      auto site = [&](size_t y) { return s.cols[s.splits[y].id].site; };
      if (site(i) != a) continue;
      size_t selected[192]{}, count{};
      CHECK(s.adjacent(i));
      if (contact) CHECK(s.contacts(i, selected, count));
      else {
        CHECK(s.neighbors.size() <= 192);
        for (auto k : s.neighbors) selected[count++] = k;
        // The live flag suppresses the 192-neighbor cap only. Costs
        // remain frozen as scanned using the inherited vector alone.
        s.live = &live;
        CHECK(s.adjacent(i));
        s.live = nullptr;
      }
      auto chosen = [&](size_t y) {
        for (size_t n = 0; n < count; ++n) if (selected[n] == y) return true;
        return false;
      };
      for (auto j : s.neighbors) if (site(j) == b)
        for (auto k : s.neighbors) if (site(k) == c) {
          t.wedge = true;
          if (4 - s.cost(i) - s.cost(j) - s.cost(k) <= s.cutoff()) continue;
          t.priced = true;
          const auto mask = occupancy(s, i, j, k);
          const auto f = facet(mask);
          if (!f) continue;
          t.facet_match = true;
          const size_t ids[]{s.splits[i].id, s.splits[j].id, s.splits[k].id};
          const auto h = s.residual(ids, mask, f, s.prices);
          const auto d = contact ? s.residual(ids, mask, f, s.live->data()) : 0.;
          const size_t keys[]{i, j, k};
          const auto gain = (f < 0 ? 3 - s.cost(keys[-f - 1]) : f) - s.cost(i) - s.cost(j) - s.cost(k);
          const auto score = (h < d ? h : d) + (h + d) / 4;
          const bool competitive = contact ? U(score * 1e7 + .5) > 1 : gain > s.cutoff();
          t.evidence |= competitive;
          const bool retained = contact ? chosen(j) || chosen(k) : chosen(j) && chosen(k);
          t.sampled |= retained;
          t.residual |= retained && competitive;
        }
    }
  }
  for (const auto& b : s.best) t.ranked |= same(t, b);
  for (const auto& p : s.out.primitives) {
    if (p.count - p.index != 3) continue;
    const auto first = p.first + p.index;
    const auto& labels = s.out.labels;
    t.emitted |= t.site[0] == labels[first].block && t.site[1] == labels[first + 1].block &&
                 t.site[2] == labels[first + 2].block;
  }
  CHECK(!t.emitted || t.ranked);
  CHECK(!t.ranked || t.residual);
}

int main(int argc, char** argv) {
  CHECK(argc == 5);
  memory_budget memory{4ULL << 30};
  topology_bound_meter work{200'000'000'000};
  error err{};
  verified_opening v{memory};
  discovery_state data{memory};
  bool witness{}, plan{};
  CHECK(open_refit_input(argv[1], v, witness, plan, memory, work, err));
  char path[4096]{};
  CHECK(snprintf(path, sizeof(path), "%s/discovery.bin", argv[1]) < int(sizeof(path)));
  CHECK(load_discovery(path, v.expected, v.input, v.structure, v.weights, data, memory, work, err));
  const size_t n = v.input.sites;
  CHECK(n == 10649 && data.points.count == 8 && data.points.sites == n);
  buffer<double> live{memory, true}, hint{memory, true};
  CHECK(live.resize(n, err) && hint.resize(n, err));
  FILE* in = fopen(argv[2], "r");
  CHECK(in);
  size_t used{};
  while (fgets(line, sizeof(line), in)) {
    U id{}, bits{};
    if (sscanf(line, "D 0 0 %llu %llu", &id, &bits) != 2 || id >= n) continue;
    CHECK(id == used++);
    static_assert(sizeof(bits) == sizeof(double));
    memcpy(&live[id], &bits, sizeof(bits));
    for (size_t j = 0; j < data.points.count; ++j)
      hint[id] += double(data.points.coordinates[j * data.points.stride + id]) / data.points.count;
  }
  CHECK(!ferror(in) && used == n);
  fclose(in);

  const bool contact = !strcmp(argv[3], "contacts");
  CHECK(contact || !strcmp(argv[3], "control"));
  topology_bound_meter replay{1'600'000'000};
  wide_recipe menu{memory};
  bridge_report report{};
  separator s{v.input, hint.data(), 2048, data.progress.pass + 79, memory, replay, menu, report, err,
              true, &data.bank, true, contact ? &live : nullptr};
  CHECK(s.run());
  fprintf(stderr, "%s opening replay work %zu pairs %zu triples %zu wedges %zu finalists %zu\n",
          argv[3], size_t(replay.used), size_t(report.pairs), size_t(report.triples),
          size_t(report.wedges), size_t(report.finalists));
  // The R13 pair lease has a one-third share, and emission reserves
  // at most a third. Require substantial headroom on both paths.
  CHECK(replay.used < (contact ? 1'000'000'000 : 350'000'000));
  if (!strcmp(argv[4], "-")) {
    puts("arm\trow\ttips\tterms");
    size_t index{};
    for (const auto& p : menu.primitives) {
      printf("%s\t%zu\t", argv[3], index++);
      for (size_t j = 0; j < p.count; ++j) {
        const auto v = menu.labels[p.first + j];
        if (j < p.index) printf("%s%zu", j ? "," : "", size_t(v.tip));
        else printf("%s%zu:%zu", j == p.index ? "\t" : ",", size_t(v.block), size_t(v.tip));
      }
      putchar('\n');
    }
    return 0;
  }
  replay.limit = 200'000'000'000;
  in = fopen(argv[4], "r");
  CHECK(in);
  size_t triples{};
  printf("arm\tx\ty\tz\trepeated_ref\trepeated_alt\tcontrasts\twedge\tpriced\tfacet\tcompetitive"
         "\tsampled_facet\tsampled_competitive\tranked\temitted\n");
  while (fgets(line, sizeof(line), in)) {
    char id[32]{}, terms[1024]{};
    unsigned active{};
    if (sscanf(line, "%31s", id) != 1 || strcmp(id, "d1")) continue;
    CHECK(sscanf(line, "%*s %*s %u %*s %1023s", &active, terms) == 2);
    if (active != 1) continue;
    target t{};
    char extra{};
    if (sscanf(terms, "%llu:%*u,%llu:%*u,%llu:%*u%c", t.site, t.site + 1, t.site + 2, &extra) != 3) continue;
    for (size_t i = 0; i < 2; ++i)
      for (size_t j = i + 1; j < 3; ++j)
        if (t.site[i] > t.site[j]) { auto v = t.site[j]; t.site[j] = t.site[i]; t.site[i] = v; }
    CHECK(t.site[0] < t.site[1] && t.site[1] < t.site[2]);
    t.viable = true;
    bool repeated_ref = true, repeated_alt = true;
    for (auto x : t.site) {
      CHECK(x && x <= n);
      const auto& col = s.input.columns[x - 1];
      repeated_ref &= col.size < s.input.leaves;
      unsigned count[9]{};
      bool repeated{};
      for (size_t j = 0; j < col.size; ++j) {
        const auto [tip, mask] = col.deviations[j];
        repeated |= ++count[mask] >= 2;
      }
      repeated_alt &= repeated;
      bool found{};
      for (auto q : s.splits) found |= s.cols[q.id].site == x;
      t.viable &= found;
    }
    if (t.viable) inspect(s, t, live);
    printf("%s\t%llu\t%llu\t%llu\t%d\t%d\t%d\t%d\t%d\t%d\t%d\t%d\t%d\t%d\t%d\n", argv[3],
           t.site[0], t.site[1], t.site[2], repeated_ref, repeated_alt, t.viable, t.wedge, t.priced, t.facet_match,
           t.evidence, t.sampled, t.residual, t.ranked, t.emitted);
    ++triples;
  }
  CHECK(!ferror(in) && triples == 143);
  fclose(in);
  return 0;
}
