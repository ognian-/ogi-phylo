#include "topology_certify_conflicts.hpp"

#include <ogi/fallible_sort_u64.hpp>

namespace matsen::larch3::topology_receipt_detail {
namespace {

constexpr double eps = 1e-7;

uint64_t mix(uint64_t a) noexcept {
  a = (a ^ (a >> 30)) * 0xbf58476d1ce4e5b9ull;
  a = (a ^ (a >> 27)) * 0x94d049bb133111ebull;
  return a ^ (a >> 31);
}

template <class T> void order_two(T& a, T& b) noexcept {
  if (a > b) {
    const auto t = a;
    a = b;
    b = t;
  }
}

struct vertex {
  uint64_t site{}, signature{};
  double price{}, slack{}, priority{};
  bool used{};
};

// Keys are sorted original sites. A zero third coordinate denotes an edge.
// The recipe is append-only, so only ordinal numbers survive a reallocation.
struct entry {
  uint64_t a{}, b{}, c{};
  size_t ordinal{};
};

struct edge {
  uint64_t a{}, b{}, ranks[4]{};
  size_t row{SIZE_MAX};
};

struct separator {
  topology_bound_input input;
  const double* prices;
  const hybrid_packing* packing;
  uint64_t cap, pass;
  memory_budget& memory;
  topology_bound_meter& work;
  wide_recipe& rows;
  conflict_report& report;
  error& err;

  buffer<vertex> vertices{memory, true};
  buffer<uint64_t> order{memory, true};
  buffer<entry> seen{memory, true};

  // Callers charge the new cells. A geometric growth can also copy
  // the existing prefix, including ingredients from an old receipt.
  template <class T> bool push(buffer<T>& dst, const T& v) noexcept {
    return (dst.size() < dst.capacity() || work.take(dst.size())) && dst.push(v, err);
  }

  bool scan() noexcept {
    const auto valid = [](unsigned m) noexcept { return m && m <= 8 && !(m & (m - 1)); };
    for (size_t s = 0; s < input.sites; ++s) {
      if (!work.take()) return false;
      const auto& col = input.columns[s];
      if (!__builtin_isfinite(prices[s]) || !valid(col.reference_mask) || col.size > input.leaves ||
          (col.size && !col.deviations))
        return fail(err, errc::malformed, s, "invalid conflict column or price");
      if (col.size < 2 || prices[s] >= 1 - eps) continue;
      uint64_t counts[9]{}, signature{};
      counts[col.reference_mask] = input.leaves - col.size + 1;
      unsigned repeated = counts[col.reference_mask] >= 2;
      for (size_t i = 0; i < col.size; ++i) {
        if (!work.take()) return false;
        const auto [tip, mask] = col.deviations[i];
        if (!valid(mask) || mask == col.reference_mask || tip >= input.leaves ||
            (i && col.deviations[i - 1].leaf >= tip))
          return fail(err, errc::malformed, s, "invalid conflict observation");
        if (++counts[mask] == 2) ++repeated;
        signature |= uint64_t{1} << (tip % 64);
      }
      if (repeated < 2) continue;
      const double slack = packing ? double(packing->prices[s]) / double(packing->denominator) : 0;
      if (!push(order, uint64_t(vertices.size())) ||
          !push(vertices, {s + 1, signature, prices[s] > 0 ? prices[s] : 0, slack}))
        return false;
    }
    return true;
  }

  entry* lookup(uint64_t a, uint64_t b, uint64_t c = 0) noexcept {
    size_t i = mix(mix(a) ^ mix(b + 1031) ^ c) % seen.size();
    while (work.take()) {
      auto& slot = seen[i];
      if (!slot.a || (slot.a == a && slot.b == b && slot.c == c)) return &slot;
      if (++i == seen.size()) i = 0;
    }
    return nullptr;
  }

  // Any checked four-tip, two-unit-site q row has debit one. A convex
  // tree for the first character costs at most one above the singleton
  // on the other character among five observations, including UA.
  bool existing(size_t row, uint64_t& a, uint64_t& b) const noexcept {
    if (row >= rows.primitives.size()) return false;
    const auto& p = rows.primitives[row];
    if (p.kind != hybrid_kind::shape || p.index != 4 || p.count != 6 || p.first > rows.labels.size() ||
        p.count > rows.labels.size() - p.first)
      return false;
    const auto* labels = rows.labels.data() + p.first + 4;
    a = labels[0].block;
    b = labels[1].block;
    return a && a < b && b <= input.sites && labels[0].tip == 1 && labels[1].tip == 1;
  }

