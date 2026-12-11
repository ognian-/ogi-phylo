#include "../../src/topology_certify_refinement.hpp"

#include <stdio.h>
#include <stdlib.h>

namespace {

using namespace matsen;
using namespace matsen::topology_certify_detail;

void check(bool passed, const char* expression, int line) {
  if (passed) return;
  fprintf(stderr, "topology refinement at line %d: %s\n", line, expression);
  exit(1);
}

#define CHECK(expression) check(bool(expression), #expression, __LINE__)

constexpr size_t taxa_count = 5, site_count = 7;
constexpr unsigned full = (1u << taxa_count) - 1;
constexpr uint8_t bases[site_count][taxa_count + 1] = {
  {0, 0, 1, 1, 0, 0},
  {2, 1, 2, 3, 0, 2},
  {3, 3, 3, 3, 3, 0},
  {1, 1, 1, 1, 1, 1},
  {0, 0, 1, 1, 0, 0},
  {1, 3, 0, 3, 1, 3},
  {1, 3, 1, 0, 1, 1}
};

struct observations {
  topology_bound_deviation rows[site_count][taxa_count]{};
  topology_bound_column columns[site_count]{};

  observations() {
    for (size_t site = 0; site < site_count; ++site) {
      auto& column = columns[site];
      column.deviations = rows[site];
      column.reference_mask = uint8_t(1u << bases[site][taxa_count]);
      for (size_t leaf = 0; leaf < taxa_count; ++leaf) {
        if (bases[site][leaf] == bases[site][taxa_count]) continue;
        rows[site][column.size++] = {leaf, uint8_t(1u << bases[site][leaf])};
      }
    }
  }

  topology_bound_input input() const noexcept { return {columns, site_count, taxa_count}; }
};

struct choice {
  uint32_t clades{};
  unsigned cost[site_count][4]{};
};

struct pool { choice rows[105]{}; size_t count{}; };

// Generate rooted binary trees by subset bipartitions and score all
// four root states. This is independent of the native leaf-insertion
// enumeration and Fitch masks.
class oracle {
  pool entries_[full + 1]{};

 public:
  oracle() {
    for (unsigned subset = 1; subset <= full; ++subset) {
      auto& out = entries_[subset];
      if (!(subset & (subset - 1))) {
        const auto rank = unsigned(__builtin_ctz(subset));
        auto& row = out.rows[out.count++];
        for (size_t site = 0; site < site_count; ++site)
          for (unsigned state = 0; state < 4; ++state)
            row.cost[site][state] = state == bases[site][rank] ? 0 : 100;
        continue;
      }
      const auto anchor = subset & (~subset + 1);
      for (unsigned left = (subset - 1) & subset; left; left = (left - 1) & subset) {
        if (!(left & anchor)) continue;
        const auto& a = entries_[left];
        const auto& b = entries_[subset ^ left];
        for (size_t i = 0; i < a.count; ++i) {
          for (size_t j = 0; j < b.count; ++j) {
            CHECK(out.count < 105);
            auto& row = out.rows[out.count++];
            row.clades = a.rows[i].clades | b.rows[j].clades | (uint32_t{1} << subset);
            for (size_t site = 0; site < site_count; ++site) {
              for (unsigned state = 0; state < 4; ++state) {
                row.cost[site][state] = minimum(a.rows[i], site, state) + minimum(b.rows[j], site, state);
              }
            }
          }
        }
      }
    }
    CHECK(entries_[full].count == 105);
  }

  void verify(topology_bound_input input, const uint64_t* required, size_t required_count,
              const uint64_t* forbidden, size_t forbidden_count) const {
    uint32_t need = 0, reject = 0;
    for (size_t i = 0; i < required_count; ++i) need |= uint32_t{1} << required[i];
    for (size_t i = 0; i < forbidden_count; ++i) reject |= uint32_t{1} << forbidden[i];
    unsigned best = 100;
    uint64_t possible = 0, feasible = 0;
    for (size_t i = 0; i < entries_[full].count; ++i) {
      const auto& row = entries_[full].rows[i];
      if ((row.clades & need) != need) continue;
      ++possible;
      if (row.clades & reject) continue;
      ++feasible;
      unsigned score = 0;
      for (size_t site = 0; site < site_count; ++site)
        score += minimum(row, site, bases[site][taxa_count]);
      if (score < best) best = score;
    }
    constexpr uint64_t target = 16;
    topology_bound_meter work{10'000'000};
    memory_budget memory{1u << 20};
    topology_refinement_report report{};
    error err{};
    CHECK(prove_topology_refinements(input, {required, required_count, forbidden, forbidden_count, 1},
                                     target, memory, work, report, err));
    CHECK(err.code == errc::none && work.stop == topology_bound_stop::none && !memory.current());
    CHECK(report.complete && report.possible_available && report.tested == report.possible);
    CHECK(report.possible == ((need & reject) ? 0 : possible));
    CHECK(report.feasible == feasible && report.minimum_available == (feasible != 0));
    CHECK(report.target_excluded == (!feasible || best > target));
    CHECK(!feasible || report.minimum == best);
  }

