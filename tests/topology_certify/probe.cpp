#include "../../src/topology_certify_growth.hpp"

#include <stdio.h>

namespace {
using namespace matsen;
using namespace matsen::larch3::topology_receipt_detail;

#define CHECK(x)                                                                                           \
  do {                                                                                                     \
    if (!(x)) {                                                                                            \
      fprintf(stderr, "probe %d: %s\n", __LINE__, #x);                                                      \
      return false;                                                                                        \
    }                                                                                                      \
  } while (false)

bool check() {
  // Together with the reference, the words are 000, 001, 110 and 111.
  // The cheap floor is 3, equal to the sum of singleton costs. The two
  // unit-connected pairs need a connector of length two, giving 4.
  const topology_bound_deviation x[]{{1, 2}, {2, 2}}, y[]{{0, 2}, {2, 2}};
  const topology_bound_column columns[]{{x, 2, 1}, {x, 2, 1}, {y, 2, 1}};
  const topology_bound_input input{columns, 3, 3};
  const double prices[]{0.25, 0, 0};
  memory_budget memory;
  topology_bound_meter work{1000000};
  error err{};
  wide_recipe rows{memory}, cheap{memory}, probe{memory}, deleted{memory};
  growth_report report{};
  CHECK(rows.labels.push({1, 1}, err) && rows.labels.push({3, 1}, err));
  CHECK(rows.primitives.push({hybrid_kind::diversity, 1, 0, 2}, err));
  CHECK(rows.selection.push({0, {1, 1}}, err));
  CHECK(exchange_growth(input, prices, 3, rows, 0, 16, memory, work, cheap, report, err));
  CHECK(!report.connector_probes);
  for (const auto& p : cheap.primitives) CHECK(p.kind == hybrid_kind::diversity && p.count == 2);

  // The second site is the cheaper member of the repeated pattern.
  CHECK(exchange_growth(input, prices, 3, rows, 0, 1, memory, work, probe, report, err, 1));
  CHECK(report.connector_probes == 1 && report.offered == 1 && probe.primitives.size() == 1);
  const auto& p = probe.primitives[0];
  CHECK(p.kind == hybrid_kind::connector && p.index == 1 && p.count == 3);
  for (size_t j = 0; j < 3; ++j) CHECK(probe.labels[j].block == j + 1);
  CHECK(probe.selection.push({0, {1, 1}}, err));

  // The paid connector itself can seed a deletion. Its first deletion
  // already has the full distinct-word debit and uses the ordinary kind.
  CHECK(exchange_growth(input, prices, 3, probe, 0, 1, memory, work, deleted, report, err, 1));
  CHECK(report.connector_probes == 1 && report.offered == 1 && deleted.primitives.size() == 1);
  CHECK(deleted.primitives[0].kind == hybrid_kind::diversity && deleted.primitives[0].index == 1);
  CHECK(deleted.labels.size() == 2 && deleted.labels[0].block == 2 && deleted.labels[1].block == 3);
  CHECK(rows.primitives.push({hybrid_kind::connector, 1, rows.labels.size(), 3}, err));
  for (const auto& v : probe.labels) CHECK(rows.labels.push(v, err));
  wide_recipe again{memory};
  CHECK(exchange_growth(input, prices, 3, rows, 0, 16, memory, work, again, report, err, 8));
  for (const auto& v : again.primitives) CHECK(v.count != 3);
  topology_bound_meter limited{1};
  wide_recipe stop{memory};
  CHECK(!exchange_growth(input, prices, 3, rows, 0, 1, memory, limited, stop, report, err, 1));
  CHECK(limited.stop == topology_bound_stop::work_limit && stop.primitives.empty());
  return true;
}
} // namespace

int main() { return check() ? 0 : 1; }
