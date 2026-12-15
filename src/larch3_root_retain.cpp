#include "larch3_root.hpp"
#include "larch3_root_alias.hpp"

#include <ogi/c_string_build.hpp>
#include <ogi/io/json_writer.hpp>
#include <ogi/io/prepared_output.hpp>

namespace matsen::larch3::root_detail {
using ogi::io::json_writer;

const char* retention_name(retain_order order) noexcept {
  switch (order) {
    case retain_order::direct: return "direct";
    case retain_order::random: return "random";
    case retain_order::pair: return "pair";
    case retain_order::triple: return "triple";
    case retain_order::temporal: return "temporal";
    case retain_order::predictive: return "predictive";
  }
  return "unknown";
}

namespace {
void optional(json_writer& j, const char* name, uint64_t value) noexcept {
  j.key(name);
  if (value == none) j.null();
  else j.number(value);
}

// json_writer exposes unsigned numbers. Signed scores use exact decimal strings.
void score(json_writer& j, const char* name, int64_t value) noexcept {
  char text[22]{};
  auto i = sizeof(text)-1;
  auto n = static_cast<uint64_t>(value);
  if (value < 0) n = 0-n;
  do { text[--i] = static_cast<char>('0' + n%10); n /= 10; } while (n);
  if (value < 0) text[--i] = '-';
  j.field(name, text+i);
}

uint64_t mix(uint64_t x) noexcept {
  x = (x^(x>>30))*0xbf58476d1ce4e5b9ULL;
  x = (x^(x>>27))*0x94d049bb133111ebULL;
  return x^(x>>31);
}
uint64_t priority(lineage_id key, uint64_t seed) noexcept {
  return mix(key.lo ^ mix(key.hi ^ seed));
}

// A bottom-k sample of stable identities limits the chart independently
// of the policy. Local IDs still identify every alternative exactly.
bool panel(problem& p) noexcept {
  struct entry { uint64_t mark, hash; lineage_id key; };
  entry keep[128]{};
  const auto k = p.cap.panel;
  if (!k || k > 128) return p.invalid("invalid retention panel size");
  if (!lineage(p) || !p.work.take(p.stats.marks) || !p.allow.resize(p.stats.marks, p.err)) return false;
  // Reserve seats for repriced pilot contacts. Explicit diagnostic menus
  // are exact. Unfilled seats in a pilot are sampled by stable identity.
  const bool explicit_panel = p.cap.mark_count != 0;
  if (p.stats.seed_count > k || p.cap.mark_count > k || (explicit_panel && !p.cap.explicit_marks))
    return p.invalid("invalid forced panel seed count");
  const auto pinned = explicit_panel ? p.cap.mark_count : p.stats.seed_count;
  const auto* ids = explicit_panel ? p.cap.explicit_marks : p.stats.seed_ids;
  for (size_t i = 0; i < pinned; ++i) {
    if (!p.work.take()) return false;
    if (ids[i] >= p.stats.marks || p.allow[ids[i]]) return p.invalid("invalid forced panel mark");
    p.allow[ids[i]] = 1;
  }
  const auto size = explicit_panel ? pinned : k;
  size_t n{}, seen{};
  const auto before = [](entry a, entry b) {
    return a.hash == b.hash ? a.mark < b.mark : a.hash < b.hash;
  };
  for (size_t i = 0; i < p.alternatives.size(); ++i) {
    if (!p.work.take()) return false;
    const auto mark = p.alternatives[i].mark;
    if (mark == none) continue;
    ++seen;
    const auto key = p.lineage[i];
    if (explicit_panel && !p.allow[mark]) continue;
    auto hash = priority(key, p.cap.seed);
    if (pinned) hash = p.allow[mark] ? 0 : (hash ? hash : 1);
    const entry candidate{mark, hash, key};
    if (!p.work.take(3)) return false;
    if (n == size && !before(candidate, keep[n-1])) continue;
    auto pos = n < size ? n++ : n-1;
    while (pos && before(candidate, keep[pos-1])) {
      if (!p.work.take()) return false;
      keep[pos] = keep[pos-1];
      --pos;
    }
    keep[pos] = candidate;
  }
  if (seen != p.stats.marks) return p.invalid("inconsistent retention catalog");
  if (!p.work.take(n*n + n) || !p.rights.resize(n, p.err)) return false;
  for (size_t i = 0; i < n; ++i) {
    const auto item = keep[i];
    size_t pos = i;
    while (pos && item.mark < keep[pos-1].mark) {
      keep[pos] = keep[pos-1];
      --pos;
    }
    keep[pos] = item;
  }
  for (size_t i = 0; i < n; ++i) {
    const auto mark = keep[i].mark;
    p.allow[mark] = 1;
    p.rights[i].mark = mark;
    p.rights[i].key = keep[i].key;
  }
  p.stats.retention.panel = n;
  return true;
}

bool precedes(const limits& cap, const right& a, const right& b) noexcept {
  switch (cap.retention) {
    case retain_order::random: {
      const auto seed = cap.seed ^ 0x9e3779b97f4a7c15ULL;
      const auto x = priority(a.key, seed), y = priority(b.key, seed);
      if (x != y) return x < y;
      break;
    }
    case retain_order::temporal:
    case retain_order::predictive:
      if (cap.retention == retain_order::predictive) {
        if (cap.focus != retain_focus::off) {
          if (a.bucket != b.bucket) return a.bucket > b.bucket;
          if (a.effective != b.effective) return a.effective > b.effective;
        } else if (a.value != b.value) return a.value > b.value;
      } else if (a.temporal != b.temporal) return a.temporal > b.temporal;
      [[fallthrough]];
    case retain_order::triple:
      if (a.triple_best != b.triple_best) return a.triple_best > b.triple_best;
      if (a.triple_sum != b.triple_sum) return a.triple_sum > b.triple_sum;
      [[fallthrough]];
    case retain_order::pair:
      if (a.pair_best != b.pair_best) return a.pair_best > b.pair_best;
      if (a.pair_sum != b.pair_sum) return a.pair_sum > b.pair_sum;
      break;
    case retain_order::direct: break;
  }
  return a.mark < b.mark;
}

bool select(problem& p, uint64_t& row) noexcept {
  auto& stats = p.stats;
  auto& r = stats.retention;
  const auto& cap = p.cap;
  const size_t n = p.rights.size();
  if (!p.work.take(n*n + n)) return false;
  size_t order[128]{};
  for (size_t i = 0; i < n; ++i) {
    const auto& a = p.rights[i];
    if (a.cost != stats.baseline) continue;
    auto pos = r.eligible++;
    while (pos && precedes(cap, a, p.rights[order[pos-1]])) {
      order[pos] = order[pos-1];
      --pos;
    }
    order[pos] = i;
  }
  r.unmarked = stats.baseline;
  const auto rank = cap.pick == none ? 0 : cap.pick;
  r.skipped = true;
  if (cap.skip) stats.stop = "skip";
  else if (cap.sheaf && p.source.total != stats.baseline) stats.stop = "owner_changed";
  else if (!r.eligible) stats.stop = "no_neutral";
  else if (rank >= r.eligible) stats.stop = "rank_unavailable";
  else {
    const auto& chosen = p.rights[order[rank]];
    const auto decision = cap.focus == retain_focus::off ? chosen.value : chosen.direct;
    if (cap.retention == retain_order::predictive && cap.pick == none && decision <= 0) {
      stats.stop = "abstain";
      return true;
    }
    r.skipped = false;
    r.rank = rank;
    r.mark = chosen.mark;
    r.key = chosen.key;
    r.forced_cost = chosen.cost;
    row = chosen.row;
  }
  return true;
}

bool trace(problem& p, const char* path) noexcept {
  if (!path) return true;
  if (!p.work.take(32 + 48*p.rights.size() + 5*p.relations.size())) return false;
  if (p.cap.focus != retain_focus::off && !p.work.take(12 + 8*p.rights.size())) return false;
  if (p.cap.uphill.debit && !p.work.take(12 + p.stats.seed_count)) return false;
  char tmp[4096]{};
  const ogi::string_view parts[]{path, ".XXXXXX"};
  uint8_t bytes[8192];
  ogi::io::prepared_output file{};
  if (!ogi::try_build_c_string(tmp, sizeof(tmp), parts, 2) ||
      file.create_temporary(path, tmp) || file.bind_buffer({bytes, sizeof(bytes)}))
    return fail(p.err, errc::io, 0, "could not prepare retention trace");
  json_writer j{ogi::io::buffered_writer_sink(file)};
  j.object().field("version", 1u).field("scope", "advisory").field("baseline", p.stats.baseline)
    .field("marks", p.stats.marks).field("epoch", p.cap.context.epoch)
    .field("generation", p.cap.context.generation).field("id", p.cap.context.request);
  retention_fields(j, p.cap, p.stats);
  j.key("rights").array();
  for (const auto& a : p.rights) {
    j.object().field("mark", a.mark).field("hi", a.key.hi).field("lo", a.key.lo);
    optional(j, "cost", a.cost);
    j.field("single", a.single).field("pair_sum", a.pair_sum).field("pair_best", a.pair_best)
      .field("pair_count", a.pair_count).field("triple_sum", a.triple_sum)
      .field("triple_best", a.triple_best).field("triple_count", a.triple_count);
    optional(j, "partner", a.partner);
    optional(j, "other", a.other);
    score(j, "value", a.value);
    score(j, "temporal", a.temporal);
    if (p.cap.focus != retain_focus::off) {
      score(j, "direct", a.direct);
      score(j, "effective", a.effective);
      j.field("bucket", a.bucket).field("motion", a.motion).field("rises", a.rises)
        .field("falls", a.falls).field("flips", a.flips);
    }
    j.key("features").array();
    for (auto f : a.features) j.number(f);
    j.end().end();
  }
  j.end().key("pairs").array();
  for (const auto& z : p.relations)
    j.array().number(z.a).number(z.b).number(z.ca).number(z.cb).number(z.cab).end();
  j.end().end();
  if (!p.work.take(0)) return false;
  return (j.finish_line(false) && !file.finish() && !file.publish_no_replace()) ||
         fail(p.err, errc::io, 0, "could not publish retention trace");
}
} // namespace

void retention_fields(json_writer& j, const limits& cap, const result& stats) noexcept {
  const auto& r = stats.retention;
  j.field("degree", cap.force_degree).field("panel", r.panel).field("tick", cap.tick)
    .field("order", retention_name(cap.retention)).field("eligible", r.eligible)
    .field("skipped", r.skipped).field("panel_work", r.panel_work).field("price_work", r.price_work)
    .field("transport_work", r.transport_work).field("selection_work", r.selection_work)
    .field("layout_work", r.layout_work);
  if (cap.uphill.debit) {
    j.field("seed_work", stats.seed_work).field("seed_rows", stats.seed_rows)
      .field("seed_width", stats.seed_width).field("seed_products", stats.seed_products)
      .field("seed_pairs", stats.seed_pairs).key("seed_ids").array();
    for (size_t i = 0; i < stats.seed_count; ++i) j.number(stats.seed_ids[i]);
    j.end().key("uphill").object();
    uphill_fields(j, stats.uphill);
    j.end();
  }
  if (cap.focus != retain_focus::off) {
    j.field("focus", focus_name(cap.focus)).field("alias_work", r.alias_work)
      .field("aliases", r.aliases).field("overlap", r.overlap).field("births", r.births)
      .field("losses", r.losses).field("moves", r.moves).field("flips", r.flips)
      .field("distinct", r.distinct).field("intervention", r.intervention)
      .field("evidence", r.evidence);
  }
  optional(j, "mark", r.mark);
  optional(j, "rank", r.rank);
  optional(j, "forced_cost", r.forced_cost);
  optional(j, "unmarked", r.unmarked);
  if (r.mark != none) j.field("hi", r.key.hi).field("lo", r.key.lo);
}

bool retain(problem& p, buffer<plateau_detail::layout_node>& layouts, buffer<uint64_t>& links,
            const char* log) noexcept {
  auto& r = p.stats.retention;
  auto start = p.work.spent;
  const auto step = [&](bool ok, uint64_t& used) {
    used = p.work.spent - start;
    start = p.work.spent;
    return ok && p.work.take(0);
  };
  if (p.cap.uphill.debit && p.cap.seed_panel && !p.cap.mark_count && p.stats.marks > p.cap.panel) {
    buffer<uint64_t> ids{p.memory,true};
    if (!step(support_panel(p, ids), p.stats.seed_work)) return false;
    if (ids.size() > p.cap.panel || ids.size() > 128) return p.invalid("oversized uphill seed panel");
    for (auto id : ids) p.stats.seed_ids[p.stats.seed_count++] = id;
  }
  auto row = none;
  if (!step(panel(p), r.panel_work) || !step(chart(p), p.stats.chart_work) ||
      !step(price_rights(p), r.price_work)) return false;
  if (p.cap.uphill.debit) {
    if (!uphill(p, layouts, links)) return false;
    const auto& u = p.stats.uphill;
    r.skipped = !u.selected;
    r.unmarked = p.stats.baseline;
    if (u.selected && (p.stats.total >= p.stats.baseline || p.stats.total >= p.source.total ||
                      (u.closure.selected ? u.closure.total : u.cost) != p.stats.total ||
                      u.marks[1] == none || !u.debit ||
                      u.debit > p.cap.uphill.debit || layouts.empty()))
      return p.invalid("invalid uphill joint proposal");
    return trace(p, log);
  }
  if (!step(transport(p), r.transport_work) ||
      (p.cap.focus != retain_focus::off && !step(alias_gate(p), r.alias_work)) ||
      !step(select(p, row), r.selection_work)) return false;
  if (!r.skipped && !step(forced_layout(p, row, layouts, links), r.layout_work)) return false;
  return trace(p, log);
}
} // namespace matsen::larch3::root_detail
