#include "topology_certify_restart.hpp"
#include "topology_certify_counter.hpp"
#include "topology_certify_wide.hpp"

namespace matsen::larch3::topology_receipt_detail {
namespace {

// This field is for proposing rational masses only. Reconstruct in the
// uniqueness box 2*bound^2 < prime and then replay on all original rows.
constexpr uint64_t prime = UINT64_MAX - 58; // 2^64 - 59
constexpr uint64_t bound = (uint64_t{1} << 31) - 1;

uint64_t product(uint64_t a, uint64_t b) noexcept {
  const __uint128_t v = __uint128_t(a) * b;
  // Two folds using 2^64 = 59 in the field. The first is below 60*2^64,
  // the second below 2^64+59^2, so a single subtraction suffices.
  const auto once = uint64_t(v) + (v >> 64) * 59;
  const auto twice = uint64_t(once) + (once >> 64) * 59;
  return uint64_t(twice < prime ? twice : twice - prime);
}
uint64_t difference(uint64_t a, uint64_t b) noexcept {
  return a < b ? prime - (b - a) : a - b;
}
uint64_t inverse(uint64_t v) noexcept {
  uint64_t x = 1;
  for (auto k = prime - 2; k; k >>= 1) {
    if (k & 1) x = product(x, v);
    v = product(v, v);
  }
  return x;
}

struct restart {
  const hybrid_bank& bank;
  wide_recipe& rows;
  wide_job& job;
  memory_budget& memory;
  topology_bound_meter& work;
  error& err;
  counter_tokens tokens{};
  buffer<topology_weight_selection> picks{memory, true};
  buffer<hybrid_basis_index> binding{memory, true};

  bool reconstruct(uint64_t x, topology_weight_selection& pick) noexcept {
    if (!x) {
      pick.weight = {0, 1};
      return true;
    }
    uint64_t a = prime, b = x;
    __int128_t s = 0, t = 1;
    while (b > bound) {
      if (!work.take()) return false;
      const auto q = a / b;
      const auto r = a % b;
      const auto u = s - __int128_t(q) * t;
      a = b;
      b = r;
      s = t;
      t = u;
    }
    const auto divisor = bank.rows[pick.row].divisor;
    if (!b || t <= 0 || t > bound || product(x, uint64_t(t)) != b ||
        !checked_mul(b, divisor, pick.weight.numerator))
      return fail(err, errc::malformed, pick.row, "no positive rational mass for restart basis");
    pick.weight.denominator = uint64_t(t);
    return true;
  }

  bool solve() noexcept {
    const auto n = picks.size();
    const auto stride = n + 1;
    buffer<size_t> index{memory, true}, offsets{memory, true}, pattern{memory, true};
    buffer<uint64_t> cells{memory, true};
    if (!work.take(bank.columns + n * stride + 3 * n) || !index.resize(bank.columns, err) ||
        !offsets.resize(n, err) || !pattern.resize(n, err) || !cells.resize(n * stride, err))
      return false;
    for (size_t j = 0; j < n; ++j) {
      offsets[j] = j * stride;
      index[binding[j].column] = j + 1;
      cells[offsets[j] + n] = uint64_t(binding[j].column < bank.sites);
    }
    // A row multiplier pays on the cleared integer inequality. Each
    // requested tight column supplies one equation, independent of order.
    for (size_t i = 0; i < n; ++i) {
      const auto& row = bank.rows[picks[i].row];
      if (!work.take(row.count)) return false;
      for (size_t k = 0; k < row.count; ++k) {
        const auto term = bank.coefficients[row.first + k];
        const auto j = index[term.column];
        if (!j) continue;
        const auto v = term.value;
        const auto m = v < 0 ? uint64_t(0) - uint64_t(v) : uint64_t(v);
        cells[offsets[j - 1] + i] = v < 0 ? difference(0, m % prime) : m % prime;
      }
    }
    // Pivot by swapping row offsets. Scatter only nonzero entries of a
    // normalized pivot row. The largest allocated matrix has 2048 rows.
    for (size_t i = 0; i < n; ++i) {
      if (!work.take(128 + 4 * (n - i))) return false;
      size_t r = i;
      while (r < n && !cells[offsets[r] + i]) ++r;
      if (r == n) return fail(err, errc::malformed, i, "singular restart basis");
      const auto offset = offsets[r];
      offsets[r] = offsets[i];
      offsets[i] = offset;
      auto* line = cells.data() + offset;
      const auto scale = inverse(line[i]);
      size_t width{};
      for (size_t k = i + 1; k <= n; ++k) {
        if (!line[k]) continue;
        line[k] = product(line[k], scale);
        pattern[width++] = k;
      }
      for (size_t j = i + 1; j < n; ++j) {
        auto* out = cells.data() + offsets[j];
        const auto factor = out[i];
        if (!factor) continue;
        if (!work.take(width)) return false;
        for (size_t z = 0; z < width; ++z) {
          const auto k = pattern[z];
          out[k] = difference(out[k], product(factor, line[k]));
        }
      }
      ++job.warm_pivots;
    }
    for (size_t j = n; j; --j) {
      if (!work.take(stride - j)) return false;
      auto* line = cells.data() + offsets[j - 1];
      for (size_t k = j; k < n; ++k)
        if (line[k]) line[n] = difference(line[n], product(line[k], cells[offsets[k] + n]));
      if (!reconstruct(line[n], picks[j - 1])) return false;
    }
    return true;
  }

