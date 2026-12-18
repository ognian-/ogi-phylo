#include "topology_certify_retention.hpp"
#include "topology_certify_wide.hpp"

#include <ogi/fallible_sort_u64.hpp>
#include <ogi/sha256.hpp>

namespace matsen::larch3::topology_receipt_detail {
namespace {
constexpr size_t limit = 256U << 20;

bool pin(const wide_job& job, size_t count, char (&hex)[64], topology_bound_meter& work,
         error& err) noexcept {
  if (job.checkpoint.empty() || job.bank_rows != count)
    return fail(err, errc::malformed, count, "active index requires the matching full bank");
  if (!work.take(job.checkpoint.size())) return false;
  ogi::sha256_digest digest{};
  if (!ogi::sha256({job.checkpoint.data(), job.checkpoint.size()}, digest))
    return fail(err, errc::overflow, count, "active bank digest failed");
  constexpr char digits[] = "0123456789abcdef";
  for (size_t j = 0; j < 32; ++j) {
    hex[2 * j] = digits[digest.bytes[j] >> 4];
    hex[2 * j + 1] = digits[digest.bytes[j] & 15];
  }
  return work.take(0);
}

struct writer {
  buffer<uint8_t>& data;
  topology_bound_meter& work;
  error& err;

  bool raw(ogi::string_view text) noexcept {
    const auto n = data.size();
    if (text.size() > limit - n) return fail(err, errc::resource_limit, n, "active checkpoint too large");
    if (!work.take(text.size()) ||
        (n + text.size() > data.capacity() && (!work.take(n) || !data.reserve(n < 4096        ? 8192
                                                                              : n < limit / 2 ? 2 * n
                                                                                              : limit,
                                                                              err))) ||
        !data.resize(n + text.size(), err))
      return false;
    __builtin_memcpy(data.data() + n, text.data(), text.size());
    return true;
  }
  bool number(uint64_t n) noexcept {
    char text[21];
    auto k = sizeof(text);
    do {
      text[--k] = char('0' + n % 10);
      n /= 10;
    } while (n);
    text[--k] = ' ';
    return raw({text + k, sizeof(text) - k});
  }
};

struct state {
  const wide_recipe& rows;
  buffer<uint8_t>& keep;
  wide_job& job;
  topology_bound_meter& work;
  error& err;

  bool valid() const noexcept {
    return (rows.primitives.size() <= keep.size() &&
            rows.cuts.size() == keep.size() - rows.primitives.size()) ||
           fail(err, errc::malformed, keep.size(), "invalid active bank dimensions");
  }

  bool include(size_t row, uint64_t& added) noexcept {
    if (!work.take()) return false;
    if (row >= keep.size()) return fail(err, errc::malformed, row, "invalid active row");
    if (!keep[row]) {
      keep[row] = 1;
      ++added;
    }
    return true;
  }

  // BANK1 allows a cut to depend on primitive ingredients only. There
  // is no recursive closure over other cuts in this format.
  bool ingredients(size_t row) noexcept {
    const auto n = rows.primitives.size();
    if (row < n) return true;
    const auto& c = rows.cuts[row - n];
    if (c.first > rows.inputs.size() || c.count > rows.inputs.size() - c.first)
      return fail(err, errc::malformed, row, "invalid active cut extent");
    for (size_t j = 0; j < c.count; ++j) {
      const auto i = rows.inputs[c.first + j].row;
      if (i >= n) return fail(err, errc::malformed, i, "invalid active cut ingredient");
      if (!include(i, job.compact_dependencies)) return false;
    }
    return true;
  }

  bool close() noexcept {
    if (!work.take(rows.cuts.size())) return false;
    for (size_t i = rows.primitives.size(); i < keep.size(); ++i)
      if (keep[i] && !ingredients(i)) return false;
    return true;
  }

  bool support(const buffer<topology_weight_selection>& picks) noexcept {
    for (const auto& p : picks)
      if (!include(p.row, job.compact_paid)) return false;
    return true;
  }

  bool excluded(const hybrid_bank& bank, size_t row, const uint32_t* point, bool& missed) noexcept {
    const auto& r = bank.rows[row];
    if (!work.take(r.count + 1)) return false;
    __int128_t sum{};
    for (size_t k = 0; k < r.count; ++k) {
      const auto a = bank.coefficients[r.first + k];
      if (__builtin_add_overflow(sum, __int128_t(a.value) * point[a.column], &sum))
        return fail(err, errc::overflow, row, "active challenger dot product overflow");
    }
    missed = sum < r.rhs;
    return true;
  }

