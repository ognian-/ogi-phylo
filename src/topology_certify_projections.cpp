#include "topology_certify_counter.hpp"
#include "topology_certify_wide.hpp"

namespace matsen::larch3::topology_receipt_detail {
namespace {
constexpr size_t byte_limit = 64U << 20;
constexpr size_t count_limit = 65536;

struct candidate {
  uint64_t claim{}, violated{}, tight{};
  bool eligible{}, selected{};
};

struct entry {
  const hybrid_bank* bank{};
  size_t row{}, next{};
};

struct portfolio {
  const counter_points& points;
  wide_recipe& active;
  wide_job& job;
  memory_budget& memory;
  topology_bound_meter& work;
  error& err;
  wide_recipe recipes{memory};
  hybrid_bank checked{memory};
  buffer<candidate> proposals{memory, true};
  buffer<size_t> heads{memory, true};
  buffer<entry> index{memory, true};
  size_t eligible{};
  uint64_t covered{};

  template<class T> bool push(buffer<T>& dst, const T& v) noexcept {
    return work.take() && (dst.size() < dst.capacity() || work.take(dst.size())) && dst.push(v, err);
  }

  bool read(topology_bound_input input) noexcept {
    ogi::io::owned_readonly_file file{};
    ogi::io::readonly_file_status s{};
    if (file.open_readonly(job.projection_path, true) || file.inspect(s) || !s.regular ||
        s.negative_size || !s.bytes || s.bytes > byte_limit || file.map_readonly(s.bytes))
      return fail(err, errc::io, 0, "cannot read projection file (limit 64 MiB)");
    job.proj_bytes = s.bytes;
    if (!work.take(s.bytes * 2)) return false;
    counter_tokens reader{{reinterpret_cast<const char*>(file.view().data), size_t(s.bytes)}};
    uint64_t n{}, sites{};
    if (reader.next() != "PROJECTIONS1" || !reader.number(sites) || sites != input.sites ||
        !reader.number(n) || !n || n > count_limit || n > s.bytes)
      return fail(err, errc::malformed, 0, "invalid projection header");
    for (size_t j = 0; j < n; ++j) {
      uint64_t tips{}, width{}, debit{};
      if (reader.next() != "Q" || !reader.number(tips) || tips < 4 || tips > 7 ||
          !reader.number(width) || width < 2 || width > 64 || !reader.number(debit))
        return fail(err, errc::malformed, reader.offset, "invalid projection recipe");
      if (!push(proposals, {debit}) ||
          !push(recipes.primitives, {hybrid_kind::shape, tips, recipes.labels.size(), size_t(tips+width)}))
        return false;
      uint64_t last{};
      for (size_t i = 0; i < tips; ++i) {
        uint64_t rank{};
        if (!reader.number(rank) || rank > input.leaves || (i && rank <= last))
          return fail(err, errc::malformed, reader.offset, "invalid projection rank");
        if (!push(recipes.labels, {0,rank})) return false;
        last = rank;
      }
      last = 0;
      for (size_t i = 0; i < width; ++i) {
        uint64_t site{}, factor{};
        if (!reader.number(site) || !reader.number(factor) || site <= last || site > sites ||
            !factor || factor > 65535)
          return fail(err, errc::malformed, reader.offset, "invalid projection factor");
        if (!push(recipes.labels, {site,factor})) return false;
        last = site;
      }
      ++job.proj_read;
    }
    return reader.next().empty() || fail(err, errc::malformed, reader.offset, "trailing projection data");
  }

  // Multiple witnesses for the same integer coefficients and debit consume
  // a single slot. The original verified witness always has priority.
  bool catalog(const hybrid_bank& bank, size_t i, bool& fresh) noexcept {
    const auto& row = bank.rows[i];
    const auto* a = bank.coefficients.data() + row.first;
    if (!work.take(row.count)) return false;
    uint64_t hash = row.rhs;
    for (size_t k = 0; k < row.count; ++k)
      hash = hash * 1000033 + 131 * a[k].column + uint64_t(a[k].value);
    auto& head = heads[hash % heads.size()];
    fresh = false;
    for (size_t j = head; j; j = index[j - 1].next) {
      if (!work.take()) return false;
      const auto& other = index[j - 1];
      const auto& ref = other.bank->rows[other.row];
      if (ref.rhs != row.rhs || ref.count != row.count) continue;
      if (!work.take(row.count)) return false;
      const auto* b = other.bank->coefficients.data() + ref.first;
      size_t k{};
      for (; k < row.count && a[k].column == b[k].column && a[k].value == b[k].value; ++k) {}
      if (k == row.count) return true;
    }
    if (!push(index, {&bank, i, head})) return false;
    head = index.size();
    fresh = true;
    return true;
  }

