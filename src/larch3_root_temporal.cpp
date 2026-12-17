#include "larch3_root.hpp"

#include <ogi/io/json_writer.hpp>

namespace matsen::larch3::root_detail {
namespace {
constexpr uint64_t bound = 1'000'000'000;
uint64_t clip(uint64_t a) noexcept { return a > bound ? bound : a; }
uint64_t gain(uint64_t a, uint64_t b) noexcept { return a > b ? a-b : 0; }
} // namespace

const char* gate_name(gate_policy g) noexcept {
  switch (g) {
    case gate_policy::expand: return "expand";
    case gate_policy::base: return "base";
    case gate_policy::direction: return "direction";
    case gate_policy::temporal: return "temporal";
    case gate_policy::predictive: return "predictive";
  }
  ogi::trap();
}

// Versioned fixed-point inference with one shared positive scale. No file
// access or floating point in the controller. Reject partial models.
bool parse_coefficients(const char* token, int64_t* weights, size_t count) noexcept {
  if (!token || *token++ != 'v' || *token++ != '1') return false;
  for (size_t i = 0; i < count; ++i) {
    if (*token++ != ',') return false;
    const bool negative = *token == '-';
    if (negative) ++token;
    if (*token < '0' || *token > '9') return false;
    int64_t value{};
    do {
      value = 10*value + (*token++ - '0');
      if (value > static_cast<int64_t>(bound)) return false;
    } while (*token >= '0' && *token <= '9');
    weights[i] = negative ? -value : value;
  }
  return !*token;
}

bool parse_model(const char* token, temporal_model& model) noexcept {
  return parse_coefficients(token, model.weights, sizeof(model.weights)/sizeof(model.weights[0]));
}

// Observations for the current fork stop before publishing either alternative.
// Neither the following request nor its proof receipt can enter these features.
bool decide(problem& p, const response& winner, bool& accept) noexcept {
  const auto& c = p.cap.context;
  auto& r = p.stats;
  auto& t = r.temporal;
  auto& f = t.features;
  const auto before = p.work.spent;
  if (!p.work.take(3*feature_count+32)) return false;
  if (winner.total < winner.cost || r.baseline < r.total) return p.invalid("invalid temporal price");
  // Direct channels. Split the two directions of a signed change to avoid
  // unsigned underflow. The final tree may be better than this chart.
  f[0] = r.baseline;
  f[1] = r.baseline-r.total;
  f[2] = gain(r.total,winner.total);
  f[3] = r.ua;
  f[4] = winner.total-winner.cost;
  f[5] = c.nominated;
  f[6] = c.nominated && c.absent < c.present;
  f[7] = gain(c.present,c.absent);
  f[8] = gain(c.absent,c.present);
  f[9] = c.positions;
  f[10] = r.expansion.seeds;
  f[11] = r.expansion.neighbors;
  // Current complementarity and repeated opportunity on this exact support.
  f[12] = p.measured.positive;
  f[13] = p.measured.negative;
  f[14] = p.measured.joint_only;
  f[15] = r.truncated;
  const auto add = [&](uint64_t id) {
    if (id == none) return true;
    if (id >= r.marks) return false;
    if (id < p.effects.size()) {
      f[16] += clip(p.effects[id].enabled);
      f[17] += clip(p.effects[id].displaced);
    }
    if (id < p.prior.size()) {
      const auto& x = p.prior[id];
      f[18] += x.seen != 0;
      f[19] += clip(x.enabled);
      f[20] += clip(x.displaced);
      f[21] += clip(x.attempts);
      f[22] += clip(x.age);
    }
    return true;
  };
  if (winner.pivot_used && !add(r.expansion.pivot)) return p.invalid("invalid temporal pivot");
  for (auto mark : winner.marks)
    if (!add(mark)) return p.invalid("invalid temporal mark");
  f[23] = r.history.matched;
  f[24] = r.history.present;
  f[25] = c.request;
  f[26] = c.previous_gain;
  f[27] = c.tick / 1000;
  for (auto& x : f) x = clip(x);
  t.evaluated = winner.total < r.total;
  t.candidate = winner.total;
  t.before_ua = r.ua;
  t.ua = winner.total-winner.cost;
  accept = t.evaluated;
  if (accept) switch (p.cap.gate) {
    case gate_policy::expand: break;
    case gate_policy::base: accept = false; break;
    case gate_policy::direction:
      accept = !c.nominated || f[6];
      break;
    case gate_policy::temporal: {
      // Preserve direct gains beyond the UA reduction. Require evidence
      // for a UA-only gain when the next request favors a present clade.
      const auto standalone = gain(f[2],gain(f[3],f[4]));
      const auto support = standalone + f[7] + f[19];
      const auto opposition = f[8] + f[20];
      accept = support > opposition || (support == opposition && (!c.nominated || f[6]));
      break;
    }
    case gate_policy::predictive: {
      const auto& w = p.cap.model.weights;
      __int128_t score = w[0];
      for (size_t j = 0; j < feature_count; ++j) score += __int128_t{w[j+1]} * f[j];
      accept = score > 0;
      break;
    }
  }
  t.chosen = accept;
  t.decision_work = p.work.spent - before;
  return true;
}

void temporal_fields(ogi::io::json_writer& j, const limits& cap, const result& r) noexcept {
  const auto& c = cap.context;
  const auto& t = r.temporal;
  const auto& h = r.history;
  const auto price = [&](const char* key, uint64_t value) {
    j.key(key);
    if (value == none) j.null();
    else j.number(value);
  };
  j.field("version", 1u).field("gate", gate_name(cap.gate))
    .field("epoch", c.epoch).field("generation", c.generation)
    .field("request", c.request).field("tick", c.tick)
    .field("nominated", c.nominated).field("preview_capped", c.preview_capped)
    .field("present", c.present).field("absent", c.absent).field("cut", c.cut)
    .field("positions", c.positions).field("previous", c.previous)
    .field("previous_ua", c.previous_ua).field("previous_gain", c.previous_gain)
    .field("preview_work", c.preview_work).field("lineage_work", t.lineage_work)
    .field("probe_work", t.probe_work).field("lookup_work", t.lookup_work)
    .field("update_work", t.update_work).field("decision_work", t.decision_work)
    .field("matched", h.matched).field("changed", h.changed).field("adopted", h.present)
    .field("expired", h.expired).field("size", h.size)
    .field("positive", r.measured.positive).field("negative", r.measured.negative)
    .field("joint_only", r.measured.joint_only)
    .field("evaluated", t.evaluated).field("chosen", t.chosen);
  price("candidate", t.candidate);
  price("before_ua", t.before_ua);
  price("ua", t.ua);
  j.key("features").array();
  for (auto x : t.features) j.number(x);
  j.end();
}
} // namespace matsen::larch3::root_detail
