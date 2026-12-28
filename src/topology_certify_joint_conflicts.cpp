#include "topology_certify_conflicts.hpp"
#include "topology_certify_shape_prices.hpp"

#include <ogi/fallible_sort_u64.hpp>

namespace matsen::larch3::topology_receipt_detail {
namespace {

constexpr double limit = 1 - 1e-7;

// State vertices of each character occupy one nibble. A proper chordal
// completion admits an elimination order in which no fill edge joins two
// states of the same character. A simplicial vertex needs no fill and can
// always be taken first. The recursion depth is at most 16.
struct intersection {
  unsigned adjacent[16]{}, active{};

  void link(unsigned a, unsigned b) noexcept {
    adjacent[a] |= 1u << b;
    adjacent[b] |= 1u << a;
    active |= (1u << a) | (1u << b);
  }

  bool compatible(topology_bound_meter& work, bool& found) const noexcept {
    if (!active) { found = true; return true; }
    unsigned candidates = 0;
    for (auto rest = active; rest; rest &= rest - 1) {
      if (!work.take()) return false;
      const auto i = __builtin_ctz(rest);
      const auto n = adjacent[i] & active;
      if ((n & (n >> 1) & 0x7777) || (n & (n >> 2) & 0x3333) || (n & (n >> 3) & 0x1111)) continue;
      bool clique = true;
      for (auto bits = n; bits; bits &= bits - 1) {
        const auto j = __builtin_ctz(bits);
        if (n & ~(adjacent[j] | (1u << j))) { clique = false; break; }
      }
      if (!clique) { candidates |= 1u << i; continue; }
      auto next = *this;
      next.active ^= 1u << i;
      return next.compatible(work, found);
    }
    for (; candidates; candidates &= candidates - 1) {
      if (!work.take(16)) return false;
      const auto i = __builtin_ctz(candidates);
      auto next = *this;
      next.active ^= 1u << i;
      const auto neighbors = adjacent[i] & active;
      for (auto bits = neighbors; bits; bits &= bits - 1) {
        const auto j = __builtin_ctz(bits);
        next.adjacent[j] |= neighbors & ~(1u << j);
      }
      if (!next.compatible(work, found)) return false;
      if (found) return true;
    }
    found = false;
    return true;
  }
};

struct character {
  uint64_t site{}, signature{};
  unsigned states{};
  double price{};
};

// A forest on at most eight states has at most seven edges. Its internal
// edges connect nonsingleton neighborhoods on both sides. Prioritize pairs
// with several such edges on large alignments.
struct pair_graph {
  uint16_t cells{};
  int8_t internal{};
  bool tested{};

  void build(unsigned edges) noexcept {
    tested = true;
    cells = uint16_t(edges);
    unsigned labels[]{0,1,2,3,4,5,6,7};
    for (auto bits = edges; bits; bits &= bits-1) {
      const auto i = __builtin_ctz(bits);
      const auto a = labels[i/4], b = labels[4+i%4];
      if (a == b) { cells = 0; return; }
      for (auto& c : labels) if (c == b) c = a;
      if (__builtin_popcount(edges & (15u << (i & ~3))) > 1 &&
          __builtin_popcount(edges & (0x1111u << (i%4))) > 1) ++internal;
    }
  }
};

struct search {
  topology_bound_input input;
  const double* prices;
  size_t cap;
  uint64_t pass;
  memory_budget& memory;
  topology_bound_meter& work;
  wide_recipe& batch;
  joint_conflict_report& report;
  error& err;
  buffer<character> candidates{memory,true};
  buffer<uint64_t> order{memory,true};
  buffer<pair_graph> pairs{memory,true};
  size_t multi{};

  const character& site(size_t i) const noexcept { return candidates[order[i]]; }

