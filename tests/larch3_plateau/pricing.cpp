#include "../native_dag_chart/fixture_graph.hpp"
#include "../../src/larch3_joint_pricing.hpp"

namespace {
using namespace native_chart_test;
using namespace matsen::larch3;
using namespace matsen::plateau_detail;
constexpr uint64_t cap = 10'000'000;

fixture make_literal(bool flat) {
  // All tips change the first column. The third is reference-invariant.
  // C at the second column is the reference, not the lowest encoded state.
  fixture f{"batch", "ACGTA", 12};
  add(f, 0, 1, 0);
  add(f, 1, 2, 0);
  add(f, 1, 3, 1);
  const char* names[]{"A","B","C","D","E","F","G","H"};
  const char* states[]{"CCGTA","CCGTC","CTGGT","CTGGA","CGGTA","CAGTC","CCGAT","CCGAA"};
  for (size_t j = 0; j < 8; ++j) {
    add(f, j < 4 ? 2 : 3, j + 4, j % 4);
    f.names[j + 4] = names[j];
    if (!flat) f.states[j + 4] = states[j];
  }
  return f;
}

void checked(bool value, const error& err) {
  if (!value) fprintf(stderr, "pricing failure %u: %s\n", unsigned(err.code), err.message);
  NC_CHECK(value);
}

void root_change() {
  stage = "a change at the root opens and closes the UA edge";
  fixture f{"UA", "A", 5};
  add(f, 0, 1, 0);
  add(f, 1, 2, 0);
  add(f, 1, 3, 1);
  add(f, 1, 4, 2);
  f.names[2] = "A"; f.names[3] = "B"; f.names[4] = "C";
  f.states[2] = f.states[3] = "C";
  memory_budget provider{8*mib}, memory{8*mib};
  graph literal;
  error err{};
  build_fixture(f, provider, literal, err);
  tree initial{memory};
  meter steps{.limit=cap, .problem=err};
  checked(initial.initialize(literal, steps), err);
  buffer<layout_node> layout{memory, true};
  buffer<uint64_t> links{memory, true};
  buffer<connector> changes{memory, true};
  for (size_t j = 0; j < 3; ++j) {
    NC_CHECK(layout.push({j + 2}, err));
    NC_CHECK(links.push(j, err));
  }
  NC_CHECK(layout.push({none, 0, 3}, err));
  NC_CHECK(layout.push({none, 0, 2}, err) && layout.push({none, 2, 2}, err));
  NC_CHECK(links.push(4, err) && changes.push({1, 3}, err));
  topology_bound_meter work{cap};
  joint_pricer bank{initial, memory, work, err, joint_bundle_pricing::check};
  uint64_t score{};
  checked(bank.price(layout, links, changes, score), err);
  NC_CHECK(score == 2 && bank.ua == 1);
  changes[0].root = 5;
  checked(bank.price(layout, links, changes, score), err);
  NC_CHECK(score == 1 && !bank.ua);
  changes[0].root = 3;
  checked(bank.price(layout, links, changes, score), err);
  NC_CHECK(score == 2 && bank.ua == 1 && bank.bank_hits == 1);
}

void exercise(bool flat) {
  memory_budget provider{16*mib}, memory{16*mib};
  graph literal;
  error err{};
  build_fixture(make_literal(flat), provider, literal, err);
  const auto original = fingerprint(literal);
  tree initial{memory};
  meter steps{.limit=cap, .problem=err};
  checked(initial.initialize(literal, steps), err);
  buffer<layout_node> layout{memory, true};
  buffer<uint64_t> links{memory, true};
  buffer<connector> changes{memory, true};
  for (size_t j = 0; j < 8; ++j) {
    NC_CHECK(layout.push({j + 4}, err));
    NC_CHECK(links.push(j, err));
  }
  NC_CHECK(layout.push({none, 0, 4}, err));
  NC_CHECK(layout.push({none, 4, 4}, err));
  NC_CHECK(changes.push({2, 8}, err));
  NC_CHECK(changes.push({3, 9}, err));

  topology_bound_meter warm{cap}, cold{cap}, paired{cap};
  joint_pricer bank{initial, memory, warm, err, joint_bundle_pricing::bank};
  joint_pricer direct{initial, memory, cold, err, joint_bundle_pricing::direct};
  joint_pricer check{initial, memory, paired, err, joint_bundle_pricing::check};
  const auto compare = [&]() {
    uint64_t a{}, b{}, c{}, d{}, ua{};
    checked(bank.price(layout, links, changes, a), err);
    checked(direct.price(layout, links, changes, b), err);
    checked(check.price(layout, links, changes, c), err);
    memory_budget scratch{8*mib}, staging{8*mib}, destination{8*mib};
    graph actual;
    meter publication{.limit=cap, .problem=err};
    const fitch_options algorithm{.genome_access=fitch_genome_access::stream_bulk};
    checked(publish(initial, layout, links, changes, actual, options(destination), scratch,
                    staging, algorithm, publication, d, ua), err);
    NC_CHECK(a == d && b == d && c == d);
    NC_CHECK(bank.ua == ua && direct.ua == ua && check.ua == ua);
    NC_CHECK(flat ? !ua && !d : ua && d > ua);
    NC_CHECK(!bank.direct_work && !direct.bank_work && !check.bank_fallbacks);
    NC_CHECK(warm.used == bank.bank_work && cold.used == direct.direct_work);
    NC_CHECK(paired.used == check.bank_work + check.direct_work);
    NC_CHECK(check.bank_work == bank.bank_work && check.direct_work == direct.direct_work);
    NC_CHECK(fingerprint(literal) == original);
    return d;
  };

  stage = "two disjoint hard stars";
  const auto star = compare();
  NC_CHECK(bank.bank_misses == 3 && !bank.bank_hits && bank.bank_bytes > 0);
  const auto first_work = warm.used;
  NC_CHECK(compare() == star);
  NC_CHECK(bank.bank_misses == 3 && bank.bank_hits == 3 && (flat || warm.used - first_work < first_work));

  stage = "same layout IDs, changed left topology, retained right";
  NC_CHECK(layout.push({none, 0, 2}, err));
  NC_CHECK(layout.push({none, 2, 2}, err));
  NC_CHECK(links.push(10, err) && links.push(11, err));
  layout[8] = {none, 8, 2};
  const auto refined = compare();
  NC_CHECK(bank.bank_hits == 4 && bank.bank_misses == 7);
  if (!flat) NC_CHECK(refined < star);
  for (unsigned j = 0; j < 4; ++j) {
    for (unsigned k = 0; k < 4; ++k) links[k] = (k + j) % 4;
    compare();
  }

  stage = "retained nested atom and exterior";
  NC_CHECK(layout.push({2}, err) && layout.push({3}, err));
  NC_CHECK(links.push(12, err) && links.push(13, err));
  NC_CHECK(layout.push({none, 10, 2}, err));
  NC_CHECK(changes.push({1, 14}, err));
  compare();
  changes.pop();
  changes.pop();
  compare();

  stage = "retained allocation cap forces cold fallback";
  const auto before = memory.current();
  {
    topology_bound_meter allowance{cap};
    joint_pricer capped{initial, memory, allowance, err, joint_bundle_pricing::bank, 1};
    uint64_t a{}, b{};
    checked(capped.price(layout, links, changes, a), err);
    checked(direct.price(layout, links, changes, b), err);
    NC_CHECK(a == b && capped.ua == direct.ua && capped.bank_fallbacks == 1);
    NC_CHECK(!capped.bank_bytes && capped.bank_work + capped.direct_work == allowance.used);
  }
  NC_CHECK(before == memory.current());

  stage = "malformed partitions and interrupted quotes never succeed";
  uint64_t price{42};
  links[0] = links[1];
  NC_CHECK(!bank.price(layout, links, changes, price) && !price && !bank.ua && err.code == errc::invalid_graph);
  links[0] = 4;
  NC_CHECK(!direct.price(layout, links, changes, price) && err.code == errc::invalid_graph);
  links[0] = 3;
  topology_bound_meter short_job{1};
  joint_pricer stopped{initial, memory, short_job, err, joint_bundle_pricing::bank};
  NC_CHECK(!stopped.price(layout, links, changes, price) && !price && !stopped.bank_fallbacks);
  NC_CHECK(short_job.stop == topology_bound_stop::work_limit && short_job.used <= 1);
  topology_bound_meter expired{cap};
  expired.deadline_ns = 1;
  joint_pricer late{initial, memory, expired, err, joint_bundle_pricing::check};
  NC_CHECK(!late.price(layout, links, changes, price) && expired.stop == topology_bound_stop::deadline);
}
} // namespace

int main() {
  root_change();
  exercise(false);
  exercise(true);
}
