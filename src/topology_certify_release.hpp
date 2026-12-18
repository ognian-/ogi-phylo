#pragma once

#include "topology_certify_portfolios.hpp"

namespace matsen::larch3::topology_receipt_detail {

// A bounded local exchange on the integer, site-only part of a checked
// packing. Fractional, signed and scaled terms stay in the packing.
// No recipe or mass changes until a whole gain proposal is available.
struct release_search {
  topology_bound_input input;
  const hybrid_bank& bank;
  const wide_recipe& rows;
  const buffer<double>& prices;
  portfolio_report& stats;
  memory_budget& memory;
  topology_bound_meter& work;
  error& err;
  hybrid_packing checked{memory};

  // Internal row references are one based. Zero denotes spare capacity.
  struct action {
    size_t drop[8]{}, take[6]{};
    unsigned nd{}, nt{};
    bool contains(size_t r) const noexcept {
      for (unsigned i = 0; i < nd; ++i) if (drop[i] == r) return true;
      return false;
    }
  };
  struct entry {
    size_t id{}, blocker[2]{}, next[2]{};
  };
  // Each endpoint remembers a few neutral ways to release its owner.
  struct options { size_t ids[8]{}; unsigned count{}; };
  buffer<options> routes{memory, true};
  buffer<action> moves{memory, true};
  buffer<entry> idle{memory, true};
  buffer<size_t> owner{memory, true}, head{memory, true}, marked{memory, true};
  buffer<uint8_t> paid{memory, true};
  size_t epoch{};

  const hybrid_inequality& row(size_t id) const noexcept { return bank.rows[id - 1]; }
  size_t site(size_t id, size_t i) const noexcept {
    return bank.coefficients[row(id).first + i].column;
  }

  // Check all touched supports, even across different release paths. A
  // duplicate dropped payment is forbidden, as is reuse of any site.
  bool combine(const action& a, const action& b, action& out, bool& ok) noexcept {
    ok = false;
    if (!work.take(1 + b.nd * (1 + a.nd) + b.nt)) return false;
    if (a.nd + b.nd > 8 || a.nt + b.nt > 6) return true;
    out = a;
    for (unsigned i = 0; i < b.nd; ++i) {
      if (a.contains(b.drop[i])) return true;
      out.drop[out.nd++] = b.drop[i];
    }
    for (unsigned i = 0; i < b.nt; ++i) out.take[out.nt++] = b.take[i];
    if (!++epoch) return fail(err, errc::overflow, 0, "release generation overflow");
    for (unsigned i = 0; i < out.nt; ++i) {
      const auto r = out.take[i];
      if (!work.take(row(r).count + 1)) return false;
      for (size_t j = 0; j < row(r).count; ++j) {
        auto& tag = marked[site(r, j)];
        if (tag == epoch) return true;
        tag = epoch;
      }
    }
    ok = true;
    return true;
  }

  bool remember(const action& a) noexcept {
    if (moves.size() >= 65536) return true;
    bool stored{};
    for (unsigned i = 0; i < a.nd; ++i) {
      const auto r = a.drop[i];
      if (!work.take(row(r).count + 1)) return false;
      for (size_t j = 0; j < row(r).count; ++j) {
        const auto k = site(r, j);
        auto& x = routes[k];
        if (x.count == 8 || marked[k] == epoch) continue;
        if (!stored) {
          if ((moves.capacity() == moves.size() && !work.take(moves.size())) || !moves.push(a, err))
            return false;
          stored = true;
          ++stats.release_neutral;
        }
        x.ids[x.count++] = moves.size() - 1;
      }
    }
    return true;
  }

  // A dormant alternative may meet up to two fully paid owners. Pair
  // candidates through their shared owner to find two-for-three releases.
  bool offer(const entry& x, const entry* y = nullptr) noexcept {
    action a{};
    __uint128_t gain{}, loss{};
    for (unsigned i = 0; i < 1u + unsigned(y != nullptr); ++i) {
      const auto& item = i ? *y : x;
      a.take[a.nt++] = item.id;
      gain += row(item.id).rhs;
      for (auto v : item.blocker) if (v && !a.contains(v)) {
        a.drop[a.nd++] = v;
        loss += row(v).rhs;
      }
    }
    if (gain != loss) return true;
    action copy{};
    bool ok{};
    return combine(a, {}, copy, ok) && (!ok || remember(copy));
  }

