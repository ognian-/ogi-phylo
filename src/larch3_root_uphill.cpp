#include "larch3_root.hpp"
#include "larch3_root_close.hpp"

#include <ogi/io/json_writer.hpp>

namespace matsen::larch3::root_detail {
namespace {
using wide = __int128_t;
using plateau_detail::layout_node;

// All dense indices use positions in a sorted panel of at most 128 marks.
// A context is one partner, or an unordered pair of partners in colex order.
constexpr size_t pairs(size_t n) noexcept { return n < 2 ? 0 : n*(n-1)/2; }
constexpr size_t triples(size_t n) noexcept { return n < 3 ? 0 : pairs(n)*(n-2)/3; }
constexpr size_t pair_id(size_t a, size_t b) noexcept {
  return a < b ? pairs(b)+a : pairs(a)+b;
}
constexpr size_t triple_id(size_t a, size_t b, size_t c) noexcept {
  return a > c ? triples(a)+pair_id(b,c) : triples(c)+pair_id(a,b); // b < c
}
static_assert(128 + pairs(128) < 65536);

struct cell {
  uint64_t row{}, gain{};
  uint16_t column{}, shuffled{};
};
struct column { bool active{}, seen{}, proxy{}; };
struct axis {
  row_span span{};
  uint64_t mass{};
  bool used{};
  wide diagonal{}, cross[8]{};
};

uint64_t random_word(uint64_t& state) noexcept {
  auto x = (state += 0x9e3779b97f4a7c15ULL);
  x = (x^(x>>30))*0xbf58476d1ce4e5b9ULL;
  x = (x^(x>>27))*0x94d049bb133111ebULL;
  return x^(x>>31);
}

// Fraction-free elimination. Overflow affects only the ranking rule, never
// a price or layout. The previous principal minor is positive at each step.
bool reduce(wide& value, wide pivot, wide a, wide b, wide previous) noexcept {
  wide x{}, y{};
  if (__builtin_mul_overflow(value, pivot, &x) || __builtin_mul_overflow(a, b, &y) ||
      __builtin_sub_overflow(x, y, &x) || previous <= 0 || x % previous) return false;
  value = x / previous;
  return true;
}

struct solver {
  problem& p;
  const uphill_limits& cap{p.cap.uphill};
  uphill_stats& stats{p.stats.uphill};
  plateau_detail::meter& work{p.work};
  error& err{p.err};
  const size_t n{p.rights.size()};
  const uint64_t base{p.stats.baseline};
  buffer<uint64_t> exact{p.memory,true}, optional{p.memory,true};
  buffer<cell> cells{p.memory,true};
  buffer<column> columns{p.memory,true};
  buffer<axis> axes{p.memory,true};
  size_t pivots[8]{};
  uphill_stats winner{};

  bool eligible(const right& a) const noexcept {
    return a.cost != none && a.cost > base && a.cost-base <= cap.debit;
  }

  bool position(uint64_t mark, size_t& pos) noexcept {
    size_t lo{}, hi = n;
    while (lo < hi) {
      if (!work.take()) return false;
      const auto mid = (lo+hi)/2;
      if (p.rights[mid].mark < mark) lo = mid+1;
      else hi = mid;
    }
    pos = lo;
    return (lo < n && p.rights[lo].mark == mark) || p.invalid("uphill support outside panel");
  }