  bool select() noexcept {
    const auto valid = [](unsigned a) noexcept { return a && a <= 8 && !(a & (a-1)); };
    for (size_t s = 0; s < input.sites; ++s) {
      if (!work.take()) return false;
      const auto& c = input.columns[s];
      if (!__builtin_isfinite(prices[s]) || !valid(c.reference_mask) || c.size > input.leaves ||
          (c.size && !c.deviations))
        return fail(err,errc::malformed,s,"invalid joint conflict input");
      if (c.size < 2 || prices[s] >= limit) continue;
      unsigned states = c.reference_mask, repeated = input.leaves > c.size ? c.reference_mask : 0;
      uint64_t signature = 0;
      if (!work.take(c.size)) return false;
      for (size_t i = 0; i < c.size; ++i) {
        const auto [rank, mask] = c.deviations[i];
        if (!valid(mask) || mask == c.reference_mask || rank >= input.leaves ||
            (i && c.deviations[i-1].leaf >= rank))
          return fail(err,errc::malformed,s,"invalid joint conflict observation");
        repeated |= states & mask;
        states |= mask;
        signature |= uint64_t{1} << (rank % 64);
      }
      if (__builtin_popcount(repeated) < 2) continue;
      const auto count = unsigned(__builtin_popcount(states));
      if (count > 2) ++multi;
      if ((candidates.size() == candidates.capacity() && !work.take(candidates.size())) ||
          !candidates.push({s+1,signature,count,prices[s] > 0 ? prices[s] : 0},err)) return false;
    }
    if (multi < 2 || candidates.size() < 3) return true;
    if (!work.take(candidates.size()) || !order.resize(candidates.size(),err)) return false;
    for (size_t i = 0; i < order.size(); ++i) order[i] = i;
    const auto compare = [](void* raw, uint64_t i, uint64_t j, int& cmp) noexcept {
      auto& self = *static_cast<search*>(raw);
      if (!self.work.take()) return false;
      const auto& a = self.candidates[i];
      const auto& b = self.candidates[j];
      if ((a.states > 2) != (b.states > 2)) cmp = a.states > 2 ? -1 : 1;
      else if (a.price != b.price) cmp = a.price < b.price ? -1 : 1;
      else {
        const auto x = (a.site + self.pass) * 0x9e3779b97f4a7c15ULL;
        const auto y = (b.site + self.pass) * 0x9e3779b97f4a7c15ULL;
        cmp = x < y ? -1 : int(x != y);
      }
      return true;
    };
    const auto charge = [](void* raw, ogi::u64_sort_swap_kind) noexcept {
      return static_cast<topology_bound_meter*>(raw)->take();
    };
    if (!ogi::controlled_fallible_sort_u64(order.data(),order.size(),compare,this,{&work,charge})) return false;
    const auto m = multi < 1024 ? multi : 1024;
    const auto binary = order.size() - multi;
    const auto n = m + (binary < 3072 ? binary : 3072);
    if (!work.take(n)) return false;
    for (size_t i = m; i < n; ++i) order[i] = order[multi + i - m];
    multi = m;
    return order.resize(n,err) && work.take(n*m) && pairs.resize(n*m,err);
  }

  // At least one character is multistate. Only ranks present in one of
  // the two sparse columns need visiting. The UA provides the reference cell.
  const pair_graph* pair(size_t i, size_t j) noexcept {
    if (!work.take()) return nullptr;
    if (i > j) { const auto h = i; i = j; j = h; }
    auto& p = pairs[i*order.size()+j];
    if (p.tested) return &p;
    const auto& a = input.columns[site(i).site-1];
    const auto& b = input.columns[site(j).site-1];
    ++report.pairs;
    if (!work.take(16)) return nullptr;
    const auto cell = [](unsigned x, unsigned y) noexcept {
      return 1u << (4*__builtin_ctz(x)+__builtin_ctz(y));
    };
    unsigned cells = cell(a.reference_mask,b.reference_mask);
    size_t u = 0, v = 0;
    while (u < a.size || v < b.size) {
      if (!work.take()) return nullptr;
      const auto x = u < a.size ? a.deviations[u].leaf : UINT64_MAX;
      const auto y = v < b.size ? b.deviations[v].leaf : UINT64_MAX;
      cells |= cell(x <= y ? a.deviations[u++].mask : a.reference_mask,
                    y <= x ? b.deviations[v++].mask : b.reference_mask);
    }
    p.build(cells);
    return &p;
  }

