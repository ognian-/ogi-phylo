#include "larch3_root_access.hpp"

#include <ogi/sort.hpp>

namespace matsen::larch3::root_detail {
namespace {
using plateau_detail::layout_node;

bool fits(row_span span, size_t size) noexcept {
  return span.begin <= size && span.count <= size - span.begin;
}

unsigned degree(const response& row) noexcept {
  return (row.marks[0] != none) + (row.marks[1] != none) + (row.marks[2] != none);
}

// The pivot is an optional right in every conditional price, including
// the empty support. Its actual use belongs to the trace, never the key.
int compare(const response& a, const response& b) noexcept {
  const auto left = degree(a), right = degree(b);
  if (left != right) return left < right ? -1 : 1;
  for (unsigned j = 0; j < left; ++j)
    if (a.marks[j] != b.marks[j]) return a.marks[j] < b.marks[j] ? -1 : 1;
  return 0;
}

struct extractor {
  problem& p;
  const expansion* expanded{}; // Otherwise use the exact-use chart's own reply spans.
  plateau_detail::meter& work{p.work};
  error& err{p.err};
  buffer<uint64_t> ids{p.memory,true};
  buffer<layout_node> layout{p.memory,true};
  buffer<uint64_t> links{p.memory,true};
  uint64_t best{none}, ua{};

  uint64_t pivot() const noexcept { return expanded ? expanded->stats.pivot : none; }

  bool valid(const response& r) const noexcept {
    const auto count = degree(r);
    const auto& enabled = expanded ? expanded->enabled : p.allow;
    if (count > (expanded ? expanded->degree : p.cap.force_degree) ||
        (expanded && count + unsigned(r.pivot_used) > p.cap.contacts) ||
        (r.pivot_used && pivot() == none)) return false;
    for (unsigned j = 0; j < count; ++j) {
      const auto m = r.marks[j];
      if (m >= enabled.size() || !enabled[m] || m == pivot() ||
          (j && m <= r.marks[j-1])) return false;
    }
    return true;
  }

  bool collect() noexcept {
    if (!expanded) return p.invalid("missing expansion");
    const auto& x = *expanded;
    if (&x.p != &p || x.degree > 3 || x.replies.size() != p.nodes.size() ||
        x.enabled.size() != p.stats.marks || (x.stats.pivot != none && x.stats.pivot >= p.stats.marks))
      return p.invalid("inconsistent expanded chart dimensions");
    for (auto v : p.roots) {
      if (!work.take()) return false;
      if (v >= x.replies.size()) return p.invalid("unknown expanded root");
      const auto span = x.replies[v];
      if (!span.count || !fits(span, p.rows.size())) return p.invalid("invalid expanded root range");
      for (size_t j = 0; j < span.count; ++j) {
        if (!work.take()) return false;
        const auto id = span.begin + j;
        const auto& r = p.rows[id];
        if (r.node != v || r.total == none || !valid(r)) return p.invalid("invalid expanded root reply");
        if (ids.size() >= p.cap.max_rows) return p.stop("frontier_row_cap");
        if (!ids.push(id, err)) return false;
      }
    }
    if (ids.empty()) return p.invalid("empty expanded roots");
    // A heap sort has at most two comparisons per level in each of
    // construction and removal. All comparisons inspect at most three IDs.
    for (size_t n = ids.size(); n; n >>= 1)
      if (!work.take(4 * ids.size())) return false;
    ogi::heap_sort_in_place(ids.begin(), ids.end(), [&](uint64_t left, uint64_t right) {
      const auto& a = p.rows[left];
      const auto& b = p.rows[right];
      const int c = compare(a, b);
      if (c) return c < 0;
      if (a.total != b.total) return a.total < b.total;
      if (a.pivot_used != b.pivot_used) return !a.pivot_used;
      if (a.node != b.node) return a.node < b.node;
      return left < right;
    });
    if (degree(p.rows[ids[0]])) return p.invalid("expanded chart lost conditional baseline");
    return work.take(0);
  }