  // Keep the cheapest exact reply for each improving support, across all
  // roots. An optional price alone cannot identify a witness using all marks.
  bool collect() noexcept {
    const auto count = pairs(n) + (p.cap.force_degree == 3 ? triples(n) : 0);
    if (!work.take(count + pairs(n)) || !exact.resize(count, err) ||
        !optional.resize(pairs(n), err)) return false;
    for (auto& id : exact) id = none;
    for (auto v : p.roots) {
      if (!work.take()) return false;
      if (v >= p.nodes.size()) return p.invalid("unknown uphill root");
      const auto span = p.nodes[v].replies;
      if (!span.count || span.begin > p.rows.size() || span.count > p.rows.size()-span.begin)
        return p.invalid("invalid uphill reply range");
      for (size_t id = span.begin; id < span.begin+span.count; ++id) {
        if (!work.take()) return false;
        const auto& row = p.rows[id];
        if (row.node != v || row.total == none || row.pivot_used)
          return p.invalid("invalid uphill root price");
        if (row.total >= base || row.marks[1] == none) continue;
        size_t a{}, b{}, c{};
        if (!position(row.marks[0], a) || !position(row.marks[1], b)) return false;
        if (a >= b) return p.invalid("unsorted uphill pair");
        auto key = pair_id(a,b);
        if (row.marks[2] != none) {
          if (!position(row.marks[2], c)) return false;
          if (b >= c || p.cap.force_degree != 3) return p.invalid("invalid uphill triple");
          key = pairs(n) + triple_id(a,b,c);
        }
        auto& current = exact[key];
        if (current == none || row.total < p.rows[current].total ||
            (row.total == p.rows[current].total && id < current)) current = id;
      }
    }
    size_t r{};
    for (size_t a = 0; a < n; ++a) {
      for (size_t b = a+1; b < n; ++b) {
        if (!work.take()) return false;
        const auto& q = p.relations[r++];
        const auto key = pair_id(a,b), id = exact[key];
        auto cost = q.ca < q.cb ? q.ca : q.cb;
        if (id != none && p.rows[id].total < cost) cost = p.rows[id].total;
        if (q.a != p.rights[a].mark || q.b != p.rights[b].mark ||
            q.ca != p.rights[a].single || q.cb != p.rights[b].single || q.cab != cost)
          return p.invalid("inconsistent uphill subset prices");
        optional[key] = cost;
      }
    }
    return true;
  }

  bool record(axis& a, size_t col, uint64_t before, uint64_t id) noexcept {
    if (id == none || p.rows[id].total >= before) return true;
    const auto gain = before - p.rows[id].total;
    if (!checked_add(a.mass, gain, a.mass))
      return fail(err, errc::overflow, id, "uphill directed saving overflow");
    if (!work.take(3) || !cells.push({id, gain, uint16_t(col)}, err)) return false;
    if (col < n) ++stats.pairs;
    else ++stats.triples;
    if (!columns[col].active) { columns[col].active = true; ++stats.contexts; }
    ++a.span.count;
    return true;
  }

  bool probe() noexcept {
    if (!p.cap.forced || !cap.debit || !cap.trials || cap.trials > 8 ||
        p.cap.force_degree < 2 || p.cap.force_degree > 3 || base == none || base > p.source.total ||
        n > 128 || p.relations.size() != pairs(n) || p.allow.size() != p.stats.marks)
      return p.invalid("invalid uphill panel or limits");
    if (!work.take(128+n)) return false;
    for (size_t i = 0; i < n; ++i) {
      const auto& a = p.rights[i];
      if (a.mark >= p.allow.size() || p.allow[a.mark] != 1 || (i && p.rights[i-1].mark >= a.mark) ||
          a.single != (a.cost < base ? a.cost : base)) return p.invalid("invalid uphill contact");
      stats.eligible += eligible(a);
    }
    if (!stats.eligible || n < 2) return true;
    if (!collect() || !work.take(2*n+pairs(n)) || !columns.resize(n+pairs(n),err) ||
        !axes.resize(n,err)) return false;
    for (size_t a = 0; a < n; ++a) {
      if (!eligible(p.rights[a])) continue;
      auto& row = axes[a];
      row.span.begin = cells.size();
      if (!work.take(n)) return false;
      for (size_t b = 0; b < n; ++b)
        if (a != b && !record(row, b, p.rights[b].single, exact[pair_id(a,b)])) return false;
      // C(a)=B. A minimal partner pair {b,c} requires C(a,b)=C(b)
      // and C(a,c)=C(c). Beating C(b,c) now beats every proper subset.
      if (p.cap.force_degree == 3) {
        for (size_t c = 1; c < n; ++c) {
          if (!work.take(1+c)) return false;
          if (a == c || optional[pair_id(a,c)] != p.rights[c].single) continue;
          for (size_t b = 0; b < c; ++b) {
            if (a == b || optional[pair_id(a,b)] != p.rights[b].single) continue;
            const auto key = pair_id(b,c);
            if (!record(row, n+key, optional[key], exact[pairs(n)+triple_id(a,b,c)])) return false;
          }
        }
      }
      stats.active += row.span.count != 0;
    }
    return work.take(0);
  }

