#include "larch3_root.hpp"
#include "larch3_root_screen.hpp"

#include <ogi/sort.hpp>

namespace matsen::larch3::root_detail {
namespace {
using plateau_detail::mask_entry;
constexpr uint8_t bases[]{1, 2, 4, 8};

// Both lists contain sorted deviations from the same reference. Sites
// absent in both have the reference singleton and contribute zero.
template<class Visit>
bool merged_sites(const plateau_detail::tree& source, const buffer<mask_entry>& masks,
                  row_span a, row_span b, Visit visit) noexcept {
  size_t i = 0, j = 0;
  while (i < a.count || j < b.count) {
    const auto x = i == a.count ? mask_entry{__INT32_MAX__, 0} : masks[a.begin + i];
    const auto y = j == b.count ? mask_entry{__INT32_MAX__, 0} : masks[b.begin + j];
    const auto s = x.site < y.site ? x.site : y.site;
    const auto am = x.site == s ? x.mask : source.reference(s);
    const auto bm = y.site == s ? y.mask : source.reference(s);
    if (!visit(s, am, bm)) return false;
    i += x.site == s;
    j += y.site == s;
  }
  return true;
}
} // namespace

bool join_table::init() noexcept {
  const auto sites = p.source.input->reference_sequence.size;
  // Bound the sparse sentinel, pairwise vote differences and all signed
  // prices below. A tree on n tips has at most 2n-1 scored edges.
  if (sites >= __INT32_MAX__ || p.leaves.size() > __INT32_MAX__ / 2)
    return p.invalid("root chart dimensions exceed the sparse representation");
  return p.work.take(sites + 1) && votes.resize(sites + 1, p.err);
}

bool join_table::touch(int32_t site, size_t degree) noexcept {
  auto& v = votes[site];
  if (v.active) return true;
  v.active = true;
  v.count[__builtin_ctz(unsigned(p.source.reference(site)))] = uint32_t(degree);
  return touched.push(site, p.err);
}

bool join_table::join(const buffer<uint64_t>& children, buffer<mask_entry>& out,
                      uint64_t& cost) noexcept {
  if (children.size() < 2 || children.size() > p.leaves.size())
    return p.invalid("invalid root chart fork");
  cost = 0;
  touched.clear();
  out.clear();
  if (children.size() == 2) {
    if (children[0] >= p.rows.size() || children[1] >= p.rows.size())
      return p.invalid("invalid child response");
    const auto& a = p.rows[children[0]];
    const auto& b = p.rows[children[1]];
    if (!p.work.take(2 + a.masks.count + b.masks.count)) return false;
    cost = a.cost + b.cost;
    return merged_sites(p.source, p.masks, a.masks, b.masks,
        [&](int32_t site, uint8_t x, uint8_t y) noexcept {
          const uint8_t common = x & y;
          const uint8_t mask = common ? common : x | y;
          cost += !common;
          return mask == p.source.reference(site) || out.push({site, mask}, p.err);
        });
  }
  for (auto id : children) {
    if (id >= p.rows.size()) return p.invalid("invalid child response");
    const auto& child = p.rows[id];
    if (!p.work.take(1 + child.masks.count)) return false;
    cost += child.cost;
    for (size_t j = 0; j < child.masks.count; ++j) {
      const auto m = p.masks[child.masks.begin + j];
      if (!touch(m.site, children.size())) return false;
      auto& v = votes[m.site];
      --v.count[__builtin_ctz(unsigned(p.source.reference(m.site)))];
      for (size_t i = 0; i < 4; ++i) v.count[i] += !!(m.mask & bases[i]);
    }
  }
  if (!p.work.take(32 * touched.size())) return false;
  if (touched.size() > 1)
    ogi::sort(touched.begin(), touched.end(), [](auto a, auto b) { return a < b; });
  for (auto s : touched) {
    auto& v = votes[s];
    uint32_t best = 0;
    uint8_t mask = 0;
    for (size_t i = 0; i < 4; ++i) {
      if (v.count[i] > best) { best = v.count[i]; mask = 0; }
      if (v.count[i] == best) mask |= bases[i];
    }
    cost += children.size() - best;
    if (mask != p.source.reference(s) && !out.push({s, mask}, p.err)) return false;
    v = {};
  }
  return true;
}

namespace {
// In optional mode a dominating profile may replace another only if it
// needs a subset of its contacts. Exact use requires identical supports.
// A contact names a single parent, slot and child. Strictly disjoint child
// covers imply no contact occurs twice in one derivation.
struct rights {
  uint64_t a{none}, b{none}, c{none};
  // The pivot is freely enabled in this expansion, never required. Its
  // occurrence belongs to the trace, not to the compatibility key.
  bool pivot{};
  size_t degree() const noexcept { return (a != none) + (b != none) + (c != none); }
  bool same(rights other) const noexcept {
    return a == other.a && b == other.b && c == other.c;
  }
  uint64_t hash() const noexcept {
    const auto key = a * 1099511628211ULL + b;
    return c == none ? key : key * 1099511628211ULL + c;
  }
  bool includes(uint64_t x) const noexcept {
    return x == none || a == x || b == x || c == x;
  }
  bool subset(rights other) const noexcept {
    return other.includes(a) && other.includes(b) && other.includes(c);
  }
  bool add(uint64_t x) noexcept {
    if (x == none) return true;
    if (c != none || x == a || x == b) return false;
    if (x < a) { c = b; b = a; a = x; }
    else if (x < b) { c = b; b = x; }
    else c = x;
    return true;
  }
  bool merge(rights other) noexcept {
    if (pivot && other.pivot) return false;
    pivot |= other.pivot;
    return add(other.a) && add(other.b) && add(other.c);
  }
};

struct option {
  uint64_t id{}; // Child row in a slot pool, or start of a provisional traceback.
  rights used{};
  row_span masks{};
  int64_t price{};
  size_t ordinal{}, next{none};
};

struct slot {
  size_t begin{}, count{}, cursor{};
  rights prefix{};
};

struct solver {
  problem& p;
  expansion* extra{};
  const buffer<uint8_t>* keep{};
  screen_reuse* reuse{};
  const bool exact{!extra && p.cap.forced};
  const uint64_t degree{extra ? extra->degree : exact ? p.cap.force_degree : p.cap.degree};
  const uint64_t product_limit{p.cap.max_products - (extra ? p.stats.products : 0)};
  const uint64_t row_limit{p.cap.max_rows - (extra ? p.stats.rows : 0)};
  uint64_t& products{extra ? extra->stats.products : p.stats.products};
  uint64_t& rows{extra ? extra->stats.rows : p.stats.rows};
  uint64_t& peak{extra ? extra->stats.width : p.stats.width};
  plateau_detail::meter& work{p.work};
  error& err{p.err};
  join_table joiner{p};
  buffer<slot> slots{p.memory, true};
  buffer<option> pool{p.memory, true}, outputs{p.memory, true};
  buffer<uint64_t> selected{p.memory, true}, traces{p.memory, true};
  buffer<size_t> heads{p.memory, true};
  buffer<mask_entry> temporary{p.memory, true}, scratch{p.memory, true};
  buffer<int32_t> local{p.memory, true};

