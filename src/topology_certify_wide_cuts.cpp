#include "topology_certify_wide_cuts.hpp"

#include <ogi/fallible_sort_u64.hpp>

namespace matsen {
namespace {

constexpr unsigned primes[]{2, 3, 5, 7};
constexpr size_t ingredients = 48, per_prime = 50;
constexpr size_t limit = per_prime * (sizeof(primes) / sizeof(*primes));
constexpr double threshold = 1.e-5;

uint64_t mix(uint64_t x) noexcept {
  x ^= x >> 30;
  x *= 0xbf58476d1ce4e5b9ULL;
  x ^= x >> 27;
  x *= 0x94d049bb133111ebULL;
  return x ^ (x >> 31);
}

// An order-independent bucket hint. Every hit is compared in integer
// coordinates, both against the bank and against previously selected cuts.
uint64_t tag(size_t column, int64_t value) noexcept {
  return mix(column + mix(uint64_t(value)));
}

template <class T> bool push(buffer<T>& dst, const T& item, topology_bound_meter& work, error& err) noexcept {
  return work.take() && (dst.size() != dst.capacity() || work.take(dst.size())) && dst.push(item, err);
}

template <class Less> bool sort_ids(buffer<uint64_t>& ids, topology_bound_meter& work, Less less) noexcept {
  struct context {
    topology_bound_meter& work;
    Less& less;
  } ctx{work, less};
  const auto compare = [](void* raw, uint64_t a, uint64_t b, int& cmp) noexcept {
    auto& c = *static_cast<context*>(raw);
    if (!c.work.take()) return false;
    cmp = a == b ? 0 : c.less(a, b) ? -1 : 1;
    return true;
  };
  const auto swap = [](void* raw, ogi::u64_sort_swap_kind) noexcept {
    return static_cast<topology_bound_meter*>(raw)->take();
  };
  return ogi::controlled_fallible_sort_u64(ids.data(), ids.size(), compare, &ctx, {&work, swap});
}

struct column {
  size_t stamp{}, rank{SIZE_MAX};
};

struct row {
  size_t width{}, next{};
  double slack{};
  int64_t bucket{};
  uint64_t tie{}, fingerprint{};
};

// Only the modular search projects away zero-price columns. Restore every
// coordinate before deciding to propose an inequality. At most 48 factors
// of at most 6 on 64-bit inputs fit comfortably in 128 signed bits.
struct rounded {
  struct cell {
    __int128_t sum{};
    bool touched{};
  };
  buffer<cell> cells;
  buffer<size_t> used;
  uint64_t rhs{}, fingerprint{};
  size_t width{};
  bool representable{};

  explicit rounded(memory_budget& m) noexcept : cells{m, true}, used{m, true} {}

  bool form(const hybrid_bank& bank, unsigned p, const hybrid_multiplier* terms, size_t count,
            topology_bound_meter& work, error& err) noexcept {
    if (cells.empty() && (!work.take(bank.columns) || !cells.resize(bank.columns, err))) return false;
    if (!work.take(used.size())) return false;
    for (auto k : used) cells[k] = {};
    used.clear();
    representable = false;
    __uint128_t debit{};
    for (size_t i = 0; i < count; ++i) {
      if (!work.take()) return false;
      const auto& r = bank.rows[terms[i].row];
      const auto factor = terms[i].multiplier;
      debit += __uint128_t{factor} * r.rhs;
      for (size_t j = 0; j < r.count; ++j) {
        if (!work.take()) return false;
        const auto& a = bank.coefficients[r.first + j];
        auto& dst = cells[a.column];
        if (!dst.touched && !push(used, a.column, work, err)) return false;
        dst.touched = true;
        dst.sum += __int128_t{factor} * a.value;
      }
    }
    debit = (debit + p - 1) / p;
    if (debit > UINT64_MAX) return true;
    rhs = uint64_t(debit);
    fingerprint = mix(rhs);
    width = 0;
    for (auto k : used) {
      if (!work.take()) return false;
      auto& v = cells[k].sum;
      v = v / p + (v > 0 && v % p != 0);
      if (v < INT64_MIN || v > INT64_MAX) return true;
      if (v) {
        fingerprint ^= tag(k, int64_t(v));
        ++width;
      }
    }
    representable = width != 0;
    return true;
  }
};

struct candidate {
  uint64_t fingerprint{}, rhs{};
  size_t count{}, width{};
  unsigned p{};
  double gap{};
  hybrid_multiplier terms[ingredients]{};
};

// Both coefficient vectors and provenance vectors are sorted sparse lists.
struct entry {
  size_t key{};
  unsigned residue{};
};
struct pivot {
  size_t offset{}, width{}, count{};
  unsigned rhs{};
};

unsigned inverse(unsigned a, unsigned p) noexcept {
  // Called only on nonzero residues in a prime field of order at most 7.
  for (unsigned i = 1; i < p; ++i)
    if (a * i % p == 1) return i;
  return 0;
}

struct separator {
  const hybrid_bank& bank;
  const double* prices;
  memory_budget& memory;
  topology_bound_meter& work;
  wide_cuts& output;
  error& err;