  // Independent row permutations over active columns of the same arity.
  // This changes nominations only. Coverage and emission use original cells.
  bool shuffle() noexcept {
    buffer<uint16_t> active{p.memory,true}, permuted{p.memory,true}, index{p.memory,true};
    if (!work.take(2*columns.size()+stats.contexts) || !index.resize(columns.size(),err) ||
        !permuted.resize(stats.contexts,err)) return false;
    size_t split{};
    for (size_t i = 0; i < columns.size(); ++i) if (columns[i].active) {
      index[i] = uint16_t(active.size());
      if (!active.push(uint16_t(i),err)) return false;
      split += i < n;
    }
    for (size_t i = 0; i < n; ++i) {
      const auto s = axes[i].span;
      if (!s.count) continue;
      if (!work.take(2*active.size()+s.count)) return false;
      for (size_t j = 0; j < active.size(); ++j) permuted[j] = active[j];
      auto seed = p.cap.seed ^ p.rights[i].mark;
      const auto randomize = [&](size_t begin, size_t end) {
        while (end > begin+1) {
          const auto j = begin + random_word(seed)%(end-begin);
          --end;
          ogi::swap(permuted[j], permuted[end]);
        }
      };
      randomize(0,split);
      randomize(split,active.size());
      for (size_t j = s.begin; j < s.begin+s.count; ++j)
        cells[j].shuffled = permuted[index[cells[j].column]];
    }
    return true;
  }

  bool duplicate(const axis& a, bool& same) noexcept {
    for (size_t i = 0; i < stats.count; ++i) {
      const auto& b = axes[pivots[i]];
      if (a.mass != b.mass || a.span.count != b.span.count) continue;
      if (!work.take(a.span.count)) return false;
      same = true;
      for (size_t j = 0; j < a.span.count; ++j) {
        const auto& x = cells[a.span.begin+j];
        const auto& y = cells[b.span.begin+j];
        if (x.column != y.column || x.gain != y.gain) { same = false; break; }
      }
      if (same) break;
    }
    return true;
  }

  // Sparse row inner product. The price arithmetic is separate from this
  // advisory ranking. A checked overflow switches the remaining picks to
  // greedy coverage without discarding already selected anchors.
  bool dot(row_span a, row_span b, wide& value) noexcept {
    if (!work.take(a.count+b.count)) return false;
    value = 0;
    size_t i{}, j{};
    while (i < a.count && j < b.count) {
      const auto& x = cells[a.begin+i];
      const auto& y = cells[b.begin+j];
      if (x.column == y.column) {
        wide product{};
        if (__builtin_mul_overflow(wide{x.gain}, wide{y.gain}, &product) ||
            __builtin_add_overflow(value,product,&value)) { stats.fallback = true; break; }
      }
      i += x.column <= y.column;
      j += y.column <= x.column;
    }
    return true;
  }

  // At step k the diagonal is the squared residual times the same
  // positive Gram determinant for every remaining candidate. Only the
  // already selected cross columns are needed, at most eight.
  bool project(size_t k) noexcept {
    auto& pivot = axes[pivots[k]];
    for (auto& a : axes) {
      if (a.used || !a.mass) continue;
      if (!work.take(k+1) || !dot(a.span,pivot.span,a.cross[k])) return false;
      if (stats.fallback) break;
      wide previous = 1;
      for (size_t j = 0; j < k; ++j) {
        const auto diagonal = axes[pivots[j]].diagonal;
        if (!reduce(a.cross[k],diagonal,a.cross[j],pivot.cross[j],previous)) {
          stats.fallback = true;
          return true;
        }
        previous = diagonal;
      }
      if (!reduce(a.diagonal,pivot.diagonal,a.cross[k],a.cross[k],previous) || a.diagonal < 0) {
        stats.fallback = true;
        break;
      }
    }
    return true;
  }