  bool index() noexcept {
    uint64_t n{}, more{};
    // Two matching sweeps and four disjoint triangle sweeps insert
    // at most n + 4*(4n/3) slots for n active sites.
    uint64_t by_sites{};
    if (!checked_mul(cap, 5, more) || !checked_mul(vertices.size(), 7, by_sites) ||
        !checked_add(rows.primitives.size(), rows.cuts.size(), n) ||
        !checked_add(n, more < by_sites ? more : by_sites, n) || n > SIZE_MAX / 2)
      return fail(err, errc::overflow, cap, "conflict index overflows");
    if (!work.take(2 * n) || !seen.resize(2 * n, err)) return false;
    for (size_t i = 0; i < rows.primitives.size(); ++i) {
      if (!work.take()) return false;
      uint64_t a{}, b{};
      if (!existing(i, a, b)) continue;
      auto* slot = lookup(a, b);
      if (!slot) return false;
      if (!slot->a) *slot = {a, b, 0, i};
    }
    // A prior cut can permute its terms and use other rank witnesses.
    for (size_t i = 0; i < rows.cuts.size(); ++i) {
      if (!work.take()) return false;
      const auto& cut = rows.cuts[i];
      if (cut.divisor != 2 || cut.count != 3 || cut.first > rows.inputs.size() ||
          cut.count > rows.inputs.size() - cut.first)
        continue;
      uint64_t sites[6]{};
      size_t count{};
      for (size_t j = 0; j < 3; ++j) {
        if (!work.take()) return false;
        const auto& term = rows.inputs[cut.first + j];
        uint64_t a{}, b{};
        if (term.multiplier != 1 || !existing(term.row, a, b)) break;
        sites[count++] = a;
        sites[count++] = b;
      }
      if (count != 6) continue;
      if (!work.take(15)) return false;
      for (size_t j = 1; j < count; ++j)
        for (size_t k = j; k && sites[k - 1] > sites[k]; --k) order_two(sites[k - 1], sites[k]);
      if (sites[0] != sites[1] || sites[2] != sites[3] || sites[4] != sites[5] || sites[1] == sites[2] ||
          sites[3] == sites[4])
        continue;
      auto* slot = lookup(sites[0], sites[2], sites[4]);
      if (!slot) return false;
      *slot = {sites[0], sites[2], sites[4], i};
    }
    return true;
  }

  // Each deviation list is in named rank order. Unlisted ranks in both
  // sites supply only the reference cell, which UA already witnesses.
  bool crossing(const vertex& u, const vertex& v, edge& out) noexcept {
    out = {};
    ++report.probes;
    if (!work.take()) return false;
    if (!(u.signature & v.signature)) return true;
    auto a = u.site, b = v.site;
    order_two(a, b);
    auto* slot = lookup(a, b);
    if (!slot) return false;
    if (slot->a) {
      out = {a, b, {}, slot->ordinal};
      return true;
    }
    const auto& x = input.columns[a - 1];
    const auto& y = input.columns[b - 1];
    if (!work.take(32)) return false;
    unsigned support[4]{};
    uint64_t cell[4][4]{};
    support[__builtin_ctz(unsigned(x.reference_mask))] = y.reference_mask;
    size_t i{}, j{};
    while (i < x.size || j < y.size) {
      if (!work.take()) return false;
      const auto p = i < x.size ? x.deviations[i].leaf : UINT64_MAX;
      const auto q = j < y.size ? y.deviations[j].leaf : UINT64_MAX;
      const auto r = __builtin_ctz(unsigned(p <= q ? x.deviations[i++].mask : x.reference_mask));
      const auto c = __builtin_ctz(unsigned(q <= p ? y.deviations[j++].mask : y.reference_mask));
      if (!cell[r][c]) cell[r][c] = (p < q ? p : q) + 1;
      support[r] |= 1u << c;
    }
    for (unsigned r = 0; r < 3; ++r) {
      for (unsigned s = r + 1; s < 4; ++s) {
        auto both = support[r] & support[s];
        if (__builtin_popcount(both) < 2) continue;
        size_t used{};
        for (unsigned z = 0; z < 2; ++z) {
          const auto c = __builtin_ctz(both);
          both &= both - 1;
          if (cell[r][c]) out.ranks[used++] = cell[r][c] - 1;
          if (cell[s][c]) out.ranks[used++] = cell[s][c] - 1;
        }
        // When UA is essential, add a distinct fourth named rank. Any
        // fourth observation preserves the four-cell obstruction.
        if (used == 3) {
          uint64_t t{};
          while (t == out.ranks[0] || t == out.ranks[1] || t == out.ranks[2]) ++t;
          out.ranks[3] = t;
        }
        for (size_t k = 1; k < 4; ++k)
          for (size_t h = k; h && out.ranks[h - 1] > out.ranks[h]; --h)
            order_two(out.ranks[h - 1], out.ranks[h]);
        out.a = a;
        out.b = b;
        return true;
      }
    }
    return true;
  }

