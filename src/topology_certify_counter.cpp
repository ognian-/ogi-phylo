#include "topology_certify_counter.hpp"
#include "topology_certify_conflicts.hpp"
#include "topology_certify_shape_search.hpp"
#include "topology_certify_wide.hpp"

#include <ogi/io/owned_readonly_file.hpp>
#include <ogi/parse_decimal_u64.hpp>

namespace matsen::larch3::topology_receipt_detail {
namespace {
constexpr size_t byte_limit = 64U << 20;
struct tokens {
  ogi::string_view text;
  size_t offset{};
  static bool space(char c) noexcept { return c == ' ' || c == '\t' || c == '\r' || c == '\n'; }
  ogi::string_view next() noexcept {
    while (offset < text.size() && space(text[offset])) ++offset;
    const auto first = offset;
    while (offset < text.size() && !space(text[offset])) ++offset;
    return {text.data() + first, offset - first};
  }
  bool number(uint64_t& v) noexcept { return ogi::parse_decimal_u64(next(), v); }
};
} // namespace

bool counter_points::load(const char* path, size_t columns, topology_bound_meter& work, error& err) noexcept {
  ogi::io::owned_readonly_file input{};
  ogi::io::readonly_file_status s{};
  if (!path || input.open_readonly(path, true) || input.inspect(s) || !s.regular || s.negative_size ||
      !s.bytes || s.bytes > byte_limit || input.map_readonly(s.bytes))
    return fail(err, errc::io, 0, "cannot read point file (limit 64 MiB)");
  return parse({reinterpret_cast<const char*>(input.view().data), input.view().size()}, columns, work, err);
}

bool counter_points::parse(ogi::string_view text, size_t columns, topology_bound_meter& work,
                           error& err) noexcept {
  count = sites = stride = viable = covered = 0;
  full = false;
  bytes = text.size();
  coordinates.clear();
  for (auto& h : hits) h = 0;
  if (!bytes || bytes > byte_limit) return fail(err, errc::malformed, 0, "invalid point file size");
  if (!work.take(bytes * 2)) return false;
  tokens r{text};
  uint64_t n{}, width{};
  const auto tag = r.next();
  full = tag == "POINTS2";
  if ((!full && tag != "POINTS1") || !r.number(n) || !r.number(width) || !n || n > 64 ||
      !columns || (full ? width < columns : width != columns) || width > bytes / n)
    return fail(err, errc::malformed, 0, "invalid point header or column count");
  if (!work.take(n*width) || !coordinates.resize(n*width, err)) return false;
  for (auto& v : coordinates) {
    uint64_t x{};
    if (!r.number(x) || x > UINT32_MAX) {
      coordinates.clear();
      return fail(err, errc::malformed, r.offset, "invalid point coordinate");
    }
    v = uint32_t(x);
  }
  if (!r.next().empty() || !work.take(0)) {
    coordinates.clear();
    return fail(err, errc::malformed, r.offset, "trailing point data");
  }
  sites = columns;
  stride = size_t(width);
  viable = UINT64_MAX >> (64 - n);
  count = size_t(n);
  return true;
}

namespace {

// A candidate's support is either the charged suffix of a primitive or
// the three sites of a triangle. Deduplicate on the exact integer row,
// across panels, ranks and witnesses. Index zero is a valid primitive.
struct proposal {
  size_t first{}, width{}, tips{}, next{}, ordinal{SIZE_MAX};
  uint64_t debit{}, mask{};
  size_t edges[3]{};
  double merit{};
};

struct separator {
  topology_bound_input input;
  const hybrid_bank& bank;
  const hybrid_repack& opt;
  counter_points& points;
  wide_recipe& rows;
  wide_job& job;
  memory_budget& memory;
  topology_bound_meter& work;
  error& err;
  buffer<double> prices{memory, true};
  buffer<size_t> heads{memory, true}, active{memory, true};
  buffer<proposal> catalog{memory, true};
  buffer<hybrid_label> labels{memory, true};

  template<class T> bool push(buffer<T>& dst, const T& v) noexcept {
    return work.take(1) && (dst.size() < dst.capacity() || work.take(dst.size())) && dst.push(v, err);
  }

