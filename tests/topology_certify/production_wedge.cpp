#include "../../src/topology_certify_wedge.hpp"

#include <stdio.h>
#include <stdlib.h>

namespace {
using namespace matsen;
using namespace matsen::larch3::topology_receipt_detail;

void check(bool result, const char* text, int line) {
  if (result) return;
  fprintf(stderr, "production wedge test %d: %s\n", line, text);
  exit(1);
}
#define CHECK(x) check(bool(x), #x, __LINE__)

// The reference 000, six tips 001..110 and tip 200. Columns 1 and 4
// are aliases under a relabeling of all states. Two checked pairs meet
// at the expensive copy, yet the winning triple must use the cheap one.
void wedge() {
  const topology_bound_deviation x[]{{3, 2}, {4, 2}, {5, 2}, {6, 4}};
  const topology_bound_deviation y[]{{1, 2}, {2, 2}, {5, 2}};
  const topology_bound_deviation z[]{{0, 2}, {2, 2}, {4, 2}};
  const topology_bound_deviation alias[]{{3, 4}, {4, 4}, {5, 4}, {6, 1}};
  const topology_bound_column cols[]{{x, 4, 1}, {y, 3, 1}, {z, 3, 1}, {alias, 4, 8}};
  const topology_bound_input input{cols, 4, 7};
  memory_budget memory{1 << 24};
  topology_bound_meter work{1'000'000};
  error err{};
  topology_weighted_bank weights{memory};
  CHECK(initialize_topology_weighted(input, weights, memory, work, err));
  const uint64_t support[]{1, 2};
  CHECK(price_topology_weighted_projection(input, support, 2, weights, memory, work, err));
  wide_recipe rows{memory}, out{memory};
  CHECK(rows.primitives.push({hybrid_kind::weight, 0}, err));
  CHECK(rows.primitives.push({hybrid_kind::diversity, 1, 0, 2}, err));
  CHECK(rows.labels.push({1, 1}, err) && rows.labels.push({3, 1}, err));
  const double prices[]{5, 0.4, 0.4, 0.4};
  wedge_report report{};
  CHECK(discover_wedges(input, prices, 4, rows, weights, 0, 1, 1, memory, work, out, report, err));
  CHECK(report.checked == 1 && report.offered == 1 && out.primitives.size() == 1);
  CHECK(out.labels.size() == 3 && out.primitives[0].index == 3);
  for (size_t j = 0; j < 3; ++j) CHECK(out.labels[j].block == j + 2 && out.labels[j].tip == 1);
  topology_structure_bank structure{memory};
  hybrid_bank bank{memory};
  CHECK(build_hybrid_rows(input, structure, weights, out.primitives.data(), 1, out.labels.data(), 3,
                          memory, work, bank, err));
  CHECK(bank.rows.size() == 1 && bank.rows[0].rhs == 3);
  CHECK(rows.primitives.push({hybrid_kind::diversity, 3, 2, 3}, err));
  for (const auto& label : out.labels) CHECK(rows.labels.push(label, err));
  wide_recipe again{memory};
  CHECK(discover_wedges(input, prices, 4, rows, weights, 0, 6, 2, memory, work, again, report, err));
  CHECK(!report.offered && again.primitives.empty());
  topology_bound_meter capped{1};
  CHECK(!discover_wedges(input, prices, 4, rows, weights, 0, 6, 2, memory, capped, again, report, err));
  CHECK(capped.stop == topology_bound_stop::work_limit && again.primitives.empty());
}
} // namespace

int main() {
  wedge();
  return 0;
}