  row_span& replies(uint64_t node) noexcept {
    return extra ? extra->replies[node] : p.nodes[node].replies;
  }

  // Exact supremum of a's excess over b over every parent-state vector.
  // Missing entries denote the reference singleton. Forced positions have
  // already been charged into the projected prices during stabilization.
  bool dominates(const option& a, const option& b, const buffer<mask_entry>& masks) const noexcept {
    int64_t margin = b.price - a.price;
    if (margin < 0) return false;
    return merged_sites(p.source, masks, a.masks, b.masks,
        [&](int32_t s, uint8_t am, uint8_t bm) noexcept {
          return joiner.votes[s].forced || !(bm & ~am) || --margin >= 0;
        });
  }

  bool equal(const option& a, const option& b, const buffer<mask_entry>& masks) const noexcept {
    size_t i = 0, j = 0;
    for (;;) {
      while (i < a.masks.count && joiner.votes[masks[a.masks.begin + i].site].forced) ++i;
      while (j < b.masks.count && joiner.votes[masks[b.masks.begin + j].site].forced) ++j;
      if (i == a.masks.count || j == b.masks.count) return i == a.masks.count && j == b.masks.count;
      const auto x = masks[a.masks.begin + i++], y = masks[b.masks.begin + j++];
      if (x.site != y.site || x.mask != y.mask) return false;
    }
  }

