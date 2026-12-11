#include "topology_certify_pivot.hpp"

#include "topology_certify_weighted.hpp"

#include <ogi/fallible_sort_u64.hpp>

namespace matsen::topology_certify_detail {
namespace {

bool charge_swap(void* opaque, ogi::u64_sort_swap_kind) noexcept {
  return static_cast<topology_bound_meter*>(opaque)->take();
}

bool normalize(const uint64_t* rows, size_t count, size_t words, buffer<uint64_t>& out,
               memory_budget& memory, topology_bound_meter& work, error& err) noexcept {
  buffer<uint64_t> order{memory, true};
  if (!work.take(count) || !order.resize(count, err)) return false;
  for (size_t i = 0; i < count; ++i) order[i] = i;
  struct ordering {
    const uint64_t* rows;
    size_t words;
    topology_bound_meter& work;
  } state{rows, words, work};
  const auto compare = [](void* opaque, uint64_t a, uint64_t b, int& cmp) noexcept {
    const auto& active = *static_cast<const ordering*>(opaque);
    if (!active.work.take(active.words)) return false;
    cmp = 0;
    for (size_t j = active.words; j--;) {
      const auto x = active.rows[a * active.words + j], y = active.rows[b * active.words + j];
      if (x != y) { cmp = x < y ? -1 : 1; break; }
    }
    return true;
  };
  if (count > 1 && !ogi::controlled_fallible_sort_u64(order.data(), count, compare, &state,
                                                      {&work, charge_swap})) return false;
  out.clear();
  if (!work.take(count * words) || !out.resize(count * words, err)) return false;
  for (size_t i = 0; i < count; ++i)
    for (size_t j = 0; j < words; ++j) out[i * words + j] = rows[order[i] * words + j];
  return true;
}

bool remove_chunk(const buffer<uint64_t>& source, size_t begin, size_t end, buffer<uint64_t>& target,
                  topology_bound_meter& work, error& err) noexcept {
  target.clear();
  const auto count = source.size() - (end - begin);
  if (!work.take(count) || !target.resize(count, err)) return false;
  for (size_t j = 0; j < begin; ++j) target[j] = source[j];
  for (size_t j = begin; j < count; ++j) target[j] = source[j + end - begin];
  return true;
}

void replace(buffer<uint64_t>& current, buffer<uint64_t>& candidate) noexcept {
  auto saved = static_cast<buffer<uint64_t>&&>(current);
  current = static_cast<buffer<uint64_t>&&>(candidate);
  candidate = static_cast<buffer<uint64_t>&&>(saved);
}

bool mine_rule(const topology_reprice_network& hint, const topology_reprice_result& prior, size_t width,
               memory_budget& memory, topology_bound_meter& work, topology_pivot_result& out,
               error& err, const topology_pivot_limits& limits) noexcept {
  topology_network_family family{memory};
  if (!enumerate_topology_networks(out.counted, width, out.intrinsic, memory, work, family,
                                   err, limits.connector)) return false;
  if (!family.complete) { out.capped = family.cap != topology_network_cap::none; return true; }
  if (!limits.checks) { out.capped = true; return true; }

  buffer<uint64_t> required{memory, true}, forbidden{memory, true};
  const auto words = out.words;
  if (!normalize(prior.required.data(), hint.prior_required, words, required, memory, work, err) ||
      !normalize(prior.forbidden.data(), hint.prior_forbidden, words, forbidden, memory, work, err)) return false;
  topology_network_scope_report graph{};
  const auto probe = [&]() noexcept {
    ++out.checks;
    return check_topology_network_scope(out.counted, width, family,
        {required.data(), forbidden.data(), required.size() / words, forbidden.size() / words},
        false, memory, work, graph, err, limits.connector, topology_network_scope_check::coherent);
  };
  if (!probe()) return false;
  if (!graph.exact_complete || !graph.exact_excluded) {
    out.capped = graph.spanning_capped || graph.cap != topology_network_cap::none;
    return true;
  }
  const auto keep = [&]() noexcept {
    replace(out.required, required);
    replace(out.forbidden, forbidden);
    out.rule = true;
    out.network = graph;
  };
  keep();

  // Retain every checked core across advisory trials. Removing larger
  // consecutive chunks first makes the usual two-premise case cheap.
  auto literals = out.required.size() / words + out.forbidden.size() / words;
  size_t chunk = literals / 2 + literals % 2;
  while (literals && chunk) {
    bool removed{};
    for (size_t begin = 0; begin < literals;) {
      if (out.checks == limits.checks) { out.capped = true; return true; }
      const auto extent = chunk < literals - begin ? chunk : literals - begin;
      const auto end = begin + extent;
      const auto fixed = out.required.size() / words;
      const auto first = begin < fixed ? begin : fixed;
      const auto next = end < fixed ? end : fixed;
      if (!remove_chunk(out.required, first * words, next * words, required, work, err) ||
          !remove_chunk(out.forbidden, (begin - first) * words, (end - next) * words,
                        forbidden, work, err) || !probe()) return false;
      if (!graph.exact_complete) { out.capped = true; return true; }
      if (graph.exact_excluded) {
        keep();
        literals -= extent;
        removed = true;
        break;
      }
      begin = end;
    }
    if (!removed) chunk /= 2;
  }
  return true;
}

bool bound_block(const topology_reprice_input& in, const topology_reprice_scoped_budget& budget,
                 size_t at, topology_bound_meter& work, topology_reprice_score_range& range) noexcept {
  range = budget.blocks[at];
  const auto& block = in.blocks[at].block;
  uint64_t limit{};
  if (!work.take(block.count)) return false;
  for (size_t i = 0; i < block.count && limit < in.cutoff; ++i) {
    const auto maximum = budget.points[block.sites[i] - 1].maximum;
    limit += maximum < in.cutoff - limit ? maximum : in.cutoff - limit;
  }
  if (limit < range.maximum) range.maximum = limit;
  for (size_t i = 0; i < budget.weighted.size(); ++i) {
    if (!work.take()) return false;
    const auto& bounds = budget.weighted[i];
    if (bounds.maximum == UINT64_MAX) continue;  // This row exposes no raw projected score interval.
    const auto& row = in.bank->rows[in.selection[i].row];
    if (row.count != block.count) continue;
    bool match = true;
    for (size_t j = 0; j < row.count && match; ++j) {
      if (!work.take(block.count)) return false;
      const auto& point = in.bank->coordinates[row.first + j];
      bool present{};
      for (size_t k = 0; k < block.count; ++k) present |= point.site == block.sites[k];
      match = present && point.factor.numerator == point.factor.denominator;
    }
    if (!match) continue;
    if (bounds.minimum > range.minimum) range.minimum = bounds.minimum;
    if (bounds.maximum < range.maximum) range.maximum = bounds.maximum;
  }
  return true;
}

} // namespace

bool discover_topology_pivot(const topology_reprice_input& in, const topology_reprice_result& current,
                             const topology_reprice_result& prior, memory_budget& memory,
                             topology_bound_meter& work, topology_pivot_result& out, error& err,
                             topology_pivot_limits limits) noexcept {
  out = topology_pivot_result{memory};
  if (!prior.excluded || prior.lower != in.cutoff || prior.cutoff >= in.cutoff || current.excluded ||
      prior.catalogues.empty()) return true;
  const auto words = in.original.leaves / 64 + 1;
  if (current.cutoff != in.cutoff || current.words != words || prior.words != words ||
      current.required.size() % words || current.forbidden.size() % words ||
      prior.required.size() % words || prior.forbidden.size() % words)
    return fail(err, errc::invalid_graph, words, "pivot receipts differ from the current named scope");
  out.words = words;
  const topology_reprice_scope current_scope{current.required.data(), current.required.size() / words,
                                             current.forbidden.data(), current.forbidden.size() / words};
  topology_reprice_scoped_budget budget{memory};
  if (!price_topology_cutoff_scope(in, current_scope, nullptr, 0, memory, work,
                                   out.parent_lower, err, &budget)) return false;
  if (out.parent_lower > in.cutoff) { out.parent_excluded = true; return true; }
  if (budget.blocks.size() != in.block_count || budget.points.size() != in.original.sites ||
      budget.weighted.size() != in.selection_count)
    return fail(err, errc::invalid_graph, budget.blocks.size(), "pivot score budget has a different coordinate domain");

  const topology_reprice_network* selected{};
  topology_reprice_score_range interval{};
  for (const auto& hint : prior.catalogues) {
    if (!work.take()) return false;
    if (hint.weighted_row != SIZE_MAX || hint.block >= in.block_count ||
        hint.prior_required > prior.required.size() / words ||
        hint.prior_forbidden > prior.forbidden.size() / words) continue;
    const auto& block = in.blocks[hint.block];
    if (block.block.count < 2 || block.block.count > topology_projected_block::capacity ||
        block.floor == UINT64_MAX || hint.lower <= block.floor) continue;
    topology_reprice_score_range range{};
    if (!bound_block(in, budget, hint.block, work, range)) return false;
    if (range.minimum < block.floor) range.minimum = block.floor;
    if (range.minimum > range.maximum) {
      out.parent_lower = in.cutoff + 1;
      out.parent_excluded = true;
      return true;
    }
    if (range.maximum > block.floor + 1) continue;
    if (!selected || (hint.coherent && !selected->coherent)) { selected = &hint; interval = range; }
  }
  if (!selected) return true;
  const auto& block = in.blocks[selected->block];
  if (!count_topology_block(in.original, block.block.sites, block.block.count, memory, work, out.counted, err))
    return false;
  if (out.counted.lower > block.floor || out.counted.rows.empty()) return true;
  out.block = selected->block;
  out.intrinsic = block.floor;
  out.minimum = interval.minimum;
  out.maximum = interval.maximum;
  out.available = true;

  const auto global = work.limit;
  const auto local = limits.rule_work < global - work.used;
  if (local) work.limit = work.used + limits.rule_work;
  const auto checked = mine_rule(*selected, prior, block.block.count, memory, work, out, err, limits);
  work.limit = global;
  if (!checked && local && work.stop == topology_bound_stop::work_limit && err.code == errc::none) {
    work.stop = topology_bound_stop::none;
    out.capped = true;
    return true;
  }
  return checked;
}

} // namespace matsen::topology_certify_detail
