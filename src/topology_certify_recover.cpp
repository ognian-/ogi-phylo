#include "topology_certify_recover.hpp"
#include "topology_certify_retention.hpp"
#include "topology_certify_wide.hpp"

namespace matsen::larch3::topology_receipt_detail {
namespace {

// Express the returned prices exactly in units of 2^-1074. Each binary64
// magnitude takes at most 2098 bits in these units. Even multiplying by
// signed 64-bit coefficients and summing SIZE_MAX terms fits in 35 limbs.
// A strict sign here orders a refit only. The LP itself may be inexact.
static_assert(sizeof(size_t) <= 8 && sizeof(double) == 8 && __DBL_MANT_DIG__ == 53 &&
              __DBL_MAX_EXP__ == 1024 && __DBL_MIN_EXP__ == -1021);
constexpr size_t words = 35;
struct amount {
  uint64_t limb[words]{};

  void add(uint64_t term, unsigned shift) noexcept {
    size_t i = shift / 64;
    __uint128_t carry = __uint128_t(term) << (shift % 64);
    while (carry) {
      carry += limb[i];
      limb[i++] = uint64_t(carry);
      carry >>= 64;
    }
  }

  bool subtract_positive(const amount& b) noexcept {
    uint64_t borrow{}, any{};
    for (size_t i = 0; i < words; ++i) {
      const auto x = __uint128_t(limb[i]) - b.limb[i] - borrow;
      limb[i] = uint64_t(x);
      any |= limb[i];
      borrow = x >> 127;
    }
    return !borrow && any;
  }
};

struct violation {
  amount gap;
  uint64_t scale{1};
  size_t row{};

  bool positive(const hybrid_bank& bank, const hybrid_repack& fit) noexcept {
    const auto& r = bank.rows[row];
    amount paid{};
    gap.add(r.rhs, 1074);
    for (size_t k = 0; k < r.count; ++k) {
      const auto a = bank.coefficients[r.first + k];
      const uint64_t magnitude = a.value < 0 ? 0 - uint64_t(a.value) : uint64_t(a.value);
      if (magnitude > scale) scale = magnitude;
      const auto bits = __builtin_bit_cast(uint64_t, fit.dual[a.column]);
      const auto exponent = unsigned(bits >> 52) & 2047U;
      constexpr uint64_t hidden = uint64_t{1} << 52;
      const auto significand = (bits & (hidden - 1)) | (exponent ? hidden : 0);
      const auto shift = exponent ? exponent - 1 : 0;
      const auto product = __uint128_t(magnitude) * significand;
      auto& side = (a.value < 0) != bool(bits >> 63) ? gap : paid;
      side.add(uint64_t(product), shift);
      side.add(uint64_t(product >> 64), shift + 64);
    }
    return gap.subtract_positive(paid);
  }