  // Reuse the deduplication index after sorting. Each occupied bucket
  // points at the tail of a circular list of retained rows with identical
  // rights. Appending keeps their price and tie order, without moving rows.
  bool insert_indexed(option* data, size_t& n, option x, const buffer<mask_entry>& masks) noexcept {
    const auto a = x.used.a, b = x.used.b, c = x.used.c;
    const rights keys[]{ {}, {a}, {b}, {a,b}, {c}, {a,c}, {b,c}, {a,b,c} };
    const size_t count = size_t{1} << x.used.degree();
    size_t pos = 0;
    // The full support is last. In exact-use mode query only that bucket.
    for (size_t i = exact ? count - 1 : 0; i < count; ++i) {
      const auto key = keys[i];
      uint64_t hash = key.hash();
      hash = (hash ^ (hash >> 30)) * 0xbf58476d1ce4e5b9ULL;
      pos = (hash ^ (hash >> 32)) % heads.size();
      if (!work.take()) return false;
      while (heads[pos] != none) {
        const auto other = data[heads[pos]].used;
        if (other.same(key)) break;
        if (!work.take()) return false;
        if (++pos == heads.size()) pos = 0;
      }
      const auto tail = heads[pos];
      if (tail == none) continue;
      for (auto k = data[tail].next;; k = data[k].next) {
        const auto& prior = data[k];
        if (!work.take()) return false;
        if (prior.price > x.price) break;
        if (!work.take(x.masks.count + prior.masks.count)) return false;
        if (dominates(prior, x, masks)) return true;
        if (k == tail) break;
      }
    }
    // The full support is always the last of the queried subsets.
    const auto tail = heads[pos];
    x.next = tail == none ? n : data[tail].next;
    if (tail != none) data[tail].next = n;
    heads[pos] = n;
    data[n++] = x;
    return true;
  }

  // Deduplicate with a stable first insertion ordinal. On projected ties the
  // D1 oracle takes the last original representative for the same projection.
  bool reduce(option* data, size_t& n, const buffer<mask_entry>& masks, bool projected) noexcept {
    if (n < 2) return true;
    if (!work.take(n * 34) || !heads.resize(n, err)) return false;
    for (auto& h : heads) h = none;
    size_t distinct = 0;
    for (size_t i = 0; i < n; ++i) {
      auto x = data[i];
      if (!work.take(x.masks.count + 1)) return false;
      uint64_t hash = x.used.hash();
      for (size_t j = 0; j < x.masks.count; ++j) {
        const auto m = masks[x.masks.begin + j];
        if (!joiner.votes[m.site].forced)
          hash = (hash ^ ((uint64_t(m.site) << 4) | m.mask)) * 1099511628211ULL;
      }
      auto& head = heads[hash % n];
      auto k = head;
      for (; k != none; k = data[k].next) {
        if (!work.take()) return false;
        auto& old = data[k];
        if (!x.used.same(old.used)) continue;
        if (!work.take(x.masks.count + old.masks.count)) return false;
        if (!equal(x, old, masks)) continue;
        if (x.price < old.price || (projected && x.price == old.price)) {
          x.ordinal = old.ordinal;
          x.next = old.next;
          old = x;
        }
        break;
      }
      if (k == none) {
        x.ordinal = i;
        x.next = head;
        head = distinct;
        data[distinct++] = x;
      }
    }
    ogi::sort(data, data + distinct, [](const option& a, const option& b) {
      if (a.used.degree() != b.used.degree()) return a.used.degree() < b.used.degree();
      if (a.price != b.price) return a.price < b.price;
      return a.ordinal < b.ordinal;
    });
    n = 0;
    if (distinct >= 32) {
      if (!work.take(2 * distinct) || !heads.resize(2 * distinct, err)) return false;
      for (auto& h : heads) h = none;
      for (size_t i = 0; i < distinct; ++i)
        if (!insert_indexed(data, n, data[i], masks)) return false;
      return true;
    }
    for (size_t i = 0; i < distinct; ++i) {
      const auto x = data[i];
      if (!work.take(1 + n)) return false;
      size_t j = 0;
      for (; j < n; ++j) {
        const auto& other = data[j];
        if (exact ? !other.used.same(x.used) : !other.used.subset(x.used)) continue;
        if (!work.take(1 + x.masks.count + other.masks.count)) return false;
        if (dominates(other, x, masks)) break;
      }
      if (j == n) data[n++] = x;
    }
    return true;
  }

