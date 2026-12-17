#include "../../src/topology_certify_attachment.hpp"
#include <stdio.h>
#include <stdlib.h>

namespace {

using namespace matsen;

void check(bool passed, const char* text, int line) {
  if (passed) return;
  fprintf(stderr, "attachment test at line %d: %s\n", line, text);
  exit(1);
}

#define CHECK(expr) check(bool(expr), #expr, __LINE__)

// Solve all 65,535 terminal sets by adding missing words until connected.
// Coordinates absent from the observed alphabet need no extra states:
// mapping them to any observed state cannot increase a Hamming distance.
void product(unsigned width, unsigned alphabet, size_t expected, size_t expected_exact) {
  static uint8_t optimal[1U << 16]{};
  uint64_t words[16]{};
  unsigned adj[16]{};
  for (unsigned i = 0; i < 16; ++i) {
    auto x = i;
    for (unsigned site = 0; site < width; ++site) {
      words[i] |= uint64_t(x % alphabet) << (2 * site);
      x /= alphabet;
    }
    for (unsigned j = 0; j < i; ++j) {
      unsigned distance{};
      for (unsigned site = 0; site < width; ++site)
        distance += ((words[i] >> (2 * site)) & 3) != ((words[j] >> (2 * site)) & 3);
      if (distance == 1) {
        adj[i] |= 1U << j;
        adj[j] |= 1U << i;
      }
    }
  }
  memory_budget memory{4096};
  error err{};
  size_t panels{}, exact{};
  const auto full = (1U << 16) - 1;
  for (unsigned set = full; set; --set) {
    unsigned groups{}, unseen = set;
    while (unseen) {
      ++groups;
      unsigned todo = unseen & (0U - unseen);
      while (todo) {
        const auto i = unsigned(__builtin_ctz(todo));
        unseen ^= 1U << i;
        todo = (todo | adj[i]) & unseen;
      }
    }
    optimal[set] = 0;
    if (groups > 1) {
      unsigned best = 16;
      for (auto rest = full ^ set; rest; rest &= rest - 1) {
        const auto trial = 1U + optimal[set | (rest & (0U - rest))];
        if (trial < best) best = trial;
      }
      optimal[set] = uint8_t(best);
    }
    if (groups < 3 || groups > 8) continue;
    ++panels;
    uint64_t observed[16]{};
    size_t n{};
    for (unsigned i = 0; i < 16; ++i)
      if (set & (1U << i)) observed[n++] = words[i];
    topology_attachment_result bound{};
    topology_bound_meter work{10'000'000};
    CHECK(topology_attachment_floor(observed, n, width, memory, work, bound, err));
    CHECK(!memory.current() && bound.components == groups);
    const auto optimum = n - 1 + optimal[set];
    CHECK(bound.lower <= optimum && bound.lower >= n);
    if (groups <= 4) CHECK(bound.lower == optimum);
    exact += bound.lower == optimum;
    CHECK(topology_attachment_floor(observed, n, width, memory, work, bound, err, 1));
    CHECK(!memory.current() && bound.visits <= 1 && bound.lower <= optimum);
  }
  CHECK(panels == expected && exact == expected_exact);
}

void guards() {
  memory_budget memory{};
  topology_bound_meter work{10'000'000};
  error err{};
  topology_attachment_result bound{};
  // Three distinct two-against-two splits disagree. One quartet resolution
  // satisfies one split, paying two extra changes on the other two.
  constexpr uint64_t quartet[]{0,5,17,20};
  CHECK(topology_attachment_floor(quartet, 4, 3, memory, work, bound, err));
  CHECK(bound.components == 4 && bound.lower == 5 && !bound.capped && bound.visits);
  const auto used = work.used;
  topology_bound_meter short_work{used-1};
  CHECK(!topology_attachment_floor(quartet, 4, 3, memory, short_work, bound, err));
  CHECK(short_work.stop == topology_bound_stop::work_limit && !bound.lower && !memory.current());
  topology_bound_meter deadline{used};
  deadline.deadline_ns = 1;
  CHECK(!topology_attachment_floor(quartet, 4, 3, memory, deadline, bound, err));
  CHECK(deadline.stop == topology_bound_stop::deadline && !bound.lower);
  topology_bound_meter exact{used};
  CHECK(topology_attachment_floor(quartet, 4, 3, memory, exact, bound, err));
  CHECK(bound.lower == 5 && exact.used == used && !memory.current());
  CHECK(topology_attachment_floor(quartet, 4, 3, memory, work, bound, err, 0));
  CHECK(bound.capped && !bound.visits && bound.lower <= 5);
  memory_budget tiny{1};
  CHECK(!topology_attachment_floor(quartet, 4, 3, tiny, work, bound, err));
  CHECK(err.code == errc::resource_limit && !bound.lower && !tiny.current());
  err = {};
  constexpr uint64_t duplicate[]{3,3};
  CHECK(!topology_attachment_floor(duplicate, 2, 1, memory, work, bound, err));
  CHECK(!topology_attachment_floor(quartet, 4, 2, memory, work, bound, err));
  CHECK(!topology_attachment_floor(quartet, 4, 33, memory, work, bound, err));
  CHECK(!topology_attachment_floor(nullptr, 1, 1, memory, work, bound, err));
  CHECK(!topology_attachment_floor(quartet, 0, 3, memory, work, bound, err));
  CHECK(!bound.lower && !memory.current());
  err = {};
  constexpr uint64_t diagonal[]{0,UINT64_MAX};
  CHECK(topology_attachment_floor(diagonal, 2, 32, memory, work, bound, err));
  CHECK(bound.components == 2 && bound.lower == 12); // saturated
  uint64_t rows[513]{};
  for (size_t i = 0; i < 513; ++i) rows[i] = i * 65537;
  CHECK(topology_attachment_floor(rows, 9, 16, memory, work, bound, err));
  CHECK(bound.components == 9 && bound.lower == 8 && bound.capped);
  CHECK(topology_attachment_floor(rows, 513, 16, memory, work, bound, err));
  CHECK(bound.lower == 512 && bound.capped && !memory.current());
}

} // namespace

int main() {
  guards();
  product(4, 2, 8982, 8966);
  product(2, 4, 912, 912);
  return 0;
}
