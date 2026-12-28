#include "topology_certify_wide_write.hpp"
#include "topology_certify_verify_internal.hpp"

#include <ogi/io/text_output.hpp>

namespace matsen::larch3::topology_receipt_detail {
namespace {

struct retained {
  topology_weight_fraction mass{};
  size_t ordinal{}, stamp{}, weight{};
  bool needed{}, operand{};
};

// Only the masses of selected rows appear in the packed objective. A
// zero-mass primitive may still be indispensable to a selected integer cut.
bool compact(const wide_recipe& recipe, buffer<retained>& map, size_t& count, topology_bound_meter& work,
             error& err, const split_plan* tree) noexcept {
  const auto n = recipe.primitives.size();
  if (!n || (tree ? tree->terms.empty() : recipe.selection.empty()) || recipe.cuts.size() > SIZE_MAX - n)
    return fail(err, errc::malformed, n, "invalid widened recipe extent");
  if (!work.take(n + recipe.cuts.size()) || !map.resize(n + recipe.cuts.size(), err)) return false;
  const auto entries = tree ? tree->terms.size() : recipe.selection.size();
  for (size_t i = 0; i < entries; ++i) {
    if (!work.take()) return false;
    const auto row = tree ? tree->terms[i].row : recipe.selection[i].row;
    if (row >= map.size()) return fail(err, errc::malformed, row, "invalid widened row ordinal");
    if (tree) {
      if (map[row].needed) continue;
    } else {
      const auto weight = recipe.selection[i].weight;
      if (map[row].mass.numerator || !weight.numerator || !weight.denominator)
        return fail(err, errc::malformed, row, "invalid widened row selection");
      map[row].mass = weight;
    }
    map[row].needed = true;
    if (row < n) continue;
    const auto& cut = recipe.cuts[row - n];
    if (cut.divisor < 2 || !cut.count || cut.first > recipe.inputs.size() ||
        cut.count > recipe.inputs.size() - cut.first)
      return fail(err, errc::malformed, row, "invalid widened cut");
    for (size_t j = 0; j < cut.count; ++j) {
      if (!work.take()) return false;
      const auto& term = recipe.inputs[cut.first + j];
      if (term.row >= n || !term.multiplier || term.multiplier >= cut.divisor ||
          map[term.row].stamp == row)
        return fail(err, errc::malformed, row, "invalid widened primitive multiplier");
      map[term.row].needed = true;
      map[term.row].stamp = row;
    }
  }
  count = 0;
  for (size_t i = 0; i < map.size(); ++i) {
    if (!work.take()) return false;
    if (!map[i].needed) continue;
    map[i].ordinal = count++;
    if (i >= n) continue;
    const auto& term = recipe.primitives[i];
    if (term.kind > hybrid_kind::paths ||
        ((term.kind >= hybrid_kind::incidence) && (!term.count || term.first > recipe.labels.size() ||
                                                   term.count > recipe.labels.size() - term.first)))
      return fail(err, errc::malformed, i, "invalid widened primitive");
  }
  return true;
}

struct emitter {
  ogi::io::byte_sink sink;
  topology_bound_meter& work;
  error& err;

