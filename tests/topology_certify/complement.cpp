#include "../../src/topology_certify_complement.hpp"

#include <stdio.h>
#include <stdlib.h>

namespace {
using namespace matsen;
using namespace matsen::topology_certify_detail;

void check(bool passed, const char* expression, int line) {
  if (passed) return;
  fprintf(stderr, "topology certification complement at line %d: %s\n", line, expression);
  exit(1);
}
#define CHECK(expression) check(bool(expression), #expression, __LINE__)

template<size_t Width, size_t Tips> struct fixture {
  topology_bound_deviation deviations[Width][Tips]{};
  topology_bound_column columns[Width]{};
  explicit fixture(const unsigned (&genomes)[Tips]) noexcept {
    for (size_t site = 0; site < Width; ++site) {
      auto& column = columns[site];
      column.deviations = deviations[site];
      column.reference_mask = uint8_t(1u << ((genomes[0] >> (2 * site)) & 3));
      for (size_t leaf = 0; leaf < Tips; ++leaf) {
        const auto mask = uint8_t(1u << ((genomes[leaf] >> (2 * site)) & 3));
        if (mask != column.reference_mask) deviations[site][column.size++] = {leaf, mask};
      }
    }
  }
  topology_bound_input input() const noexcept { return {columns, Width, Tips}; }
};

} // namespace

int main() {
  constexpr uint64_t full_work = 10'000'000, byte_limit = uint64_t{1} << 20;
  memory_budget memory{byte_limit};
  error problem{};
  buffer<topology_complement_component> proof{memory};
  topology_complement_report report{};

  // Three pairwise incompatible binary partitions retain a triangle in
  // the residual cover. The eight distinct genotypes strengthen its charge.
  constexpr unsigned cube[]{0, 1, 4, 5, 16, 17, 20, 21};
  fixture<3, 8> triangle{cube};
  topology_bound_meter triangle_work{full_work};
  CHECK(prove_topology_complement_components(triangle.input(), nullptr, memory, triangle_work, proof, report, problem));
  CHECK(report.complete && report.singleton_floor == 3 && report.cover_floor == 2 && report.surplus == 2);
  CHECK(report.conflict_edges == 3 && report.lower == 7 && proof.size() == 1);
  CHECK(proof[0].genotypes == 8 && proof[0].count == 3 && proof[0].hamming_components == 1);

  const uint8_t partial_columns[]{1, 0, 1};
  topology_bound_meter partial_work{full_work};
  CHECK(prove_topology_complement_components(triangle.input(), partial_columns, memory, partial_work, proof, report, problem));
  CHECK(report.complete && report.lower == 3 && report.cover_floor == 1 && proof.empty());

  // These eight observed genotypes have two unit-edge components and
  // a common one-step connector. The extra vertex is needed at score 8.
  constexpr unsigned two_islands[]{8, 72, 277, 281, 329, 337, 341, 345};
  fixture<5, 8> islands{two_islands};
  topology_bound_meter islands_work{full_work};
  CHECK(prove_topology_complement_components(islands.input(), nullptr, memory, islands_work, proof, report, problem));
  CHECK(report.complete && report.singleton_floor == 6 && report.cover_floor == 1 && report.lower == 8);
  CHECK(proof.size() == 1 && proof[0].genotypes == 8 && proof[0].count == 5 && proof[0].one_connector);
  CHECK(proof[0].hamming_components == 2 && proof[0].connector_floor == 8 && proof[0].surplus == 1);
  for (size_t site = 0; site < 5; ++site) CHECK(proof[0].sites[site] == site + 1);

  // None of the unseen genomes touches all three observed components.
  // The score needs at least two extra vertices beyond the six observed.
  constexpr unsigned three_islands[]{0, 1, 4, 17, 69, 80};
  fixture<4, 6> separated{three_islands};
  topology_bound_meter separated_work{full_work};
  CHECK(prove_topology_complement_components(separated.input(), nullptr, memory, separated_work,
                                              proof, report, problem));
  CHECK(report.complete && report.singleton_floor == 4 && report.cover_floor == 2 && report.lower == 7);
  CHECK(proof.size() == 1 && proof[0].genotypes == 6 && proof[0].hamming_components == 3);
  CHECK(!proof[0].one_connector && proof[0].connector_floor == 7 && proof[0].surplus == 1);

  topology_bound_meter limited{islands_work.used - 1};
  CHECK(!prove_topology_complement_components(islands.input(), nullptr, memory, limited, proof, report, problem));
  CHECK(!report.complete && report.lower == 0 && limited.stop == topology_bound_stop::work_limit);
}
