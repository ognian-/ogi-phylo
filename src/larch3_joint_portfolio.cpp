#include "larch3_joint_portfolio.hpp"

namespace matsen::larch3::portfolio {
namespace {

using wide = __uint128_t;

uint64_t bit(size_t i) noexcept {
  return uint64_t{1} << i;
}

uint64_t mask(size_t n) noexcept {
  return n == 64 ? UINT64_MAX : bit(n) - 1;
}

size_t pop(uint64_t& bits) noexcept {
  const size_t i = size_t(__builtin_ctzll(bits));
  bits &= bits - 1;
  return i;
}

size_t depth(const model& m) noexcept {
  return m.match ? m.match : m.stages;
}

bool valid(const model& m) noexcept {
  return m.actions && m.actions <= 64 && m.donors && m.donors <= 64 && m.stages && m.stages <= 9 &&
         m.match <= m.stages;
}

bool ready(const model& m, const state& s, error& err) noexcept {
  return (s.owner == &m && valid(m) && s.support && !(s.support & ~mask(m.donors))) ||
         fail(err, errc::malformed, 0, "unprepared portfolio");
}

// A weighted score fits in 128 bits since the total mass fits in 64.
// Compare two ratios by exact 192-bit cross products.
struct product {
  wide high;
  uint64_t low;
};

product multiply(wide score, uint64_t cost) noexcept {
  const auto low = wide{uint64_t(score)} * cost;
  return {(score >> 64) * cost + (low >> 64), uint64_t(low)};
}

bool better(wide a, uint64_t ac, wide b, uint64_t bc) noexcept {
  const auto lhs = multiply(a, bc), rhs = multiply(b, ac);
  return lhs.high == rhs.high ? lhs.low > rhs.low : lhs.high > rhs.high;
}

struct policy {
  const model& m;
  const state& s;
  topology_bound_meter& work;
  wide utility[64]{}, risk[64]{};

  uint64_t score(size_t r, size_t a) const noexcept { return m.values[r][a].score[m.stages - 1]; }

  // One common denominator (the surviving mass) for every candidate.
  // Rebuild after feedback as a shorter prefix may restore earlier donors.
  bool condition() noexcept {
    if (!m.joint) return true;
    const auto unused = mask(m.actions) & ~s.used;
    const auto charge = 1 + 2 * __builtin_popcountll(unused);
    for (auto scan = s.support; scan;) {
      if (!work.take(charge)) return false;
      const auto r = pop(scan);
      const wide weight = m.weights[r];
      for (auto actions = unused; actions;) {
        const auto j = pop(actions);
        const auto& t = m.values[r][j];
        if (!s.proof) utility[j] += weight * t.proof_utility;
        risk[j] += weight * t.risk;
      }
    }
    return true;
  }

  bool prefer(size_t j, size_t current, bool insurance = false) const noexcept {
    if (current == 64) return true;
    if (m.joint) {
      if (utility[j] != utility[current]) return utility[j] > utility[current];
      if (risk[j] != risk[current]) return risk[j] < risk[current];
    }
    if (insurance && m.insurance[j] != m.insurance[current])
      return m.insurance[j] < m.insurance[current];
    return j < current;
  }

  bool first(size_t& action) noexcept {
    wide lowest{};
    for (size_t j = 0; j < m.actions; ++j) {
      if (!work.take(m.donors)) return false;
      wide cost{};
      for (size_t r = 0; r < m.donors; ++r) cost += wide{m.weights[r]} * score(r, j);
      if (action == 64 || cost < lowest || (cost == lowest && prefer(j, action))) {
        lowest = cost;
        action = j;
      }
    }
    return true;
  }

