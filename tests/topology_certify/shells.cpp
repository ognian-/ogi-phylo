#include "../../src/topology_certify_shells.hpp"

#include <stdio.h>
#include <stdlib.h>

namespace {

using namespace matsen;
using namespace matsen::topology_certify_detail;

void check(bool passed, const char* expression, int line) {
  if (passed) return;
  fprintf(stderr, "shell proof at line %d: %s\n", line, expression);
  exit(1);
}
#define CHECK(expression) check(bool(expression), #expression, __LINE__)

struct binary {
  topology_bound_column columns[8]{};
  topology_bound_deviation values[8][16]{};
  topology_bound_input input{};

  binary(size_t width, const unsigned* rows, size_t count) noexcept {
    for (size_t s = 0; s < width; ++s) {
      auto& c = columns[s];
      c = {values[s], 0, 1};
      for (size_t j = 0; j < count; ++j)
        if ((rows[j] >> s) & 1) values[s][c.size++] = {j, 2};
    }
    input = {columns, width, count};
  }
};

topology_shell_report prove(topology_bound_input input, const uint64_t* complement = nullptr,
                            size_t count = 0, const topology_shell_group* groups = nullptr,
                            size_t group_count = 0, uint64_t radius = 12) {
  memory_budget memory{1 << 20};
  topology_bound_meter work{1'000'000};
  error err{};
  topology_shell_report result{};
  CHECK(prove_topology_shells(input, complement, count, groups, group_count, radius, memory,
                              work, result, err));
  CHECK(result.complete && result.lower == result.retained_lower + result.complement_lower);
  CHECK(memory.current() == 0 && work.used);
  return result;
}

void invalid(topology_bound_input input, const uint64_t* complement = nullptr,
             size_t count = 0, const topology_shell_group* groups = nullptr, size_t group_count = 0) {
  memory_budget memory{1 << 20};
  topology_bound_meter work{1'000'000};
  error err{};
  topology_shell_report result{};
  result.complete = true;
  result.lower = 42;
  CHECK(!prove_topology_shells(input, complement, count, groups, group_count, 12, memory,
                               work, result, err));
  CHECK(err.code == errc::invalid_graph && !result.complete && !result.lower && !memory.current());
}

void touches_and_nesting() {
  constexpr unsigned endpoints[]{3, 3};
  binary edge{2, endpoints, 2};
  auto result = prove(edge.input);
  // 00 (UA) and 11 can share the same intermediate point.
  CHECK(result.distinct == 2 && result.shells == 1 && result.lower == 2 && result.radii == 1);
  constexpr unsigned clusters[]{0, 3, 60, 63, 3};
  binary nested{6, clusters, 5};
  result = prove(nested.input);
  CHECK(result.distinct == 4 && result.shells == 3 && result.lower == 6 && result.radii == 2);
  CHECK(prove(nested.input, nullptr, 0, nullptr, 0, 1).lower == 5);
  constexpr uint64_t skip[]{1, 2};
  result = prove(nested.input, skip, 2);
  CHECK(result.distinct == 2 && result.shells == 3 && result.retained_lower == 4);
  CHECK(result.singleton_floor == 2 && result.lower == 6);

  // The updated degree order takes three components where the fixed
  // degree order takes two. Input order and duplicates change neither.
  constexpr unsigned cycle[]{16, 5, 10, 15, 22}, reordered[]{10, 16, 15, 5, 5, 22, 0};
  binary first{5, cycle, 5}, second{5, reordered, 7};
  CHECK(prove(first.input).shells == 3 && prove(second.input).shells == 3);
  CHECK(prove({nullptr, 0, 3}).lower == 0);
}

void grouped_cycles() {
  constexpr uint64_t all[]{1, 2, 3, 4};
  constexpr topology_shell_group pair{1, 2, 0}, triangle{1, 2, 3};
  constexpr unsigned rows[]{3, 5, 6};
  binary complete{4, rows, 3};
  CHECK(prove(complete.input, all, 4, &pair, 1).lower == 4);
  auto result = prove(complete.input, all, 4, &triangle, 1);
  CHECK(result.distinct == 1 && !result.retained_lower && result.triangles == 1 && !result.pairs);
  CHECK(result.lower == 5 && result.singleton_floor == 3);
  constexpr topology_shell_group overlap[]{{1, 2, 3}, {2, 4, 0}}, repeated{1, 2, 2};
  invalid(complete.input, all, 4, overlap, 2);
  invalid(complete.input, all, 4, &repeated, 1);
  invalid(complete.input, all, 2, &triangle, 1);
  constexpr uint64_t duplicate[]{1, 1}, descending[]{3, 2}, outside[]{0, 3};
  invalid(complete.input, duplicate, 2);
  invalid(complete.input, descending, 2);
  invalid(complete.input, outside, 2);
  complete.columns[2] = complete.columns[1]; // only two of the three cycles survive
  invalid(complete.input, all, 4, &triangle, 1);

  // UA adds the missing edge of a chordless six-cycle on ternary states.
  constexpr topology_bound_deviation a[]{{0,1},{1,1},{2,2},{3,2}}, b[]{{1,1},{2,1},{3,2},{4,2}};
  topology_bound_column cols[]{{a,4,8}, {b,4,4}};
  result = prove({cols, 2, 5}, all, 2, &pair, 1);
  CHECK(result.singleton_floor == 4 && result.lower == 5 && result.pairs == 1);
  cols[1].size = 3;
  invalid({cols, 2, 5}, all, 2, &pair, 1);
}

// Enumerate connected vertex supersets in the three-dimensional unit
// cube, including 000 (UA). A spanning tree of any such set realizes
// the observations at |set|-1. Other DNA states can be projected to 0.
unsigned exact_cube(unsigned required) {
  unsigned optimum = 7;
  for (unsigned set = required; set < 256; ++set) {
    if ((set & required) != required) continue;
    unsigned reached = 1, queue = 1;
    while (queue) {
      const auto i = unsigned(__builtin_ctz(queue));
      queue &= queue - 1;
      const auto next = (1u << (i ^ 1)) | (1u << (i ^ 2)) | (1u << (i ^ 4));
      queue |= set & next & ~reached;
      reached |= set & next;
    }
    const auto cost = unsigned(__builtin_popcount(set) - 1);
    if (reached == set && cost < optimum) optimum = cost;
  }
  return optimum;
}

void exhaustive() {
  for (unsigned mask = 1; mask < 256; ++mask) {
    unsigned rows[8]{};
    size_t names = 0;
    for (unsigned v = 0; v < 8; ++v)
      if ((mask >> v) & 1) rows[names++] = v;
    binary cube{3, rows, names};
    const auto exact = exact_cube(mask | 1);
    for (unsigned omissions = 0; omissions < 8; ++omissions) {
      uint64_t excluded[3]{};
      size_t count = 0;
      for (unsigned s = 0; s < 3; ++s)
        if ((omissions >> s) & 1) excluded[count++] = s + 1;
      unsigned expected = 1;
      for (size_t i = 0; i < names; ++i) expected |= 1u << (rows[i] & ~omissions);
      const auto result = prove(cube.input, excluded, count);
      CHECK(result.distinct == unsigned(__builtin_popcount(expected)));
      CHECK(result.lower <= exact);
    }
  }
}

void sparse_and_limits() {
  // 000 -> 111 charges two radius-one labels. Exposure records all
  // three coordinates whose deletion would leave labels touching.
  constexpr unsigned rows[]{7};
  binary data{3, rows, 1};
  topology_shell_report result{};
  error err{};
  constexpr auto full = 1'000'000;
  memory_budget memory{1 << 20};
  const auto attempt = [&](topology_bound_meter& work, memory_budget& budget) {
    buffer<uint64_t> exposure{budget, true};
    err = {};
    const auto ok = prove_topology_shells(data.input, nullptr, 0, nullptr, 0, 12, budget, work,
                                          result, err, &exposure);
    if (ok) {
      CHECK(result.complete && result.lower == 3 && result.shells == 2);
      CHECK(exposure.size() == 3 && exposure[0] == 1 && exposure[1] == 1 && exposure[2] == 1);
    } else {
      CHECK(!result.complete && !result.lower && !result.retained_lower && exposure.empty());
    }
    return ok;
  };
  topology_bound_meter work{full};
  CHECK(attempt(work, memory));
  const auto needed = work.used;
  topology_bound_meter exact{needed};
  CHECK(attempt(exact, memory) && exact.used == needed);
  for (uint64_t budget = 0; budget < needed; ++budget) {
    topology_bound_meter limited{budget};
    CHECK(!attempt(limited, memory));
    CHECK(limited.stop == topology_bound_stop::work_limit && err.code == errc::none);
  }
  memory_budget small{memory.peak() - 1};
  CHECK(!attempt(work, small) && err.code == errc::resource_limit && !small.current());
  ogi::stop_source source{};
  CHECK(source.request_stop());
  topology_bound_meter cancelled{full, 0, source.get_token()};
  CHECK(!attempt(cancelled, memory) && cancelled.stop == topology_bound_stop::cancelled);
  topology_bound_meter expired{full};
  expired.deadline_ns = 1;
  CHECK(!attempt(expired, memory) && expired.stop == topology_bound_stop::deadline);
  data.values[0][0].mask = 3;
  invalid(data.input);
  data.values[0][0] = {0, 1};
  invalid(data.input);
  data.values[0][0] = {1, 2};
  invalid(data.input);
  data.input.leaves = 2;
  data.values[0][1] = {0, 2};
  data.columns[0].size = 2;
  invalid(data.input);
}

} // namespace

int main() {
  touches_and_nesting();
  grouped_cycles();
  exhaustive();
  sparse_and_limits();
}
