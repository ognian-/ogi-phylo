#include "larch3_topology_certify_combined.hpp"

#include "topology_certify_plan.hpp"
#include "topology_certify_weighted_congruence.hpp"

#include <larch3/graph.hpp>

namespace matsen::larch3 {
namespace {

bool receipt_work(uint64_t fixed, uint64_t rows, uint64_t per_row, topology_bound_meter& work,
                  error& err) noexcept {
  uint64_t extent{};
  if (!checked_mul(rows, per_row, extent) || !checked_add(extent, fixed, extent))
    return fail(err, errc::overflow, rows, "combined topology receipt work overflows");
  return work.take(extent);
}

template<class Search>
bool search_before_receipt(topology_bound_meter& work, error& err, bool& limited, Search search) noexcept {
  const auto ceiling = work.limit;
  work.limit -= (ceiling - work.used) / 8;
  const bool finished = search();
  work.limit = ceiling;
  limited = !finished && err.code == errc::none && work.stop == topology_bound_stop::work_limit;
  if (limited) work.stop = topology_bound_stop::none;
  return finished || limited;
}

bool finish_receipt(bool limited, topology_bound_meter& work) noexcept {
  if (limited) work.stop = topology_bound_stop::work_limit;
  return !limited;
}

bool append_cutoff(topology_certify_combined& state, topology_certify_detail::topology_reprice_result&& result,
                   memory_budget& memory, topology_bound_meter& work, error& err) noexcept {
  using catalogue = ogi::owned_object_array<topology_certify_detail::topology_reprice_result>;
  auto& previous = state.cutoffs;
  if (previous.size() == previous.capacity()) {
    size_t capacity = previous.size();
    if (capacity > SIZE_MAX / 2)
      return fail(err, errc::overflow, capacity, "topology cutoff receipt capacity overflows");
    capacity = capacity ? 2 * capacity : 2;
    if (!work.take(capacity)) return false;
    const auto acquire = [](void* context, size_t bytes) noexcept {
      error unused{};
      return static_cast<memory_budget*>(context)->allocate(bytes, unused, true);
    };
    catalogue larger;
    if (!larger.try_allocate(capacity, {&memory, acquire, buffer_detail::release}))
      return fail(err, errc::resource_limit, capacity, "topology cutoff receipts exceed owned memory");
    for (size_t i = 0; i < previous.size(); ++i)
      if (!larger.try_emplace_back(static_cast<topology_certify_detail::topology_reprice_result&&>(previous[i])))
        return fail(err, errc::invalid_graph, i, "topology cutoff receipt capacity changed");
    previous = static_cast<catalogue&&>(larger);
  }
  if (!previous.try_emplace_back(static_cast<topology_certify_detail::topology_reprice_result&&>(result)))
    return fail(err, errc::invalid_graph, previous.size(), "topology cutoff receipt capacity changed");
  return true;
}

} // namespace

bool offer_certification_source_cuts(const graph& source, const buffer<uint64_t>& names,
                                     certification_plan& plan, memory_budget& memory,
                                     topology_bound_meter& work, error& err) noexcept {
  const auto words = names.size() / 64 + 1;
  uint64_t extent{};
  if (!checked_mul(source.nodes.size(), words, extent) || extent > 262144) return true;
  buffer<uint64_t> masks{memory, true};
  if (!work.take(extent) || !masks.resize(size_t(extent), err)) return false;
  for (size_t i = 0; i < names.size(); ++i) {
    if (!work.take()) return false;
    masks[size_t(names[i])*words+i/64] = uint64_t{1} << (i%64);
  }
  for (size_t rank = source.topological.size(); rank; --rank) {
    if (!work.take()) return false;
    const auto id = source.topological[rank-1];
    if (id == source.root) continue;
    const auto& parent = source.nodes[id];
    auto* mask = masks.data() + size_t(id)*words;
    for (size_t j = 0; j < parent.outgoing_count; ++j) {
      if (!work.take(words)) return false;
      const auto child = source.edges[source.outgoing[parent.outgoing_begin+j]].child;
      const auto* lower = masks.data() + size_t(child)*words;
      for (size_t k = 0; k < words; ++k) mask[k] |= lower[k];
    }
    if (parent.kind != node_kind::inner || plan.cutoff_cuts.size()/words >= 512) continue;
    if (!work.take(words)) return false;
    size_t count{};
    for (size_t k = 0; k < words; ++k) count += unsigned(__builtin_popcountll(mask[k]));
    if (count < 2 || count >= names.size()) continue;
    bool duplicate = false;
    for (size_t at = 0; at < plan.cutoff_cuts.size() && !duplicate; at += words) {
      if (!work.take(words)) return false;
      size_t k{};
      while (k < words && plan.cutoff_cuts[at+k] == mask[k]) ++k;
      duplicate = k == words;
    }
    if (!duplicate) {
      const auto at = plan.cutoff_cuts.size();
      if (!work.take(words) || !plan.cutoff_cuts.resize(at+words, err)) return false;
      for (size_t k = 0; k < words; ++k) plan.cutoff_cuts[at+k] = mask[k];
    }
  }
  return true;
}

bool build_certification_structure(topology_bound_input input, const certification_plan& plan,
                                   const buffer<topology_projected_block>& seed,
                                   memory_budget& memory, topology_bound_meter& work,
                                   topology_certify_combined& state, error& err) noexcept {
  topology_structure_proposals proposals{};
  proposals.blocks = seed.data();
  proposals.block_count = seed.size();
  proposals.ranks = plan.ranks.data();
  proposals.rank_count = plan.ranks.size();
  proposals.clauses = plan.clauses.data();
  proposals.clause_count = plan.clauses.size();
  proposals.cut_words = plan.cuts.data();
  proposals.cut_count = plan.cuts.size() / (input.leaves / 64 + 1);
  proposals.floor_goals = plan.floors.data();
  proposals.floor_count = plan.floors.size();
  proposals.automatic = !plan.version || plan.discover;
  if (input.leaves > 4096) {
    proposals.pair_limit = 2048;
    proposals.split_limit = 24;
    proposals.network_limit = 3;
  }
  bool limited{};
  if (!search_before_receipt(work, err, limited, [&] {
        return build_topology_structure(input, proposals, memory, work, state.structure, err);
      })) return false;
  const auto& bank = state.structure;
  if (!bank.available) return finish_receipt(limited, work);
  if (!receipt_work(1, bank.blocks.size(), 1 + topology_projected_block::capacity, work, err) ||
      !receipt_work(bank.ranks.size(), bank.clauses.size(), 1, work, err) ||
      !work.take(bank.cuts.size())) return false;
  state.structure_sealed = true;
  return finish_receipt(limited, work);
}

bool solve_certification_surplus(memory_budget& memory, topology_bound_meter& work,
                                 topology_certify_combined& state, error& err) noexcept {
  using namespace topology_certify_detail;
  const auto& bank = state.structure;
  buffer<uint64_t> floors{memory, true};
  buffer<topology_surplus_rank> ranks{memory, true};
  buffer<topology_surplus_clause> clauses{memory, true};
  if (!work.take(bank.blocks.size()) || !work.take(bank.ranks.size()) || !work.take(bank.clauses.size()) ||
      !floors.resize(bank.blocks.size(), err) || !ranks.resize(bank.ranks.size(), err) ||
      !clauses.resize(bank.clauses.size(), err)) return false;
  for (size_t i = 0; i < floors.size(); ++i) floors[i] = bank.blocks[i].lower;
  for (size_t i = 0; i < ranks.size(); ++i) {
    const auto& row = bank.ranks[i];
    ranks[i] = {row.left, row.right, row.rank};
  }
  for (size_t i = 0; i < clauses.size(); ++i) {
    const auto& row = bank.clauses[i];
    clauses[i] = {row.left, row.left_debit, row.right, row.right_debit};
  }
  const topology_surplus_input input{floors.data(), floors.size(), ranks.data(), ranks.size(),
                                     clauses.data(), clauses.size()};
  topology_surplus_limits limits{};
  bool limited{};
  if (!search_before_receipt(work, err, limited, [&] {
        return solve_topology_surplus(input, limits, memory, work, state.surplus, err);
      })) return false;
  if (!state.surplus.report.available) return finish_receipt(limited, work);
  if (!receipt_work(state.surplus.allocation.size(), state.surplus.ranges.size(), 1, work, err) ||
      !work.take(state.surplus.binding_values.size())) return false;
  state.surplus_sealed = true;
  if (limited) return finish_receipt(limited, work);
  if (state.surplus.report.exact && floors.size() <= 512) {
    topology_surplus_result bindings{memory};
    auto guided = input;
    guided.allocation_hint = state.surplus.allocation.data();
    limits.bindings = true;
    if (!solve_topology_surplus(guided, limits, memory, work, bindings, err)) return false;
    if (bindings.report.bindings_complete) {
      if (!receipt_work(bindings.ranges.size(), bindings.binding_values.size(), 1, work, err)) return false;
      state.surplus = static_cast<topology_surplus_result&&>(bindings);
    }
  }
  return true;
}

bool build_certification_weights(topology_bound_input input, const certification_plan& plan,
                                 memory_budget& memory, topology_bound_meter& work,
                                 topology_certify_combined& state, error& err) noexcept {
  auto& bank = state.weighted.bank;
  const auto& structure = state.structure;
  if (!plan.weighted_proof.terms.empty()) {
    if (!replay_topology_weighted_plan(input, structure, plan.weighted_proof, memory, work, state.weighted,
                                       state.weighted_report, err)) return false;
    if (!receipt_work(state.weighted.selected.size(), bank.rows.size(), 1, work, err) ||
        !work.take(bank.coordinates.size()) || !work.take(bank.marker_sites.size()) ||
        !work.take(bank.component_blocks.size()) || !work.take(state.weighted.dual_prices.size()) ||
        !work.take(state.weighted.parity_picks.size()) || !work.take(state.weighted.parity_equations.size())) return false;
    state.weighted_sealed = state.weighted_report.available;
    return true;
  }
  if (!initialize_topology_weighted(input, bank, memory, work, err)) return false;
  buffer<topology_projected_block> blocks{memory, true};
  for (size_t i = 0; i < structure.blocks.size(); ++i) {
    const auto& row = structure.blocks[i];
    if (!append_topology_weighted_block(bank, row.block.sites, row.block.count, row.lower,
                                        topology_weight_kind::intrinsic, i, work, err)) return false;
    if (!work.take() || !blocks.push(row.block, err)) return false;
  }
  for (const auto& rank : structure.ranks) {
    const auto& left = structure.blocks[rank.left];
    const auto& right = structure.blocks[rank.right];
    if (!append_topology_weighted_rank(bank, left.block, left.lower, right.block, right.lower,
                                      rank.rank, rank.left, rank.right, work, err)) return false;
  }
  for (size_t i = 0; i < structure.clauses.size(); ++i) {
    const auto& clause = structure.clauses[i];
    const auto& left = structure.blocks[clause.left];
    const auto* right = clause.right_debit ? &structure.blocks[clause.right] : nullptr;
    if (!append_topology_weighted_threshold(bank, left.block, left.lower, clause.left_debit,
                                            right ? &right->block : nullptr, right ? right->lower : 0,
                                            clause.right_debit, clause.left, clause.right, work, err, i)) return false;
  }
  for (const auto& group : plan.weight_groups) {
    if (group.anchor == SIZE_MAX) {
      if (!price_topology_weighted_projection(input, group.block.sites, group.block.count,
                                              bank, memory, work, err)) return false;
    } else {
      if (group.anchor >= structure.blocks.size())
        return fail(err, errc::malformed, group.anchor, "weighted marker anchor leaves the original partition");
      const auto& anchor = structure.blocks[group.anchor];
      if (!price_topology_weighted_markers(input, anchor.block, anchor.lower, group.block.sites,
                                           group.block.count, group.anchor, bank, memory, work, err)) return false;
    }
  }
  bool limited{};
  if (!search_before_receipt(work, err, limited, [&] {
        if (!select_topology_weighted(state.weighted, state.weighted_report, memory, work, err)) return false;
        if (plan.version && !plan.discover) return true;
        return extend_topology_weighted(input, blocks.data(), blocks.size(), state.weighted, state.weighted_report,
                                        memory, work, err) &&
               extend_topology_weighted_components(structure, bank, memory, work, state.weighted_report, err) &&
               select_topology_weighted(state.weighted, state.weighted_report, memory, work, err) &&
               polish_topology_weighted(state.weighted, state.weighted_report, memory, work, err) &&
               strengthen_topology_weighted_parity(state.weighted, state.weighted_report, memory, work, err);
      })) return false;
  if (!state.weighted_report.available || bank.rows.empty()) return finish_receipt(limited, work);
  if (!receipt_work(state.weighted.selected.size(), bank.rows.size(), 1, work, err) ||
      !work.take(bank.coordinates.size()) || !work.take(bank.marker_sites.size()) ||
      !work.take(bank.component_blocks.size()) || !work.take(state.weighted.dual_prices.size()) ||
      !work.take(state.weighted.parity_picks.size()) || !work.take(state.weighted.parity_equations.size())) return false;
  state.weighted_sealed = true;
  return finish_receipt(limited, work);
}

namespace {

bool prepare_cutoff_request(const certification_plan& plan, const topology_certify_combined& state,
                            topology_certify_detail::topology_reprice_input& request,
                            buffer<topology_certify_detail::topology_reprice_block>& blocks,
                            topology_bound_meter& work, error& err) noexcept {
  using namespace topology_certify_detail;
  if (state.structure_sealed) {
    const auto& source = state.structure.blocks;
    if (!work.take(source.size()) || !blocks.resize(source.size(), err)) return false;
    for (size_t i = 0; i < blocks.size(); ++i)
      blocks[i] = {source[i].block, source[i].lower};
  }
  request.blocks = blocks.data();
  request.block_count = blocks.size();
  request.candidate_sites = plan.cutoff_sites.data();
  request.candidate_count = plan.cutoff_sites.size();
  request.candidate_masks = plan.cutoff_cuts.data();
  request.mask_count = plan.cutoff_cuts.size() / (request.original.leaves / 64 + 1);
  request.prefer_selected_cuts = !plan.version || plan.discover;
  if (state.structure_sealed) request.structure = &state.structure;
  const auto& surplus = state.surplus;
  if (request.prefer_selected_cuts && request.structure && state.surplus_sealed &&
      surplus.report.bindings_complete && surplus.report.lower == request.cutoff &&
      surplus.ranges.size() == request.block_count)
    request.binding_ranges = surplus.ranges.data();
  if (state.weighted_sealed) {
    request.bank = &state.weighted.bank;
    request.selection = state.weighted.selected.data();
    request.selection_count = state.weighted.selected.size();
  }
  return true;
}

} // namespace

bool price_certification_cutoff(topology_bound_input input, const certification_plan& plan, uint64_t target,
                                memory_budget& memory, topology_bound_meter& work,
                                topology_certify_combined& state, error& err) noexcept {
  using namespace topology_certify_detail;
  topology_reprice_result result{memory};
  topology_reprice_input request{input, target};
  buffer<topology_reprice_block> blocks{memory, true};
  if (!prepare_cutoff_request(plan, state, request, blocks, work, err)) return false;
  buffer<topology_reprice_network_hint> network_hints{memory, true};
  if (request.prefer_selected_cuts && state.cutoffs.size()) {
    const auto& prior = state.cutoffs[state.cutoffs.size() - 1];
    if (prior.excluded && prior.cutoff < target && prior.lower == target) {
      if (!work.take(prior.catalogues.size()) || !network_hints.reserve(prior.catalogues.size(), err)) return false;
      for (const auto& owner : prior.catalogues) {
        const bool weighted = owner.weighted_row != SIZE_MAX;
        if (!network_hints.push({weighted ? owner.weighted_row : owner.block, weighted}, err)) return false;
      }
      request.network_hints = network_hints.data();
      request.network_hint_count = network_hints.size();
    }
  }
  topology_reprice_limits limits{};
  limits.automatic_search = !plan.version || plan.discover;
  if (limits.automatic_search) {
    limits.rounds = 6;
    limits.pairs = 3000;
  }
  if (input.leaves > 4096) {
    limits.pairs = 96;
    limits.cuts = 64;
  }
  bool limited{};
  if (!search_before_receipt(work, err, limited, [&] {
        return prove_topology_reprice(request, limits, memory, work, result, err);
      })) return false;
  if (!result.words) return finish_receipt(limited, work);
  if (!receipt_work(result.cuts.size(), result.cases.size(), 1, work, err) ||
      !work.take(result.catalogues.size())) return false;
  if (!append_cutoff(state, static_cast<topology_reprice_result&&>(result), memory, work, err)) return false;
  return finish_receipt(limited, work);
}

bool continue_certification_cutoff(topology_bound_input input, const certification_plan& plan, size_t attempt,
                                   uint64_t checked_lower, memory_budget& memory, topology_bound_meter& work,
                                   topology_certify_combined& state, error& err) noexcept {
  using namespace topology_certify_detail;
  if (attempt >= state.cutoffs.size() || input.leaves > 512) return true;
  const auto& cutoff = state.cutoffs[attempt];
  topology_reprice_input request{input, cutoff.cutoff};
  buffer<topology_reprice_block> blocks{memory, true};
  if (!prepare_cutoff_request(plan, state, request, blocks, work, err)) return false;
  topology_cutoff_continuation record{};
  record.ordinal = attempt;
  const auto* previous = attempt ? &state.cutoffs[attempt - 1] : nullptr;
  bool limited{};
  if (!search_before_receipt(work, err, limited, [&] {
        return prove_topology_cutoff_continuation(request, cutoff, previous, checked_lower,
                                                  memory, work, record, err);
      })) return false;
  if (record.method != topology_continuation_method::none &&
      (!work.take(10) || !state.continuations.push(record, err))) return false;
  return finish_receipt(limited, work);
}

bool refine_certification_cutoff(topology_bound_input input, const topology_mixed_certificate* legacy, uint64_t target,
                                 size_t attempt, memory_budget& memory, topology_bound_meter& work,
                                 topology_certify_combined& state, error& err) noexcept {
  using namespace topology_certify_detail;
  topology_refinement_scope scope{};
  buffer<uint64_t> masks{memory, true};
  if (legacy) {
    buffer<uint64_t> sites{memory, true};
    for (const auto& row : legacy->splits) {
      if (row.target != target)
        return fail(err, errc::invalid_graph, row.site, "refinement split has a different proof cutoff");
      if (!work.take() || !sites.push(row.site, err)) return false;
    }
    if (!topology_refinement_site_masks(input, sites.data(), sites.size(), memory, work, masks, err)) return false;
    scope = {masks.data(), sites.size(), nullptr, 0, size_t(input.leaves / 64 + 1)};
  } else {
    if (attempt >= state.cutoffs.size()) return true;
    const auto& price = state.cutoffs[attempt];
    scope = {price.required.data(), price.required.size() / price.words,
             price.forbidden.data(), price.forbidden.size() / price.words, price.words};
  }
  bool limited{};
  const bool finished = search_before_receipt(work, err, limited, [&] {
        return prove_topology_refinements(input, scope, target, memory, work, state.refinement, err);
      });
  if (!finished && !(state.refinement.chart && err.code == errc::resource_limit)) return false;
  if (!work.take()) return false;
  state.refinement_target = target;
  state.refinement_legacy = legacy != nullptr;
  state.refinement_attempt = legacy ? 0 : attempt;
  state.refinement_sealed = true;
  return finished && finish_receipt(limited, work);
}

} // namespace matsen::larch3
