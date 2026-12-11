#include "../../src/topology_certify_pivot.hpp"

#include <stdio.h>
#include <stdlib.h>

namespace {

using namespace matsen;
using namespace matsen::topology_certify_detail;

void check(bool passed, const char* expression, int line) {
  if (passed) return;
  fprintf(stderr, "conditional connector pivot at line %d: %s\n", line, expression);
  exit(1);
}

#define CHECK(expression) check(bool(expression), #expression, __LINE__)

void check_rule_from_advisory_scope() {
  constexpr topology_bound_deviation ab[]{{0, 2}, {1, 2}};
  const topology_bound_column columns[]{{ab, 2, 1}, {ab, 2, 1}};
  constexpr topology_reprice_block blocks[]{{{{1, 2}, 2}, 2}};
  const topology_reprice_input input{{columns, 2, 4}, 3, blocks, 1};
  memory_budget memory{4 * 1024 * 1024};
  topology_bound_meter work{10'000'000};
  error err{};
  topology_reprice_result current{memory}, prior{memory};
  current.cutoff = 3;
  current.words = prior.words = 1;
  prior.cutoff = 2;
  prior.lower = 3;
  prior.excluded = true;
  CHECK(prior.forbidden.push(3, err));
  CHECK(prior.catalogues.push({0, 0, 1, 3}, err));

  topology_pivot_result pivot{memory};
  CHECK(discover_topology_pivot(input, current, prior, memory, work, pivot, err));
  CHECK(pivot.available && pivot.minimum == 2 && pivot.maximum == 3 && pivot.intrinsic == 2);
  CHECK(pivot.rule && pivot.network.exact_complete && pivot.network.exact_excluded && pivot.network.lower == 3);
  CHECK(pivot.required.empty() && pivot.forbidden.size() == 1 && pivot.forbidden[0] == 3);

  // The advisory assertion alone cannot establish a geometry implication.
  prior.forbidden[0] = 5;
  CHECK(discover_topology_pivot(input, current, prior, memory, work, pivot, err));
  CHECK(pivot.available && !pivot.rule && pivot.required.empty() && pivot.forbidden.empty());

  topology_pivot_limits limits{};
  limits.checks = 0;
  CHECK(discover_topology_pivot(input, current, prior, memory, work, pivot, err, limits));
  CHECK(pivot.available && pivot.capped && !pivot.rule);
}

} // namespace

int main() { check_rule_from_advisory_scope(); }
