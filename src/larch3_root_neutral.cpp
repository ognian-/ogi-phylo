#include "larch3_root.hpp"
#include "larch3_root_close.hpp"
#include "larch3_root_rank.hpp"

#include <ogi/io/json_writer.hpp>
#include <ogi/sort.hpp>

namespace matsen::larch3::root_detail {
namespace {
using plateau_detail::layout_node;

uint64_t mix(uint64_t x) noexcept {
  x = (x^(x>>30))*0xbf58476d1ce4e5b9ULL;
  x = (x^(x>>27))*0x94d049bb133111ebULL;
  return x^(x>>31);
}

struct mark {
  uint64_t slot{none}, parent{none};
  bool single{}, useful{};
};
struct pair { uint64_t a{}, b{}; };
struct representative { uint64_t id{}, parent{}, price{}; };
struct assignment { uint64_t first[3]{}, current[3]{}; };

struct search {
  problem& p;
  buffer<layout_node>& layouts;
  buffer<uint64_t>& links;
  neutral_stats& s{p.stats.neutral};
  const neutral_limits& cap{p.cap.neutral};
  plateau_detail::meter& work{p.work};
  buffer<mark> marks{p.memory,true};
  buffer<pair> improvements{p.memory,true};
  buffer<representative> flat{p.memory,true};
  buffer<uint64_t> next{p.memory,true};

  template<class T, class Compare>
  bool sort(buffer<T>& values, Compare less) noexcept {
    if (values.size() < 2) return true;
    for (size_t n = values.size(); n; n >>= 1)
      if (!work.take(4*values.size())) return false;
    ogi::heap_sort_in_place(values.begin(),values.end(),less);
    return work.take(0);
  }

  // A contact can have zero conditional gain even if forcing it alone
  // would cost more. Only prices over optional subsets are used here.
  bool catalog() noexcept {
    buffer<uint64_t> prices{p.memory,true};
    if (!work.take(p.stats.marks + 2*p.nodes.size()) ||
        !marks.resize(p.stats.marks,p.err) || !prices.resize(p.nodes.size(),p.err)) return false;
    for (auto& value : prices) value = none;
    for (auto v : p.roots) {
      const auto span = p.nodes[v].replies;
      if (!work.take(1+span.count)) return false;
      for (size_t i = span.begin; i < span.begin+span.count; ++i) {
        const auto& row = p.rows[i];
        const auto a = row.marks[0], b = row.marks[1];
        // rank_nominate already checked root spans and all support IDs.
        if (a == none) {
          if (row.total < prices[v]) prices[v] = row.total;
        } else if (b == none) {
          marks[a].single |= row.total < p.stats.baseline;
          marks[a].useful |= row.total < s.hub_cost;
        } else {
          if (a == s.hub && row.total < s.hub_cost) marks[b].useful = true;
          if (b == s.hub && row.total < s.hub_cost) marks[a].useful = true;
          if (cap.triples && row.total < p.stats.baseline && !improvements.push({a,b},p.err)) return false;
        }
      }
    }
    size_t seen{};
    for (size_t v = 0; v < p.nodes.size(); ++v) {
      const auto slots = p.nodes[v].slots;
      if (!work.take(1+slots.count)) return false;
      for (size_t j = 0; j < slots.count; ++j) {
        const auto slot = slots.begin+j;
        const auto span = p.slots[slot];
        if (!work.take(span.count)) return false;
        auto first = none;
        for (size_t k = 0; k < span.count; ++k) {
          const auto id = p.alternatives[span.begin+k].mark;
          if (id == none) continue;
          if (id >= marks.size() || marks[id].slot != none) return p.invalid("invalid neutral catalog");
          marks[id].slot = slot;
          marks[id].parent = v;
          ++seen;
          if (!marks[id].single && id < first) first = id;
        }
        if (cap.triples && first != none && !flat.push({first,v,prices[v]},p.err)) return false;
      }
    }
    return seen == marks.size() || p.invalid("incomplete neutral catalog");
  }

