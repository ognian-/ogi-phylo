#include "../../src/topology_certify_arrangements.hpp"

#include <stdio.h>
#include <stdlib.h>

namespace {

using namespace matsen;

void check(bool passed, const char* expression, int line) {
  if (passed) return;
  fprintf(stderr, "named arrangement scope at line %d: %s\n", line, expression);
  exit(1);
}

#define CHECK(expression) check(bool(expression), #expression, __LINE__)

void binary_projection(topology_counted_block& out, uint64_t side, size_t named,
                        memory_budget& memory, topology_bound_meter& work, error& err) {
  constexpr uint64_t rows[]{0, 1};
  CHECK(count_topology_packed_rows(rows, 2, 1, memory, work, out, err));
  for (size_t i = 0; i < named; ++i)
    CHECK(out.names_to_row.push(i < 64 ? (side >> i) & 1 : 0, err));
  CHECK(out.names_to_row.push(0, err));
}

void covering_arrangements() {
  memory_budget memory{4 * 1024 * 1024};
  topology_bound_meter work{10'000'000};
  error err{};
  topology_counted_block ab{memory}, ac{memory}, cd{memory};
  binary_projection(ab, 3, 65, memory, work, err);
  binary_projection(ac, 5, 65, memory, work, err);
  binary_projection(cd, 12, 65, memory, work, err);
  topology_arrangement_cover first{memory}, second{memory}, joined{memory};
  topology_near_floor_report report{};

  CHECK(cover_topology_arrangements(ab, 1, 1, 1, {}, memory, work, first, report, err));
  CHECK(first.complete && report.complete && first.mask_words == 2 && first.cases.size() == 1);
  CHECK(first.scope(0).required_count == 1 && first.scope(0).required[0] == 3 && first.scope(0).required[1] == 0);
  CHECK(cover_topology_arrangements(ac, 1, 1, 1, {}, memory, work, second, report, err));
  CHECK(second.complete && second.cases.size() == 1 && second.scope(0).required[0] == 5);
  CHECK(join_topology_arrangements(first, second, memory, work, joined, err));
  CHECK(joined.complete && joined.cases.empty() && joined.crossed == 1);

  CHECK(cover_topology_arrangements(cd, 1, 1, 1, {}, memory, work, second, report, err));
  CHECK(join_topology_arrangements(first, second, memory, work, joined, err));
  CHECK(joined.complete && joined.cases.size() == 1 && joined.scope(0).required_count == 2);
  CHECK(joined.scope(0).required[0] == 3 && joined.scope(0).required[2] == 12);

  constexpr uint64_t within_junction[]{7, 0};
  const topology_network_scope required{within_junction, nullptr, 1, 0};
  CHECK(cover_topology_arrangements(ab, 1, 1, 1, required, memory, work, first, report, err));
  CHECK(first.complete && first.cases.size() == 1 && first.scope(0).required_count == 2);
  CHECK(first.scope(0).required[0] == 3 && first.scope(0).required[2] == 7);

  constexpr uint64_t positive[]{3, 0};
  const topology_network_scope forbidden{nullptr, positive, 0, 1};
  CHECK(cover_topology_arrangements(ab, 1, 1, 1, forbidden, memory, work, first, report, err));
  CHECK(first.complete && first.cases.empty() && first.crossed == 1);

  topology_arrangement_limits capped{};
  capped.cases = 0;
  CHECK(cover_topology_arrangements(ab, 1, 1, 1, {}, memory, work, first, report, err, capped));
  CHECK(!first.complete && first.capped && first.cases.empty());
  CHECK(join_topology_arrangements(first, second, memory, work, joined, err));
  CHECK(!joined.complete && joined.capped);
}

void clone_relaxation() {
  memory_budget memory{4 * 1024 * 1024};
  topology_bound_meter work{10'000'000};
  error err{};
  topology_counted_block block{memory};
  constexpr uint64_t rows[]{0, 1, 2};
  constexpr uint64_t named[]{0, 1, 2, 2, 2, 0}; // Final rank is the UA.
  CHECK(count_topology_packed_rows(rows, 3, 1, memory, work, block, err));
  for (const auto rank : named) CHECK(block.names_to_row.push(rank, err));

  topology_arrangement_cover expanded{memory}, relaxed{memory};
  topology_near_floor_report report{};
  CHECK(cover_topology_arrangements(block, 1, 2, 3, {}, memory, work, expanded, report, err));
  CHECK(expanded.complete && !expanded.relaxed && !expanded.cases.empty());
  CHECK(report.complete && report.repeated_families == 3);

  topology_arrangement_limits limits{};
  limits.clone_assignments = 1;
  CHECK(cover_topology_arrangements(block, 1, 2, 3, {}, memory, work, relaxed, report, err, limits));
  CHECK(relaxed.complete && relaxed.relaxed && !relaxed.cases.empty());
  for (size_t i = 0; i < expanded.cases.size(); ++i) {
    const auto exact = expanded.scope(i);
    bool covered{};
    for (size_t j = 0; j < relaxed.cases.size(); ++j) {
      const auto broad = relaxed.scope(j);
      bool contains = true;
      for (size_t k = 0; k < broad.required_count; ++k) {
        bool seen{};
        for (size_t l = 0; l < exact.required_count; ++l) seen |= broad.required[k] == exact.required[l];
        contains &= seen;
      }
      covered |= contains;
    }
    CHECK(covered);
  }
}

} // namespace

int main() {
  covering_arrangements();
  clone_relaxation();
}