  buffer<column> columns{memory, true};
  buffer<row> rows{memory, true};
  buffer<size_t> heads{memory, true};
  buffer<uint64_t> active{memory, true}, eligible{memory, true}, support{memory, true};
  buffer<pivot> pivots{memory, true};
  buffer<entry> stored{memory, true}, v{memory, true}, group{memory, true}, tmp{memory, true};
  buffer<candidate> shortlisted{memory, true};
  buffer<size_t> order{memory, true};
  rounded current{memory}, previous{memory};
  hybrid_multiplier terms[ingredients]{};
  size_t kept{}, start{};

  bool prepare(size_t primitives) noexcept {
    if (!work.take(bank.columns) || !columns.resize(bank.columns, err) || !work.take(bank.rows.size()) ||
        !rows.resize(bank.rows.size(), err) || !work.take(bank.rows.size()) ||
        !heads.resize(bank.rows.size(), err))
      return false;
    for (size_t k = 0; k < bank.columns; ++k) {
      if (!work.take()) return false;
      // Even max-width dot products of int64 coefficients stay finite.
      if (!(prices[k] >= 0. && prices[k] <= 0x1p800))
        return fail(err, errc::malformed, k, "invalid wide-cut LP coordinate");
      if (prices[k] > 1.e-8 && !push(active, uint64_t(k), work, err)) return false;
    }
    if (!sort_ids(active, work,
                  [&](size_t i, size_t j) noexcept {
                    return prices[i] != prices[j] ? prices[i] > prices[j] : i < j;
                  }) ||
        !work.take(active.size()))
      return false;
    for (size_t i = 0; i < active.size(); ++i) columns[active[i]].rank = i;
    for (size_t i = 0; i < bank.rows.size(); ++i) {
      if (!work.take()) return false;
      const auto& r = bank.rows[i];
      if (!r.count || !r.divisor || r.first > bank.coefficients.size() ||
          r.count > bank.coefficients.size() - r.first)
        return fail(err, errc::malformed, i, "invalid wide-cut row");
      auto& item = rows[i];
      item.fingerprint = mix(r.rhs);
      for (size_t j = 0; j < r.count; ++j) {
        if (!work.take()) return false;
        const auto& a = bank.coefficients[r.first + j];
        if (!a.value || a.column >= columns.size() || columns[a.column].stamp == i + 1)
          return fail(err, errc::malformed, i, "invalid or repeated wide-cut coefficient");
        auto& col = columns[a.column];
        col.stamp = i + 1;
        item.fingerprint ^= tag(a.column, a.value);
        if (col.rank != SIZE_MAX) {
          item.slack += prices[a.column] * double(a.value);
          ++item.width;
        }
      }
      auto& head = heads[item.fingerprint % heads.size()];
      item.next = head;
      head = i + 1;
      item.slack -= double(r.rhs);
      if (i >= primitives || item.slack > .999999) continue;
      const auto scaled = item.slack * 1.e6;
      item.bucket = scaled < -1.e18 ? INT64_MIN : int64_t(scaled + (scaled < 0 ? -.5 : .5));
      if (!push(eligible, uint64_t(i), work, err)) return false;
    }
    output.active = active.size();
    output.eligible = eligible.size();
    return true;
  }

