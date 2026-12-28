#include "topology_certify_multiblock.hpp"

#include "topology_certify_block_count.hpp"
#include "topology_certify_block_partition.hpp"
#include "topology_certify_block_splits.hpp"
#include "topology_certify_connector_chart.hpp"

#include <ogi/fallible_sort_u64.hpp>

namespace matsen {
namespace {

struct chart_targets {
  buffer<uint64_t> priorities;
  buffer<uint64_t> order;
  topology_bound_meter& work;
  chart_targets(memory_budget& m, topology_bound_meter& meter) noexcept
      : priorities{m, true}, order{m, true}, work{meter} {}

  bool rank() noexcept {
    const auto compare = [](void* context, uint64_t left, uint64_t right, int& value) noexcept {
      auto& active = *static_cast<chart_targets*>(context);
      if (!active.work.take()) return false;
      const auto l = active.priorities[left];
      const auto r = active.priorities[right];
      value = l == r ? (left < right ? -1 : left > right) : (l > r ? -1 : 1);
      return true;
    };
    const auto swap = [](void* context, ogi::u64_sort_swap_kind) noexcept {
      return static_cast<chart_targets*>(context)->work.take();
    };
    return ogi::controlled_fallible_sort_u64(order.data(), order.size(), compare, this, {this, swap});
  }
};

struct partition_proof {
  topology_bound_input input;
  uint64_t singleton_floor;
  const uint64_t* scores;
  memory_budget& memory;
  topology_bound_meter& work;
  topology_multiblock_certificate& proof;
  topology_multiblock_report& report;
  error& err;
  bool seal_prefix{};

  bool chart(size_t index, uint64_t allowance, bool& limited) noexcept {
    auto& receipt = proof.blocks[index];
    const auto& block = receipt.block;
    const auto global = work.limit;
    const bool sliced = allowance < global - work.used;
    if (sliced) work.limit = work.used + allowance;
    const auto cutoff = [&]() noexcept {
      topology_counted_block counted{memory};
      using namespace topology_certify_detail;
      buffer<topology_connector_candidate> contacts{memory, true};
      if (!count_topology_block(input, block.sites, block.count, memory, work, counted, err)) return false;
      if (!counted.cover_exact) { limited = true; return true; }
      if (counted.connectors != receipt.connectors ||
          counted.components != receipt.components || counted.rows.size() != receipt.distinct)
        return fail(err, errc::invalid_graph, index, "connector chart input differs from counted block");
      if (!collect_topology_block_contacts(counted, block.count, memory, work, contacts, err)) return false;
      topology_connector_chart_report result{};
      const auto mask = counted.components == 64 ? UINT64_MAX : (uint64_t{1} << counted.components) - 1;
      if (!prove_topology_connector_chart(contacts.data(), contacts.size(), mask, counted.connectors,
                                          memory, work, result, err)) return false;
      if (!result.complete) { limited = true; return true; }
      if (!result.excluded) return true;
      uint64_t total{};
      if (!checked_add(report.lower, 1, total) || !checked_add(receipt.lower, 1, receipt.lower))
        return fail(err, errc::overflow, index, "counted block chart floor overflows");
      report.lower = total;
      receipt.chart_gain = 1;
      ++report.chart_exclusions;
      return true;
    };
    ++report.chart_attempts;
    const auto okay = cutoff();
    work.limit = global;
    if (okay) return true;
    if ((sliced && work.stop == topology_bound_stop::work_limit && err.code == errc::none) ||
        (err.code == errc::resource_limit && work.stop == topology_bound_stop::none)) {
      work.stop = topology_bound_stop::none;
      err = {};
      limited = true;
      return true;
    }
    return false;
  }

