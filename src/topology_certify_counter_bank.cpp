#include "topology_certify_counter.hpp"
#include "topology_certify_wide.hpp"

#include <ogi/io/owned_readonly_file.hpp>
#include <ogi/parse_decimal_u64.hpp>

namespace matsen::larch3::topology_receipt_detail {
namespace {
constexpr size_t limit = 256U << 20;

// Ignore supplied coefficients, then compare the entire canonical file
// with its reconstruction before allowing even an advisory solve.
struct reader {
  ogi::string_view text;
  topology_bound_meter& work;
  error& err;
  size_t offset{};

  bool end(char sep) noexcept {
    while (offset < text.size() && text[offset] != sep) ++offset;
    if (offset >= text.size()) return false;
    ++offset;
    return true;
  }
  bool tag(ogi::string_view name) noexcept {
    const auto first = offset;
    return end(' ') && text.substr(first, offset - first - 1) == name;
  }
  bool number(uint64_t& v, char sep = ' ') noexcept {
    const auto first = offset;
    return end(sep) && ogi::parse_decimal_u64(text.substr(first, offset - first - 1), v);
  }

  template<class T> bool add(buffer<T>& dst, const T& v) noexcept {
    return (dst.size() < dst.capacity() || work.take(dst.size())) && dst.push(v, err);
  }

  bool decode(wide_recipe& rows, bool standalone) noexcept {
    uint64_t sites{}, columns{}, base{}, np{}, nc{};
    if (!tag("BANK1") || !number(sites) || !number(columns) || !number(base) ||
        !number(np) || !number(nc, '\n') || np < rows.primitives.size() || nc < rows.cuts.size() ||
        np > text.size() || nc > text.size()) return false;
    for (size_t i = 0; i < np + nc; ++i)
      if (!work.take() || !end('\n')) return false;
    for (size_t i = 0; i < np; ++i) {
      if (!work.take()) return false;
      if (i < rows.primitives.size()) {
        if (!end('\n')) return false;
        continue;
      }
      uint64_t kind{}, index{}, count{};
      if (!tag("P") || !number(kind) || !number(index)) return false;
      const bool basic = standalone && kind <= unsigned(hybrid_kind::bridge);
      if (!number(count, basic ? '\n' : ' ') || count > text.size()) return false;
      if (basic) {
        if (count || !add(rows.primitives, {hybrid_kind(kind), index, 0, 0})) return false;
        continue;
      }
      if (
          (kind != unsigned(hybrid_kind::incidence) && kind != unsigned(hybrid_kind::shape) &&
           kind != unsigned(hybrid_kind::diversity) && kind != unsigned(hybrid_kind::connector) &&
           kind != unsigned(hybrid_kind::network) && kind != unsigned(hybrid_kind::cycle) &&
           kind != unsigned(hybrid_kind::triple) && kind != unsigned(hybrid_kind::center) &&
           kind != unsigned(hybrid_kind::fiber) && kind != unsigned(hybrid_kind::hidden) &&
           kind != unsigned(hybrid_kind::paths)) ||
          !count || !add(rows.primitives, {hybrid_kind(kind), index, rows.labels.size(), size_t(count)}))
        return false;
      for (size_t j = 0; j < count; ++j) {
        uint64_t x{}, y{};
        if (!work.take() || !number(x) || !number(y, j+1 == count ? '\n' : ' ') ||
            !add(rows.labels, {x,y})) return false;
      }
    }
    for (size_t i = 0; i < nc; ++i) {
      if (!work.take()) return false;
      if (i < rows.cuts.size()) {
        if (!end('\n')) return false;
        continue;
      }
      uint64_t divisor{}, count{};
      if (!tag("K") || !number(divisor) || !number(count) || !count || count > np ||
          !add(rows.cuts, {rows.inputs.size(), size_t(count), divisor})) return false;
      for (size_t j = 0; j < count; ++j) {
        uint64_t x{}, y{};
        if (!work.take() || !number(x) || x >= np || !number(y, j+1 == count ? '\n' : ' ') ||
            !add(rows.inputs, {size_t(x),y})) return false;
      }
    }
    return offset == text.size();
  }
};

struct encoder {
  buffer<uint8_t>& data;
  topology_bound_meter& work;
  error& err;

