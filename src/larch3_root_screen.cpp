#include "larch3_root_screen.hpp"

#include <ogi/io/json_writer.hpp>

namespace matsen::larch3::root_detail {
namespace {
constexpr uint64_t bank_limit = 16u << 20;
struct billing {
  screen_reuse& r;
  uint64_t start{r.p.work.spent};
  ~billing() { r.stats.cache_work += r.p.work.spent - start; }
};

// The hash indexes previously priced productions. A successful lookup
// subsequently checks each child, slot boundary and installed/missing bit.
bool signature(problem& p, row_span span, const buffer<row_span>& slots,
               const buffer<alternative>& choices, const buffer<uint64_t>* map,
               uint64_t& hash, bool& possible) noexcept {
  hash = span.count;
  possible = true;
  if (!p.work.take(1+span.count)) return false;
  for (size_t j=0; j<span.count; ++j) {
    const auto slot = slots[span.begin+j];
    if (!p.work.take(slot.count)) return false;
    hash = (hash ^ slot.count)*1099511628211ULL;
    for (size_t k=0; k<slot.count; ++k) {
      const auto a = choices[slot.begin+k];
      const auto child = map ? (*map)[a.child] : a.child;
      if (child == none) { possible = false; return true; }
      hash = (hash ^ (child*2 + (a.mark != none)))*1099511628211ULL;
    }
  }
  return true;
}

bool same_rule(screen_reuse& r, row_span now, row_span old, bool& same) noexcept {
  auto& p = r.p;
  same = false;
  if (!p.work.take()) return false;
  if (now.count != old.count) return true;
  if (!p.work.take(now.count)) return false;
  for (size_t j=0; j<now.count; ++j) {
    const auto a = p.slots[now.begin+j], b = r.old.slots[old.begin+j];
    if (a.count != b.count) return true;
    if (!p.work.take(a.count)) return false;
    for (size_t k=0; k<a.count; ++k) {
      const auto x = p.alternatives[a.begin+k], y = r.old.choices[b.begin+k];
      if (r.before[x.child] != y.child || (x.mark == none) != (y.mark == none)) return true;
    }
  }
  same = true;
  return true;
}
} // namespace

bool screen_reuse::bind() noexcept {
  billing billed{*this};
  auto& w = p.work;
  auto& err = p.err;
  const auto n = p.nodes.size(), m = p.stats.marks, nr = p.roots.size();
  // Root x contact forced prices are optional. A large panel can still
  // retain reduced chart rows without allocating the dense screen.
  next.threshold = p.source.total;
  if (m && nr <= (bank_limit/4/sizeof(uint64_t))/m &&
      nr*m*sizeof(uint64_t)+16 <= (memory.limit()-memory.current())/4) {
    if (!w.take(2*nr*m) || !next.forced.resize(nr*m,err)) return false;
    for (auto& x : next.forced) x = none;
  }
  const auto sites = p.source.input->reference_sequence.size;
  if (old.nodes.empty() || old.leaves != p.leaves.size() || old.reference.size() != sites)
    return true;
  if (!w.take(sites)) return false;
  for (size_t i=0; i<sites; ++i)
    if (old.reference[i] != p.source.reference(int32_t(i+1))) return true;

  const auto size = old.nodes.size();
  buffer<uint64_t> head{p.memory,true}, link{p.memory,true}, root{p.memory,true};
  if (!w.take(3*n + 7*size + 2*m + 2*old.allow.size() + nr + old.roots.size()) ||
      !before.resize(n,err) || !after.resize(size,err) || !clean.resize(n,err) ||
      !old_mark.resize(m,err) || !new_mark.resize(old.allow.size(),err) ||
      !old_top.resize(nr,err) || !head.resize(size,err) || !link.resize(size,err) ||
      !root.resize(size,err)) return false;
  for (auto& x : before) x = none;
  for (auto& x : after) x = none;
  for (auto& x : old_mark) x = none;
  for (auto& x : new_mark) x = none;
  for (auto& x : root) x = none;
  for (size_t j=0; j<old.roots.size(); ++j) root[old.roots[j].node] = j;
  for (size_t u=0; u<size; ++u) {
    const auto& node = old.nodes[u];
    if (node.rank != none) {
      // Identify terminals by their checked rank, then compare the entire
      // absolute mask vector. A changed tip dirties only its ancestors.
      const auto v = n-p.leaves.size()+node.rank;
      if (p.nodes[v].rank != node.rank) return p.invalid("invalid incremental tip rank");
      const auto a = p.source.leaf_rows[p.leaves[node.rank]];
      const auto b = old.rows[node.replies.begin].masks;
      if (a.count != b.count) continue;
      if (!w.take(a.count)) return false;
      bool same = true;
      for (size_t j=0; j<a.count; ++j) {
        const auto x = p.source.leaf_masks[a.begin+j], y = old.masks[b.begin+j];
        if (x.site != y.site || x.mask != y.mask) { same = false; break; }
      }
      if (same) { before[v] = u; after[u] = v; clean[v] = 1; }
      continue;
    }
    uint64_t hash{};
    bool possible{};
    if (!signature(p,node.slots,old.slots,old.choices,nullptr,hash,possible)) return false;
    link[u] = head[hash%size];
    head[hash%size] = u+1;
  }
  for (auto v : p.order) {
    const auto& node = p.nodes[v];
    if (node.rank != none) continue;
    uint64_t hash{};
    bool possible{};
    if (!signature(p,node.slots,p.slots,p.alternatives,&before,hash,possible)) return false;
    if (!possible) continue;
    for (auto h = head[hash%size]; h; h = link[h-1]) {
      const auto u = h-1;
      bool same{};
      if (!same_rule(*this,node.slots,old.nodes[u].slots,same)) return false;
      if (!same || after[u] != none) continue;
      before[v] = u;
      after[u] = v;
      for (size_t j=0; j<node.slots.count; ++j) {
        const auto a = p.slots[node.slots.begin+j], b = old.slots[old.nodes[u].slots.begin+j];
        if (!w.take(1+a.count)) return false;
        for (size_t k=0; k<a.count; ++k) {
          const auto x = p.alternatives[a.begin+k].mark;
          if (x == none) continue;
          const auto y = old.choices[b.begin+k].mark;
          old_mark[x] = y;
          new_mark[y] = x;
        }
      }
      break;
    }
  }
  for (size_t j=0; j<nr; ++j) {
    const auto u = before[p.roots[j]];
    auto& t = old_top[j];
    t = u == none ? none : root[u];
    if (t == none || !m) continue;
    // A formerly dead root has no saved forced prices. Reopen it if
    // the incumbent threshold has risen enough to make it live.
    const auto lower = old.roots[t].lower;
    if (lower < next.threshold && (lower >= old.threshold || old.forced.empty())) t = none;
  }
  return w.take(0);
}

bool screen_reuse::restore(uint64_t v, bool& hit) noexcept {
  billing billed{*this};
  auto& w = p.work;
  auto& node = p.nodes[v];
  hit = false;
  if (node.rank != none) return true;
  ++stats.invalidated;
  if (before.empty() || before[v] == none) return true;
  // A different root can make a previously pruned contact viable. Check
  // current eligibility all the way up before using an old reply set.
  for (size_t j=0; j<node.slots.count; ++j) {
    const auto a = p.slots[node.slots.begin+j];
    if (!w.take(1+a.count)) return false;
    for (size_t k=0; k<a.count; ++k) {
      const auto x = p.alternatives[a.begin+k];
      if (x.mark != none) {
        if (p.allow[x.mark] != old.allow[old_mark[x.mark]]) return true;
        if (!p.allow[x.mark]) continue;
      }
      if (!clean[x.child]) return true;
    }
  }
  const auto replies = old.nodes[before[v]].replies;
  if (replies.count > p.cap.max_width) return p.stop("width_cap");
  if (replies.count > p.cap.max_rows-p.stats.rows) return p.stop("row_cap");
  node.replies = {p.rows.size(),replies.count};
  for (size_t j=0; j<replies.count; ++j) {
    auto row = old.rows[replies.begin+j];
    if (!w.take(2+row.masks.count+row.children.count)) return false;
    row.node = v;
    row.total = none; // UA is always recomputed at the current roots.
    if (row.marks[0] != none) {
      row.marks[0] = new_mark[row.marks[0]];
      if (row.marks[0] == none) return p.invalid("unbound incremental contact");
    }
    const auto first = p.masks.size();
    for (size_t k=0; k<row.masks.count; ++k)
      if (!p.masks.push(old.masks[row.masks.begin+k],p.err)) return false;
    row.masks.begin = first;
    const auto offset = p.children.size();
    for (size_t k=0; k<row.children.count; ++k) {
      const auto id = old.children[row.children.begin+k], u = old.rows[id].node;
      const auto child = after[u], pos = id-old.nodes[u].replies.begin;
      if (child == none || !clean[child] || pos >= p.nodes[child].replies.count)
        return p.invalid("unbound incremental traceback");
      if (!p.children.push(p.nodes[child].replies.begin+pos,p.err)) return false;
    }
    row.children.begin = offset;
    if (!p.rows.push(row,p.err)) return false;
  }
  clean[v] = 1;
  p.stats.rows += replies.count;
  if (p.stats.width < replies.count) p.stats.width = replies.count;
  hit = true;
  --stats.invalidated;
  ++stats.reused_nodes;
  stats.reused_rows += replies.count;
  return true;
}

bool screen_reuse::capture(const buffer<uint64_t>& bounds, uint64_t reserve) noexcept {
  billing billed{*this};
  auto& w = p.work;
  auto& err = p.err;
  const auto sites = p.source.input->reference_sequence.size;
  const auto start = memory.current();
  const auto held = next.forced.size()*sizeof(uint64_t) + (next.forced.empty() ? 0 : 16);
  // All source buffers fit in the already allocated scratch budget.
  const auto bytes = 9*16 + sites + p.nodes.size()*sizeof(partition) +
    p.slots.size()*sizeof(row_span) + p.alternatives.size()*sizeof(alternative) +
    p.rows.size()*sizeof(response) + p.masks.size()*sizeof(plateau_detail::mask_entry) +
    p.children.size()*sizeof(uint64_t) + p.allow.size() + bounds.size()*sizeof(screen_bank::top);
  const auto entries = sites + bounds.size() + p.nodes.size() + p.slots.size() +
      p.alternatives.size() + p.allow.size() + p.rows.size() + p.masks.size() + p.children.size();
  if (bytes > bank_limit-held || bytes > (memory.limit()-start)/2 ||
      reserve >= w.limit-w.spent || entries > w.limit-w.spent-reserve) {
    next = screen_bank{memory}; // The exact cold result remains valid.
    return w.take(0);
  }
  const auto copy = [&](auto& out, const auto& src) {
    if (!w.take(src.size()) || !out.reserve(src.size(),err)) return false;
    for (const auto& x : src) if (!out.push(x,err)) return false;
    return true;
  };
  if (!copy(next.nodes,p.nodes) || !copy(next.slots,p.slots) ||
      !copy(next.choices,p.alternatives) || !copy(next.allow,p.allow) ||
      !copy(next.rows,p.rows) || !copy(next.masks,p.masks) ||
      !copy(next.children,p.children) || !w.take(sites+bounds.size()) ||
      !next.roots.reserve(bounds.size(),err) || !next.reference.reserve(sites,err)) return false;
  for (size_t i=0; i<sites; ++i)
    if (!next.reference.push(p.source.reference(int32_t(i+1)),err)) return false;
  for (size_t j=0; j<bounds.size(); ++j)
    if (!next.roots.push({p.roots[j],bounds[j]},err)) return false;
  next.leaves = p.leaves.size();
  stats.cache_bytes = memory.current()-start+held;
  return w.take(0);
}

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
  screen_reuse* reuse{};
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
    if (reuse && !reuse->bind()) return false;
    const auto previous = [&](size_t j) {
      return !reuse || reuse->old_top.empty() ? none : reuse->old_top[j];
    };
    bool cold = true;
    if (reuse) {
      billing billed{*reuse};
      cold = false;
      if (!work.take(s.roots)) return false;
      for (size_t j=0; j<s.roots; ++j) {
        const auto old = previous(j);
        if (old == none) cold = true;
        else {
          ++reuse->stats.reused_roots;
          bounds[j] = reuse->old.roots[old].lower;
        }
      }
    }
    // Cache small panels once. Stream larger inputs, charging every
    // repeated inside pass rather than allocating a sites × nodes table.
    const auto headroom = (p.memory.limit()-p.memory.current())/4;
    constexpr uint64_t ceiling = 8*1024*1024;
    const auto cells = (headroom < ceiling ? headroom : ceiling)/sizeof(cost);
    cached = s.patterns <= cells/stride;
    const auto size = !cold ? 0 : cached ? s.patterns*stride : stride;
    if (!work.take(size) || !tables.resize(size,err)) return false;
    for (size_t i = 0; cold && i < s.patterns; ++i) {
      if (!inside(i) || !work.take(s.roots)) return false;
      const auto& col = patterns[i];
      const auto ua = __builtin_ctz(unsigned(col.ref));
      for (size_t j = 0; j < s.roots; ++j)
        if (previous(j) == none) bounds[j] += col.weight*table(i)[p.roots[j]].x[ua];
    }
    if (!work.take(s.roots)) return false;
    for (auto bound : bounds) s.live_roots += bound < s.threshold;
    if (!s.live_roots || !s.marks) return work.take(0);
    if (!work.take(n+s.marks+s.roots) || !outside.resize(n,err) ||
        !forced.resize(s.marks,err)) return false;
    for (size_t j = 0; j < s.roots; ++j) {
      if (bounds[j] >= s.threshold) continue;
      if (!work.take(2*s.marks)) return false;
      const auto old = previous(j);
      if (old == none) {
        for (auto& total : forced) total = none;
        for (size_t i = 0; i < s.patterns; ++i)
          if ((!cached && !inside(i)) || !exterior(i,p.roots[j])) return false;
      } else {
        const auto offset = old*reuse->old.allow.size();
        for (size_t k=0; k<s.marks; ++k) {
          const auto prior = reuse->old_mark[k];
          forced[k] = prior == none ? none : reuse->old.forced[offset+prior];
        }
      }
      if (reuse && !reuse->next.forced.empty()) {
        billing billed{*reuse};
        if (!work.take(s.marks)) return false;
        for (size_t k=0; k<s.marks; ++k) reuse->next.forced[j*s.marks+k] = forced[k];
      }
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
            buffer<uint64_t>& root_bounds, screen_stats& stats, screen_reuse* reuse) noexcept {
  const auto start = p.work.spent;
  stats = {};
  stats.threshold = threshold;
  const bool ok = screening{p,keep,root_bounds,stats,reuse}.run();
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