  bool rejected() noexcept {
    // A buffered owner may have exhausted the same memory or work meter.
    if (err.code != errc::none || work.stop != topology_bound_stop::none) return false;
    return fail(err, errc::io, 0, "writing widened receipt failed");
  }
  bool text(string_view s) noexcept { return work.take(s.size()) && (sink.write(s) || rejected()); }
  bool number(uint64_t value) noexcept {
    return work.take(20) && (ogi::io::decimal_u64(sink, value) || rejected());
  }
  bool field(string_view prefix, uint64_t value) noexcept { return text(prefix) && number(value); }
  bool fraction(string_view n, string_view d, uint64_t a, uint64_t b) noexcept {
    // v5 checks the reduced fraction, including 0/1 when no residue is claimed.
    auto x = a, y = b;
    while (y) {
      if (!work.take()) return false;
      const auto t = x % y;
      x = y;
      y = t;
    }
    return field(n, a / x) && field(d, b / x);
  }
  bool pair(size_t j, uint64_t key, uint64_t value) noexcept {
    return text(j ? "," : " terms=") && number(key) && text(":") && number(value);
  }
  bool split(const split_plan& tree, const buffer<retained>& map, size_t ordinal) noexcept {
    size_t pending = 1, terms{};
    for (const auto& node : tree.nodes) {
      if (!pending) return fail(err, errc::malformed, ordinal, "trailing split node");
      if (!field("topology_certify_hybrid S ordinal=", ordinal++)) return false;
      if (!node.count) {
        if (!field(" kind=split index=", node.column) || !field(" k=", node.cut)) return false;
        ++pending;
      } else {
        --pending;
        if (!node.denominator || node.first != terms || node.count > tree.terms.size() - terms)
          return fail(err, errc::malformed, ordinal, "invalid leaf span");
        if (!field(" kind=leaf d=", node.denominator)) return false;
        for (size_t j = 0; j < node.count; ++j) {
          const auto& term = tree.terms[terms++];
          if (!pair(j, map[term.row].ordinal, term.multiplier)) return false;
        }
      }
      if (!text("\n")) return false;
    }
    return (!pending && terms == tree.terms.size()) ||
           fail(err, errc::malformed, ordinal, "incomplete split tree");
  }
  bool rows(const wide_recipe& recipe, const buffer<retained>& map, size_t original) noexcept {
    constexpr const char* kinds[]{"w", "c", "b", "m", "q", "w", "w", "w", "r", "t", "u", "f", "h", "p"};
    static_assert(sizeof(kinds) / sizeof(*kinds) == size_t(hybrid_kind::paths) + 1);
    const auto n = recipe.primitives.size();
    for (size_t i = 0; i < map.size(); ++i) {
      if (!work.take()) return false;
      const auto& info = map[i];
      if (!info.needed) continue;
      const auto kind = i < n ? kinds[size_t(recipe.primitives[i].kind)] : "g";
      const auto index = i >= n                                                ? recipe.cuts[i - n].divisor
                         : is_projection(recipe.primitives[i].kind) ? info.weight
                                                                               : recipe.primitives[i].index;
      if (!field("topology_certify_hybrid S ordinal=", info.ordinal) || !text(" kind=") || !text(kind) ||
          !field(" index=", index) || !field(" n=", info.mass.numerator) ||
          !field(" d=", info.mass.denominator))
        return false;
      if (i >= n) {
        const auto& cut = recipe.cuts[i - n];
        for (size_t j = 0; j < cut.count; ++j) {
          const auto& in = recipe.inputs[cut.first + j];
          if (!pair(j, map[in.row].ordinal, in.multiplier)) return false;
        }
      } else if (recipe.primitives[i].kind == hybrid_kind::incidence ||
                 recipe.primitives[i].kind == hybrid_kind::cycle ||
                 recipe.primitives[i].kind == hybrid_kind::triple ||
                 recipe.primitives[i].kind == hybrid_kind::center ||
                 recipe.primitives[i].kind == hybrid_kind::fiber ||
                 recipe.primitives[i].kind == hybrid_kind::hidden ||
                 recipe.primitives[i].kind == hybrid_kind::paths ||
                 recipe.primitives[i].kind == hybrid_kind::shape) {
        const auto& term = recipe.primitives[i];
        for (size_t j = 0; j < term.count; ++j) {
          auto label = recipe.labels[term.first + j];
          if (term.kind == hybrid_kind::cycle || term.kind == hybrid_kind::triple) {
            // Virtual operands were marked and range-checked before the
            // first byte of this frame was emitted.
            if (label.block >= original) label.block = map[label.block - original].weight;
            if (label.tip >= original) label.tip = map[label.tip - original].weight;
          }
          if (!pair(j, label.block, label.tip)) return false;
        }
      }
      if (!text("\n")) return false;
    }
    return true;
  }
};

} // namespace

bool write_widened(ogi::io::byte_sink sink, const frame& proof, const claim& old, const wide_recipe& recipe,
                   const hybrid_packing& packing, unsigned prime, uint64_t extra, memory_budget& memory,
                   topology_bound_meter& work, error& err, const split_plan* tree, bool retain_operands) noexcept {
  if (!sink) return fail(err, errc::io, 0, "missing widened receipt sink");
  if ((old.version != 2 && old.version != 3 && !hybrid_version(old.version) && old.version != 7) || !old.have_lower ||
      !proof.counts[size_t(row_kind::structure)][0] || !packing.denominator ||
      (prime ? prime != 2 && prime != 3 && prime != 5 : extra != 0) ||
      (tree && (packing.denominator != 1 || prime || extra)))
    return fail(err, errc::malformed, 0, "invalid widened receipt premises");

  const auto& h = proof.header;
  uint64_t prior = old.lower, seal{}, total{};
  // On a replacement, cutoff rows still refer to the original unmixed
  // floor. The old hybrid endpoint cannot survive removal of its recipe.
  for (const auto& entry : h.entries)
    if (!work.take(2) || !work.take(entry.value.size())) return false;
  if (!h.number("work", seal, err) || (hybrid_version(old.version) && !h.number("hybrid_prior", prior, err)) ||
      (old.version == 7 && !h.number("dicut_prior", prior, err)))
    return false;
  if (!checked_add(packing.numerator, extra, total))
    return fail(err, errc::overflow, 0, "widened endpoint overflows");
  const auto mixed = total / packing.denominator + uint64_t(total % packing.denominator != 0);
  const auto lower = mixed > prior ? mixed : prior;
  if (prior < old.base || prior > old.lower || (old.have_upper && lower > old.upper))
    return fail(err, errc::malformed, 0, "widened receipt contradicts existing interval");
  const bool exact = old.have_upper && lower == old.upper;
  buffer<retained> map{memory, true};
  size_t count{};
  if (!compact(recipe, map, count, work, err, tree)) return false;
  const auto nodes = tree ? tree->nodes.size() : 0;
  if (nodes > SIZE_MAX - count) return fail(err, errc::overflow, count, "too many split nodes");

  // A checkpoint can carry an unpublished projection. Preserve v5 on
  // the wire by appending only needed projections to the premise catalog.
  const auto original = proof.counts[size_t(row_kind::weight)][0];
  auto weights = original;
  if (!work.take(recipe.primitives.size())) return false;
  // A pair or triple can use projections with no payment of their own.
  // A shorter branch proof can also remove the last use of an operand
  // from the leaves. On a compact restart keep the tested interactions'
  // projections available for pricing. They are checked as ordinary
  // weighted rows and carry no additional payment in the proof.
  for (size_t i = 0; i < recipe.primitives.size(); ++i) {
    const auto& term = recipe.primitives[i];
    if (map[i].needed && is_projection(term.kind)) map[i].operand = true;
    if (term.kind != hybrid_kind::cycle && term.kind != hybrid_kind::triple) continue;
    if (!map[i].needed && !(tree && retain_operands)) continue;
    if (term.count != (term.kind == hybrid_kind::cycle ? 1u : 2u) ||
        term.first > recipe.labels.size() || term.count > recipe.labels.size() - term.first)
      return fail(err, errc::malformed, i, "invalid interaction extent");
    if (!work.take(term.count)) return false;
    for (size_t j = 0; j < term.count; ++j) {
      const auto label = recipe.labels[term.first + j];
      const uint64_t ids[]{label.block, label.tip};
      for (const auto id : ids) {
        if (id < original) continue;
        const auto row = id - original;
        if (row >= i || !is_projection(recipe.primitives[row].kind))
          return fail(err, errc::malformed, i, "unresolved projection operand");
        const auto& source = recipe.primitives[row];
        if (!source.count || source.first > recipe.labels.size() ||
            source.count > recipe.labels.size() - source.first)
          return fail(err, errc::malformed, row, "invalid projection operand extent");
        map[row].operand = true;
      }
    }
  }
  if (!work.take(recipe.primitives.size())) return false;
  for (size_t i = 0; i < recipe.primitives.size(); ++i) {
    if (!map[i].operand) continue;
    if (weights == SIZE_MAX) return fail(err, errc::overflow, i, "weight ordinal overflows");
    map[i].weight = weights++;
  }
  emitter out{sink, work, err};
  if (!out.text("topology_certify S")) return false;
  for (const auto& entry : h.entries) {
    if (!work.take()) return false;
    const auto k = entry.key;
    if (weights != original) {
      // The first weighted portfolio has an empty selection worth the
      // singleton floor. An old dual need not cover newly added rows.
      if (k == "weight_rows") {
        if (!out.field(" weight_rows=", weights)) return false;
        continue;
      }
      if (!original && (k == "weighted_lower" || k == "weighted_numerator" || k == "weighted_denominator")) {
        if (!out.text(" ") || !out.text(k) || !out.field("=", k == "weighted_denominator" ? 1 : old.base))
          return false;
        continue;
      }
      if (k == "weight_dual_rows" || k == "weighted_optimal" || k == "weighted_dual_numerator") {
        if (!out.text(" ") || !out.text(k) || !out.field("=", 0)) return false;
        continue;
      }
    }
    if (k == "proof_version" || k == "lower_bound" || k == "gap" || k == "globally_optimal" ||
        k == "status" || k.starts_with("hybrid_") || k.starts_with("dicut_") ||
        (old.version == 2 &&
         (k == "complement_components_rows" || k == "complement_component_rows" || k == "continuation_rows")))
      continue;
    if (!out.text(" ") || !out.text(k) || !out.text("=") || !out.text(entry.value)) return false;
  }
  if (old.version == 2 &&
      !out.text(" complement_components_rows=0 complement_component_rows=0 continuation_rows=0"))
    return false;
  if (!out.text(tree ? " proof_version=6" : " proof_version=5") ||
      !out.text(exact ? " status=optimal" : " status=bounded") ||
      !out.field(" lower_bound=", lower) || !out.field(" gap=", old.have_upper ? old.upper - lower : 0) ||
      !out.field(" globally_optimal=", exact) || !out.field(" hybrid_prior=", prior) ||
      !out.field(" hybrid_rows=", count + nodes) ||
      !out.field(tree ? " hybrid_nodes=" : " hybrid_prime=", tree ? nodes : prime) ||
      !out.field(" hybrid_lower=", mixed))
    return false;
  if (!tree &&
      (!out.fraction(" hybrid_numerator=", " hybrid_denominator=", packing.numerator, packing.denominator) ||
       !out.fraction(" hybrid_extra_numerator=", " hybrid_extra_denominator=", extra, packing.denominator)))
    return false;
  if (!out.text("\n")) return false;

  for (const auto& row : proof.rows) {
    if (!work.take()) return false;
    if (row.kind == row_kind::hybrid || row.kind == row_kind::dicut ||
        (weights != original && row.kind == row_kind::dual)) continue;
    // frame::read preserves the whitespace after the source label and
    // all subsequent fields, including ordinals and coordinate domains.
    if (size_t(row.kind) >= row_kinds || row.payload.empty() || !blank(row.payload[0]))
      return fail(err, errc::malformed, row.offset, "invalid widened premise row");
    if (!out.text("topology_certify_") || !out.text(rules[size_t(row.kind)].suffix) || !out.text(" S") ||
        !out.text(row.payload) || !out.text("\n"))
      return false;
  }
  if (weights != original) {
    for (size_t i = 0; i < recipe.primitives.size(); ++i) {
      const auto& p = recipe.primitives[i];
      if (!map[i].operand) continue;
      const auto id = map[i].weight;
      if (!out.field("topology_certify_weight_row S ordinal=", id) || !out.field(" count=", p.count) ||
          !out.field(" kind=0 left=0 right=0 witness=0 numerator=", p.index) || !out.text(" denominator=1\n"))
        return false;
      for (size_t j = 0; j < p.count; ++j)
        if (!out.field("topology_certify_weight_site S row=", id) || !out.field(" ordinal=", j) ||
            !out.field(" site=", recipe.labels[p.first + j].block) ||
            !out.text(" numerator=1 denominator=1\n"))
          return false;
    }
  }
  return out.rows(recipe, map, original) && (!tree || out.split(*tree, map, count)) &&
         out.field("topology_certify_end S work=", seal) && out.text("\n") && work.take(0);
}

} // namespace matsen::larch3::topology_receipt_detail