  // At most seven binary searches per distinct support. A discarded
  // subset has a retained subset of its own with no greater price.
  bool filter() noexcept {
    size_t kept{};
    for (size_t i = 0; i < ids.size();) {
      const auto id = ids[i];
      const auto& r = p.rows[id];
      do {
        if (!work.take()) return false;
        ++i;
      } while (i < ids.size() && !compare(r, p.rows[ids[i]]));
      bool strict = true;
      const auto count = degree(r);
      for (unsigned mask = 0; strict && mask + 1 < (1u << count); ++mask) {
        if (!work.take()) return false;
        response subset{};
        size_t k{};
        for (unsigned j = 0; j < count; ++j)
          if (mask & (1u << j)) subset.marks[k++] = r.marks[j];
        size_t lo{}, hi = kept;
        while (lo < hi) {
          if (!work.take()) return false;
          const auto mid = lo + (hi - lo) / 2;
          const auto& small = p.rows[ids[mid]];
          const int c = compare(small, subset);
          if (!c) { strict = small.total > r.total; break; }
          if (c < 0) lo = mid + 1;
          else hi = mid;
        }
      }
      if (!strict) continue;
      ids[kept] = id;
      if (best == none || r.total < p.rows[ids[best]].total) best = kept;
      ++kept;
    }
    return ids.resize(kept, err);
  }

  bool price(const response& r) noexcept {
    if (!p.source.input || !fits(r.masks, p.masks.size())) return p.invalid("invalid expanded root profile");
    if (!work.take(1 + r.masks.count)) return false;
    int32_t prior{};
    for (size_t j = 0; j < r.masks.count; ++j) {
      const auto [site, mask] = p.masks[r.masks.begin + j];
      if (site <= prior || uint64_t(site) > p.source.input->reference_sequence.size || !mask || mask > 15)
        return p.invalid("invalid expanded root coordinate");
      ua += !(mask & p.source.reference(site));
      prior = site;
    }
    uint64_t total{};
    return (checked_add(r.cost, ua, total) && total == r.total) ||
           p.invalid("expanded root price disagrees with UA");
  }

  bool edge(size_t slot, uint64_t child, uint64_t& mark) noexcept {
    const auto span = p.slots[slot];
    if (!fits(span, p.alternatives.size())) return p.invalid("invalid expansion slot choices");
    size_t lo{}, hi = span.count;
    while (lo < hi) {
      if (!work.take()) return false;
      const auto mid = lo + (hi - lo) / 2;
      const auto& a = p.alternatives[span.begin + mid];
      if (a.child == child) { mark = a.mark; return true; }
      if (a.child < child) lo = mid + 1;
      else hi = mid;
    }
    return p.invalid("expanded child partition is outside the named slot");
  }