  // At most 64 factors of at most 65535 on uint32_t coordinates. Debit,
  // dot product and the strict comparison all fit into 64 bits.
  bool price(proposal& p) noexcept {
    if (!work.take((p.width+1)*(points.count+1))) return false;
    const auto* z = labels.data() + p.first + p.tips;
    double gap = double(p.debit), scale{1};
    for (size_t j = 0; j < p.width; ++j) {
      gap -= opt.dual[z[j].block - 1] * double(z[j].tip);
      if (double(z[j].tip) > scale) scale = double(z[j].tip);
    }
    double positive{};
    for (size_t k = 0; k < points.count; ++k) {
      if (points.full && !((points.viable & ~points.covered) >> k & 1)) continue;
      const auto* x = points.coordinates.data() + k * points.stride;
      uint64_t dot{};
      for (size_t j = 0; j < p.width; ++j) dot += z[j].tip * x[z[j].block - 1];
      if (dot >= p.debit) continue;
      p.mask |= uint64_t{1} << k;
      positive += double(p.debit - dot);
    }
    // A violated row may still be expensive on the current dual. Prefer
    // large normalized violations but keep rows hitting a rare point.
    p.merit = (positive / double(points.count) + scale + (gap > 0 ? gap : 0)) /
              (scale + (gap < 0 ? -gap : 0));
    return true;
  }

  bool record(proposal p, const hybrid_label* data, size_t& id) noexcept {
    if (p.width < 2 || p.width > 64 || p.tips > 7 || !work.take(p.width))
      return fail(err, errc::invalid_graph, p.width, "invalid counter projection");
    uint64_t hash = p.debit;
    const auto* z = data + p.tips;
    for (size_t j = 0; j < p.width; ++j) {
      if (!z[j].block || z[j].block > points.sites || !z[j].tip || z[j].tip > 65535)
        return fail(err, errc::invalid_graph, j, "invalid counter projection factor");
      hash = hash * 1000033 + 131 * z[j].block + z[j].tip;
    }
    auto& head = heads[hash % heads.size()];
    for (size_t link = head; link; link = catalog[link-1].next) {
      if (!work.take()) return false;
      const auto& q = catalog[link-1];
      if (p.debit != q.debit || p.width != q.width || bool(p.tips) != bool(q.tips)) continue;
      if (!work.take(p.width)) return false;
      const auto* old = labels.data() + q.first + q.tips;
      size_t j{};
      for (; j < p.width && old[j].block == z[j].block && old[j].tip == z[j].tip; ++j) {}
      if (j != p.width) continue;
      if (p.ordinal == SIZE_MAX) ++job.duplicates;
      id = link - 1;
      return true;
    }
    id = catalog.size();
    p.first = labels.size();
    p.next = head;
    for (size_t j = 0; j < p.width + p.tips; ++j)
      if (!push(labels, data[j])) return false;
    if (p.ordinal == SIZE_MAX) {
      ++job.point_offers;
      if (!price(p)) return false;
      if (p.mask) {
        ++job.point_hits;
        if (!push(active, id)) return false;
      }
    }
    head = id + 1;
    return push(catalog, p);
  }

  bool shape(const wide_recipe& src, size_t i, uint64_t debit, size_t ordinal, size_t& id) noexcept {
    const auto& p = src.primitives[i];
    if (p.index < 4 || p.index > 7 || p.count <= p.index || p.first > src.labels.size() ||
        p.count > src.labels.size() - p.first)
      return fail(err, errc::invalid_graph, i, "invalid counter shape");
    return record({.width=p.count-size_t(p.index), .tips=size_t(p.index), .ordinal=ordinal,
                   .debit=debit}, src.labels.data() + p.first, id);
  }

  bool index(size_t built) noexcept {
    if (!work.take(8192) || !heads.resize(8192, err) || !work.take(bank.rows.size()) ||
        !work.take(points.sites) || !prices.resize(points.sites, err)) return false;
    for (size_t i = 0; i < built; ++i) {
      size_t id{};
      if (rows.primitives[i].kind == hybrid_kind::shape &&
          !shape(rows, i, bank.rows[i].rhs, i, id)) return false;
    }
    // A previous triangle may have used other permutations of its terms.
    for (size_t i = built; i < bank.rows.size(); ++i) {
      const auto& r = bank.rows[i];
      if (r.count != 3 || r.rhs != 2 || r.divisor != 1) continue;
      if (!work.take(6)) return false;
      hybrid_label support[3]{};
      size_t n{};
      for (; n < 3; ++n) {
        const auto& c = bank.coefficients[r.first+n];
        if (c.column >= input.sites || c.value != 1) break;
        size_t k = n;
        while (k && support[k-1].block > c.column+1) {
          support[k] = support[k-1];
          --k;
        }
        support[k] = {c.column+1, 1};
      }
      size_t id{};
      if (n == 3 && !record({.width=3, .ordinal=i-built, .debit=2}, support, id)) return false;
    }
    return true;
  }

