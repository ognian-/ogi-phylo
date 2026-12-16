#include "topology_certify_archive.hpp"
#include "topology_certify_wide.hpp"

#include <ogi/fallible_sort_u64.hpp>

namespace matsen::larch3::topology_receipt_detail {
namespace {
constexpr uint64_t max_file = 64U << 20;
constexpr size_t max_width = topology_projected_block::capacity;
constexpr double tolerance = 1e-8;
static_assert(max_width <= 32);

struct record {
  size_t ordinal{}, first{}, width{}, next{};
  uint64_t debit{}, hits{}, mass{};
  double price{};
  bool active{}, selected{};
};

struct bucket {
  uint64_t word{};
  size_t generation{};
};

struct archive {
  topology_bound_input input;
  const counter_points& points;
  const hybrid_repack& opt;
  const hybrid_bank& bank;
  wide_recipe& batch;
  wide_job& job;
  memory_budget& memory;
  topology_bound_meter& work;
  error& err;
  buffer<record> rows{memory, true};
  buffer<uint64_t> terms{memory, true}, order{memory, true}, words{memory, true};
  buffer<size_t> heads{memory, true}, touched{memory, true};
  buffer<bucket> table{memory, true};

  template <class T> bool add(buffer<T>& dst, const T& item) noexcept {
    return work.take() && (dst.size() < dst.capacity() || work.take(dst.size())) && dst.push(item, err);
  }

  // The key is the sorted support. Every archive normal has unit entries
  // and a uniquely determined all-terminal right hand side.
  bool locate(const uint64_t* sites, size_t width, size_t& slot, size_t& id) noexcept {
    uint64_t hash = width;
    if (!work.take(width)) return false;
    for (size_t j = 0; j < width; ++j) hash = hash * 1000033 + sites[j];
    slot = hash % heads.size();
    for (id = heads[slot]; id; id = rows[id - 1].next) {
      if (!work.take()) return false;
      const auto& row = rows[id - 1];
      if (row.width != width) continue;
      if (!work.take(width)) return false;
      size_t k{};
      while (k < width && terms[row.first + k] == sites[k]) ++k;
      if (k == width) break;
    }
    return true;
  }

  bool read() noexcept {
    ogi::io::owned_readonly_file file{};
    ogi::io::readonly_file_status s{};
    if (!job.archive_path || file.open_readonly(job.archive_path, true) || file.inspect(s) || !s.regular ||
        s.negative_size || !s.bytes || s.bytes > max_file || file.map_readonly(s.bytes))
      return fail(err, errc::io, 0, "cannot read dormant archive (limit 64 MiB)");
    job.archive_bytes = s.bytes;
    if (!work.take(2 * s.bytes)) return false;
    counter_tokens reader{{reinterpret_cast<const char*>(file.view().data), size_t(s.bytes)}};
    uint64_t n{}, sites{};
    if (reader.next() != "DORMANT1" || !reader.number(sites) || sites != input.sites || !reader.number(n) ||
        !n || n > 1000000 || n > s.bytes)
      return fail(err, errc::malformed, 0, "invalid dormant header");
    if (!work.take(2 * n + 1) || !heads.resize(2 * n + 1, err)) return false;
    for (size_t i = 0; i < n; ++i) {
      uint64_t width{}, key[max_width]{};
      if (!reader.number(width) || width < 2 || width > max_width)
        return fail(err, errc::malformed, reader.offset, "invalid dormant width");
      for (size_t j = 0; j < width; ++j)
        if (!reader.number(key[j]) || !key[j] || key[j] > sites || (j && key[j] <= key[j - 1]))
          return fail(err, errc::malformed, reader.offset, "invalid dormant coordinate");
      ++job.archive_read;
      size_t slot{}, id{};
      if (!locate(key, width, slot, id)) return false;
      if (id) continue;
      if (!add(rows, {i, terms.size(), size_t(width), heads[slot]})) return false;
      heads[slot] = rows.size();
      for (size_t j = 0; j < width; ++j)
        if (!add(terms, key[j])) return false;
      ++job.archive_unique;
    }
    return reader.next().empty() || fail(err, errc::malformed, reader.offset, "trailing dormant data");
  }

