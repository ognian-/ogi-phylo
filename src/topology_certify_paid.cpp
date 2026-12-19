#include "topology_certify_paid.hpp"
#include "topology_certify_attachment.hpp"
#include "topology_certify_block_count.hpp"
#include "topology_certify_discovery_state.hpp"
#include "topology_certify_growth.hpp"
#include "topology_certify_network.hpp"
#include "topology_certify_wide.hpp"
#include "topology_certify_wide_write.hpp"

namespace matsen::larch3::topology_receipt_detail {
namespace {

bool bad(error& err) noexcept {
  return fail(err, errc::malformed, 0, "invalid paid projection dependencies");
}

bool joined(hybrid_kind kind) noexcept {
  return kind == hybrid_kind::cycle || kind == hybrid_kind::triple;
}

template<class T>
bool append(buffer<T>& dst, const T& value, topology_bound_meter& work, error& err) noexcept {
  return (dst.size() < dst.capacity() || work.take(dst.size())) && dst.push(value, err);
}

} // namespace

bool paid_closure(const wide_recipe& source, size_t weights, memory_budget& memory,
                  topology_bound_meter& work, wide_recipe& out, error& err) noexcept {
  buffer<size_t> discarded{memory, true};
  return retained_closure(source, weights, {}, memory, work, out, discarded, err);
}

// Keep paid and explicitly requested rows with their dependencies in
// original order. A cut uses only primitives. Each virtual operand refers
// to an earlier primitive. Decoding a checkpoint does not validate it.
bool retained_closure(const wide_recipe& source, size_t weights, const buffer<uint8_t>& extra,
                      memory_budget& memory, topology_bound_meter& work, wide_recipe& out,
                      buffer<size_t>& ordinals, error& err) noexcept {
  const size_t n = source.primitives.size();
  if (weights > SIZE_MAX - n || source.cuts.size() > SIZE_MAX - n) return bad(err);
  const size_t total = n + source.cuts.size();
  buffer<size_t> map{memory, true};
  wide_recipe rows{memory};
  if (!work.take(total) || !map.resize(total, err) || !work.take(source.selection.size())) return false;
  for (auto s : source.selection) {
    if (s.row >= total || map[s.row] || !s.weight.numerator || !s.weight.denominator) return bad(err);
    map[s.row] = 1;
  }
  if (!extra.empty()) {
    if (extra.size() != total) return bad(err);
    if (!work.take(total)) return false;
    for (size_t i = 0; i < total; ++i) {
      if (extra[i] > 1) return bad(err);
      if (extra[i]) map[i] = 1;
    }
  }
  if (!work.take(total)) return false;
  for (size_t end = total; end; --end) {
    const auto i = end - 1;
    if (!map[i]) continue;
    if (i >= n) {
      auto c = source.cuts[i - n];
      if (!c.count || c.first > source.inputs.size() || c.count > source.inputs.size() - c.first)
        return bad(err);
      if (!work.take(c.count)) return false;
      for (size_t j = 0; j < c.count; ++j) {
        const auto row = source.inputs[c.first + j].row;
        if (row >= n) return bad(err);
        map[row] = 1;
      }
    } else {
      auto p = source.primitives[i];
      if (p.first > source.labels.size() || p.count > source.labels.size() - p.first ||
          (p.kind == hybrid_kind::weight && p.index >= weights)) return bad(err);
      if (!joined(p.kind)) continue;
      if (p.count != 1 + size_t(p.kind == hybrid_kind::triple)) return bad(err);
      if (!work.take(p.count)) return false;
      for (size_t j = 0; j < p.count; ++j) {
        auto x = source.labels[p.first + j];
        const uint64_t ids[]{x.block, x.tip};
        for (auto id : ids) if (id >= weights) {
          const auto k = id - weights;
          if (k >= i || !is_projection(source.primitives[k].kind)) return bad(err);
          map[k] = 1;
        }
      }
    }
  }
  if (!work.take(total)) return false;
  for (size_t i = 0; i < total; ++i) {
    if (!map[i]) continue;
    map[i] = rows.primitives.size() + rows.cuts.size() + 1;
    if (i >= n) {
      const auto c = source.cuts[i - n];
      if (!work.take(c.count) ||
          !append(rows.cuts, {rows.inputs.size(), c.count, c.divisor}, work, err)) return false;
      for (size_t j = 0; j < c.count; ++j) {
        auto t = source.inputs[c.first + j];
        t.row = map[t.row] - 1;
        if (!append(rows.inputs, t, work, err)) return false;
      }
    } else {
      auto p = source.primitives[i];
      const auto first = p.first;
      p.first = p.count ? rows.labels.size() : 0;
      if (!work.take(p.count) || !append(rows.primitives, p, work, err)) return false;
      for (size_t j = 0; j < p.count; ++j) {
        auto x = source.labels[first + j];
        if (joined(p.kind)) {
          if (x.block >= weights) x.block = weights + (map[x.block - weights] - 1);
          if (x.tip >= weights) x.tip = weights + (map[x.tip - weights] - 1);
        }
        if (!append(rows.labels, x, work, err)) return false;
      }
    }
  }
  if (!work.take(source.selection.size()) || !rows.selection.reserve(source.selection.size(), err))
    return false;
  for (auto s : source.selection)
    if (!rows.selection.push({map[s.row] - 1, s.weight}, err)) return false;
  out = static_cast<wide_recipe&&>(rows);
  ordinals = static_cast<buffer<size_t>&&>(map);
  return true;
}

namespace {
struct proposal {
  uint64_t sites[topology_block_sites_max]{};
  size_t count{};
  uint64_t debit{};
  hybrid_kind kind{};
  bool used{};
};
struct reference {
  size_t proposal_id{}, replacement{};
  bool ingredient{};
};

struct pricing {
  topology_bound_input input;
  const topology_structure_bank& structure;
  const topology_weighted_bank& weights;
  memory_budget& memory;
  topology_bound_meter& work;
  paid_projection_report& report;
  error& err;
  buffer<reference> refs{memory, true};
  buffer<proposal> cache{memory, true};
  buffer<size_t> slots{memory, true};
  const size_t original{weights.rows.size()};