  bool prepare() noexcept {
    const auto n = bank.sites, m = bank.rows.size();
    if (n != input.sites || n > bank.columns || prices.size() < n ||
        rows.primitives.size() > m || rows.cuts.size() != m - rows.primitives.size())
      return fail(err, errc::invalid_graph, n, "invalid release opening");
    if (!check_hybrid_packing(bank, {rows.selection.data(), rows.selection.size()}, memory, work,
                              checked, err) ||
        !work.take(n) || !owner.resize(n, err) || !work.take(n) || !marked.resize(n, err) ||
        !work.take(n) || !routes.resize(n, err) || !work.take(m) || !paid.resize(m, err) ||
        !work.take(m) || !head.resize(m, err) || !work.take(m) || !idle.reserve(m, err) ||
        !work.take(rows.selection.size())) return false;
    for (auto k : rows.selection) paid[k.row] = k.weight.numerator == k.weight.denominator ? 1 : 2;
    if (!work.take(n)) return false;
    for (size_t i = 0; i < n; ++i)
      if (checked.prices[i] != checked.denominator) owner[i] = SIZE_MAX;
    for (unsigned pass = 0; pass < 2; ++pass) {
      if (!work.take(m)) return false;
      for (size_t i = 0; i < m; ++i) {
        const auto& r = bank.rows[i];
        if (paid[i] != (pass ? 0 : 1) || !r.rhs || r.divisor != 1 || r.count < 2 || r.count > 64)
          continue;
        if (r.first > bank.coefficients.size() || r.count > bank.coefficients.size() - r.first)
          return fail(err, errc::invalid_graph, i, "invalid release extent");
        if (!work.take(2 * r.count)) return false;
        entry x{i + 1};
        bool valid = true;
        for (size_t j = 0; j < r.count; ++j) {
          auto [k, coefficient] = bank.coefficients[r.first + j];
          if (coefficient != 1 || k >= n) { valid = false; break; }
          if (!pass) {
            if (checked.prices[k]) { valid = false; break; }
            continue;
          }
          const auto v = owner[k];
          if (!v || x.blocker[0] == v || x.blocker[1] == v) continue;
          if (v == SIZE_MAX || x.blocker[1]) { valid = false; break; }
          x.blocker[x.blocker[0] != 0] = v;
        }
        if (!valid) continue;
        if (!pass) {
          for (size_t j = 0; j < r.count; ++j) owner[site(i + 1, j)] = i + 1;
          continue;
        }
        if (!x.blocker[0]) continue;
        if (!offer(x)) return false;
        for (unsigned k = 0; k < 2 && x.blocker[k]; ++k) {
          const auto v = x.blocker[k];
          for (size_t at = head[v - 1]; at;) {
            if (!work.take()) return false;
            const auto& y = idle[at - 1];
            at = y.next[y.blocker[0] != v];
            if (k && (y.blocker[0] == x.blocker[0] || y.blocker[1] == x.blocker[0])) continue;
            if (!offer(x, &y)) return false;
          }
          x.next[k] = head[v - 1];
          head[v - 1] = idle.size() + 1;
        }
        if (!idle.push(x, err)) return false;
      }
    }
    return true;
  }

  // Relay one neutral release over a dormant conflicting pair. A unit
  // payment buying one debit can move to that pair at unchanged charge.
  // Never iterate to closure or feed a relay back into this same layer.
  bool relay() noexcept {
    const auto limit = moves.size();
    if (!work.take(idle.size())) return false;
    for (const auto& x : idle) {
      if (row(x.id).count != 2 || row(x.id).rhs != 1 || !x.blocker[1]) continue;
      for (unsigned j = 0; j < 2; ++j) {
        const auto k = site(x.id, j), v = owner[site(x.id, 1 - j)];
        if (row(v).rhs != 1) continue;
        const auto choices = routes[k];
        for (unsigned t = 0; t < choices.count && choices.ids[t] < limit; ++t) {
          action step{{v}, {x.id}, 1, 1}, out{};
          bool ok{};
          if (!combine(moves[choices.ids[t]], step, out, ok) || (ok && !remember(out))) return false;
        }
      }
    }
    return true;
  }

