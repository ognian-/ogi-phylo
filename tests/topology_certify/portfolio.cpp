#include "../../src/larch3_joint_portfolio.hpp"

#include <stdio.h>
#include <stdlib.h>

namespace {

using namespace matsen;
using namespace matsen::larch3::portfolio;

void check(bool pass, const char* text, int line) {
  if (!pass) {
    fprintf(stderr, "portfolio at line %d: %s\n", line, text);
    exit(1);
  }
}
#define CHECK(x) check(bool(x), #x, __LINE__)

constexpr uint64_t allowance = 100'000'000;
model m{};
error err{};

void reset(size_t actions, size_t donors, size_t stages) {
  m.actions = actions;
  m.donors = donors;
  m.stages = stages;
  m.match = 0;
  m.joint = false;
  for (size_t j = 0; j < actions; ++j) {
    m.costs[j] = 1;
    m.insurance[j] = 0;
  }
  for (size_t i = 0; i < donors; ++i) {
    m.weights[i] = 1;
    for (size_t j = 0; j < actions; ++j) m.values[i][j] = {};
  }
}

void probe() {
  // A probe always loses to the safe action. Its first observation
  // reveals which specialist to call. See docs/atg/adapt_value.md.
  reset(6, 4, 2);
  for (unsigned r = 0; r < 4; ++r) {
    m.values[r][0] = {0, {20, 20}};
    m.values[r][1] = {0, {50 + r, 30}};
    for (unsigned a = 2; a < 6; ++a)
      if (a != r + 2) m.values[r][a] = {0, {40, 40}};
  }
  state s{};
  decision d{};
  topology_bound_meter work{allowance};
  CHECK(prepare(m, s, work, err));
  CHECK(choose(m, s, false, false, d, work, err) && d.action == 0);
  CHECK(choose(m, s, true, false, d, work, err) && d.action == 1);
  for (size_t r = 0; r < 4; ++r) {
    auto posterior = s;
    auto first = d;
    CHECK(observe(m, posterior, first, m.values[r][1], false, work, err));
    CHECK(posterior.mass == 1 && posterior.support == (1u << r));
    decision second{};
    CHECK(choose(m, posterior, true, false, second, work, err) && second.action == r + 2);
    CHECK(observe(m, posterior, second, m.values[r][r + 2], true, work, err));
    CHECK(posterior.best == 0 && posterior.proof);
    CHECK(choose(m, posterior, true, true, second, work, err) && second.action == 64);
  }
  for (unsigned r = 0; r < 4; ++r) {
    m.values[r][1].score[0] = 50;
    m.values[r][1].slot = r + 1;
  }
  CHECK(prepare(m, s, work, err));
  CHECK(choose(m, s, true, false, d, work, err) && d.action == 1);
  CHECK(observe(m, s, d, m.values[2][1], false, work, err));
  CHECK(s.mass == 1 && s.support == 4 && s.slots == 4);
  CHECK(choose(m, s, true, false, d, work, err) && d.action == 4);
}

void prefix_and_insurance() {
  reset(6, 3, 3);
  m.weights[0] = UINT64_MAX - 8;
  m.weights[1] = 5;
  m.weights[2] = 3;
  m.match = 2;
  m.values[0][0] = {0, {8, 2, 11}};
  m.values[1][0] = {0, {8, 4, 12}};
  m.values[2][0] = {0, {6, 2, 13}};
  for (size_t r = 0; r < 3; ++r) {
    m.values[r][1] = {r + 1, {7, 6, 13}};
    for (size_t j = 2; j < 6; ++j) m.values[r][j] = {0, {8, 6, 8}};
  }
  m.insurance[2] = 7;
  m.insurance[3] = 3;
  m.insurance[4] = 3;
  state s{};
  decision d{};
  topology_bound_meter work{allowance};
  CHECK(prepare(m, s, work, err) && s.mass == UINT64_MAX);
  // Only the first two checkpoints condition the donor probabilities.
  CHECK(observe(m, s, {0}, {0, {8, 2, 14}}, false, work, err));
  CHECK(s.support == 1 && s.best == 14 && s.matching == 2);
  auto known = s;
  CHECK(observe(m, s, {1}, {0, {7, 1, 7}}, false, work, err));
  CHECK(s.support == 3 && s.mass == UINT64_MAX - 3 && s.matching == 1 && s.stalls == 1);
  CHECK(choose(m, s, false, false, d, work, err) && d.action == 64 && d.recovered && d.prefix == 1);
  CHECK(choose(m, s, false, true, d, work, err) && d.action == 3 && d.insurance);
  CHECK(observe(m, s, d, {0, {8, 6, 8}}, false, work, err));
  CHECK(s.insured && !s.proof);
  CHECK(choose(m, s, false, true, d, work, err) && d.action == 64);
  CHECK(!observe(m, s, {2}, {}, false, work, err));
  // Known slots have priority over a conflicting score prefix.
  CHECK(observe(m, known, {1}, {3, {7, 6, 5}}, true, work, err));
  CHECK(known.support == 4 && known.mass == 3 && known.matching == 0);
  CHECK(choose(m, known, false, true, d, work, err) && d.action == 64 && !d.insurance);
  CHECK(known.best == 5 && known.proof);
  CHECK(prepare(m, s, work, err));
  CHECK(observe(m, s, {1}, {9, {7, 6, 13}}, false, work, err));
  CHECK(!s.slots && s.support == 7 && s.matching == 2 && s.stalls == 1);
  CHECK(s.work <= work.used);
}

void ratios() {
  reset(3, 1, 1);
  topology_bound_meter work{allowance};
  state s{};
  decision d{};
  m.weights[0] = UINT64_MAX;
  m.values[0][0].score[0] = UINT64_MAX;
  m.values[0][1].score[0] = 1;
  m.values[0][2].score[0] = 0;
  // The cheaper partial saving wins by one unit in the low product.
  // With U=UINT64_MAX, (U-1)/(U-2) > U/(U-1).
  m.costs[1] = UINT64_MAX - 2;
  m.costs[2] = UINT64_MAX - 1;
  CHECK(prepare(m, s, work, err));
  CHECK(observe(m, s, {0}, m.values[0][0], false, work, err));
  CHECK(choose(m, s, false, false, d, work, err) && d.action == 1);
  CHECK(choose(m, s, true, false, d, work, err) && d.action == 2);
  // A ratio tie must prefer earlier index even over a common winner.
  m.costs[1] = UINT64_MAX - 1;
  m.costs[2] = UINT64_MAX;
  CHECK(prepare(m, s, work, err));
  CHECK(observe(m, s, {0}, m.values[0][0], false, work, err));
  CHECK(choose(m, s, false, false, d, work, err) && d.action == 1);

  reset(64, 64, 9);
  for (size_t r = 0; r < 64; ++r)
    for (size_t j = 0; j < 64; ++j) m.values[r][j] = {r + 1, {0, 0, 0, 0, 0, 0, 0, 0, j == 63 ? 0u : 1u}};
  CHECK(prepare(m, s, work, err));
  CHECK(s.support == UINT64_MAX && s.winners[63] == (uint64_t{1} << 63));
  CHECK(choose(m, s, true, false, d, work, err) && d.action == 63);
  CHECK(observe(m, s, d, m.values[63][63], false, work, err));
  CHECK(s.used == s.support && s.mass == 1);
  CHECK(choose(m, s, true, true, d, work, err) && d.action == 64);
}

// Independent two-call reference. For every first action and true donor,
// enumerate all second actions on its observation class. Do not use any
// cached winner or support masks. Scores and weights here are small.
bool same(const trajectory& x, const trajectory& y) {
  if (x.slot != y.slot) return false;
  for (size_t k = 0; k < m.stages; ++k)
    if (x.score[k] != y.score[k]) return false;
  return true;
}

uint64_t value(size_t r, size_t a) {
  return m.values[r][a].score[m.stages - 1];
}

size_t follow(size_t i, size_t first, bool per_cost) {
  size_t best = 64;
  uint64_t gain = 0, price = 1;
  for (size_t j = 0; j < m.actions; ++j) {
    uint64_t delta{};
    for (size_t r = 0; r < m.donors; ++r)
      if (same(m.values[i][first], m.values[r][first]) && value(r, j) < value(r, first))
        delta += m.weights[r] * (value(r, first) - value(r, j));
    const auto cost = per_cost ? m.costs[j] : 1;
    if (delta * price > cost * gain) {
      best = j;
      gain = delta;
      price = cost;
    }
  }
  return best;
}

size_t pilot(bool bellman) {
  uint64_t optimum = UINT64_MAX, calls{};
  size_t best = 64;
  for (size_t j = 0; j < m.actions; ++j) {
    uint64_t total{}, extra{};
    for (size_t r = 0; r < m.donors; ++r) {
      const auto a = bellman ? follow(r, j, false) : 64;
      auto cost = value(r, j);
      if (a != 64) {
        if (value(r, a) < cost) cost = value(r, a);
        extra += m.weights[r];
      }
      total += m.weights[r] * cost;
    }
    if (total < optimum || (total == optimum && extra < calls)) {
      optimum = total;
      calls = extra;
      best = j;
    }
  }
  return best;
}

void reference() {
  uint32_t seed = 7331;
  const auto draw = [&](unsigned n) {
    seed = 1664525u * seed + 1013904223u;
    return (seed >> 11) % n;
  };
  for (unsigned i = 0; i < 500; ++i) {
    reset(1 + i % 7, 1 + (i / 3) % 9, 1 + i % 2);
    for (size_t r = 0; r < m.donors; ++r) {
      m.weights[r] = 1 + draw(5);
      for (size_t j = 0; j < m.actions; ++j) m.values[r][j] = {i % 3 ? 0u : 1 + draw(3), {draw(3), draw(8)}};
    }
    for (size_t j = 0; j < m.actions; ++j) m.costs[j] = 1 + draw(9);
    for (unsigned b = 0; b < 2; ++b) {
      state s{};
      decision d{};
      topology_bound_meter work{allowance};
      CHECK(prepare(m, s, work, err));
      CHECK(choose(m, s, b, false, d, work, err));
      const auto first = pilot(b);
      CHECK(first == d.action);
      CHECK(s.work == work.used);
      for (size_t r = 0; r < m.donors; ++r) {
        auto after = s;
        decision next{};
        CHECK(observe(m, after, d, m.values[r][first], false, work, err));
        CHECK(choose(m, after, b, false, next, work, err));
        CHECK(next.action == follow(r, first, !b));
      }
    }
  }
}

void steering() {
  reset(4, 2, 1);
  m.joint = true;
  m.weights[0] = UINT64_MAX - 1;
  for (size_t r = 0; r < 2; ++r)
    for (size_t j = 0; j < 4; ++j) {
      m.values[r][j] = {r+1, {7}, UINT64_MAX - 1, 3};
      m.insurance[j] = 4 - j;
    }
  // Weighted values exceed 64 bits. Both methods have a full score tie.
  m.values[0][2].proof_utility = UINT64_MAX;
  m.values[1][1].proof_utility = UINT64_MAX;
  m.values[1][0].risk = 1;
  m.values[1][3].risk = 2;
  for (int b = 0; b < 2; ++b) {
    topology_bound_meter work{allowance};
    state s{};
    decision d{};
    CHECK(prepare(m, s, work, err));
    CHECK(choose(m, s, b, true, d, work, err) && d.action == 2);
    // Arrival identifies the second donor. If all scores are tied,
    // insurance buys the most useful remaining proof before rank.
    auto tied = s;
    CHECK(observe(m, tied, d, m.values[1][2], false, work, err));
    decision second{};
    CHECK(choose(m, tied, b, false, second, work, err) && second.action == 64);
    CHECK(choose(m, tied, b, true, second, work, err) && second.action == 1 && second.insurance);
    // All remaining actions are common winners. With a proof in hand,
    // the same posterior resolves ties using risk alone.
    for (int proof = 0; proof < 2; ++proof) {
      auto after = s;
      CHECK(observe(m, after, d, {2, {9}}, proof, work, err));
      CHECK(choose(m, after, b, true, second, work, err));
      CHECK(second.action == (proof ? 0u : 1u) && !second.insurance);
    }
    topology_bound_meter tiny{1};
    const auto prior = s.work;
    CHECK(!choose(m, s, b, true, d, tiny, err) && s.work == prior && d.action == 64);
  }
  // A better expected score always overrides an appealing proof forecast.
  m.values[1][3].score[0] = 6;
  topology_bound_meter work{allowance};
  state s{};
  decision d{};
  CHECK(prepare(m, s, work, err));
  CHECK(choose(m, s, false, false, d, work, err) && d.action == 3);
}

void invalid() {
  reset(2, 2, 1);
  state s{};
  decision d{};
  topology_bound_meter work{allowance};
  CHECK(!choose(m, s, false, false, d, work, err) && d.action == 64);
  m.match = 2;
  CHECK(!prepare(m, s, work, err) && !s.owner);
  m.match = 0;
  m.weights[0] = UINT64_MAX;
  CHECK(!prepare(m, s, work, err) && err.code == errc::overflow);
  m.weights[0] = 0;
  CHECK(!prepare(m, s, work, err));
  m.weights[0] = 1;
  m.costs[1] = 0;
  CHECK(!prepare(m, s, work, err));
  m.costs[1] = 1;
  m.actions = 65;
  CHECK(!prepare(m, s, work, err));
  m.actions = 2;
  CHECK(prepare(m, s, work, err));
  const auto prepared = s.work;
  CHECK(choose(m, s, true, false, d, work, err));
  topology_bound_meter limit{s.work - prepared - 1};
  const auto observed = s.work;
  CHECK(observe(m, s, d, {}, false, work, err));
  CHECK(!observe(m, s, d, {}, false, work, err));
  CHECK(!observe(m, s, {}, {}, false, work, err));
  topology_bound_meter observation{s.work - observed - 1};
  CHECK(prepare(m, s, work, err));
  CHECK(!observe(m, s, {0}, {}, true, observation, err));
  CHECK(!s.used && !s.proof && s.mass == 2 && s.work == prepared);
  CHECK(!choose(m, s, true, false, d, limit, err) && d.action == 64 && s.work == prepared);
  CHECK(limit.stop == topology_bound_stop::work_limit);
  topology_bound_meter preparation{prepared - 1};
  CHECK(!prepare(m, s, preparation, err) && !s.owner);
}

} // namespace

int main() {
  probe();
  prefix_and_insurance();
  ratios();
  reference();
  steering();
  invalid();
}
