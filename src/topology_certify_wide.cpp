#include "topology_certify_wide.hpp"
#include "topology_certify_verify.hpp"
#include "topology_certify_frozen.hpp"
#include "topology_certify_active.hpp"
#include "topology_certify_archive.hpp"
#include "topology_certify_branch.hpp"
#include "topology_certify_branch_bank.hpp"
#include "topology_certify_bank_pin.hpp"
#include "topology_certify_transfer.hpp"
#include "topology_certify_compose.hpp"
#include "topology_certify_guards.hpp"
#include "topology_certify_complement_search.hpp"
#include "topology_certify_discovery_state.hpp"
#include "topology_certify_restore.hpp"
#include "topology_certify_recover.hpp"
#include "topology_certify_projection_search.hpp"
#include "topology_certify_growth.hpp"
#include "topology_certify_bridge.hpp"
#include "topology_certify_diversity.hpp"
#include "topology_certify_conflicts.hpp"
#include "topology_certify_counter.hpp"
#include "topology_certify_hybrid_dp.hpp"
#include "topology_certify_repack.hpp"
#include "topology_certify_restart.hpp"
#include "topology_certify_retention.hpp"
#include "topology_certify_round.hpp"
#include "topology_certify_shape_search.hpp"
#include "topology_certify_spread.hpp"
#include "topology_certify_target.hpp"
#include "topology_certify_tighten.hpp"
#include "topology_certify_wedge.hpp"
#include "topology_certify_wide_cuts.hpp"
#include "topology_certify_wide_write.hpp"

namespace matsen::larch3::topology_receipt_detail {

bool extend_depth(topology_bound_input input, const topology_structure_bank& structure,
                  const topology_weighted_bank& weights, const hybrid_bank& bank,
                  wide_recipe& rows, const buffer<double>& prices, uint64_t pass,
                  uint8_t sweeps, depth_menu policy, portfolio_search& search, portfolio_report& stats,
                  topology_bound_meter& work, error& err, wide_recipe* deferred) noexcept {
  if ((sweeps != 1 && sweeps != 2 && sweeps != 4) || pass > UINT64_MAX - sweeps ||
      deferred == &rows ||
      prices.size() != bank.columns || rows.primitives.size() > bank.rows.size() ||
      bank.rows.size() - rows.primitives.size() != rows.cuts.size())
    return fail(err, errc::invalid_graph, sweeps, "invalid incidence batch");
  auto& memory = search.memory;
  if (deferred) *deferred = wide_recipe{memory};
  const auto first = rows.primitives.size(), start = rows.labels.size();
  wide_recipe menu{memory};
  buffer<double> empty{memory, true};
  for (uint8_t i = 0; i < sweeps; ++i) {
    wide_recipe batch{memory};
    if (!search.generate(input, structure, bank, rows, prices, empty, pass + i, {16,12000,1500},
                         batch, stats, work, err, true, nullptr, false, false, false, true) ||
        !extend_portfolio(menu, batch, memory, work, err)) return false;
  }
  // Deduplicate against the checked opening before applying the quota.
  if (!extend_portfolio(rows, menu, memory, work, err)) return false;
  const auto total = rows.primitives.size(), delta = total - first;
  ++stats.depth_batches;
  stats.depth_empty += !delta;
  stats.depth_pool += delta;
  if (policy != depth_menu::all && delta > 64) {
    const auto began = work.used;
    buffer<uint8_t> keep{memory, true};
    if (policy == depth_menu::direct) {
      // Reconstruct columns from block/tip labels. Tip rank is distinct
      // from genotype ordinal. Only the selected rows enter the live LP.
      hybrid_bank fresh{memory};
      if (!build_hybrid_rows(input, structure, weights, rows.primitives.data() + first, delta,
                             rows.labels.data(), rows.labels.size(), memory, work, fresh, err) ||
          !direct_incidence(bank, prices, fresh, keep, memory, work, err)) return false;
    }
    if (!work.take(delta) || !work.take(rows.labels.size() - start) ||
        !work.take(rows.selection.size())) return false;
    size_t dst = first, at = start;
    for (size_t i = 0; i < delta; ++i) {
      auto p = rows.primitives[first + i];
      const auto from = p.first;
      if (policy == depth_menu::first ? i >= 64 : !keep[i]) {
        if (deferred) {
          p.first = deferred->labels.size();
          if (!work.take() || !work.take(p.count) || !deferred->primitives.push(p, err)) return false;
          for (size_t j = 0; j < p.count; ++j)
            if (!deferred->labels.push(rows.labels[from + j], err)) return false;
        }
        continue;
      }
      p.first = at;
      for (size_t j = 0; j < p.count; ++j) rows.labels[at++] = rows.labels[from + j];
      rows.primitives[dst++] = p;
    }
    if (dst != first + 64) return fail(err, errc::invalid_graph, dst, "short incidence nomination");
    if (!rows.primitives.resize(dst, err) || !rows.labels.resize(at, err)) return false;
    for (auto& k : rows.selection)
      if (k.row >= total) k.row -= total - dst;
    stats.depth_nomination_work += work.used - began;
  }
  return search.admitted(rows, first, stats, work, err);
}

bool rescan_depth(topology_bound_input input, const topology_structure_bank& structure,
                  const topology_weighted_bank& weights, const hybrid_bank& bank, wide_recipe& rows,
                  const buffer<double>& prices, wide_recipe& deferred, portfolio_search& search,
                  portfolio_report& stats, topology_bound_meter& work, error& err) noexcept {
  const auto first = rows.primitives.size(), count = deferred.primitives.size();
  if (&deferred == &rows || prices.size() != bank.columns || first > bank.rows.size() ||
      bank.rows.size() - first != rows.cuts.size())
    return fail(err, errc::invalid_graph, count, "invalid incidence rescan");
  if (!count) return true;
  auto& memory = search.memory;
  hybrid_bank fresh{memory};
  buffer<uint8_t> keep{memory, true};
  if (!build_hybrid_rows(input, structure, weights, deferred.primitives.data(), count,
                         deferred.labels.data(), deferred.labels.size(), memory, work, fresh, err) ||
      !direct_incidence(bank, prices, fresh, keep, memory, work, err, true) ||
      !work.take(count)) return false;
  // Label spans need not be compact. extend_portfolio copies each
  // retained span and shifts cut payments just once.
  size_t used{};
  for (size_t i = 0; i < count; ++i)
    if (keep[i]) deferred.primitives[used++] = deferred.primitives[i];
  if (!deferred.primitives.resize(used, err) ||
      !extend_portfolio(rows, deferred, memory, work, err)) return false;
  deferred = wide_recipe{memory};
  if (rows.primitives.size() - first != used)
    return fail(err, errc::invalid_graph, used, "duplicate deferred admission");
  return !used || search.admitted(rows, first, stats, work, err);
}

bool extend_checked_primitives(topology_bound_input input, const topology_structure_bank& structure,
                               const topology_weighted_bank& weights, const wide_recipe& rows, size_t built,
                               memory_budget& memory, topology_bound_meter& work, hybrid_bank& bank,
                               error& err, buffer<uint64_t>* upgrades, buffer<uint64_t>* potential) noexcept {
  const auto n = rows.primitives.size();
  if (built > n || built > bank.rows.size() || n > SIZE_MAX - rows.cuts.size())
    return fail(err, errc::overflow, built, "invalid incremental bank extent");
  const auto cuts = bank.rows.size() - built;
  if (cuts > rows.cuts.size()) return fail(err, errc::invalid_graph, cuts, "lost widening cut");
  if (n != built) {
    hybrid_bank fresh{memory};
    if (!build_hybrid_rows(input, structure, weights, rows.primitives.data() + built, n - built,
                           rows.labels.data(), rows.labels.size(), memory, work, fresh, err,
                           upgrades, potential,
                           rows.primitives.data(), built))
      return false;
    if (!built)
      bank = static_cast<hybrid_bank&&>(fresh);
    else {
      const auto first = bank.coefficients.size();
      if (bank.sites != fresh.sites || bank.columns != fresh.columns || bank.base != fresh.base ||
          fresh.coefficients.size() > SIZE_MAX - first)
        return fail(err, errc::invalid_graph, built, "widening column layout changed");
      if (!work.take(n + cuts) || !bank.rows.resize(n + cuts, err)) return false;
      for (size_t i = cuts; i; --i) bank.rows[n + i - 1] = bank.rows[built + i - 1];
      for (size_t i = 0; i < fresh.rows.size(); ++i) {
        auto& r = bank.rows[built + i];
        r = fresh.rows[i];
        r.first += first;
      }
      if (!work.take(fresh.coefficients.size())) return false;
      for (const auto& cell : fresh.coefficients)
        if (!bank.coefficients.push(cell, err)) return false;
    }
  }
  return true;
}

namespace {

// Primitives are append-only. Every insertion moves the *ordinals* of old
// cuts, but never changes any of their primitive ingredients.
bool shift(buffer<topology_weight_selection>& picks, size_t first, size_t count, topology_bound_meter& work,
           error& err) noexcept {
  if (!work.take(picks.size())) return false;
  for (auto& pick : picks) {
    if (pick.row < first) continue;
    if (count > SIZE_MAX - pick.row) return fail(err, errc::overflow, first, "cut ordinal overflows");
    pick.row += count;
  }
  return true;
}

struct search {
  topology_bound_input input;
  const topology_structure_bank& structure;
  const topology_weighted_bank& weights;
  memory_budget& memory;
  topology_bound_meter& work;
  wide_job& job;
  error& err;
  wide_recipe rows{memory};
  buffer<topology_weight_selection> best{memory, true};
  hybrid_packing objective{memory};
  spread_bank history{memory};
  counter_points points{memory};
  portfolio_search portfolio{memory};
  hybrid_carry carry{memory};
  buffer<hybrid_basis_index> binding{memory, true};
  buffer<uint8_t> keep{memory, true};
  buffer<uint64_t> upgrades{memory, true};
  buffer<uint64_t> potential{memory, true};
  buffer<uint8_t> prior_branch{memory, true};
  buffer<uint64_t> bundle_retained{memory, true};
  size_t kept_primitives{};
  uint64_t start_pass{}, stale_start{};
  bool broad{}, structural{}, prior_growth{};
  bool compact() const noexcept { return job.compact_out || (job.automatic && job.automatic->compact); }
  uint64_t lower{}, extra{};

  bool initialize(const frame& proof, const claim& old) noexcept {
    if ((old.version != 2 && old.version != 3 && old.version != 5 && old.version != 6) || !old.have_lower ||
        structure.blocks.empty() || !structure.available)
      return fail(err, errc::malformed, 0, "widen requires a verified structural v2, v3, v5 or v6 premise");
    job.best_lower = lower = old.lower;
    if (old.version >= 5 && !rows.decode(proof, memory, work, err)) return false;
    const auto previous = rows.primitives.size();
    // Start from every checked ordinary inequality. A sparse paid receipt
    // may omit bridges needed by a projection that has yet to be found.
    const size_t sizes[]{weights.rows.size(), structure.clauses.size(), structure.blocks.size()};
    for (size_t k = 0; k < 3; ++k) {
      buffer<uint8_t> present{memory, true};
      if (!work.take(sizes[k]) || !present.resize(sizes[k], err) || !work.take(previous)) return false;
      for (size_t i = 0; i < previous; ++i) {
        const auto& p = rows.primitives[i];
        if (p.kind == hybrid_kind(k)) present[p.index] = 1;
      }
      if (!work.take(sizes[k])) return false;
      for (size_t i = 0; i < sizes[k]; ++i) {
        if (present[i] || (!k && !weights.rows[i].excess.numerator)) continue;
        if (!rows.primitives.push({hybrid_kind(k), i}, err)) return false;
      }
    }
    return shift(rows.selection, previous, rows.primitives.size() - previous, work, err);
  }

  // The charged coordinates never change. Delay any amendment to an
  // imported row until the entire original BANK1 has replayed bytewise.
  bool strengthen(hybrid_bank& bank, size_t built) noexcept {
    if (!work.take(upgrades.size())) return false;
    bool changed{};
    for (size_t j = 0; j < upgrades.size(); ++j) {
      const auto debit = upgrades[j];
      if (!debit) continue;
      auto& p = rows.primitives[built + j];
      ++job.connector_scans;
      if (debit <= p.index) continue;
      job.connector_extra += debit - p.index;
      ++job.connector_raised;
      p.kind = hybrid_kind::connector;
      p.index = bank.rows[built + j].rhs = debit;
      changed = true;
    }
    // Existing cuts use only earlier primitives. Only the initial
    // checkpoint can have cuts depending on a row just upgraded.
    if (changed && !built && !reprice_cuts(bank, job.connector_cuts)) return false;
    if (job.network_probes >= job.network_limit ||
        (job.network_screen_limit && job.network_screened >= job.network_screen_limit)) return true;
    // Fractional-only rounds have no lifted point vectors. The network
    // separator still needs the site domain to price projection supports.
    if (!points.count) points.sites = points.stride = input.sites;
    const auto before = work.used, prior = job.network_raised;
    const bool ok = tighten_networks(input, bank, rows, built, potential, points, job, memory, work, err) &&
                    (built || prior == job.network_raised || reprice_cuts(bank, job.network_cuts));
    job.network_work += work.used - before;
    return ok;
  }

  bool reprice_cuts(hybrid_bank& bank, uint64_t& changed) noexcept {
    for (size_t i = 0; i < rows.cuts.size(); ++i) {
      const auto& cut = rows.cuts[i];
      if (!work.take(cut.count + 1)) return false;
      __uint128_t sum{};
      for (size_t j = 0; j < cut.count; ++j) {
        const auto term = rows.inputs[cut.first + j];
        if (term.row >= rows.primitives.size() ||
            __builtin_add_overflow(sum, __uint128_t(term.multiplier) * bank.rows[term.row].rhs, &sum))
          return fail(err, errc::overflow, i, "connector cut sum overflow");
      }
      const auto rhs = sum / cut.divisor + __uint128_t(sum % cut.divisor != 0);
      if (rhs > UINT64_MAX) return fail(err, errc::overflow, i, "connector cut debit overflow");
      auto& prior = bank.rows[rows.primitives.size() + i].rhs;
      if (prior != rhs) ++changed;
      prior = uint64_t(rhs);
    }
    return true;
  }

  // The graph and both premise banks are immutable for this search. Only
  // materialize the new slice. A cut retains its old coefficient span and
  // references only primitives already present when it was first checked.
  // This cache never crosses receipts and the verifier never consults it.
  bool extend_bank(hybrid_bank& bank, size_t built) noexcept {
    const auto n = rows.primitives.size();
    if (!extend_checked_primitives(input, structure, weights, rows, built, memory, work, bank, err,
                                   job.connectors ? &upgrades : nullptr,
                                   job.network_probes < job.network_limit ? &potential : nullptr))
      return false;
    const auto cuts = bank.rows.size() - n;
    if (built && n != built && job.connectors && !strengthen(bank, built)) return false;
    for (size_t i = cuts; i < rows.cuts.size(); ++i) {
      const auto& cut = rows.cuts[i];
      if (!work.take() ||
          !append_hybrid_cut(bank, rows.inputs.data() + cut.first, cut.count, cut.divisor, memory, work, err))
        return false;
    }
    return true;
  }

  // Include zero-mass ingredients when their parent cut is paid.
  bool seeds(buffer<hybrid_primitive>& out) noexcept {
    const auto n = rows.primitives.size();
    buffer<uint8_t> paid{memory, true};
    if (!work.take(n) || !paid.resize(n, err)) return false;
    for (const auto& pick : rows.selection) {
      if (!work.take()) return false;
      if (pick.row < n)
        paid[pick.row] = 1;
      else {
        const auto& cut = rows.cuts[pick.row - n];
        if (!work.take(cut.count)) return false;
        for (size_t j = 0; j < cut.count; ++j) paid[rows.inputs[cut.first + j].row] = 1;
      }
    }
    if (!work.take(n)) return false;
    for (size_t i = 0; i < n; ++i)
      if (paid[i] && rows.primitives[i].kind == hybrid_kind::incidence && !out.push(rows.primitives[i], err))
        return false;
    return true;
  }