  // Three named ranks supply (alt,ref), (ref,alt), (alt,alt) for one
  // pair of alternative states. The fixed reference supplies (ref,ref).
  // Select a fourth distinct named rank for ordinary shared-shape replay.
  bool witness(size_t a, size_t b, uint64_t* tips, bool& found) noexcept {
    found = false;
    const auto& x = input.columns[a];
    const auto& y = input.columns[b];
    uint64_t left[4]{}, right[4]{}, both[4][4]{};
    if (!work.take(x.size) || !work.take(y.size) || !work.take(32)) return false;
    size_t j{}, k{};
    while (j < x.size || k < y.size) {
      const auto u = j < x.size ? x.deviations[j].leaf : UINT64_MAX;
      const auto v = k < y.size ? y.deviations[k].leaf : UINT64_MAX;
      if (u < v) left[__builtin_ctz(unsigned(x.deviations[j++].mask))] = u + 1;
      else if (v < u) right[__builtin_ctz(unsigned(y.deviations[k++].mask))] = v + 1;
      else both[__builtin_ctz(unsigned(x.deviations[j++].mask))]
               [__builtin_ctz(unsigned(y.deviations[k++].mask))] = u + 1;
    }
    for (unsigned i = 0; i < 4; ++i)
      for (unsigned l = 0; l < 4; ++l) {
        if (!left[i] || !right[l] || !both[i][l]) continue;
        tips[0] = left[i] - 1;
        tips[1] = right[l] - 1;
        tips[2] = both[i][l] - 1;
        while (tips[3] == tips[0] || tips[3] == tips[1] || tips[3] == tips[2]) ++tips[3];
        for (size_t s = 1; s < 4; ++s) {
          const auto rank = tips[s];
          size_t p = s;
          while (p && tips[p - 1] > rank) { tips[p] = tips[p - 1]; --p; }
          tips[p] = rank;
        }
        found = true;
        return true;
      }
    return true;
  }

  bool propose(size_t a, size_t b, const uint64_t* tips, const action& m,
               wide_recipe& menu, buffer<topology_weight_selection>& slate) noexcept {
    if (!work.take(7 + rows.selection.size() * (m.nd + 1) + m.nt) ||
        !menu.labels.reserve(6, err) || !slate.reserve(rows.selection.size() + m.nt + 1, err))
      return false;
    for (unsigned i = 0; i < 4; ++i)
      if (!menu.labels.push({0, tips[i]}, err)) return false;
    if (!menu.labels.push({a + 1, 1}, err) || !menu.labels.push({b + 1, 1}, err) ||
        !menu.primitives.push({hybrid_kind::shape, 4, 0, 6}, err)) return false;
    const auto first = rows.primitives.size();
    const auto append = [&](topology_weight_selection v) {
      if (v.row >= first) ++v.row;
      return slate.push(v, err);
    };
    for (auto k : rows.selection)
      if (!m.contains(k.row + 1) && !append(k)) return false;
    for (unsigned i = 0; i < m.nt; ++i)
      if (!append({m.take[i] - 1, {1, 1}})) return false;
    return slate.push({first, {1, 1}}, err);
  }

  bool run(wide_recipe& menu, buffer<topology_weight_selection>& slate) noexcept {
    if (rows.selection.empty() || input.leaves < 4) return true;
    topology_weighted_bank basis{memory};
    if (!initialize_topology_weighted(input, basis, memory, work, err) || !prepare() || !relay())
      return false;
    buffer<size_t> live{memory, true};
    if (!work.take(input.sites) || !live.reserve(input.sites, err)) return false;
    for (size_t j = 0; j < input.sites; ++j)
      if ((routes[j].count || !owner[j]) && input.columns[j].size >= 2 && !live.push(j, err))
        return false;
    for (unsigned phase = 0; phase < 2; ++phase) {
      if (!work.take(live.size())) return false;
      for (auto a : live) {
        if (!routes[a].count) continue;
        if (!work.take(live.size())) return false;
        for (auto b : live) {
          if (a == b || (b < a && routes[b].count)) continue;
          const bool zero = prices[a] <= 1e-7 && prices[b] <= 1e-7;
          if (zero != (phase == 0)) continue;
          const auto x = a < b ? a : b, y = a < b ? b : a;
          uint64_t tips[4]{};
          bool hit{};
          if (!witness(x, y, tips, hit)) return false;
          if (!hit) continue;
          ++stats.release_pairs;
          stats.release_zero += zero;
          for (unsigned i = 0; i < routes[a].count; ++i) {
            const auto& u = moves[routes[a].ids[i]];
            const auto& r = routes[b];
            for (unsigned j = 0; j < (r.count ? r.count : 1); ++j) {
              action out{};
              bool ok{};
              const auto id = r.ids[j];
              const bool shared = !r.count || id == routes[a].ids[i];
              if (!combine(u, shared ? action{} : moves[id], out, ok)) return false;
              if (!ok || marked[a] == epoch || marked[b] == epoch) continue;
              return propose(x, y, tips, out, menu, slate);
            }
          }
        }
      }
    }
    return true;
  }
};
} // namespace matsen::larch3::topology_receipt_detail
