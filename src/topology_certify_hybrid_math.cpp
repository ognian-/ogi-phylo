#include "topology_certify_hybrid_math.hpp"

namespace matsen {
namespace {

// A uint64_t times an int64_t fits in a signed 128-bit value. Sums of
// products still need explicit overflow checks, even for a sparse row.
using signed_sum = __int128_t;
using unsigned_sum = __uint128_t;

struct column_sum {
  signed_sum value{};
  size_t stamp{};
};

struct row_sum {
  buffer<column_sum> columns;
  buffer<uint8_t> selected;
  unsigned_sum rhs{};

  explicit row_sum(memory_budget& m) noexcept : columns{m, true}, selected{m, true} {}

  bool initialize(const hybrid_bank& bank, topology_bound_meter& work, error& err, bool ordered = false) noexcept {
    if (!bank.sites || bank.sites > bank.columns)
      return fail(err, errc::malformed, 0, "invalid hybrid column domain");
    return work.take(bank.columns) && (ordered || work.take(bank.rows.size())) &&
           columns.resize(bank.columns, err) && (ordered || selected.resize(bank.rows.size(), err));
  }

  bool add(const hybrid_bank& bank, size_t index, uint64_t factor, topology_bound_meter& work,
           error& err) noexcept {
    if (!work.take()) return false;
    if (index >= bank.rows.size() || (!selected.empty() && selected[index]) || !factor)
      return fail(err, errc::malformed, index, "invalid or repeated hybrid row");
    if (!selected.empty()) selected[index] = 1;
    const auto& row = bank.rows[index];
    if (!row.divisor || !row.count || row.first > bank.coefficients.size() ||
        row.count > bank.coefficients.size() - row.first)
      return fail(err, errc::malformed, index, "invalid hybrid inequality");
    if (__builtin_add_overflow(rhs, unsigned_sum{factor} * row.rhs, &rhs))
      return fail(err, errc::overflow, index, "hybrid right side overflows");
    for (size_t j = 0; j < row.count; ++j) {
      if (!work.take()) return false;
      const auto& term = bank.coefficients[row.first + j];
      if (!term.value || term.column >= columns.size() || columns[term.column].stamp == index + 1)
        return fail(err, errc::malformed, term.column, "invalid or repeated hybrid column");
      auto& column = columns[term.column];
      column.stamp = index + 1;
      if (__builtin_add_overflow(column.value, signed_sum{factor} * term.value, &column.value))
        return fail(err, errc::overflow, term.column, "hybrid column sum overflows");
    }
    return true;
  }
};

bool gcd(uint64_t a, uint64_t b, uint64_t& result, topology_bound_meter& work) noexcept {
  while (b) {
    if (!work.take()) return false;
    const auto r = a % b;
    a = b;
    b = r;
  }
  result = a;
  return true;
}

// Cancel before multiplying the denominators. A selected mass q on a
// primitive row with divisor d pays q/d per unit of its integer slack.
bool include_mass(topology_weight_fraction& mass, uint64_t divisor, uint64_t& denominator,
                  topology_bound_meter& work, error& err) noexcept {
  uint64_t common{};
  if (!gcd(mass.numerator, mass.denominator, common, work)) return false;
  mass.numerator /= common;
  mass.denominator /= common;
  if (!gcd(mass.numerator, divisor, common, work)) return false;
  mass.numerator /= common;
  if (!checked_mul(mass.denominator, divisor / common, mass.denominator))
    return fail(err, errc::overflow, 0, "hybrid slack denominator overflows");
  if (!gcd(denominator, mass.denominator, common, work)) return false;
  if (!checked_mul(denominator / common, mass.denominator, denominator))
    return fail(err, errc::overflow, 0, "hybrid common denominator overflows");
  return true;
}

} // namespace

bool append_hybrid_cut(hybrid_bank& bank, const hybrid_multiplier* terms, size_t count, uint64_t divisor,
                       memory_budget& memory, topology_bound_meter& work, error& err, bool try_ordered) noexcept {
  if (!terms || !count || count > bank.rows.size() || divisor < 2)
    return fail(err, errc::malformed, count, "invalid rounded hybrid cut");
  // Strict order proves uniqueness. Keep accepting unsorted input with the
  // ordinary duplicate check, including repeats separated by other terms.
  bool ordered = try_ordered;
  if (ordered) {
    if (!work.take(count)) return false;
    for (size_t i = 1; i < count; ++i)
      if (terms[i - 1].row >= terms[i].row) {
        ordered = false;
        break;
      }
  }
  row_sum sum{memory};
  if (!sum.initialize(bank, work, err, ordered)) return false;
  for (size_t i = 0; i < count; ++i) {
    const auto& term = terms[i];
    if (!term.multiplier || term.multiplier >= divisor)
      return fail(err, errc::malformed, i, "invalid hybrid cut multiplier");
    // Each primitive is already in its cleared integer form. Do not divide
    // by its original row divisor a second time.
    if (!sum.add(bank, term.row, term.multiplier, work, err)) return false;
  }
  const auto rhs = sum.rhs / divisor + unsigned_sum(sum.rhs % divisor != 0);
  if (rhs > UINT64_MAX) return fail(err, errc::overflow, 0, "rounded hybrid right side overflows");
  size_t width{};
  for (auto& column : sum.columns) {
    if (!work.take()) return false;
    // Division truncates toward zero, i.e. already upwards for negatives.
    const auto n = column.value;
    column.value = n / signed_sum{divisor} + (n > 0 && n % signed_sum{divisor} != 0);
    if (column.value < INT64_MIN || column.value > INT64_MAX)
      return fail(err, errc::overflow, 0, "rounded hybrid coefficient overflows");
    if (column.value) ++width;
  }
  if (!width) return fail(err, errc::malformed, 0, "empty rounded hybrid inequality");
  const auto first = bank.coefficients.size();
  if (width > SIZE_MAX - first) return fail(err, errc::overflow, width, "rounded hybrid extent overflows");
  // Reserve before publication, charging the existing prefix when growth
  // needs a copy. No failed cut can leave an orphaned suffix.
  if (!work.take(bank.columns) || !work.take(width) ||
      (first + width > bank.coefficients.capacity() && !work.take(first)) ||
      (bank.rows.size() == bank.rows.capacity() && !work.take(bank.rows.size())) ||
      !bank.coefficients.reserve(first + width, err) ||
      !bank.rows.push({first, width, uint64_t(rhs), 1}, err))
    return false;
  for (size_t i = 0; i < bank.columns; ++i) {
    const auto n = sum.columns[i].value;
    if (n && !bank.coefficients.push({i, int64_t(n)}, err)) return false;
  }
  return true;
}

bool exclude_hybrid_box(const hybrid_bank& bank, const hybrid_multiplier* terms, size_t count,
                        uint64_t denominator, const buffer<hybrid_range>& box, uint64_t budget,
                        memory_budget& memory, topology_bound_meter& work, error& err) noexcept {
  if (!denominator || !terms || !count || count > bank.rows.size() || box.size() != bank.columns)
    return fail(err, errc::malformed, count, "invalid split leaf");
  row_sum sum{memory};
  if (!sum.initialize(bank, work, err)) return false;
  for (size_t i = 0; i < count; ++i) {
    if (i && terms[i-1].row >= terms[i].row)
      return fail(err, errc::malformed, i, "unordered split multipliers");
    if (!sum.add(bank, terms[i].row, terms[i].multiplier, work, err)) return false;
  }
  // D c.x >= y.b + (D c - y.A).x. A negative coordinate is safe
  // only because we charge it at the *upper* end of the current box.
  signed_sum bound{}, limit{};
  if (__builtin_mul_overflow(budget, denominator, &limit) ||
      __builtin_add_overflow(sum.rhs, 0, &bound))
    return fail(err, errc::overflow, 0, "split objective overflows");
  for (size_t j = 0; j < box.size(); ++j) {
    if (!work.take()) return false;
    const auto range = box[j];
    if (range.low > range.high || range.high > budget)
      return fail(err, errc::malformed, j, "invalid split interval");
    signed_sum delta{}, charge{};
    if (__builtin_sub_overflow(j < bank.sites ? denominator : 0, sum.columns[j].value, &delta) ||
        __builtin_mul_overflow(delta, delta < 0 ? range.high : range.low, &charge) ||
        __builtin_add_overflow(bound, charge, &bound))
      return fail(err, errc::overflow, j, "split residual overflows");
  }
  return bound > limit || fail(err, errc::malformed, 0, "split leaf does not exclude the target");
}

bool check_hybrid_packing(const hybrid_bank& bank, topology_weight_slate_view slate, memory_budget& memory,
                          topology_bound_meter& work, hybrid_packing& result, error& err) noexcept {
  result = hybrid_packing{memory};
  if (!slate.data || !slate.size || slate.size > bank.rows.size())
    return fail(err, errc::malformed, slate.size, "invalid hybrid selection extent");
  if (slate.size > SIZE_MAX - bank.columns)
    return fail(err, errc::overflow, slate.size, "hybrid price extent overflows");

  row_sum sum{memory};
  buffer<topology_weight_fraction> masses{memory, true};
  buffer<uint64_t> prices{memory, true};
  if (!sum.initialize(bank, work, err) || !work.take(slate.size) || !masses.resize(slate.size, err) ||
      !work.take(bank.columns + slate.size) || !prices.resize(bank.columns + slate.size, err))
    return false;
  uint64_t denominator = 1;
  for (size_t i = 0; i < slate.size; ++i) {
    const auto& pick = slate.data[i];
    if (pick.row >= bank.rows.size() || !pick.weight.numerator || !pick.weight.denominator ||
        !bank.rows[pick.row].divisor)
      return fail(err, errc::malformed, i, "invalid hybrid selection or scale");
    masses[i] = pick.weight;
    if (!include_mass(masses[i], bank.rows[pick.row].divisor, denominator, work, err)) return false;
  }

  for (size_t i = 0; i < slate.size; ++i) {
    auto& price = prices[bank.columns + i];
    if (!checked_mul(masses[i].numerator, denominator / masses[i].denominator, price))
      return fail(err, errc::overflow, i, "hybrid slack price overflows");
    if (!sum.add(bank, slate.data[i].row, price, work, err)) return false;
  }
  // An occurrence has no objective budget. Its capacity comes from negative
  // coefficients on bridge rows, so validate only the final net load.
  for (size_t i = 0; i < bank.columns; ++i) {
    if (!work.take()) return false;
    const signed_sum capacity = i < bank.sites ? denominator : 0;
    const auto load = sum.columns[i].value;
    if (load > capacity) return fail(err, errc::malformed, i, "hybrid site or occurrence capacity exceeded");
    if (load < capacity - UINT64_MAX) return fail(err, errc::overflow, i, "hybrid residual price overflows");
    prices[i] = uint64_t(capacity - load);
  }
  uint64_t numerator{};
  if (sum.rhs > UINT64_MAX || !checked_mul(bank.base, denominator, numerator) ||
      !checked_add(numerator, uint64_t(sum.rhs), numerator))
    return fail(err, errc::overflow, 0, "hybrid objective overflows");
  result.prices = static_cast<buffer<uint64_t>&&>(prices);
  result.numerator = numerator;
  result.denominator = denominator;
  result.lower = numerator / denominator + uint64_t(numerator % denominator != 0);
  return true;
}

} // namespace matsen
