#include "../../src/topology_certify_spread.hpp"
#include <stdio.h>
#include <stdlib.h>

namespace {
using namespace matsen;
using namespace matsen::larch3::topology_receipt_detail;

void check(bool ok, const char* text, int line) {
  if (ok) return;
  fprintf(stderr, "spread test %d: %s\n", line, text);
  exit(1);
}
#define CHECK(expression) check(bool(expression), #expression, __LINE__)

constexpr topology_bound_deviation a[]{{0, 2}, {1, 2}}, b[]{{0, 2}, {2, 2}};
constexpr topology_bound_column cols[]{{a, 2, 1}, {b, 2, 1}, {b, 2, 1}, {a, 2, 1}};
constexpr topology_bound_input input{cols, 4, 4};

void transfers() {
  memory_budget memory{1 << 20};
  hybrid_bank bank{memory};
  bank.sites = 4;
  bank.columns = 5;
  error err{};
  // Only 0 -> 1 is admissible. Column 2 has a negative incidence and
  // column 3 cannot replace site 0 in the tight second row.
  const hybrid_coefficient terms[]{{0, 1}, {1, 1}, {2, 1}, {3, 1},
                                   {0, 1}, {1, 1}, {2, 1}, {4, -1}, {0, 1}, {2, -1}};
  for (auto v : terms) CHECK(bank.coefficients.push(v, err));
  CHECK(bank.rows.push({0, 4, 3}, err));
  CHECK(bank.rows.push({4, 4, 2}, err));
  CHECK(bank.rows.push({8, 2, 0}, err));
  buffer<double> point{memory, true};
  CHECK(point.resize(5, err));
  point[0] = 3;
  point[4] = 1;
  spread_bank prices{memory};
  topology_bound_meter work{1'000'000};
  CHECK(prices.begin(input, bank, point, 1, memory, work, err));
  CHECK(prices.count == 2 && prices.transfers == 1 && prices.cursor == 2);
  CHECK(prices.points[0] == 3 && prices.spread()[0] == 2 && prices.spread()[1] == 1);
  CHECK(prices.spread()[2] == 0 && prices.spread()[3] == 0);
  CHECK(point[0] == 3 && point[4] == 1);
  topology_bound_meter short_run{work.used - 1};
  spread_bank other{memory};
  CHECK(!other.begin(input, bank, point, 1, memory, short_run, err));
  CHECK(short_run.stop == topology_bound_stop::work_limit && !other.count);
  memory_budget tiny{1};
  spread_bank small{tiny};
  CHECK(!small.begin(input, bank, point, 1, tiny, work, err));
  CHECK(err.code == errc::resource_limit && !small.count);
}

void complementary() {
  memory_budget memory{1 << 20};
  topology_bound_meter work{1'000'000};
  hybrid_bank bank{memory};
  bank.sites = bank.columns = 4;
  buffer<double> point{memory, true};
  error err{};
  CHECK(point.resize(4, err));
  spread_bank prices{memory};
  CHECK(!prices.respond(work, err));
  err = {};
  for (size_t j = 0; j < 3; ++j) {
    for (size_t k = 0; k < 4; ++k) point[k] = (k % 2 == j) ? 0.5 : 0.;
    CHECK(prices.begin(input, bank, point, j + 1, memory, work, err));
  }
  CHECK(prices.count == 6 && prices.cursor == 0);
  wide_recipe batch{memory};
  buffer<unsigned> scores{memory, true};
  for (size_t i = 0; i < 2; ++i) {
    CHECK(batch.primitives.push({hybrid_kind::shape, 4, batch.labels.size(), 6}, err));
    for (size_t k = 0; k < 4; ++k) CHECK(batch.labels.push({0, k}, err));
    CHECK(batch.labels.push({1 + i, 1}, err));
    CHECK(batch.labels.push({3 + i, 1}, err));
    CHECK(scores.push(1, err));
  }
  CHECK(prices.observe(batch, scores, work, err));
  CHECK(prices.proposals[0].gap[0] == 0 && prices.proposals[0].gap[2] == 1);
  CHECK(prices.proposals[1].gap[0] == 1 && prices.proposals[1].gap[2] == 0);
  CHECK(prices.respond(work, err));
  CHECK(prices.complementary == 1 && prices.votes == 2);
  CHECK(prices.reply[0] > prices.reply[1] && prices.reply[1] > 0);
  // Keep the last three passes. An old generation's rows cannot vote again.
  point[0] = 0.25;
  CHECK(prices.begin(input, bank, point, 4, memory, work, err));
  CHECK(prices.count == 6 && prices.cursor == 2 && prices.proposals.empty());
  CHECK(prices.points[0] == 0.25 && prices.spread()[0] == 0.25);
  CHECK(prices.points[2 * 4 + 1] == 0.5);
  CHECK(prices.respond(work, err));
  CHECK(prices.complementary == 1 && prices.votes == 2);
  batch.labels[4].block = 0;
  CHECK(!prices.observe(batch, scores, work, err));
  CHECK(err.code == errc::invalid_graph);
}
} // namespace

int main() {
  transfers();
  complementary();
  return 0;
}