  bool rebuild(const wide_recipe& r, hybrid_packing& packing, hybrid_bank& bank) noexcept {
    const auto n = r.primitives.size();
    if (!build_hybrid_rows(input, structure, weights, r.primitives.data(), n,
                            r.labels.data(), r.labels.size(), memory, work, bank, err,
                            nullptr, nullptr, r.primitives.data(), n)) return false;
    for (const auto& cut : r.cuts)
      if (!append_hybrid_cut(bank, r.inputs.data() + cut.first, cut.count, cut.divisor,
                             memory, work, err)) return false;
    return check_hybrid_packing(bank, {r.selection.data(), r.selection.size()}, memory, work, packing, err);
  }

  bool price(proposal& p) noexcept {
    topology_counted_block computed{memory};
    uint64_t metric{}, base{};
    if (!count_topology_block(input, p.sites, p.count, memory, work, computed, err) ||
        !topology_structure_detail::metric_floor(computed, p.count, memory, work, metric, err))
      return false;
    for (size_t i = 0; i < p.count; ++i) {
      const auto& c = input.columns[p.sites[i] - 1];
      if (!work.take(c.size + 1)) return false;
      unsigned states = c.reference_mask;
      for (size_t k = 0; k < c.size; ++k) states |= c.deviations[k].mask;
      base += __builtin_popcount(states) - 1;
    }
    const auto common = metric > computed.lower ? metric : computed.lower;
    auto floor = common;
    if (computed.components >= 3 && computed.components <= 8 && computed.rows.size() <= 512) {
      topology_attachment_result bound{};
      if (!topology_attachment_floor(computed.rows.data(), computed.rows.size(), p.count,
                                     memory, work, bound, err)) return false;
      ++report.charts;
      report.caps += bound.capped;
      if (bound.lower > floor) floor = bound.lower;
    }
    p.kind = floor > common ? hybrid_kind::network : hybrid_kind::connector;
    p.debit = floor > base ? floor - base : 0;
    return true;
  }