  bool better(const cell& candidate, uint64_t anchor) const noexcept {
    if (winner.row == none) return true;
    const auto& a = p.rows[candidate.row];
    const auto& b = p.rows[winner.row];
    if (a.total != b.total) return a.total < b.total;
    if ((a.marks[2] == none) != (b.marks[2] == none)) return a.marks[2] == none;
    for (size_t j = 0; j < 3; ++j)
      if (a.marks[j] != b.marks[j]) return a.marks[j] < b.marks[j];
    if (anchor != winner.anchor) return anchor < winner.anchor;
    return candidate.row < winner.row;
  }

  bool consider(const cell& c, const right& anchor) noexcept {
    if (!better(c,anchor.mark)) return false;
    winner.row = c.row;
    winner.anchor = anchor.mark;
    winner.debit = anchor.cost-base;
    winner.cost = p.rows[c.row].total;
    winner.gain = c.gain;
    for (size_t i = 0; i < 3; ++i) winner.marks[i] = p.rows[c.row].marks[i];
    return true;
  }

  // Choose the context before shortlisting, using *all* eligible voters.
  // Only strict singleton savings at this hub enter the conditional slate.
  bool common_partner(size_t& hub) noexcept {
    if (!work.take(16+n+n*n)) return false;
    if (p.cap.force_degree < 3) return true;
    wide best{};
    for (size_t h = 0; h < n; ++h) {
      size_t votes{};
      wide sum{};
      const auto before = p.rights[h].single;
      for (size_t i = 0; i < n; ++i) {
        if (i == h || !eligible(p.rights[i])) continue;
        const auto cost = optional[pair_id(h,i)];
        if (cost >= before) continue;
        ++votes;
        sum += before-cost;
      }
      if (votes < 2 || votes < stats.conditional_votes ||
          (votes == stats.conditional_votes && sum <= best)) continue;
      hub = h;
      best = sum;
      stats.conditional_hub = p.rights[h].mark;
      stats.conditional_votes = votes;
    }
    return true;
  }

  // Recover C(h,i,j) from the three optional pairs and the exact joint
  // reply. A missing exact reply below B cannot lower any optional price.
  // The second increment is exact. The third is a pairwise prediction,
  // with no claim on the unpriced four-contact interaction.
  wide conditional_gain(size_t h, size_t i) const noexcept {
    if (h == i) return 0;
    const auto before = p.rights[h].single, hi = optional[pair_id(h,i)];
    if (hi >= before) return 0;
    wide gain = before-hi;
    for (size_t k = 0; k < stats.count; ++k) {
      const auto j = pivots[k];
      const auto hj = optional[pair_id(h,j)], ij = optional[pair_id(i,j)];
      const auto id = exact[pairs(n) + (i < j ? triple_id(h,i,j) : triple_id(h,j,i))];
      auto joint = hi < hj ? hi : hj;
      if (ij < joint) joint = ij;
      if (id != none && p.rows[id].total < joint) joint = p.rows[id].total;
      gain -= wide{joint} - hi - hj + before;
    }
    return gain;
  }

