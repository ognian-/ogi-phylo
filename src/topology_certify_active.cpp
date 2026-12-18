#include "topology_certify_active.hpp"

namespace matsen {
namespace {

// Keep the full bank immutable. Only the decision ordinals change. Signed
// occurrence capacities and site coordinates are shared by all projections.
struct projection {
  const hybrid_bank& full;
  memory_budget& memory;
  topology_bound_meter& work;
  error& err;
  size_t primitives;
  buffer<uint8_t>& keep;
  hybrid_bank local{memory};
  buffer<size_t> forward{memory, true}, reverse{memory, true};
  buffer<topology_weight_selection> weights{memory, true};
  buffer<hybrid_basis_index> keys{memory, true};
  size_t local_primitives{};
  uint64_t added{};

  bool protect(size_t i) noexcept {
    if (i >= keep.size()) return fail(err, errc::malformed, i, "invalid active row");
    if (!keep[i]) {
      keep[i] = 1;
      ++added;
    }
    return true;
  }

  // The cache is advisory. If it does not describe the previous full
  // prefix, discard it before using any ordinal as an array subscript.
  bool compatible(const hybrid_carry& c) const noexcept {
    if (c.owner != &full || c.columns != full.columns || c.sites != full.sites ||
        c.primitives > primitives || c.rows < c.primitives ||
        c.rows - c.primitives > full.rows.size() - primitives ||
        c.active.size() > c.stride || c.stride > hybrid_carry::max_active)
      return false;
    for (const auto& k : c.active)
      if (k.column >= full.columns || (k.row >= c.rows && k.row - c.rows >= full.columns))
        return false;
    return true;
  }

  size_t current(const hybrid_carry& c, size_t i) const noexcept {
    return i < c.primitives ? i : i + (primitives - c.primitives);
  }

  bool mark(topology_weight_slate_view warm, const buffer<hybrid_basis_index>* binding,
            hybrid_carry* carry) noexcept {
    if (keep.size() != full.rows.size() || primitives > keep.size() ||
        warm.size > keep.size() || (warm.size && !warm.data) ||
        (binding && binding->size() > keep.size()))
      return fail(err, errc::malformed, keep.size(), "invalid active set extent");
    if (!work.take(warm.size)) return false;
    for (size_t j = 0; j < warm.size; ++j)
      if (!protect(warm.data[j].row)) return false;
    if (binding) {
      if (!work.take(binding->size())) return false;
      for (const auto& k : *binding) {
        if (k.column >= full.columns) return fail(err, errc::malformed, k.column, "invalid active column");
        if (!protect(k.row)) return false;
      }
    }
    if (carry && carry->owner) {
      if (!work.take(2 * carry->active.size())) return false;
      if (!compatible(*carry)) {
        ++carry->fallbacks;
        carry->owner = nullptr;
        carry->active.clear();
        for (auto& page : carry->inverse) page = buffer<double>{memory, true};
      } else {
        for (const auto& k : carry->active)
          if (k.row < carry->rows && !protect(current(*carry, k.row))) return false;
      }
    }
    return true;
  }

  bool build() noexcept {
    local.sites = full.sites;
    local.columns = full.columns;
    local.base = full.base;
    if (!work.take(keep.size())) return false;
    size_t count{}, terms{};
    for (size_t i = 0; i < keep.size(); ++i) {
      if (!keep[i]) continue;
      const auto& r = full.rows[i];
      if (keep[i] != 1 || r.first > full.coefficients.size() ||
          r.count > full.coefficients.size() - r.first)
        return fail(err, errc::malformed, i, "invalid active row span or mask");
      if (r.count > SIZE_MAX - terms) return fail(err, errc::overflow, i, "active coefficient extent");
      terms += r.count;
      ++count;
      if (i < primitives) ++local_primitives;
    }
    if (!work.take(2 * keep.size()) || !work.take(2 * count) || !work.take(terms) ||
        !forward.resize(keep.size(), err) || !reverse.reserve(count, err) ||
        !local.rows.reserve(count, err) || !local.coefficients.reserve(terms, err)) return false;
    for (size_t i = 0; i < keep.size(); ++i) {
      forward[i] = SIZE_MAX;
      if (!keep[i]) continue;
      forward[i] = local.rows.size();
      const auto& r = full.rows[i];
      if (!reverse.push(i, err) ||
          !local.rows.push({local.coefficients.size(), r.count, r.rhs, r.divisor}, err)) return false;
      for (size_t j = 0; j < r.count; ++j)
        if (!local.coefficients.push(full.coefficients[r.first + j], err)) return false;
    }
    return true;
  }

