#include "../../src/topology_certify_arrangement_cuts.hpp"

#include <stdio.h>
#include <stdlib.h>

namespace {

using namespace matsen;

void check(bool passed, const char* expression, int line) {
  if (passed) return;
  fprintf(stderr, "arrangement cut deduction at line %d: %s\n", line, expression);
  exit(1);
}

#define CHECK(expression) check(bool(expression), #expression, __LINE__)

void common_and_excluded_masks() {
  memory_budget memory{4 * 1024 * 1024};
  topology_bound_meter work{10'000};
  error err{};
  topology_arrangement_cover cover{memory};
  cover.names = 66;
  cover.mask_words = 2;
  cover.complete = cover.relaxed = true;
  CHECK(cover.required.push(3, err) && cover.required.push(0, err));
  CHECK(cover.forbidden.push(5, err) && cover.forbidden.push(0, err));

  constexpr uint64_t alternatives[]{3, 0, 7, 0, 7, 1, 3, 0, 3, 1, 7, 1};
  for (const auto word : alternatives) CHECK(cover.masks.push(word, err));
  CHECK(cover.cases.push({0, 3}, err) && cover.cases.push({6, 3}, err));

  // The {2,64} cut crosses a different required cut in each case. The
  // {0,1,2} cut can occur in the first case, and {0,2} is already barred.
  constexpr uint64_t candidates[]{4, 1, 7, 0, 5, 0, 4, 1};
  topology_arrangement_cuts result{memory};
  CHECK(derive_topology_arrangement_cuts(cover, 2, candidates, 4, work, result, err));
  CHECK(result.complete && !result.excluded && result.required.size() == 2 && result.forbidden.size() == 2);
  CHECK(result.required[0] == 7 && result.required[1] == 1);
  CHECK(result.forbidden[0] == 4 && result.forbidden[1] == 1);

  cover.capped = true;
  CHECK(derive_topology_arrangement_cuts(cover, 2, candidates, 4, work, result, err));
  CHECK(!result.complete && !result.excluded && result.required.empty() && result.forbidden.empty());

  cover.capped = false;
  cover.cases.clear();
  CHECK(derive_topology_arrangement_cuts(cover, 2, nullptr, 0, work, result, err));
  CHECK(result.complete && result.excluded && result.required.empty() && result.forbidden.empty());
}

} // namespace

int main() { common_and_excluded_masks(); }