  // For each pair of bases, sum the smallest possible vote difference in
  // each child slot. This retains correlations between the two bases in a
  // tied Fitch mask. Margins are stored relative to all-reference votes.
  bool collect(const slot& group) noexcept {
    local.clear();
    for (size_t j = 0; j < group.count; ++j) {
      const auto span = pool[group.begin + j].masks;
      if (!work.take(1 + span.count)) return false;
      for (size_t i = 0; i < span.count; ++i) {
        const auto m = p.masks[span.begin + i];
        auto& vote = joiner.votes[m.site];
        if (!vote.seen && (!joiner.touch(m.site, slots.size()) || !local.push(m.site, err)))
          return false;
        if (vote.seen == __UINT32_MAX__) return p.stop("width_cap");
        ++vote.seen;
        vote.possibilities |= uint16_t(1u << m.mask);
      }
    }
    // Bit m of contains[i] says base i belongs to the four-bit mask m.
    constexpr unsigned contains[]{0xaaaa, 0xcccc, 0xf0f0, 0xff00};
    if (!work.take(local.size() * 16)) return false;
    for (auto s : local) {
      auto& vote = joiner.votes[s];
      const auto ref = p.source.reference(s);
      unsigned kinds = vote.possibilities;
      if (vote.seen < group.count) kinds |= 1u << ref;
      vote.seen = 0;
      vote.possibilities = 0;
      for (size_t i = 0; i < 4; ++i)
        for (size_t j = 0; j < 4; ++j) {
          const int worst = (kinds & contains[j] & ~contains[i]) ? -1 :
                            (kinds & (~contains[i] | contains[j])) ? 0 : 1;
          vote.margin[i][j] += worst - (bases[i] == ref) + (bases[j] == ref);
        }
    }
    return true;
  }

  bool stabilize() noexcept {
    joiner.touched.clear();
    for (const auto& group : slots) if (!collect(group)) return false;
    if (!work.take(joiner.touched.size() * 16)) return false;
    for (auto s : joiner.touched) {
      auto& vote = joiner.votes[s];
      for (size_t i = 0; i < 4; ++i) {
        bool wins = true;
        for (size_t j = 0; j < 4; ++j)
          if (j != i && vote.margin[i][j] + int32_t(vote.count[i]) <= int32_t(vote.count[j]))
            wins = false;
        if (wins) vote.forced = bases[i];
      }
    }
    for (auto& group : slots) {
      if (group.count < 2) continue;
      for (size_t i = 0; i < group.count; ++i) {
        auto& x = pool[group.begin + i];
        if (!work.take(1 + x.masks.count)) return false;
        // The all-reference charge is common to the slot. Remove it so
        // absent positions need no visits. Join uses the unadjusted rows.
        for (size_t j = 0; j < x.masks.count; ++j) {
          const auto m = p.masks[x.masks.begin + j];
          const auto b = joiner.votes[m.site].forced;
          if (b) x.price += !(b & m.mask) - !(b & p.source.reference(m.site));
        }
      }
      if (!reduce(pool.begin() + group.begin, group.count, p.masks, true)) return false;
    }
    for (auto s : joiner.touched) joiner.votes[s] = {};
    return true;
  }

  // Multiply slot degree polynomials through the requested degree. Every
  // later slot has a zero-contact reply, so an over-budget prefix suffices
  // to stop. Test before multiplying, even for an unlimited uint64_t cap.
  bool fits(uint64_t remaining) noexcept {
    uint64_t prefix[4]{1};
    for (const auto& group : slots) {
      if (!work.take(1 + group.count)) return false;
      if (group.count == 1) continue;
      uint64_t counts[4]{}, next[4]{};
      for (size_t j = 0; j < group.count; ++j)
        ++counts[pool[group.begin + j].used.degree()];
      uint64_t room = remaining;
      for (size_t i = 0; i <= degree; ++i) {
        if (!counts[i]) continue;
        for (size_t j = 0; j + i <= degree; ++j) {
          if (prefix[j] > room / counts[i]) return p.stop("product_cap");
          const auto term = prefix[j] * counts[i];
          next[i + j] += term;
          room -= term;
        }
      }
      for (size_t i = 0; i <= degree; ++i) prefix[i] = next[i];
    }
    return true;
  }