  bool append(edge& e) noexcept {
    if (e.row != SIZE_MAX) return true;
    auto* slot = lookup(e.a, e.b);
    if (!slot) return false;
    if (slot->a) {
      e.row = slot->ordinal;
      return true;
    }
    if (!work.take(7)) return false;
    const size_t first = rows.labels.size();
    for (auto r : e.ranks)
      if (!push(rows.labels, {0, r})) return false;
    e.row = rows.primitives.size();
    if (!push(rows.labels, {e.a, 1}) || !push(rows.labels, {e.b, 1}) ||
        !push(rows.primitives, {hybrid_kind::shape, 4, first, 6}))
      return false;
    *slot = {e.a, e.b, 0, e.row};
    ++report.pairs;
    return true;
  }

  bool triangle(vertex& u, vertex& v, vertex& w, edge& uv, edge& uw, edge& vw) noexcept {
    auto a = u.site, b = v.site, c = w.site;
    order_two(a, b);
    order_two(b, c);
    order_two(a, b);
    auto* slot = lookup(a, b, c);
    if (!slot) return false;
    if (slot->a) {
      ++report.duplicates;
      return true;
    }
    // Reserve the hash slot before inserting primitives that may collide.
    *slot = {a, b, c, rows.cuts.size()};
    if (!append(uv) || !append(uw) || !append(vw) || !work.take(4)) return false;
    const auto first = rows.inputs.size();
    auto i = uv.row, j = uw.row, k = vw.row;
    order_two(i, j);
    order_two(j, k);
    order_two(i, j);
    if (!push(rows.inputs, {i, 1}) || !push(rows.inputs, {j, 1}) || !push(rows.inputs, {k, 1}) ||
        !push(rows.cuts, {first, 3, 2}))
      return false;
    ++report.triangles;
    u.used = v.used = w.used = true;
    return true;
  }

  bool reorder(unsigned sweep) noexcept {
    const auto seed = mix(pass + 1) ^ mix(sweep + 17);
    const double jitter = sweep == 0 ? 0.1 : sweep == 1 ? 1.1 : sweep == 2 ? 0.01 : 0.7;
    for (auto& v : vertices) {
      if (!work.take()) return false;
      v.used = false;
      const double noise = double(mix(v.site ^ seed) >> 11) * 0x1p-53;
      v.priority = v.price + jitter * noise - (sweep % 2 ? 0 : v.slack);
    }
    const auto compare = [](void* raw, uint64_t i, uint64_t j, int& cmp) noexcept {
      auto& s = *static_cast<separator*>(raw);
      if (!s.work.take()) return false;
      const auto a = s.vertices[i].priority, b = s.vertices[j].priority;
      cmp = a != b ? (a < b ? -1 : 1) : (i < j ? -1 : int(i != j));
      return true;
    };
    const auto charge = [](void* raw, ogi::u64_sort_swap_kind) noexcept {
      return static_cast<topology_bound_meter*>(raw)->take();
    };
    return ogi::controlled_fallible_sort_u64(order.data(), order.size(), compare, this, {&work, charge});
  }