  // Recheck each selected edge at its physical slot. Verify contact sets
  // locally by induction from the leaves, including optional pivot use.
  bool emit(uint64_t root) noexcept {
    buffer<uint64_t> queue{p.memory,true};
    buffer<uint8_t> seen{p.memory,true};
    if (!work.take(p.leaves.size()) || !seen.resize(p.leaves.size(), err) ||
        !queue.push(root, err)) return false;
    size_t tips{};
    for (size_t i = 0; i < queue.size(); ++i) {
      const auto id = queue[i];
      const auto& r = p.rows[id];
      const auto& node = p.nodes[r.node];
      const auto slots = node.slots;
      if (!valid(r) || !fits(slots, p.slots.size()) || slots.count != r.children.count ||
          !fits(r.children, p.children.size())) return p.invalid("invalid expanded traceback");
      if (!work.take(1 + slots.count)) return false;
      auto atom = none;
      if (node.rank != none) {
        if (slots.count || node.rank >= seen.size() || seen[node.rank]++)
          return p.invalid("invalid expanded terminal");
        atom = p.leaves[node.rank];
        if (atom >= p.source.order.size() || p.source.degree(atom))
          return p.invalid("expanded terminal lacks a literal leaf");
        ++tips;
      } else if (slots.count < 2) return p.invalid("expanded partition does not split");
      if (!layout.push({atom, links.size(), slots.count}, err)) return false;
      unsigned used{};
      auto use = [&](uint64_t mark) {
        if (mark == none) return true;
        unsigned bit = mark == pivot() ? 8u : 0u;
        for (unsigned j = 0; j < 3; ++j) if (r.marks[j] == mark) bit = 1u << j;
        if (!bit || (used & bit)) return false;
        used |= bit;
        return true;
      };
      for (size_t j = 0; j < slots.count; ++j) {
        const auto child = p.children[r.children.begin + j];
        if (child >= id) return p.invalid("expanded child response is not bottom up");
        const auto& sub = p.rows[child];
        if (sub.node >= p.nodes.size()) return p.invalid("invalid expanded child partition");
        const auto replies = expanded ? expanded->replies[sub.node] : p.nodes[sub.node].replies;
        if (!fits(replies, p.rows.size()) || child < replies.begin || child - replies.begin >= replies.count)
          return p.invalid("expanded trace uses a stale child response");
        uint64_t mark{};
        if (!edge(slots.begin + j, sub.node, mark)) return false;
        if (!use(mark) || (sub.pivot_used && !use(pivot())))
          return p.invalid("expanded trace repeats or changes an edge mark");
        for (auto m : sub.marks) if (!use(m)) return p.invalid("inconsistent expanded child support");
        if (!links.push(queue.size(), err) || !queue.push(child, err)) return false;
      }
      if (used != ((1u << degree(r)) - 1 + (r.pivot_used ? 8u : 0u)))
        return p.invalid("expanded trace omitted a required contact");
    }
    return tips == seen.size() || p.invalid("expanded trace omitted a terminal");
  }
};
} // namespace

bool frontier(problem& p, expansion& x, buffer<layout_node>& layouts, buffer<uint64_t>& links) noexcept {
  extractor f{p,&x};
  if (!p.work.take(0) || !f.collect() || !f.filter()) return false;
  const auto& winner = p.rows[f.ids[f.best]];
  const bool improve = winner.total < p.stats.total;
  bool accept = improve;
  if ((improve && (!f.price(winner) || !f.emit(f.ids[f.best]))) || !p.work.take(0) ||
      (p.cap.temporal && !decide(p, winner, accept))) return false;
  // No operation after this point can fail. A stopped expansion leaves
  // the existing checked candidate and the caller's layout buffers intact.
  ogi::swap(x.frontier, f.ids);
  x.stats.supports = x.frontier.size();
  x.stats.best = winner.total;
  x.stats.winner = accept ? f.best : none;
  if (accept) {
    ogi::swap(layouts, f.layout);
    ogi::swap(links, f.links);
    p.stats.total = winner.total;
    p.stats.ua = f.ua;
  }
  return true;
}

// Only materialize the chosen chart row, using the same edge, support,
// child span, leaf and UA checks as the expanded and forced-use charts.
bool access_layout(problem& p, uint64_t id, buffer<layout_node>& layouts, buffer<uint64_t>& links) noexcept {
  if (!p.work.take(1 + p.roots.size())) return false;
  if (p.cap.forced || !p.cap.degree || p.cap.degree > 2 || id >= p.rows.size() ||
      p.allow.size() != p.stats.marks)
    return p.invalid("invalid access traceback request");
  const auto& row = p.rows[id];
  bool root = false;
  for (auto v : p.roots) root |= v == row.node;
  if (!root || !degree(row) || degree(row) > p.cap.degree || row.total >= p.stats.baseline)
    return p.invalid("access traceback requires a strict marked root");
  const auto span = p.nodes[row.node].replies;
  if (!fits(span, p.rows.size()) || id < span.begin || id - span.begin >= span.count)
    return p.invalid("stale access traceback");
  extractor f{p};
  if (!f.price(row) || !f.emit(id) || !p.work.take(0)) return false;
  ogi::swap(layouts, f.layout);
  ogi::swap(links, f.links);
  p.stats.total = row.total;
  p.stats.ua = f.ua;
  return true;
}

bool forced_layout(problem& p, uint64_t id, buffer<layout_node>& layouts, buffer<uint64_t>& links) noexcept {
  if (!p.work.take(1 + p.roots.size())) return false;
  if (!p.cap.forced || !p.cap.force_degree || p.cap.force_degree > 3 ||
      p.allow.size() != p.stats.marks || id >= p.rows.size())
    return p.invalid("invalid forced traceback request");
  const auto& row = p.rows[id];
  if (row.node >= p.nodes.size() || degree(row) != 1 || row.pivot_used ||
      row.marks[0] >= p.allow.size() || p.allow[row.marks[0]] != 1 ||
      row.total == none || row.total != p.stats.baseline)
    return p.invalid("forced traceback requires a neutral singleton");
  bool root = false;
  for (auto v : p.roots) root |= v == row.node;
  const auto span = p.nodes[row.node].replies;
  if (!root || !fits(span, p.rows.size()) || id < span.begin || id - span.begin >= span.count)
    return p.invalid("forced traceback requires a current root response");
  extractor f{p};
  if (!f.price(row) || !f.emit(id) || !p.work.take(0)) return false;
  ogi::swap(layouts, f.layout);
  ogi::swap(links, f.links);
  p.stats.total = row.total;
  p.stats.ua = f.ua;
  return true;
}

bool uphill_layout(problem& p, const uphill_stats& choice, buffer<layout_node>& layouts,
                   buffer<uint64_t>& links) noexcept {
  if (!p.work.take(1 + p.roots.size() + p.rights.size() + p.relations.size())) return false;
  const auto id = choice.row;
  const auto base = p.stats.baseline;
  if (!p.cap.forced || p.cap.force_degree < 2 || p.cap.force_degree > 3 ||
      p.allow.size() != p.stats.marks || id >= p.rows.size() || base == none ||
      !choice.debit || choice.debit > p.cap.uphill.debit || !choice.gain)
    return p.invalid("invalid uphill traceback request");
  extractor f{p};
  const auto& row = p.rows[id];
  if (row.node >= p.nodes.size() || !f.valid(row) || degree(row) < 2 ||
      row.total != choice.cost || row.total >= base || row.total >= p.source.total)
    return p.invalid("uphill traceback requires a strict joint gain");
  bool root = false;
  for (auto v : p.roots) root |= v == row.node;
  const auto span = p.nodes[row.node].replies;
  if (!root || !fits(span, p.rows.size()) || id < span.begin || id - span.begin >= span.count)
    return p.invalid("uphill traceback requires a current root response");

  // Recheck the obligation and the directed saving against the independently
  // priced optional subsets. The exact trace must carry the entire support.
  bool anchor = false;
  uint64_t partner[2]{none, none};
  size_t n{};
  for (size_t i = 0; i < 3; ++i) {
    const auto m = row.marks[i];
    if (m != choice.marks[i]) return p.invalid("uphill traceback changed the support");
    if (m == none) continue;
    if (m == choice.anchor) anchor = true;
    else if (n < 2) partner[n++] = m;
  }
  bool debit = false;
  uint64_t before = none;
  for (const auto& a : p.rights) {
    if (a.mark == choice.anchor && a.cost != none && a.cost > base && a.cost-base == choice.debit)
      debit = true;
    if (n == 1 && a.mark == partner[0]) before = a.single;
  }
  unsigned flat{};
  if (n == 2) {
    for (const auto& pair : p.relations) {
      if (pair.a == partner[0] && pair.b == partner[1]) before = pair.cab;
      for (size_t i = 0; i < 2; ++i)
        if ((pair.a == choice.anchor && pair.b == partner[i] && pair.cab == pair.cb) ||
            (pair.b == choice.anchor && pair.a == partner[i] && pair.cab == pair.ca))
          flat |= 1u << i;
    }
  }
  if (!anchor || !debit || (n == 2 && flat != 3) || before > base ||
      before <= row.total || before - row.total != choice.gain)
    return p.invalid("uphill traceback has no minimal directed saving");
  if (!f.price(row) || !f.emit(id) || !p.work.take(0)) return false;
  ogi::swap(layouts, f.layout);
  ogi::swap(links, f.links);
  p.stats.total = row.total;
  p.stats.ua = f.ua;
  return true;
}

// The pivot is optional in the expanded chart. Only a reply actually
// using it and at least two proposed anchors can replace the paid bundle.
bool uphill_closure_layout(problem& p, const expansion& x, uphill_closure& c,
                           buffer<layout_node>& layouts, buffer<uint64_t>& links) noexcept {
  if (&x.p != &p || x.stats.pivot != c.hub || x.degree < 2 || x.degree > 3 ||
      x.replies.size() != p.nodes.size() || x.enabled.size() != p.stats.marks ||
      c.hub >= x.enabled.size() || !x.enabled[c.hub] || !p.stats.uphill.selected ||
      p.stats.total != p.stats.uphill.cost)
    return p.invalid("inconsistent uphill closure");
  extractor f{p,&x};
  uint64_t best = none;
  for (auto v : p.roots) {
    if (!p.work.take()) return false;
    if (v >= x.replies.size()) return p.invalid("invalid closure root");
    const auto span = x.replies[v];
    if (!span.count || !fits(span,p.rows.size())) return p.invalid("invalid closure replies");
    for (size_t id = span.begin; id < span.begin+span.count; ++id) {
      if (!p.work.take()) return false;
      const auto& row = p.rows[id];
      if (row.node != v || !f.valid(row) || row.total == none)
        return p.invalid("invalid closure root price");
      if (!row.pivot_used || degree(row) < 2) continue;
      for (auto m : row.marks)
        if (m != none && m != c.anchors[0] && m != c.anchors[1] && m != c.anchors[2])
          return p.invalid("closure uses an unproposed anchor");
      if (best != none) {
        const auto& prior = p.rows[best];
        if (row.total > prior.total) continue;
        if (row.total == prior.total) {
          const auto order = compare(row,prior);
          if (order > 0 || (!order && id >= best)) continue;
        }
      }
      best = id;
    }
  }
  if (best == none) {
    c.complete = true;
    c.stop = "no_joint_reply";
    return true;
  }
  const auto& row = p.rows[best];
  if (!f.price(row)) return false;
  const bool improve = row.total < p.stats.total && row.total < p.source.total &&
                       row.total < p.cap.improve_on;
  if ((improve && !f.emit(best)) || !p.work.take(0)) return false;
  c.row = best;
  c.total = row.total;
  c.ua = f.ua;
  c.complete = true;
  c.marks[0] = c.hub;
  for (unsigned i = 0; i < degree(row); ++i) {
    const auto m = row.marks[i];
    unsigned j = i+1;
    while (j && m < c.marks[j-1]) { c.marks[j] = c.marks[j-1]; --j; }
    c.marks[j] = m;
  }
  if (!improve) { c.stop = "no_gain"; return true; }
  c.selected = true;
  c.stop = "improved";
  c.savings = p.stats.total - row.total;
  ogi::swap(layouts,f.layout);
  ogi::swap(links,f.links);
  p.stats.total = row.total;
  p.stats.ua = f.ua;
  return true;
}
} // namespace matsen::larch3::root_detail