  // Encode differences from the reference in two bits per coordinate.
  // Reference and unchanged tips share code zero. Only touched leaves
  // need to be traversed or cleared between sparse projections.
  bool debit(record& r) noexcept {
    touched.clear();
    uint64_t base{};
    if (!work.take(r.width)) return false;
    for (size_t j = 0; j < r.width; ++j) {
      const auto& col = input.columns[terms[r.first + j] - 1];
      unsigned states = col.reference_mask;
      if (!states || states > 8 || (states & (states - 1)) || col.size > input.leaves ||
          (col.size && !col.deviations))
        return fail(err, errc::invalid_graph, j, "invalid dormant observation");
      const auto ref = __builtin_ctz(states);
      for (size_t k = 0; k < col.size; ++k) {
        if (!work.take()) return false;
        const auto [tip, allele] = col.deviations[k];
        if (!allele || allele > 8 || (allele & (allele - 1)) || allele == col.reference_mask ||
            tip >= input.leaves || (k && tip <= col.deviations[k - 1].leaf))
          return fail(err, errc::invalid_graph, k, "invalid dormant allele");
        states |= allele;
        if (!words[tip] && !add(touched, size_t(tip))) return false;
        words[tip] |= uint64_t(__builtin_ctz(unsigned(allele)) ^ ref) << (2 * j);
      }
      base += __builtin_popcount(states) - 1;
    }
    size_t variants{};
    const auto generation = r.ordinal + 1;
    for (auto tip : touched) {
      if (!work.take()) return false;
      const auto key = words[tip];
      words[tip] = 0;
      auto pos = (key * 0x9e3779b97f4a7c15ULL) % table.size();
      while (table[pos].generation == generation && table[pos].word != key) {
        if (!work.take()) return false;
        if (++pos == table.size()) pos = 0;
      }
      if (table[pos].generation != generation) {
        table[pos] = {key, generation};
        ++variants;
      }
    }
    // A nonpositive excess adds nothing to the nonnegative site variables.
    r.debit = variants > base ? variants - base : 0;
    return true;
  }

  // Include prior P 0 weighted rows and cuts, independent of recipe type.
  bool mark_active() noexcept {
    for (const auto& a : bank.rows) {
      if (!work.take()) return false;
      if (a.count < 2 || a.count > max_width) continue;
      uint64_t key[max_width]{};
      const auto* cells = bank.coefficients.data() + a.first;
      const auto weight = cells[0].value;
      if (weight <= 0) continue;
      if (!work.take(a.count)) return false;
      size_t j{};
      for (; j < a.count; ++j) {
        if (cells[j].column >= input.sites || cells[j].value != weight) break;
        size_t k = j;
        while (k && key[k - 1] > cells[j].column + 1) {
          if (!work.take()) return false;
          key[k] = key[k - 1];
          --k;
        }
        key[k] = cells[j].column + 1;
      }
      if (j != a.count) continue;
      size_t slot{}, id{};
      if (!locate(key, a.count, slot, id)) return false;
      if (id && rows[id - 1].debit <= a.rhs / uint64_t(weight)) rows[id - 1].active = true;
    }
    return true;
  }

  // At most 32 nonnegative uint32_t coordinates, with <= UINT32_MAX leaves.
  int64_t deficit(const record& r, size_t point) const noexcept {
    int64_t z = int64_t(r.debit);
    const auto* p = points.coordinates.data() + point * points.stride;
    for (size_t j = 0; j < r.width; ++j) z -= p[terms[r.first + j] - 1];
    return z;
  }

  bool price() noexcept {
    for (size_t i = 0; i < rows.size(); ++i) {
      auto& r = rows[i];
      if (!work.take((r.width + 1) * (points.count + 1))) return false;
      r.price = double(r.debit);
      for (size_t j = 0; j < r.width; ++j) r.price -= opt.dual[terms[r.first + j] - 1];
      if (!__builtin_isfinite(r.price)) return fail(err, errc::malformed, i, "invalid archive LP prices");
      if (points.full) {
        for (auto mask = points.viable; mask; mask &= mask - 1) {
          const auto k = __builtin_ctzll(mask);
          const auto d = deficit(r, k);
          if (d > 0) {
            r.hits |= uint64_t{1} << k;
            r.mass += uint64_t(d);
          }
        }
      }
      if (r.active) {
        ++job.archive_active;
        continue;
      }
      if (!r.debit) continue;
      job.archive_exact += r.hits != 0;
      job.archive_priced += r.price > tolerance;
      if ((r.hits || r.price > tolerance) && !add(order, uint64_t(i))) return false;
    }
    return true;
  }