  bool run() noexcept {
    if (!scan()) return false;
    if (vertices.size() < 2) return true;
    if (!index()) return false;
    for (unsigned sweep = 0; sweep < 6; ++sweep) {
      const bool direct = sweep < 2;
      if ((direct && report.pairs == cap) || (!direct && report.triangles == cap)) continue;
      if (!reorder(sweep)) return false;
      for (size_t i = 0; i < order.size(); ++i) {
        if (!work.take()) return false;
        auto& u = vertices[order[i]];
        if (u.used) continue;
        size_t count{}, neighbors[24];
        edge links[24];
        for (size_t j = i + 1; j < order.size() && j - i <= 180 && !u.used; ++j) {
          if (!work.take()) return false;
          auto& v = vertices[order[j]];
          if (v.used || (direct && u.price + v.price >= 1 - eps)) continue;
          edge uv{};
          if (!crossing(u, v, uv)) return false;
          if (!uv.a) continue;
          if (direct) {
            if (uv.row != SIZE_MAX) {
              ++report.duplicates;
              continue;
            }
            if (!append(uv)) return false;
            u.used = v.used = true;
            break;
          }
          for (size_t k = 0; k < count && !u.used; ++k) {
            if (!work.take()) return false;
            auto& w = vertices[neighbors[k]];
            if (u.price + v.price + w.price >= 2 - eps) continue;
            edge vw{};
            if (!crossing(v, w, vw)) return false;
            if (vw.a && !triangle(u, v, w, uv, links[k], vw)) return false;
          }
          if (count == 24) break;
          neighbors[count] = order[j];
          links[count++] = uv;
        }
        if ((direct && report.pairs == cap) || (!direct && report.triangles == cap)) break;
      }
    }
    return true;
  }
};
} // namespace

bool discover_conflicts(topology_bound_input input, const double* prices, size_t columns, uint64_t cap,
                        uint64_t pass, memory_budget& memory, topology_bound_meter& work, wide_recipe& rows,
                        conflict_report& report, error& err, const hybrid_packing* packing) noexcept {
  report = {};
  if (!input.columns || !input.sites || input.leaves == UINT64_MAX || !prices || columns < input.sites ||
      (packing && (packing->prices.size() < input.sites || !packing->denominator)))
    return fail(err, errc::malformed, columns, "invalid conflict search request");
  if (input.leaves < 4 || !cap) return true;
  const auto p = rows.primitives.size(), q = rows.labels.size(), c = rows.cuts.size(), t = rows.inputs.size();
  conflict_report result{};
  separator search{input, prices, packing, cap, pass, memory, work, rows, result, err};
  if (!search.run()) {
    rows.primitives.resize(p, err);
    rows.labels.resize(q, err);
    rows.cuts.resize(c, err);
    rows.inputs.resize(t, err);
    return false;
  }
  report = result;
  return true;
}

bool discover_fixing_conflicts(topology_bound_input input, const hybrid_packing& pack, uint64_t cutoff,
                               const buffer<uint32_t>& point, size_t cap, memory_budget& memory,
                               topology_bound_meter& work, wide_recipe& batch, error& err) noexcept {
  if (!input.columns || !input.sites || input.leaves == UINT64_MAX || point.size() < input.sites ||
      !pack.denominator || pack.prices.size() < input.sites)
    return fail(err, errc::malformed, point.size(), "invalid fixing conflict request");
  wide_recipe proposals{memory};
  const auto find = [&]() noexcept {
    const auto limit = __uint128_t(cutoff) * pack.denominator;
    if (!cap || input.leaves < 4 || limit < pack.numerator || limit - pack.numerator >= UINT64_MAX)
      return true;
    const auto gap = uint64_t(limit - pack.numerator);
    buffer<double> prices{memory, true};
    if (!work.take(input.sites) || !prices.resize(input.sites, err)) return false;
    bool forced{};
    for (size_t j = 0; j < input.sites; ++j) {
      prices[j] = point[j];
      forced |= !point[j] && pack.prices[j] > gap;
    }
    if (!forced) return true;
    conflict_report stats{};
    separator s{input, prices.data(), nullptr, cap, 0, memory, work, proposals, stats, err};
    if (!s.scan()) return false;
    if (s.vertices.size() < 2) return true;
    if (!s.index()) return false;
    for (const auto& u : s.vertices) {
      if (!work.take()) return false;
      if (pack.prices[u.site - 1] <= gap) continue;
      const auto& col = input.columns[u.site - 1];
      unsigned other{};
      if (!work.take(col.size)) return false;
      for (size_t i = 0; i < col.size; ++i) other |= col.deviations[i].mask;
      if (__builtin_popcount(other) != 1) continue;
      // One witness per opposite site suffices. On the next fit the
      // ordinary row worklist can infer z_v >= 1 whenever z_u = 0.
      for (auto& v : s.vertices) {
        if (!work.take()) return false;
        if (u.site == v.site || v.used) continue;
        edge e{};
        if (!s.crossing(u, v, e)) return false;
        if (!e.a) continue;
        if (!s.append(e)) return false;
        v.used = true;
        if (stats.pairs == cap) return true;
      }
    }
    return true;
  };
  if (!find()) return false;
  batch = static_cast<wide_recipe&&>(proposals);
  return true;
}

} // namespace matsen::larch3::topology_receipt_detail