  bool exact(const hybrid_bank& bank, const counter_points& points) noexcept {
    if (!points.full) return true;
    if (points.sites != bank.sites || points.stride != bank.columns || !points.stride || points.count > 64 ||
        points.count > points.coordinates.size() / points.stride)
      return fail(err, errc::malformed, points.stride, "incompatible active point columns");
    // Freeze the viability mask on the dependency-closed active bank.
    // Previously excluded points must not trigger irrelevant reactivation.
    uint64_t live = points.viable;
    for (auto mask = live; mask; mask &= mask - 1) {
      const auto k = __builtin_ctzll(mask);
      if (size_t(k) >= points.count) return fail(err, errc::malformed, k, "invalid active point mask");
      const auto* p = points.coordinates.data() + k * points.stride;
      for (size_t j = 0; j < keep.size(); ++j) {
        if (!work.take()) return false;
        if (!keep[j]) continue;
        bool missed{};
        if (!excluded(bank, j, p, missed)) return false;
        if (missed) {
          live &= ~(uint64_t{1} << k);
          break;
        }
      }
    }
    if (!live) return true;
    // Preserve all violations, even if an earlier row already separates
    // this point. Defer dependency activation until the full scan is done.
    uint64_t hits{};
    for (size_t j = 0; j < keep.size(); ++j) {
      if (!work.take()) return false;
      if (keep[j]) continue;
      for (auto mask = live; mask; mask &= mask - 1) {
        const auto k = __builtin_ctzll(mask);
        bool missed{};
        if (!excluded(bank, j, points.coordinates.data() + k * points.stride, missed)) return false;
        if (!missed) continue;
        hits |= uint64_t{1} << k;
        if (!include(j, job.compact_exact)) return false;
      }
    }
    job.compact_hits += __builtin_popcountll(hits);
    return close();
  }
};

struct prices {
  topology_bound_meter& work;
  buffer<double> gap;
  static bool compare(void* ptr, uint64_t i, uint64_t j, int& cmp) noexcept {
    auto& p = *static_cast<prices*>(ptr);
    if (!p.work.take()) return false;
    const auto a = p.gap[i], b = p.gap[j];
    cmp = a != b ? (a > b ? -1 : 1) : (i < j ? -1 : int(i != j));
    return true;
  }
  static bool swap(void* ptr, ogi::u64_sort_swap_kind) noexcept {
    return static_cast<prices*>(ptr)->work.take();
  }
};

bool price(state& s, const hybrid_bank& bank, const hybrid_repack& opt, memory_budget& memory) noexcept {
  if (!s.job.reactivate) return true;
  if (opt.dual.size() != bank.columns)
    return fail(s.err, errc::malformed, opt.dual.size(), "incompatible active prices");
  prices ranking{s.work, buffer<double>{memory, true}};
  buffer<uint64_t> order{memory, true};
  if (!s.work.take(s.keep.size()) || !ranking.gap.resize(s.keep.size(), s.err) ||
      !order.reserve(s.keep.size(), s.err))
    return false;
  for (size_t i = 0; i < s.keep.size(); ++i) {
    if (!s.work.take()) return false;
    if (s.keep[i]) continue;
    const auto& r = bank.rows[i];
    if (!s.work.take(r.count)) return false;
    double gap = double(r.rhs), scale = 1;
    for (size_t j = 0; j < r.count; ++j) {
      const auto a = bank.coefficients[r.first + j];
      const double v = double(a.value);
      gap -= opt.dual[a.column] * v;
      if (__builtin_fabs(v) > scale) scale = __builtin_fabs(v);
    }
    gap /= scale;
    if (!__builtin_isfinite(gap)) return fail(s.err, errc::malformed, i, "nonfinite dormant price");
    if (gap <= 1e-8) continue;
    ranking.gap[i] = gap;
    if (!order.push(i, s.err)) return false;
  }
  s.job.compact_priced += order.size();
  if (order.empty()) return true;
  if (!ogi::controlled_fallible_sort_u64(order.data(), order.size(), prices::compare, &ranking,
                                         {&ranking, prices::swap}))
    return false;
  auto remaining = s.job.reactivate;
  for (auto i : order) {
    if (!remaining) break;
    if (!s.work.take()) return false;
    if (s.keep[i]) continue;
    if (!s.include(i, s.job.compact_restored) || !s.ingredients(i)) return false;
    --remaining;
  }
  return true;
}
} // namespace

bool load_retention(wide_job& job, buffer<uint8_t>& keep, topology_bound_meter& work, error& err) noexcept {
  char hex[64];
  if (!pin(job, keep.size(), hex, work, err)) return false;
  ogi::io::owned_readonly_file file{};
  ogi::io::readonly_file_status s{};
  if (!job.compact_in || file.open_readonly(job.compact_in, true) || file.inspect(s) || !s.regular ||
      s.negative_size || !s.bytes || s.bytes > limit || file.map_readonly(s.bytes))
    return fail(err, errc::io, 0, "cannot read active index (limit 256 MiB)");
  if (!work.take(s.bytes * 2 + keep.size())) return false;
  counter_tokens reader{{reinterpret_cast<const char*>(file.view().data), size_t(s.bytes)}};
  uint64_t n{}, count{};
  if (reader.next() != "ACTIVE1" || reader.next() != ogi::string_view{hex, sizeof(hex)} ||
      !reader.number(n) || n != keep.size() || !reader.number(count) || count > n)
    return fail(err, errc::malformed, reader.offset, "invalid or mismatched active index header");
  for (auto& v : keep) v = 0;
  uint64_t prev{};
  for (size_t j = 0; j < count; ++j) {
    uint64_t row{};
    if (reader.next() != "A" || !reader.number(row) || row >= n || (j && row <= prev))
      return fail(err, errc::malformed, reader.offset, "invalid active row ordinal");
    keep[row] = 1;
    prev = row;
  }
  if (!reader.next().empty()) return fail(err, errc::malformed, reader.offset, "trailing active data");
  job.compact_loaded += count;
  return work.take(0);
}

bool save_retention(wide_job& job, const buffer<uint8_t>& keep, topology_bound_meter& work,
                    error& err) noexcept {
  char hex[64];
  if (!pin(job, keep.size(), hex, work, err) || !work.take(2 * keep.size())) return false;
  uint64_t count{};
  for (auto bit : keep) count += bit != 0;
  auto& data = job.compact_index;
  data.clear();
  writer w{data, work, err};
  if (!w.raw("ACTIVE1 ") || !w.raw({hex, sizeof(hex)}) || !w.number(keep.size()) || !w.number(count) ||
      !w.raw("\n"))
    return false;
  for (size_t i = 0; i < keep.size(); ++i)
    if (keep[i] && (!w.raw("A") || !w.number(i) || !w.raw("\n"))) return false;
  job.compact_bytes = data.size();
  return true;
}

bool close_retention(const wide_recipe& rows, buffer<uint8_t>& keep, wide_job& job, topology_bound_meter& work,
                     error& err) noexcept {
  state s{rows, keep, job, work, err};
  return s.valid() && s.close();
}

bool protect_restart(const wide_recipe& rows, const buffer<hybrid_basis_index>& binding,
                     buffer<uint8_t>& keep, wide_job& job, topology_bound_meter& work, error& err) noexcept {
  state s{rows, keep, job, work, err};
  if (!s.valid()) return false;
  for (const auto& k : binding)
    if (!s.include(k.row, job.compact_forced)) return false;
  for (const auto& p : rows.selection)
    if (!s.include(p.row, job.compact_forced)) return false;
  return s.close();
}

bool retain_rows(const wide_recipe& rows, const hybrid_carry& carry,
                 const buffer<topology_weight_selection>& best, buffer<uint8_t>& keep, wide_job& job,
                 topology_bound_meter& work, error& err) noexcept {
  state s{rows, keep, job, work, err};
  if (!s.valid() || !work.take(keep.size() + carry.active.size())) return false;
  for (auto& bit : keep) bit = 0;
  if (!s.support(rows.selection) || !s.support(best)) return false;
  // Basic slacks are encoded as full bank size plus a representative
  // column. Only actual decisions have a full-bank row to retain.
  for (const auto& a : carry.active)
    if (a.row < keep.size() && !s.include(a.row, job.compact_basics)) return false;
  return s.close();
}

bool restore_rows(const hybrid_bank& bank, const wide_recipe& rows, const counter_points& points,
                  const hybrid_repack* opt, buffer<uint8_t>& keep, wide_job& job, memory_budget& memory,
                  topology_bound_meter& work, error& err) noexcept {
  state s{rows, keep, job, work, err};
  if (bank.rows.size() != keep.size())
    return fail(err, errc::malformed, keep.size(), "mismatched active row count");
  if (!s.valid() || !s.close()) return false;
  return opt ? price(s, bank, *opt, memory) : s.exact(bank, points);
}
} // namespace matsen::larch3::topology_receipt_detail
