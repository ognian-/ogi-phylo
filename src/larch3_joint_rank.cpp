#include "larch3_joint_rank.hpp"
#include "larch3_root.hpp"

#include <ogi/io/json_writer.hpp>

namespace matsen::larch3::routing {
namespace {
using root_detail::none;
using ogi::io::json_writer;

void decimal(json_writer& j, int64_t value) noexcept {
  char text[22]{};
  size_t i = sizeof(text)-1;
  auto n = static_cast<uint64_t>(value);
  if (value < 0) n = 0-n;
  do { text[--i] = static_cast<char>('0' + n%10); n /= 10; } while (n);
  if (value < 0) text[--i] = '-';
  j.string(text+i);
}
} // namespace

void gate_fields(json_writer& j, const decision& d) noexcept {
  if (!d.gated) return;
  const auto& g = d.gate;
  j.key("gate").object().field("choice",name(g.choice)).field("estimate",g.estimate)
    .field("available",g.available).field("gap",g.gap).field("buy",d.buy).key("threshold");
  decimal(j,g.threshold);
  j.key("scores").array();
  for (auto v : g.scores) decimal(j,v);
  j.end().end();
}

pilot::pilot(const menu& config, decision& action, uint64_t available) noexcept
    : m{config}, d{action}, allowance{m.rank_work < available ? m.rank_work : available} {
  for (size_t i = 0; i < dimensions; ++i) features[i] = d.features[i];
}

void pilot::failed(const char* stop, uint64_t used) noexcept {
  s.complete = false;
  s.stop = stop;
  work = used;
  // Do not expose a partial matrix as a complete feature vector.
  s.count = s.chosen = 0;
  if (watch && !observed.complete) observed.initial = !watch->initialized;
  if (d.gated && d.buy) {
    // Keep the original cheap choice if still affordable after paying
    // for the failed measurement. Do not select a different runner-up.
    const auto& g = d.gate;
    const bool fits = used <= g.available && g.estimate <= g.available-used;
    d.choice = fits ? g.choice : arm::abstain;
    d.estimate = fits ? g.estimate : 0;
    d.reason = fits ? "gate_incomplete" : "gate_budget";
  }
}

bool pilot::measure(root_detail::problem& p) noexcept {
  prefix = p.work.spent;
  grammar = p.stats.grammar_work;
  chart = p.stats.chart_work;
  marks = p.stats.marks;
  partitions = p.stats.partitions;
  roots = p.stats.roots;
  // The same reserve covers inference for up to five 48-slope rows,
  // feature assembly and the compact record in both models and controls.
  if (!p.work.take(256 + 3*rank_features + 2*m.panel*m.panel) ||
      !root_detail::rank_probe(p, m.panel, s, m.interaction)) return false;
  if (watch && !root_detail::watch(p, s, *watch, observed)) {
    s.complete = false;
    return false;
  }
  if (!s.complete || s.count > m.panel || s.chosen > 3 || p.work.spent > p.cap.work_limit)
    return p.invalid("inconsistent rank pilot");
  work = p.work.spent;
  const auto left = p.cap.work_limit - work;
  const auto& c = s.cost;
  // r1 and r2. The pre-existing 12 site-demand features precede the grammar,
  // structural workload, direct response and spectral blocks respectively.
  const uint64_t x[]{
    marks, partitions, roots, s.root_replies, s.root_width, s.at_incumbent,
    s.near_incumbent, s.near_cheapest, s.root_gain, s.single_gain,
    c.branching, c.max_fan, c.local_products, c.observed_products,
    c.degree2_products, c.wide_products, c.exchange_products, c.exchange_width,
    c.exchange_bits, c.exchange_wide,
    s.singles, s.strict, s.joint_only, s.votes, s.vote_gain, s.lift,
    s.count, s.mass, s.distinct, s.chosen,
    s.modular, s.positive, s.negative, s.participation_ppm, s.stable_ppm, s.largest_ppm
  };
  static_assert(sizeof(x)/sizeof(*x) == rank_features-dimensions);
  for (size_t i = dimensions; i < rank_features; ++i) {
    const auto value = x[i-dimensions];
    features[i] = value > 10'000'000 ? 10'000'000 : value;
  }
  if (m.policy == arm::rank && m.token) {
    evaluated = true;
    for (size_t i = 0; i < m.rank_rows; ++i) {
      const auto& weights = m.ranks[i].coefficients;
      auto value = weights[0];
      // Bound < 49 * 10^9 * 10^7 even at the clipping limits.
      for (size_t k = 0; k < rank_features; ++k)
        value += weights[k+1]*static_cast<int64_t>(features[k]);
      scores[i] = value;
    }
    auto best = scores[2] + static_cast<int64_t>(m.margin);
    d.choice = arm::abstain;
    d.estimate = 0;
    d.reason = "rank_budget";
    for (size_t i = 0; i < m.rank_rows; ++i) {
      if (i == 2 || m.ranks[i].cost > left) continue;
      if (scores[i] > best) {
        best = scores[i];
        d.estimate = m.ranks[i].cost;
        d.choice = rank_order[i];
        d.reason = "rank_model";
      } else if (d.choice == arm::abstain) d.reason = "rank_abstain";
    }
  } else if (m.policy == arm::rank) {
    // A cold control. Prefer the already-paid prefix when there are
    // independent modes or the full union has a wider product envelope.
    d.reason = "rank_heuristic";
    if (left < prefix/4 || s.cheapest >= s.incumbent) d.choice = arm::abstain;
    // The unmarked union itself can beat the current literal even if no
    // additional contact improves that union. Preserve the cheaper reply.
    else if (!s.root_gain || s.modular >= 2 ||
             (c.exchange_bits > c.wide_bits && c.exchange_bits - c.wide_bits > 2))
      d.choice = arm::wide;
    else d.choice = arm::exchange;
  }
  if (!left) { d.choice = arm::off; d.reason = "work_cap"; }
  resumed = reuse && d.choice == arm::wide;
  return true;
}

void pilot::fields(json_writer& j) const noexcept {
  j.key("rank").object().field("complete", s.complete).field("stop", s.stop)
    .field("allowance", allowance).field("work", work).field("prefix_work", prefix)
    .field("grammar_work", grammar).field("base_work", chart)
    .field("marks", marks).field("partitions",partitions).field("roots", roots)
    .field("structure_work",s.structure_work).field("collect_work",s.collect_work)
    .field("index_work",s.index_work).field("chart_work",s.chart_work)
    .field("matrix_work",s.matrix_work).field("spectrum_work",s.spectrum_work)
    .field("probe_work",s.work).field("hub_policy",m.interaction ? "interaction" : "votes");
  const auto optional = [&](const char* key, uint64_t v) {
    j.key(key);
    if (v == none) j.null();
    else j.number(v);
  };
  optional("baseline",s.baseline);
  optional("incumbent",s.incumbent);
  optional("cheapest",s.cheapest);
  optional("hub",s.hub);
  optional("hub_cost",s.hub_cost);
  j.field("root_replies",s.root_replies).field("root_width",s.root_width)
    .field("at_baseline",s.at_baseline).field("at_incumbent",s.at_incumbent).field("at_cheapest",s.at_cheapest)
    .field("near_baseline",s.near_baseline).field("near_incumbent",s.near_incumbent)
    .field("near_cheapest",s.near_cheapest).field("root_gain",s.root_gain).field("single_gain",s.single_gain)
    .field("singles",s.singles).field("strict",s.strict).field("joint_only",s.joint_only)
    .field("votes",s.votes).field("vote_gain",s.vote_gain).field("lift",s.lift)
    .field("complements",s.complements).field("count",s.count).field("chosen",s.chosen)
    .field("rank",s.rank).field("positive",s.positive).field("negative",s.negative)
    .field("modular",s.modular).field("distinct",s.distinct).field("mass",s.mass)
    .field("participation_ppm",s.participation_ppm).field("stable_ppm",s.stable_ppm)
    .field("largest_ppm",s.largest_ppm).field("products",s.products).field("rows",s.rows)
    .field("width",s.width).field("active",s.active).field("reused",s.reused);
  root_detail::rank_cost_fields(j,s.cost);
  if (watch) {
    j.key("watch").object();
    root_detail::watch_fields(j, observed);
    j.end();
  }
  const auto vector = [&](const char* key, const uint64_t* values, size_t n) {
    j.key(key).array();
    for (size_t i = 0; i < n; ++i) j.number(values[i]);
    j.end();
  };
  vector("features", features, rank_features);
  vector("ids", s.ids, s.count);
  vector("gains", s.gains, s.count);
  vector("picks", s.picks, s.chosen);
  vector("predicted", s.predicted, s.chosen);
  if (evaluated) {
    j.key("scores").array();
    for (size_t i = 0; i < m.rank_rows; ++i) decimal(j,scores[i]);
    j.end();
  }
  j.key("matrix").array();
  for (size_t i = 0; i < s.count; ++i) {
    j.array();
    for (size_t k = 0; k < s.count; ++k) decimal(j,s.matrix[i][k]);
    j.end();
  }
  j.end().end();
}
} // namespace matsen::larch3::routing