  bool select() noexcept {
    rank_summary voters{};
    if (!rank_nominate(p,cap.panel,voters)) return false;
    if (voters.cheapest != s.base_total) return p.invalid("neutral base price changed");
    s.hub = voters.hub;
    s.hub_cost = voters.hub_cost;
    s.votes = voters.votes;
    s.lift = voters.lift;
    if ((cap.triples || cap.mode != neutral_mode::positive) && !catalog()) return false;
    if (s.hub == none) return true;
    // Match the random control to the number of reservable distinct
    // slots. Its actual choices ignore slot identity, even the hub slot.
    size_t seats{};
    if (cap.mode != neutral_mode::positive) {
      auto previous = none;
      if (!work.take(marks.size())) return false;
      for (const auto& m : marks) {
        if (m.useful || m.slot == marks[s.hub].slot || m.slot == previous) continue;
        previous = m.slot;
        if (++seats == 2) break;
      }
    }
    s.positive = voters.count < cap.panel-seats ? voters.count : cap.panel-seats;
    for (size_t j = 0; j < s.positive; ++j) s.panel[j] = voters.ids[j];
    for (size_t k = 0; k < seats; ++k) {
      if (!work.take((2+s.positive+k)*marks.size())) return false;
      auto best = none, score = none;
      for (size_t i = 0; i < marks.size(); ++i) {
        const auto& m = marks[i];
        if (i == s.hub || m.useful) continue;
        uint64_t value{};
        if (cap.mode == neutral_mode::slots) {
          if (m.slot == marks[s.hub].slot || (k && m.slot == marks[s.panel[s.positive]].slot)) continue;
          // Prefer simultaneous replacements on the hub's production,
          // then a slot unused by the retained positive prefix.
          value = m.parent != marks[s.hub].parent ? 2 : 0;
          for (size_t j = 0; j < s.positive; ++j)
            value |= m.slot == marks[s.panel[j]].slot;
        } else {
          if (k && i == s.panel[s.positive]) continue;
          value = mix(p.cap.seed ^ i);
        }
        if (best == none || value < score) { best = i; score = value; }
      }
      if (best == none) return p.invalid("neutral reservation lost a contact");
      s.panel[s.positive+s.zero++] = best;
    }
    return true;
  }

  // Reuse only unchanged zero-mark reply spans. frontier() independently
  // checks the actual marked edges at their physical slots before swapping
  // in a strictly better layout. Capture the selected support before the
  // temporary response IDs expire.
  bool price(uint64_t pivot, const uint64_t* ids, size_t count, bool triple) noexcept {
    closure_scope rollback{p};
    expansion_stats local{};
    expansion x{p,local};
    x.degree = count < 3 ? count : 3;
    local.pivot = pivot;
    if (!count || pivot >= p.stats.marks) return p.invalid("invalid neutral pilot");
    if (!work.take(p.stats.marks+count+1) || !x.enabled.resize(p.stats.marks,p.err)) return false;
    x.enabled[pivot] = 1;
    for (size_t i = 0; i < count; ++i) {
      if (ids[i] >= p.stats.marks || x.enabled[ids[i]]) return p.invalid("duplicate neutral contact");
      x.enabled[ids[i]] = 1;
    }
    if (!expansion_dependencies(p,x)) return false;
    // The product and response limits are shared across all probes.
    const auto products = p.stats.products, rows = p.stats.rows;
    p.stats.products += s.products;
    p.stats.rows += s.rows;
    const bool priced = expanded_chart(p,x);
    p.stats.products = products;
    p.stats.rows = rows;
    s.products += local.products;
    s.rows += local.rows;
    if (local.width > s.width) s.width = local.width;
    if (!priced || !frontier(p,x,layouts,links)) return false;
    if (triple) {
      auto& trial = s.trials[s.count++];
      trial[0] = pivot;
      trial[1] = ids[0];
      trial[2] = ids[1];
      trial[3] = local.best;
    } else s.panel_total = local.best;
    if (local.winner == none) return true;
    const auto& row = p.rows[x.frontier[local.winner]];
    s.total = p.stats.total;
    s.winner = triple ? "triple" : "panel";
    s.triple = triple ? s.count-1 : none;
    p.stats.exact_row = none;
    for (auto& m : s.marks) m = none;
    size_t n{};
    auto h = row.pivot_used ? pivot : none;
    for (auto id : row.marks) {
      if (id == none) break;
      if (h < id) { s.marks[n++] = h; h = none; }
      s.marks[n++] = id;
    }
    if (h != none) s.marks[n] = h;
    return true;
  }