  bool run(const buffer<topology_projected_block>& blocks) noexcept {
    if (blocks.empty()) return true;
    buffer<uint8_t> used{memory, true};
    if (!work.take(input.sites) || !used.resize(input.sites, err) || !proof.blocks.reserve(blocks.size(), err))
      return false;
    uint64_t lower = singleton_floor;
    chart_targets targets{memory, work};
    if (!work.take(blocks.size()) || !targets.priorities.resize(blocks.size(), err)) return false;
    topology_block_split_index split_index{memory};
    for (size_t index = 0; index < blocks.size(); ++index) {
      const auto& block = blocks[index];
      if (block.count < 2 || block.count > topology_projected_block::capacity)
        return fail(err, errc::invalid_graph, index, "invalid counted block width");
      uint64_t witness_score{}, replaced{};
      for (size_t i = 0; i < block.count; ++i) {
        if (!work.take()) return false;
        const auto coordinate = block.sites[i];
        if (!coordinate || coordinate > input.sites || used[coordinate - 1])
          return fail(err, errc::invalid_graph, coordinate, "invalid or overlapping counted coordinates");
        used[coordinate - 1] = 1;
        const auto& column = input.columns[coordinate - 1];
        unsigned states = column.reference_mask;
        if (!work.take(column.size)) return false;
        for (size_t j = 0; j < column.size; ++j) states |= column.deviations[j].mask;
        replaced += unsigned(__builtin_popcount(states) - 1);
        if (scores && !checked_add(witness_score, scores[coordinate - 1], witness_score))
          return fail(err, errc::overflow, coordinate, "counted block witness score overflows");
      }
      topology_counted_block counted{memory};
      if (!count_topology_block(input, block.sites, block.count, memory, work, counted, err)) return false;
      if (replaced > lower || !checked_add(lower - replaced, counted.lower, lower))
        return fail(err, errc::overflow, index, "counted partition floor overflows");
      if (!proof.blocks.push({block, counted.rows.size(), counted.components, counted.connectors, 0, counted.lower}, err))
        return false;
      // Each published row replaces a disjoint set of singleton credits.
      // No cross-block splits or chart gains exist at this point. If the
      // next block stops, this prefix is a complete proof in its own right.
      if (seal_prefix) {
        report.lower = report.connector_lower = report.split_lower = lower;
        report.available = true;
      }
      if (counted.components == 1 &&
          !append_topology_block_splits(index, block.count, counted, size_t(input.leaves), split_index, memory, work, err))
        return false;
      // The chart can only exclude the exact contact minimum. When the
      // three-site floor already beats it, there is no further unit to earn.
      if (counted.cover_exact && counted.lower == counted.rows.size() - 1 + counted.connectors &&
          counted.components > 1 && counted.components <= 64 &&
          (!scores || witness_score > counted.lower)) {
        targets.priorities[index] = scores ? witness_score - counted.lower : counted.connectors;
        if (!targets.order.push(index, err)) return false;
      }
    }
    report.lower = report.connector_lower = report.split_lower = lower;
    report.available = true;
    buffer<topology_block_split_pair> pairs{memory, true};
    const auto paired = pair_topology_block_splits(split_index, blocks.size(), size_t(input.leaves), pairs, memory, work, err);
    if (!proof.pairs.reserve(pairs.size(), err)) return false;
    for (const auto& pair : pairs) {
      uint64_t total{};
      if (!checked_add(report.lower, 1, total))
        return fail(err, errc::overflow, report.lower, "counted split sum overflows");
      if (!proof.pairs.push({pair.left.block, pair.right.block, pair.left.first, pair.left.second,
                             pair.right.first, pair.right.second}, err)) return false;
      report.lower = report.split_lower = total;
    }
    if (!paired || !targets.rank()) return false;
    bool limited{};
    // Few unresolved blocks can use a deeper search without starving the
    // other chart cases in the same partition.
    const uint64_t chart_allowance = targets.order.size() <= 8 ? 2'000'000 : 250'000;
    for (const auto block : targets.order) {
      if (!chart(block, chart_allowance, limited)) return false;
    }
    report.complete = !limited;
    return true;
  }
};

} // namespace

bool select_topology_width(topology_bound_input input, topology_width_candidates& widths,
                           uint64_t incumbent, memory_budget& memory, topology_bound_meter& work,
                           topology_width_candidates::entry*& selected, error& err,
                           bool include_primary) noexcept {
  selected = nullptr;
  // Measure every represented width before revisiting a width. Wide
  // projections can hide the greatest number of unseen vertices.
  // Keep the first candidate on an exact tie.
  for (unsigned pass = 0; pass < 2; ++pass) {
    for (size_t width = topology_projected_block::capacity; width > 1; --width) {
      if (!work.take()) return false;
      auto& other = pass ? widths.runners[width] : widths.by_width[width];
      if (other.blocks.empty() || (!include_primary && !pass && width == widths.primary)) continue;
      topology_repartition_report price{};
      if (!refine_topology_partition(input, nullptr, memory, work, other.blocks, price, err,
                                     topology_repartition_pricing::metric_only)) return false;
      if (price.available && price.lower > incumbent) {
        incumbent = price.lower;
        selected = &other;
      }
    }
  }
  return true;
}

bool prove_topology_multiblock(topology_bound_input input, uint64_t singleton_floor,
                              const buffer<topology_projected_block>& supplied, const uint64_t* scores,
                              topology_incumbent_kind witness, memory_budget& memory, topology_bound_meter& work,
                              topology_multiblock_certificate& proof, topology_multiblock_report& report,
                              error& err, topology_width_candidates* widths, bool seal_prefix,
                              topology_starter starter) noexcept {
  report = {};
  if (widths) *widths = topology_width_candidates{};
  report.witness = witness;
  const auto started = clock_ns();
  // The counted and metric objectives need not rank the same seed first.
  // Cover two support widths and their second starts before the shuffled
  // and witness starts. The schedule depends on the work cap, never time.
  constexpr uint64_t early[]{5, 0, 15, 10, 9, 4};
  // The challenger draws disjoint seed streams for widths 32 and 12.
  // Narrow the second pair's shortlists to diversify greedy choices.
  // Then try shuffled width 20 and a width-24 projection concentrating
  // solely on witness excess when those per-site scores are available.
  constexpr uint64_t alternate[]{25, 20, 35, 30, 27, 24};
  static_assert(sizeof(early) == sizeof(alternate));
  constexpr auto starter_count = sizeof(early) / sizeof(*early);
  const bool challenger = starter == topology_starter::challenger;
  const bool structure_first = challenger || starter == topology_starter::early;
  const auto* starters = challenger ? alternate : early;
  const auto trials = !supplied.empty() ? 1u : structure_first ? starter_count
                    : input.leaves <= 1024 ? (input.sites <= 1024 ? 64u : 16u)
                    : input.leaves <= 4096 ? 4u : 1u;
  bool finished = true;
  for (uint64_t i = 0; i < trials; ++i) {
    buffer<topology_projected_block> proposed{memory, true};
    // Sample a second seed of the baseline width before spending all the
    // early rounds on alternative widths. Keep the same full portfolio.
    const auto schedule = structure_first ? starters[i]
                          : trials > 10 && i ? (i == 1 ? 10 : i <= 10 ? i - 1 : i) : i;
    if (supplied.empty()) {
      const auto shortlist = challenger && i >= 2 ? size_t{256} : size_t{0};
      const bool excess = challenger && scores && i + 1 == starter_count;
      finished = excess ? propose_excess_blocks(input, scores, shortlist, topology_block_schedule_width(schedule),
                                                 memory, work, proposed, err)
                        : propose_topology_blocks(input, schedule, scores, memory, work, proposed, err, shortlist);
      if (!finished) break;
    }
    topology_multiblock_report candidate{};
    topology_multiblock_certificate receipt{memory};
    partition_proof test{input, singleton_floor, scores, memory, work, receipt, candidate, err, seal_prefix};
    finished = test.run(supplied.empty() ? proposed : supplied);
    const auto attempted = report.trials + 1;
    if (widths && supplied.empty() && candidate.available && candidate.lower >= singleton_floor) {
      const auto width = topology_block_schedule_width(schedule);
      auto& best = widths->by_width[width];
      auto& next = widths->runners[width];
      const bool first = best.blocks.empty() || candidate.lower > best.counted;
      if (first || next.blocks.empty() || candidate.lower > next.counted) {
        if (first) next = static_cast<topology_width_candidates::entry&&>(best);
        auto& slot = first ? best : next;
        slot.blocks = static_cast<decltype(proposed)&&>(proposed);
        slot.counted = candidate.lower;
      }
      if (!report.available || candidate.lower > report.lower) widths->primary = width;
    }
    if (candidate.available && candidate.lower >= singleton_floor &&
        (!report.available || candidate.lower > report.lower)) {
      const auto now = clock_ns();
      candidate.elapsed_ns = started && now >= started ? now - started : 0;
      candidate.witness = witness;
      report = candidate;
      proof = static_cast<topology_multiblock_certificate&&>(receipt);
    }
    report.trials = attempted;
    if (!finished) break;
  }
  report.complete = finished && (!report.available || report.complete);
  return finished;
}

} // namespace matsen