  bool visit(const wide_recipe& rows, size_t id, bool ingredient) noexcept {
    if (!work.take()) return false;
    if (id >= refs.size()) return bad(err);
    auto& ref = refs[id];
    ref.ingredient |= ingredient;
    if (ref.proposal_id) {
      ++report.references;
      return true;
    }
    proposal candidate{};
    uint64_t prior{};
    if (id < original) {
      if (!projection_anchor(weights, id, candidate.sites, candidate.count, prior, work, err)) return false;
      if (!candidate.count) return true;
    } else {
      const auto& p = rows.primitives[id - original];
      if (!is_projection(p.kind) || p.count < 2 || p.count > topology_block_sites_max) return bad(err);
      if (!work.take(p.count)) return false;
      candidate.count = p.count;
      prior = p.index;
      for (size_t j = 0; j < p.count; ++j) candidate.sites[j] = rows.labels[p.first + j].block;
    }
    ++report.references;
    // Hash for lookup only. Physical site equality is checked on every hit.
    if (!work.take(candidate.count)) return false;
    auto key = uint64_t(candidate.count);
    for (size_t j = 0; j < candidate.count; ++j)
      key = (key ^ candidate.sites[j]) * 1099511628211ULL;
    auto pos = key % slots.size();
    while (slots[pos]) {
      if (!work.take(candidate.count + 1)) return false;
      const auto& p = cache[slots[pos] - 1];
      if (p.count == candidate.count &&
          !__builtin_memcmp(p.sites, candidate.sites, p.count * sizeof(uint64_t))) break;
      if (++pos == slots.size()) pos = 0;
    }
    if (!slots[pos]) {
      if (!price(candidate) || !append(cache, candidate, work, err)) return false;
      slots[pos] = cache.size();
      ++report.supports;
    }
    auto& best = cache[slots[pos] - 1];
    if (best.debit > prior) {
      ref.proposal_id = slots[pos];
      if (!best.used) ++report.offers;
      best.used = true;
    }
    return true;
  }

  bool collect(const wide_recipe& r) noexcept {
    const auto n = r.primitives.size();
    if (n > (SIZE_MAX - 1) / 8 || original > SIZE_MAX - n) return bad(err);
    if (!work.take(n + original) || !refs.resize(n + original, err) ||
        !work.take(8 * n + 1) || !slots.resize(8 * n + 1, err)) return false;
    for (size_t i = 0; i < n; ++i) {
      const auto& p = r.primitives[i];
      if (!work.take()) return false;
      if (is_projection(p.kind) || p.kind == hybrid_kind::weight) {
        if (!visit(r, is_projection(p.kind) ? original + i : p.index, false)) return false;
      } else if (joined(p.kind)) {
        const auto a = r.labels[p.first];
        if (!visit(r, a.block, true) || !visit(r, a.tip, true) ||
            (p.count == 2 && !visit(r, r.labels[p.first + 1].tip, true))) return false;
      }
    }
    return true;
  }

  bool projection(wide_recipe& dst, size_t index) noexcept {
    const auto& q = cache[index - 1];
    if (!work.take(q.count) ||
        !append(dst.primitives, {q.kind, q.debit, dst.labels.size(), q.count}, work, err)) return false;
    for (size_t j = 0; j < q.count; ++j)
      if (!append(dst.labels, {q.sites[j], 1}, work, err)) return false;
    return true;
  }

