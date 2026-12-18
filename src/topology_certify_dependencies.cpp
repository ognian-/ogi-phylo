#include "topology_certify_dependencies.hpp"
#include "topology_certify_block_count.hpp"

namespace matsen::larch3::topology_receipt_detail {
namespace {

bool equal(topology_weight_fraction a, topology_weight_fraction b) noexcept {
  return a.denominator && b.denominator &&
         __uint128_t(a.numerator) * b.denominator == __uint128_t(b.numerator) * a.denominator;
}

struct merger {
  topology_bound_input input;
  dependency_source target, donor;
  memory_budget& memory;
  topology_bound_meter& work;
  error& err;
  bool shapes_only;
  dependency_transfer out{memory};
  buffer<size_t> weights{memory, true}, clauses{memory, true};
  size_t columns{input.sites};

  template <class T> bool add(buffer<T>& dst, T value) noexcept {
    return work.take() && (dst.size() < dst.capacity() || work.take(dst.size())) && dst.push(value, err);
  }

  // Unique ownership plus equal cardinality gives exact set equality,
  // independent of lane order. A singleton inside a larger block fails.
  bool partition() noexcept {
    const auto& a = target.structure.blocks;
    const auto& b = donor.structure.blocks;
    buffer<size_t> owner{memory, true};
    buffer<uint8_t> seen{memory, true};
    if (!work.take(input.sites) || !owner.resize(input.sites, err) ||
        !work.take(input.sites) || !seen.resize(input.sites, err) ||
        !work.take(b.size()) || !out.blocks.resize(b.size(), err)) return false;
    for (size_t side = 0; side < 2; ++side) {
      const auto& blocks = side ? b : a;
      for (size_t i = 0; i < blocks.size(); ++i) {
        const auto& p = blocks[i].block;
        if (!p.count || p.count > topology_projected_block::capacity)
          return fail(err, errc::malformed, i, "invalid dependency block size");
        if (!work.take(1 + p.count)) return false;
        size_t match{};
        for (size_t j = 0; j < p.count; ++j) {
          const auto site = p.sites[j];
          if (!site || site > input.sites || (side ? seen[site - 1] : owner[site - 1]))
            return fail(err, errc::malformed, i, "invalid dependency block site");
          if (side) {
            seen[site - 1] = 1;
            const auto id = owner[site - 1];
            if (!j) match = id;
            else if (match != id) match = 0;
          } else owner[site - 1] = i + 1;
        }
        if (!side) {
          if (blocks[i].distinct > SIZE_MAX - columns)
            return fail(err, errc::overflow, i, "dependency occurrence extent overflows");
          columns += blocks[i].distinct;
        } else if (match && a[match - 1].block.count == p.count) {
          if (a[match - 1].distinct != blocks[i].distinct)
            return fail(err, errc::malformed, i, "shared dependency block census differs");
          out.blocks[i] = match - 1;
          ++out.shared_blocks;
        } else out.blocks[i] = SIZE_MAX;
      }
    }
    return true;
  }

  // Bucket by ordered site support. Only equality of every rational
  // coefficient AND of the excess permits using another checked weight.
  bool index_weights() noexcept {
    const auto& a = target.weights;
    const auto& b = donor.weights;
    buffer<size_t> head{memory, true}, next{memory, true};
    if (!work.take(a.rows.size() + 1) || !head.resize(a.rows.size() + 1, err) ||
        !work.take(a.rows.size()) || !next.resize(a.rows.size(), err) ||
        !work.take(b.rows.size()) || !weights.resize(b.rows.size(), err)) return false;
    for (size_t side = 0; side < 2; ++side) {
      const auto& bank = side ? b : a;
      for (size_t i = 0; i < bank.rows.size(); ++i) {
        const auto& r = bank.rows[i];
        if (r.first > bank.coordinates.size() || r.count > bank.coordinates.size() - r.first)
          return fail(err, errc::malformed, i, "invalid dependency weight extent");
        if (!work.take(1 + r.count)) return false;
        uint64_t hash = r.count;
        for (size_t j = 0; j < r.count; ++j)
          hash = hash * 1000003 + bank.coordinates[r.first + j].site;
        auto& start = head[hash % head.size()];
        if (!side) {
          next[i] = start;
          start = i + 1;
          continue;
        }
        weights[i] = SIZE_MAX;
        for (auto k = start; k; k = next[k - 1]) {
          if (!work.take()) return false;
          const auto& s = a.rows[k - 1];
          if (r.count != s.count || !equal(r.excess, s.excess)) continue;
          if (!work.take(r.count)) return false;
          size_t j{};
          for (; j < r.count; ++j) {
            const auto x = b.coordinates[r.first + j], y = a.coordinates[s.first + j];
            if (x.site != y.site || !equal(x.factor, y.factor)) break;
          }
          if (j != r.count) continue;
          weights[i] = k - 1;
          if (s.kind == r.kind) break;
        }
      }
    }
    return true;
  }