  bool project(topology_weight_slate_view warm, const buffer<hybrid_basis_index>* binding,
               hybrid_carry* carry) noexcept {
    if (!work.take(warm.size) || !weights.reserve(warm.size, err)) return false;
    for (size_t i = 0; i < warm.size; ++i) {
      const auto& pick = warm.data[i];
      if (!weights.push({forward[pick.row], pick.weight}, err)) return false;
    }
    if (binding) {
      if (!work.take(binding->size()) || !keys.reserve(binding->size(), err)) return false;
      for (const auto& k : *binding)
        if (!keys.push({forward[k.row], k.column}, err)) return false;
    }
    if (carry && carry->owner) {
      if (!work.take(carry->active.size())) return false;
      // Rebase directly onto the new compact matrix. The simplex will
      // still remap groups and validate its inverse on this exact matrix.
      for (auto& k : carry->active)
        k.row = k.row < carry->rows ? forward[current(*carry, k.row)] :
                                     local.rows.size() + (k.row - carry->rows);
      carry->owner = &local;
      carry->rows = local.rows.size();
      carry->primitives = local_primitives;
    }
    return true;
  }

  bool lift(hybrid_repack& out, hybrid_carry* carry) noexcept {
    if (!work.take(out.selected.size())) return false;
    for (auto& pick : out.selected) {
      if (pick.row >= reverse.size()) return fail(err, errc::invalid_graph, pick.row, "lost active row");
      pick.row = reverse[pick.row];
    }
    if (carry) {
      if (!work.take(carry->active.size())) return false;
      for (auto& k : carry->active)
        k.row = k.row < reverse.size() ? reverse[k.row] : full.rows.size() + (k.row - reverse.size());
      carry->owner = &full;
      carry->rows = full.rows.size();
      carry->primitives = primitives;
    }
    if (out.available) {
      hybrid_packing checked{memory};
      if (!check_hybrid_packing(full, {out.selected.data(), out.selected.size()}, memory, work, checked, err))
        return false;
      if (checked.numerator != out.packing.numerator || checked.denominator != out.packing.denominator)
        return fail(err, errc::invalid_graph, 0, "active packing changed on replay");
      out.packing = static_cast<hybrid_packing&&>(checked);
    }
    return work.take(0);
  }
};

} // namespace

bool repack_active(const hybrid_bank& full, memory_budget& memory, topology_bound_meter& work,
                   hybrid_repack& result, error& err, topology_weight_slate_view warm, size_t limit,
                   bool converge, const buffer<hybrid_basis_index>* binding, hybrid_carry* carry,
                   size_t primitives, bool devex, buffer<uint8_t>& keep, uint64_t* forced,
                   uint64_t* projection_work, bool pin_binding) noexcept {
  // The incoming selection may alias result.selected. Release it once
  // projected. A failed operation never leaves a local owner in the cache.
  auto prior = static_cast<hybrid_repack&&>(result);
  result = hybrid_repack{memory};
  const auto start = work.used;
  projection p{full, memory, work, err, primitives, keep};
  if (!p.mark(warm, binding, carry) || !p.build()) return false;
  if (forced && !checked_add(*forced, p.added, *forced))
    return fail(err, errc::overflow, 0, "active row count overflow");
  if (!p.project(warm, binding, carry)) return false;
  prior = hybrid_repack{memory};
  hybrid_repack out{memory};
  const auto prepared = work.used - start;
  // Restricting the rows can hide every positive coefficient of a
  // binding column. Preserve each requested slot through compression
  // just as we do when reusing an inverse from a previous fit.
  const auto* pins = binding && pin_binding ? &p.keys : carry && carry->owner ? &carry->active : nullptr;
  const auto solved = repack_hybrid(p.local, memory, work, out, err, {p.weights.data(), p.weights.size()},
                                    limit, nullptr, converge, binding ? &p.keys : nullptr, carry,
                                    p.local_primitives, devex, pins);
  const auto fitted = work.used;
  const auto lifted = solved && p.lift(out, carry);
  const bool counted = !projection_work ||
                       checked_add(*projection_work, prepared + (work.used - fitted), *projection_work);
  if (!lifted || !counted) {
    if (carry) {
      carry->owner = nullptr;
      carry->active.clear();
      for (auto& page : carry->inverse) page = buffer<double>{memory, true};
    }
    return counted ? false : fail(err, errc::overflow, 0, "active projection work overflow");
  }
  result = static_cast<hybrid_repack&&>(out);
  return true;
}

} // namespace matsen