  // Emitted labels are in projection order. Use the hash only as an
  // accelerator and compare the entire ordered label list on a hit.
  bool merge(const buffer<hybrid_primitive>& proposals, const buffer<hybrid_label>& terms,
             hybrid_kind kind, uint64_t& added, bool equivalent = false) noexcept {
    if (proposals.empty()) return true;
    const auto n = rows.primitives.size();
    if (n > SIZE_MAX / 2 || proposals.size() > SIZE_MAX / 2 - n)
      return fail(err, errc::overflow, n, "widening index overflows");
    buffer<size_t> seen{memory, true};
    const size_t cap = 2 * (n + proposals.size());
    if (!work.take(cap) || !seen.resize(cap, err)) return false;
    for (size_t i = 0; i < cap / 2; ++i) {
      if (!work.take()) return false;
      auto p = i < n ? rows.primitives[i] : proposals[i - n];
      const bool all_tips = (job.connectors || equivalent) && kind == hybrid_kind::diversity;
      if (all_tips ? !is_projection(p.kind) : p.kind != kind) continue;
      const auto& source = i < n ? rows.labels : terms;
      if (!p.count || p.first > source.size() || p.count > source.size() - p.first)
        return fail(err, errc::invalid_graph, i, "invalid widening proposal extent");
      const auto* labels = source.data() + p.first;
      // A connector row may dominate the same tuple projection.
      uint64_t hash = all_tips ? 0 : p.index;
      if (!work.take(p.count)) return false;
      for (size_t j = 0; j < p.count; ++j)
        hash = ((hash * 1000003 + labels[j].block) * 1000033) ^ labels[j].tip;
      size_t k = hash % cap;
      while (seen[k]) {
        if (!work.take()) return false;
        const auto& other = rows.primitives[seen[k] - 1];
        if ((p.index == other.index || (all_tips && p.index < other.index)) && p.count == other.count) {
          size_t j = 0;
          while (j < p.count) {
            if (!work.take()) return false;
            const auto v = rows.labels[other.first + j];
            if (labels[j].block != v.block || labels[j].tip != v.tip) break;
            ++j;
          }
          if (j == p.count) break;
        }
        k = (k + 1) % cap;
      }
      if (seen[k]) {
        if (i >= n) ++job.duplicates;
        continue;
      }
      if (i < n) {
        seen[k] = i + 1;
        continue;
      }
      p.first = rows.labels.size();
      if (!work.take(p.count)) return false;
      for (size_t j = 0; j < p.count; ++j)
        if (!rows.labels.push(labels[j], err)) return false;
      if (!rows.primitives.push(p, err)) return false;
      seen[k] = rows.primitives.size();
    }
    const auto delta = rows.primitives.size() - n;
    added += delta;
    return shift(rows.selection, n, delta, work, err) && shift(best, n, delta, work, err);
  }

  bool shapes(const hybrid_repack& opt, uint64_t pass, const double* prices,
              bool response = false) noexcept {
    // Enumerating every common tree grows from 15 to 10,395 possibilities.
    // Give each size a separate allowance so larger panels cannot crowd out
    // cheap quartet witnesses. All discovery and replay share the outer meter.
    constexpr uint64_t limits[]{512, 256, 48, 6};
    constexpr uint64_t adaptive[]{256, 192, 96, 48};
    buffer<unsigned> debits{memory, true};
    const bool observe = job.conflicts && !response;
    for (size_t n = 4; n <= 7 && n <= input.leaves; ++n) {
      if (job.tips && n != job.tips) continue;
      auto cap = job.tips ? job.panels : (job.conflicts ? adaptive : limits)[n - 4];
      if (job.conflicts) cap = response ? cap / 2 : cap - cap / 2;
      if (!cap) continue;
      wide_recipe batch{memory};
      shape_report report{};
      if (!discover_shapes(input, prices, input.sites, n, cap, pass, memory, work, batch, report, err,
                           opt.available ? &opt.packing : nullptr, observe ? &debits : nullptr))
        return false;
      if (observe && !history.observe(batch, debits, work, err)) return false;
      job.shape_panels += report.panels;
      job.shape_candidates += report.candidates;
      if (report.widest > job.shape_widest) job.shape_widest = report.widest;
      if (!merge(batch.primitives, batch.labels, hybrid_kind::shape, job.shape_added)) return false;
    }
    return true;
  }

  bool conflicts(const hybrid_bank& bank, const hybrid_repack& opt, uint64_t pass) noexcept {
    // All historical prices are proposals only. The first sweep nominates
    // on a spread point. The second targets a weak point of a greedy bundle.
    // Keep the entire union for joint repacking, including unvoted rows.
    if (!history.begin(input, bank, opt.dual, pass, memory, work, err)) return false;
    job.price_vectors += 2;
    job.spread_moves = history.transfers;
    if (!shapes(opt, 2 * pass + 9, history.spread()) || !history.respond(work, err)) return false;
    job.bundle_rows = history.votes;
    job.complementary = history.complementary;
    if (!shapes(opt, 2 * pass + 10, history.reply.data(), true)) return false;

    const auto n = rows.primitives.size();
    conflict_report report{};
    const auto* prices = pass % 2 ? history.spread() : history.reply.data();
    if (!discover_conflicts(input, prices, input.sites, 512, pass, memory, work, rows, report, err,
                            opt.available ? &opt.packing : nullptr)) return false;
    job.conflict_probes += report.probes;
    job.conflict_pairs += report.pairs;
    job.conflict_triangles += report.triangles;
    job.duplicates += report.duplicates;
    job.cuts += report.triangles;
    const auto delta = rows.primitives.size() - n;
    job.shape_added += delta;
    return shift(rows.selection, n, delta, work, err) && shift(best, n, delta, work, err);
  }

  bool separate(const hybrid_bank& bank, const hybrid_repack& opt, uint64_t pass) noexcept {
    const auto* prices = opt.dual.data();
    wide_cuts rounding{memory};
    // The fitted bank still has its original cut suffix. Complements and
    // network probes may already have appended primitives to the recipe.
    // Only the prefix at fit time is eligible as a rounding operand.
    if (!propose_wide_cuts(bank, job.primitives, prices, opt.dual.size(), pass, memory, work,
                           rounding, err))
      return false;
    for (const auto& cut : rounding.cuts) {
      if (!work.take(cut.count + 1) || !rows.cuts.push({rows.inputs.size(), cut.count, cut.divisor}, err))
        return false;
      for (size_t i = 0; i < cut.count; ++i)
        if (!rows.inputs.push(rounding.terms[cut.first + i], err)) return false;
      ++job.cuts;
    }
    buffer<hybrid_primitive> active{memory, true};
    widen_batch batch{memory};
    if (!seeds(active) ||
        !discover_widen(input, structure, prices, opt.dual.size(), active.data(), active.size(),
                        rows.labels.data(), rows.labels.size(), job.limits, memory, work, batch, err))
      return false;
    job.groups += batch.groups;
    if (batch.widest > job.widest) job.widest = batch.widest;
    job.seeds += batch.seeds;
    job.pairs += batch.pairs;
    job.extensions += batch.extensions;
    job.glues += batch.glues;
    job.doubles += batch.doubles;
    job.circuits += batch.circuits;
    job.duplicates += batch.duplicates;
    job.truncated += batch.truncated;
    if (!merge(batch.rows, batch.labels, hybrid_kind::incidence, job.added)) return false;
    if (job.point_path || (job.automatic && points.count)) {
      const auto n = rows.primitives.size();
      if (!separate_counter(input, bank, job.primitives, opt, points, rows, job, pass, memory, work, err))
        return false;
      const auto delta = rows.primitives.size() - n;
      return shift(rows.selection, n, delta, work, err) && shift(best, n, delta, work, err);
    }
    if (job.conflicts) return conflicts(bank, opt, pass);
    return !job.shapes || shapes(opt, pass, prices);
  }

  bool consider(const hybrid_bank& bank, const hybrid_packing& packing) noexcept {
    unsigned prime{};
    uint64_t bonus{};
    const unsigned primes[]{2, 3, 5};
    for (const auto p : primes) {
      hybrid_dp_report dp{};
      ++job.dp_attempts;
      if (!prove_hybrid_dp(bank, {rows.selection.data(), rows.selection.size()}, packing, p, 4096, memory,
                           work, dp, err))
        return false;
      uint64_t amount{};
      if (dp.complete) {
        ++job.dp_complete;
        amount = dp.extra;
      } else if (p == 2 && job.residue_threshold) {
        ++job.threshold_checks;
        if (!hybrid_parity_threshold(bank, {rows.selection.data(), rows.selection.size()}, packing,
                                     memory, work, amount, err)) return false;
        if (amount) ++job.threshold_hits;
      }
      if (amount > bonus) {
        prime = p;
        bonus = amount;
      }
    }
    uint64_t total{};
    if (!checked_add(packing.numerator, bonus, total))
      return fail(err, errc::overflow, 0, "widened packing overflows");
    const auto floor = total / packing.denominator + uint64_t(total % packing.denominator != 0);
    job.pack_n = packing.numerator;
    job.pack_d = packing.denominator;
    job.pack_extra = bonus;
    job.pack_prime = prime;
    // Compare exact integral endpoints first. Prefer the latest equally
    // strong packing for restarting separation on the next invocation.
    if (floor < lower) return true;
    job.best_lower = lower = floor;
    job.prime = prime;
    extra = bonus;
    objective.numerator = packing.numerator;
    objective.denominator = packing.denominator;
    objective.lower = floor;
    best.clear();
    if (!work.take(rows.selection.size())) return false;
    for (const auto& pick : rows.selection)
      if (!best.push(pick, err)) return false;
    return true;
  }

  // Keep the full replayable bank and its ordinals. Only the simplex
  // sees a restricted matrix. Insertions shift old cuts to the right.
  bool expand_keep() noexcept {
    const auto n = rows.primitives.size(), cuts = rows.cuts.size();
    if (kept_primitives > n || kept_primitives > keep.size() ||
        keep.size() - kept_primitives > cuts || n > SIZE_MAX - cuts)
      return fail(err, errc::invalid_graph, n, "invalid active bank growth");
    if (n + cuts == keep.size()) return true;
    const auto old_cuts = keep.size() - kept_primitives;
    if (!work.take(keep.size()) || !work.take(n + cuts) || !keep.resize(n + cuts, err)) return false;
    for (size_t i = old_cuts; i; --i) keep[n + i - 1] = keep[kept_primitives + i - 1];
    for (size_t i = kept_primitives; i < n; ++i) keep[i] = 1;
    for (size_t i = old_cuts; i < cuts; ++i) keep[n + i] = 1;
    kept_primitives = n;
    return true;
  }

  bool prepare_active() noexcept {
    return expand_keep() && protect_restart(rows, binding, keep, job, work, err);
  }

  bool fit_once(const hybrid_bank& bank, hybrid_repack& opt) noexcept {
    job.primitives = rows.primitives.size();
    const topology_weight_slate_view warm{rows.selection.data(), rows.selection.size()};
    const auto* keys = binding.empty() ? nullptr : &binding;
    const bool solved = compact()
        ? repack_active(bank, memory, work, opt, err, warm, job.pivot_limit(), job.converge, keys,
                        &carry, job.primitives, job.devex, keep, &job.compact_forced, &job.compact_work,
                        job.automatic && job.automatic->options.restore == restore_policy::basis)
        : repack_hybrid(bank, memory, work, opt, err, warm, job.pivot_limit(), nullptr, job.converge,
                        keys, job.carry ? &carry : nullptr, job.primitives, job.devex);
    job.carry_restores = carry.restores;
    job.carry_fallbacks = carry.fallbacks;
    job.carry_basics = carry.basics;
    job.carry_zero = carry.zero;
    job.carry_work = carry.work;
    if (!solved) return false;
    if (!binding.empty()) {
      job.warm_restarted = opt.restarted;
      binding.clear();
    }
    if (compact()) {
      if (!work.take(keep.size())) return false;
      job.compact_work += keep.size();
      for (auto v : keep) job.active_rows += v;
    }
    if (job.automatic) {
      auto& active = job.automatic->bank_active;
      active = bank.rows.size();
      if (compact()) {
        active = 0;
        if (!work.take(keep.size())) return false;
        for (auto v : keep) active += v;
      }
      if (!job.solves) {
        auto& report = job.automatic->details;
        report.restore_active = active;
        report.restore_restarted = opt.restarted;
      }
    }
    ++job.solves;
    job.iterations += opt.iterations;
    job.pivots += opt.pivots;
    job.converged += opt.converged;
    rows.selection = static_cast<buffer<topology_weight_selection>&&>(opt.selected);
    job.pack_n = job.pack_d = job.pack_extra = job.pack_prime = 0;
    return !opt.available || consider(bank, opt.packing);
  }

  bool recover(const hybrid_bank& bank, const hybrid_repack* fit) noexcept {
    recovery_report report{};
    if (!recover_dormant(bank, rows, points, fit, keep, fit ? job.reactivate : 0,
                         report, memory, work, err)) return false;
    job.automatic->dormant += report.dormant;
    job.automatic->exact_restored += report.exact;
    job.automatic->lp_restored += report.restored;
    job.compact_restored += report.exact + report.restored;
    return true;
  }

  bool refit_bank(const hybrid_bank& bank, hybrid_repack& opt) noexcept {
    if (!compact()) return fit_once(bank, opt);
    auto start = work.used;
    if (!prepare_active() || (job.automatic && points.full && points.viable && !recover(bank, nullptr)))
      return false;
    job.compact_work += work.used - start;
    if (!fit_once(bank, opt)) return false;
    // Price dormant rows against the actual working set before pruning it.
    // Bound the extra solves to one per batch, even on a degenerate face.
    if (job.reactivate) {
      start = work.used;
      const auto before = job.compact_restored;
      if (job.automatic) {
        if (!recover(bank, &opt)) return false;
      } else if (!restore_rows(bank, rows, points, &opt, keep, job, memory, work, err)) return false;
      job.compact_work += work.used - start;
      if (job.compact_restored != before) {
        opt = hybrid_repack{memory};
        if (!fit_once(bank, opt)) return false;
      }
    }
    start = work.used;
    if (!retain_rows(rows, carry, best, keep, job, work, err)) return false;
    job.compact_work += work.used - start;
    return true;
  }

  bool refit(const hybrid_bank& bank, hybrid_repack& opt) noexcept {
    if (!job.automatic || job.solves) return refit_bank(bank, opt);
    const auto start = work.used;
    const auto ok = refit_bank(bank, opt);
    job.automatic->details.restore_fit_work = work.used - start;
    return ok;
  }

  bool challenger(uint64_t pass, buffer<double>& point) noexcept {
    auto live = points.viable;
    const auto offset = pass % __builtin_popcountll(live);
    for (uint64_t i = 0; i < offset; ++i) live &= live - 1;
    const auto* p = points.coordinates.data() + __builtin_ctzll(live) * points.stride;
    if (!work.take(input.sites) || !point.resize(input.sites, err)) return false;
    for (size_t s = 0; s < input.sites; ++s) point[s] = p[s];
    return true;
  }

  bool grow(const hybrid_repack& opt) noexcept {
    const auto scan = [&](const double* prices, size_t columns, uint64_t seed) noexcept {
      wide_recipe batch{memory};
      growth_report report{};
      if (!discover_growth(input, prices, columns, job.growth_scans, job.growth_width, job.growth_limit,
                           seed, memory, work, batch, report, err, broad)) return false;
      job.growth_patterns += report.patterns;
      job.growth_starts += report.starts;
      job.growth_offered += report.offered;
      return merge(batch.primitives, batch.labels, hybrid_kind::diversity, job.growth_kept);
    };
    if (!scan(opt.dual.data(), opt.dual.size(), job.growth_seed)) return false;
    if (points.full && points.viable) {
      buffer<double> point{memory, true};
      if (!challenger(job.growth_scans, point) ||
          !scan(point.data(), point.size(), job.growth_seed + job.growth_scans + 123)) return false;
    }
    ++job.growth_scans;
    return true;
  }