  bool index_clauses() noexcept {
    const auto& a = target.structure.clauses;
    const auto& b = donor.structure.clauses;
    const auto n = target.structure.blocks.size();
    buffer<size_t> head{memory, true}, next{memory, true};
    if (!work.take(n) || !head.resize(n, err) || !work.take(a.size()) || !next.resize(a.size(), err) ||
        !work.take(b.size()) || !clauses.resize(b.size(), err)) return false;
    for (size_t i = 0; i < a.size(); ++i) {
      const auto& c = a[i];
      if (c.left >= n || c.right >= n) return fail(err, errc::malformed, i, "invalid target clause");
      auto& slot = head[c.left < c.right ? c.left : c.right];
      next[i] = slot;
      slot = i + 1;
    }
    for (size_t i = 0; i < b.size(); ++i) {
      const auto& c = b[i];
      if (c.left >= out.blocks.size() || c.right >= out.blocks.size())
        return fail(err, errc::malformed, i, "invalid donor clause");
      const auto l = out.blocks[c.left], r = out.blocks[c.right];
      clauses[i] = SIZE_MAX;
      if (l == SIZE_MAX || r == SIZE_MAX) continue;
      for (auto k = head[l < r ? l : r]; k; k = next[k - 1]) {
        if (!work.take()) return false;
        const auto& t = a[k - 1];
        if ((t.left == l && t.right == r && t.left_debit == c.left_debit && t.right_debit == c.right_debit) ||
            (t.left == r && t.right == l && t.left_debit == c.right_debit && t.right_debit == c.left_debit)) {
          clauses[i] = k - 1;
          break;
        }
      }
    }
    return true;
  }

  bool weight(hybrid_primitive& p, bool& keep) noexcept {
    if (p.index >= weights.size()) return fail(err, errc::malformed, p.index, "unknown donor weight");
    if (weights[p.index] != SIZE_MAX) {
      p.index = weights[p.index];
      return true;
    }
    // A donor triangle, threshold or network certificate cannot simply be
    // called a connector. Independently price the two-site unit proposal.
    keep = false;
    const auto& bank = donor.weights;
    const auto& r = bank.rows[p.index];
    if (r.count != 2 || !r.excess.numerator || !r.excess.denominator ||
        r.excess.numerator % r.excess.denominator) return true;
    const auto x = bank.coordinates[r.first], y = bank.coordinates[r.first + 1];
    if (!equal(x.factor, {1, 1}) || !equal(y.factor, {1, 1})) return true;
    if (!x.site || y.site <= x.site || y.site > input.sites || bank.singleton.size() != input.sites)
      return fail(err, errc::malformed, p.index, "invalid donor weight sites");
    const auto base = uint64_t(bank.singleton[x.site - 1]) + bank.singleton[y.site - 1];
    const uint64_t sites[]{x.site, y.site};
    topology_counted_block computed{memory};
    uint64_t metric{};
    if (!count_topology_block(input, sites, 2, memory, work, computed, err) ||
        !topology_structure_detail::metric_floor(computed, 2, memory, work, metric, err)) return false;
    const auto floor = metric > computed.lower ? metric : computed.lower;
    const auto debit = r.excess.numerator / r.excess.denominator;
    if (floor <= base || debit > floor - base) return true;
    p = {hybrid_kind::connector, debit, out.rows.labels.size(), 2};
    ++out.connectors;
    keep = true;
    return add(out.rows.labels, {x.site, 1}) && add(out.rows.labels, {y.site, 1});
  }