  bool prepare(const partition& node) noexcept {
    pool.clear();
    slots.clear();
    bool wide = false;
    size_t count = 1;
    for (size_t j = 0; j < node.slots.count; ++j) {
      const auto alternatives = p.slots[node.slots.begin + j];
      if (!work.take(1 + alternatives.count)) return false;
      const auto start = pool.size();
      for (size_t i = 0; i < alternatives.count; ++i) {
        const auto choice = p.alternatives[alternatives.begin + i];
        if (keep && choice.mark != none && !(*keep)[choice.mark]) continue;
        if (extra && choice.mark != none && !extra->enabled[choice.mark]) continue;
        if (exact && choice.mark != none) {
          if (choice.mark >= p.allow.size() || p.allow[choice.mark] > 1)
            return p.invalid("invalid forced contact panel");
          if (!p.allow[choice.mark]) continue;
        }
        const auto span = replies(choice.child);
        if (!span.count) return p.invalid("root chart child not priced");
        if (!work.take(span.count)) return false;
        for (size_t k = 0; k < span.count; ++k) {
          const auto id = span.begin + k;
          const auto& row = p.rows[id];
          rights used{row.marks[0], row.marks[1], row.marks[2], row.pivot_used};
          if (choice.mark != none) {
            if (extra && choice.mark == extra->stats.pivot) {
              if (used.pivot) return p.invalid("repeated root chart pivot");
              used.pivot = true;
            } else {
              if (used.degree() >= degree) continue;
              if (!used.add(choice.mark)) return p.invalid("repeated root chart mark");
            }
          }
          if (!pool.push({id, used, row.masks, int64_t(row.cost)}, err)) return false;
        }
      }
      size_t width = pool.size() - start;
      if (!width) return p.invalid("empty root chart child pool");
      if (!reduce(pool.begin() + start, width, p.masks, false)) return false;
      if (pool[start].used.a != none) return p.invalid("root chart slot lost unmarked parse");
      if (!pool.resize(start + width, err) || !slots.push({start, width}, err)) return false;
      if (!wide) {
        wide = width > 128 / count;
        if (!wide) count *= width;
      }
    }
    if (wide && !stabilize()) return false;
    if (products >= product_limit) return p.stop("product_cap");
    const auto remaining = product_limit - products;
    return (!wide && count <= remaining) || fits(remaining);
  }

  bool product(rights used) noexcept {
    if (products >= product_limit) return p.stop("product_cap");
    ++products;
    uint64_t cost = 0;
    if (!joiner.join(selected, scratch, cost)) return false;
    const auto first = traces.size();
    const row_span masks{temporary.size(), scratch.size()};
    if (!work.take(selected.size() + scratch.size())) return false;
    for (auto id : selected) if (!traces.push(id, err)) return false;
    for (auto m : scratch) if (!temporary.push(m, err)) return false;
    return outputs.push({first, used, masks, int64_t(cost)}, err);
  }

  // Slots are in canonical order and each pool is sorted by degree. Every
  // slot has a zero-contact reply, so every visited prefix has a completion.
  bool enumerate() noexcept {
    if (slots.size() < 2) return p.invalid("invalid root chart partition");
    if (!selected.resize(slots.size(), err)) return false;
    size_t pos = 0;
    for (;;) {
      if (!work.take()) return false;
      auto& group = slots[pos];
      if (group.cursor < group.count) {
        const auto& x = pool[group.begin + group.cursor];
        auto used = pos ? slots[pos - 1].prefix : rights{};
        if (used.degree() + x.used.degree() <= degree) {
          if (!used.merge(x.used))
            return p.invalid("root chart sibling marks overlap");
          group.prefix = used;
          selected[pos] = x.id;
          ++group.cursor;
          if (pos + 1 < slots.size()) ++pos;
          else if (!product(used)) return false;
          continue;
        }
      }
      group.cursor = 0;
      if (!pos) return true;
      --pos;
    }
  }

  bool save(uint64_t v, const option& x, const buffer<mask_entry>& masks) noexcept {
    if (rows >= row_limit) return p.stop("row_cap");
    const size_t count = p.nodes[v].slots.count;
    response row{v, uint64_t(x.price), {p.masks.size(), x.masks.count},
                 {p.children.size(), count}, {x.used.a, x.used.b, x.used.c}, none, x.used.pivot};
    if (!work.take(1 + x.masks.count + count)) return false;
    for (size_t i = 0; i < x.masks.count; ++i)
      if (!p.masks.push(masks[x.masks.begin + i], err)) return false;
    for (size_t i = 0; i < count; ++i)
      if (!p.children.push(traces[x.id + i], err)) return false;
    if (!p.rows.push(row, err)) return false;
    ++rows;
    return true;
  }