  bool flat_pair(uint64_t a, uint64_t b, bool& ok) noexcept {
    size_t lo{}, hi = improvements.size();
    while (lo < hi) {
      if (!work.take()) return false;
      const auto mid = (lo+hi)/2;
      const auto& e = improvements[mid];
      if (e.a < a || (e.a == a && e.b < b)) lo = mid+1;
      else hi = mid;
    }
    ok = lo == improvements.size() || improvements[lo].a != a || improvements[lo].b != b;
    return true;
  }

  bool room() const noexcept {
    return s.count < cap.triples && s.scanned < 64+128*cap.triples;
  }

  // Link flat singletons by increasing mark within each physical slot.
  // Build once, so advancing any assignment needs at most three lookups.
  bool children() noexcept {
    buffer<uint64_t> head{p.memory,true};
    if (!work.take(2*p.slots.size()+2*marks.size()) ||
        !head.resize(p.slots.size(),p.err) || !next.resize(marks.size(),p.err)) return false;
    for (auto& id : head) id = none;
    for (size_t i = marks.size(); i; --i) {
      const auto id = i-1;
      if (marks[id].single) continue;
      auto& first = head[marks[id].slot];
      next[id] = first;
      first = id;
    }
    return work.take(0);
  }

  bool advance(assignment& t) const noexcept {
    for (size_t i = 3; i; --i) {
      auto& id = t.current[i-1];
      id = next[id];
      if (id != none) return true;
      id = t.first[i-1];
    }
    return false;
  }

  bool try_flat(uint64_t a, uint64_t b, uint64_t c) noexcept {
    bool ab{}, ac{}, bc{};
    if (!flat_pair(a,b,ab) || !flat_pair(a,c,ac) || !flat_pair(b,c,bc)) return false;
    const uint64_t ids[]{b,c};
    return !(ab && ac && bc) || price(a,ids,2,true);
  }

  bool triples(size_t begin, size_t end, bool mixed) noexcept {
    if (end-begin < 3) return true;
    buffer<assignment> pending{p.memory,true};
    for (size_t i = begin; room() && i+2 < end; ++i)
      for (size_t j = i+1; room() && j+1 < end; ++j)
        for (size_t k = j+1; room() && k < end; ++k) {
          if (!work.take()) return false;
          ++s.scanned;
          if (mixed && flat[i].parent == flat[j].parent && flat[i].parent == flat[k].parent) continue;
          const auto a = flat[i].id, b = flat[j].id, c = flat[k].id;
          if (!try_flat(a,b,c)) return false;
          if (cap.rotate && !mixed && room()) {
            if (!work.take(12)) return false;
            assignment t{{a,b,c},{a,b,c}};
            if (advance(t)) {
              if (pending.size() == pending.capacity() && !work.take(6*pending.size())) return false;
              if (!pending.push(t,p.err)) return false;
            }
          }
        }
    // At most one cursor per scanned slot triple. Compact the surviving
    // cursors in place after each sweep, never revisiting exhausted ones.
    while (room() && !pending.empty()) {
      size_t kept{};
      for (size_t i = 0; room() && i < pending.size(); ++i) {
        if (!work.take(16)) return false;
        ++s.scanned;
        auto& t = pending[i];
        auto a = t.current[0], b = t.current[1], c = t.current[2];
        if (b < a) ogi::swap(a,b);
        if (c < b) ogi::swap(b,c);
        if (b < a) ogi::swap(a,b);
        if (!try_flat(a,b,c)) return false;
        if (advance(t)) pending[kept++] = t;
      }
      if (!pending.resize(kept,p.err)) return false;
    }
    return true;
  }

  // Independent of the selected hub. Prioritize a common parent so the
  // three alternatives have disjoint physical slots in one production.
  // Then test mixed-parent triples, bounded even on a large flat catalog.
  bool independent() noexcept {
    if (!cap.triples || flat.size() < 3) return true;
    if (cap.rotate && !children()) return false;
    if (!sort(improvements, [](pair a, pair b) {
          return a.a != b.a ? a.a < b.a : a.b < b.b;
        }) || !sort(flat, [](representative a, representative b) {
          if (a.price != b.price) return a.price < b.price;
          return a.parent != b.parent ? a.parent < b.parent : a.id < b.id;
        })) return false;
    for (size_t i = 0; room() && i < flat.size();) {
      size_t j = i;
      do {
        if (!work.take()) return false;
        ++j;
      } while (j < flat.size() && flat[i].parent == flat[j].parent);
      if (!triples(i,j,false)) return false;
      i = j;
    }
    if (room() && (!sort(flat, [](representative a, representative b) { return a.id < b.id; }) ||
                   !triples(0,flat.size(),true))) return false;
    s.truncated = !room() && s.count < cap.triples;
    return true;
  }