  bool raw(ogi::string_view s) noexcept {
    const auto n = data.size();
    if (s.size() > limit - n) return fail(err, errc::resource_limit, n, "bank too large");
    if (!work.take(s.size()) ||
        (n + s.size() > data.capacity() && (!work.take(n) ||
          !data.reserve(n < 4096 ? 8192 : n < limit/2 ? 2*n : limit, err))) ||
        !data.resize(n + s.size(), err)) return false;
    __builtin_memcpy(data.data() + n, s.data(), s.size());
    return true;
  }
  bool number(uint64_t n, bool negative = false) noexcept {
    char tmp[22];
    auto i = sizeof(tmp);
    do {
      tmp[--i] = char('0' + n % 10);
      n /= 10;
    } while (n);
    if (negative) tmp[--i] = '-';
    tmp[--i] = ' ';
    return raw({tmp+i, sizeof(tmp)-i});
  }
  bool write(const hybrid_bank& bank, const wide_recipe& rows) noexcept {
    data.clear();
    if (!raw("BANK1") || !number(bank.sites) || !number(bank.columns) || !number(bank.base) ||
        !number(rows.primitives.size()) || !number(rows.cuts.size()) || !raw("\n")) return false;
    for (const auto& r : bank.rows) {
      if (!raw("R") || !number(r.rhs) || !number(r.divisor) || !number(r.count)) return false;
      for (size_t i = 0; i < r.count; ++i) {
        auto [key,v] = bank.coefficients[r.first+i];
        const auto magnitude = v < 0 ? uint64_t(0) - uint64_t(v) : uint64_t(v);
        if (!number(key) || !number(magnitude, v < 0)) return false;
      }
      if (!raw("\n")) return false;
    }
    for (const auto& p : rows.primitives) {
      if (!raw("P") || !number(unsigned(p.kind)) || !number(p.index) || !number(p.count)) return false;
      for (size_t i = 0; i < p.count; ++i) {
        const auto [x,y] = rows.labels[p.first+i];
        if (!number(x) || !number(y)) return false;
      }
      if (!raw("\n")) return false;
    }
    for (const auto& c : rows.cuts) {
      if (!raw("K") || !number(c.divisor) || !number(c.count)) return false;
      for (size_t i = 0; i < c.count; ++i) {
        const auto [x,y] = rows.inputs[c.first+i];
        if (!number(x) || !number(y)) return false;
      }
      if (!raw("\n")) return false;
    }
    return true;
  }
};
} // namespace

bool resume_counter(const char* path, wide_recipe& rows, wide_job& job, topology_bound_meter& work,
                    error& err, bool standalone) noexcept {
  auto& input = job.imported;
  ogi::io::readonly_file_status s{};
  if (input.open_readonly(path, true) || input.inspect(s) || !s.regular || s.negative_size ||
      !s.bytes || s.bytes > limit || input.map_readonly(s.bytes))
    return fail(err, errc::io, 0, "cannot read bank (limit 256 MiB)");
  if (!work.take(s.bytes * 2)) return false;
  const auto* data = reinterpret_cast<const char*>(input.view().data);
  reader read{{data, size_t(s.bytes)}, work, err};
  if (!read.decode(rows, standalone)) {
    if (err.code != errc::none || work.stop != topology_bound_stop::none) return false;
    return fail(err, errc::malformed, read.offset, "invalid bank recipe");
  }
  job.bank_loaded = s.bytes;
  return true;
}

bool snapshot_counter(const hybrid_bank& bank, const wide_recipe& rows, wide_job& job,
                      topology_bound_meter& work, error& err) noexcept {
  encoder out{job.checkpoint, work, err};
  if (!out.write(bank, rows)) return false;
  if (job.imported.is_mapped()) {
    const auto source = job.imported.view();
    const auto n = job.checkpoint.size();
    if (!work.take(n)) return false;
    if (n != source.size() || __builtin_memcmp(source.data, job.checkpoint.data(), n))
      return fail(err, errc::malformed, 0, "bank differs from reconstructed rows");
    if (job.imported.finish()) return fail(err, errc::io, 0, "bank close failed");
  }
  job.bank_rows = bank.rows.size();
  job.bank_columns = bank.columns;
  job.bank_base = bank.base;
  return true;
}

bool counter_points::survivors(const hybrid_bank& bank, uint64_t& live,
                               topology_bound_meter& work, error& err) const noexcept {
  live = viable;
  if (!full) return true;
  if (stride != bank.columns || sites != bank.sites)
    return fail(err, errc::malformed, 0, "point dimensions differ from bank");
  for (auto mask = viable; mask; mask &= mask-1) {
    const auto i = __builtin_ctzll(mask);
    const auto* x = coordinates.data() + i * stride;
    for (const auto& r : bank.rows) {
      if (!work.take(r.count + 1)) return false;
      __int128_t sum{};
      for (size_t j = 0; j < r.count; ++j) {
        const auto cell = bank.coefficients[r.first + j];
        if (__builtin_add_overflow(sum, __int128_t(cell.value) * x[cell.column], &sum))
          return fail(err, errc::overflow, i, "point evaluation overflow");
      }
      if (sum < r.rhs) {
        live &= ~(uint64_t(1) << i);
        break;
      }
    }
  }
  return true;
}

bool counter_points::filter(const hybrid_bank& bank, wide_job& job, bool initial,
                            topology_bound_meter& work, error& err) noexcept {
  if (!full) return true;
  uint64_t live{};
  if (!survivors(bank, live, work, err)) return false;
  viable = live;
  job.point_live = __builtin_popcountll(viable);
  if (initial) {
    job.point_initial = job.point_live;
    job.point_stale = count - job.point_live;
  }
  job.point_eliminated = job.point_initial - job.point_live;
  return true;
}
} // namespace matsen::larch3::topology_receipt_detail
