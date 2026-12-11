#include "../../src/topology_certify_surplus.hpp"

#include <stdio.h>
#include <stdlib.h>

namespace {

using namespace matsen;
using namespace matsen::topology_certify_detail;

void check(bool okay, const char* expression, int line) {
  if (okay) return;
  fprintf(stderr, "topology surplus oracle at line %d: %s\n", line, expression);
  exit(1);
}

#define CHECK(expression) check(bool(expression), #expression, __LINE__)

constexpr uint64_t work_limit = 10'000'000, byte_limit = 1 << 20;

bool valid(const topology_surplus_input& input, const uint64_t* x) noexcept {
  for (size_t i = 0; i < input.rank_count; ++i) {
    const auto& row = input.ranks[i];
    if (x[row.left] + x[row.right] < row.rank) return false;
  }
  for (size_t i = 0; i < input.clause_count; ++i) {
    const auto& row = input.clauses[i];
    if (x[row.left] < row.left_threshold &&
        (!row.right_threshold || x[row.right] < row.right_threshold))
      return false;
  }
  return true;
}

uint64_t total(const topology_surplus_input& input, const uint64_t* x) noexcept {
  uint64_t score{};
  for (size_t i = 0; i < input.blocks; ++i) score += input.floors[i] + x[i];
  return score;
}

void brute_force(const topology_surplus_input& input, uint64_t maximum,
                 uint64_t& best, uint64_t* marginals) noexcept {
  size_t states = 1;
  for (size_t i = 0; i < input.blocks; ++i) states *= maximum + 1;
  best = __UINT64_MAX__;
  for (size_t i = 0; i < states; ++i) {
    uint64_t x[5]{};
    auto digits = i;
    for (size_t j = 0; j < input.blocks; ++j) {
      x[j] = digits % (maximum + 1);
      digits /= maximum + 1;
    }
    if (!valid(input, x)) continue;
    const auto score = total(input, x);
    if (score > best) continue;
    if (score < best)
      for (size_t j = 0; j < input.blocks; ++j) marginals[j] = 0;
    best = score;
    for (size_t j = 0; j < input.blocks; ++j) marginals[j] |= uint64_t{1} << x[j];
  }
}

void compare(const topology_surplus_input& input, uint64_t maximum,
             unsigned& binding_trials) noexcept {
  uint64_t best{}, marginals[5]{};
  brute_force(input, maximum, best, marginals);
  memory_budget memory{byte_limit};
  topology_bound_meter work{work_limit};
  topology_surplus_result result{memory};
  error err{};
  CHECK(solve_topology_surplus(input, {4096, true}, memory, work, result, err));
  CHECK(err.code == errc::none && work.stop == topology_bound_stop::none);
  CHECK(result.report.available && result.report.exact && result.report.allocation_available);
  CHECK(result.report.lower == best && result.report.allocation_score == best);
  CHECK(result.allocation.size() == input.blocks && valid(input, result.allocation.data()));
  CHECK(total(input, result.allocation.data()) == best);
  CHECK(result.report.root_relaxation_twice <= 2 * (best - result.report.intrinsic));
  if (!result.report.bindings_complete) return;
  ++binding_trials;
  CHECK(result.ranges.size() == input.blocks);
  for (size_t i = 0; i < input.blocks; ++i) {
    auto mask = uint64_t{};
    const auto& row = result.ranges[i];
    CHECK(row.count && row.offset + row.count <= result.binding_values.size());
    CHECK(row.minimum == result.binding_values[row.offset]);
    CHECK(row.maximum == result.binding_values[row.offset + row.count - 1]);
    for (size_t j = 0; j < row.count; ++j)
      mask |= uint64_t{1} << result.binding_values[row.offset + j];
    CHECK(mask == marginals[i]);
  }
}

uint64_t next(uint64_t& state, unsigned mod) noexcept {
  state ^= state << 13;
  state ^= state >> 7;
  state ^= state << 17;
  return state % mod;
}

uint64_t read_value(FILE* file) {
  unsigned long long value{};
  CHECK(fscanf(file, "%llu", &value) == 1);
  return uint64_t(value);
}

// Optional frozen numerical fixture built independently from observations.
// Header: block, rank and clause counts, expected model score, then the
// expected count of fixed blocks (zero skips the marginal probe).
void compare_frozen(const char* path) {
  FILE* file = fopen(path, "r");
  CHECK(file);
  const auto blocks = size_t(read_value(file));
  const auto pair_count = size_t(read_value(file));
  const auto clause_count = size_t(read_value(file));
  const auto expected = read_value(file);
  const auto fixed = read_value(file);
  memory_budget memory{64ULL << 20};
  topology_bound_meter work{1'000'000'000};
  buffer<uint64_t> floors{memory}, hint{memory};
  buffer<topology_surplus_rank> ranks{memory};
  buffer<topology_surplus_clause> clauses{memory};
  topology_surplus_result result{memory};
  error err{};
  CHECK(floors.resize(blocks, err) && hint.resize(blocks, err));
  CHECK(ranks.resize(pair_count, err) && clauses.resize(clause_count, err));
  for (auto& floor : floors) floor = read_value(file);
  for (auto& row : ranks) row = {read_value(file), read_value(file), read_value(file)};
  for (auto& row : clauses) row = {read_value(file), read_value(file), read_value(file), read_value(file)};
  for (auto& hint_value : hint) hint_value = read_value(file);
  CHECK(fclose(file) == 0);
  const topology_surplus_input input{floors.data(), blocks, ranks.data(), pair_count,
                                    clauses.data(), clause_count, hint.data()};
  CHECK(solve_topology_surplus(input, {4096, fixed != 0}, memory, work, result, err));
  CHECK(result.report.available && result.report.exact && result.report.lower == expected);
  CHECK(result.report.allocation_available && result.report.allocation_score == expected);
  CHECK(valid(input, result.allocation.data()) && total(input, result.allocation.data()) == expected);
  if (fixed) {
    uint64_t fixed_blocks{};
    CHECK(result.report.bindings_complete);
    for (const auto& range : result.ranges) fixed_blocks += range.count == 1;
    CHECK(fixed_blocks == fixed);
  }
  printf("frozen surplus %s: model=%llu fixed=%llu work=%llu peak=%llu\n", path,
         static_cast<unsigned long long>(expected), static_cast<unsigned long long>(fixed),
         static_cast<unsigned long long>(work.used), static_cast<unsigned long long>(memory.peak()));
}

} // namespace

int main(int argc, char** argv) {
  if (argc > 1) {
    for (int i = 1; i < argc; ++i) compare_frozen(argv[i]);
    return 0;
  }
  uint64_t random = 0x134589a459eaba67ULL;
  unsigned bindings{};
  for (unsigned trial = 0; trial < 240; ++trial) {
    const size_t count = 2 + next(random, 3);
    uint64_t floors[4]{};
    topology_surplus_rank ranks[6]{};
    topology_surplus_clause clauses[8]{};
    size_t pairs{}, disjunctions{};
    for (size_t i = 0; i < count; ++i) {
      floors[i] = next(random, 9);
      if (next(random, 4) == 0) clauses[disjunctions++] = {i, 1 + next(random, 3), 0, 0};
      for (size_t j = i + 1; j < count; ++j)
        if (next(random, 3) != 0) ranks[pairs++] = {i, j, 1 + next(random, 4)};
    }
    for (size_t i = 0; i < 4; ++i) {
      const auto a = next(random, unsigned(count));
      const auto b = (a + 1 + next(random, unsigned(count - 1))) % count;
      clauses[disjunctions++] = {a, 1 + next(random, 4), b, 1 + next(random, 4)};
    }
    compare({floors, count, ranks, pairs, clauses, disjunctions}, 4, bindings);
  }
  CHECK(bindings > 100);

  // The K5 vertex cover needs four payments, while its root relaxation
  // gives 5/2. With the node capped, rounding yields only a valid floor.
  constexpr uint64_t floors[5]{};
  topology_surplus_rank ranks[10]{};
  size_t pairs{};
  for (size_t i = 0; i < 5; ++i)
    for (size_t j = i + 1; j < 5; ++j) ranks[pairs++] = {i, j, 1};
  const topology_surplus_input hard{floors, 5, ranks, pairs};
  compare(hard, 1, bindings);
  {
    memory_budget memory{byte_limit};
    topology_bound_meter work{work_limit};
    topology_surplus_result result{memory};
    error err{};
    CHECK(solve_topology_surplus(hard, {1, true}, memory, work, result, err));
    CHECK(result.report.node_cap && !result.report.exact && result.report.lower == 3);
    CHECK(result.report.allocation_available && result.report.allocation_score >= 4);
    CHECK(!result.report.bindings_complete);
  }
  for (uint64_t limit = 0; limit <= 1'600; limit += 20) {
    memory_budget memory{byte_limit};
    topology_bound_meter work{limit};
    topology_surplus_result result{memory};
    error err{};
    const auto complete = solve_topology_surplus(hard, {}, memory, work, result, err);
    if (!complete) CHECK(work.stop == topology_bound_stop::work_limit && err.code == errc::none);
    if (result.report.available) CHECK(result.report.lower <= 4);
    if (result.report.allocation_available) {
      CHECK(valid(hard, result.allocation.data()));
      CHECK(result.report.allocation_score >= 4);
    }
    if (result.report.exact) CHECK(result.report.lower == 4);
  }
  {
    memory_budget memory{384};
    topology_bound_meter work{work_limit};
    topology_surplus_result result{memory};
    error err{};
    CHECK(!solve_topology_surplus(hard, {}, memory, work, result, err));
    CHECK(err.code == errc::resource_limit && result.report.available && result.report.lower <= 4);
  }
  {
    constexpr uint64_t invalid_hint[5]{};
    auto bad = hard;
    bad.allocation_hint = invalid_hint;
    memory_budget memory{byte_limit};
    topology_bound_meter work{work_limit};
    topology_surplus_result result{memory};
    error err{};
    CHECK(!solve_topology_surplus(bad, {}, memory, work, result, err));
    CHECK(err.code == errc::invalid_graph && !result.report.allocation_available);
  }
}
