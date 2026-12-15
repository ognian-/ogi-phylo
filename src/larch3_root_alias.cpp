#include "larch3_root.hpp"
#include "larch3_root_alias.hpp"

namespace matsen::larch3::root_detail {
bool direct_model(const temporal_model& model) noexcept {
  for (size_t i = 0; i <= feature_count; ++i) {
    const auto w = model.weights[i];
    if (w < -1'000'000'000 || w > 1'000'000'000 || (i > direct_features && w)) return false;
  }
  return true;
}

const char* focus_name(retain_focus focus) noexcept {
  switch (focus) {
    case retain_focus::off: return "off";
    case retain_focus::ties: return "ties";
    case retain_focus::motion: return "motion";
    case retain_focus::flip: return "flip";
  }
  return "unknown";
}

namespace {
// Use the ordinary predictive tie breaks to determine the direct leader.
// A tie in the scalar prediction alone does not establish an alias.
bool leader(const right& a, const right& b) noexcept {
  if (a.direct != b.direct) return a.direct > b.direct;
  if (a.triple_best != b.triple_best) return a.triple_best > b.triple_best;
  if (a.triple_sum != b.triple_sum) return a.triple_sum > b.triple_sum;
  if (a.pair_best != b.pair_best) return a.pair_best > b.pair_best;
  if (a.pair_sum != b.pair_sum) return a.pair_sum > b.pair_sum;
  return a.mark < b.mark;
}

bool equal(const right& a, const right& b, size_t begin, size_t end) noexcept {
  for (size_t i = begin; i < end; ++i)
    if (a.features[i] != b.features[i]) return false;
  return true;
}
} // namespace

bool alias_gate(problem& p) noexcept {
  const auto focus = p.cap.focus;
  if (focus == retain_focus::off) return true;
  if (!p.work.take(feature_count+1)) return false;
  if (p.cap.retention != retain_order::predictive || !direct_model(p.cap.base) ||
      p.rights.size() > 128 || p.stats.baseline == none)
    return p.invalid("invalid focused retention model or panel");

  auto& stats = p.stats.retention;
  stats.aliases = stats.overlap = stats.births = stats.losses = stats.moves = stats.flips = 0;
  stats.distinct = stats.intervention = false;
  stats.evidence = "none";
  const right* top{};
  for (auto& r : p.rights) {
    if (!p.work.take(3*direct_features + 8)) return false;
    r.direct = p.cap.base.weights[0];
    for (size_t i = 0; i < direct_features; ++i) {
      // The transport clip and coefficient bound imply |score| < 2^57.
      if (r.features[i] > 10'000'000) return p.invalid("invalid direct feature range");
      r.direct += p.cap.base.weights[1+i] * static_cast<int64_t>(r.features[i]);
    }
    r.effective = r.direct;
    r.bucket = 0;
    if (r.cost == p.stats.baseline && (!top || leader(r, *top))) top = &r;
  }
  if (!top) return p.work.take(0);

  right* group[128]{};
  uint64_t movement{};
  for (auto& r : p.rights) {
    if (!p.work.take(feature_count + 10)) return false;
    if (r.cost != p.stats.baseline || !equal(r, *top, 0, direct_features)) continue;
    group[stats.aliases++] = &r;
    stats.distinct |= !equal(r, *top, direct_features, feature_count);
    stats.overlap += r.features[14];
    stats.births += r.features[15];
    stats.losses += r.features[16];
    stats.moves += r.rises + r.falls;
    stats.flips += r.flips;
    movement += r.motion;
  }
  // Aggregate directed incidences on the top class only. Changes to
  // conditional gains can produce drift without a mixed-effect change.
  if (!stats.distinct) return p.work.take(0);
  stats.evidence = stats.flips ? "flip" : stats.moves ? "motion" :
                   movement ? "drift" : "exposure";
  stats.intervention = focus == retain_focus::ties ||
      (focus == retain_focus::motion && stats.moves) ||
      (focus == retain_focus::flip && stats.flips);
  if (stats.intervention) {
    if (!p.work.take(stats.aliases)) return false;
    // The bucket keeps even a negative history prediction in the top
    // equivalence class. All other contacts retain direct order and score.
    for (size_t i = 0; i < stats.aliases; ++i) {
      group[i]->bucket = 1;
      group[i]->effective = group[i]->value;
    }
  }
  return p.work.take(0);
}
} // namespace matsen::larch3::root_detail
