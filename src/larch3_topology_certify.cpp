#include <larch3/larch3_workspace.hpp>
#include <larch3/topology_certify.hpp>

#include "topology_certify_block_witness.hpp"
#include "topology_certify_intake.hpp"
#include "topology_certify_multiblock.hpp"
#include "topology_certify_plan.hpp"
#include "topology_certify_projection.hpp"

namespace matsen::larch3 {
namespace {

bool pin_literal(const graph& tree, const buffer<uint64_t>& names, memory_budget& memory, topology_bound_meter& work,
                 ogi::sha256_digest& digest, error& err) noexcept {
  constexpr char domain[]{"larch3-topology-certify-literal:v1"};
  uint64_t words{}, fields{}, bytes{};
  if (!checked_mul(tree.edges.size(), 4, fields) || !checked_add(fields, 4, words) ||
      !checked_add(words, names.size(), words))
    return fail(err, errc::overflow, 0, "literal witness topology pin overflows");
  for (const auto& edge : tree.edges) {
    if (!work.take() || !checked_mul(edge.mutation_count, 2, fields) || !checked_add(words, fields, words))
      return work.stop != topology_bound_stop::none ? false :
        fail(err, errc::overflow, edge.child, "literal witness mutation pin overflows");
  }
  if (!checked_mul(words, 8, bytes) || !checked_add(bytes, sizeof(domain), bytes) || bytes > __SIZE_MAX__)
    return fail(err, errc::overflow, 0, "literal witness pin extent overflows");
  buffer<uint8_t> payload{memory, true};
  if (!work.take(bytes) || !payload.resize(size_t(bytes), err)) return false;
  size_t offset{};
  for (const auto byte : domain) payload[offset++] = uint8_t(byte);
  const auto append = [&](uint64_t value) noexcept {
    for (unsigned i = 0; i < 8; ++i) { payload[offset++] = uint8_t(value); value >>= 8; }
  };
  append(tree.nodes.size()); append(tree.edges.size()); append(tree.root); append(names.size());
  for (const auto id : names) append(id);
  for (const auto& edge : tree.edges) {
    if (!work.take(0)) return false;
    append(edge.parent); append(edge.clade); append(edge.child); append(edge.mutation_count);
    for (uint64_t i = 0; i < edge.mutation_count; ++i) {
      const auto& mutation = tree.mutations[edge.mutation_begin + i];
      append(uint64_t(mutation.position)); append(uint64_t(tree.alleles[mutation.alleles_begin]));
    }
  }
  if (offset != payload.size() || !ogi::sha256({payload.data(), payload.size()}, digest))
    return fail(err, errc::invalid_graph, offset, "literal witness pin could not be sealed");
  return work.take(0);
}

struct certification_run {
  topology_bound_input input;
  memory_budget& memory;
  topology_bound_meter& work;
  topology_certify_certificate& proof;
  topology_certify_report& report;
  error& err;

  uint64_t share(uint64_t divisor) const noexcept {
    const auto value = work.limit / divisor;
    return value ? value : 1;
  }

  bool seal_lower(uint64_t lower) noexcept {
    auto& bracket = report.bracket;
    if (bracket.upper_available && lower > bracket.upper_bound)
      return fail(err, errc::invalid_graph, lower, "certified topology floor exceeds attainable score");
    if (!bracket.lower_available || lower > bracket.lower_bound) {
      bracket.lower_bound = lower;
      bracket.lower_available = true;
    }
    if (bracket.upper_available && bracket.lower_bound == bracket.upper_bound) {
      bracket.globally_optimal = true;
      work.stop = topology_bound_stop::optimum;
    }
    return true;
  }

  template<class Operation>
  bool phase(topology_certify_phase name, uint64_t allowance, Operation operation) noexcept {
    if (work.stop != topology_bound_stop::none) return false;
    report.phase = name;
    if (!work.take() || !proof.stages.reserve(proof.stages.size() + 1, err)) return false;
    const auto began = work.used;
    const auto global = work.limit;
    const auto remaining = global - work.used;
    if (!remaining) return work.take();
    const bool sliced = allowance < remaining;
    if (sliced) work.limit = work.used + allowance;
    const auto effective = work.limit;
    const bool okay = operation();
    work.limit = global;
    if (err.code != errc::none && err.code != errc::resource_limit) return false;
    if (err.code == errc::resource_limit) {
      if (work.stop == topology_bound_stop::none) work.stop = topology_bound_stop::memory_limit;
      err = {};
    }
    if (!proof.stages.push({name, work.stop, began, effective, work.used}, err)) return false;
    if (work.stop == topology_bound_stop::optimum) return true;
    if (work.stop == topology_bound_stop::none) {
      if (okay) return true;
      return fail(err, errc::invalid_graph, work.used, "topology certification stage returned without a stop reason");
    }
    report.stage_stop = work.stop;
    report.limited_phase = name;
    if (work.stop == topology_bound_stop::work_limit) ++report.stage_work_stops;
    if (work.stop == topology_bound_stop::memory_limit) ++report.stage_memory_stops;
    if ((sliced && work.stop == topology_bound_stop::work_limit) ||
        work.stop == topology_bound_stop::memory_limit) {
      work.stop = topology_bound_stop::none;
      return true;
    }
    return false;
  }

