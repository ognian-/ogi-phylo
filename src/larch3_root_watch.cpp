#include "larch3_root_watch.hpp"
#include "larch3_root.hpp"

#include <ogi/io/json_writer.hpp>

namespace matsen::larch3::root_detail {
namespace {
const char* status_name(watch_status status) noexcept {
  switch (status) {
    case watch_status::absent: return "absent";
    case watch_status::present: return "present";
    case watch_status::missing: return "missing";
    case watch_status::ambiguous: return "ambiguous";
  }
  ogi::trap();
}

struct measurement {
  problem& p;
  const rank_summary& rank;
  const watch_bank& bank;
  watch_stats& s;

  uint64_t initial_mark(size_t i) const noexcept {
    return i ? rank.ids[i-1] : rank.hub;
  }

  bool identify() noexcept {
    if (!s.initial) {
      for (size_t i = 0; i < s.count; ++i) {
        const auto& prior = bank.contacts[i];
        auto& current = s.contacts[i];
        current.hi = prior.hi;
        current.lo = prior.lo;
        // A collision at intake cannot be undone by subsequent deletion.
        if (prior.status == watch_status::ambiguous) current.status = prior.status;
      }
      return true;
    }
    bool found[13]{};
    for (size_t k = 0; k < p.alternatives.size(); ++k) {
      if (!p.work.take()) return false;
      const auto m = p.alternatives[k].mark;
      if (m == none) continue;
      if (!p.work.take(s.count)) return false;
      for (size_t i = 0; i < s.count; ++i) {
        if (initial_mark(i) != m) continue;
        if (found[i]) return p.invalid("duplicate initial watch mark");
        found[i] = true;
        s.contacts[i].hi = p.lineage[k].hi;
        s.contacts[i].lo = p.lineage[k].lo;
      }
    }
    for (size_t i = 0; i < s.count; ++i)
      if (!found[i]) return p.invalid("initial watch mark outside grammar");
    return true;
  }

  // Include installed alternatives too. A key with multiple matches
  // supplies no price, even if one of them retained its old local number.
  bool match() noexcept {
    if (!lineage(p) || !identify()) return false;
    for (size_t k = 0; k < p.lineage.size(); ++k) {
      if (!p.work.take(1 + s.count)) return false;
      const auto key = p.lineage[k];
      for (size_t i = 0; i < s.count; ++i) {
        auto& c = s.contacts[i];
        if (c.hi != key.hi || c.lo != key.lo) continue;
        if (c.status != watch_status::absent) {
          c.status = watch_status::ambiguous;
          c.mark = none;
        } else {
          c.mark = p.alternatives[k].mark;
          c.status = c.mark == none ? watch_status::present : watch_status::missing;
        }
      }
    }
    for (size_t i = 0; i < s.count; ++i) {
      auto& c = s.contacts[i];
      switch (c.status) {
        case watch_status::absent: ++s.absent; continue;
        case watch_status::ambiguous: ++s.ambiguous; continue;
        case watch_status::present: ++s.present; break;
        case watch_status::missing: ++s.missing; break;
      }
      c.single_gain = 0;
    }
    return true;
  }

