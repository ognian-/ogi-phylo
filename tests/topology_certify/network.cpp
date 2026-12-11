#include "../../src/topology_certify_network.hpp"

#include <stdio.h>
#include <stdlib.h>

namespace {

using namespace matsen;

void check(bool passed, const char* expression, int line) {
  if (passed) return;
  fprintf(stderr, "connector family oracle at line %d: %s\n", line, expression);
  exit(1);
}

#define CHECK(expression) check(bool(expression), #expression, __LINE__)

unsigned hamming(uint64_t a, uint64_t b, size_t width) noexcept {
  unsigned n{};
  for (size_t i = 0; i < width; ++i) n += ((a >> (2 * i)) & 3) != ((b >> (2 * i)) & 3);
  return n;
}

size_t flood(const uint64_t* rows, size_t count, size_t width, size_t available, size_t seed) noexcept {
  for (;;) {
    auto next = seed;
    for (size_t i = 0; i < count; ++i) {
      if (!(seed & (size_t{1} << i))) continue;
      for (size_t j = 0; j < count; ++j)
        if ((available & (size_t{1} << j)) && hamming(rows[i], rows[j], width) == 1) next |= size_t{1} << j;
    }
    if (next == seed) return next;
    seed = next;
  }
}

size_t count_bits(size_t value) noexcept { return size_t(__builtin_popcountll(value)); }

void binary_cube() {
  constexpr uint64_t rows[]{0, 1, 4, 5, 16, 17, 20, 21};
  constexpr size_t vertices = sizeof(rows) / sizeof(rows[0]), full = (size_t{1} << vertices) - 1;
  size_t eligible{};
  for (size_t observed = 1; observed <= full; ++observed) {
    // All three axes must occur among terminals for this full cube to be
    // the same named-alphabet search graph the production proof constructs.
    bool varying = true;
    for (size_t site = 0; site < 3; ++site) {
      unsigned alleles{};
      for (size_t i = 0; i < vertices; ++i)
        if (observed & (size_t{1} << i)) alleles |= 1U << ((rows[i] >> (2 * site)) & 3);
      varying &= alleles == 3;
    }
    if (!varying) continue;
    ++eligible;
    size_t optimum = vertices;
    uint64_t independent[4]{};
    for (size_t subset = 1; subset <= full; ++subset) {
      if ((subset & observed) != observed || count_bits(subset) > optimum ||
          flood(rows, vertices, 3, subset, subset & (size_t{0} - subset)) != subset) continue;
      const auto count = count_bits(subset);
      if (count < optimum) {
        optimum = count;
        for (auto& word : independent) word = 0;
      }
      independent[subset / 64] |= uint64_t{1} << (subset % 64);
    }
    memory_budget memory{4 * 1024 * 1024};
    topology_bound_meter work{10'000'000};
    error err{};
    topology_counted_block block{memory};
    size_t ranks[vertices]{};
    for (size_t i = 0; i < vertices; ++i) {
      if (!(observed & (size_t{1} << i))) continue;
      ranks[i] = block.rows.size();
      CHECK(block.names_to_row.push(block.rows.size(), err));
      CHECK(block.rows.push(rows[i], err));
    }
    CHECK(block.row_components.resize(block.rows.size(), err));
    for (auto pending = observed; pending;) {
      const auto component = flood(rows, vertices, 3, observed, pending & (size_t{0} - pending));
      for (size_t i = 0; i < vertices; ++i)
        if (component & (size_t{1} << i)) block.row_components[ranks[i]] = block.components;
      pending &= ~component;
      ++block.components;
    }
    block.lower = count_bits(observed) - 1;
    topology_network_family family{memory};
    topology_network_limits limits{};
    limits.vertices = vertices;
    topology_network_decision decision{};
    CHECK(decide_topology_network_floor(block, 3, optimum - 1, memory, work, decision, err, limits));
    CHECK(decision.complete && !decision.excluded);
    CHECK(enumerate_topology_networks(block, 3, optimum - 1, memory, work, family, err, limits));
    CHECK(family.complete);
    uint64_t measured[4]{};
    for (const auto& entry : family.cases) {
      auto subset = observed;
      for (size_t i = 0; i < entry.count; ++i) {
        size_t rank{};
        while (rank < vertices && rows[rank] != entry.genomes[i]) ++rank;
        CHECK(rank < vertices && !(subset & (size_t{1} << rank)));
        subset |= size_t{1} << rank;
      }
      const auto bit = uint64_t{1} << (subset % 64);
      CHECK(!(measured[subset / 64] & bit));
      measured[subset / 64] |= bit;
    }
    for (size_t i = 0; i < 4; ++i) CHECK(independent[i] == measured[i]);
    if (optimum > count_bits(observed)) {
      CHECK(decide_topology_network_floor(block, 3, optimum - 2, memory, work, decision, err, limits));
      CHECK(decision.complete && decision.excluded);
      CHECK(enumerate_topology_networks(block, 3, optimum - 2, memory, work, family, err, limits));
      CHECK(family.complete && family.cases.empty());
    }
  }
  CHECK(eligible == 193);
}

void fill_diagonal(topology_counted_block& block, bool exchange, error& err) {
  CHECK(block.rows.push(0, err));
  CHECK(block.rows.push(5, err));
  CHECK(block.row_components.push(0, err));
  CHECK(block.row_components.push(1, err));
  const uint64_t labels[]{0, exchange ? 1ULL : 0ULL, exchange ? 0ULL : 1ULL, 1, 1};
  for (const auto rank : labels) CHECK(block.names_to_row.push(rank, err));
  block.components = 2;
  block.lower = 2;
}

void split_proofs() {
  memory_budget memory{8 * 1024 * 1024};
  topology_bound_meter work{10'000'000};
  error err{};
  topology_counted_block a{memory}, b{memory};
  fill_diagonal(a, false, err);
  fill_diagonal(b, true, err);
  topology_network_limits limits{};
  limits.vertices = 16;
  topology_network_family first{memory}, second{memory};
  CHECK(enumerate_topology_networks(a, 2, 2, memory, work, first, err, limits));
  CHECK(enumerate_topology_networks(b, 2, 2, memory, work, second, err, limits));
  CHECK(first.complete && second.complete && first.cases.size() == 2 && second.cases.size() == 2);
  CHECK(first.split_masks.size() == 4 && second.split_masks.size() == 4);
  bool excluded{};
  CHECK(compare_topology_network_families(a, 2, first, b, 2, second, memory, work, excluded, err));
  CHECK(excluded);
  CHECK(compare_topology_network_families(a, 2, first, a, 2, first, memory, work, excluded, err));
  CHECK(!excluded);
  uint64_t debit{};
  CHECK(prove_topology_network_repeat_obligation(first, b.names_to_row.data(), b.names_to_row.size(),
                                                b.rows.size(), memory, work, debit, err));
  CHECK(debit == 1);
  const uint64_t present = 3, cross = 5;
  topology_network_scope_report report{};
  CHECK(check_topology_network_scope(a, 2, first, {&present, nullptr, 1, 0}, true,
                                     memory, work, report, err, limits));
  CHECK(report.lower == 2 && report.exact_complete && !report.exact_excluded);
  CHECK(check_topology_network_scope(a, 2, first, {&cross, nullptr, 1, 0}, true,
                                     memory, work, report, err, limits));
  CHECK(report.lower == 4 && report.exact_excluded && report.next_excluded);
  limits.unseen = 1;
  CHECK(check_topology_network_scope(a, 2, first, {&cross, nullptr, 1, 0}, true,
                                     memory, work, report, err, limits));
  CHECK(report.lower == 3 && report.exact_excluded && !report.next_excluded &&
        report.cap == topology_network_cap::unseen);
  CHECK(!check_topology_network_scope(b, 2, first, {&cross, nullptr, 1, 0}, true,
                                      memory, work, report, err, limits));
  CHECK(err.code == errc::invalid_graph);
  err = {};
  limits.cases = 1;
  CHECK(enumerate_topology_networks(a, 2, 2, memory, work, first, err, limits));
  CHECK(!first.complete && first.cap == topology_network_cap::cases);
  CHECK(check_topology_network_scope(a, 2, first, {&cross, nullptr, 1, 0}, true,
                                     memory, work, report, err, limits));
  CHECK(report.lower == 2 && !report.exact_excluded && !report.next_excluded);
  topology_bound_meter stopped{};
  CHECK(!enumerate_topology_networks(a, 2, 2, memory, stopped, first, err, limits));
  CHECK(!first.complete && stopped.stop == topology_bound_stop::work_limit);
}

void named_junctions() {
  memory_budget memory{4 * 1024 * 1024};
  topology_bound_meter work{10'000'000};
  error err{};
  topology_network_limits limits{};
  limits.vertices = 32;
  const bool center_cases[]{false, true};
  const uint64_t rays[]{1, 4, 16, 64};
  for (const bool observed_center : center_cases) {
    topology_counted_block block{memory};
    if (observed_center) CHECK(block.rows.push(0, err));
    for (const uint64_t row : rays) CHECK(block.rows.push(row, err));
    for (size_t i = 0; i < block.rows.size(); ++i) {
      CHECK(block.names_to_row.push(i, err));
      CHECK(block.row_components.push(observed_center ? 0 : i, err));
    }
    block.components = observed_center ? 1 : 4;
    block.lower = 4;
    topology_network_family family{memory};
    CHECK(enumerate_topology_networks(block, 4, 4, memory, work, family, err, limits));
    CHECK(family.complete && family.cases.size() == 1 && family.split_masks.empty());
    const uint64_t pair = observed_center ? 6 : 3;
    topology_network_scope_report report{};
    CHECK(check_topology_network_scope(block, 4, family, {&pair, nullptr, 1, 0}, false,
                                       memory, work, report, err, limits));
    // Both sides need to share the central vertex. Positive cuts isolate
    // only one endpoint, and the shared vertex can lack names on one side.
    CHECK(report.exact_complete && !report.exact_excluded && report.lower == 4);
  }

  topology_counted_block block{memory};
  CHECK(block.rows.push(0, err));
  CHECK(block.rows.push(5, err));
  CHECK(block.row_components.push(0, err));
  CHECK(block.row_components.push(1, err));
  for (size_t i = 0; i < 66; ++i) CHECK(block.names_to_row.push(i != 0 && i != 64, err));
  block.components = 2;
  block.lower = 2;
  topology_network_family family{memory};
  CHECK(enumerate_topology_networks(block, 2, 2, memory, work, family, err, limits));
  CHECK(family.complete && family.mask_words == 2 && family.cases.size() == 2);
  for (size_t i = 0; i < family.split_masks.size(); ++i) CHECK(family.split_masks[i] == 1);
  const uint64_t cross[]{3, 0};
  topology_network_scope_report report{};
  CHECK(check_topology_network_scope(block, 2, family, {cross, nullptr, 1, 0}, false,
                                     memory, work, report, err, limits));
  CHECK(report.exact_excluded && report.lower == 3);
}

void coherent_named_cuts() {
  memory_budget memory{4 * 1024 * 1024};
  topology_bound_meter work{10'000'000};
  error err{};
  topology_counted_block block{memory};
  const uint64_t rows[]{0, 1, 4, 5, 16};
  for (const auto row : rows) {
    CHECK(block.names_to_row.push(block.rows.size(), err));
    CHECK(block.row_components.push(0, err));
    CHECK(block.rows.push(row, err));
  }
  block.components = 1;
  block.lower = 4;
  topology_network_family family{memory};
  topology_network_limits limits{};
  CHECK(enumerate_topology_networks(block, 3, 4, memory, work, family, err, limits));
  CHECK(family.complete && family.cases.size() == 1);
  const uint64_t required[]{3, 11}, forbidden = 12;
  topology_network_scope_report report{};
  const auto coherent = topology_network_scope_check::coherent;
  CHECK(check_topology_network_scope(block, 3, family, {required, &forbidden, 1, 1}, false,
                                    memory, work, report, err, limits));
  CHECK(report.exact_complete && report.lower == 4 && !report.exact_excluded);
  CHECK(check_topology_network_scope(block, 3, family, {required, nullptr, 1, 0}, false,
                                    memory, work, report, err, limits, coherent));
  CHECK(report.exact_complete && report.lower == 4 && !report.exact_excluded);
  CHECK(check_topology_network_scope(block, 3, family, {nullptr, &forbidden, 0, 1}, false,
                                    memory, work, report, err, limits, coherent));
  CHECK(report.exact_complete && report.lower == 4 && !report.exact_excluded && report.spanning_retained == 1);
  CHECK(check_topology_network_scope(block, 3, family, {required, &forbidden, 1, 1}, true,
                                    memory, work, report, err, limits, coherent));
  CHECK(report.exact_complete && report.lower == 5 && report.exact_excluded && report.spanning_excluded &&
        report.spanning_tested == 4 && !report.next_complete);
  CHECK(check_topology_network_scope(block, 3, family, {required, nullptr, 2, 0}, false,
                                    memory, work, report, err, limits, coherent));
  CHECK(report.exact_complete && report.lower == 5 && report.spanning_excluded && report.spanning_tested == 4);
  limits.spanning_visits = 1;
  CHECK(check_topology_network_scope(block, 3, family, {required, &forbidden, 1, 1}, false,
                                    memory, work, report, err, limits, coherent));
  CHECK(!report.exact_complete && report.lower == 4 && !report.exact_excluded && report.spanning_capped == 1);
}

} // namespace

int main() {
  binary_cube();
  split_proofs();
  named_junctions();
  coherent_named_cuts();
  puts("complete connector families, coherent named splits, repeat debit, next floor and caps");
}