  // Seek the point with fewest selected witnesses. The weighted average
  // favors deficits shared by several targets. Truncation affects only the
  // sampler. Exact integer tests above use the original coordinates.
  bool guide(uint64_t seed) noexcept {
    if (!work.take(points.count) || !work.take((points.count+1)*points.sites)) return false;
    const auto start = size_t(seed % points.count);
    size_t focus = points.count;
    double weights[64]{}, sum{};
    for (size_t k = 0; k < points.count; ++k) {
      const auto i = (start+k)%points.count;
      if (points.full && !((points.viable & ~points.covered) >> i & 1)) continue;
      if (focus == points.count || points.hits[i] < points.hits[focus]) focus = i;
      weights[i] = 1. / (1. + double(points.hits[i]));
      sum += weights[i];
    }
    for (size_t j = 0; j < points.sites; ++j) {
      double mean{};
      for (size_t k = 0; k < points.count; ++k) {
        const auto v = points.coordinates[k * points.stride + j];
        mean += weights[k] * double(v > 2 ? 2 : v);
      }
      const auto v = points.coordinates[focus * points.stride + j];
      prices[j] = 0.8 * double(v) + 0.2 * mean / sum;
      // A triangle with (0,0,1) violates its rounded debit of two.
      // Permit the one-valued coordinate to enter the pair sampler.
      if (v == 1 && prices[j] >= 1) prices[j] = 0.999;
    }
    ++job.price_vectors;
    return true;
  }

  bool pairs(uint64_t pass) noexcept {
    wide_recipe batch{memory};
    conflict_report r{};
    if (!discover_conflicts(input, prices.data(), prices.size(), 256, pass, memory, work, batch, r, err,
                            opt.available ? &opt.packing : nullptr)) return false;
    job.conflict_probes += r.probes;
    job.conflict_pairs += r.pairs;
    job.conflict_triangles += r.triangles;
    job.duplicates += r.duplicates;
    buffer<size_t> ids{memory,true};
    if (!work.take(batch.primitives.size()) || !ids.resize(batch.primitives.size(), err)) return false;
    for (size_t i = 0; i < ids.size(); ++i)
      if (!shape(batch, i, 1, SIZE_MAX, ids[i])) return false;
    // The pair generator emits only three-edge half-integral triangles.
    // Price their rounded support as a unit. Individual edges need not
    // be admitted on their own to serve as zero-mass cut ingredients.
    for (const auto& cut : batch.cuts) {
      if (!work.take(24)) return false;
      hybrid_label support[3]{};
      size_t used{};
      proposal p{.width=3, .debit=2};
      for (size_t j = 0; j < 3; ++j) {
        const auto i = batch.inputs[cut.first+j].row;
        p.edges[j] = ids[i];
        for (size_t h = 0; h < 2; ++h) {
          const auto site = batch.labels[batch.primitives[i].first+4+h].block;
          size_t k{};
          while (k < used && support[k].block < site) ++k;
          if (k < used && support[k].block == site) continue;
          if (used == 3) return fail(err, errc::invalid_graph, i, "invalid counter triangle");
          for (size_t a = used; a > k; --a) support[a] = support[a-1];
          support[k] = {site, 1};
          ++used;
        }
      }
      size_t id{};
      if (!record(p, support, id)) return false;
    }
    return true;
  }

  bool projections(uint64_t pass, bool second) noexcept {
    constexpr uint64_t caps[]{256, 192, 96, 48};
    for (size_t n = 4; n <= 7 && n <= input.leaves; ++n) {
      if (job.tips && n != job.tips) continue;
      const auto total = job.tips ? job.panels : caps[n-4];
      const auto limit = second ? total/2 : total-total/2;
      if (!limit) continue;
      shape_report r{};
      wide_recipe batch{memory};
      buffer<unsigned> debits{memory, true};
      if (!discover_shapes(input, prices.data(), prices.size(), n, limit, pass, memory, work, batch, r,
                           err, opt.available ? &opt.packing : nullptr, &debits)) return false;
      job.shape_panels += r.panels;
      job.shape_candidates += r.candidates;
      if (r.widest > job.shape_widest) job.shape_widest = r.widest;
      for (size_t i = 0; i < debits.size(); ++i) {
        size_t id{};
        if (!shape(batch, i, debits[i], SIZE_MAX, id)) return false;
      }
    }
    return true;
  }