  bool rank() noexcept {
    if (!stats.active) return true;
    if (cap.order == uphill_order::shuffle && !shuffle()) return false;
    if (cap.order == uphill_order::residual) {
      for (auto& a : axes) {
        if (a.mass && !dot(a.span,a.span,a.diagonal)) return false;
        if (stats.fallback) break;
      }
    }
    // The full chart is already priced. This control emits its best joint
    // without imposing a shortlist or charging for unused extra trials.
    auto policy = cap.order;
    size_t hub = n;
    if (policy == uphill_order::conditional) {
      if (!common_partner(hub)) return false;
      if (hub == n) { stats.fallback = true; policy = uphill_order::best; }
    }
    const auto limit = policy == uphill_order::best ? 1 :
                       policy == uphill_order::conditional && cap.trials > 3 ? 3 : cap.trials;
    for (size_t k = 0; k < limit; ++k) {
      if (!work.take(n*(1+k))) return false;
      const auto order = stats.fallback && policy == uphill_order::residual ? uphill_order::greedy : policy;
      size_t pick = n;
      wide best{};
      for (size_t i = 0; i < n; ++i) {
        const auto& a = axes[i];
        if (a.used || !a.mass) continue;
        if (order == uphill_order::best) {
          if (!work.take(4*a.span.count)) return false;
          for (size_t j = a.span.begin; j < a.span.begin+a.span.count; ++j)
            if (consider(cells[j],p.rights[i])) pick = i;
          continue;
        }
        wide score = a.mass;
        if (order == uphill_order::conditional) {
          if (!work.take(1+4*k)) return false;
          score = conditional_gain(hub,i);
        } else if (order == uphill_order::dedup) {
          bool same{};
          if (!duplicate(a,same)) return false;
          if (same) continue;
        } else if (order == uphill_order::residual) score = a.diagonal;
        else if (order == uphill_order::greedy || order == uphill_order::shuffle) {
          if (!work.take(a.span.count)) return false;
          score = 0;
          for (size_t j = a.span.begin; j < a.span.begin+a.span.count; ++j) {
            const auto& c = cells[j];
            score += order == uphill_order::shuffle ? !columns[c.shuffled].proxy : !columns[c.column].seen;
          }
        }
        if (score > best) { best = score; pick = i; }
      }
      if (pick == n) break;
      const auto& anchor = p.rights[pick];
      auto& a = axes[pick];
      if (!work.take(4*a.span.count)) return false;
      if (order == uphill_order::conditional) {
        if (best > none) return fail(err,errc::overflow,anchor.mark,"conditional gain overflow");
        stats.predicted[k] = uint64_t(best);
      }
      a.used = true;
      pivots[k] = pick;
      stats.anchors[k] = anchor.mark;
      stats.masses[k] = a.mass;
      ++stats.count;
      for (size_t j = a.span.begin; j < a.span.begin+a.span.count; ++j) {
        const auto& c = cells[j];
        if (!columns[c.column].seen) { columns[c.column].seen = true; ++stats.covered; }
        if (order == uphill_order::shuffle) columns[c.shuffled].proxy = true;
        if (order != uphill_order::best) consider(c,anchor);
      }
      if (order == uphill_order::residual && k+1 < cap.trials && !project(k)) return false;
    }
    return work.take(0);
  }