  bool exchange(const hybrid_repack& opt) noexcept {
    wide_recipe batch{memory};
    growth_report report{};
    const auto left = work.limit - work.used;
    const bool screen = broad && !structural && job.regrow_limit && left >= 2'000'000'000;
    const bool deep = screen && left >= 8'000'000'000;
    if (!exchange_growth(input, opt.dual.data(), opt.dual.size(), rows, job.exchange_scans,
                         job.exchange_limit, memory, work, batch, report, err, job.probe_connectors,
                         {job.regrow_limit, job.regrow_seed, job.regrow_reserve,
                          broad ? &weights : nullptr, broad && job.regrow_limit != 0,
                          deep ? 1024u : screen ? 384u : 0u, deep ? 24u : screen ? 12u : 0u,
                          deep ? 36'000'000u : screen ? 12'000'000u : 0u}))
      return false;
    if (job.automatic) {
      job.automatic->recovered += report.recovered;
      job.automatic->components += report.component_checks;
      job.automatic->component_offers += report.component_offered;
      job.automatic->regrown_checked += report.network_checked;
      job.automatic->regrown_probed += report.network_probed;
      job.automatic->regrown_offered += report.network_offered;
      job.network_work += report.network_work;
    }
    job.connector_probes += report.connector_probes;
    job.regrow_checks += report.regrow_checks;
    job.regrow_offered += report.regrow_offered;
    job.regrow_starts += report.regrow_starts;
    ++job.exchange_scans;
    job.exchange_starts += report.starts;
    job.exchange_patterns += report.patterns;
    job.exchange_offered += report.offered;
    return merge(batch.primitives, batch.labels, hybrid_kind::diversity, job.exchange_kept);
  }

  bool bridge(const hybrid_repack& opt) noexcept {
    buffer<double> point{memory, true};
    const auto* prices = opt.dual.data();
    auto columns = opt.dual.size();
    // Alternate between an exact surviving point and the fractional
    // cover. A discarded or stale point is never reused as a target.
    if (points.full && points.viable && !(job.separated_scans % 2)) {
      if (!challenger(job.separated_scans / 2, point)) return false;
      prices = point.data();
      columns = point.size();
    }
    wide_recipe batch{memory};
    bridge_report report{};
    if (!discover_bridge(input, prices, columns, job.separate_projections, job.separated_scans,
                         memory, work, batch, report, err)) return false;
    ++job.separated_scans;
    job.separated_pairs += report.pairs;
    job.separated_triples += report.triples;
    job.separated_weighted += report.weighted;
    job.separated_four += report.four;
    return merge(batch.primitives, batch.labels, hybrid_kind::shape, job.separated_kept);
  }

  bool refine(hybrid_bank& bank, hybrid_repack& opt, const claim& old) noexcept {
    // Record the initial face even when the incumbent already closes
    // the interval. Reprice the accepted subset before fresh discovery.
    if (job.archive_path) {
      const auto n = rows.primitives.size();
      {
        wide_recipe batch{memory};
        const auto start = work.used;
        const bool ok = separate_archive(input, points, opt, bank, batch, job, memory, work, err) &&
                        merge(batch.primitives, batch.labels, hybrid_kind::diversity, job.archive_kept);
        job.archive_work += work.used - start;
        if (!ok) return false;
      }
      if (n != rows.primitives.size()) {
        if (!extend_bank(bank, n) || !points.filter(bank, job, false, work, err)) return false;
        opt = hybrid_repack{memory};
        if (!refit(bank, opt)) return false;
      }
    }
    while ((job.mod_attempts < job.mod_passes || job.parity_attempts < job.parity_passes ||
            job.separated_scans < job.separation_passes || job.growth_scans < job.growth_passes ||
            job.diversity_scans < job.diversity_passes || job.exchange_scans < job.exchange_passes) &&
           !(old.have_upper && lower >= old.upper)) {
      const auto n = rows.primitives.size(), cuts = rows.cuts.size(), scans = job.separated_scans;
      // Price all families on the same fit. Append cuts first so their
      // ingredient ordinals stay fixed when the new primitives are inserted.
      if (job.mod_attempts < job.mod_passes &&
          !separate_modular(bank, rows, opt, job, memory, work, err)) return false;
      if (job.parity_attempts < job.parity_passes) {
        const auto start = work.used;
        const bool ok = separate_parity(bank, rows, opt, job, memory, work, err);
        job.parity_work += work.used - start;
        if (!ok) return false;
      }
      if (job.exchange_scans < job.exchange_passes) {
        const auto start = work.used;
        const bool ok = exchange(opt);
        job.exchange_work += work.used - start;
        if (!ok) return false;
      }
      if (scans < job.separation_passes && !bridge(opt)) return false;
      if (job.growth_scans < job.growth_passes) {
        const auto start = work.used;
        const bool ok = grow(opt);
        job.growth_work += work.used - start;
        if (!ok) return false;
      }
      if (job.diversity_scans < job.diversity_passes) {
        wide_recipe batch{memory};
        if (!discover_diversity(input, opt.dual.data(), opt.dual.size(), job.diversity_scans,
                                job.diversity_width, job.diversity_starts, memory, work, batch, err) ||
            !merge(batch.primitives, batch.labels, hybrid_kind::diversity, job.diversity_kept)) return false;
        ++job.diversity_scans;
      }
      if (n == rows.primitives.size() && cuts == rows.cuts.size()) {
        if (job.diversity_scans < job.diversity_passes || job.growth_scans < job.growth_passes)
          continue;
        // A surviving integer point can satisfy every nominated row even
        // when there is a separating plane for the fractional assignment.
        if (job.separated_scans < job.separation_passes && points.full && points.viable &&
            !(scans % 2)) continue;
        break;
      }
      if (!extend_bank(bank, n) || !points.filter(bank, job, false, work, err)) return false;
      opt = hybrid_repack{memory};
      if (!refit(bank, opt)) return false;
    }
    return true;
  }

  // Systematic rounding spreads the fractional part over several integer
  // allocations, keeping each total within one of the rounded total charge.
  // These are site-only suggestions. Even an integral price vector needs a
  // checked occurrence lift before it can count as a full-bank survivor.
  bool generate_points(const hybrid_repack& opt, uint64_t pass) noexcept {
    const auto n = input.sites;
    constexpr size_t count = 8;
    if (!n || n > SIZE_MAX / count || opt.dual.size() < n)
      return fail(err, errc::invalid_graph, n, "invalid autonomous price panel");
    points = counter_points{memory};
    if (!work.take(n * count) || !points.coordinates.resize(n * count, err)) return false;
    points.sites = points.stride = n;
    points.count = count;
    points.viable = (1ULL << count) - 1;
    for (size_t i = 0; i < count; ++i) {
      double carry_price = (double(i) + .5) / count;
      const auto shift = ((pass + i) % count) * n / count;
      for (size_t k = 0; k < n; ++k) {
        const auto j = (shift + ((pass + i) % 2 ? k : n - 1 - k)) % n;
        const auto value = opt.dual[j] + carry_price;
        if (!(value >= 0. && value < 4294967296.)) {
          // A numerical outlier disables the heuristic and nothing else.
          points.count = points.viable = 0;
          return true;
        }
        const auto rounded = uint32_t(value);
        carry_price = value - rounded;
        points.coordinates[i * n + j] = rounded;
      }
    }
    return true;
  }

  bool remember(const frame& proof, const claim& old) noexcept {
    auto& run = *job.automatic;
    if (lower <= run.saved_lower) return true;
    // Dormant-row recovery can solve twice. The second packing is the
    // next warm start, but the first can have the better modular bound.
    // Emit the exact slate that earned the saved objective.
    auto latest = static_cast<decltype(best)&&>(rows.selection);
    rows.selection = static_cast<decltype(best)&&>(best);
    const auto ok = !rows.selection.empty() &&
        write_widened({this, append}, proof, old, rows, objective, unsigned(job.prime), extra, memory, work, err);
    best = static_cast<decltype(best)&&>(rows.selection);
    rows.selection = static_cast<decltype(best)&&>(latest);
    if (!ok) return false;
    run.saved = static_cast<buffer<uint8_t>&&>(job.candidate);
    run.saved_lower = lower;
    record_early_gain();
    job.candidate = buffer<uint8_t>{memory, true};
    return true;
  }

  // The exhaustive bridge pass can be cubic. Keep that search interruptible
  // independently of the cheaper local game and all-terminal extensions.
  bool price_bounded(const hybrid_repack& opt, uint64_t pass, bool exhaustive) noexcept {
    const auto left = work.limit - work.used;
    if (left < 1'000'000) return true;
    topology_bound_meter meter{left / (exhaustive ? 6 : 12)};
    meter.cancellation = work.cancellation;
    meter.deadline_ns = work.deadline_ns;
    wide_recipe batch{memory};
    bridge_report report{};
    error local{};
    const auto cap = job.separate_projections;
    const auto* prices = opt.dual.data();
    const auto n = opt.dual.size();
    const bool ok = exhaustive
        ? discover_bridge(input, prices, n, cap, pass, memory, meter, batch, report, local, structural)
        : discover_adaptive(input, prices, n, cap, pass, memory, meter, batch, local);
    work.used += meter.used;
    if (!work.take(0)) return false;
    if (!ok) {
      if (meter.stop == topology_bound_stop::work_limit || local.code == errc::resource_limit) return true;
      err = local;
      return false;
    }
    auto& kept = exhaustive ? job.separated_kept : job.automatic->adaptive;
    return merge(batch.primitives, batch.labels, hybrid_kind::shape, kept);
  }