  bool cheap_bound() noexcept {
    auto measured = report.bracket;
    const auto lower = measured.lower_bound;
    const auto available = measured.lower_available;
    if (!prove_topology_bound(input, memory, work, proof.cheap, measured, err)) return false;
    if (measured.lower_available) report.bracket = measured;
    if (available && !seal_lower(lower)) return false;
    return true;
  }

  bool all_connectors() noexcept {
    const bool complete = prove_topology_connectors(input, nullptr, memory, work, proof.packing,
                                                    report.connector, err);
    auto& bracket = report.bracket;
    if (report.connector.steiner_complete &&
        (!bracket.upper_available || report.connector.steiner_floor < bracket.upper_bound)) {
      bracket.upper_available = true;
      bracket.upper_bound = report.connector.steiner_floor;
      bracket.actual_ua = 0;
      report.ua_available = false;
      report.incumbent = topology_incumbent_kind::connector;
      report.target_available = bracket.upper_bound != 0;
      report.target = report.target_available ? bracket.upper_bound - 1 : 0;
      if (bracket.lower_available && !seal_lower(bracket.lower_bound)) return false;
    }
    if (report.connector.available && !seal_lower(report.connector.lower)) return false;
    return complete;
  }

  bool all_mixed(const topology_certify_proposals& proposals) noexcept {
    const bool complete = prove_topology_mixed(input, nullptr, proposals, report.target_available,
                                               report.target, memory, work, proof.mixed, report.mixed, err);
    if (report.mixed.available && !seal_lower(report.mixed.lower)) return false;
    return complete;
  }

  bool multiblock(const buffer<topology_projected_block>& supplied, const uint64_t* scores,
                  topology_incumbent_kind witness) noexcept {
    const auto complete = prove_topology_multiblock(input, report.bracket.distinct_floor, supplied, scores, witness,
                                                    memory, work, proof.multiblock, report.multiblock, err);
    if (report.multiblock.available && !seal_lower(report.multiblock.lower)) return false;
    return complete;
  }