  bool run(buffer<layout_node>& layouts, buffer<uint64_t>& links) noexcept {
    stats = {};
    stats.order = cap.order;
    stats.closure.enabled = cap.close;
    if (cap.close) stats.closure.stop = "no_bundle";
    auto start = work.spent;
    const auto step = [&](bool ok, uint64_t& used) {
      used = work.spent-start;
      start = work.spent;
      return ok && work.take(0);
    };
    if (!step(probe(),stats.probe_work) || !step(rank(),stats.rank_work)) return false;
    if (winner.row == none) {
      p.stats.stop = stats.eligible ? "no_joint_gain" : "no_uphill_anchor";
      return true;
    }
    if (!step(uphill_layout(p,winner,layouts,links),stats.layout_work)) return false;
    stats.anchor = winner.anchor;
    stats.debit = winner.debit;
    stats.row = winner.row;
    stats.cost = winner.cost;
    stats.gain = winner.gain;
    for (size_t j = 0; j < 3; ++j) stats.marks[j] = winner.marks[j];
    stats.selected = true;
    return true;
  }
};

// Each selected anchor has a flat optional singleton. Thus the positive
// singleton columns in its directed row are exactly C(b) > C(a,b).
// Use the checked lexicographic relation table after releasing the sparse
// ranking workspace. A shuffled ordering never changes the measured cells.
bool choose_hub(problem& p, uphill_closure& c) noexcept {
  const auto& s = p.stats.uphill;
  const auto n = p.rights.size();
  if (!p.work.take(32+2*n*s.count)) return false;
  size_t position[8]{};
  for (size_t j = 0; j < s.count; ++j) {
    size_t i{};
    while (i < n && p.rights[i].mark != s.anchors[j]) ++i;
    if (i == n) return p.invalid("unknown uphill closure anchor");
    position[j] = i;
  }
  wide best{};
  for (size_t b = 0; b < n; ++b) {
    // Recheck the nominated hub. Switching contexts after selecting the
    // voters would invalidate the conditional redundancy calculation.
    if (s.conditional_hub != none && p.rights[b].mark != s.conditional_hub) continue;
    wide sum{};
    size_t votes{};
    uint64_t anchors[3]{none,none,none};
    for (size_t k = 0; k < s.count; ++k) {
      const auto a = position[k];
      if (a == b) continue;
      const auto i = a < b ? a : b, j = a < b ? b : a;
      const auto& pair = p.relations[pairs(n) - pairs(n-i) + (j-i-1)];
      const auto before = p.rights[b].single;
      if (pair.cab >= before) continue;
      sum += before - pair.cab;
      if (votes < 3) anchors[votes] = s.anchors[k];
      ++votes;
    }
    if (votes < 2 || votes < c.votes || (votes == c.votes && sum <= best)) continue;
    c.hub = p.rights[b].mark;
    c.votes = votes;
    best = sum;
    for (size_t j = 0; j < 3; ++j) c.anchors[j] = anchors[j];
  }
  return true;
}

bool try_closure(problem& p, uphill_closure& c, buffer<layout_node>& layouts,
                 buffer<uint64_t>& links) noexcept {
  if (!choose_hub(p,c)) return false;
  if (c.hub == none) { c.stop = "no_common_partner"; return true; }
  closure_scope guard{p};
  expansion_stats local{};
  expansion x{p,local};
  x.degree = c.votes < 3 || p.cap.contacts == 3 ? 2 : 3;
  if (x.degree == 2) c.anchors[2] = none;
  x.stats.pivot = c.hub;
  if (!p.work.take(p.stats.marks) || !x.enabled.resize(p.stats.marks,p.err)) return false;
  x.enabled[c.hub] = 1;
  for (size_t i = 0; i < x.degree; ++i) x.enabled[c.anchors[i]] = 1;
  c.attempted = true;
  const bool priced = closure_chart(p,x);
  c.index_work = local.index_work;
  c.chart_work = local.chart_work;
  c.products = local.products;
  c.rows = local.rows;
  c.width = local.width;
  if (!priced) return false;
  const auto start = p.work.spent;
  const bool valid = uphill_closure_layout(p,x,c,layouts,links);
  c.layout_work = p.work.spent-start;
  return valid;
}

// Leave space for the retained trace, layout materialization and the
// publisher's three-pass Fitch allowance. A new named tree has at most
// 2L nodes including UA, and each nonreference tip site changed somewhere
// on the literal. Alias checks and raw tip copies visit the same terminals.
bool close_bundle(problem& p, buffer<layout_node>& layouts, buffer<uint64_t>& links) noexcept {
  auto& c = p.stats.uphill.closure;
  if (p.stats.uphill.count < 2 || p.cap.contacts < 3) {
    c.stop = "no_common_partner";
    return true;
  }
  const auto& source = p.source;
  const auto leaves = p.leaves.size();
  c.reserve = 128 + 64*p.rights.size() + 5*p.relations.size() + p.stats.seed_count +
              source.order.size() + 16*leaves + 2*source.tip_cells + source.named_observations +
              source.input->strings.size() + source.total + 6*leaves*source.original_costs.size();
  auto& work = p.work;
  if (!work.take(0)) return false;
  if (c.reserve >= work.limit-work.spent) { c.stop = "publication_reserve"; return true; }
  const auto start = work.spent, limit = work.limit, deadline = work.deadline;
  work.limit -= c.reserve;
  if (deadline) {
    const auto now = clock_ns();
    if (now < deadline) work.deadline = now + (deadline-now)/2;
  }
  const bool ok = try_closure(p,c,layouts,links);
  c.work = work.spent-start;
  work.limit = limit;
  work.deadline = deadline;
  if (!ok) {
    if (p.err.code != errc::resource_limit) return false;
    c.stop = work.stop ? work.stop : "resource_cap";
    work.stop = nullptr;
    p.err = {};
  }
  // Cancellation and an expired global deadline remain fatal to publication.
  return work.take(0);
}
} // namespace

bool uphill(problem& p, buffer<plateau_detail::layout_node>& layouts, buffer<uint64_t>& links) noexcept {
  if (!solver{p}.run(layouts,links)) return false;
  return !p.cap.uphill.close || !p.stats.uphill.selected || close_bundle(p,layouts,links);
}

const char* uphill_name(uphill_order order) noexcept {
  switch (order) {
    case uphill_order::sum: return "sum";
    case uphill_order::dedup: return "dedup";
    case uphill_order::greedy: return "greedy";
    case uphill_order::residual: return "residual";
    case uphill_order::shuffle: return "shuffle";
    case uphill_order::best: return "best";
    case uphill_order::conditional: return "conditional";
  }
  return "unknown";
}

void uphill_fields(ogi::io::json_writer& j, const uphill_stats& s) noexcept {
  j.field("order",uphill_name(s.order)).field("eligible",s.eligible).field("active",s.active)
    .field("pairs",s.pairs).field("triples",s.triples).field("contexts",s.contexts).field("covered",s.covered)
    .field("probe_work",s.probe_work).field("rank_work",s.rank_work).field("layout_work",s.layout_work)
    .field("fallback",s.fallback).field("selected",s.selected);
  j.key("anchors").array();
  for (size_t i = 0; i < s.count; ++i) j.number(s.anchors[i]);
  j.end().key("masses").array();
  for (size_t i = 0; i < s.count; ++i) j.number(s.masses[i]);
  j.end().key("marks").array();
  for (const auto m : s.marks) if (m != none) j.number(m);
  j.end();
  const auto emit = [&](const char* key, uint64_t value) {
    j.key(key);
    if (value == none) j.null();
    else j.number(value);
  };
  emit("anchor",s.anchor);
  emit("debit",s.debit);
  emit("row",s.row);
  emit("cost",s.cost);
  emit("gain",s.gain);
  if (s.order == uphill_order::conditional) {
    emit("conditional_hub",s.conditional_hub);
    j.field("conditional_votes",s.conditional_votes).key("predicted").array();
    for (auto value : s.predicted) if (value) j.number(value);
    j.end();
  }
  const auto& c = s.closure;
  if (!c.enabled) return;
  j.key("closure").object().field("stop",c.stop).field("attempted",c.attempted)
    .field("complete",c.complete).field("selected",c.selected).field("votes",c.votes)
    .field("savings",c.savings).field("reserve",c.reserve).field("work",c.work)
    .field("index_work",c.index_work).field("chart_work",c.chart_work).field("layout_work",c.layout_work)
    .field("products",c.products).field("rows",c.rows).field("width",c.width);
  emit("hub",c.hub);
  emit("row",c.row);
  emit("total",c.total);
  emit("ua",c.ua);
  j.key("anchors").array();
  for (auto a : c.anchors) if (a != none) j.number(a);
  j.end().key("marks").array();
  for (auto m : c.marks) if (m != none) j.number(m);
  j.end().end();
}
} // namespace matsen::larch3::root_detail