  // A probe might have no immediate advantage. Its distinct responses
  // can still reveal which second action attains the best score.
  bool pilot(size_t& action) noexcept {
    wide minimum{}, fewest{};
    const auto steps = depth(m);
    for (size_t j = 0; j < m.actions; ++j) {
      if (!work.take(m.donors)) return false;
      bool slots = true;
      for (size_t r = 0; r < m.donors; ++r)
        if (!m.values[r][j].slot) slots = false;
      wide loss{}, calls = s.mass;
      uint64_t pending = s.support;
      while (pending) {
        const auto initial = size_t(__builtin_ctzll(pending));
        const auto& key = m.values[initial][j];
        uint64_t cell{}, mass{}, common = mask(m.actions);
        wide required{};
        for (auto scan = pending; scan;) {
          if (!work.take(steps + 2)) return false;
          const auto r = pop(scan);
          const auto& value = m.values[r][j];
          if (slots && key.slot != value.slot) continue;
          size_t i{};
          while (i < steps && key.score[i] == value.score[i]) ++i;
          if (i != steps) continue;
          cell |= bit(r);
          mass += m.weights[r];
          const auto gap = score(r, j) - s.minima[r];
          if (gap) {
            common &= s.winners[r];
            required += wide{m.weights[r]} * gap;
          }
        }
        pending &= ~cell;
        if (!required) continue;
        // A nonempty intersection attains every outstanding minimum.
        // Otherwise minimize the remaining loss with one shared action.
        calls += mass;
        if (common) continue;
        auto least = required;
        for (size_t k = 0; k < m.actions; ++k) {
          if (!work.take()) return false;
          if (j == k) continue;
          wide rest{};
          for (auto scan = cell; scan && rest < least;) {
            if (!work.take()) return false;
            const auto r = pop(scan);
            const auto a = score(r, j), b = score(r, k);
            rest += wide{m.weights[r]} * ((a < b ? a : b) - s.minima[r]);
          }
          if (rest < least) least = rest;
        }
        loss += least;
      }
      if (action == 64 || loss < minimum ||
          (loss == minimum && (calls < fewest || (calls == fewest && prefer(j, action))))) {
        minimum = loss;
        fewest = calls;
        action = j;
      }
    }
    return true;
  }