  bool complement_trial(const buffer<uint8_t>& complement, const topology_certify_proposals& proposals,
                         uint64_t id) noexcept {
    const auto began = work.used;
    buffer<uint8_t> retained_sites{memory, true};
    buffer<uint64_t> sites{memory}, packing{memory};
    topology_connector_report retained{};
    topology_mixed_report other{};
    topology_mixed_certificate other_proof{memory};
    if (!work.take(input.sites) || !retained_sites.resize(input.sites, err) ||
        !proof.trials.reserve(proof.trials.size() + 1, err)) return false;

    uint64_t base{};
    for (size_t i = 0; i < input.sites; ++i) {
      if (!work.take()) return false;
      retained_sites[i] = uint8_t(!complement[i]);
      if (!complement[i]) continue;
      if (!sites.push(i + 1, err)) return false;
      const auto& column = input.columns[i];
      unsigned states = column.reference_mask;
      if (!work.take(column.size)) return false;
      for (size_t j = 0; j < column.size; ++j) states |= column.deviations[j].mask;
      if (!checked_add(base, uint64_t(__builtin_popcount(states) - 1), base))
        return fail(err, errc::overflow, i + 1, "complement distinct-state floor overflows");
    }
    if (sites.empty() || sites.size() == input.sites) {
      if (id == 0) return fail(err, errc::malformed, 0, "topology projection must have two nonempty column domains");
      return true;
    }
    const bool connected = prove_topology_connectors(input, retained_sites.data(), memory, work, packing, retained, err);
    if (err.code != errc::none && err.code != errc::resource_limit) return false;
    bool mixed_complete{};
    if (connected && retained.available) {
      const auto& bracket = report.bracket;
      if (!bracket.upper_available || retained.lower < bracket.upper_bound) {
        const auto conditional = report.target_available && retained.lower <= report.target;
        const auto target = conditional ? report.target - retained.lower : 0;
        if (proposals.split_count && !conditional) {
          auto blocks_only = proposals;
          blocks_only.splits = nullptr;
          blocks_only.split_count = 0;
          mixed_complete = prove_topology_mixed(input, complement.data(), blocks_only, false, 0,
                                                 memory, work, other_proof, other, err);
          other.completed = false;
        } else {
          mixed_complete = prove_topology_mixed(input, complement.data(), proposals, conditional, target,
                                                 memory, work, other_proof, other, err);
        }
      } else {
        mixed_complete = true;
      }
    }
    if (err.code != errc::none && err.code != errc::resource_limit) return false;
    uint64_t total{};
    if (retained.available) {
      if (!other.available || base > other.lower) {
        other.available = true;
        other.lower = base;
      }
      if (!checked_add(retained.lower, other.lower, total))
        return fail(err, errc::overflow, id, "combined topology floor overflows");
    }
    const auto measured = topology_partition_trial{id, sites.size(), retained.lower, other.lower,
                                                    total, work.used - began, retained.available,
                                                    connected && mixed_complete && other.completed};
    if (!proof.trials.push(measured, err)) return false;
    report.partition_trials = proof.trials.size();
    if (retained.available && (proof.complement_sites.empty() || total > report.partition_lower)) {
      report.partition_lower = total;
      report.retained = retained;
      report.complement = other;
      proof.retained_packing = static_cast<buffer<uint64_t>&&>(packing);
      proof.complement_sites = static_cast<buffer<uint64_t>&&>(sites);
      proof.complement = static_cast<topology_mixed_certificate&&>(other_proof);
      if (!seal_lower(total)) return false;
    }
    return connected && (mixed_complete || !retained.available);
  }