 private:
  static unsigned minimum(const choice& row, size_t site, unsigned state) {
    unsigned smallest = 1000;
    for (unsigned child = 0; child < 4; ++child) {
      const auto cost = row.cost[site][child] + (state != child);
      if (cost < smallest) smallest = cost;
    }
    return smallest;
  }
};

void bounded_controls(topology_bound_input input) {
  constexpr uint64_t target = 16, bytes = 1u << 20;
  topology_bound_meter work{10'000'000};
  memory_budget memory{bytes};
  topology_refinement_report report{};
  error err{};
  CHECK(prove_topology_refinements(input, {}, target, memory, work, report, err));
  CHECK(report.complete && work.used > 1);
  topology_bound_meter cutoff{work.used - 1};
  CHECK(!prove_topology_refinements(input, {}, target, memory, cutoff, report, err));
  CHECK(cutoff.stop == topology_bound_stop::work_limit && err.code == errc::none);
  CHECK(!report.complete && !report.minimum_available && !report.target_excluded);

  topology_bound_meter remaining{10'000'000};
  memory_budget small{1};
  CHECK(!prove_topology_refinements(input, {}, target, small, remaining, report, err));
  CHECK(err.code == errc::resource_limit && !report.complete && !report.minimum_available);

  err = {};
  CHECK(prove_topology_refinements({nullptr, 0, 20}, {}, target, memory, remaining, report, err));
  CHECK(!report.complete && !report.possible_available && !report.target_excluded);

  const topology_bound_deviation change{0, 2};
  const topology_bound_column one{&change, 1, 1};
  CHECK(prove_topology_refinements({&one, 1, 1}, {}, 0, memory, remaining, report, err));
  CHECK(report.possible == 1 && report.minimum_available && report.minimum == 1 &&
        report.target_excluded);

  constexpr uint64_t site = 1;
  {
    buffer<uint64_t> masks{memory};
    CHECK(topology_refinement_site_masks(input, &site, 1, memory, remaining, masks, err));
    CHECK(masks.size() == 1 && masks[0] == 12);
  }

  uint64_t ladder[62 * 2]{};
  uint64_t narrow[62]{};
  for (size_t i = 0; i < 62; ++i) {
    narrow[i] = (uint64_t{1} << (i + 2)) - 1;
    ladder[i * 2] = narrow[i];
  }
  CHECK(prove_topology_refinements({nullptr, 0, 64}, {ladder, 62, nullptr, 0, 2},
                                   0, memory, remaining, report, err));
  CHECK(report.minimum_available && report.possible == 1 && report.minimum == 0 &&
        report.maximum_arity == 2 && !report.target_excluded);
  CHECK(prove_topology_refinements({nullptr, 0, 64}, {narrow, 62, nullptr, 0, 1},
                                   0, memory, remaining, report, err));
  CHECK(report.minimum_available && report.possible == 1 && report.minimum == 0);
  ladder[1] = 1;
  CHECK(!prove_topology_refinements({nullptr, 0, 64}, {ladder, 62, nullptr, 0, 2},
                                    0, memory, remaining, report, err));
  CHECK(err.code == errc::invalid_graph && !report.complete);
}

void cached_large_scaffold() {
  constexpr size_t leaves = 64, sites = 12;
  constexpr topology_bound_deviation deviations[]{{0, 2}, {59, 2}, {60, 2}};
  topology_bound_column columns[sites]{};
  for (auto& column : columns) column = {deviations, 3, 1};
  const topology_bound_input input{columns, sites, leaves};

  // The forced ladder shares one costful response across all refinements
  // of the six root pieces. The ladder's only C leaf costs one change
  // when its root is A, and costs at least two when its root is C.
  uint64_t ladder[58 * 2]{};
  for (size_t i = 0; i < 58; ++i) ladder[i * 2] = (uint64_t{1} << (i + 2)) - 1;
  constexpr uint64_t pair[]{(uint64_t{1} << 59) | (uint64_t{1} << 60), 0};
  constexpr uint64_t target = 2 * sites;
  for (size_t forbidden = 0; forbidden <= 1; ++forbidden) {
    topology_refinement_report report{};
    memory_budget memory{1u << 20};
    // Rescoring all full trees would charge over one million units just
    // for the active columns of the 840 refinements that avoid the pair.
    topology_bound_meter work{700'000};
    error err{};
    CHECK(prove_topology_refinements(input, {ladder, 58, pair, forbidden, 2},
                                     target, memory, work, report, err));
    CHECK(err.code == errc::none && work.stop == topology_bound_stop::none && !memory.current());
    CHECK(report.complete && report.possible_available && report.minimum_available);
    CHECK(report.active_columns == sites && report.maximum_arity == 6);
    CHECK(report.possible == 945 && report.tested == 945 && report.feasible == (forbidden ? 840 : 945));
    // Connecting the two outside C leaves costs one change exactly when
    // they form a clade. Banning that clade forces a third change.
    CHECK(report.minimum == (forbidden ? 3 : 2) * sites && report.target_excluded == bool(forbidden));
  }
}

} // namespace

int main() {
  observations fixture;
  oracle independently;
  independently.verify(fixture.input(), nullptr, 0, nullptr, 0);
  for (uint64_t a = 1; a < full; ++a) {
    if (__builtin_popcountll(a) < 2) continue;
    for (uint64_t b = 1; b < full; ++b) {
      if (__builtin_popcountll(b) < 2) continue;
      const uint64_t required[]{a, b};
      independently.verify(fixture.input(), required, 2, nullptr, 0);
      independently.verify(fixture.input(), required, 1, &b, 1);
    }
  }
  bounded_controls(fixture.input());
  cached_large_scaffold();
}