  bool compute(uint64_t v) noexcept {
    auto& node = p.nodes[v];
    const auto start = p.rows.size();
    if (node.rank != none) {
      const auto leaf = p.leaves[node.rank];
      if (!p.cap.max_width) return p.stop("width_cap");
      if (!save(v, {0, {}, p.source.leaf_rows[leaf], 0}, p.source.leaf_masks)) return false;
    } else {
      temporary.clear();
      traces.clear();
      outputs.clear();
      if (!prepare(node) || !enumerate()) return false;
      size_t width = outputs.size();
      if (!width) return p.invalid("empty root chart reply");
      if (!reduce(outputs.begin(), width, temporary, false)) return false;
      if (width > p.cap.max_width) return p.stop("width_cap");
      for (size_t i = 0; i < width; ++i)
        if (!save(v, outputs[i], temporary)) return false;
    }
    const auto count = p.rows.size() - start;
    replies(v) = {start, count};
    if (p.rows[start].marks[0] != none) return p.invalid("root chart lost unmarked derivation");
    if (peak < count) peak = count;
    return true;
  }

  bool run() noexcept {
    if (!joiner.init()) return false;
    if (extra && !work.take(p.order.size())) return false;
    for (auto v : p.order) {
      if (extra && !extra->active[v]) {
        // The base chart orders rows by degree. Its unmarked prefix is
        // complete for a clean subtree: no marked row could dominate an
        // unmarked row. Reject a stale span before a parent consumes it.
        const auto old = p.nodes[v].replies;
        const auto kept = replies(v);
        if (!kept.count || kept.begin != old.begin || kept.count > old.count ||
            p.rows[kept.begin + kept.count - 1].marks[0] != none ||
            (kept.count < old.count && p.rows[kept.begin + kept.count].marks[0] == none))
          return p.invalid("invalid reused root chart prefix");
        continue;
      }
      bool hit{};
      if (reuse && !reuse->restore(v,hit)) return false;
      if (!hit && !compute(v)) return false;
    }
    for (auto root : p.roots) {
      if (extra && !extra->active[root]) continue;
      const auto span = replies(root);
      for (size_t i = 0; i < span.count; ++i) {
        const auto id = span.begin + i;
        auto& row = p.rows[id];
        if (!work.take(1 + row.masks.count)) return false;
        row.total = row.cost;
        for (size_t j = 0; j < row.masks.count; ++j) {
          const auto m = p.masks[row.masks.begin + j];
          row.total += !(m.mask & p.source.reference(m.site));
        }
        if (!extra && row.marks[0] == none && row.total < p.stats.baseline) {
          p.stats.baseline = row.total;
          p.stats.baseline_row = id;
        }
      }
    }
    if (p.stats.baseline == none || p.stats.baseline > p.source.total)
      return p.invalid("root chart lost the original incumbent");
    return work.take(0);
  }
};
} // namespace

bool chart(problem& p) noexcept {
  if (p.cap.forced) {
    if (!p.cap.force_degree || p.cap.force_degree > 3 || p.allow.size() != p.stats.marks)
      return p.invalid("invalid forced chart dimensions");
  } else if (p.cap.degree > 2) return p.invalid("root chart supports at most two contacts");
  solver dp{p};
  return dp.run();
}

bool screened_chart(problem& p, const buffer<uint8_t>& keep, screen_reuse* reuse) noexcept {
  if (p.cap.forced || p.cap.degree > 2 || keep.size() != p.stats.marks)
    return p.invalid("invalid optional root screen");
  if (reuse && (p.cap.degree != 1 || &keep != &p.allow || &p != &reuse->p))
    return p.invalid("invalid incremental chart");
  solver dp{p, nullptr, &keep, reuse};
  return dp.run();
}

bool expanded_chart(problem& p, expansion& x) noexcept {
  if (&x.p != &p || !x.degree || x.degree > 3 || x.active.size() != p.nodes.size() ||
      x.replies.size() != p.nodes.size() || x.enabled.size() != p.stats.marks ||
      (x.stats.pivot != none && x.stats.pivot >= x.enabled.size()))
    return p.invalid("invalid root chart expansion");
  if (p.stats.products > p.cap.max_products) return p.stop("product_cap");
  if (p.stats.rows > p.cap.max_rows) return p.stop("row_cap");
  solver dp{p, &x};
  return dp.run();
}
} // namespace matsen::larch3::root_detail