  bool automatic_partition(uint64_t id) noexcept {
    buffer<uint8_t> complement{memory, true};
    bool usable{};
    if (!propose_topology_complement(input, id == 2, memory, work, complement, usable, err)) return false;
    if (usable) return complement_trial(complement, {}, id);
    if (!work.take(input.sites) || !complement.resize(input.sites, err)) return false;
    uint64_t active{};
    for (size_t i = 0; i < input.sites; ++i) {
      if (!work.take()) return false;
      const auto count = input.columns[i].size;
      if (!count) continue;
      ++active;
      // One comparison thins by coordinate, the other favors columns
      // shared by multiple observations and leaves singleton distinctions.
      if (id == 1 ? active % 4 == 0 : count > 1 && active % 3 == 0) complement[i] = 1;
    }
    return complement_trial(complement, {}, id);
  }
};

} // namespace

bool workspace::topology_certify(object_handle source, object_handle witness, const char* plan_path, uint64_t millis,
                                 memory_budget& memory, topology_bound_meter& work,
                                 topology_certify_certificate& proof, topology_certify_report& report,
                                 error& err) noexcept {
  using namespace topology_intake;
  report = {};
  err = {};
  auto& bracket = report.bracket;
  const auto started = clock_ns();
  bracket.work_limit = work.limit;
  bracket.bytes_limit = memory.limit();
  report.millis_limit = millis;
  const auto finish = [&](bool okay) noexcept {
    if (!okay && err.code == errc::resource_limit && work.stop == topology_bound_stop::none)
      work.stop = topology_bound_stop::memory_limit;
    const auto now = clock_ns();
    if (started && now >= started) report.elapsed_ns = now - started;
    bracket.work = work.used;
    bracket.work_limit = work.limit;
    bracket.peak_bytes = memory.peak() > report.chart_peak_bytes ? memory.peak() : report.chart_peak_bytes;
    bracket.stop = work.stop;
    if (!okay && work.stop != topology_bound_stop::none &&
        (err.code == errc::none || err.code == errc::resource_limit)) {
      err = {};
      return true;
    }
    if (!okay) bracket.lower_available = bracket.upper_available = bracket.globally_optimal = false;
    return okay;
  };
  if (!memory.limit() || memory.limit() == __UINT64_MAX__ || memory.current() || !work.limit ||
      work.limit == __UINT64_MAX__ || work.used || work.stop != topology_bound_stop::none || work.deadline_ns)
    return finish(fail(err, errc::invalid_graph, 0, "topology_certify requires unused finite WORK and BYTES"));
  if (millis) {
    uint64_t duration{};
    if (!started || !checked_mul(millis, 1000000, duration) || !checked_add(started, duration, work.deadline_ns))
      return finish(fail(err, errc::overflow, millis, "topology_certify deadline is unrepresentable"));
  }
  if (work.cancellation.stop_possible() && options_.cancellation.stop_possible() &&
      work.cancellation != options_.cancellation)
    return finish(fail(err, errc::invalid_graph, 0, "topology certification and workspace must share a cancellation token"));
  if (!work.cancellation.stop_possible()) work.cancellation = options_.cancellation;
  if (!work.take(0)) return finish(false);
  const auto* graph = graph_view(source, err);
  if (!graph) return finish(false);
  if (!witness.owner && (witness.slot != __UINT32_MAX__ || witness.generation))
    return finish(fail(err, errc::invalid_graph, 0, "invalid optional certification witness handle"));
  const auto* tree = witness.owner ? graph_view(witness, err) : nullptr;
  if (witness.owner && !tree) return finish(false);
  if (objects_[source.slot].kind == object_kind::anchored_fragment ||
      (tree && objects_[witness.slot].kind == object_kind::anchored_fragment))
    return finish(fail(err, errc::unsupported, 0, "topology certification requires whole Source and witness objects"));
  if (!admission(memory.limit(), false, err)) return finish(false);
  report.source_generation = source.generation;
  buffer<uint64_t> names{memory, true};
  buffer<topology_bound_column> columns{memory, true};
  uint64_t entries{};
  if (!collect_leaves(*graph, false, names, work, err) || !check_routes(*graph, memory, work, nullptr, nullptr, err) ||
      !census(*graph, names, columns, entries, memory, work, bracket, err)) return finish(false);
  certification_plan plan{memory};
  if (!read_certification_plan(plan_path, columns.size(), memory, work, plan, report, err)) return finish(false);

  if (tree) {
    report.phase = topology_certify_phase::witness;
    buffer<uint64_t> witness_names{memory, true};
    uint64_t total{}, ua{};
    if (!collect_leaves(*tree, true, witness_names, work, err) ||
        !same_observations(*graph, names, *tree, witness_names, work, err) ||
        !check_routes(*tree, memory, work, &total, &ua, err) ||
        !pin_literal(*tree, witness_names, memory, work, report.witness_sha256, err)) return finish(false);
    report.witness_generation = witness.generation;
    report.witness_pin_available = true;
    bracket.upper_available = report.ua_available = true;
    bracket.upper_bound = total;
    bracket.actual_ua = ua;
    report.incumbent = topology_incumbent_kind::witness;
  }

  buffer<topology_bound_deviation> deviations{memory, true};
  certification_run run{{columns.data(), columns.size(), names.size()}, memory, work, proof, report, err};
  const auto finish_optimum = [&]() noexcept {
    report.phase = topology_certify_phase::complete;
    report.completed = true;
    return finish(true);
  };
  if (bracket.upper_available) {
    report.target_available = bracket.upper_bound != 0;
    if (report.target_available) report.target = bracket.upper_bound - 1;
    if (!run.seal_lower(bracket.lower_bound)) return finish(false);
    if (bracket.globally_optimal) return finish_optimum();
  }
  if (!gather_columns(*graph, names, columns, entries, memory, deviations, work, err)) return finish(false);

  const bool small = bracket.leaves < 2048;
  const bool literal_source = graph->edges.size() == graph->nodes.size() - 1;
  // A checked literal incumbent at scale leaves the allowance for the proof.
  if (!tree || (!literal_source && small)) {
    const bool chart = run.phase(topology_certify_phase::chart, run.share(tree ? 8 : 2), [&]() noexcept {
      const auto okay = attain_topology_score(*graph, run.input, names.data(), memory, work, proof.choices,
                                                report.attained, report.chart_peak_bytes, err);
      if (report.attained.available && (!bracket.upper_available || report.attained.total < bracket.upper_bound)) {
        bracket.upper_available = true;
        bracket.upper_bound = report.attained.total;
        bracket.actual_ua = report.attained.actual_ua;
        report.ua_available = report.attained.ua_available;
        report.incumbent = topology_incumbent_kind::source;
        report.target_available = bracket.upper_bound != 0;
        report.target = report.target_available ? bracket.upper_bound - 1 : 0;
        if (!run.seal_lower(bracket.lower_bound)) return false;
      }
      const auto chart_stop = report.attained.chart_stop;
      if (okay && chart_stop != topology_bound_stop::none) {
        report.stage_stop = chart_stop;
        report.limited_phase = topology_certify_phase::chart;
        if (chart_stop == topology_bound_stop::work_limit) ++report.stage_work_stops;
        if (chart_stop == topology_bound_stop::memory_limit) ++report.stage_memory_stops;
      }
      return okay;
    });
    if (!chart) return finish(false);
    if (bracket.globally_optimal) return finish_optimum();
  }
  auto proposals = plan.proposals();
  if (!report.target_available && proposals.split_count) {
    proposals.splits = nullptr;
    proposals.split_count = 0;
  }
  const auto cheap = [&]() noexcept {
    return run.phase(topology_certify_phase::cheap, run.share(small ? 5 : 12), [&]() noexcept { return run.cheap_bound(); });
  };
  const bool counted_plan = !plan.count_blocks.empty();
  const bool count_only = counted_plan && plan.complement.empty() && !proposals.supplied;
  if (small && !count_only && !cheap()) return finish(false);
  if (bracket.globally_optimal) return finish_optimum();
  if (counted_plan || (!report.plan_available && bracket.active_sites > 1)) {
    buffer<uint64_t> scores{memory, true};
    auto score_witness = topology_incumbent_kind::none;
    const auto& attained = report.attained;
    if (attained.available && attained.total == bracket.upper_bound) {
      if (!run.phase(topology_certify_phase::multiblock, run.share(30), [&]() noexcept {
            return score_topology_block_selection(*graph, run.input, names.data(), proof.choices.data(),
                                                   proof.choices.size(), attained, memory, work, scores, err);
          })) return finish(false);
      if (!scores.empty()) score_witness = topology_incumbent_kind::source;
    }
    if (scores.empty() && tree && report.incumbent == topology_incumbent_kind::witness) {
      if (!run.phase(topology_certify_phase::multiblock, run.share(30), [&]() noexcept {
            return score_topology_block_literal(*tree, bracket.upper_bound, memory, work, scores, err);
          })) return finish(false);
      if (!scores.empty()) score_witness = topology_incumbent_kind::witness;
    }
    names = buffer<uint64_t>{memory, true};
    if (!run.phase(topology_certify_phase::multiblock, count_only ? work.limit : run.share(3), [&]() noexcept {
          return run.multiblock(plan.count_blocks, scores.data(), score_witness);
        })) return finish(false);
    if (bracket.globally_optimal) return finish_optimum();
    if (count_only) {
      report.completed = report.multiblock.complete;
      if (report.completed) report.phase = topology_certify_phase::complete;
      return finish(true);
    }
  } else {
    names = buffer<uint64_t>{memory, true};
  }
  if (!run.phase(topology_certify_phase::connectors, run.share(5), [&]() noexcept { return run.all_connectors(); }))
    return finish(false);
  if (bracket.globally_optimal) return finish_optimum();
  const auto portfolio = [&]() noexcept {
    for (uint64_t id = 1; id <= 2; ++id) {
      if (!run.phase(topology_certify_phase::partition, run.share(5), [&]() noexcept {
            return run.automatic_partition(id);
          })) return false;
      if (bracket.globally_optimal) break;
    }
    return true;
  };

  if (!plan.complement.empty()) {
    if (!run.phase(topology_certify_phase::partition, work.limit, [&]() noexcept {
          return run.complement_trial(plan.complement, proposals, 0);
        })) return finish(false);
    if (bracket.globally_optimal) return finish_optimum();
    if (!small && !cheap()) return finish(false);
  } else {
    if (!small && !proposals.supplied && !portfolio()) return finish(false);
    if (bracket.globally_optimal) return finish_optimum();
    if (!small && !cheap()) return finish(false);
    if (bracket.globally_optimal) return finish_optimum();
    if (!run.phase(topology_certify_phase::blocks, proposals.supplied ? work.limit : run.share(4), [&]() noexcept {
          return run.all_mixed(proposals);
        })) return finish(false);
    if (bracket.globally_optimal) return finish_optimum();
    if (small && !proposals.supplied && !portfolio()) return finish(false);
  }
  if (bracket.globally_optimal) return finish_optimum();
  if (!report.stage_work_stops && !report.stage_memory_stops &&
      (!report.multiblock.trials || report.multiblock.complete) &&
      (!plan.splits.size() || report.target_available)) {
    report.completed = true;
    report.phase = topology_certify_phase::complete;
  }
  return finish(true);
}

} // namespace matsen::larch3