  bool duplicate(bool& found) noexcept {
    found = false;
    for (auto link = heads[current.fingerprint % heads.size()]; link; link = rows[link - 1].next) {
      if (!work.take()) return false;
      const auto& r = bank.rows[link - 1];
      if (rows[link - 1].fingerprint != current.fingerprint || r.rhs != current.rhs ||
          r.count != current.width)
        continue;
      found = true;
      for (size_t j = 0; j < r.count; ++j) {
        if (!work.take()) return false;
        const auto& a = bank.coefficients[r.first + j];
        if (current.cells[a.column].sum != a.value) {
          found = false;
          break;
        }
      }
      if (found) return true;
    }
    for (size_t i = 0; i < kept; ++i) {
      if (!work.take()) return false;
      const auto& prev = shortlisted[i];
      if (prev.fingerprint != current.fingerprint || prev.rhs != current.rhs || prev.width != current.width)
        continue;
      if (!previous.form(bank, prev.p, prev.terms, prev.count, work, err)) return false;
      found = true;
      for (auto k : current.used) {
        if (!work.take()) return false;
        if (current.cells[k].sum != previous.cells[k].sum) {
          found = false;
          break;
        }
      }
      if (found) return true;
    }
    return true;
  }

  bool price(unsigned p, unsigned inv) noexcept {
    for (size_t i = 0; i < group.size(); ++i) terms[i] = {group[i].key, group[i].residue * inv % p};
    ++output.priced;
    if (!current.form(bank, p, terms, group.size(), work, err)) return false;
    if (!current.representable) return true;
    double lhs{};
    for (auto k : current.used) {
      if (!work.take()) return false;
      lhs += double(int64_t(current.cells[k].sum)) * prices[k];
    }
    const auto gap = double(current.rhs) - lhs;
    const bool full = kept - start == per_prime;
    if (gap <= threshold || (full && gap <= shortlisted[order[kept - 1]].gap)) return true;
    bool seen{};
    if (!duplicate(seen)) return false;
    if (seen) return true;

    const size_t slot = full ? order[kept - 1] : kept;
    if (!full) {
      if (!work.take(ingredients) || !shortlisted.resize(kept + 1, err)) return false;
      ++kept;
    }
    size_t pos = kept - 1;
    while (pos > start) {
      if (!work.take()) return false;
      if (shortlisted[order[pos - 1]].gap >= gap) break;
      order[pos] = order[pos - 1];
      --pos;
    }
    order[pos] = slot;
    auto& selected = shortlisted[slot];
    selected.fingerprint = current.fingerprint;
    selected.rhs = current.rhs;
    selected.width = current.width;
    selected.gap = gap;
    selected.count = group.size();
    selected.p = p;
    if (!work.take(selected.count)) return false;
    for (size_t i = 0; i < selected.count; ++i) selected.terms[i] = terms[i];
    return true;
  }

  // Normalize the right residue to one. In units of 1/p, rounding that
  // side up gains p-1. Deduct rounding on active columns and the slack of
  // each ingredient at its canonical nonnegative multiplier.
  bool consider(unsigned p, unsigned z) noexcept {
    const auto inv = inverse(z, p);
    double loss{};
    for (auto a : v) {
      if (!work.take()) return false;
      loss += prices[active[a.key]] * ((p - inv * a.residue % p) % p);
    }
    if (loss >= p - 1 - threshold) return true;
    for (auto a : group) {
      if (!work.take()) return false;
      loss += rows[a.key].slack * (inv * a.residue % p);
    }
    return loss >= p - 1 - threshold || (work.take(group.size()) && price(p, inv));
  }

  bool axpy(buffer<entry>& dst, size_t offset, size_t width, unsigned factor, unsigned p) noexcept {
    tmp.clear();
    size_t i{}, j{};
    while (i < dst.size() || j < width) {
      if (!work.take()) return false;
      const auto left = i < dst.size() ? dst[i].key : SIZE_MAX;
      const auto right = j < width ? stored[offset + j].key : SIZE_MAX;
      const auto key = left < right ? left : right;
      unsigned value{};
      if (left == key) value = dst[i++].residue;
      if (right == key) value += factor * stored[offset + j++].residue;
      value %= p;
      if (value && !push(tmp, entry{key, value}, work, err)) return false;
    }
    auto old = static_cast<buffer<entry>&&>(dst);
    dst = static_cast<buffer<entry>&&>(tmp);
    tmp = static_cast<buffer<entry>&&>(old);
    return true;
  }

