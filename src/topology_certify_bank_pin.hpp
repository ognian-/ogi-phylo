#pragma once

#include "topology_certify_hybrid_math.hpp"

#include <ogi/sha256.hpp>

namespace matsen::larch3::topology_receipt_detail {

// Old primitives keep their ordinals. Appending primitives before the cut
// rows shifts the old cuts by a single offset. A match also requires their
// actual coefficients, right sides and divisors to remain identical.
struct bank_prefix {
  size_t rows, columns, primitives, shift;
  // A compact checkpoint can re-enter a larger ordered subset.
  // Non-null selected names one current ordinal for each old row.
  const size_t* selected{};
  size_t ordinal(size_t i) const noexcept {
    return selected ? selected[i] : (i < primitives ? i : i + shift);
  }
};

// Fixed-size SHA-256 chain over the reconstructed matrix. Existing cuts may
// precede newly appended primitives in coefficient storage, so take rows
// in logical ordinal order, ignoring the physical offset of each span.
inline bool bank_pin(const hybrid_bank& bank, ogi::sha256_digest& hash, topology_bound_meter& work,
                     error& err, const bank_prefix* previous = nullptr) noexcept {
  const auto n = bank.rows.size();
  const auto view = previous ? *previous : bank_prefix{n, bank.columns, n, 0};
  if (view.primitives > view.rows || view.rows > n || view.shift > n - view.rows ||
      view.columns < bank.sites || view.columns > bank.columns)
    return fail(err, errc::malformed, view.rows, "invalid bank prefix");
  constexpr size_t digest_size = sizeof(hash.bytes);
  uint8_t block[16384]{};
  auto* p = block + digest_size;
  auto flush = [&]() noexcept {
    const auto bytes = size_t(p - block);
    if (!work.take(digest_size) || !ogi::sha256({block, bytes}, hash)) return false;
    __builtin_memcpy(block, hash.bytes, digest_size);
    p = block + digest_size;
    return true;
  };
  auto word = [&](uint64_t value) noexcept {
    if ((p == block + sizeof(block) && !flush()) || !work.take(8)) return false;
    for (unsigned j = 0; j < 8; ++j) *p++ = uint8_t(value >> (8 * j));
    return true;
  };
  if (!word(bank.sites) || !word(view.columns) || !word(bank.base) || !word(view.rows)) return false;
  for (size_t i = 0; i < view.rows; ++i) {
    const auto index = view.ordinal(i);
    if (index >= n) return fail(err, errc::malformed, i, "invalid bank row index");
    const auto& row = bank.rows[index];
    if (row.first > bank.coefficients.size() || row.count > bank.coefficients.size() - row.first)
      return fail(err, errc::malformed, i, "invalid bank row span");
    if (!word(row.count) || !word(row.rhs) || !word(row.divisor)) return false;
    for (size_t j = 0; j < row.count; ++j) {
      const auto a = bank.coefficients[row.first + j];
      if (!word(a.column) || !word(uint64_t(a.value))) return false;
    }
  }
  return flush();
}

} // namespace matsen::larch3::topology_receipt_detail