  bool append(proposal& p) noexcept {
    if (p.ordinal != SIZE_MAX) return true;
    if (p.tips) {
      p.ordinal = rows.primitives.size();
      const auto count = p.width + p.tips;
      if (!push(rows.primitives, {hybrid_kind::shape, p.tips, rows.labels.size(), count})) return false;
      for (size_t j = 0; j < count; ++j)
        if (!push(rows.labels, labels[p.first+j])) return false;
      ++job.shape_added;
    } else {
      p.ordinal = rows.cuts.size();
      size_t order[3]{};
      for (size_t i = 0; i < 3; ++i) {
        auto& e = catalog[p.edges[i]];
        if (!append(e)) return false;
        size_t j = i;
        while (j && order[j-1] > e.ordinal) {
          order[j] = order[j-1];
          --j;
        }
        order[j] = e.ordinal;
      }
      if (!push(rows.cuts, {rows.inputs.size(), 3, 2})) return false;
      for (auto k : order)
        if (!push(rows.inputs, {k, 1})) return false;
      ++job.cuts;
    }
    if (points.full) p.mask &= ~points.covered;
    if (p.mask) {
      ++job.point_kept;
      points.covered |= p.mask;
      job.point_covered = __builtin_popcountll(points.covered);
      const auto score = unsigned(__builtin_popcountll(p.mask));
      if (score > job.point_single) job.point_single = score;
      if (!work.take(score)) return false;
      for (auto z = p.mask; z; z &= z-1) ++points.hits[__builtin_ctzll(z)];
    }
    return true;
  }

  bool bundle() noexcept {
    // Retire checked points immediately after their first hit. Keep the
    // old diminishing-return policy only for unverified site-only hints.
    const auto before = points.covered;
    const auto count = points.count;
    for (size_t step = 0; step < 96 && !active.empty(); ++step) {
      double weights[64]{};
      if (!work.take(count)) return false;
      for (size_t k = 0; k < count; ++k)
        weights[k] = 1. / (1. + double(points.hits[k]));
      double best{};
      size_t pick = SIZE_MAX;
      int new_hits{};
      if (!work.take(active.size())) return false;
      for (auto i : active) {
        auto& p = catalog[i];
        if (p.ordinal != SIZE_MAX) continue;
        const int fresh = __builtin_popcountll(p.mask & ~points.covered);
        if (fresh < new_hits || (points.full && !fresh)) continue;
        if (!work.take(__builtin_popcountll(p.mask))) return false;
        double gain{};
        for (auto z = points.full ? p.mask & ~points.covered : p.mask; z; z &= z-1) gain += weights[__builtin_ctzll(z)];
        gain *= p.merit;
        if (fresh > new_hits || gain > best) {
          pick = i;
          best = gain;
          new_hits = fresh;
        }
      }
      if (pick == SIZE_MAX) break;
      if (!append(catalog[pick])) return false;
      ++job.bundle_rows;
    }
    if (before != points.covered && job.point_covered > job.point_single) {
      ++job.point_bundles;
      ++job.complementary;
    }
    return true;
  }
};
} // namespace

bool separate_counter(topology_bound_input input, const hybrid_bank& bank, size_t built,
                      const hybrid_repack& opt, counter_points& points, wide_recipe& rows, wide_job& job,
                      uint64_t pass, memory_budget& memory, topology_bound_meter& work, error& err) noexcept {
  if (!input.sites || input.sites != points.sites || !points.count || points.count > 64 ||
      points.stride < points.sites || points.stride > SIZE_MAX / points.count ||
      points.coordinates.size() != points.stride * points.count ||
      input.sites != bank.sites || input.sites > opt.dual.size() ||
      built > bank.rows.size() || built > rows.primitives.size())
    return fail(err, errc::invalid_graph, 0, "counter point dimensions disagree");
  const auto n = rows.primitives.size(), l = rows.labels.size(), c = rows.cuts.size(), t = rows.inputs.size();
  separator s{input, bank, opt, points, rows, job, memory, work, err};
  const auto covered = points.covered;
  uint64_t hits[64]{};
  for (size_t k = 0; k < points.count; ++k) hits[k] = points.hits[k];
  if (!s.index(built)) return false;
  for (unsigned wave = 0; wave < 2; ++wave) {
    if (points.full && !(points.viable & ~points.covered)) break;
    const auto seed = (pass-1)*2 + wave;
    if (s.guide(seed) && s.pairs(seed+1) && s.projections(seed+11, wave != 0) && s.bundle() &&
        work.take(0)) continue;
    // Keep ordinals and point weights coherent across interrupted waves.
    rows.primitives.resize(n, err);
    rows.labels.resize(l, err);
    rows.cuts.resize(c, err);
    rows.inputs.resize(t, err);
    points.covered = covered;
    for (size_t k = 0; k < points.count; ++k) points.hits[k] = hits[k];
    job.point_covered = __builtin_popcountll(covered);
    return false;
  }
  return true;
}

} // namespace matsen::larch3::topology_receipt_detail