  // Never overwrite immutable premises. Prepend new projections when
  // an existing weight is an operand, then rebase and sort the IDs of
  // each affected composition. Every original row keeps its own slot.
  bool substitute(wide_recipe& r) noexcept {
    wide_recipe dst{memory};
    if (!work.take(refs.size())) return false;
    for (size_t i = 0; i < original; ++i) {
      auto& ref = refs[i];
      if (!ref.ingredient || !ref.proposal_id) continue;
      ref.replacement = original + dst.primitives.size();
      if (!projection(dst, ref.proposal_id)) return false;
    }
    const auto shift = dst.primitives.size();
    if (shift > SIZE_MAX - refs.size()) return bad(err);
    const auto translate = [&](size_t i) noexcept {
      return i >= original ? i + shift : refs[i].proposal_id ? refs[i].replacement : i;
    };
    for (size_t i = 0; i < r.primitives.size(); ++i) {
      auto p = r.primitives[i];
      if (!work.take(1 + p.count)) return false;
      if (is_projection(p.kind) || p.kind == hybrid_kind::weight) {
        const auto plan = refs[is_projection(p.kind) ? original + i : p.index].proposal_id;
        if (plan) {
          if (!projection(dst, plan)) return false;
          continue;
        }
      }
      const auto first = p.first;
      p.first = p.count ? dst.labels.size() : 0;
      if (!append(dst.primitives, p, work, err)) return false;
      if (joined(p.kind)) {
        size_t ids[]{translate(r.labels[first].block), translate(r.labels[first].tip),
                     p.count == 2 ? translate(r.labels[first + 1].tip) : SIZE_MAX};
        for (size_t k = 1; k <= p.count; ++k)
          for (size_t j = k; j && ids[j] < ids[j - 1]; --j) {
            const auto temp = ids[j];
            ids[j] = ids[j - 1];
            ids[j - 1] = temp;
          }
        for (size_t j = 1; j <= p.count; ++j)
          if (!append(dst.labels, {ids[0], ids[j]}, work, err)) return false;
      } else {
        for (size_t j = 0; j < p.count; ++j)
          if (!append(dst.labels, r.labels[first + j], work, err)) return false;
      }
    }
    if (!work.take(r.inputs.size()) || !work.take(r.selection.size())) return false;
    r.primitives = static_cast<decltype(r.primitives)&&>(dst.primitives);
    r.labels = static_cast<decltype(r.labels)&&>(dst.labels);
    for (auto& x : r.inputs) x.row += shift;
    for (auto& s : r.selection) s.row += shift;
    return true;
  }

