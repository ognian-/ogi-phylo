#include <larch3/topology_certify.hpp>

#include <stdio.h>
#include <stdlib.h>

namespace {

using namespace matsen;

void check(bool passed, const char* expression, int line) {
  if (passed) return;
  fprintf(stderr, "topology certification backbone at line %d: %s\n", line, expression);
  exit(1);
}

#define CHECK(expression) check(bool(expression), #expression, __LINE__)

struct mixed_fixture {
  static constexpr size_t leaves = 5, sites = 5;
  topology_bound_deviation rows[sites][leaves]{};
  topology_bound_column columns[sites]{};

  mixed_fixture() {
    // Three identical binary columns and two identical trinary columns.
    // Together with fixed UA AAAAA, the six binary/trinary state pairs
    // all occur. On a two-part backbone the trinary cost is four per copy
    // and the binary cost is one per copy, for a feasible total of eleven.
    // With no binary split each binary copy pays at least two. The joint
    // pair needs five changes, so trinary copies then pay at least three,
    // or the binary copies pay at least three when the trinary cost is two.
    constexpr char data[leaves][sites + 1]{"AAACC", "AAAGG", "CCCAA", "CCCCC", "CCCGG"};
    for (size_t site = 0; site < sites; ++site) {
      auto& column = columns[site];
      column.deviations = rows[site];
      column.reference_mask = 1;
      for (size_t leaf = 0; leaf < leaves; ++leaf) {
        const char allele = data[leaf][site];
        if (allele == 'A') continue;
        rows[site][column.size++] = {leaf, uint8_t(allele == 'C' ? 2 : 4)};
      }
    }
  }

  topology_bound_input input() const noexcept { return {columns, sites, leaves}; }
};

} // namespace

int main() {
  constexpr uint64_t full_work = 10'000'000, memory_bytes = uint64_t{1} << 20;
  mixed_fixture fixture;
  memory_budget memory{memory_bytes};
  topology_bound_meter work{full_work};
  topology_mixed_report report{};
  topology_mixed_certificate proof{memory};
  error problem{};
  CHECK(prove_topology_mixed(fixture.input(), nullptr, {}, true, 16, memory, work, proof, report, problem));
  CHECK(report.completed && report.initial_lower == 10 && report.lower == 11);
  CHECK(!report.target_excluded && proof.splits.empty() && proof.cases.size() == 1);
  const auto& branch = proof.cases[0];
  CHECK(branch.site == 1 && branch.required == 0 && branch.target == 16);
  CHECK(branch.omission_floor == 11 && branch.presence_floor == 11 && branch.lower == 11);

  // The cut removes one charged operation from the complete traversal.
  // The open case cannot replace its parent floor until both child prices
  // are sealed. The resulting bound is still a valid partial receipt.
  CHECK(work.used > 1);
  memory_budget interrupted_memory{memory_bytes};
  topology_bound_meter interrupted{work.used - 1};
  topology_mixed_report partial{};
  topology_mixed_certificate partial_proof{interrupted_memory};
  CHECK(!prove_topology_mixed(fixture.input(), nullptr, {}, true, 16, interrupted_memory, interrupted,
                              partial_proof, partial, problem));
  CHECK(interrupted.stop == topology_bound_stop::work_limit && problem.code == errc::none);
  CHECK(partial.available && partial.lower == 10 && !partial.completed && !partial.target_excluded);
  CHECK(partial_proof.cases.empty());
}