  bool price(const hybrid_bank& bank) noexcept {
    bool fresh{};
    if (!work.take(active.primitives.size() + 2 * proposals.size() + 1) ||
        !heads.resize(2 * proposals.size() + 1, err)) return false;
    for (size_t i = 0; i < active.primitives.size(); ++i)
      if (active.primitives[i].kind == hybrid_kind::shape && !catalog(bank, i, fresh)) return false;
    for (size_t i = 0; i < proposals.size(); ++i) {
      auto& p = proposals[i];
      const auto& r = checked.rows[i];
      if (p.claim && p.claim != r.rhs)
        return fail(err, errc::malformed, i, "projection debit differs from exact reconstruction");
      if (!catalog(checked, i, fresh)) return false;
      if (!fresh) continue;
      ++job.proj_unique;
      // The integer dot product has at most 64 unsigned 32-bit entries,
      // each multiplied by a positive 16-bit factor.
      for (auto mask = points.viable; mask; mask &= mask - 1) {
        if (!work.take(r.count + 1)) return false;
        const auto k = unsigned(__builtin_ctzll(mask));
        const auto* x = points.coordinates.data() + k * points.stride;
        uint64_t dot{};
        for (size_t j = 0; j < r.count; ++j) {
          const auto& a = checked.coefficients[r.first+j];
          dot += uint64_t(a.value) * x[a.column];
        }
        if (dot < r.rhs) p.violated |= uint64_t(1) << k;
        if (dot == r.rhs) p.tight |= uint64_t(1) << k;
      }
      if (p.violated) ++job.proj_violating;
      else if (p.tight) ++job.proj_tight;
      p.eligible = job.mode == projection_mode::all || p.violated ||
                   (job.mode == projection_mode::combined && p.tight);
      if (p.eligible) ++eligible;
    }
    return true;
  }

  // Compete first on uncovered violations. Once these are exhausted,
  // reserve one slot for a pure equality contact. Subsequent choices use
  // diminishing weights on both coordinates of the point signature.
  bool choose() noexcept {
    const bool combined = job.mode == projection_mode::combined;
    uint64_t hits[64]{}, equalities[64]{};
    bool contact{};
    if (eligible <= job.proj_limit || job.mode == projection_mode::all) {
      size_t count{};
      if (!work.take(proposals.size())) return false;
      for (auto& p : proposals)
        if (p.eligible && count++ < job.proj_limit) p.selected = true;
      return true;
    }
    for (size_t step = 0; step < job.proj_limit; ++step) {
      size_t chosen = SIZE_MAX;
      uint64_t best{};
      if (!work.take(proposals.size())) return false;
      for (size_t i = 0; i < proposals.size(); ++i) {
        const auto& p = proposals[i];
        if (!p.eligible || p.selected) continue;
        const auto fresh = __builtin_popcountll(p.violated & ~covered);
        const auto tight = combined ? p.tight : 0;
        if (!work.take(__builtin_popcountll(p.violated | tight))) return false;
        // At most 64 vote weights, each no greater than 2^21.
        uint64_t score = uint64_t(fresh) << 32;
        if (combined && !contact && !p.violated && tight) score += uint64_t(1) << 30;
        for (auto z = p.violated; z; z &= z-1) score += (1U<<21) / (1 + hits[__builtin_ctzll(z)]);
        for (auto z = tight; z; z &= z-1) score += (1U<<20) / (1 + equalities[__builtin_ctzll(z)]);
        if (chosen == SIZE_MAX || score > best) {
          best = score;
          chosen = i;
        }
      }
      if (chosen == SIZE_MAX) return fail(err, errc::invalid_graph, step, "lost projection nominee");
      auto& p = proposals[chosen];
      p.selected = true;
      covered |= p.violated;
      if (!p.violated) contact = true;
      if (!work.take(points.count)) return false;
      for (auto z = p.violated; z; z &= z-1) ++hits[__builtin_ctzll(z)];
      for (auto z = p.tight; z; z &= z-1) ++equalities[__builtin_ctzll(z)];
    }
    return true;
  }

  bool insert() noexcept {
    // Preserve input order even in a ranked bundle. The ordinary bank
    // extender independently re-materializes these recipes for packing.
    if (!work.take(proposals.size())) return false;
    for (size_t i = 0; i < proposals.size(); ++i) {
      const auto& p = proposals[i];
      if (!p.selected) continue;
      const auto& r = recipes.primitives[i];
      if (!push(active.primitives, {hybrid_kind::shape, r.index, active.labels.size(), r.count}))
        return false;
      for (size_t j = 0; j < r.count; ++j)
        if (!push(active.labels, recipes.labels[r.first+j])) return false;
      ++job.proj_kept;
      if (!p.violated && p.tight) ++job.proj_kept_tight;
      if (proposals.size() <= 64) job.proj_mask |= uint64_t(1) << i;
      covered |= p.violated;
    }
    job.proj_covered = __builtin_popcountll(covered);
    return true;
  }
};
} // namespace

bool import_projections(topology_bound_input input, const topology_structure_bank& structure,
                        const topology_weighted_bank& weights, const hybrid_bank& bank,
                        const counter_points& points, wide_recipe& active, wide_job& job,
                        memory_budget& memory, topology_bound_meter& work, error& err) noexcept {
  if (!job.projection_path || !job.proj_limit || job.proj_limit > count_limit ||
      bank.sites != points.sites || bank.sites != input.sites || bank.rows.size() < active.primitives.size())
    return fail(err, errc::malformed, 0, "invalid projection arguments");
  portfolio p{points, active, job, memory, work, err};
  const auto& r = p.recipes;
  return p.read(input) &&
         build_hybrid_rows(input, structure, weights, r.primitives.data(), r.primitives.size(),
                           r.labels.data(), r.labels.size(), memory, work, p.checked, err) &&
         p.price(bank) && p.choose() && p.insert();
}
} // namespace matsen::larch3::topology_receipt_detail