  bool run() noexcept {
    auto before = work.spent;
    const auto step = [&](bool ok, uint64_t& used) {
      used = work.spent-before;
      before = work.spent;
      return ok && work.take(0);
    };
    return step(select(),s.selection_work) &&
           (s.hub == none || step(price(s.hub,s.panel,s.positive+s.zero,false),s.panel_work)) &&
           step(independent(),s.triple_work);
  }
};
} // namespace

bool neutral_search(problem& p, buffer<layout_node>& layouts, buffer<uint64_t>& links) noexcept {
  auto& s = p.stats.neutral;
  auto& work = p.work;
  s.base_total = s.total = p.stats.total;
  if (p.stats.exact_row != none) {
    const auto& row = p.rows[p.stats.exact_row];
    s.marks[0] = row.marks[0];
    s.marks[1] = row.marks[1];
  }
  // Protect the paid winner. Reserve the ordinary root trace and candidate
  // publication, including the three-pass Fitch allowance on <=2L nodes.
  const auto& source = p.source;
  const auto leaves = p.leaves.size();
  s.reserve = 160 + 5*p.cap.neutral.triples + p.stats.rows + p.roots.size() +
              source.order.size() + 16*leaves + 2*source.tip_cells + source.named_observations +
              source.input->strings.size() + source.total + 6*leaves*source.original_costs.size();
  if (!work.take(0)) return false;
  if (s.reserve >= work.limit-work.spent) { s.stop = "publication_reserve"; return true; }
  const auto start = work.spent, limit = work.limit, deadline = work.deadline;
  work.limit -= s.reserve;
  if (deadline) {
    const auto now = clock_ns();
    if (now < deadline) work.deadline = now+(deadline-now)/2;
  }
  const bool ok = search{p,layouts,links}.run();
  s.work = work.spent-start;
  work.limit = limit;
  work.deadline = deadline;
  if (ok) {
    s.complete = true;
    s.stop = s.truncated ? "scan_cap" : "complete";
  } else {
    if (p.err.code != errc::resource_limit) return false;
    s.stop = work.stop ? work.stop : "resource_cap";
    work.stop = nullptr;
    p.err = {};
  }
  return work.take(0);
}

const char* neutral_name(neutral_mode mode) noexcept {
  switch (mode) {
    case neutral_mode::off: return "off";
    case neutral_mode::slots: return "slots";
    case neutral_mode::random: return "random";
    case neutral_mode::positive: return "positive";
  }
  return "unknown";
}

void neutral_fields(ogi::io::json_writer& j, const neutral_stats& s) noexcept {
  const auto optional = [&](const char* key, uint64_t v) {
    j.key(key);
    if (v == none) j.null();
    else j.number(v);
  };
  j.field("mode",neutral_name(s.mode)).field("stop",s.stop).field("winner",s.winner)
   .field("complete",s.complete).field("truncated",s.truncated)
   .field("votes",s.votes).field("lift",s.lift).field("positive",s.positive).field("zero",s.zero)
   .field("scanned",s.scanned).field("work",s.work).field("reserve",s.reserve)
   .field("selection_work",s.selection_work).field("panel_work",s.panel_work)
   .field("triple_work",s.triple_work).field("products",s.products).field("rows",s.rows).field("width",s.width);
  optional("hub",s.hub);
  optional("hub_cost",s.hub_cost);
  optional("base_total",s.base_total);
  optional("panel_total",s.panel_total);
  optional("total",s.total);
  optional("triple",s.triple);
  j.key("panel").array();
  for (size_t i = 0; i < s.positive+s.zero; ++i) j.number(s.panel[i]);
  j.end().key("marks").array();
  for (auto m : s.marks) if (m != none) j.number(m);
  j.end().key("trials").array();
  for (size_t i = 0; i < s.count; ++i) {
    j.array();
    for (auto value : s.trials[i]) j.number(value);
    j.end();
  }
  j.end();
}
} // namespace matsen::larch3::root_detail