  bool next(bool per_cost, size_t& action) noexcept {
    auto candidates = mask(m.actions) & ~s.used;
    auto common = candidates;
    uint64_t needed{};
    wide possible{};
    for (auto scan = s.support; scan;) {
      if (!work.take()) return false;
      const auto r = pop(scan);
      if (s.minima[r] >= s.best) continue;
      needed |= bit(r);
      common &= s.winners[r];
      possible += wide{m.weights[r]} * (s.best - s.minima[r]);
    }
    if (!needed) return true;
    wide gain{};
    uint64_t cost{1};
    // A common winner collects the entire remaining gain. A cheaper
    // partial improvement can beat its ratio. An equally priced one cannot.
    for (auto scan = common; scan;) {
      if (!work.take()) return false;
      const auto j = pop(scan);
      const auto charge = per_cost ? m.costs[j] : 1;
      if (action == 64 || charge < cost || (charge == cost && prefer(j, action))) {
        action = j;
        if (!per_cost && !m.joint) return true;
        gain = possible;
        cost = charge;
      }
    }
    if (common && !per_cost) return true;
    candidates &= ~common;
    while (candidates) {
      if (!work.take()) return false;
      const auto j = pop(candidates);
      if (common && m.costs[j] >= cost && gain == possible) continue;
      wide value{};
      for (auto scan = needed; scan;) {
        if (!work.take()) return false;
        const auto r = pop(scan);
        const auto end = score(r, j);
        if (end < s.best) value += wide{m.weights[r]} * (s.best - end);
      }
      const auto charge = per_cost ? m.costs[j] : 1;
      if (better(value, charge, gain, cost) ||
          (value && prefer(j, action) && !better(gain, cost, value, charge))) {
        gain = value;
        cost = charge;
        action = j;
      }
    }
    return true;
  }
};

bool finish(const state& s, topology_bound_meter& work, uint64_t before, uint64_t& total,
            error& err) noexcept {
  return work.take(0) && (checked_add(s.work, work.used - before, total) ||
                          fail(err, errc::overflow, 0, "portfolio work overflow"));
}

} // namespace

bool prepare(const model& m, state& s, topology_bound_meter& work, error& err) noexcept {
  s = {};
  err = {};
  const auto before = work.used;
  if (!valid(m)) return fail(err, errc::malformed, 0, "invalid portfolio dimensions");
  state tmp{};
  tmp.owner = &m;
  tmp.support = tmp.slots = mask(m.donors);
  tmp.matching = depth(m);
  if (!work.take(m.actions + tmp.matching)) return false;
  for (size_t i = 0; i < tmp.matching; ++i) tmp.prefixes[i] = tmp.support;
  for (size_t j = 0; j < m.actions; ++j)
    if (!m.costs[j]) return fail(err, errc::malformed, j, "zero portfolio cost");
  for (size_t r = 0; r < m.donors; ++r) {
    if (!work.take(1 + m.actions)) return false;
    if (!m.weights[r]) return fail(err, errc::malformed, r, "zero portfolio weight");
    if (!checked_add(tmp.mass, m.weights[r], tmp.mass))
      return fail(err, errc::overflow, r, "portfolio weight overflow");
    tmp.minima[r] = UINT64_MAX;
    for (size_t j = 0; j < m.actions; ++j) {
      const auto cost = m.values[r][j].score[m.stages - 1];
      if (cost < tmp.minima[r]) {
        tmp.minima[r] = cost;
        tmp.winners[r] = 0;
      }
      if (cost == tmp.minima[r]) tmp.winners[r] |= bit(j);
    }
  }
  if (!finish(s, work, before, tmp.work, err)) return false;
  s = tmp;
  return true;
}

bool choose(const model& m, state& s, bool bellman, bool insure, decision& out, topology_bound_meter& work,
            error& err) noexcept {
  out = {};
  err = {};
  const auto before = work.used;
  if (!ready(m, s, err) || !work.take()) return false;
  decision d{};
  d.prefix = s.matching;
  d.recovered = !s.slots || d.prefix != depth(m);
  policy p{m, s, work};
  if (!s.insured && s.calls < m.actions) {
    if (!p.condition()) return false;
    if (!s.calls) {
      if (!(bellman ? p.pilot(d.action) : p.first(d.action))) return false;
    } else if (!p.next(!bellman || s.calls != 1, d.action))
      return false;
    if (d.action == 64 && insure && !s.proof) {
      if (!work.take(m.actions)) return false;
      for (size_t j = 0; j < m.actions; ++j)
        if (!(s.used & bit(j)) && m.insurance[j] && p.prefer(j, d.action, true))
          d.action = j;
      d.insurance = d.action != 64;
    }
  }
  uint64_t total{};
  if (!finish(s, work, before, total, err)) return false;
  s.work = total;
  out = d;
  return true;
}

bool observe(const model& m, state& s, decision d, const trajectory& actual, bool proof,
             topology_bound_meter& work, error& err) noexcept {
  err = {};
  const auto before = work.used;
  if (!ready(m, s, err)) return false;
  if (s.insured || d.action >= m.actions || (s.used & bit(d.action)) ||
      (d.insurance && (!s.calls || s.proof || !m.insurance[d.action])))
    return fail(err, errc::malformed, d.action, "invalid portfolio observation");
  const auto steps = depth(m);
  auto slots = s.slots;
  uint64_t prefix[9]{};
  if (!work.take(steps)) return false;
  for (size_t i = 0; i < steps; ++i) prefix[i] = s.prefixes[i];
  for (size_t r = 0; r < m.donors; ++r) {
    if (!work.take(steps + 1)) return false;
    const auto& predicted = m.values[r][d.action];
    if (predicted.slot && actual.slot && predicted.slot != actual.slot) slots &= ~bit(r);
    size_t i{};
    while (i < steps && actual.score[i] == predicted.score[i]) ++i;
    // Keep masks for every earlier checkpoint. An off-model observation
    // can restore donors that matched the shorter prefix of every probe.
    for (; i < steps; ++i) prefix[i] &= ~bit(r);
  }
  const auto base = slots ? slots : mask(m.donors);
  auto matched = steps;
  while (matched && !(prefix[matched - 1] & base)) --matched;
  const auto support = matched ? prefix[matched - 1] & base : base;
  auto mass = s.mass;
  // Remove departures before adding re-entering donors to avoid overflow.
  for (auto scan = s.support & ~support; scan;) {
    if (!work.take()) return false;
    mass -= m.weights[pop(scan)];
  }
  for (auto scan = support & ~s.support; scan;) {
    if (!work.take()) return false;
    mass += m.weights[pop(scan)];
  }
  uint64_t total{};
  if (!finish(s, work, before, total, err)) return false;
  s.work = total;
  s.slots = slots;
  for (size_t i = 0; i < steps; ++i) s.prefixes[i] = prefix[i];
  s.matching = matched;
  s.support = support;
  s.mass = mass;
  if (matched < steps || !slots) ++s.stalls;
  s.used |= bit(d.action);
  ++s.calls;
  s.proof |= proof;
  s.insured = d.insurance;
  const auto value = actual.score[m.stages - 1];
  if (value < s.best) s.best = value;
  return true;
}

} // namespace matsen::larch3::portfolio
