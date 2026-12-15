#include "larch3_root_screen.hpp"

#include <ogi/io/json_writer.hpp>

namespace matsen::larch3::root_detail {
namespace {

// Four-base unit-cost Sankoff messages. On a partition with n tips one
// can assign every internal node the same base at cost at most n+1,
// including the UA. The chart's dimensions keep all sums in range.
constexpr uint32_t infinity = __UINT32_MAX__;
struct cost {
  uint32_t x[4]{};
  uint32_t least() const noexcept {
    auto m = x[0];
    for (size_t a = 1; a < 4; ++a) if (m > x[a]) m = x[a];
    return m;
  }
  void minimize(const cost& other) noexcept {
    for (size_t a = 0; a < 4; ++a) if (x[a] > other.x[a]) x[a] = other.x[a];
  }
  cost cross() const noexcept {
    auto result = *this;
    const auto limit = least()+1;
    for (auto& v : result.x) if (v > limit) v = limit;
    return result;
  }
};

cost observed(uint8_t mask) noexcept {
  cost result;
  for (size_t a = 0; a < 4; ++a) result.x[a] = !(mask & (1u << a));
  return result;
}

struct entry { size_t next{}; uint32_t rank{}; uint8_t mask{}; };
struct pattern { size_t first{}, next{}; uint64_t weight{}; uint8_t ref{}; };

struct screening {
  problem& p;
  buffer<uint8_t>& keep;
  buffer<uint64_t>& bounds;
  screen_stats& s;
  plateau_detail::meter& work{p.work};
  error& err{p.err};
  const size_t n{p.nodes.size()}, stride{2*n+p.slots.size()};
  buffer<entry> entries{p.memory,true};
  buffer<pattern> patterns{p.memory,true};
  buffer<uint8_t> states{p.memory,true};
  buffer<cost> tables{p.memory,true}, outside{p.memory,true};
  buffer<uint64_t> forced{p.memory,true};
  bool cached{};

  // Transpose sparse terminal observations. A hash hit is confirmed by
  // comparing every named deviation and the fixed reference state.
  bool columns(size_t sites) noexcept {
    buffer<size_t> first{p.memory,true}, bucket{p.memory,true};
    if (!work.take(2*sites+1) || !first.resize(sites+1,err) || !bucket.resize(sites,err)) return false;
    for (size_t rank = 0; rank < p.leaves.size(); ++rank) {
      if (!work.take()) return false;
      const auto span = p.source.leaf_rows[p.leaves[rank]];
      if (!work.take(span.count)) return false;
      for (size_t j = 0; j < span.count; ++j) {
        const auto m = p.source.leaf_masks[span.begin+j];
        if (!entries.push({first[m.site],uint32_t(rank),m.mask},err)) return false;
        first[m.site] = entries.size(); // One-based links, zero terminates a list.
      }
    }
    for (size_t i = 1; i <= sites; ++i) {
      if (!work.take()) return false;
      const auto ref = p.source.reference(int32_t(i));
      uint64_t hash = ref;
      for (auto j = first[i]; j; j = entries[j-1].next) {
        if (!work.take()) return false;
        const auto& e = entries[j-1];
        hash = (hash ^ ((uint64_t(e.rank)<<4) | e.mask)) * 1099511628211ULL;
      }
      auto& head = bucket[hash % sites];
      auto hit = head;
      for (; hit; hit = patterns[hit-1].next) {
        if (!work.take()) return false;
        const auto& prev = patterns[hit-1];
        if (prev.ref != ref) continue;
        auto a = first[i], b = prev.first;
        while (a && b) {
          if (!work.take()) return false;
          const auto& x = entries[a-1];
          const auto& y = entries[b-1];
          if (x.rank != y.rank || x.mask != y.mask) break;
          a = x.next;
          b = y.next;
        }
        if (!a && !b) break;
      }
      if (hit) ++patterns[hit-1].weight;
      else {
        if (!patterns.push({first[i],head,1,ref},err)) return false;
        head = patterns.size();
      }
    }
    s.patterns = patterns.size();
    return true;
  }

  cost* table(size_t i) noexcept { return tables.data() + (cached ? i*stride : 0); }

  // Every slot can independently choose a child for this site. M is
  // the outgoing message, H the untransformed sum, and Q each slot's
  // message before addition. No contact is closed in this relaxation.
  bool inside(size_t i) noexcept {
    const auto& col = patterns[i];
    if (!work.take(states.size())) return false;
    for (auto& x : states) x = col.ref;
    for (auto j = col.first; j; j = entries[j-1].next) {
      if (!work.take()) return false;
      const auto& e = entries[j-1];
      states[e.rank] = e.mask;
    }
    auto* m = table(i);
    auto* h = m+n;
    auto* q = h+n;
    for (auto v : p.order) {
      if (!work.take(4)) return false;
      const auto& node = p.nodes[v];
      if (node.rank != none) {
        m[v] = observed(states[node.rank]);
        continue;
      }
      cost sum{};
      for (size_t j = 0; j < node.slots.count; ++j) {
        const auto slot = node.slots.begin+j;
        const auto span = p.slots[slot];
        if (!work.take(4+4*span.count)) return false;
        s.inside += span.count;
        auto best = m[p.alternatives[span.begin].child];
        for (size_t k = 1; k < span.count; ++k)
          best.minimize(m[p.alternatives[span.begin+k].child]);
        q[slot] = best;
        for (size_t a = 0; a < 4; ++a) sum.x[a] += best.x[a];
      }
      h[v] = sum;
      m[v] = sum.cross();
    }
    return true;
  }