  bool reduce(size_t id, unsigned p) noexcept {
    const auto& r = bank.rows[id];
    support.clear();
    for (size_t i = 0; i < r.count; ++i) {
      if (!work.take()) return false;
      const auto& a = bank.coefficients[r.first + i];
      if (columns[a.column].rank != SIZE_MAX && a.value % int64_t(p) &&
          !push(support, uint64_t(r.first + i), work, err))
        return false;
    }
    const auto rank = [&](size_t i) noexcept { return columns[bank.coefficients[i].column].rank; };
    if (!sort_ids(support, work, [&](size_t i, size_t j) noexcept { return rank(i) < rank(j); }))
      return false;
    v.clear();
    for (auto i : support) {
      const auto mod = bank.coefficients[i].value % int64_t(p);
      if (!push(v, entry{rank(i), unsigned(mod < 0 ? mod + p : mod)}, work, err)) return false;
    }
    group.clear();
    if (!push(group, entry{id, 1}, work, err)) return false;
    auto z = unsigned(r.rhs % p);
    while (group.size() <= ingredients) {
      if (!work.take() || (z && !consider(p, z))) return false;
      if (v.empty()) break;
      auto& b = pivots[v[0].key];
      if (!b.width) {
        b = {stored.size(), v.size(), group.size(), z};
        for (auto a : v)
          if (!push(stored, a, work, err)) return false;
        for (auto a : group)
          if (!push(stored, a, work, err)) return false;
        ++output.pivots;
        break;
      }
      const auto factor = p - v[0].residue * inverse(stored[b.offset].residue, p) % p;
      if (!axpy(group, b.offset + b.width, b.count, factor, p)) return false;
      if (group.size() > ingredients) break;
      if (!axpy(v, b.offset, b.width, factor, p)) return false;
      z = (z + factor * b.rhs) % p;
    }
    return true;
  }

  bool run(uint64_t seed) noexcept {
    if (eligible.empty()) return work.take(0);
    if (!work.take(ingredients) || !shortlisted.reserve(limit, err) || !work.take(limit) ||
        !order.resize(limit, err))
      return false;
    for (auto p : primes) {
      start = kept;
      stored.clear();
      pivots.clear();
      if (!work.take(active.size()) || !pivots.resize(active.size(), err)) return false;
      for (auto k : eligible) {
        if (!work.take()) return false;
        rows[k].tie = mix(k + mix(seed + p));
      }
      if (!sort_ids(eligible, work, [&](size_t i, size_t j) noexcept {
            const auto& a = rows[i];
            const auto& b = rows[j];
            if (a.bucket != b.bucket) return a.bucket < b.bucket;
            if (a.width != b.width) return a.width < b.width;
            if (bank.rows[i].count != bank.rows[j].count) return bank.rows[i].count < bank.rows[j].count;
            return a.tie != b.tie ? a.tie < b.tie : i < j;
          }))
        return false;
      for (auto k : eligible)
        if (!work.take() || !reduce(k, p)) return false;
    }
    for (size_t j = 0; j < kept; ++j) {
      if (!work.take()) return false;
      const auto& item = shortlisted[order[j]];
      if (!push(output.cuts, wide_cut{item.p, output.terms.size(), item.count, item.gap}, work, err))
        return false;
      for (size_t i = 0; i < item.count; ++i)
        if (!push(output.terms, item.terms[i], work, err)) return false;
    }
    return work.take(0);
  }
};

} // namespace

bool propose_wide_cuts(const hybrid_bank& bank, size_t primitives, const double* prices, size_t columns,
                       uint64_t seed, memory_budget& memory, topology_bound_meter& work, wide_cuts& out,
                       error& err) noexcept {
  out = wide_cuts{memory};
  if (!prices || !bank.sites || bank.sites > columns || columns != bank.columns ||
      primitives > bank.rows.size())
    return fail(err, errc::malformed, primitives, "invalid wide-cut input extent");
  wide_cuts proposals{memory};
  separator search{bank, prices, memory, work, proposals, err};
  if (!search.prepare(primitives) || !search.run(seed)) return false;
  out = static_cast<wide_cuts&&>(proposals);
  return true;
}

} // namespace matsen