  bool match(uint64_t value) noexcept {
    uint64_t x{};
    return tokens.number(x) && value == x;
  }

  bool read() noexcept {
    ogi::io::owned_readonly_file file{};
    ogi::io::readonly_file_status s{};
    if (file.open_readonly(job.warm_path, true) || file.inspect(s) || !s.regular || s.negative_size ||
        !s.bytes || s.bytes > (64U << 20) || file.map_readonly(s.bytes))
      return fail(err, errc::io, 0, "cannot read warm restart (limit 64 MiB)");
    job.warm_bytes = s.bytes;
    if (!work.take(s.bytes * 2)) return false;
    tokens.text = {reinterpret_cast<const char*>(file.view().data), size_t(s.bytes)};
    const auto type = tokens.next();
    const bool basis = type == "BASIS1";
    job.warm_basis = basis;
    uint64_t n{};
    if ((!basis && type != "WARM1") || !match(bank.sites) || !match(bank.columns) ||
        !match(bank.base) || !match(rows.primitives.size()) || !match(rows.cuts.size()) ||
        !tokens.number(n) || !n || n > bank.rows.size() || n > (basis ? 2048U : 65536U) ||
        n > s.bytes || (basis && n > bank.columns))
      return fail(err, errc::malformed, 0, "invalid warm restart header");
    if (!work.take(2 * n) || !picks.resize(n, err) || (basis && !binding.resize(n, err))) return false;
    for (size_t i = 0; i < n; ++i) {
      auto& pick = picks[i];
      uint64_t j{};
      if (tokens.next() != (basis ? "B" : "M") || !tokens.number(j) || j >= bank.rows.size() ||
          (i && j <= picks[i - 1].row))
        return fail(err, errc::malformed, i, "invalid restart row");
      pick.row = size_t(j);
      if (basis) {
        if (!tokens.number(j) || j >= bank.columns || (i && j <= binding[i - 1].column))
          return fail(err, errc::malformed, i, "invalid restart binding column");
        binding[i] = {pick.row, size_t(j)};
      } else if (!tokens.number(pick.weight.numerator) || !pick.weight.numerator ||
                 !tokens.number(pick.weight.denominator) || !pick.weight.denominator) {
        return fail(err, errc::malformed, i, "invalid restart weight");
      }
      ++job.warm_count;
    }
    if (!tokens.next().empty()) return fail(err, errc::malformed, n, "trailing warm restart data");
    if (!basis) return true;
    if (!solve() || !work.take(n)) return false;
    // Keep degenerate basic ordinals in the restart, but only positive
    // multipliers can enter the exact checker or the resulting receipt.
    size_t kept{};
    for (size_t i = 0; i < n; ++i)
      if (picks[i].weight.numerator) picks[kept++] = picks[i];
    if (!kept) return fail(err, errc::malformed, n, "empty restart packing");
    return picks.resize(kept, err);
  }
};
} // namespace

bool import_restart(const hybrid_bank& bank, wide_recipe& rows, wide_job& job, memory_budget& memory,
                    topology_bound_meter& work, hybrid_packing& checked, buffer<hybrid_basis_index>& binding,
                    error& err) noexcept {
  restart proposal{bank, rows, job, memory, work, err};
  if (!proposal.read() ||
      !check_hybrid_packing(bank, {proposal.picks.data(), proposal.picks.size()}, memory, work, checked, err) ||
      !work.take(proposal.binding.size())) return false;
  for (const auto& key : proposal.binding)
    if (checked.prices[key.column])
      return fail(err, errc::malformed, key.column, "restart column is not binding");
  job.warm_n = checked.numerator;
  job.warm_d = checked.denominator;
  if (!rows.selection.empty()) {
    hybrid_packing prior{memory};
    if (!check_hybrid_packing(bank, {rows.selection.data(), rows.selection.size()}, memory, work, prior, err))
      return false;
    if (__uint128_t(prior.numerator) * checked.denominator >
        __uint128_t(checked.numerator) * prior.denominator) return true;
  }
  rows.selection = static_cast<buffer<topology_weight_selection>&&>(proposal.picks);
  binding = static_cast<buffer<hybrid_basis_index>&&>(proposal.binding);
  job.warm_used = 1;
  return true;
}
} // namespace matsen::larch3::topology_receipt_detail
