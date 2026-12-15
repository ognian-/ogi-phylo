#include "larch3_root.hpp"

#include <ogi/io/json_writer.hpp>
#include <ogi/sort.hpp>

namespace matsen::larch3::root_detail {
namespace {
using record = history_bank::record;
constexpr uint64_t lifetime = 16, half_life = 4;
bool less(lineage_id a, lineage_id b) noexcept {
  return a.hi != b.hi ? a.hi < b.hi : a.lo < b.lo;
}

// A stable edge identity is used for scheduling only. Never transfer local
// mark numbers, production eligibility, chart cells or lower bounds.
bool find(problem& p, lineage_id key, size_t& out) noexcept {
  const auto& b = *p.cap.history;
  const auto& records = b.records;
  size_t lo{}, hi = records.size();
  while (lo < hi) {
    if (!p.work.take()) return false;
    const auto mid = (lo + hi) / 2;
    if (less(records[mid].id, key)) lo = mid + 1;
    else hi = mid;
  }
  out = lo < records.size() && !less(key, records[lo].id) &&
        b.generation - records[lo].last < lifetime ? lo : records.size();
  return true;
}

history_read project(const record& r, uint64_t now) noexcept {
  auto h = r.data;
  h.age = now - r.measured;
  const auto shift = h.age / half_life;
  h.enabled = shift < 64 ? h.enabled >> shift : 0;
  h.displaced = shift < 64 ? h.displaced >> shift : 0;
  return h;
}

bool changed(const record& r, const probe_effect& e) noexcept {
  return e.count && (r.positive != e.enabled || r.negative != e.displaced || r.partners != e.count);
}

void observe(record& r, uint64_t now, probe_effect e, bool attempted) noexcept {
  r.last = now;
  r.present = false;
  r.data.attempts += attempted;
  if (r.data.seen && !changed(r, e)) return;
  // Equal extrema and partner count refresh neither the evidence nor its
  // age. At each change keep the larger of the new observation and half
  // the age-discounted envelope, separately for both signs.
  const auto h = project(r, now);
  r.data.enabled = e.enabled > h.enabled/2 ? e.enabled : h.enabled/2;
  r.data.displaced = e.displaced > h.displaced/2 ? e.displaced : h.displaced/2;
  ++r.data.seen;
  r.measured = now;
  r.positive = e.enabled;
  r.negative = e.displaced;
  r.partners = e.count;
}

// At capacity, prefer recent contacts, then attempted or adopted contacts,
// then those carrying a measured interaction. Tie solely by lineage.
bool weaker(const record& a, const record& b) noexcept {
  if (a.last != b.last) return a.last < b.last;
  const bool used_a = a.data.attempts || a.data.adoptions;
  const bool used_b = b.data.attempts || b.data.adoptions;
  if (used_a != used_b) return used_b;
  const bool signal_a = a.data.enabled || a.data.displaced;
  const bool signal_b = b.data.enabled || b.data.displaced;
  if (signal_a != signal_b) return signal_b;
  return less(b.id, a.id);
}

// A bounded min-heap limits retained and staging memory even if a single
// new chart has many more missing alternatives than fit in the bank.
bool insert(problem& p, buffer<record>& out, record r) noexcept {
  if (out.size() < p.cap.history->capacity) {
    size_t i = out.size();
    if (!out.push(r, p.err)) return false;
    while (i) {
      if (!p.work.take()) return false;
      const auto parent = (i-1)/2;
      if (!weaker(r, out[parent])) break;
      out[i] = out[parent];
      i = parent;
    }
    out[i] = r;
  } else if (!out.empty() && weaker(out[0], r)) {
    size_t i{};
    while (2*i+1 < out.size()) {
      if (!p.work.take(2)) return false;
      auto child = 2*i+1;
      if (child+1 < out.size() && weaker(out[child+1], out[child])) ++child;
      if (!weaker(out[child], r)) break;
      out[i] = out[child];
      i = child;
    }
    out[i] = r;
  }
  return true;
}

bool valid(problem& p) noexcept {
  return (p.stats.marks <= p.alternatives.size() && p.alternatives.size() == p.lineage.size() &&
          (p.effects.empty() || p.effects.size() == p.stats.marks)) ||
         p.invalid("incomplete root history catalog");
}
} // namespace

bool history_lookup(problem& p) noexcept {
  auto& stats = p.stats.history;
  stats = {};
  p.prior.clear();
  if (!valid(p) || !p.work.take(p.stats.marks) || !p.prior.resize(p.stats.marks, p.err)) return false;
  if (!p.cap.history) return true;
  const auto& bank = *p.cap.history;
  stats.size = bank.records.size();
  for (const auto& r : bank.records) {
    if (!p.work.take()) return false;
    stats.expired += bank.generation - r.last >= lifetime;
  }
  for (size_t i = 0; i < p.lineage.size(); ++i) {
    if (!p.work.take()) return false;
    const auto mark = p.alternatives[i].mark;
    if (mark != none && mark >= p.stats.marks) return p.invalid("invalid root history mark");
    size_t k{};
    if (!find(p, p.lineage[i], k)) return false;
    if (k == bank.records.size()) continue;
    if (mark == none) {
      ++stats.present;
      continue;
    }
    const auto& r = bank.records[k];
    p.prior[mark] = project(r, bank.generation);
    ++stats.matched;
    if (!p.effects.empty()) stats.changed += changed(r, p.effects[mark]);
  }
  return p.work.take(0);
}

bool history_rank(problem& p, expansion& x) noexcept {
  if (p.prior.empty()) return p.work.take(0);
  bool active{};
  for (const auto& m : x.menu) {
    if (!p.work.take()) return false;
    if (m.id >= p.prior.size()) return p.invalid("invalid temporal expansion candidate");
    active |= p.prior[m.id].seen != 0;
  }
  if (!active) return true; // Keep the original direct score exactly.
  constexpr uint64_t bias = uint64_t{1} << 62;
  constexpr auto clip = [](uint64_t n) { return n < (bias >> 13) ? n : (bias >> 13); };
  for (auto& m : x.menu) {
    if (!p.work.take(10)) return false;
    const auto& h = p.prior[m.id];
    // One score unit is 4096. Diminishing benefit for repeated trials,
    // a quarter-unit exploration credit and a separate displacement debit.
    const auto benefit = 4096 * clip(h.enabled) + 1024 + (h.adoptions ? 512 : 0);
    const auto age = h.age < lifetime ? h.age : lifetime;
    m.score = bias + benefit / (1 + clip(h.attempts)) + 32*age +
              (h.seen ? 0 : 1024) - 4096 * clip(h.displaced);
  }
  return p.work.take(0);
}

bool history_update(problem& p, const expansion& x) noexcept {
  if (!p.cap.history) return true;
  auto& b = *p.cap.history;
  if (b.generation == none) return p.stop("root history generations exhausted");
  const auto now = b.generation + 1;
  const bool completed = x.stats.stop && ogi::string_view{x.stats.stop} == "complete";
  if (!valid(p)) return false;
  if (completed && x.enabled.size() != p.stats.marks) return p.invalid("incomplete root history selection");
  const bool paid = completed && (!p.cap.tick || p.cap.tick != b.tick);
  buffer<record> next{b.memory};
  buffer<uint64_t> rebound{p.memory, true};
  const auto count = b.records.size();
  const auto allocation = count + p.stats.marks < b.capacity ? count + p.stats.marks : b.capacity;
  if (!p.work.take(count) || !rebound.resize(count, p.err) || !next.reserve(allocation, p.err)) return false;
  const auto update = [&](record& r, uint64_t mark) {
    const auto effect = p.effects.empty() ? probe_effect{} : p.effects[mark];
    observe(r, now, effect, paid && x.enabled[mark]);
  };
  for (size_t i = 0; i < p.lineage.size(); ++i) {
    if (!p.work.take()) return false;
    const auto mark = p.alternatives[i].mark;
    if (mark != none && mark >= p.stats.marks) return p.invalid("invalid root history contact");
    size_t k{};
    if (!find(p, p.lineage[i], k)) return false;
    if (k < count) {
      // One transition per key per solve, even on a repeated advisory ID.
      if (!rebound[k]) rebound[k] = i+1;
    } else if (mark != none) {
      record r{.id=p.lineage[i]};
      update(r, mark);
      if (!insert(p, next, r)) return false;
    }
  }
  for (size_t k = 0; k < count; ++k) {
    if (!p.work.take()) return false;
    auto r = b.records[k];
    if (b.generation - r.last >= lifetime) continue;
    if (rebound[k]) {
      const auto mark = p.alternatives[rebound[k]-1].mark;
      if (mark == none) {
        r.data.adoptions += !r.present;
        r.present = true;
        r.last = now;
      } else update(r, mark);
    }
    if (!insert(p, next, r)) return false;
  }
  if (next.size() > 1) {
    for (size_t n = next.size(); n; n >>= 1)
      if (!p.work.take(4*next.size())) return false;
    ogi::heap_sort_in_place(next.begin(), next.end(), [](const record& a, const record& b) {
      return less(a.id, b.id);
    });
    size_t used{};
    for (const auto& r : next) {
      if (!p.work.take()) return false;
      if (!used || less(next[used-1].id, r.id)) next[used++] = r;
    }
    if (!next.resize(used, p.err)) return false;
  }
  if (!p.work.take(0)) return false;
  b.pending = static_cast<buffer<record>&&>(next);
  b.next_tick = p.cap.tick;
  b.ready = true;
  if (!b.deferred) b.finish(true);
  return true;
}

bool history_trace(problem& p, ogi::io::json_writer& j) noexcept {
  const auto* bank = p.cap.history;
  const auto& h = p.stats.history;
  if (p.prior.size() != p.stats.marks) return p.invalid("incomplete temporal history");
  if (!p.work.take(10)) return false;
  j.key("history").object().field("version", 1u).field("generation", bank ? bank->generation : 0)
   .field("tick", p.cap.tick).field("capacity", bank ? bank->capacity : 0)
   .field("matched", h.matched).field("changed", h.changed).field("present", h.present)
   .field("expired", h.expired).field("size", h.size).key("marks").array();
  for (const auto& r : p.prior) {
    if (!p.work.take(6)) return false;
    j.array().number(r.seen).number(r.age).number(r.enabled).number(r.displaced)
     .number(r.attempts).number(r.adoptions).end();
  }
  j.end().end();
  return p.work.take(0);
}
} // namespace matsen::larch3::root_detail
