#include "../../src/topology_family_decompose.hpp"
#include "../../src/topology_family_grammar_check.hpp"
#include "../../src/topology_family_grammar_query.hpp"
#include "../../src/topology_family_verify_direct.hpp"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

namespace {
using namespace matsen;
using namespace matsen::family;

void check(bool value, const char *text, int line) {
  if (value)
    return;
  fprintf(stderr, "decomposition test %d: %s\n", line, text);
  exit(1);
}
#define CHECK(x) check(bool(x), #x, __LINE__)

struct fixture {
  topology_bound_deviation entries[16][127]{};
  topology_bound_column columns[16]{};
  topology_bound_input input;
  memory_budget memory{64ULL << 20};
  topology_bound_meter work{10'000'000};
  error err{};
  buffer<forced_clade> prior{memory}, required{memory};
  direct_result result{memory};
  decomposition proof{memory};

  explicit fixture(unsigned n) : input{columns, 0, n} {}

  void add(__uint128_t c, __uint128_t g = 0) {
    CHECK(input.sites < 16 && !(c & g));
    auto *out = entries[input.sites];
    size_t n{};
    for (unsigned j = 0; j < input.leaves; ++j) {
      if ((c >> j) & 1)
        out[n++] = {j, 2};
      if ((g >> j) & 1)
        out[n++] = {j, 4};
    }
    columns[input.sites++] = {out, n, 1};
  }

  void solve(uint64_t upper) {
    CHECK(decompose_family(input, upper, prior, required, memory, work, result,
                           proof, err));
  }

  void verify(uint64_t upper, const char *expected) {
    if (!proof.compiled)
      CHECK(direct_chart(input, upper, required, memory, work, result, err));
    const auto &g = result.grammar;
    CHECK(result.score == upper && check_grammar(g, memory, work, err));
    direct_replay audit{};
    CHECK(
        verify_direct(g, input, upper, required, 64, memory, work, audit, err));
    family_math math{memory, work, 64, 0, err};
    buffer<natural> counts{memory, true};
    buffer<char> digits{memory, true};
    CHECK(grammar_count(g, {}, math, memory, work, counts, err));
    CHECK(math.decimal(counts[counts.size() - 1], digits));
    CHECK(digits.size() == strlen(expected) &&
          !memcmp(digits.data(), expected, digits.size()));
  }
};

void perfect() {
  fixture f{17};
  f.add(3, 12);
  f.solve(2);
  CHECK(f.proof.compiled && f.proof.partitions == 2 && f.proof.active == 4);
  f.verify(2, "245081460999375");
  fixture wide{127};
  wide.add((__uint128_t{1} << 126) | 2, (__uint128_t{1} << 64) | 1);
  wide.solve(2);
  CHECK(wide.proof.compiled && wide.proof.partitions == 2 &&
        wide.result.grammar.words == 2);
  CHECK(check_grammar(wide.result.grammar, wide.memory, wide.work, wide.err));
}

void cycle() {
  fixture f{20};
  for (unsigned j = 0; j < 20; j += 5) {
    // AC, CA, CG, GC, GG on five private tips.
    f.add(6u << j, 24u << j);
    f.add(9u << j, 20u << j);
    f.add(31u << j);
  }
  f.solve(24);
  CHECK(f.proof.floor == 20 && f.proof.packed == 24 &&
        f.proof.grid_clades == 4);
  for (const auto &c : f.required)
    CHECK(c.omission == 25);
  f.verify(24, "19440");
}

void prices() {
  fixture unequal{4};
  constexpr unsigned supports[]{12, 12, 10, 5, 3};
  for (unsigned m : supports)
    unequal.add(m);
  unequal.solve(7);
  CHECK(unequal.proof.relaxed == 6 && !unequal.required.size());
  unequal.verify(7, "1");

  for (unsigned copies = 1; copies <= 2; ++copies) {
    fixture f{7};
    // At equal weights, visit the compatible separators first. Their
    // conditional price is tight but one copy cannot prove an omission.
    for (unsigned i = 0; i < copies; ++i) {
      f.add(124);
      f.add(112);
    }
    f.add(85);
    const auto score = 3 + 2 * copies;
    f.solve(score);
    CHECK(f.proof.relaxed == score &&
          f.required.size() == (copies == 1 ? 0u : 2u));
    f.verify(score, copies == 1 ? "70" : "19");
  }
}

void refusals() {
  fixture f{17};
  f.add(3, 12);
  f.work.limit = 10;
  CHECK(!decompose_family(f.input, 2, f.prior, f.required, f.memory, f.work,
                          f.result, f.proof, f.err));
  CHECK(f.work.stop == topology_bound_stop::work_limit && !f.proof.compiled);
  fixture bad{17};
  bad.add(3, 12);
  bad.entries[0][0].mask = 3;
  CHECK(!decompose_family(bad.input, 2, bad.prior, bad.required, bad.memory,
                          bad.work, bad.result, bad.proof, bad.err));
  CHECK(!bad.proof.compiled);
}
} // namespace

int main() {
  perfect();
  cycle();
  prices();
  refusals();
}