  // A separate exterior per root keeps a single top across all sites.
  // Removing a slot's own message before adding M(child) forces just
  // that edge. Even a contact already ruled out remains open here.
  bool exterior(size_t i, uint64_t root) noexcept {
    const auto& col = patterns[i];
    const auto* m = table(i);
    const auto* h = m+n;
    const auto* q = h+n;
    if (!work.take(n)) return false;
    for (auto& row : outside) row.x[0] = infinity;
    outside[root] = observed(col.ref);
    for (size_t r = n; r; --r) {
      if (!work.take()) return false;
      const auto v = p.order[r-1];
      const auto slots = p.nodes[v].slots;
      if (outside[v].x[0] == infinity || !slots.count) continue;
      for (size_t j = 0; j < slots.count; ++j) {
        const auto slot = slots.begin+j;
        const auto span = p.slots[slot];
        if (!work.take(8+4*span.count)) return false;
        s.outside += span.count;
        cost other{};
        for (size_t a = 0; a < 4; ++a)
          other.x[a] = outside[v].x[a]+h[v].x[a]-q[slot].x[a];
        const auto incoming = other.cross();
        for (size_t k = 0; k < span.count; ++k) {
          const auto edge = p.alternatives[span.begin+k];
          const auto c = edge.child;
          if (edge.mark != none) {
            if (!work.take(4)) return false;
            cost price{};
            for (size_t a = 0; a < 4; ++a) price.x[a] = other.x[a]+m[c].x[a];
            auto& total = forced[edge.mark];
            if (total == none) total = 0;
            total += col.weight*price.least();
          }
          if (p.nodes[c].rank != none) continue;
          if (outside[c].x[0] == infinity) outside[c] = incoming;
          else outside[c].minimize(incoming);
        }
      }
    }
    return true;
  }

  bool run() noexcept {
    const auto sites = p.source.input->reference_sequence.size;
    const auto upper = p.stats.baseline == none ? p.source.total : p.stats.baseline;
    if (p.cap.forced || !n || p.order.size() != n || p.roots.empty() ||
        !sites || sites >= __INT32_MAX__ || p.leaves.size() > __INT32_MAX__/2 ||
        s.threshold < upper || s.threshold == none)
      return p.invalid("invalid optional root screen basis");
    s.roots = p.roots.size();
    s.marks = p.stats.marks;
    keep.clear();
    bounds.clear();
    if (!work.take(32+s.roots+s.marks+p.leaves.size()) || !keep.resize(s.marks,err) ||
        !bounds.resize(s.roots,err) || !states.resize(p.leaves.size(),err) ||
        !columns(sites)) return false;
    // Cache small panels once. Stream larger inputs, charging every
    // repeated inside pass rather than allocating a sites × nodes table.
    const auto headroom = (p.memory.limit()-p.memory.current())/4;
    constexpr uint64_t ceiling = 8*1024*1024;
    const auto cells = (headroom < ceiling ? headroom : ceiling)/sizeof(cost);
    cached = s.patterns <= cells/stride;
    const auto size = cached ? s.patterns*stride : stride;
    if (!work.take(size) || !tables.resize(size,err)) return false;
    for (size_t i = 0; i < s.patterns; ++i) {
      if (!inside(i) || !work.take(s.roots)) return false;
      const auto& col = patterns[i];
      const auto ua = __builtin_ctz(unsigned(col.ref));
      for (size_t j = 0; j < s.roots; ++j)
        bounds[j] += col.weight*table(i)[p.roots[j]].x[ua];
    }
    if (!work.take(s.roots)) return false;
    for (auto bound : bounds) s.live_roots += bound < s.threshold;
    if (!s.live_roots || !s.marks) return work.take(0);
    if (!work.take(n+s.marks+s.roots) || !outside.resize(n,err) ||
        !forced.resize(s.marks,err)) return false;
    for (size_t j = 0; j < s.roots; ++j) {
      if (bounds[j] >= s.threshold) continue;
      if (!work.take(2*s.marks)) return false;
      for (auto& total : forced) total = none;
      for (size_t i = 0; i < s.patterns; ++i)
        if ((!cached && !inside(i)) || !exterior(i,p.roots[j])) return false;
      for (size_t k = 0; k < s.marks; ++k) {
        const auto total = forced[k];
        if (total == none) continue;
        if (total < bounds[j]) return p.invalid("forced edge undercuts root relaxation");
        if (!keep[k]) {
          keep[k] = 2; // Temporary reachable flag.
          ++s.reachable;
        }
        if (total < s.threshold && keep[k] != 1) {
          keep[k] = 1;
          ++s.survivors;
        }
      }
    }
    if (!work.take(s.marks)) return false;
    for (auto& live : keep) live = live == 1;
    return work.take(0);
  }
};

} // namespace

bool screen(problem& p, uint64_t threshold, buffer<uint8_t>& keep,
            buffer<uint64_t>& root_bounds, screen_stats& stats) noexcept {
  const auto start = p.work.spent;
  stats = {};
  stats.threshold = threshold;
  const bool ok = screening{p,keep,root_bounds,stats}.run();
  stats.work = p.work.spent-start;
  if (!ok) {
    keep.clear();
    root_bounds.clear();
  }
  return ok;
}

void screen_fields(ogi::io::json_writer& j, const screen_stats& s) noexcept {
  j.field("work",s.work).field("patterns",s.patterns).field("threshold",s.threshold)
   .field("roots",s.roots).field("live_roots",s.live_roots).field("marks",s.marks)
   .field("reachable",s.reachable).field("survivors",s.survivors)
   .field("inside",s.inside).field("outside",s.outside);
}

} // namespace matsen::larch3::root_detail
