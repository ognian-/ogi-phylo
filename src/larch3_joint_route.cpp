#include "larch3_joint_route.hpp"
#include <ogi/string_view.hpp>

namespace matsen::larch3::routing {
const char* name(arm a) noexcept {
  switch (a) {
    case arm::base: return "base";
    case arm::expand: return "expand";
    case arm::wide: return "wide";
    case arm::retain: return "retain";
    case arm::uphill: return "uphill";
    case arm::exchange: return "exchange";
    case arm::automatic: return "auto";
    case arm::rank: return "rank";
    case arm::abstain: return "abstain";
    case arm::wait_wide: return "wait-wide";
    case arm::wait_exchange: return "wait-exchange";
    case arm::discover: return "discover";
    case arm::off: return "off";
  }
  return "unknown";
}

namespace {
bool number(const char*& p, uint64_t limit, uint64_t& value) noexcept {
  if (*p < '0' || *p > '9') return false;
  value = 0;
  do {
    const auto digit = static_cast<uint64_t>(*p++ - '0');
    if (value > (limit - digit)/10) return false;
    value = 10*value + digit;
  } while (*p >= '0' && *p <= '9');
  return true;
}
template<size_t N, size_t M>
bool parse_rows(const char*& p, predictor<N> (&models)[M], size_t count = M) noexcept {
  if (count > M) return false;
  for (size_t i = 0; i < count; ++i) {
    auto& model = models[i];
    if (*p++ != ',' || !number(p, UINT64_MAX-1, model.cost)) return false;
    for (auto& c : model.coefficients) {
      if (*p++ != ',') return false;
      const bool negative = *p == '-';
      if (negative) ++p;
      uint64_t x{};
      if (!number(p, 1'000'000'000, x)) return false;
      c = static_cast<int64_t>(x);
      if (negative) c = -c;
    }
  }
  return !*p;
}

constexpr uint64_t always = 1'000'000'000'000'000'000;
bool parse_gate(menu& m) noexcept {
  const char* p = m.gate;
  if (m.rank_rows != schedules || *p++ != 'g' || *p++ != '1' || *p++ != ',') return false;
  if (*p == '-') {
    ++p;
    if (*p++ != '1') return false;
    m.threshold = -1;
  } else {
    uint64_t limit{};
    if (!number(p, always, limit)) return false;
    m.threshold = static_cast<int64_t>(limit);
  }
  return parse_rows(p, m.cheap) && !m.cheap[2].cost;
}

void screen(const menu& m, uint64_t available, decision& d) noexcept {
  // Use only the first fork's ordinary twelve features. The ordinary
  // six-arm reservation already covers all five gate scores.
  d.gated = true;
  auto& gate = d.gate;
  gate.available = available;
  gate.threshold = m.threshold;
  int64_t first = INT64_MIN, second = INT64_MIN;
  for (size_t i = 0; i < schedules; ++i) {
    const auto& row = m.cheap[i];
    auto value = row.coefficients[0];
    for (size_t j = 0; j < dimensions; ++j)
      value += row.coefficients[j+1] * static_cast<int64_t>(d.features[j]);
    gate.scores[i] = value;
    if (row.cost > available) continue;
    if (value > first) {
      second = first;
      first = value;
      gate.choice = rank_order[i];
      gate.estimate = row.cost;
    } else if (value > second) second = value;
  }
  // Abstention is always affordable. If it is the only feasible row,
  // only the explicit always-buy threshold should trigger the pilot.
  // Any real gap is at most 2 * (1e9 + 12 * 1e9 * 1e7).
  gate.gap = second == INT64_MIN ? always : static_cast<uint64_t>(first-second);
  d.buy = m.threshold >= 0 && gate.gap <= static_cast<uint64_t>(m.threshold);
  if (!d.buy) {
    d.choice = gate.choice;
    d.estimate = gate.estimate;
    d.reason = "gate";
  }
}

constexpr uint64_t ceiling = 10'000'000;
uint64_t clip(uint64_t a) noexcept { return a > ceiling ? ceiling : a; }
void accumulate(uint64_t& x, uint64_t amount) noexcept { x = clip(x + clip(amount)); }
} // namespace

bool parse(menu& m, const char* policy) noexcept {
  if (!policy) return !m.token && !m.gate && !m.budget;
  if (!m.budget || m.budget == UINT64_MAX) return false;
  m.policy = arm::off;
  for (size_t i = 0; i < static_cast<size_t>(arm::off); ++i) {
    const auto a = static_cast<arm>(i);
    if (ogi::string_view{policy} == name(a)) m.policy = a;
  }
  if (m.policy == arm::off || (m.gate && (m.policy != arm::rank || !m.token)) ||
      (m.policy == arm::rank && !m.rank_work) ||
      (m.rank_work && m.policy != arm::rank && m.policy != arm::abstain &&
       m.policy != arm::wide && m.policy != arm::exchange && !deferred(m.policy))) return false;
  const char* p = m.token;
  if (!p) return true;
  if (m.policy == arm::rank) {
    if (*p++ != 'r' || (*p != '1' && *p != '2')) return false;
    m.rank_rows = *p++ == '1' ? 3 : schedules;
    return *p++ == ',' && number(p, 1'000'000'000, m.margin) &&
           parse_rows(p, m.ranks, m.rank_rows) && !m.ranks[2].cost &&
           (!m.gate || parse_gate(m));
  }
  if (m.policy != arm::automatic || *p++ != 'p' || *p++ != '1') return false;
  return parse_rows(p, m.models);
}

bool decide(const menu& m, const joint_profile& owner, const joint_profile* const* donors,
            size_t count, uint64_t nodes, uint64_t edges, uint64_t gap, uint64_t left,
            uint64_t deadline, bool can_retain, bool previous, arm schedule,
            uint64_t previous_cost, bool stalled, decision& d, error& err) noexcept {
  d = {};
  d.buy = !previous && m.rank_work && !m.gate;
  topology_bound_meter meter{left};
  meter.deadline_ns = deadline;
  const auto pay = [&](uint64_t n) {
    const bool ok = meter.take(n);
    d.work = meter.stop == topology_bound_stop::work_limit ? left : meter.used;
    if (!ok && meter.stop == topology_bound_stop::deadline) d.reason = "deadline";
    return ok;
  };
  if (!pay(48 + arms*(dimensions + 2))) return true;
  // Only previously checked original-coordinate costs are available here.
  // Reserve the same feature pass in the fixed arms used for training.
  auto& x = d.features;
  x[0] = clip(nodes);
  x[1] = clip(edges);
  x[2] = clip(owner.scores.size());
  x[3] = clip(owner.total);
  x[4] = clip(owner.ua);
  x[5] = clip(gap);
  for (size_t i = 0; i < count; ++i) {
    const auto& donor = *donors[i];
    if (!donor.tree) continue;
    if (donor.scores.size() != owner.scores.size())
      return fail(err, errc::invalid_graph, i, "router profile basis changed");
    ++x[6];
    bool better{}, worse{};
    for (size_t k = 0; k < owner.scores.size(); ++k) {
      if (!pay(4)) return true;
      const auto a = owner.scores[k], b = donor.scores[k];
      if (a > b) { better = true; accumulate(x[7], a-b); accumulate(x[9], 1); }
      if (a < b) { worse = true; accumulate(x[8], b-a); accumulate(x[10], 1); }
    }
    if (better && worse) ++x[11];
  }
  if (!pay(0)) return true;
  d.contested = x[11] || (x[7] && x[8]);
  const auto available = left-d.work;
  if (!available) return true;
  if (m.policy == arm::rank) {
    d.choice = previous ? continuation(schedule) : arm::abstain;
    d.reason = previous ? "continuation" : "rank_incomplete";
    if (!previous && m.gate) screen(m, available, d);
  } else if (previous && deferred(m.policy)) {
    d.choice = continuation(m.policy);
    d.reason = "continuation";
  } else if (m.policy != arm::automatic) {
    d.choice = m.policy;
    d.reason = "fixed";
  } else if (previous && m.token) {
    // The exported model predicts whole trajectories from their common
    // initial fork. Do not query it again on a post-treatment observation.
    d.choice = schedule;
    d.reason = "continuation";
  } else if (m.token) {
    d.choice = arm::base;
    d.reason = "utility";
    int64_t best = INT64_MIN;
    for (size_t i = 0; i < arms; ++i) {
      const auto a = static_cast<arm>(i);
      const auto& model = m.models[i];
      if (model.cost > available ||
          ((a == arm::retain || a == arm::uphill) && !d.contested) ||
          (a == arm::retain && !can_retain)) continue;
      auto value = model.coefficients[0];
      for (size_t k = 0; k < dimensions; ++k)
        value += model.coefficients[k+1]*static_cast<int64_t>(x[k]);
      if (value > best) {
        best = value;
        d.choice = a;
        d.estimate = model.cost;
      }
    }
    if (best == INT64_MIN) d.reason = "budget_fallback";
  } else {
    // A cold chart estimate is only an advisory trigger. The hard cap
    // below the controller always limits actual work, including failure.
    d.estimate = previous ? previous_cost : 256*(1+x[0]+x[1]+x[2]);
    d.choice = arm::base;
    d.reason = "no_competition";
    if (d.contested) {
      if (d.estimate > available/2) d.reason = "budget_fallback";
      else if (stalled && previous) { d.choice = arm::uphill; d.reason = "stalled"; }
      else if (can_retain && x[11] >= 2 && d.estimate <= available/4) {
        d.choice = arm::retain;
        d.reason = "opposed_donors";
      } else {
        d.choice = arm::expand;
        d.reason = "competition";
      }
    }
  }
  if (m.policy == arm::automatic && !m.token && previous && (!d.contested || previous_cost > available)) {
    d.choice = arm::base;
    d.reason = d.contested ? "budget_fallback" : "no_competition";
  }
  if (d.choice == arm::retain && !can_retain) {
    d.choice = arm::base;
    d.reason = "retention_unavailable";
  }
  return true;
}
} // namespace matsen::larch3::routing