  // A checkpoint can suggest rows and restart a numerical fit. It cannot
  // advance a floor. Snapshot only fully rebuilt banks at pass boundaries.
  bool snapshot(const claim& old, const hybrid_bank& bank, uint64_t pass, uint64_t stale,
                bool protect_branch = false) noexcept {
    auto& run = *job.automatic;
    if (!run.next_state || !work.take(0)) return work.stop == topology_bound_stop::none;
    const auto left = work.limit - work.used;
    const auto reserved = protect_branch ? run.reserved_work : 0;
    if (left <= reserved || left - reserved < 100'000) return true;
    topology_bound_meter meter{(left - reserved) / 4};
    meter.deadline_ns = work.deadline_ns - (protect_branch ? run.reserved_ns : 0);
    meter.cancellation = work.cancellation;
    error local{};
    discovery_progress progress{pass, stale, job.growth_scans, job.exchange_scans,
                                      job.growth_kept ? job.growth_kept : uint64_t(prior_growth),
                                      job.pack_n, job.pack_d};
    if (run.options.probe != probe_policy::off) {
      features.point(points.full && points.viable);
      progress.temporal = features.memory();
    }
    const auto& branch = run.branch.checkpoint.empty() ? prior_branch : run.branch.checkpoint;
    if (save_discovery(run.next_state, old, rows, bank, carry, keep, history, points,
                       &branch, progress, memory, meter, local, weights.rows.size())) {
      run.checkpointed = true;
      run.details.log_current = !run.branch.checkpoint.empty();
      run.state_rows = bank.rows.size();
      run.rounds_saved = pass;
    }
    run.state_work += meter.used;
    work.used += meter.used;
    return work.take(0);
  }

  bool restore(const claim& old, hybrid_bank& bank) noexcept {
    auto& run = *job.automatic;
    if (!run.prior_state || run.options.restore == restore_policy::proof) return true;
    restore_budget budget{};
    if (!budget.start(run.options.restore_percent, work, run.details, err)) return false;
    auto& meter = budget.meter;
    error local{};
    discovery_state state{memory};
    // A partial restart must never copy the discarded hints into a new
    // output, even when interrupted before its first fresh snapshot.
    const auto mode = run.options.restore;
    const auto ok = load_discovery(run.prior_state, old, input, structure, weights,
                                   state, memory, meter, local,
                                   mode == restore_policy::full ? run.next_state : nullptr,
                                   false, run.options.operands) &&
                    select_restore(state, mode, run.details, memory, meter, local);
    run.state_work += meter.used;
    if (!budget.settle(work, run.details)) return false;
    if (!ok || state.progress.pass > UINT32_MAX || state.progress.growth_scans > UINT32_MAX ||
        state.progress.exchange_scans > UINT32_MAX) {
      run.skipped_state = true;
      return true;
    }
    run.restored = true;
    job.best_lower = lower = old.lower;
    run.start_pass = start_pass = state.progress.pass;
    if (state.retained) {
      run.checkpointed = true;
      run.state_rows = state.bank.rows.size();
      run.rounds_saved = start_pass;
    }
    stale_start = state.progress.stale < (run.options.portfolios ? 16u : 6u) ? state.progress.stale : 0;
    job.growth_scans = state.progress.growth_scans;
    prior_growth = state.progress.growth_kept != 0;
    job.exchange_scans = state.progress.exchange_scans;
    rows = static_cast<wide_recipe&&>(state.rows);
    bank = static_cast<hybrid_bank&&>(state.bank);
    objective = static_cast<hybrid_packing&&>(state.packing);
    binding = static_cast<buffer<hybrid_basis_index>&&>(state.binding);
    keep = static_cast<buffer<uint8_t>&&>(state.keep);
    kept_primitives = keep.empty() ? 0 : rows.primitives.size();
    history = static_cast<spread_bank&&>(state.history);
    points = static_cast<counter_points&&>(state.points);
    prior_branch = static_cast<buffer<uint8_t>&&>(state.branch);
    if (run.options.probe != probe_policy::off) {
      features.resume(state.progress.temporal);
      auto& a = run.details.activation;
      if (a.mode != activation_policy::off) {
        topology_bound_meter meter{(work.limit - work.used) / 4};
        meter.deadline_ns = work.deadline_ns;
        meter.cancellation = work.cancellation;
        tracker.seed(rows, bank, points, a, meter);
        work.used += meter.used;
        if (!work.take(0)) return false;
      }
      return sample_fit(bank, nullptr, nullptr, 0);
    }
    return true;
  }

  bool complement(const hybrid_repack& opt, uint64_t pass) noexcept {
    const auto left = work.limit - work.used;
    if ((!broad && !job.automatic->options.operands) || left < 40'000'000) return true;
    const auto n = rows.primitives.size();
    auto& run = *job.automatic;
    topology_bound_meter meter{left / (points.full && points.viable ? 4 : 12)};
    if (meter.limit > 500'000'000) meter.limit = 500'000'000;
    meter.deadline_ns = work.deadline_ns;
    meter.cancellation = work.cancellation;
    complement_report report{};
    error local{};
    const auto ok = separate_complements(input, weights, opt, points, rows, pass,
                                         points.full && points.viable ? 256 : 96, report,
                                         memory, meter, local, run.options.operands,
                                         run.options.operands ? &run.details.widths : nullptr,
                                         run.options.bundle_slots ? &bundle_retained : nullptr);
    work.used += meter.used;
    run.pair_probes += report.pairs;
    run.triple_probes += report.triples;
    if (!work.take(0)) return false;
    if (!ok) {
      if (meter.stop != topology_bound_stop::none || local.code == errc::resource_limit) return true;
      err = local;
      return false;
    }
    run.details.parents += report.parents;
    run.details.mutations += report.mutations;
    run.details.near_kept += report.near_kept;
    run.details.survivor_wedges += report.survivor_wedges;
    run.details.integer_kept += report.integer_kept;
    run.details.edited_pairs += report.edited_pairs;
    run.complements += report.cycles_kept;
    run.triples += report.triples_kept;
    run.survivors_cut += report.survivor_hits;
    const auto delta = rows.primitives.size() - n;
    return shift(rows.selection, n, delta, work, err) && shift(best, n, delta, work, err);
  }

  bool wedges(const hybrid_repack& opt, uint64_t pass) noexcept {
    const auto left = work.limit - work.used;
    if (left < 250'000'000) return true;
    topology_bound_meter meter{left / 16};
    if (meter.limit > 120'000'000) meter.limit = 120'000'000;
    meter.deadline_ns = work.deadline_ns;
    meter.cancellation = work.cancellation;
    wedge_report report{};
    wide_recipe batch{memory};
    error local{};
    const auto ok = discover_wedges(input, opt.dual.data(), opt.dual.size(), rows, weights, pass,
                                    150000, 384, memory, meter, batch, report, local);
    work.used += meter.used;
    job.automatic->wedge_checks += report.checked;
    if (!work.take(0)) return false;
    if (!ok) {
      if (meter.stop != topology_bound_stop::none || local.code == errc::resource_limit) return true;
      err = local;
      return false;
    }
    return merge(batch.primitives, batch.labels, hybrid_kind::diversity, job.automatic->wedges);
  }

  bool price_networks(const hybrid_repack& opt, uint64_t pass) noexcept {
    const auto left = work.limit - work.used;
    if (left < 500'000'000) return true;
    const auto n = rows.primitives.size();
    topology_bound_meter meter{left / 16};
    if (meter.limit > 150'000'000) meter.limit = 150'000'000;
    meter.deadline_ns = work.deadline_ns;
    meter.cancellation = work.cancellation;
    network_report report{};
    error local{};
    network_limits limits{};
    if (left > 8'000'000'000ULL) limits = {16, 192, 48, 24, 2'000'000};
    const auto ok = reprice_networks(input, weights, opt, points, rows, pass, limits, report,
                                     memory, meter, local);
    work.used += meter.used;
    job.network_work += meter.used;
    auto& run = *job.automatic;
    run.repriced += report.probes;
    run.aliases += report.aliases;
    if (!work.take(0)) return false;
    if (!ok) {
      if (meter.stop != topology_bound_stop::none || local.code == errc::resource_limit) return true;
      err = local;
      return false;
    }
    run.stronger += report.added;
    const auto delta = rows.primitives.size() - n;
    return shift(rows.selection, n, delta, work, err) && shift(best, n, delta, work, err);
  }

  bool transfer(const claim& old, const hybrid_repack& opt, wide_recipe& batch,
                transfer_session* session = nullptr, uint64_t cap = 512) noexcept {
    auto& run = *job.automatic;
    auto& audit = run.details;
    if (!run.options.donor) return true;
    topology_bound_meter local{(work.limit - work.used) / 8};
    if (local.limit > 2'000'000'000) local.limit = 2'000'000'000;
    local.cancellation = work.cancellation;
    local.deadline_ns = work.deadline_ns;
    error reason{};
    transfer_report report{};
    const auto ok = transfer_projections(input, old, run.options.donor, weights, opt, cap,
                                         memory, local, batch, report, reason, session);
    work.used += local.used;
    audit.donor_work += local.used;
    if (report.supports) audit.donor_supports = report.supports;
    audit.donor_proposed += report.proposed;
    audit.donor_violated += report.violated;
    audit.donor_cached += report.reused;
    audit.donor_status = ok ? (report.truncated ? "partial" : "priced") :
        local.stop != topology_bound_stop::none || reason.code == errc::resource_limit ? "limited" : "rejected";
    // Donors are optional. A failed parse must not lose the recipient's
    // checked proof or feed even a partial row to the packing.
    if (!ok) batch = wide_recipe{memory};
    return work.take(0);
  }

  bool guards(const hybrid_repack& opt, uint64_t pass) noexcept {
    auto& run = *job.automatic;
    const bool full = !fractional_refit && points.full && points.viable;
    // Complementary triples have already had first use of this panel.
    // Price additional guards on surviving or repaired full points only.
    // A sticky schedule would keep spending on the dual once they vanish.
    if (!run.options.guards && !scheduled_guards && !(run.options.refresh_challengers && full))
      return true;
    auto& audit = run.details;
    buffer<double> point{memory, true};
    if (full && !challenger(pass, point)) return false;
    if (full) ++audit.guard_points;
    const auto& prices = full ? point : opt.dual;
    auto lease = (work.limit - work.used) / 10;
    if (lease > 128'000'000) lease = 128'000'000;
    topology_bound_meter local{lease};
    local.cancellation = work.cancellation;
    local.deadline_ns = work.deadline_ns;
    wide_recipe batch{memory};
    guard_report report{};
    error reason{};
    const auto ok = discover_guards(input, prices.data(), prices.size(), pass, 128, memory, local,
                                    batch, report, reason, job.guard_counts.empty() ? nullptr :
                                    job.guard_counts.data(), true);
    work.used += local.used;
    audit.guard_work += local.used;
    if (!work.take(0)) return false;
    if (!ok) {
      if (local.stop == topology_bound_stop::work_limit || reason.code == errc::resource_limit) {
        ++audit.guard_truncated;
        return true;
      }
      err = reason;
      return false;
    }
    audit.guard_splits += report.guards;
    audit.guard_cores += report.cores;
    audit.guard_hits += report.hits;
    audit.guard_offered += report.offered;
    audit.guard_states += report.states;
    audit.guard_truncated += report.truncated;
    audit.guard_anchors += report.anchors;
    audit.guard_pairs += report.priority_pairs;
    return merge(batch.primitives, batch.labels, hybrid_kind::diversity, audit.guard_added, true);
  }

  bool compose(const hybrid_repack& opt, uint64_t pass, compose_mode mode,
               wide_recipe& batch, uint64_t lease) noexcept {
    auto& details = job.automatic->details;
    auto& audit = mode == compose_mode::unions ? details.composed : details.anchor;
    if (lease < 10'000'000) {
      ++audit.limited;
      return true;
    }
    topology_bound_meter local{lease};
    local.cancellation = work.cancellation;
    local.deadline_ns = work.deadline_ns;
    compose_report report{};
    error reason{};
    const auto ok = compose_growth(input, opt.dual.data(), opt.dual.size(), weights, rows, pass,
                                   {mode, 120000, 128, pass + 1}, memory, local, batch, report, reason);
    work.used += local.used;
    audit.work += local.used;
    audit.scanned += report.scanned;
    audit.refined += report.refined;
    audit.triples += report.triples;
    audit.sixes += report.sixes;
    audit.negative += report.negative;
    audit.offered += report.offered;
    if (!work.take(0)) return false;
    if (ok) return true;
    batch = wide_recipe{memory};
    if (local.stop == topology_bound_stop::work_limit || reason.code == errc::resource_limit) {
      ++audit.limited;
      return true;
    }
    err = reason;
    return false;
  }

  uint64_t compose_lease() const noexcept {
    const auto share = (work.limit - work.used) / 12;
    return share > 220'000'000 ? 220'000'000 : share;
  }

  bool focus(const hybrid_repack& opt, uint64_t pass, wide_recipe& batch) noexcept {
    auto& audit = job.automatic->details;
    const auto left = work.limit - work.used;
    if (left < 250'000'000 || rows.selection.empty()) return true;
    const bool deep = left >= 8'000'000'000ULL;
    topology_bound_meter local{left / 8};
    if (local.limit > 240'000'000) local.limit = 240'000'000;
    local.cancellation = work.cancellation;
    local.deadline_ns = work.deadline_ns;
    growth_report report{};
    regrowth_options options{};
    options.weights = &weights;
    options.seed = pass + 1;
    options.focus_checks = deep ? 8000 : 1200;
    options.focus_probes = deep ? 24 : 12;
    options.focus_work = deep ? 36'000'000 : 12'000'000;
    options.focus_only = true;
    options.focus_two_hops = true;
    error reason{};
    const auto ok = exchange_growth(input, opt.dual.data(), opt.dual.size(), rows, pass, 64,
                                    memory, local, batch, report, reason, 0, options);
    work.used += local.used;
    audit.focus_work += local.used;
    audit.focus_checked += report.focus_checked;
    audit.focus_probed += report.focus_probed;
    audit.focus_offered += report.focus_offered;
    if (!work.take(0)) return false;
    if (ok) return true;
    batch = wide_recipe{memory};
    if (local.stop != topology_bound_stop::none || reason.code == errc::resource_limit) return true;
    err = reason;
    return false;
  }

  bool panels(const hybrid_repack& opt, uint64_t pass) noexcept {
    auto& audit = job.automatic->details;
    const size_t tips = 5 + pass % 3;
    const auto left = work.limit - work.used;
    if (tips > input.leaves || left < 250'000'000) return true;
    topology_bound_meter local{left / 12};
    if (local.limit > 350'000'000) local.limit = 350'000'000;
    local.cancellation = work.cancellation;
    local.deadline_ns = work.deadline_ns;
    wide_recipe batch{memory};
    shape_report report{};
    error reason{};
    const auto ok = discover_shapes(input, opt.dual.data(), input.sites, tips, 64 >> (tips - 5),
                                     pass + 1, memory, local, batch, report, reason,
                                     opt.available ? &opt.packing : nullptr, nullptr, true);
    audit.panel_work += local.used;
    work.used += local.used;
    if (!work.take(0)) return false;
    if (!ok) {
      if (local.stop != topology_bound_stop::none || reason.code == errc::resource_limit) return true;
      err = reason;
      return false;
    }
    return merge(batch.primitives, batch.labels, hybrid_kind::shape, audit.panel_added);
  }

  // Collect each family against the same paid supports and dual. In
  // diagnostic mode keep duplicate offers through row reconstruction.
  // Attribution, including any tie, is then independent of merge order.
  // The checked first fit was already saved. None of these trial slates
  // can be promoted or persisted as the production bank.
  bool attribute(const claim& old, hybrid_bank& bank, const hybrid_repack& opt) noexcept {
    auto& run = *job.automatic;
    const auto n = rows.primitives.size(), cuts = rows.cuts.size(), pass = start_pass;
    using gen = attribution_generator;
    attribution_range ranges[size_t(gen::count)]{};
    size_t count{};
    wide_recipe pairs{memory}, direct{memory}, extensions{memory}, targeted{memory}, imported{memory};
    wedge_report wedges_report{};
    growth_report direct_report{}, growth{};
    constexpr uint64_t widths[]{16, 6, 12, 9, 13, 20, 32};
    if (!discover_wedges(input, opt.dual.data(), opt.dual.size(), rows, weights, pass, 150000, 384,
                         memory, work, pairs, wedges_report, err) ||
        !exchange_growth(input, opt.dual.data(), opt.dual.size(), rows, job.exchange_scans, 2048,
                         memory, work, direct, direct_report, err, 256,
                         {256, pass + 1, 1536, &weights, true, 1024, 24, 36'000'000}) ||
        !discover_growth(input, opt.dual.data(), opt.dual.size(), job.growth_scans, widths[pass % 7],
                         192, pass + 1, memory, work, extensions, growth, err, true) ||
        !focus(opt, pass, targeted) || !transfer(old, opt, imported)) return false;
    wide_recipe unions{memory}, anchor{memory};
    const auto lease = compose_lease();
    if (broad && (!compose(opt, pass, compose_mode::unions, unions, lease) ||
                  !compose(opt, pass, compose_mode::single_anchor, anchor, lease))) return false;
    // The network generator appends in place. All other generators have
    // already finished and have yet to append a single row.
    if (!price_networks(opt, pass)) return false;
    size_t last = rows.primitives.size();
    ranges[count++] = {n, last, gen::network};
    const auto append_family = [&](const wide_recipe& batch, gen family) noexcept {
      const auto first = rows.primitives.size();
      if (!work.take(batch.primitives.size() + batch.labels.size())) return false;
      for (auto p : batch.primitives) {
        if (!is_projection(p.kind)) continue;
        if (p.first > batch.labels.size() || p.count > batch.labels.size() - p.first)
          return fail(err, errc::invalid_graph, p.first, "invalid projection nomination");
        const auto offset = p.first;
        p.first = rows.labels.size();
        for (size_t j = 0; j < p.count; ++j)
          if (!rows.labels.push(batch.labels[offset + j], err)) return false;
        if (!rows.primitives.push(p, err)) return false;
      }
      ranges[count++] = {first, rows.primitives.size(), family};
      return true;
    };
    if (!append_family(pairs, gen::wedges) || !append_family(direct, gen::exchange) ||
        !append_family(extensions, gen::growth) || !append_family(targeted, gen::targeted) ||
        (broad && (!append_family(unions, gen::compose) || !append_family(anchor, gen::anchor))) ||
        (run.options.donor && !append_family(imported, gen::transfer)) ||
        !shift(rows.selection, last, rows.primitives.size() - last, work, err) ||
        !extend_bank(bank, n)) return false;
    return attribute_projections(bank, rows.primitives.size(), n, cuts, opt,
        {rows.selection.data(), rows.selection.size()}, carry, keep, ranges, count, 4096,
        work.limit - work.used, run.details.attribution, memory, work, err);
  }

  bool portfolio_round(const hybrid_bank& bank, const hybrid_repack& opt, uint64_t pass) noexcept {
    auto& report = job.automatic->details.portfolios;
    if (const auto depth = job.automatic->options.depth_sweeps) {
      const auto first = rows.primitives.size();
      if (job.automatic->options.release && opt.available && portfolio.release_due(opt.packing)) {
        if (!portfolio.release(input, bank, rows, opt.dual, report, work, err)) return false;
        if (rows.primitives.size() != first) {
          ++job.separated_kept;
          return shift(best, first, 1, work, err);
        }
      }
      uint64_t offset{};
      if (!checked_add(start_pass, report.rounds, offset))
        return fail(err, errc::overflow, pass, "separator pass overflow");
      if (!extend_depth(input, structure, weights, bank, rows, opt.dual, offset, depth,
                        depth_menu::all, portfolio, report, work, err)) return false;
      const auto added = rows.primitives.size() - first;
      job.added += added;
      return shift(best, first, added, work, err);
    }
    buffer<double> point{memory, true};
    if (points.full && points.viable && !challenger(pass, point)) return false;
    wide_recipe batch{memory};
    const auto first = rows.primitives.size();
    portfolio.dual_shapes = job.automatic->options.dual_shapes;
    if (!portfolio.generate(input, structure, bank, rows, opt.dual, point, pass, job.limits,
                            batch, report, work, err, false, portfolio.dual_shapes ? &points : nullptr) ||
        !merge(batch.primitives, batch.labels, hybrid_kind::incidence, job.added) ||
        !merge(batch.primitives, batch.labels, hybrid_kind::shape, job.separated_kept)) return false;
    return portfolio.admitted(rows, first, report, work, err);
  }

  bool automatic_round(const claim& old, hybrid_bank& bank, const hybrid_repack& opt, uint64_t pass,
                       uint64_t stale) noexcept {
    // All generators see the same fit. Materialize new cuts on the old
    // primitives before any primitive insertion changes the cut ordinals.
    const bool incidence = structural ? (pass < 4 || pass % 3 == 0) : pass % 4 == 0;
    job.limits.pass = pass;
    if (job.automatic->options.depth_sweeps) return portfolio_round(bank, opt, pass);
    const auto full = points.full && points.viable;
    if ((!incidence || job.automatic->options.portfolios) && job.mod_attempts < job.mod_passes &&
        !separate_modular(bank, rows, opt, job, memory, work, err)) return false;
    if (pass && job.parity_attempts < job.parity_passes &&
        !separate_parity(bank, rows, opt, job, memory, work, err)) return false;
    if (job.automatic->options.portfolios) return portfolio_round(bank, opt, pass);
    // Appended operands must precede every composite that uses them.
    if ((job.automatic->options.operands || full || (pass && pass % (structural && !stale ? 4 : 2) == 1)) &&
        !complement(opt, pass))
      return false;
    if (broad && !structural && (full || stale || pass % 2 == 0) && !price_networks(opt, pass))
      return false;
    if (broad && !structural && (full || pass % 3 == 1) && !wedges(opt, pass)) return false;
    if (!guards(opt, pass)) return false;
    auto& run = *job.automatic;
    if (run.options.donor && run.options.donor_batch == UINT64_MAX && pass == start_pass) {
      wide_recipe batch{memory};
      if (!transfer(old, opt, batch) ||
          !merge(batch.primitives, batch.labels, hybrid_kind::diversity, run.details.donor_added, true) ||
          !merge(batch.primitives, batch.labels, hybrid_kind::shape, run.details.donor_added)) return false;
    }
    if (run.options.composition != composition_policy::off && broad) {
      const auto grouped = run.options.composition == composition_policy::unions;
      auto& stats = grouped ? run.details.composed : run.details.anchor;
      wide_recipe batch{memory};
      if (!compose(opt, pass, grouped ? compose_mode::unions : compose_mode::single_anchor, batch,
                   compose_lease()) ||
          !merge(batch.primitives, batch.labels, hybrid_kind::diversity, stats.added, true)) return false;
    }
    if (run.options.targeted && broad) {
      wide_recipe batch{memory};
      if (!focus(opt, pass, batch) ||
          !merge(batch.primitives, batch.labels, hybrid_kind::diversity, run.details.focus_added, true) ||
          !panels(opt, pass)) return false;
    }
    if (incidence) {
      const auto wave = pass / 4;
      job.tips = 4 + wave % 4;
      job.panels = 128 >> (wave % 4);
      // A surviving lifted challenger has priority over rounded hints.
      if (!full) {
        if (wave % 2 == 0) {
          if (!generate_points(opt, pass)) return false;
        } else {
          points = counter_points{memory};
        }
      }
      if (!separate(bank, opt, pass + 1)) return false;
    }
    if ((structural ? pass % 2 == 0 : pass % 3 == 1) && !price_bounded(opt, pass, true)) return false;
    if (pass < 3 || pass % 3 == 2 || stale) {
      if (!price_bounded(opt, pass, false)) return false;
    }
    if (broad) {
      // Preserve short projections even when the broad sweep improves.
      constexpr uint64_t widths[]{16, 6, 12, 9, 13, 20, 32};
      job.growth_width = widths[pass % 7];
      job.growth_seed = pass + 1;
      if (pass % (structural ? 4 : 2) == 1 || stale || full) {
        const auto room = work.limit - work.used;
        const bool expand = stale || full || pass % 6 == 5;
        job.exchange_limit = room >= 16'000'000'000 && expand ? 12288 :
                             room >= 4'000'000'000 ? 2048 : 384;
        job.probe_connectors = room >= 2'000'000'000 ? 256 : 0;
        job.regrow_limit = job.probe_connectors * (stale ? 2 : 1);
        job.regrow_seed = pass + 1;
        job.regrow_reserve = job.exchange_limit * 3 / 4;
        if (!exchange(opt)) return false;
      }
      return grow(opt);
    }
    if ((prior_growth || job.growth_kept) && (stale || pass % 3 == 2) && !exchange(opt)) return false;
    constexpr uint64_t shorter[]{6, 12, 20, 32};
    job.growth_width = stale ? shorter[(stale - 1) % 4] : 32;
    job.growth_seed = stale ? pass + 1 : 0;
    return grow(opt);
  }

  uint64_t early_epoch{};
  temporal_features features{memory};
  activation_tracker tracker{memory};
  uint64_t trigger_solves{};
  bool scheduled_guards{}, activated{}, fractional_refit{}, priced{}, sampling_failed{};

  bool sample_activation(const hybrid_bank& bank, const hybrid_repack& opt,
                         uint64_t reserve, bool freeze = false) noexcept {
    auto& run = *job.automatic;
    auto& a = run.details.activation;
    if (a.mode == activation_policy::off || a.limited || a.evaluated ||
        (!freeze && a.triggered && trigger_solves == job.solves)) return true;
    const auto left = work.limit - work.used;
    topology_bound_meter meter{left > reserve ? (left - reserve) / 4 : 0};
    meter.deadline_ns = work.deadline_ns - run.reserved_ns;
    meter.cancellation = work.cancellation;
    // Missing observations censor this diagnostic, never the main solver.
    if (freeze) tracker.freeze(rows, bank, opt, a, meter);
    else if (a.triggered) tracker.finish(rows, a, meter);
    else tracker.observe(rows, bank, points, opt, a, meter);
    work.used += meter.used;
    return work.take(0);
  }

  bool sample_fit(const hybrid_bank& bank, const hybrid_repack* opt, temporal_frame* frame,
                  uint64_t reserve) noexcept {
    auto& run = *job.automatic;
    auto& trace = run.details.temporal;
    const auto left = work.limit - work.used;
    topology_bound_meter meter{left > reserve ? (left - reserve) / 16 : 0};
    meter.deadline_ns = work.deadline_ns - run.reserved_ns;
    meter.cancellation = work.cancellation;
    error local{};
    const auto ok = !sampling_failed && (opt ? features.observe(rows, bank, *opt, *frame, meter, local)
                                             : features.seed(rows, bank, objective, meter, local));
    trace.feature_work += meter.used;
    work.used += meter.used;
    if (!work.take(0)) return false;
    if (!ok) {
      // Partial observations are never compared to a later fit.
      ++trace.dropped;
      sampling_failed = true;
    }
    return true;
  }

  // Record the first higher *serialized* candidate. Like any discovery
  // endpoint, it is provisional until the independent verifier succeeds.
  void record_early_gain() noexcept {
    auto& run = *job.automatic;
    auto& audit = run.details;
    if (!audit.early_attempted || audit.early_gain_lower || run.saved_lower <= audit.early_target) return;
    audit.early_gain_lower = run.saved_lower;
    audit.early_gain_work = work.used;
    const auto now = clock_ns();
    if (early_epoch && now > early_epoch) audit.early_gain_ns = now - early_epoch;
  }

  // At integral charge, try a single full-bank LP before additional
  // generation. The ordinary branch search keeps its protected lease.
  bool integral_root(const frame& proof, const claim& old, hybrid_bank& bank,
                     const hybrid_repack& opt, uint64_t pass, uint64_t reserve,
                     uint64_t previous_round) noexcept {
    auto& run = *job.automatic;
    auto& audit = run.details;
    if (audit.root_attempted || run.interrupted_round || !opt.available ||
        (old.have_upper && lower >= old.upper) || !job.pack_d ||
        __uint128_t(job.pack_n) + job.pack_extra != __uint128_t(lower) * job.pack_d) return true;
    const auto left = work.limit - work.used;
    if (left <= reserve || left - reserve < 2) return true;
    branch_report trial{memory};
    if (work.deadline_ns) {
      const auto began = clock_ns();
      const auto end = work.deadline_ns - run.reserved_ns;
      if (!began || end <= began || end - began < 2) return work.take(0);
      trial.deadline_ns = began + (end - began) / 2;
    }
    trial.work_limit = integral_root_allowance(left, reserve, previous_round);
    trial.nodes_limit = 1;
    trial.pivot_limit = 65536;
    trial.seed = broad ? &carry : nullptr;
    audit.root_attempted = true;
    audit.root_pass = pass;
    audit.root_target = lower;
    const auto before = work.used;
    const bool ok = branch_hybrid(proof, old, rows, bank, lower, memory, work, trial, err);
    audit.root_work = work.used - before;
    audit.root_nodes = trial.nodes;
    audit.root_pivots = trial.pivots;
    if (!ok) return false;
    if (trial.proved) {
      audit.root_proved = true;
      run.saved = static_cast<buffer<uint8_t>&&>(trial.candidate);
      lower = job.best_lower = run.saved_lower = trial.lower;
      prior_branch.clear();
    }
    return true;
  }

  // Prices used for each choice come from completed fits only. An
  // immediate refit has its own cost and leaves the ordinary cursor fixed.
  bool probe_early(const frame& proof, const claim& old, hybrid_bank& bank, hybrid_repack& opt,
                   uint64_t pass, uint64_t stale, uint64_t reserve, uint64_t previous_round = 0) noexcept {
    auto& run = *job.automatic;
    const auto policy = run.options.probe;
    if (run.options.root_integral &&
        !integral_root(proof, old, bank, opt, pass, reserve, previous_round)) return false;
    if (policy == probe_policy::off)
      return !run.options.early_challenger || integer_probe(proof, old, bank, opt, pass, stale, reserve);
    auto& trace = run.details.temporal;
    trace.policy = policy;
    for (;;) {
      if (run.interrupted_round) return true;
      temporal_frame f{};
      f.full = points.full && points.viable;
      features.point(f.full);
      if (!sample_fit(bank, &opt, &f, reserve)) return false;
      if (!sample_activation(bank, opt, reserve)) return false;
      if (sampling_failed && policy == probe_policy::temporal) {
        // A missing trend cannot justify spending an extra lease.
        scheduled_guards = f.full;
        return true;
      }
      f.lower = lower;
      f.pass = pass;
      f.work = work.used;
      f.stale = stale;
      f.restored = run.restored;
      f.bonus = job.pack_extra;
      f.near = opt.available && near_ceiling(lower, job.pack_n, job.pack_d, job.pack_extra);
      const auto left = work.limit - work.used;
      const auto room = left > reserve ? left - reserve : 0;
      const bool closed = old.have_upper && lower >= old.upper;
      activated |= f.full;
      f.action = closed || room < 4 ? probe_action::stop :
          choose_probe(f, policy, run.options.guards, run.options.early_challenger, priced, activated, room);
      auto& a = run.details.activation;
      // At intake, a checked assignment has zero violation by construction.
      // Give one ordinary fit a chance to change the bank before scoring it.
      const bool fresh_point = f.full && run.restored && a.observed == 1;
      const bool intervene = a.mode != activation_policy::off && !fresh_point && !a.triggered && f.near &&
                             !closed && room >= 4;
      if (intervene) {
        a.triggered = true;
        a.trigger_pass = pass;
        a.trigger_lower = lower;
        a.trigger_rows = bank.rows.size();
        a.trigger_columns = bank.columns;
        trigger_solves = job.solves;
        if (!sample_activation(bank, opt, reserve, true)) return false;
        // The decision becomes available only after paying for both rankings.
        a.trigger_work = f.work = work.used;
        switch (a.mode) {
          case activation_policy::none:
            a.intervention_complete = true;
            a.intervention_lower = lower;
            f.action = probe_action::guard;
            break;
          case activation_policy::same: f.action = probe_action::same; break;
          case activation_policy::frozen: f.action = probe_action::frozen; break;
          case activation_policy::refit: f.action = probe_action::refit; break;
          case activation_policy::integer: f.action = probe_action::probe; break;
          default: break;
        }
      }
      if (!sampling_failed) trace.append(f);
      scheduled_guards = f.action == probe_action::guard || f.action == probe_action::refit;
      if (f.action != probe_action::refit && f.action != probe_action::probe &&
          f.action != probe_action::same && f.action != probe_action::frozen) return true;
      priced = true;
      const auto intervention_start = work.used;
      const auto solves = job.solves;
      if (f.action == probe_action::probe) {
        if (!integer_probe(proof, old, bank, opt, pass, stale, reserve)) return false;
        if (run.details.early_point_work) activated = true;
      } else {
        fractional_refit = true;
        const auto ok = refit_guards(proof, old, bank, opt, pass, stale, reserve);
        fractional_refit = false;
        if (!ok) return false;
      }
      trace.action_work = work.used;
      trace.action_lower = lower;
      if (harvested()) return true;
      if (intervene) {
        a.intervention_work = work.used - intervention_start;
        a.intervention_lower = lower;
        a.intervention_complete = !run.interrupted_round &&
            (f.action == probe_action::probe ? run.details.early_attempted && !run.details.early_limited
                                            : solves != job.solves);
      }
      if (solves == job.solves && lower == f.lower && !run.details.early_point_work) {
        // No fit or point changed. Reuse this observation without counting
        // the point twice, updating only already incurred repair costs.
        const auto past = features.memory();
        f.prior_repairs = past.prior_repairs;
        f.prior_repair_work = past.prior_repair_work;
        f.work = work.used;
        const auto available = work.limit - work.used;
        f.action = available <= reserve ? probe_action::stop :
            choose_probe(f, policy, run.options.guards, false, true, activated, available - reserve);
        if (!sampling_failed && !run.interrupted_round) trace.append(f);
        scheduled_guards = f.action == probe_action::guard;
        return true;
      }
    }
  }

  bool harvested() const noexcept {
    const auto& run = *job.automatic;
    return run.options.probe == probe_policy::harvest && run.details.early_point_work;
  }

  // One short, independent compact search. It neither borrows the final
  // search's preorder prefix nor consumes that search's protected lease.
  bool integer_probe(const frame& proof, const claim& old, hybrid_bank& bank, hybrid_repack& opt,
                     uint64_t pass, uint64_t stale, uint64_t reserve) noexcept {
    auto& run = *job.automatic;
    auto& audit = run.details;
    if (audit.early_attempted || run.interrupted_round ||
        (old.have_upper && lower >= old.upper) || !opt.available || !job.pack_d) return true;
    // Include a modular bonus exactly as in consider(). A weaker restart
    // far below the saved endpoint cannot trigger the probe.
    if (!near_ceiling(lower, job.pack_n, job.pack_d, job.pack_extra)) return true;
    const auto left = work.limit - work.used;
    if (left <= reserve || left - reserve < 4) return true;
    const auto began = clock_ns();
    if (!began) return work.take(0);
    branch_report trial{memory};
    if (work.deadline_ns) {
      const auto end = work.deadline_ns - run.reserved_ns;
      if (end <= began || end - began < 4) return work.take(0);
      trial.deadline_ns = began + (end - began) / 4;
    }
    trial.work_limit = (left - reserve) / 4;
    if (trial.work_limit > 24'000'000'000ULL) trial.work_limit = 24'000'000'000ULL;
    trial.nodes_limit = 127;
    trial.pivot_limit = trial.work_limit >= 8'000'000'000ULL ? 65536 : 8192;
    trial.seed = broad ? &carry : nullptr;
    trial.strong = run.options.strong;
    if (run.options.cumulative_trials)
      trial.trial_limit = audit.trial_budget = trial.work_limit / 3;
    audit.early_attempted = true;
    audit.early_pass = pass;
    audit.early_target = lower;
    branch_bank_report subset{};
    const bool ok = compact_branch_hybrid(proof, old, rows, bank, weights.rows.size(), opt, lower,
                                         input.sites <= 32 && bank.rows.size() <= 2048 ? bank.rows.size() : 128,
                                         memory, work, trial, subset, err);
    const auto ended = clock_ns();
    if (ended > began) audit.early_ns = ended - began;
    audit.experiments.add(trial.experiments);
    audit.early_work = subset.work;
    audit.early_nodes = trial.nodes;
    audit.early_rows = subset.rows;
    audit.early_repairs = subset.repairs;
    audit.early_violations = subset.violated;
    audit.early_limited = trial.limited || trial.timed_out;
    if (!ok) return false;
    if (run.options.probe != probe_policy::off) features.repair(subset.work, subset.repairs);
    if (trial.proved) {
      // Excluding even the relaxed bank is sufficient. Keep the actual
      // receipt so that later fits cannot replace it with a weaker one.
      audit.early_proved = true;
      run.saved = static_cast<buffer<uint8_t>&&>(trial.candidate);
      lower = job.best_lower = run.saved_lower = trial.lower;
      prior_branch.clear();
      record_early_gain();
      return true;
    }
    // compact_branch_hybrid sets survived only after checking every
    // omitted row, repairing and re-solving whenever it finds a violation.
    if (!trial.survived || trial.survivor.empty()) return true;
    audit.early_point_work = work.used;
    if (early_epoch && ended > early_epoch) audit.early_point_ns = ended - early_epoch;
    if (run.options.operands) {
      if (!expand_challengers(bank, lower, points, trial.survivor, memory, work,
                              run.details.experiments, err)) return false;
      job.point_initial = __builtin_popcountll(points.viable);
    } else {
      points = counter_points{memory};
      points.full = true;
      points.viable = points.count = 1;
      points.sites = input.sites;
      points.stride = bank.columns;
      points.coordinates = static_cast<buffer<uint32_t>&&>(trial.survivor);
      job.point_initial = 1;
    }
    job.tips = 0;
    if (run.options.probe != probe_policy::off) {
      features.point(true, true);
      scheduled_guards = true;
    }
    // Preserve the full assignment on exactly the bank that it survived.
    // A continuation rechecks it before recording a historical observation.
    if (harvested()) return snapshot(old, bank, pass, stale);
    return refit_guards(proof, old, bank, opt, pass, stale, reserve);
  }

  bool refit_guards(const frame& proof, const claim& old, hybrid_bank& bank, hybrid_repack& opt,
                    uint64_t pass, uint64_t stale, uint64_t reserve) noexcept {
    auto& run = *job.automatic;
    auto& audit = run.details;
    const auto before = work.used;
    // Leave the ordinary generation cursor alone. Checkpoint the point
    // before growing the bank, then commit only a fully refitted suffix.
    const auto held = run.reserved_work;
    run.reserved_work = reserve;
    const auto added = audit.guard_added;
    bool complete = snapshot(old, bank, pass, stale, true) &&
                    leased_round(proof, old, bank, opt, pass, stale, nullptr, 0, true);
    if (complete && !run.interrupted_round) {
      audit.early_added = audit.guard_added - added;
      if (audit.early_added || run.options.activation == activation_policy::same)
        complete = snapshot(old, bank, pass, stale, true);
    }
    run.reserved_work = held;
    if (run.options.probe != probe_policy::off) audit.temporal.refit_work += work.used - before;
    return complete;
  }

  // An ordinary pilot has no final branch lease. Sample integer points
  // on the exact bank at both ends of a pilot, at its current ceiling.
  // Keep the existing branch prefix private. A capped search says nothing
  // about feasibility and never invalidates an earlier checked result.
  bool refresh(const frame& proof, const claim& old, hybrid_bank& bank, hybrid_repack& opt,
               bool final) noexcept {
    auto& run = *job.automatic;
    auto& stats = run.details.widths;
    if (!stats.refresh_challengers || run.interrupted_round || !opt.available ||
        !job.pack_d || (old.have_upper && lower >= old.upper)) return true;
    const auto before = work.used, remaining = work.limit - before;
    if (remaining < 40'000'000) return true;
    const auto started = clock_ns();
    branch_report trial{memory};
    if (work.deadline_ns) {
      if (!started || started >= work.deadline_ns) return work.take(0);
      trial.deadline_ns = started + (work.deadline_ns - started) / 5;
    }
    trial.work_limit = remaining / 5;
    if (trial.work_limit > 2'000'000'000) trial.work_limit = 2'000'000'000;
    trial.nodes_limit = 127;
    trial.pivot_limit = 8192;
    trial.seed = broad ? &carry : nullptr;
    ++stats.refresh_calls;
    branch_bank_report subset{};
    const auto target = lower;
    const bool ok = compact_branch_hybrid(proof, old, rows, bank, weights.rows.size(), opt, target,
                                          input.sites <= 32 && bank.rows.size() <= 2048 ? bank.rows.size() : 128,
                                          memory, work, trial, subset, err);
    stats.refresh_work += work.used - before;
    stats.refresh_limits += trial.limited || trial.timed_out;
    run.details.experiments.add(trial.experiments);
    if (!ok) return false;
    if (trial.proved) {
      run.saved = static_cast<buffer<uint8_t>&&>(trial.candidate);
      lower = job.best_lower = run.saved_lower = trial.lower;
      prior_branch.clear();
      points = counter_points{memory};
      return true;
    }
    // Recheck old panel members including defeated centers. An unverified
    // partial search cannot supply a new primary assignment.
    if (!trial.survived) trial.survivor.clear();
    const auto begin = work.used;
    if (!expand_challengers(bank, target, points, trial.survivor, memory, work,
                            run.details.experiments, err)) return false;
    stats.refresh_work += work.used - begin;
    const auto count = points.full ? __builtin_popcountll(points.viable) : 0;
    if (final) stats.refresh_after = count;
    else stats.refresh_before = count;
    if (count) {
      job.point_initial = job.point_live = count;
      job.tips = 0;
    }
    return true;
  }

  bool split_or_repair(const frame& proof, const claim& old, hybrid_bank& bank,
                       hybrid_repack& opt) noexcept {
    auto& run = *job.automatic;
    auto& report = run.branch;
    // A surviving integer point is evidence about this bank, not a tree.
    // Reprice successive replacements, checking each one against the enlarged bank.
    const auto attempts = run.interrupted_round || run.options.fixed_bank ? 1u : broad ? 6u : 2u;
    for (unsigned attempt = 0; attempt < attempts; ++attempt) {
      if ((old.have_upper && lower >= old.upper) || !work.take(0))
        return work.stop == topology_bound_stop::none;
      const auto remaining = work.limit - work.used;
      if (remaining < 2) return true;
      report.work_limit = remaining - remaining / 8;
      if (run.options.split_work && run.options.split_work < report.work_limit)
        report.work_limit = run.options.split_work;
      report.nodes_limit = remaining >= 8'000'000'000ULL ? 1023 : 127;
      report.pivot_limit = remaining >= 8'000'000'000ULL ? 65536 : 8192;
      // Permit a longer uninterrupted traversal under the original
      // hard work and time allowances. This never scales those budgets.
      report.nodes_limit *= run.options.branch_scale;
      report.pivot_limit *= run.options.branch_scale;
      // Only a successful snapshot of this writer's own prefix can
      // make the counters describe the actual saved checkpoint.
      run.details.log_current = false;
      if (!report.checkpoint.empty()) prior_branch = static_cast<buffer<uint8_t>&&>(report.checkpoint);
      report.prior = prior_branch.data();
      report.prior_size = prior_branch.size();
      report.save_checkpoint = run.next_state != nullptr && !run.options.fixed_bank;
      const auto nodes = report.nodes, leaves = report.leaves;
      const auto reused_splits = report.reused_splits, reused_leaves = report.reused_leaves;
      const auto used = work.used;
      const auto began = clock_ns();
      if (!began || (work.deadline_ns && began >= work.deadline_ns)) return work.take(0);
      // Leave part of the enclosing lease for the complete preorder prefix.
      report.deadline_ns = work.deadline_ns ? work.deadline_ns - (work.deadline_ns - began) / 12 : 0;
      report.seed = broad ? &carry : nullptr;
      // Checkpoint flags guide scheduling only. A compact search excludes
      // a relaxation of the full bank, so only a completed proof can raise
      // the bound. Check every surviving point against omitted rows.
      const auto policy = run.options.branch_bank;
      const auto saturated = saturated_branch_checkpoint(prior_branch);
      const auto was_compact = compact_branch_checkpoint(prior_branch);
      const bool use_compact = !run.interrupted_round &&
          (policy == branch_bank_policy::compact ||
           (policy == branch_bank_policy::adaptive && (was_compact != saturated)));
      report.compact = use_compact;
      report.strong = run.options.strong;
      report.admission = run.options.admission;
      report.root_only = run.options.root_only;
      report.resolve_children = run.options.resolve_children;
      report.profile_basis = run.options.profile_basis;
      report.reuse_basis = run.options.reuse_basis;
      report.paired_basis = run.options.paired_basis;
      report.prefix_compact = run.options.prefix == prefix_policy::compact;
      if (run.options.prefix == prefix_policy::large) report.checkpoint_limit = branch_report::large_limit;
      report.reuse_growth = use_compact && run.options.reuse_growth;
      report.cache_leaves = use_compact && run.options.cache_leaves;
      report.revalidate = use_compact && (run.options.revalidate || report.cache_leaves);
      auto& details = run.details;
      if (run.options.cumulative_trials) {
        // Consume a single trial allowance even if an earlier probe
        // spent some of it, or a full survivor initiates another fit.
        if (!attempt && details.trial_budget < report.work_limit / 3)
          details.trial_budget = report.work_limit / 3;
        const auto spent = details.experiments.trial_work;
        report.trial_limit = spent < details.trial_budget ? details.trial_budget - spent : 0;
      }
      details.adaptive_switch |= policy == branch_bank_policy::adaptive && saturated && !run.interrupted_round;
      details.compact_branch |= use_compact;
      branch_bank_report subset{};
      if (run.options.fixed_bank) {
        auto& frozen = details.fixed;
        if (use_compact) subset.fixed = &frozen;
        else {
          frozen.initial = frozen.full;
          frozen.initial_rows = frozen.rows;
          frozen.started = true;
        }
      }
      const bool ok = use_compact
          ? compact_branch_hybrid(proof, old, rows, bank, weights.rows.size(), opt, lower,
                                  input.sites <= 32 && bank.rows.size() <= 2048 ? bank.rows.size() : 128,
                                  memory, work, report, subset, err)
          : branch_hybrid(proof, old, rows, bank, lower, memory, work, report, err);
      details.experiments.add(report.experiments);
      details.branch_rows = use_compact ? subset.rows : bank.rows.size();
      if (run.options.probe != probe_policy::off) features.repair(work.used - used, subset.repairs);
      details.branch_neighbors += subset.neighbors;
      details.branch_dependencies += subset.dependencies;
      details.revalidated_leaves += report.revalidated_leaves;
      details.leaf_checks += report.leaf_checks;
      details.leaf_check_work += report.leaf_check_work;
      details.cached_leaves += report.cached_leaves;
      details.cached_work += report.cached_work;
      details.skipped_work += report.skipped_work;
      details.branch_pivots += report.pivots;
      if (!attempt) {
        details.initial_splits = use_compact ? subset.initial_splits : report.reused_splits;
        details.initial_leaves = use_compact ? subset.initial_leaves : report.reused_leaves;
      }
      details.checkpoint_write_work += report.checkpoint_write_work;
      details.repeated_leaves += report.repeated_leaves;
      if (run.options.profile_basis) details.profile.merge_profiles(report);
      details.replayed_leaf_work += report.replayed_leaf_work;
      details.distinct_leaves += use_compact ? subset.distinct_leaves : report.leaves + report.reused_leaves;
      details.duplicate_leaves += subset.duplicate_leaves;
      details.duplicate_work += subset.duplicate_work;
      details.repair_leaves += subset.repair_leaves;
      details.discarded_leaves += report.discarded_leaves;
      details.branch_recalled += subset.recalled;
      details.branch_violations += subset.violated;
      details.branch_repairs += subset.repairs;
      const auto ended = clock_ns();
      if (ended > began) run.branch_ns += ended - began;
      run.seeded += report.seeded;
      run.branch_timeout |= report.timed_out;
      run.branch_work += work.used - used;
      report.nodes += nodes;
      report.leaves += leaves;
      report.reused_splits += reused_splits;
      report.reused_leaves += reused_leaves;
      if (!ok) return false;
      if (report.proved || report.ignored_history) prior_branch.clear();
      if (report.proved) {
        run.saved = static_cast<buffer<uint8_t>&&>(report.candidate);
        job.best_lower = run.saved_lower = report.lower;
        record_early_gain();
        return true;
      }
      if (!report.survived || report.survivor.empty()) break;
      ++run.survivors;
      if (!details.survivor_work) details.survivor_work = work.used;
      if (run.options.fixed_bank) return true;
      if (run.options.probe != probe_policy::off) {
        features.point(true, true);
        if (run.options.probe != probe_policy::observe) scheduled_guards = true;
      }
      if (run.options.operands) {
        if (!expand_challengers(bank, lower, points, report.survivor, memory, work,
                                run.details.experiments, err)) return false;
        job.point_initial = __builtin_popcountll(points.viable);
      } else {
        points = counter_points{memory};
        points.full = true;
        points.viable = points.count = 1;
        points.sites = input.sites;
        points.stride = bank.columns;
        points.coordinates = static_cast<buffer<uint32_t>&&>(report.survivor);
        job.point_initial = 1;
      }
      job.tips = 0;
      const auto n = rows.primitives.size(), cuts = rows.cuts.size();
      const auto pass = start_pass + run.passes + attempt + 1;
      if (!snapshot(old, bank, pass, 0)) return false;
      if (attempt + 1 == attempts) break;
      if (!complement(opt, pass) ||
          (broad && !structural && !price_networks(opt, pass)) ||
          !guards(opt, pass) ||
          !separate(bank, opt, pass) || !grow(opt)) return false;
      if (rows.primitives.size() == n && rows.cuts.size() == cuts) break;
      if (!extend_bank(bank, n) ||
          (compact() && (!prepare_active() || !recover(bank, nullptr))) ||
          !points.filter(bank, job, false, work, err)) return false;
      if (run.options.operands && points.full) {
        buffer<uint32_t> empty{memory, true};
        if (!expand_challengers(bank, lower, points, empty, memory, work, details.experiments, err)) return false;
        job.point_initial = __builtin_popcountll(points.viable);
      }
      if (points.viable && !run.options.operands) break;
      opt = hybrid_repack{memory};
      if (!refit(bank, opt) || !remember(proof, old)) return false;
    }
    return true;
  }

  // A bounded exploratory pass may time out in the middle of a fit. The
  // primitive and coefficient prefixes never change. Only the cut suffix
  // moves, and the pricing slate and active mask can be replaced in place.
  // Keep those small pieces until the new bank has completed exact intake.
  bool leased_round(const frame& proof, const claim& old, hybrid_bank& bank, hybrid_repack& opt,
                    uint64_t pass, uint64_t stale, transfer_session* donor = nullptr,
                    uint64_t batch_size = 0, bool guard_only = false) noexcept {
    auto& run = *job.automatic;
    const auto n = rows.primitives.size(), cuts = rows.cuts.size();
    const auto labels = rows.labels.size(), inputs = rows.inputs.size(), cells = bank.coefficients.size();
    const auto pack_n = job.pack_n, pack_d = job.pack_d, residue = job.pack_extra;
    const auto old_growth = job.growth_scans, old_exchange = job.exchange_scans;
    const auto old_kept = job.growth_kept;
    buffer<topology_weight_selection> slate{memory, true};
    buffer<hybrid_inequality> suffix{memory, true};
    buffer<uint8_t> active{memory, true};
    if (run.reserved_work || run.reserved_ns) {
      const auto backup = rows.selection.size() + 2 * cuts + keep.size();
      if (backup >= work.limit - work.used - run.reserved_work) {
        run.interrupted_round = true;
        return true;
      }
      if (!work.take(backup) ||
          !slate.resize(rows.selection.size(), err) || !suffix.resize(cuts, err) ||
          !active.resize(keep.size(), err)) return false;
      for (size_t i = 0; i < slate.size(); ++i) slate[i] = rows.selection[i];
      for (size_t i = 0; i < cuts; ++i) suffix[i] = bank.rows[n + i];
      for (size_t i = 0; i < active.size(); ++i) active[i] = keep[i];
    }
    const auto prior_portfolios = run.details.portfolios;
    const auto prior_added = run.details.donor_added, prior_guards = run.details.guard_added;
    const auto cap = work.limit, end = work.deadline_ns;
    work.limit -= run.reserved_work;
    work.deadline_ns -= run.reserved_ns;
    const auto execute = [&]() noexcept {
      if (!work.take(0)) return false;
      if (donor) {
        wide_recipe batch{memory};
        auto& added = run.details.donor_added;
        if (!transfer(old, opt, batch, donor, batch_size) ||
            !merge(batch.primitives, batch.labels, hybrid_kind::diversity, added, true) ||
            !merge(batch.primitives, batch.labels, hybrid_kind::shape, added)) return false;
      } else if (guard_only) {
        if (run.options.activation != activation_policy::same && !guards(opt, pass)) return false;
      } else if (!automatic_round(old, bank, opt, pass, stale)) return false;
      if (n == rows.primitives.size() && cuts == rows.cuts.size() &&
          !(guard_only && run.options.activation == activation_policy::same)) return true;
      if (!extend_bank(bank, n)) return false;
      const bool released = run.details.portfolios.release_added != prior_portfolios.release_added;
      if (released) {
        // A release changes the slate, including shifted cut ordinals.
        // Rebuild and replay it over all columns before accepting a gain.
        // Invalidate the old basis. Previous prices remain advice only.
        const auto began = work.used;
        hybrid_packing checked{memory};
        if (!check_hybrid_packing(bank, {rows.selection.data(), rows.selection.size()}, memory,
                                  work, checked, err)) return false;
        if (!opt.available || !opt.packing.denominator ||
            __uint128_t(checked.numerator) * opt.packing.denominator <=
            __uint128_t(opt.packing.numerator) * checked.denominator)
          return fail(err, errc::invalid_graph, n, "release did not improve checked packing");
        carry = hybrid_carry{memory};
        binding.clear();
        if ((compact() || !keep.empty()) && !prepare_active()) return false;
        opt.packing = static_cast<hybrid_packing&&>(checked);
        opt.converged = false;
        if (!consider(bank, opt.packing)) return false;
        auto& p = run.details.portfolios;
        p.release_work += work.used - began;
        ++p.release_gains;
        ++p.release_paid;
      } else if (guard_only && run.options.activation == activation_policy::frozen) {
        if ((compact() && !prepare_active()) ||
            !frozen_refit(bank, rows, n, opt, memory, work, err)) return false;
        ++job.solves;
        job.pack_n = job.pack_d = job.pack_extra = job.pack_prime = 0;
        if (opt.available && !consider(bank, opt.packing)) return false;
      } else {
        opt = hybrid_repack{memory};
        if (!refit(bank, opt)) return false;
      }
      if (run.options.portfolios && !donor && !guard_only &&
          !portfolio.observe(rows, run.details.portfolios, work, err)) return false;
      const auto saved_before = run.saved_lower;
      if (!remember(proof, old)) return false;
      if (released && run.saved_lower > saved_before) ++run.details.portfolios.release_saved;
      if (points.full && points.viable && !points.filter(bank, job, false, work, err)) return false;
      if (run.details.widths.refresh_challengers && points.full && points.count && !points.viable) {
        // Try one- and two-coordinate repairs immediately, before the next
        // growth wave can replace defeated full points by rounded hints.
        auto& stats = run.details.widths;
        const auto began = work.used;
        buffer<uint32_t> empty{memory, true};
        if (!expand_challengers(bank, lower, points, empty, memory, work,
                                run.details.experiments, err)) return false;
        stats.refresh_work += work.used - began;
        if (points.viable) {
          job.point_initial = job.point_live = __builtin_popcountll(points.viable);
          stats.refresh_repairs += job.point_live;
        }
      }
      if (donor) {
        if (!work.take(rows.selection.size())) return false;
        for (const auto& k : rows.selection)
          if (k.row >= n && k.row < rows.primitives.size() && k.weight.numerator)
            ++run.details.donor_paid;
      }
      return true;
    };
    const auto ok = execute();
    work.limit = cap;
    work.deadline_ns = end;
    if (ok) return true;
    run.details.donor_added = prior_added;
    if (run.options.portfolios) {
      auto& p = run.details.portfolios;
      p.refits = prior_portfolios.refits;
      p.shape_added = prior_portfolios.shape_added;
      p.incidence_added = prior_portfolios.incidence_added;
      p.wide_added = prior_portfolios.wide_added;
      p.wide_paid = prior_portfolios.wide_paid;
      p.shape_paid = prior_portfolios.shape_paid;
      p.late_paid = prior_portfolios.late_paid;
      p.release_added = prior_portfolios.release_added;
      p.release_gains = prior_portfolios.release_gains;
      p.release_paid = prior_portfolios.release_paid;
      p.release_saved = prior_portfolios.release_saved;
      ++p.limited;
    }
    if (guard_only) run.details.guard_added = prior_guards;
    if (!(run.reserved_ns && work.stop == topology_bound_stop::deadline) &&
        !(run.reserved_work && work.stop == topology_bound_stop::work_limit)) return false;
    // A private time or work limit is recoverable. All spent work remains
    // billed. Never clear cancellation or a malformed-row error.
    if (err.code != errc::none && err.code != errc::resource_limit) return false;
    work.stop = topology_bound_stop::none;
    err = {};
    if (!work.take(0) || !bank.rows.resize(n + cuts, err) || !bank.coefficients.resize(cells, err) ||
        !rows.primitives.resize(n, err) || !rows.labels.resize(labels, err) ||
        !rows.cuts.resize(cuts, err) || !rows.inputs.resize(inputs, err)) return false;
    for (size_t i = 0; i < cuts; ++i) bank.rows[n + i] = suffix[i];
    rows.selection = static_cast<buffer<topology_weight_selection>&&>(slate);
    keep = static_cast<buffer<uint8_t>&&>(active);
    kept_primitives = keep.empty() ? 0 : n;
    job.growth_scans = old_growth;
    job.exchange_scans = old_exchange;
    job.growth_kept = old_kept;
    job.pack_n = pack_n;
    job.pack_d = pack_d;
    job.pack_extra = residue;
    lower = job.best_lower = run.saved_lower;
    // No repair or numerical seed can use the incomplete fit. The exact
    // branch solver still sees all the last completed bank's inequalities.
    carry = hybrid_carry{memory};
    points = counter_points{memory};
    history = spread_bank{memory};
    run.interrupted_round = true;
    return true;
  }

  // Give each donor batch its own refit without moving the regular
  // generation cursor. Only completed rounds can inform the next bid.
  bool donor_rounds(const frame& proof, const claim& old, hybrid_bank& bank, hybrid_repack& opt,
                    uint64_t reserve) noexcept {
    auto& run = *job.automatic;
    auto& audit = run.details;
    const auto request = run.options.donor_batch;
    if (!run.options.donor || request == UINT64_MAX) return true;
    audit.donor_batch = request;
    transfer_session session{memory};
    session.bind(rows);
    const auto initial = work.limit - work.used;
    while ((!old.have_upper || lower < old.upper) && work.limit - work.used > reserve) {
      const auto remaining = work.limit - work.used - reserve;
      if (audit.donor_batches && remaining < (initial - reserve) / 2) break;
      const auto size = session.next(request, remaining);
      if (!size) break;
      const auto start = work.used, n = rows.primitives.size(), prev = lower;
      const auto prior_n = job.pack_n, prior_d = job.pack_d;
      const auto prior_paid = audit.donor_paid;
      ++audit.donor_batches;
      const auto ok = leased_round(proof, old, bank, opt, start_pass, stale_start, &session, size);
      const auto complete = ok && !run.interrupted_round && rows.primitives.size() > n;
      const auto saved = !complete || snapshot(old, bank, start_pass, stale_start, true);
      audit.donor_refit_work += work.used - start;
      if (!ok || !saved) return false;
      if (!complete) break;
      const auto paid = audit.donor_paid - prior_paid;
      if (!audit.donor_refits++) {
        audit.donor_first_work = work.used;
        audit.donor_first_lower = lower;
      }
      audit.donor_last_lower = lower;
      session.observe(rows.primitives.size() - n, paid, work.used - start, prev, lower,
                      prior_n, prior_d, job.pack_n, job.pack_d);
      if (!probe_early(proof, old, bank, opt, start_pass, stale_start, reserve)) return false;
      if (run.interrupted_round) break;
    }
    return true;
  }

  // The verifier receives only immutable graphs and serialized bytes. It
  // reconstructs the premises of the issued proof without the discovery
  // checkpoint. The winning bytes are additionally replayed by the CLI.
  bool check_split(const claim& old, const branch_report& branch, const branch_fixed_audit& audit,
                   split_observation& arm, memory_budget& scratch, topology_bound_meter& check,
                   error& reason) noexcept {
    const auto& run = *job.automatic;
    const auto hash = [&](const void* ptr, size_t n, ogi::sha256_digest& dst) noexcept {
      return !n || (check.take(n) && ogi::sha256({static_cast<const uint8_t*>(ptr), n}, dst));
    };
    if (!hash(audit.sample, audit.sampled * sizeof(*audit.sample), arm.sample)) return false;
    arm.sample_hashed = audit.sampled != 0;
    if (arm.survived) {
      if (branch.survivor.empty() ||
          !hash(branch.survivor.data(), branch.survivor.size() * sizeof(uint32_t), arm.survivor))
        return false;
      arm.survivor_hashed = true;
    }
    if (!branch.proved) return true;
    arm.bytes = branch.candidate.size();
    if (!hash(branch.candidate.data(), arm.bytes, arm.proof)) return false;
    topology_receipt_verification verified{};
    if (!run.source || !arm.bytes ||
        !verify_topology_receipt(*run.source, run.witness, {branch.candidate.data(), arm.bytes}, "S",
                                 nullptr, scratch, check, verified, reason)) return false;
    arm.verified = verified.status == topology_receipt_status::verified && verified.lower_available &&
        verified.lower_bound == branch.lower && verified.lower_bound == old.lower + 1 &&
        (!old.have_upper || (verified.upper_available && verified.upper_bound <= old.upper));
    return arm.verified;
  }

  bool compare_splits(const frame& proof, const claim& old, const hybrid_bank& bank,
                      const hybrid_repack& opt) noexcept {
    auto& run = *job.automatic;
    auto& details = run.details;
    auto& panel = details.comparison;
    const auto& options = run.options;
    panel.admissions = options.compare_admission;
    panel.repairs = options.compare_repairs || panel.admissions;
    const bool slim = options.branch_bank == branch_bank_policy::compact;
    const auto room = work.limit - work.used;
    // Equal, nontransferable leases. Spare budget from an inexpensive
    // first policy cannot influence the later policies' trial decisions.
    // At most one extra copy per checked byte when retaining an improved
    // winner. Its cost cannot consume any later arm's lease.
    const auto share = (room - room / 4) / panel.size();
    panel.scratch_limit = (memory.limit() - memory.current()) / 2;
    panel.check_limit = share / 4;
    panel.branch_limit = share - panel.check_limit;
    if (options.split_work && options.split_work < panel.branch_limit)
      panel.branch_limit = options.split_work;
    panel.nodes_limit = (room >= 8'000'000'000ULL ? 1023 : 127) * options.branch_scale;
    panel.pivot_limit = (room >= 8'000'000'000ULL ? 65536 : 8192) * options.branch_scale;
    const auto begin = clock_ns();
    if (!begin || (work.deadline_ns && begin >= work.deadline_ns)) return work.take(0);
    const auto slice = work.deadline_ns ? (work.deadline_ns - begin) / (panel.size() + 1) : 0;
    if (!panel.branch_limit || !panel.check_limit || (work.deadline_ns && slice < 8)) {
      run.branch.limited = true;
      return true;
    }
    const auto start = work.used;
    const auto common = details.fixed;
    for (size_t i = 0; i < panel.size(); ++i) {
      if (!work.take(0)) return false;
      const auto began = clock_ns(), before = work.used;
      if (!began || (work.deadline_ns && (began >= work.deadline_ns ||
                                        slice > work.deadline_ns - began))) break;
      auto& arm = panel.arms[i];
      ++panel.attempted;
      // No previous LP, prefix, inverse cache or compact membership map
      // crosses this boundary. The root advice and row bank are read-only.
      // One half of the remaining memory can retain the current winner.
      // The other half is a fresh, identical scratch ceiling for each
      // solver and verifier, including memory-sensitive trial decisions.
      memory_budget scratch{panel.scratch_limit};
      branch_report branch{scratch};
      branch.nodes_limit = panel.nodes_limit;
      branch.pivot_limit = panel.pivot_limit;
      branch.work_limit = panel.branch_limit;
      branch.deadline_ns = slice ? began + slice - slice / 8 : 0;
      branch.seed = broad ? &carry : nullptr;
      branch.strong = panel.admissions || i != 0;
      if (panel.admissions) {
        // Hold the trial and replay policy constant across admission rules.
        branch.admission = panel.modes[i];
        arm.cumulative = arm.revalidate = branch.revalidate = true;
        arm.trial_limit = branch.trial_limit = panel.branch_limit / 3;
      } else if (panel.repairs) {
        // Ordinary control followed by a 2 x 2 comparison on the same
        // compact bank. Prior receipts supply no reusable exclusions.
        arm.cumulative = i == 2 || i == 4;
        arm.revalidate = branch.revalidate = i == 3 || i == 4;
        if (arm.cumulative) arm.trial_limit = branch.trial_limit = panel.branch_limit / 3;
      } else {
        branch.root_only = i == 1 || i == 2;
        branch.resolve_children = i == 1 || i == 3;
      }
      branch.compact = slim;
      auto audit = common;
      branch_bank_report subset{};
      if (slim) subset.fixed = &audit;
      else {
        audit.started = true;
        audit.initial = common.full;
        audit.initial_rows = common.rows;
      }
      const bool ok = slim
          ? compact_branch_hybrid(proof, old, rows, bank, weights.rows.size(), opt, old.lower,
                                  input.sites <= 32 && bank.rows.size() <= 2048 ? bank.rows.size() : 128,
                                  scratch, work, branch, subset, err)
          : branch_hybrid(proof, old, rows, bank, old.lower, scratch, work, branch, err);
      if (!ok) {
        if (memory.charge(scratch.peak(), err)) memory.uncharge(scratch.peak());
        return false;
      }
      arm.work = work.used - before;
      arm.initial_rows = audit.initial_rows;
      arm.initial = audit.initial;
      arm.started = audit.started;
      if (i && arm.started && panel.arms[0].started &&
          (arm.initial_rows != panel.arms[0].initial_rows ||
           __builtin_memcmp(arm.initial.bytes, panel.arms[0].initial.bytes, sizeof(arm.initial.bytes))))
        return fail(err, errc::invalid_graph, i, "fixed search changed the initial branch matrix");
      arm.rows = slim ? subset.rows : common.rows;
      arm.repairs = subset.repairs;
      arm.violations = subset.violated;
      arm.separated = audit.separated;
      arm.excluded = audit.excluded;
      arm.sampled = audit.sampled;
      arm.trace = audit.repairs;
      arm.proof_leaves = branch.proof_leaves;
      arm.reused_splits = branch.reused_splits;
      arm.reused_leaves = branch.reused_leaves;
      arm.revalidated = branch.revalidated_leaves;
      arm.discarded = branch.discarded_leaves;
      arm.replay_work = branch.replayed_leaf_work;
      arm.write_work = branch.checkpoint_write_work;
      arm.offered = subset.repair_leaves;
      arm.separation_work = audit.separation_work;
      arm.pin_work = audit.pin_work - common.pin_work;
      arm.experiment = branch.experiments;
      arm.solves = branch.nodes;
      arm.pivots = branch.pivots;
      arm.leaves = branch.leaves;
      arm.survived = branch.survived;
      arm.candidate = branch.proved;
      arm.limited = branch.limited;
      arm.timed_out = branch.timed_out;
      topology_bound_meter check{panel.check_limit};
      check.deadline_ns = slice ? began + slice : 0;
      check.cancellation = work.cancellation;
      error reason{};
      const auto checked = check_split(old, branch, audit, arm, scratch, check, reason);
      arm.peak = scratch.peak();
      if (!memory.charge(arm.peak, err)) return false;
      memory.uncharge(arm.peak);
      arm.check_work = check.used;
      work.used += check.used;
      panel.total = work.used - start;
      if (!work.take(0)) return false;
      if (!checked) {
        if (check.stop == topology_bound_stop::none && reason.code != errc::resource_limit)
          return fail(err, errc::invalid_graph, i, "split comparison produced an invalid certificate");
        arm.limited = true;
        arm.timed_out |= check.stop == topology_bound_stop::deadline;
      }
      arm.lower = arm.verified ? branch.lower : old.lower;
      const auto ended = clock_ns();
      if (ended >= began) arm.elapsed_ns = ended - began;
      const bool wins = arm.verified && (panel.winner == panel.count ||
          arm.work + arm.check_work < panel.arms[panel.winner].work + panel.arms[panel.winner].check_work);
      // Conventional discovery details describe the winning search, or
      // ordinary search if no fresh receipt verified. The panel charges all.
      if (!i || wins) {
        if (wins) {
          panel.winner = i;
          if (!work.take(arm.bytes)) return false;
          panel.copy_work += arm.bytes;
          panel.total = work.used - start;
          run.saved = buffer<uint8_t>{memory, true};
          if (!memory.charge(scratch.current(), err)) return false;
          const bool allocated = run.saved.resize(arm.bytes, err);
          memory.uncharge(scratch.current());
          if (!allocated) return false;
          __builtin_memcpy(run.saved.data(), branch.candidate.data(), arm.bytes);
          memory.note_copy(arm.bytes);
          job.best_lower = run.saved_lower = branch.lower;
        }
        details.fixed = audit;
        details.experiments = arm.experiment;
        details.compact_branch = slim;
        details.branch_pivots = arm.pivots;
        details.branch_rows = arm.rows;
        details.branch_repairs = arm.repairs;
        details.branch_violations = arm.violations;
        details.branch_neighbors = subset.neighbors;
        details.branch_dependencies = subset.dependencies;
        details.revalidated_leaves = arm.revalidated;
        details.discarded_leaves = arm.discarded;
        details.replayed_leaf_work = arm.replay_work;
        details.checkpoint_write_work = arm.write_work;
        details.duplicate_leaves = subset.duplicate_leaves;
        details.duplicate_work = subset.duplicate_work;
        details.repair_leaves = arm.offered;
        details.leaf_checks = branch.leaf_checks;
        details.leaf_check_work = branch.leaf_check_work;
        details.distinct_leaves = slim ? subset.distinct_leaves : branch.leaves;
        run.branch_work = arm.work;
        run.branch_ns = arm.elapsed_ns;
        run.survivors = arm.survived;
        run.seeded = branch.seeded;
        run.branch_timeout = arm.timed_out;
        branch.proved = arm.verified;
        branch.limited = arm.limited;
        // Only scalar observations survive the private allocator.
        branch.candidate = buffer<uint8_t>{memory, true};
        branch.survivor = buffer<uint32_t>{memory, true};
        branch.checkpoint = buffer<uint8_t>{memory, true};
        run.branch = static_cast<branch_report&&>(branch);
      }
    }
    return true;
  }

  // Compare split policies against the very same checkpoint. Rebuilding
  // the root basis supplies numerical advice only. Neither its objective,
  // the checkpoint's prefix nor a subsequent pricing round can certify a
  // gain here. A compact search may restore rows of this immutable matrix.
  bool fixed_search(const frame& proof, const claim& old, hybrid_bank& bank,
                    hybrid_repack& opt) noexcept {
    auto& run = *job.automatic;
    auto& details = run.details;
    auto& audit = details.fixed;
    if (!run.restored)
      return fail(err, errc::malformed, 0, "fixed search needs a valid discovery checkpoint");
    audit.target = old.lower;
    audit.rows = bank.rows.size();
    audit.columns = bank.columns;
    audit.discarded_prefix_bytes = prior_branch.size();
    prior_branch.clear();
    const auto start = work.used;
    if (!bank_pin(bank, audit.full, work, err)) return false;
    audit.pin_work = work.used - start;
    run.compact = broad;
    const auto began = work.used;
    if ((compact() && !prepare_active()) || !fit_once(bank, opt)) return false;
    details.restore_fit_work = work.used - began;
    details.startup_rows = bank.rows.size();
    details.startup_columns = bank.columns;
    details.startup_pivots = job.pivots;
    details.startup_work = work.used;
    job.best_lower = lower = old.lower;
    run.branch_percent = 100;
    run.reserved_work = work.limit - work.used;
    audit.ready = true;
    if (run.options.compare_splits || run.options.compare_repairs || run.options.compare_admission)
      return compare_splits(proof, old, bank, opt);
    return split_or_repair(proof, old, bank, opt);
  }

  bool autonomous(const frame& proof, const claim& old) noexcept {
    auto& run = *job.automatic;
    if (run.options.early_challenger || run.options.probe != probe_policy::off) early_epoch = clock_ns();
    run.saved_lower = old.lower;
    run.details.widths.staggered = run.options.stagger_widths;
    run.details.widths.reserve = run.options.operand_reserve;
    run.details.widths.bundle_slots = run.options.bundle_slots;
    run.details.widths.edited_partners = run.options.edited_partners;
    run.details.widths.refresh_challengers = run.options.refresh_challengers;
    run.details.widths.cursor = run.options.mutation_cursor;
    run.details.widths.period = run.options.mutation_period;
    // Version 5 needs a checked nonempty structural partition. Narrow or
    // incomplete automatic starters can legitimately have no such premise.
    if (!structure.available || structure.blocks.empty()) return true;
    hybrid_bank bank{memory};
    hybrid_repack opt{memory};
    broad = input.sites > 32;
    // Reserve the heavy occurrence solves for large, highly coupled
    // partitions. Small partitions favor rotating projection searches.
    structural = broad && structure.blocks.size() >= 96 && input.leaves > 128;
    if (run.options.paid_projections) {
      if (!paid_before_search(proof, old, input, structure, weights, job, memory, work, err)) return false;
      if (run.details.paid.promoted) return true;
    }
    if (!restore(old, bank)) return false;
    if (run.options.fixed_bank) return fixed_search(proof, old, bank, opt);
    const bool deep = work.limit - work.used > 8'000'000'000ULL;
    job.limits = broad ? widen_limits{16, deep ? 12000ULL : 3500ULL, deep ? 1500ULL : 500ULL, true, start_pass}
                       : widen_limits{6, deep ? 2000ULL : 400ULL, deep ? 768ULL : 192ULL};
    job.limits.broad = structural;
    // Let the first fit price every ordinary premise. Restrict subsequent
    // restarts where we already have a saved full bank and a warm basis.
    run.compact = (broad || run.options.restore == restore_policy::basis) && run.restored;
    if (!compact()) {
      kept_primitives = 0;
      keep.clear();
    }
    job.reactivate = deep ? 512 : 128;
    if (!run.restored) {
      if (!initialize(proof, old) || !extend_bank(bank, 0) || !strengthen(bank, 0)) return false;
      if (structural && old.version < 5 && rows.selection.empty()) {
        if (!warm_structure(bank, rows, memory, work, rows.selection, err)) return false;
        topology_bound_meter meter{(work.limit - work.used) / 5};
        meter.deadline_ns = work.deadline_ns;
        meter.cancellation = work.cancellation;
        error local{};
        const auto n = rows.primitives.size();
        if (warm_occurrences(input, structure, weights, bank, rows, job.limits, deep ? 2 : 1,
                             memory, meter, local)) job.added += rows.primitives.size() - n;
        work.used += meter.used;
        if (!work.take(0)) return false;
      }
    }
    if (!refit(bank, opt) || !remember(proof, old) ||
        (points.count && !points.filter(bank, job, true, work, err))) return false;
    if (!snapshot(old, bank, start_pass, stale_start)) return false;
    if (run.options.attribute) return attribute(old, bank, opt);
    const auto available = work.limit - work.used;
    // Dense large panels benefit primarily from projection growth. Put a
    // protected lease around the smaller integer relaxations, especially
    // when an unfinished tree can be advanced. The ordinary policy on
    // other panels still attempts a split with unused discovery work.
    if (run.options.pilot_rounds) run.branch_percent = 0;
    const bool automatic = run.branch_percent == UINT64_MAX;
    if (automatic) {
      run.branch_percent = broad && input.sites <= 1024 && input.leaves >= 64
                         ? (prior_branch.empty() ? 25u : 45u) : 0u;
    }
    const auto now = clock_ns();
    if (!now || (work.deadline_ns && now >= work.deadline_ns)) return work.take(0);
    const auto share = [&](uint64_t total) noexcept {
      return uint64_t(__uint128_t(total) * run.branch_percent / 100);
    };
    run.reserved_work = share(available);
    run.reserved_ns = work.deadline_ns ? share(work.deadline_ns - now) : 0;
    const auto reserve = run.branch_percent ? run.reserved_work : automatic ? available / (structural ? 12 : 6) : 0;
    job.separate_projections = deep ? 384 : 96;
    // A branch-only lease can produce a surviving integer point before
    // automatic_round has selected a width. Seed the first repair with
    // the same width as the first regular pricing round.
    job.growth_width = broad ? 16 : 32;
    job.growth_limit = broad ? (deep ? 192 : 96) : (deep ? 384 : 128);
    if (broad && !structural && deep) {
      job.network_width = 16;
      job.network_limit = 64;
      job.network_budget = 1'000'000;
      job.network_screen_limit = 512;
    }
    job.exchange_limit = deep ? 2048 : 384;
    job.mod_passes = job.parity_passes = 16;
    job.mod_limit = deep ? 64 : 24;
    job.parity_limit = deep ? 24 : 8;
    if (!refresh(proof, old, bank, opt, false)) return false;
    if (!probe_early(proof, old, bank, opt, start_pass, stale_start, reserve)) return false;
    if (harvested()) return true;
    if (!run.interrupted_round && !donor_rounds(proof, old, bank, opt, reserve)) return false;
    uint64_t stale{stale_start}, cost{}, last_n = job.pack_n, last_d = job.pack_d;
    auto& widths = run.details.widths;
    if (widths.edited_partners || widths.refresh_challengers) {
      widths.opening_n = widths.peak_n = last_n;
      widths.opening_d = widths.peak_d = last_d;
    }
    uint64_t previous_ns{};
    // Spend more rounds while the *fractional* charge is rising. A flat
    // integer floor can hide productive steps near the next ceiling.
    const auto rounds = run.options.pilot_rounds ? run.options.pilot_rounds : 64;
    // Include graph and receipt replay, checkpoint intake, initial fit
    // and initial snapshot. All precede the first ordinary interval.
    run.details.startup_work = work.used;
    run.details.startup_rows = bank.rows.size();
    run.details.startup_columns = bank.columns;
    run.details.startup_pivots = job.pivots;
    for (; !run.interrupted_round && run.passes < rounds && stale < (run.options.portfolios ? 16u : 6u); ++run.passes) {
      if (old.have_upper && lower >= old.upper) return true;
      const auto before = work.used;
      if (work.limit - before <= reserve || work.limit - before - reserve < cost) break;
      const auto began = clock_ns();
      if (run.reserved_ns && (!began || began >= work.deadline_ns - run.reserved_ns ||
          work.deadline_ns - run.reserved_ns - began <= previous_ns)) break;
      const auto finished = leased_round(proof, old, bank, opt, start_pass + run.passes, stale);
      if (!run.passes) {
        run.details.first_round_pivots = job.pivots - run.details.startup_pivots;
        run.details.first_attempt_work = work.used;
      }
      if (!finished) return false;
      if (run.interrupted_round) break;
      if (job.pack_d && (!last_d || __uint128_t(job.pack_n) * last_d > __uint128_t(last_n) * job.pack_d)) {
        stale = 0;
        last_n = job.pack_n;
        last_d = job.pack_d;
        if (widths.edited_partners || widths.refresh_challengers) {
          widths.peak_n = last_n;
          widths.peak_d = last_d;
        }
      } else {
        ++stale;
      }
      if (!snapshot(old, bank, start_pass + run.passes + 1, stale, true)) return false;
      if (!run.passes) {
        run.details.first_round_work = work.used;
        run.details.first_attempt_work = work.used;
        run.details.first_round_lower = lower;
        run.details.first_pack_n = job.pack_n;
        run.details.first_pack_d = job.pack_d;
        if (run.options.completion_gate) {
          if (!run.options.completion_keep || lower < run.options.completion_target) {
            ++run.passes;
            return true;
          }
          run.details.kept_live = true;
        }
      } else if (run.passes == 1) {
        run.details.second_round_work = work.used;
        run.details.second_round_lower = lower;
        run.details.second_pack_n = job.pack_n;
        run.details.second_pack_d = job.pack_d;
      }
      cost = work.used - before;
      const auto ended = clock_ns();
      if (ended > began) previous_ns = ended - began;
      // Do not inflate the ordinary round predictor with a one-off probe.
      if (!probe_early(proof, old, bank, opt, start_pass + run.passes + 1, stale, reserve, cost))
        return false;
      if (harvested()) {
        ++run.passes;
        return true;
      }
    }
    if (run.options.completion_gate && !run.passes) return true;
    if (run.passes && !refresh(proof, old, bank, opt, true)) return false;
    if ((automatic || run.branch_percent) && !split_or_repair(proof, old, bank, opt)) return false;
    // A rolled-back fit discarded numerical hints. Keep the last complete
    // snapshot unless the integer pass actually extended its search.
    if (run.interrupted_round && run.checkpointed && !run.survivors && !run.branch.proved &&
        !run.branch.ignored_history && !run.branch.checkpoint_advanced &&
        !run.branch.checkpoint_saturated) return true;
    return snapshot(old, bank, start_pass + run.passes + run.survivors, stale);
  }

  bool run(const frame& proof, const claim& old) noexcept {
    if (job.automatic) return autonomous(proof, old);
    if (job.point_path) {
      if (!points.load(job.point_path, input.sites, work, err)) return false;
      job.point_count = points.count;
      job.point_bytes = points.bytes;
    }
    if (!initialize(proof, old)) return false;
    if (job.bank_in) {
      const auto n = rows.primitives.size();
      if (!resume_counter(job.bank_in, rows, job, work, err) ||
          !shift(rows.selection, n, rows.primitives.size() - n, work, err)) return false;
    }
    hybrid_bank bank{memory};
    size_t built{};
    for (uint64_t pass = 0;; ++pass) {
      hybrid_repack opt{memory};
      if (!extend_bank(bank, built)) return false;
      if (!pass && job.bank_in && !snapshot_counter(bank, rows, job, work, err)) return false;
      if (!pass && job.compact_in) {
        const auto start = work.used;
        if (!expand_keep() || !load_retention(job, keep, work, err)) return false;
        job.compact_work += work.used - start;
      }
      if (!pass && job.connectors && !strengthen(bank, 0)) return false;
      if (!pass && job.compact_in) {
        const auto start = work.used;
        if (!restore_rows(bank, rows, points, nullptr, keep, job, memory, work, err)) return false;
        job.compact_work += work.used - start;
      }
      if (!points.filter(bank, job, pass == 0, work, err)) return false;
      if (!pass && job.projection_path) {
        const auto n = rows.primitives.size();
        if (!import_projections(input, structure, weights, bank, points, rows, job, memory, work, err))
          return false;
        if (n != rows.primitives.size() &&
            (!shift(rows.selection, n, rows.primitives.size() - n, work, err) ||
             !extend_bank(bank, n))) return false;
        // Defer retirement until the retained subset is known. A point
        // excluded only by a discarded row remains viable for discovery.
        if (job.target_d && !retain_target(bank, rows, n, job, memory, work, err)) return false;
        if (!points.filter(bank, job, false, work, err)) return false;
      }
      if (!pass && job.round_path) {
        if (!import_rounded(bank, rows, job, memory, work, err) ||
            !points.filter(bank, job, false, work, err)) return false;
      }
      if (!pass && job.equiv_limit) {
        const auto start = work.used, n = rows.primitives.size();
        wide_recipe batch{memory};
        if (!substitute_equivalent(input, rows, points, job, memory, work, batch, err) ||
            !merge(batch.primitives, batch.labels, hybrid_kind::diversity, job.equiv_kept, true) ||
            (job.equiv_kept && (!extend_bank(bank, n) || !points.filter(bank, job, false, work, err))))
          return false;
        job.equiv_work = work.used - start;
      }
      if (!pass && job.warm_path) {
        hybrid_packing checked{memory};
        if (!import_restart(bank, rows, job, memory, work, checked, binding, err)) return false;
        // Retain the checked endpoint even if a subsequent numerical refit
        // has a higher unrounded charge but a weaker modular consequence.
        if (job.warm_used && !consider(bank, checked)) return false;
      }
      if (!refit(bank, opt)) return false;
      if (!pass && job.target_d && opt.available)
        job.target_reached = __uint128_t(job.pack_n) * job.target_d >=
                             __uint128_t(job.target_n) * job.pack_d;
      if (!pass && !refine(bank, opt, old)) return false;
      built = rows.primitives.size();
      if (pass >= job.rounds || (points.full && !points.viable) || (old.have_upper && lower >= old.upper)) break;
      const auto before = rows.cuts.size();
      if (!separate(bank, opt, pass + 1)) return false;
      if (before == rows.cuts.size() && job.primitives == rows.primitives.size()) break;
    }
    if (job.bank_out && !snapshot_counter(bank, rows, job, work, err)) return false;
    if (job.compact_out) {
      const auto start = work.used;
      if (!save_retention(job, keep, work, err) || !work.take(keep.size())) return false;
      for (auto v : keep) job.compact_kept += v;
      job.compact_work += work.used - start;
    }
    // A changed packing on the same integer endpoint buys no certificate
    // gain. Keep the prior file exactly as supplied in conflict mode.
    if (best.empty() || (job.conflicts && lower <= old.lower)) return true;
    rows.selection = static_cast<buffer<topology_weight_selection>&&>(best);
    job.selected = rows.selection.size();
    return write_widened({this, append}, proof, old, rows, objective, unsigned(job.prime), extra, memory,
                         work, err);
  }

  static bool append(void* context, string_view value) noexcept {
    auto& self = *static_cast<search*>(context);
    auto& dst = self.job.candidate;
    if (value.size() > SIZE_MAX - dst.size())
      return fail(self.err, errc::overflow, 0, "widened receipt size overflows");
    const auto offset = dst.size(), end = offset + value.size();
    if (end > dst.capacity()) {
      const auto next = dst.capacity() <= SIZE_MAX / 2 ? dst.capacity() * 2 : end;
      if (!self.work.take(offset) || !dst.reserve(next > end ? next : end, self.err)) return false;
    }
    if (!dst.resize(end, self.err)) return false;
    __builtin_memcpy(dst.data() + offset, value.data(), value.size());
    return true;
  }
};

} // namespace

bool extend_verified(const frame& proof, const claim& old, topology_bound_input input,
                     const topology_structure_bank& structure, const topology_weighted_bank& weights,
                     memory_budget& memory, topology_bound_meter& work, wide_job& job, error& err) noexcept {
  return search{input, structure, weights, memory, work, job, err}.run(proof, old);
}

} // namespace matsen::larch3::topology_receipt_detail