  // A transient cycle or triple can refer to an earlier generated
  // projection at an offset relative to its own weight catalogue.
  bool operand(uint64_t& id, size_t i, bool transient, bool& keep) noexcept {
    if (id < weights.size()) {
      id = weights[id];
      if (id == SIZE_MAX) { keep = false; return true; }
      const auto& w = target.weights.rows[id];
      if (w.kind != topology_weight_kind::projection || w.excess.denominator != 1) keep = false;
      if (!work.take(w.count)) return false;
      for (size_t j = 0; j < w.count; ++j) {
        const auto f = target.weights.coordinates[w.first + j].factor;
        if (f.numerator != 1 || f.denominator != 1) keep = false;
      }
      return true;
    }
    const auto index = id - weights.size();
    if (!transient || index >= i || !is_projection(donor.rows.primitives[index].kind))
      return fail(err, errc::malformed, i, "invalid donor projection operand");
    const auto j = out.donor_rows[index];
    if (j == SIZE_MAX) { keep = false; return true; }
    return checked_add(target.weights.rows.size(), j, id) ||
           fail(err, errc::overflow, i, "dependency projection ordinal overflows");
  }

  bool labels(size_t i, hybrid_primitive& p, bool& keep) noexcept {
    auto* a = out.rows.labels.data() + p.first;
    if (!work.take(p.count)) return false;
    if (p.kind == hybrid_kind::incidence) {
      // The label is the FIRST named rank (or UA), never an ordinal in
      // sorted packed genotypes. Lane permutation preserves this rank.
      // build_hybrid_rows projects the target anew and checks both first
      // occurrences and the binary nullity of the induced distinct tuples.
      for (size_t j = 0; j < p.count; ++j) {
        if (a[j].block >= out.blocks.size() || a[j].tip > input.leaves)
          return fail(err, errc::malformed, i, "invalid donor incidence label");
        a[j].block = out.blocks[a[j].block];
        if (a[j].block == SIZE_MAX) keep = false;
      }
    } else if (p.kind == hybrid_kind::cycle || p.kind == hybrid_kind::triple ||
               p.kind == hybrid_kind::center || p.kind == hybrid_kind::fiber) {
      const bool pair = p.kind == hybrid_kind::cycle;
      const bool transient = pair || p.kind == hybrid_kind::triple;
      if (p.count != (pair ? 1u : 2u) || (!pair && a[0].block != a[1].block))
        return fail(err, errc::malformed, i, "invalid donor projection operands");
      uint64_t ids[]{a[0].block, a[0].tip, pair ? 0 : a[1].tip};
      for (size_t j = 0; j <= p.count; ++j)
        if (!operand(ids[j], i, transient, keep)) return false;
      if (!keep) return true;
      // Symmetric pair/triple, or a fixed center with symmetric arms.
      for (size_t j = transient ? 0 : 1; j < p.count; ++j)
        for (size_t k = j + 1; k <= p.count; ++k)
          if (ids[j] > ids[k]) {
            const auto temp = ids[j];
            ids[j] = ids[k];
            ids[k] = temp;
          }
      for (size_t j = 0; j < p.count; ++j) {
        if (ids[0] == ids[j + 1] || (j && ids[1] == ids[2])) keep = false;
        a[j] = {ids[0], ids[j + 1]};
      }
    } else if (p.kind == hybrid_kind::hidden) {
      for (size_t j = 0; j < p.count; ++j)
        if (!operand(a[j].block, i, false, keep)) return false;
    } else if (p.kind == hybrid_kind::paths) {
      // Later zero tags are masks, not further weight references.
      for (size_t j = 0; j < p.count && !a[j].block; ++j) {
        if (!operand(a[j].tip, i, false, keep)) return false;
        if (j && a[j].tip <= a[j - 1].tip) keep = false;
      }
    }
    // Shape ranks and all site-based projection labels are already
    // expressed in the common observation/reference coordinates.
    return true;
  }