  // Compare gap / max(1, max |coefficient|) by cross-multiplication.
  // Later (more significant) unequal limbs supersede earlier ones.
  bool better(const violation& b) const noexcept {
    uint64_t left{}, right{};
    bool greater = row < b.row;
    for (size_t i = 0; i < words; ++i) {
      const auto x = __uint128_t(gap.limb[i]) * b.scale + left;
      const auto y = __uint128_t(b.gap.limb[i]) * scale + right;
      if (uint64_t(x) != uint64_t(y)) greater = uint64_t(x) > uint64_t(y);
      left = x >> 64;
      right = y >> 64;
    }
    return left != right ? left > right : greater;
  }
};

// Worst-first heap stores one exact gap per requested slot, independent
// of the full bank size. Resolve ties by the stable full-bank ordinal.
bool offer(buffer<violation>& top, const violation& v, size_t limit,
           topology_bound_meter& work, error& err) noexcept {
  size_t pos{};
  if (top.size() < limit) {
    pos = top.size();
    if (!top.push(v, err)) return false;
    while (pos) {
      if (!work.take(words)) return false;
      const auto parent = (pos - 1) / 2;
      if (!top[parent].better(v)) break;
      top[pos] = top[parent];
      pos = parent;
    }
  } else {
    if (!work.take(words)) return false;
    if (!v.better(top[0])) return true;
    while (pos < top.size() / 2) {
      if (!work.take(2 * words)) return false;
      auto child = 2 * pos + 1;
      if (child + 1 < top.size() && top[child].better(top[child + 1])) ++child;
      if (!v.better(top[child])) break;
      top[pos] = top[child];
      pos = child;
    }
  }
  top[pos] = v;
  return true;
}

bool recover(const hybrid_bank& bank, const wide_recipe& rows, const counter_points& points,
             const hybrid_repack* fit, buffer<uint8_t>& keep, size_t limit, recovery_report& out,
             memory_budget& memory, topology_bound_meter& work, error& err) noexcept {
  const size_t count = bank.rows.size();
  if (bank.sites > bank.columns || count != keep.size() || rows.primitives.size() > count ||
      rows.cuts.size() != count - rows.primitives.size())
    return fail(err, errc::malformed, count, "misaligned dormant bank");
  if (fit && limit) {
    if (fit->dual.size() != bank.columns || !work.take(bank.columns)) {
      if (work.stop != topology_bound_stop::none) return false;
      return fail(err, errc::malformed, fit->dual.size(), "incompatible dormant prices");
    }
    for (const auto price : fit->dual)
      if (!__builtin_isfinite(price)) return fail(err, errc::malformed, 0, "nonfinite dormant price");
  }
  // Work on a private mask. Neither exhaustion nor malformed advisory
  // coordinates may publish a partially restored set or move an ordinal.
  buffer<uint8_t> active{memory, true};
  if (!work.take(count) || !active.resize(count, err)) return false;
  for (size_t j = 0; j < count; ++j) {
    const auto& r = bank.rows[j];
    if (!r.divisor || r.first > bank.coefficients.size() || r.count > bank.coefficients.size() - r.first ||
        keep[j] > 1)
      return fail(err, errc::malformed, j, "invalid dormant inequality");
    if (!work.take(r.count + 1)) return false;
    for (size_t k = 0; k < r.count; ++k)
      if (bank.coefficients[r.first + k].column >= bank.columns)
        return fail(err, errc::malformed, j, "invalid dormant column");
    active[j] = keep[j];
    ++out.scanned;
    out.dormant += !keep[j];
  }
  // Reuse the full integer challenger pass. It freezes the viable mask
  // against the closed active bank before visiting any dormant row.
  wide_job stats{memory};
  if (!restore_rows(bank, rows, points, nullptr, active, stats, memory, work, err)) return false;
  out.exact = stats.compact_exact;
  out.hits = stats.compact_hits;
  if (fit && limit && out.dormant) {
    if (limit > out.dormant) limit = size_t(out.dormant);
    buffer<violation> top{memory, true};
    if (!work.take(count) || !top.reserve(limit, err)) return false;
    for (size_t j = 0; j < count; ++j) {
      if (active[j]) continue;
      if (!work.take(words + bank.rows[j].count)) return false;
      violation v{};
      v.row = j;
      if (!v.positive(bank, *fit)) continue;
      ++out.priced;
      if (!offer(top, v, limit, work, err)) return false;
    }
    if (!work.take(top.size())) return false;
    for (const auto& v : top) active[v.row] = 1;
    out.restored = top.size();
    if (!top.empty() && !close_retention(rows, active, stats, work, err)) return false;
  }
  out.dependencies = stats.compact_dependencies;
  if (!work.take(0)) return false;
  keep = static_cast<buffer<uint8_t>&&>(active);
  return true;
}
} // namespace

bool recover_dormant(const hybrid_bank& bank, const wide_recipe& rows, const counter_points& points,
                     const hybrid_repack* fit, buffer<uint8_t>& keep, size_t price_limit,
                     recovery_report& report, memory_budget& memory, topology_bound_meter& work,
                     error& err) noexcept {
  const auto start = work.used;
  recovery_report result{};
  const bool ok = recover(bank, rows, points, fit, keep, price_limit, result, memory, work, err);
  report = ok ? result : recovery_report{};
  report.work = work.used - start;
  return ok;
}

} // namespace matsen::larch3::topology_receipt_detail