  bool compatible(const size_t* ids, unsigned n, bool& yes) noexcept {
    intersection graph{};
    for (unsigned j = 1; j < n; ++j) for (unsigned i = 0; i < j; ++i) {
      const auto* p = pair(ids[i],ids[j]);
      if (!p || !work.take(8)) return false;
      if (!p->cells) { yes = false; return true; }
      for (unsigned bits = p->cells; bits; bits &= bits-1) {
        const auto cell = __builtin_ctz(bits);
        const auto a = unsigned(cell/4), b = unsigned(cell%4);
        graph.link(4*i + (ids[i] < ids[j] ? a : b), 4*j + (ids[i] < ids[j] ? b : a));
      }
    }
    return graph.compatible(work,yes);
  }

  // Keep the first named observation of every new pair cell. At most
  // 6 * (7-1) ranks survive, since the UA already covers one cell per pair.
  // Delete redundant ranks before pricing the small shared shape.
  bool witness(const size_t* ids, unsigned width) noexcept {
    ++report.incompatible;
    uint64_t sites[4]{};
    bool mixed = false;
    for (unsigned i = 0; i < width; ++i) {
      mixed |= site(ids[i]).states == 2;
      unsigned k = i;
      while (k && sites[k-1] > site(ids[i]).site) { sites[k] = sites[k-1]; --k; }
      sites[k] = site(ids[i]).site;
    }
    struct observation { uint64_t rank; unsigned state[4]; };
    observation kept[37]{};
    unsigned covered[4][4]{};
    size_t cursor[4]{}, count = 0;
    for (;;) {
      if (!work.take(4*width)) return false;
      observation row{UINT64_MAX,{}};
      if (count) {
        for (unsigned j = 0; j < width; ++j) {
          const auto& c = input.columns[sites[j]-1];
          if (cursor[j] < c.size && c.deviations[cursor[j]].leaf < row.rank)
            row.rank = c.deviations[cursor[j]].leaf;
        }
        if (row.rank == UINT64_MAX) break;
      }
      bool fresh = false;
      for (unsigned j = 0; j < width; ++j) {
        const auto& c = input.columns[sites[j]-1];
        const auto m = cursor[j] < c.size && c.deviations[cursor[j]].leaf == row.rank ?
            c.deviations[cursor[j]++].mask : c.reference_mask;
        row.state[j] = unsigned(__builtin_ctz(unsigned(m)));
        for (unsigned i = 0; i < j; ++i) {
          const auto cell = 1u << (4*row.state[i]+row.state[j]);
          fresh |= !(covered[i][j] & cell);
          covered[i][j] |= cell;
        }
      }
      if (!fresh) continue;
      if (count == 37) return fail(err,errc::invalid_graph,count,"joint conflict forest bound exceeded");
      kept[count++] = row;
    }
    for (size_t omit = count-1; omit && count > 5; --omit) {
      if (!work.take(count*8)) return false;
      intersection g{};
      for (size_t k = 0; k < count; ++k) if (k != omit)
        for (unsigned j = 1; j < width; ++j) for (unsigned i = 0; i < j; ++i)
          g.link(4*i+kept[k].state[i],4*j+kept[k].state[j]);
      bool yes{};
      if (!g.compatible(work,yes)) return false;
      if (!yes) {
        for (size_t k = omit+1; k < count; ++k) kept[k-1] = kept[k];
        --count;
      }
    }
    const auto n = count - 1;
    if (!shape_count(n)) return true;
    uint64_t tips[7]{};
    for (size_t i = 0; i < n; ++i) tips[i] = kept[i+1].rank;
    buffer<uint8_t> costs{memory,true};
    if (!shape_site_prices(input,tips,n,sites,width,memory,work,costs,err)) return false;
    const auto trees = shape_count(n);
    if (!work.take(width*trees)) return false;
    for (size_t t = 0; t < trees; ++t) {
      unsigned extra = 0;
      for (unsigned i = 0; i < width; ++i) extra += costs[i*trees+t];
      if (!extra) return true;
    }
    const auto first = batch.labels.size();
    if (!work.take(n+width+1)) return false;
    for (size_t i = 0; i < n; ++i) if (!batch.labels.push({0,tips[i]},err)) return false;
    for (unsigned i = 0; i < width; ++i) if (!batch.labels.push({sites[i],1},err)) return false;
    if (!batch.primitives.push({hybrid_kind::shape,n,first,n+width},err)) return false;
    ++report.offered;
    report.mixed += mixed;
    return true;
  }