  bool primitives(const wide_recipe& src, buffer<size_t>& map, bool importing) noexcept {
    const auto total = src.primitives.size() + src.cuts.size();
    if (!work.take(total) || !map.resize(total, err)) return false;
    for (size_t i = 0; i < src.primitives.size(); ++i) {
      if (!work.take()) return false;
      auto p = src.primitives[i];
      if (p.kind > hybrid_kind::paths || (p.kind >= hybrid_kind::incidence) != bool(p.count) ||
          p.first > src.labels.size() || p.count > src.labels.size() - p.first)
        return fail(err, errc::malformed, i, "invalid dependency primitive");
      const auto first = out.rows.labels.size();
      bool keep = !importing || !shapes_only || p.kind == hybrid_kind::shape;
      if (keep && p.count) {
        for (size_t j = 0; j < p.count; ++j)
          if (!add(out.rows.labels, src.labels[p.first + j])) return false;
        p.first = first;
        if (importing && !labels(i, p, keep)) return false;
      } else if (keep && importing) {
        if (p.kind == hybrid_kind::weight) {
          if (!weight(p, keep)) return false;
        } else {
          const auto& ids = p.kind == hybrid_kind::bridge ? out.blocks : clauses;
          if (p.index >= ids.size()) return fail(err, errc::malformed, i, "unknown donor premise");
          p.index = ids[p.index];
          keep = p.index != SIZE_MAX;
        }
      }
      if (!keep) {
        if (!out.rows.labels.resize(first, err)) return false;
        if (p.kind == hybrid_kind::bridge) ++out.dropped_bridges;
        else if (p.kind == hybrid_kind::incidence) ++out.dropped_incidence;
        else ++out.dropped_other;
        map[i] = SIZE_MAX;
        continue;
      }
      if (!p.count) p.first = 0;
      map[i] = out.rows.primitives.size();
      if (!add(out.rows.primitives, p)) return false;
    }
    return true;
  }

  bool cuts(const wide_recipe& src, buffer<size_t>& map, bool importing) noexcept {
    const auto n = src.primitives.size();
    buffer<size_t> seen{memory, true};
    if (!work.take(n) || !seen.resize(n, err)) return false;
    for (size_t i = 0; i < src.cuts.size(); ++i) {
      const auto& cut = src.cuts[i];
      if (!cut.count || cut.divisor < 2 || cut.first > src.inputs.size() ||
          cut.count > src.inputs.size() - cut.first)
        return fail(err, errc::malformed, i, "invalid dependency cut");
      if (!work.take(cut.count + 1)) return false;
      bool keep = !importing || !shapes_only;
      for (size_t j = 0; j < cut.count; ++j) {
        const auto x = src.inputs[cut.first + j];
        if (x.row >= n || !x.multiplier || x.multiplier >= cut.divisor || seen[x.row] == i + 1)
          return fail(err, errc::malformed, i, "invalid dependency cut ingredient");
        seen[x.row] = i + 1;
        if (map[x.row] == SIZE_MAX) keep = false;
      }
      if (!keep) {
        map[n + i] = SIZE_MAX;
        ++out.dropped_cuts;
        continue;
      }
      map[n + i] = out.rows.primitives.size() + out.rows.cuts.size();
      if (!add(out.rows.cuts, {out.rows.inputs.size(), cut.count, cut.divisor})) return false;
      for (size_t j = 0; j < cut.count; ++j) {
        const auto x = src.inputs[cut.first + j];
        if (!add(out.rows.inputs, {map[x.row], x.multiplier})) return false;
      }
    }
    return true;
  }