  // Minimize across every root and every subset of each opening. A
  // discarded optional reply cannot improve on its retained dominator.
  bool prices() noexcept {
    const auto& hub = s.contacts[0];
    uint64_t joint[13]{};
    auto baseline = none;
    for (auto v : p.roots) {
      if (!p.work.take()) return false;
      if (v >= p.nodes.size()) return p.invalid("invalid watch root");
      const auto span = p.nodes[v].replies;
      if (!span.count || span.begin > p.rows.size() || span.count > p.rows.size()-span.begin)
        return p.invalid("invalid watch root span");
      for (size_t k = 0; k < span.count; ++k) {
        if (!p.work.take()) return false;
        const auto& row = p.rows[span.begin+k];
        const auto a = row.marks[0], b = row.marks[1];
        if (row.node != v || row.total == none || row.pivot_used || row.marks[2] != none ||
            (a != none && a >= p.stats.marks) || (b != none && (a >= b || b >= p.stats.marks)))
          return p.invalid("invalid watch root price");
        if (a == none) {
          if (baseline > row.total) baseline = row.total;
          continue;
        }
        if (row.total >= s.baseline || (b != none && a != hub.mark && b != hub.mark)) continue;
        if (!p.work.take(s.count)) return false;
        const auto m = b != none && a == hub.mark ? b : a;
        const auto gain = s.baseline-row.total;
        for (size_t i = 0; i < s.count; ++i) {
          auto& c = s.contacts[i];
          if (c.mark != m) continue;
          auto& value = b == none ? c.single_gain : joint[i];
          if (value < gain) value = gain;
        }
      }
    }
    if (baseline != s.baseline) return p.invalid("watch baseline disagrees with root chart");
    if (s.initial && hub.single_gain != none && s.baseline-hub.single_gain != rank.hub_cost)
      return p.invalid("watch hub disagrees with initial pilot");
    for (size_t i = 0; i < s.count; ++i) {
      auto& c = s.contacts[i];
      if (c.single_gain == none) continue;
      if (i && hub.single_gain != none) {
        const auto best = joint[i] > c.single_gain ? joint[i] : c.single_gain;
        c.conditional_gain = best > hub.single_gain ? best-hub.single_gain : 0;
        if (s.initial && c.conditional_gain != rank.gains[i-1])
          return p.invalid("watch gain disagrees with initial pilot");
      }
      if (!s.initial) {
        const auto& prior = bank.contacts[i];
        s.changed_single += prior.single_gain != none && c.single_gain != prior.single_gain;
        s.changed_conditional += prior.conditional_gain != none && c.conditional_gain != none &&
                                 c.conditional_gain != prior.conditional_gain;
      }
    }
    return true;
  }

  bool run() noexcept {
    if (!rank.complete || p.cap.forced || p.cap.degree != 2 || p.stats.baseline == none ||
        p.stats.baseline != rank.baseline || rank.count > 12 || bank.count > 13 ||
        ((rank.hub == none) != (rank.count == 0)))
      return p.invalid("watch requires a completed ordinary rank pilot");
    s.baseline = rank.baseline;
    s.count = s.initial ? (rank.count ? 1 + rank.count : 0) : bank.count;
    // Include all bounded passes over the panel and its JSON output.
    if (!p.work.take(32 + 24*s.count)) return false;
    if (!s.count) return p.work.take(0);
    // Avoid retaining a second catalog when the pilot resumes wide search.
    buffer<lineage_id> saved{p.memory,true};
    ogi::swap(saved,p.lineage);
    const bool ok = match();
    ogi::swap(saved,p.lineage);
    return ok && prices() && p.work.take(0);
  }
};
} // namespace

bool watch(problem& p, const rank_summary& rank, watch_bank& bank, watch_stats& stats) noexcept {
  const auto start = p.work.spent;
  watch_stats next{};
  next.initial = !bank.initialized;
  const bool ok = measurement{p,rank,bank,next}.run();
  stats = ok ? next : watch_stats{};
  stats.initial = next.initial;
  stats.work = p.work.spent-start;
  if (!ok) return false;
  if (next.initial) {
    bank.count = next.count;
    for (size_t i = 0; i < next.count; ++i) bank.contacts[i] = next.contacts[i];
    bank.initialized = true;
  }
  stats.complete = true;
  return true;
}

void watch_fields(ogi::io::json_writer& j, const watch_stats& s) noexcept {
  j.field("complete",s.complete).field("initial",s.initial).field("work",s.work);
  if (!s.complete) return;
  j.field("baseline",s.baseline).field("count",s.count)
   .field("present",s.present).field("missing",s.missing)
   .field("absent",s.absent).field("ambiguous",s.ambiguous)
   .field("changed_single",s.changed_single).field("changed_conditional",s.changed_conditional)
   .key("contacts").array();
  const auto maybe = [&](const char* k, uint64_t value) {
    j.key(k);
    if (value == none) j.null();
    else j.number(value);
  };
  for (size_t i = 0; i < s.count; ++i) {
    const auto& c = s.contacts[i];
    j.object().field("hi",c.hi).field("lo",c.lo).field("status",status_name(c.status));
    maybe("mark",c.mark);
    maybe("single_gain",c.single_gain);
    maybe("conditional_gain",c.conditional_gain);
    j.end();
  }
  j.end();
}
} // namespace matsen::larch3::root_detail