  bool triples() noexcept {
    const auto n = order.size();
    // Try all eligible triples on small menus. Larger menus prioritize the
    // internal edge patterns of the minimal three-character obstructions.
    // These are search filters only, never conditions for a proof.
    const auto minimum = n <= 64 ? 0 : 3;
    for (size_t i = 0; i < multi; ++i) for (size_t j = i+1; j < multi; ++j) {
      if (!work.take()) return false;
      const auto partial = site(i).price + site(j).price;
      if (partial >= limit || (minimum && !(site(i).signature & site(j).signature))) continue;
      const auto* ab = pair(i,j);
      if (!ab) return false;
      if (!ab->cells || ab->internal < minimum) continue;
      for (size_t k = 0; k < n; ++k) {
        if (!work.take()) return false;
        if (k == i || k == j || partial + site(k).price >= limit) continue;
        const auto* ac = pair(i,k);
        if (!ac) return false;
        if (!ac->cells || (k < j && ac->internal >= minimum)) continue;
        const auto* bc = pair(j,k);
        if (!bc) return false;
        if (!bc->cells || (k < i && bc->internal >= minimum) ||
            (minimum && ab->internal + ac->internal + bc->internal < 7)) continue;
        const size_t ids[]{i,j,k};
        bool yes{};
        ++report.triples;
        if (!compatible(ids,3,yes) || (!yes && !witness(ids,3))) return false;
        if (report.offered == cap) return true;
      }
    }
    return true;
  }

  bool quartets() noexcept {
    // Limit the quartic search to a small low-price panel. Check every
    // proper triple and only admit a new minimal four-character conflict.
    const auto n = multi < 24 ? multi : 24;
    for (size_t a = 0; a < n; ++a) for (size_t b = a+1; b < n; ++b)
      for (size_t c = b+1; c < n; ++c) for (size_t d = c+1; d < n; ++d) {
        if (!work.take()) return false;
        if ((site(a).states != 4 && site(b).states != 4 && site(c).states != 4 && site(d).states != 4) ||
            site(a).price + site(b).price + site(c).price + site(d).price >= limit) continue;
        const size_t ids[]{a,b,c,d};
        bool eligible = true;
        for (unsigned j = 1; j < 4 && eligible; ++j) for (unsigned i = 0; i < j; ++i) {
          const auto* p = pair(ids[i],ids[j]);
          if (!p) return false;
          if (!p->cells || (multi > 24 && p->internal < 2)) { eligible = false; break; }
        }
        for (unsigned k = 0; k < 4 && eligible; ++k) {
          const size_t sub[]{ids[(k+1)%4],ids[(k+2)%4],ids[(k+3)%4]};
          if (!compatible(sub,3,eligible)) return false;
        }
        if (!eligible) continue;
        ++report.quartets;
        bool yes{};
        if (!compatible(ids,4,yes) || (!yes && !witness(ids,4))) return false;
        if (report.offered == cap) return true;
      }
    return true;
  }

  bool run() noexcept {
    if (!select()) return false;
    return order.empty() || (triples() && (report.offered == cap || quartets()));
  }
};
} // namespace

bool discover_joint_conflicts(topology_bound_input input, const double* prices, size_t columns,
                              size_t cap, uint64_t pass, memory_budget& memory, topology_bound_meter& work,
                              wide_recipe& rows, joint_conflict_report& report, error& err) noexcept {
  report = {};
  if (!input.columns || !input.sites || input.leaves == UINT64_MAX || !prices || columns < input.sites)
    return fail(err,errc::malformed,columns,"invalid joint conflict request");
  wide_recipe batch{memory};
  joint_conflict_report stats{};
  search scan{input,prices,cap,pass,memory,work,batch,stats,err};
  if (input.leaves >= 4 && input.sites >= 3 && cap && !scan.run()) return false;
  rows = static_cast<wide_recipe&&>(batch);
  report = stats;
  return true;
}

} // namespace matsen::larch3::topology_receipt_detail