  bool run(const buffer<hybrid_basis_index>* binding) noexcept {
    if (!partition() || (!shapes_only && (!index_weights() || !index_clauses())) ||
        !primitives(target.rows, out.target_rows, false) || !primitives(donor.rows, out.donor_rows, true) ||
        !cuts(target.rows, out.target_rows, false) || !cuts(donor.rows, out.donor_rows, true)) return false;
    for (const auto& x : target.rows.selection) {
      if (x.row >= out.target_rows.size())
        return fail(err, errc::malformed, x.row, "unknown dependency selection row");
      if (!add(out.rows.selection, {out.target_rows[x.row], x.weight})) return false;
    }
    // Target columns are untouched, including all private occurrences.
    if (binding) for (const auto& x : *binding) {
      if (x.row >= out.target_rows.size() || x.column >= columns)
        return fail(err, errc::malformed, x.row, "invalid dependency basis hint");
      if (!add(out.binding, {out.target_rows[x.row], x.column})) return false;
    }
    return work.take(0);
  }
};

} // namespace

bool transfer_dependencies(topology_bound_input input, dependency_source target, dependency_source donor,
                           const buffer<hybrid_basis_index>* target_binding, memory_budget& memory,
                           topology_bound_meter& work, dependency_transfer& result, error& err,
                           bool shapes_only) noexcept {
  merger merge{input, target, donor, memory, work, err, shapes_only};
  if (!merge.run(target_binding)) return false;
  result = static_cast<dependency_transfer&&>(merge.out);
  return true;
}

bool restore_selection(const hybrid_bank& packed, const wide_recipe& decoded,
                       const hybrid_bank& expanded, wide_recipe& rows, memory_budget& memory,
                       topology_bound_meter& work, error& err) noexcept {
  if (!work.take()) return false;
  const auto& picks = decoded.selection;
  if (picks.empty()) {
    rows.selection.clear();
    return true;
  }
  if (packed.sites != expanded.sites || packed.columns != expanded.columns || packed.base != expanded.base)
    return fail(err, errc::malformed, 0, "selection banks have different column domains");

  // Hash paid rows only. A published projection may have changed kind
  // from connector to weight, and coefficient order is not significant.
  struct cell { size_t stamp{}; int64_t value{}; };
  buffer<cell> cells{memory, true};
  buffer<size_t> head{memory, true}, next{memory, true};
  buffer<topology_weight_selection> restored{memory, true};
  if (!work.take(packed.columns) || !cells.resize(packed.columns, err) ||
      !work.take(picks.size() * 2 + 1) || !head.resize(picks.size() * 2 + 1, err) ||
      !work.take(picks.size()) || !next.resize(picks.size(), err) ||
      !restored.reserve(picks.size(), err)) return false;

  size_t stamp{};
  const auto bucket = [&](const hybrid_bank& bank, const hybrid_inequality& r, size_t& slot) noexcept {
    if (!r.count || !r.divisor || r.first > bank.coefficients.size() ||
        r.count > bank.coefficients.size() - r.first)
      return fail(err, errc::malformed, r.first, "invalid selection row");
    if (!work.take(r.count + 1)) return false;
    ++stamp;
    uint64_t hash = (r.count * 1000003 + r.divisor) * 1000033 + r.rhs;
    for (size_t j = 0; j < r.count; ++j) {
      const auto x = bank.coefficients[r.first + j];
      if (x.column >= cells.size() || !x.value || cells[x.column].stamp == stamp)
        return fail(err, errc::malformed, x.column, "invalid selection coefficient");
      cells[x.column] = {stamp, x.value};
      const auto z = (x.column * 1000037 + uint64_t(x.value)) * 0x9e3779b97f4a7c15ULL;
      hash += z ^ (z >> 32);
    }
    slot = hash % head.size();
    return true;
  };
  for (size_t i = picks.size(); i; --i) {
    const auto& p = picks[i - 1];
    if (p.row >= packed.rows.size() || !p.weight.numerator || !p.weight.denominator ||
        (i < picks.size() && p.row >= picks[i].row))
      return fail(err, errc::malformed, p.row, "invalid packed selection");
    size_t slot{};
    if (!bucket(packed, packed.rows[p.row], slot)) return false;
    next[i - 1] = head[slot];
    head[slot] = i;
  }
  // Scan in ordinal order and consume each exact match at most once.
  // This preserves distinct rows for duplicate inequalities and emits
  // sorted warm masses without sorting the whole expanded bank.
  for (size_t i = 0; i < expanded.rows.size() && restored.size() < picks.size(); ++i) {
    const auto& a = expanded.rows[i];
    size_t slot{};
    if (!bucket(expanded, a, slot)) return false;
    for (auto* link = &head[slot]; *link; link = &next[*link - 1]) {
      if (!work.take()) return false;
      const auto& p = picks[*link - 1];
      const auto& b = packed.rows[p.row];
      if (a.rhs != b.rhs || a.divisor != b.divisor || a.count != b.count) continue;
      if (!work.take(b.count)) return false;
      size_t j{};
      for (; j < b.count; ++j) {
        const auto x = packed.coefficients[b.first + j];
        const auto& y = cells[x.column];
        if (y.stamp != stamp || y.value != x.value) break;
      }
      if (j != b.count) continue;
      if (!restored.push({i, p.weight}, err)) return false;
      *link = next[*link - 1];
      break;
    }
  }
  // Removing just one paid bridge could overcharge private occurrences.
  if (restored.size() != picks.size()) restored.clear();
  rows.selection = static_cast<buffer<topology_weight_selection>&&>(restored);
  return true;
}

} // namespace matsen::larch3::topology_receipt_detail