  static bool compare(void* ptr, uint64_t ia, uint64_t ib, int& cmp) noexcept {
    auto& self = *static_cast<archive*>(ptr);
    if (!self.work.take()) return false;
    const auto& a = self.rows[ia];
    const auto& b = self.rows[ib];
    const auto ha = __builtin_popcountll(a.hits), hb = __builtin_popcountll(b.hits);
    if (ha != hb)
      cmp = ha > hb ? -1 : 1;
    else if (a.mass != b.mass)
      cmp = a.mass > b.mass ? -1 : 1;
    else if (a.price != b.price)
      cmp = a.price > b.price ? -1 : 1;
    else
      cmp = ia < ib ? -1 : int(ia != ib);
    return true;
  }

  static bool charge_swap(void* ptr, ogi::u64_sort_swap_kind) noexcept {
    return static_cast<archive*>(ptr)->work.take();
  }

  bool select() noexcept {
    if (order.empty() || !job.archive_limit) return true;
    if (!ogi::controlled_fallible_sort_u64(order.data(), order.size(), compare, this, {this, charge_swap}))
      return false;
    for (size_t i = 0; i < order.size() && i < job.archive_limit; ++i) {
      auto& r = rows[order[i]];
      r.selected = true;
      if (!add(batch.primitives, {hybrid_kind::diversity, r.debit, batch.labels.size(), r.width}))
        return false;
      for (size_t j = 0; j < r.width; ++j)
        if (!add(batch.labels, {terms[r.first + j], 1})) return false;
    }
    return true;
  }

  bool raw(ogi::string_view text) noexcept {
    auto& dst = job.archive_history;
    const auto n = dst.size();
    constexpr size_t limit = 256U << 20;
    if (text.size() > limit - n) return fail(err, errc::resource_limit, n, "archive history too large");
    if (!work.take(text.size()) ||
        (n + text.size() > dst.capacity() && (!work.take(n) || !dst.reserve(n < 4096        ? 8192
                                                                            : n < limit / 2 ? 2 * n
                                                                                            : limit,
                                                                            err))) ||
        !dst.resize(n + text.size(), err))
      return false;
    __builtin_memcpy(dst.data() + n, text.data(), text.size());
    return true;
  }

  bool number(uint64_t v, bool negative = false) noexcept {
    char text[22];
    auto k = sizeof(text);
    do {
      text[--k] = char('0' + v % 10);
      v /= 10;
    } while (v);
    if (negative) text[--k] = '-';
    text[--k] = ' ';
    return raw({text + k, sizeof(text) - k});
  }

  bool history() noexcept {
    // MARGINS1 keeps one exact site key per unique proposal. Emit all
    // POINTS2 signed deficits, even for retired points, with the current
    // viability mask. LP advice is a separate binary64 bit pattern.
    job.archive_history.clear();
    const auto count = points.full ? points.count : 0;
    if (!raw("MARGINS1") || !number(input.sites) || !number(rows.size()) || !number(count) ||
        !number(points.full ? points.viable : 0) || !number(opt.converged) || !raw("\n"))
      return false;
    for (const auto& r : rows) {
      if (!work.take(r.width * count) || !raw("R") || !number(r.ordinal) || !number(r.debit) ||
          !number(r.active) || !number(r.selected) || !number(r.hits) ||
          !number(__builtin_bit_cast(uint64_t, r.price)) || !number(r.width))
        return false;
      for (size_t i = 0; i < r.width; ++i)
        if (!number(terms[r.first + i])) return false;
      for (size_t k = 0; k < count; ++k) {
        const auto d = deficit(r, k);
        if (!number(uint64_t(d < 0 ? -d : d), d < 0)) return false;
      }
      if (!raw("\n")) return false;
    }
    return true;
  }

  bool run() noexcept {
    if (!input.columns || !input.sites || !input.leaves || input.leaves > UINT32_MAX ||
        input.leaves > (SIZE_MAX - 1) / 2 || opt.dual.size() < input.sites ||
        (points.full && (points.count > 64 || points.stride < input.sites ||
                         points.coordinates.size() / points.stride < points.count)))
      return fail(err, errc::malformed, 0, "invalid archive input");
    if (!read() || !work.take(3 * input.leaves + 1) || !words.resize(input.leaves, err) ||
        !table.resize(2 * input.leaves + 1, err))
      return false;
    for (auto& r : rows)
      if (!debit(r)) return false;
    return mark_active() && price() && select() && (!job.archive_out || history());
  }
};
} // namespace

bool separate_archive(topology_bound_input input, const counter_points& points, const hybrid_repack& opt,
                      const hybrid_bank& bank, wide_recipe& batch, wide_job& job, memory_budget& memory,
                      topology_bound_meter& work, error& err) noexcept {
  archive scan{input, points, opt, bank, batch, job, memory, work, err};
  return scan.run();
}
} // namespace matsen::larch3::topology_receipt_detail