  bool run(wide_recipe& rows, hybrid_packing& packing, hybrid_bank& bank) noexcept {
    if (rows.selection.empty()) return true;
    report.rows = rows.primitives.size() + rows.cuts.size();
    report.payments = rows.selection.size();
    auto begin = work.used;
    if (!rebuild(rows, packing, bank)) return false;
    report.closure_work = work.used - begin;
    report.opened = true;
    report.after_n = report.before_n = packing.numerator;
    report.after_d = report.before_d = packing.denominator;
    report.after_lower = report.before_lower = packing.lower;
    begin = work.used;
    if (!collect(rows)) return false;
    report.chart_work = work.used - begin;
    if (!report.offers) return true;
    begin = work.used;
    // These are only proposals until every changed debit, interaction,
    // cut and the exact payment slate have passed the ordinary builders.
    bank = hybrid_bank{memory};
    if (!substitute(rows) || !rebuild(rows, packing, bank)) return false;
    report.validation_work = work.used - begin;
    if (__uint128_t(packing.numerator) * report.before_d <
        __uint128_t(report.before_n) * packing.denominator) return bad(err);
    report.accepted = report.offers;
    report.after_n = packing.numerator;
    report.after_d = packing.denominator;
    report.after_lower = packing.lower;
    return true;
  }
};

struct writer {
  buffer<uint8_t> bytes;
  topology_bound_meter& work;
  error& err;
  static bool put(void* ctx, ogi::string_view s) noexcept {
    auto& self = *static_cast<writer*>(ctx);
    auto& dst = self.bytes;
    if (s.size() > SIZE_MAX - dst.size()) return bad(self.err);
    const auto offset = dst.size(), end = offset + s.size();
    if (end > dst.capacity()) {
      const auto next = dst.capacity() <= SIZE_MAX / 2 ? dst.capacity() * 2 : end;
      if (!self.work.take(offset) || !dst.reserve(next > end ? next : end, self.err)) return false;
    }
    if (!dst.resize(end, self.err)) return false;
    __builtin_memcpy(dst.data() + offset, s.data(), s.size());
    return true;
  }
};

bool attempt(const frame& proof, const claim& old, topology_bound_input input,
             const topology_structure_bank& structure, const topology_weighted_bank& weights,
             wide_job& job, memory_budget& memory, topology_bound_meter& work, error& err) noexcept {
  auto& run = *job.automatic;
  auto& report = run.details.paid;
  wide_recipe closure{memory};
  {
    wide_recipe hints{memory};
    const auto start = work.used;
    if (!read_discovery_menu(run.prior_state, old, input, structure, weights, hints, memory, work, err) ||
        !paid_closure(hints, weights.rows.size(), memory, work, closure, err)) return false;
    report.decode_work = work.used - start;
  }
  hybrid_bank bank{memory};
  hybrid_packing packing{memory};
  if (!pricing{input, structure, weights, memory, work, report, err}.run(closure, packing, bank)) return false;
  if (!report.accepted || report.after_lower <= old.lower) return true;
  writer output{buffer<uint8_t>{memory, true}, work, err};
  if (!write_widened({&output, writer::put}, proof, old, closure, packing, 0, 0, memory, work, err)) return false;
  topology_receipt_verification check{};
  const auto start = work.used;
  if (!run.source || !verify_topology_receipt(*run.source, run.witness, {output.bytes.data(), output.bytes.size()},
                                              "S", nullptr, memory, work, check, err)) return false;
  report.verify_work = work.used - start;
  if (check.status != topology_receipt_status::verified || !check.lower_available ||
      check.lower_bound != report.after_lower || check.proof_version != 5 ||
      (old.have_upper && (!check.upper_available || check.upper_bound > old.upper))) return bad(err);
  report.verified = report.promoted = true;
  run.saved = static_cast<buffer<uint8_t>&&>(output.bytes);
  run.saved_lower = job.best_lower = report.after_lower;
  job.pack_n = packing.numerator;
  job.pack_d = packing.denominator;
  job.selected = closure.selection.size();
  // Only the checked closure can be carried to the promoted endpoint.
  // Never copy the unvalidated dormant bank or its old branch history.
  if (run.next_state) {
    error ignored{};
    discovery_state empty{memory};
    hybrid_carry cold{memory};
    const auto save = work.used;
    if (save_discovery(run.next_state, old, closure, bank, cold, empty.keep, empty.history, empty.points,
                       nullptr, {}, memory, work, ignored, weights.rows.size())) {
      run.checkpointed = true;
      run.state_rows = bank.rows.size();
    }
    run.state_work += work.used - save;
  }
  return true;
}
} // namespace

bool price_paid_projections(topology_bound_input input, const topology_structure_bank& structure,
                            const topology_weighted_bank& weights, wide_recipe& rows, memory_budget& memory,
                            topology_bound_meter& work, paid_projection_report& report, hybrid_packing& out,
                            error& err) noexcept {
  hybrid_bank bank{memory};
  return pricing{input, structure, weights, memory, work, report, err}.run(rows, out, bank);
}

bool paid_before_search(const frame& proof, const claim& old, topology_bound_input input,
                        const topology_structure_bank& structure, const topology_weighted_bank& weights,
                        wide_job& job, memory_budget& memory, topology_bound_meter& work,
                        error& err) noexcept {
  auto& report = job.automatic->details.paid;
  report.attempted = true;
  // Speculation gets half the remaining search lease. A bad hint,
  // incomplete reconstruction or failed replay cannot change the prior.
  topology_bound_meter local{(work.limit - work.used) / 2};
  local.cancellation = work.cancellation;
  local.deadline_ns = work.deadline_ns;
  error reason{};
  const bool ok = attempt(proof, old, input, structure, weights, job, memory, local, reason);
  work.used += local.used;
  report.work = local.used;
  report.limited = local.stop != topology_bound_stop::none || reason.code == errc::resource_limit;
  if (!ok) report.rejected = report.offers - report.accepted;
  return work.take(0);
}
} // namespace matsen::larch3::topology_receipt_detail
