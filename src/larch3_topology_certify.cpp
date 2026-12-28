#include <larch3/larch3_workspace.hpp>
#include <larch3/topology_certify.hpp>

#include "larch3_topology_certify_combined.hpp"
#include "topology_certify_block_witness.hpp"
#include "topology_certify_intake.hpp"
#include "topology_certify_multiblock.hpp"
#include "topology_certify_plan.hpp"
#include "topology_certify_projection.hpp"
#include "topology_certify_verify.hpp"

namespace matsen::larch3 {
namespace {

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
      report.lower_phase = report.phase;
    }
    if (bracket.upper_available && bracket.lower_bound == bracket.upper_bound) {
      bracket.globally_optimal = true;
      work.stop = topology_bound_stop::optimum;
    }
    return true;
  }

  bool seal_score_only_upper(uint64_t score, topology_incumbent_kind incumbent) noexcept {
    auto& bracket = report.bracket;
    if (bracket.upper_available && score >= bracket.upper_bound) return true;
    if (bracket.lower_available && score < bracket.lower_bound)
      return fail(err, errc::invalid_graph, score, "attainable topology score is below the certified floor");
    if (incumbent == topology_incumbent_kind::refinement) {
      report.pre_refinement_target = report.target;
      report.pre_refinement_target_available = report.target_available;
    }
    bracket.upper_available = true;
    bracket.upper_bound = score;
    bracket.actual_ua = 0;
    report.ua_available = false;
    report.incumbent = incumbent;
    report.target_available = score != 0;
    report.target = report.target_available ? score - 1 : 0;
    return !bracket.lower_available || seal_lower(bracket.lower_bound);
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
    const auto started = clock_ns();
    const auto previous_peak = memory.begin_peak_window();
    const bool okay = operation();
    auto stage_peak = memory.end_peak_window(previous_peak);
    if (name == topology_certify_phase::chart && report.chart_peak_bytes > stage_peak)
      stage_peak = report.chart_peak_bytes;
    const auto ended = clock_ns();
    const auto elapsed = started && ended >= started ? ended - started : 0;
    work.limit = global;
    if (err.code != errc::none && err.code != errc::resource_limit) return false;
    if (err.code == errc::resource_limit) {
      if (work.stop == topology_bound_stop::none) work.stop = topology_bound_stop::memory_limit;
      err = {};
    }
    const auto& bracket = report.bracket;
    if (!proof.stages.push({name, work.stop, began, effective, work.used, elapsed, stage_peak,
                            bracket.lower_bound, bracket.lower_available}, err)) return false;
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
    if (measured.lower_available && (!available || measured.lower_bound > lower)) report.lower_phase = report.phase;
    if (measured.lower_available) report.bracket = measured;
    if (available && !seal_lower(lower)) return false;
    return true;
  }

  bool all_connectors() noexcept {
    const bool complete = prove_topology_connectors(input, nullptr, memory, work, proof.packing,
                                                    report.connector, err);
    if (report.connector.steiner_complete &&
        !seal_score_only_upper(report.connector.steiner_floor, topology_incumbent_kind::connector)) return false;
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
                  topology_incumbent_kind witness, topology_width_candidates* widths,
                  topology_starter starter = topology_starter::classic) noexcept {
    const auto complete = prove_topology_multiblock(input, report.bracket.distinct_floor, supplied, scores, witness,
                                                    memory, work, proof.multiblock, report.multiblock, err, widths,
                                                    proof.combined && proof.combined->method == lower_method::witness_blocks,
                                                    starter);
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
    topology_certify_detail::topology_complement_report components{};
    buffer<topology_certify_detail::topology_complement_component> component_rows{memory};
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
    if (connected && retained.available && id >= 3 && !proposals.supplied && proof.combined && proof.combined->enabled) {
      if (!topology_certify_detail::prove_topology_complement_components(input, complement.data(), memory,
          work, component_rows, components, err) && err.code != errc::none && err.code != errc::resource_limit)
        return false;
      if (components.complete) {
        uint64_t baseline{}, rows_work{};
        if (components.singleton_floor != base ||
            !checked_add(base, components.cover_floor, baseline) ||
            !checked_mul(component_rows.size(), 24, rows_work))
          return fail(err, errc::invalid_graph, id, "complement component accounting mismatch");
        if (!work.take(rows_work) || !work.take(16)) return false;
        other.available = other.completed = other.cover_complete = true;
        other.residual_floor = base;
        other.cover_floor = components.cover_floor;
        other.initial_lower = other.conditional_lower = other.lower = baseline;
        other.partitions = components.groups;
        other.conflicts = components.conflict_edges;
        mixed_complete = true;
      }
    }
    if (!components.complete && connected && retained.available && work.stop == topology_bound_stop::none &&
        err.code == errc::none) {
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
      if (!checked_add(retained.lower, components.complete ? components.lower : other.lower, total))
        return fail(err, errc::overflow, id, "combined topology floor overflows");
    }
    const auto measured = topology_partition_trial{id, sites.size(), retained.lower,
                                                    components.complete ? components.lower : other.lower,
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
      if (proof.combined) {
        proof.combined->complement_components = components;
        proof.combined->complement_component_rows = static_cast<decltype(component_rows)&&>(component_rows);
        proof.combined->complement_components_sealed = components.complete;
      }
      if (!seal_lower(total)) return false;
    }
    return connected && (mixed_complete || !retained.available);
  }

  bool automatic_partition(uint64_t id) noexcept {
    buffer<uint8_t> complement{memory, true};
    bool usable{};
    if (id > 2) {
      if (!propose_topology_complement_full(input, id == 4, memory, work, complement, usable, err)) return false;
      return !usable || complement_trial(complement, {}, id);
    }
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

  // Keep the entire sealed recipe independent of the current proposal.
  // A stopped second pass must not alter any row of the previous proof.
  bool shell_trial(const buffer<uint64_t>& sites,
                   const buffer<topology_certify_detail::topology_shell_group>& groups,
                   uint64_t radius, buffer<uint64_t>* exposure = nullptr) noexcept {
    using namespace topology_certify_detail;
    topology_shell_report candidate{};
    if (!prove_topology_shells(input, sites.data(), sites.size(), groups.data(), groups.size(), radius,
                               memory, work, candidate, err, exposure)) return false;
    if (!candidate.complete)
      return fail(err, errc::invalid_graph, 0, "shell calculation did not seal");
    auto& combined = *proof.combined;
    if (combined.shell.complete && candidate.lower <= combined.shell.lower) return true;
    if (!report.plan_available && candidate.lower <= report.bracket.lower_bound) return true;
    buffer<uint64_t> kept_sites{memory};
    buffer<topology_shell_group> kept_groups{memory};
    if (!work.take(16) || !kept_sites.reserve(sites.size(),err) || !kept_groups.reserve(groups.size(),err))
      return false;
    for (const auto site : sites)
      if (!work.take(4) || !kept_sites.push(site,err)) return false;
    for (const auto& group : groups)
      if (!work.take(6) || !kept_groups.push(group,err)) return false;
    if (!seal_lower(candidate.lower)) return false;
    combined.shell_sites = static_cast<decltype(kept_sites)&&>(kept_sites);
    combined.shell_groups = static_cast<decltype(kept_groups)&&>(kept_groups);
    combined.shell_radius = radius;
    combined.shell = candidate;
    return true;
  }

  bool supplied_shells(const certification_plan& plan) noexcept {
    buffer<uint64_t> sites{memory,true};
    for (size_t s = 0; s < plan.complement.size(); ++s) {
      if (!work.take()) return false;
      if (plan.complement[s] && !sites.push(s + 1,err)) return false;
    }
    return shell_trial(sites, plan.shell_groups, plan.shell_radius);
  }

  bool expand_shell_complement(const buffer<uint64_t>& previous, const buffer<uint64_t>& exposure,
                               buffer<uint64_t>& trial) noexcept {
    using namespace topology_certify_detail;
    if (exposure.size() != input.sites)
      return fail(err,errc::invalid_graph,0,"missing shell exposure coordinates");
    buffer<topology_shell_group> groups{memory,true};

    // Propose moving low-exposure sites to the complement. This heuristic
    // has no proof authority. Reprice both sides after every exchange.
    buffer<uint8_t> selected{memory,true};
    buffer<uint64_t> pool{memory,true};
    if (!work.take(input.sites) || !selected.resize(input.sites,err)) return false;
    if (!work.take(previous.size())) return false;
    for (const auto site : previous) selected[site-1] = 1;
    for (size_t s = 0; s < input.sites; ++s) {
      if (!work.take()) return false;
      const auto& column = input.columns[s];
      unsigned states = column.reference_mask;
      if (!work.take(column.size)) return false;
      for (size_t j = 0; j < column.size; ++j) states |= column.deviations[j].mask;
      const auto floor = uint64_t(__builtin_popcount(states) - 1);
      if (!selected[s] && (!floor || exposure[s] > floor)) continue;
      if (floor > 1) selected[s] = 1;
      if (!pool.push(s + 1,err)) return false;
    }
    if (pool.size() == previous.size()) return true;
    if (!select_topology_shell_groups(input,pool.data(),pool.size(),memory,work,groups,err)) return false;
    for (const auto& group : groups) {
      if (!work.take(3)) return false;
      selected[group.left-1] = selected[group.right-1] = 1;
      if (group.third) selected[group.third-1] = 1;
    }
    for (const auto site : pool)
      if (!work.take() || (selected[site-1] && !trial.push(site,err))) return false;
    if (trial.size() == previous.size() || trial.size() == input.sites) trial.clear();
    return true;
  }

  bool automatic_shells() noexcept {
    using namespace topology_certify_detail;
    if (proof.complement_sites.size() >= input.sites) return true;
    buffer<topology_shell_group> groups{memory,true};
    buffer<uint64_t> exposure{memory,true}, current{memory,true};
    // Exposure requires a second all-pairs pass. On a tight allowance
    // prioritize a complete packing over proposals for a further pass.
    uint64_t estimate{};
    const auto n = report.retained.genomes;
    if (!checked_mul(n,n,estimate) || !checked_mul(estimate,5,estimate)) estimate = UINT64_MAX;
    for (unsigned round = 0; round < 3; ++round) {
      bool sealed{}, measured{};
      const auto began = work.used;
      if (!phase(topology_certify_phase::partition,work.limit,[&]() noexcept {
        if (round) {
          buffer<uint64_t> next{memory,true};
          if (!expand_shell_complement(round == 1 ? proof.complement_sites : current,exposure,next)) return false;
          if (next.empty()) return true;
          current = static_cast<decltype(current)&&>(next);
        }
        const auto& sites = round ? current : proof.complement_sites;
        if (!select_topology_shell_groups(input,sites.data(),sites.size(),memory,work,groups,err)) return false;
        measured = round < 2 && work.limit - work.used >= estimate;
        sealed = shell_trial(sites,groups,12,measured ? &exposure : nullptr);
        return sealed;
      })) return false;
      if (report.bracket.globally_optimal) return true;
      if (!sealed || !measured) break;
      estimate = work.used - began;
    }
    // Try the opposite direction on the best sealed recipe. A failed
    // proposal, allocation or interrupted scan cannot replace its receipt.
    const auto& best = *proof.combined;
    if (!best.shell.complete || best.shell_sites.empty()) return true;
    buffer<uint64_t> restored{memory,true};
    bool retry{};
    if (!phase(topology_certify_phase::partition,work.limit,[&]() noexcept {
      if (!propose_topology_shell_restoration(input,best.shell_sites.data(),best.shell_sites.size(),
            best.shell_groups.data(),best.shell_groups.size(),memory,work,restored,err)) return false;
      if (restored.size() >= best.shell_sites.size()) return true;
      if (!select_topology_shell_groups(input,restored.data(),restored.size(),memory,work,groups,err)) return false;
      const bool measure = (work.limit - work.used) / 2 >= estimate;
      if (!shell_trial(restored,groups,12,measure ? &exposure : nullptr)) return false;
      retry = measure;
      return true;
    })) return false;
    if (!retry || report.bracket.globally_optimal) return true;
    // Restoration can make additional conflicts affordable. One last
    // expansion uses fresh exposures on this particular restored basis.
    return phase(topology_certify_phase::partition,work.limit,[&]() noexcept {
      buffer<uint64_t> next{memory,true};
      if (!expand_shell_complement(restored,exposure,next)) return false;
      if (next.empty()) return true;
      return select_topology_shell_groups(input,next.data(),next.size(),memory,work,groups,err) &&
             shell_trial(next,groups,12);
    });
  }
};

} // namespace

bool workspace::topology_verify(object_handle source, object_handle witness, const char* source_name,
                                const char* receipt, uint64_t millis, memory_budget& memory,
                                topology_bound_meter& work, topology_receipt_verification& report,
                                error& err, topology_site_prices* prices) noexcept {
  if (prices) prices->denominator = 0;
  report = {};
  err = {};
  if (!source_name || !receipt || !*receipt || !work.limit || work.limit == UINT64_MAX || work.used ||
      work.stop != topology_bound_stop::none || work.deadline_ns || !memory.limit() ||
      memory.limit() == UINT64_MAX || memory.current())
    return fail(err, errc::invalid_graph, 0, "topology_verify requires a receipt and unused finite limits");
  if (millis) {
    const auto now = clock_ns();
    uint64_t duration{};
    if (!now || !checked_mul(millis, 1'000'000, duration) || !checked_add(now, duration, work.deadline_ns))
      return fail(err, errc::overflow, millis, "topology_verify deadline is unrepresentable");
  }
  if (work.cancellation.stop_possible() && options_.cancellation.stop_possible() &&
      work.cancellation != options_.cancellation)
    return fail(err, errc::invalid_graph, 0, "topology verification and workspace must share a cancellation token");
  if (!work.cancellation.stop_possible()) work.cancellation = options_.cancellation;
  const auto* graph = graph_view(source, err);
  if (!graph) return false;
  if (!witness.owner && (witness.slot != UINT32_MAX || witness.generation))
    return fail(err, errc::invalid_graph, 0, "invalid optional verification witness handle");
  const auto* tree = witness.owner ? graph_view(witness, err) : nullptr;
  if (witness.owner && !tree) return false;
  if (objects_[source.slot].kind == object_kind::anchored_fragment ||
      (tree && objects_[witness.slot].kind == object_kind::anchored_fragment))
    return fail(err, errc::unsupported, 0, "topology verification requires whole Source and witness objects");
  if (!admission(memory.limit(), false, err)) return false;
  return verify_topology_receipt_file(*graph, tree, receipt, source_name, nullptr, memory, work, report, err, prices);
}

bool workspace::topology_certify(object_handle source, object_handle witness, const char* plan_path, uint64_t millis,
                                 memory_budget& memory, topology_bound_meter& work,
                                 topology_certify_certificate& proof, topology_certify_report& report,
                                 error& err) noexcept {
  using namespace topology_intake;
  report = {};
  err = {};
  if (proof.combined) proof.combined->enabled = plan_path == nullptr;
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
  const auto sealed = clock_ns();
  if (started && sealed >= started) report.first_floor_ns = sealed - started;
  report.intake_peak_bytes = memory.peak();
  certification_plan plan{memory};
  if (!read_certification_plan(plan_path, columns.size(), names.size(), memory, work, plan, report, err)) return finish(false);
  auto* combined = proof.combined;
  if (combined && plan.version != 1) combined->enabled = true;
  else combined = nullptr;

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
    if (combined) combined->feedback.intake = work.used;
    // A refresh carries the checked TREE and the observation census only.
    // Stop before any grammar probes, score chart or stronger lower search.
    if (combined && combined->witness_only && !plan_path) return finish(true);
  }
  if (!gather_columns(*graph, names, columns, entries, memory, deviations, work, err)) return finish(false);

  // Discovery buys one different proof from scratch. In particular, the
  // incumbent lower never becomes a cutoff premise. The ordinary verifier
  // reconstructs all unlisted singleton columns, blocks and global credits.
  if (combined && combined->method != lower_method::ordinary && !plan_path && tree) {
    auto& feedback = combined->feedback;
    if (combined->method == lower_method::cover) {
      if (!run.phase(topology_certify_phase::blocks, work.limit, [&]() noexcept {
            return run.all_mixed({});
          })) return finish(false);
    } else if (combined->method == lower_method::complement) {
      // The large-panel default tries cut 3 first. Give the alternate
      // genome-preserving projection first use of the available work.
      if (!run.phase(topology_certify_phase::partition, run.share(2), [&]() noexcept {
            return run.automatic_partition(4);
          })) return finish(false);
      if (!bracket.globally_optimal && combined->complement_components_sealed &&
          !run.automatic_shells()) return finish(false);
    } else if (combined->method == lower_method::witness_blocks) {
      // Price only the columns where W pays more than the intrinsic
      // floor. All remaining columns keep their singleton credit.
      buffer<topology_projected_block> blocks{memory, true};
      buffer<uint64_t> scores{memory, true};
      const bool wide = bracket.active_sites > 3000 || bracket.leaves > 512;
      feedback.shortlist = wide ? 24 : 128;
      feedback.width = wide ? 8 : 12;
      if (!run.phase(topology_certify_phase::multiblock, work.limit, [&]() noexcept {
            if (!score_topology_block_literal(*tree, bracket.upper_bound, memory, work, scores, err) ||
                !propose_excess_blocks(run.input, scores.data(), feedback.shortlist, feedback.width,
                                       memory, work, blocks, err)) return false;
            feedback.blocks = blocks.size();
            return blocks.empty() || run.multiblock(blocks, scores.data(), topology_incumbent_kind::witness, nullptr);
          })) return finish(false);
    } else {
      // A low-budget run can spend the entire multiblock slice proposing
      // the first partition. Limit sampled columns using the measured
      // sparse input size, then send disjoint blocks straight to the
      // structural checker. The proposer supplies no lower credit itself.
      buffer<topology_projected_block> blocks{memory, true};
      feedback.width = topology_block_schedule_width(1);
      if (!run.phase(topology_certify_phase::multiblock, run.share(3), [&]() noexcept {
            const auto debit = __uint128_t{entries} * 2 + __uint128_t{bracket.active_sites} * 10 + 1;
            const auto count = (work.limit - work.used) / debit;
            feedback.shortlist = count > 128 ? 128 : count ? uint64_t(count) : 1;
            return propose_topology_blocks(run.input, 1, nullptr, memory, work,
                                           blocks, err, feedback.shortlist);
          })) return finish(false);
      feedback.blocks = blocks.size();
      // A stopped proposal leaves the empty (singleton) partition.
      // Keep time for the integer surplus after structural checks.
      const auto remaining = work.limit - work.used;
      if (!run.phase(topology_certify_phase::structure, remaining - remaining / 5, [&]() noexcept {
            const auto done = build_certification_structure(run.input, plan, blocks, memory, work, *combined, err);
            return (!combined->structure_sealed || run.seal_lower(combined->structure.intrinsic)) && done;
          })) return finish(false);
      if (!bracket.globally_optimal && combined->structure_sealed &&
          !run.phase(topology_certify_phase::surplus, work.limit, [&]() noexcept {
            const auto done = solve_certification_surplus(memory, work, *combined, err);
            return (!combined->surplus_sealed || run.seal_lower(combined->surplus.report.lower)) && done;
          })) return finish(false);
    }
    return bracket.globally_optimal ? finish_optimum() : finish(true);
  }

  const bool small = bracket.leaves < 2048;
  const bool automatic = combined && (!plan.version || plan.discover);
  if (automatic && !report.plan_available && combined->grammar) {
    auto& grammar = *combined->grammar;
    // Both nomination and the optional advisory pass use bounded slices
    // of this call's allowance. The ordinary producer has neither cost.
    if (!run.phase(topology_certify_phase::cutoff, run.share(100), [&]() noexcept {
          const auto before = work.used;
          const auto okay = offer_grammar_cuts(*graph, names, run.input, plan, grammar, memory, work, err);
          grammar.nomination_work = work.used - before;
          grammar.truncated |= !okay;
          return okay;
        })) return finish(false);
    if (!grammar.offered.empty() &&
        !run.phase(topology_certify_phase::cutoff, run.share(32), [&]() noexcept {
          const auto target = report.target_available ? report.target : bracket.lower_bound;
          const auto before = work.used;
          const auto okay = probe_grammar_cuts(run.input, target, grammar, memory, work, err);
          grammar.probe_work = work.used - before;
          return okay;
        })) return finish(false);
  }
  const bool projection_first = automatic && bracket.leaves > 4096 && plan.complement.empty();
  // Large active panels need their rank/occurrence partition before the
  // more speculative whole-domain searches. Keep the explicit plan,
  // grammar-guided and small-budget schedules independent of this policy.
  const auto width_storage_available = [&]() noexcept {
    return bracket.active_sites <= (memory.limit() - memory.current()) /
        (8 * 2 * topology_projected_block::capacity * sizeof(topology_projected_block));
  };
  const auto starter = resolve_topology_starter(proof.starter,
      automatic && !report.plan_available && !combined->grammar &&
      topology_structure_starter(bracket.leaves, bracket.active_sites, work.limit) && width_storage_available());
  const bool structure_first = starter != topology_starter::classic;
  const auto capped = [&](uint64_t allowance, uint64_t ceiling) noexcept {
    return structure_first && allowance > ceiling ? ceiling : allowance;
  };
  if (projection_first && !run.phase(topology_certify_phase::partition, run.share(5),
                                     [&]() noexcept { return run.automatic_partition(3); })) return finish(false);
  if (bracket.globally_optimal) return finish_optimum();
  const auto cheap = [&]() noexcept {
    const auto allowance = capped(run.share(projection_first ? 64 : combined ? 16 : small ? 5 : 12), 32'000'000);
    return run.phase(topology_certify_phase::cheap, allowance, [&]() noexcept { return run.cheap_bound(); });
  };
  if (combined && !cheap()) return finish(false);
  if (bracket.globally_optimal) return finish_optimum();
  const bool literal_source = graph->edges.size() == graph->nodes.size() - 1;
  // A checked literal incumbent at scale leaves the allowance for the proof.
  if (!tree || (!literal_source && small)) {
    const bool chart = run.phase(topology_certify_phase::chart,
                                run.share(projection_first ? 4 : combined ? tree ? 12 : 5 : tree ? 8 : 2), [&]() noexcept {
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
  if (plan.shell_radius) {
    if (!combined) return finish(fail(err,errc::unsupported,0,"shell plan requires a combined certificate"));
    if (!run.phase(topology_certify_phase::partition, work.limit, [&]() noexcept {
          return run.supplied_shells(plan);
        })) return finish(false);
    return bracket.globally_optimal ? finish_optimum() : finish(true);
  }
  // When the large-data projection has sealed a complementary proof, use
  // the remaining scale allowance on the other genome-preserving cut.
  // Dense named-cut banks grow across both the rank and column axes here.
  if (projection_first && combined->complement_components_sealed && !report.plan_available) {
    if (!run.phase(topology_certify_phase::partition, run.share(8), [&]() noexcept {
          return run.automatic_partition(4);
        })) return finish(false);
    if (bracket.globally_optimal) return finish_optimum();
    if (!run.automatic_shells()) return finish(false);
    if (bracket.globally_optimal) return finish_optimum();
    return finish(true);
  }
  auto proposals = plan.proposals();
  if (!report.target_available && proposals.split_count) {
    proposals.splits = nullptr;
    proposals.split_count = 0;
  }
  const bool counted_plan = !combined && !plan.count_blocks.empty();
  const bool count_only = counted_plan && plan.complement.empty() && !proposals.supplied;
  if (!combined && small && !count_only && !cheap()) return finish(false);
  if (bracket.globally_optimal) return finish_optimum();
  if (combined && (!plan.version || plan.discover) && !run.phase(topology_certify_phase::cutoff, run.share(40),
        [&]() noexcept { return offer_certification_source_cuts(*graph, names, plan, memory, work, err); }))
    return finish(false);
  buffer<uint64_t> scores{memory, true};
  topology_width_candidates widths{};
  // Only the automatic medium-panel schedules span the full width menu.
  // Budget one block per active site per width for each saved buffer,
  // limiting that estimate to one eighth of the remaining memory.
  const bool compare_widths = automatic && !report.plan_available && bracket.leaves <= 1024 &&
      bracket.active_sites >= topology_projected_block::capacity &&
      (structure_first || run.share(32) >= 100'000'000) && width_storage_available();
  if (counted_plan || (!report.plan_available && bracket.active_sites > 1)) {
    auto score_witness = topology_incumbent_kind::none;
    const auto& attained = report.attained;
    // In a shared DAG the chart can select the same derivation for
    // different witnesses tied on TOTAL. Give each checked W a chance
    // to seed its own block partition. The verifier still checks the
    // resulting blocks against the unmodified observation basis.
    const bool literal = tree && report.incumbent == topology_incumbent_kind::witness;
    const bool prefer_literal = literal && combined && combined->prefer_literal;
    const auto score_literal = [&]() noexcept {
      if (!run.phase(topology_certify_phase::multiblock, run.share(30), [&]() noexcept {
            return score_topology_block_literal(*tree, bracket.upper_bound, memory, work, scores, err);
          })) return false;
      if (!scores.empty()) score_witness = topology_incumbent_kind::witness;
      return true;
    };
    if (prefer_literal && !score_literal()) return finish(false);
    if (scores.empty() && attained.available && attained.total == bracket.upper_bound) {
      if (!run.phase(topology_certify_phase::multiblock, run.share(30), [&]() noexcept {
            return score_topology_block_selection(*graph, run.input, names.data(), proof.choices.data(),
                                                   proof.choices.size(), attained, memory, work, scores, err);
          })) return finish(false);
      if (!scores.empty()) score_witness = topology_incumbent_kind::source;
    }
    if (scores.empty() && literal && !prefer_literal && !score_literal()) return finish(false);
    names = buffer<uint64_t>{memory, true};
      if (!run.phase(topology_certify_phase::multiblock, count_only ? work.limit :
                       capped(run.share(projection_first ? 30 : combined ? 5 : 3), 600'000'000), [&]() noexcept {
          buffer<topology_projected_block> empty{memory, true};
          return run.multiblock(combined ? empty : plan.count_blocks, scores.data(), score_witness,
                                compare_widths ? &widths : nullptr, starter);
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
  // Price a disjoint directed-cut partition before the expensive charts.
  // An early equality can finish now. Otherwise let the ordinary search
  // retain its own target throughout, including its cutoff transcripts.
  dicut_certificate directed{memory};
  const auto publish_directed = [&]() noexcept {
    if (!combined || directed.blocks.empty() || directed.lower <= bracket.lower_bound) return true;
    directed.prior = bracket.lower_bound;
    if (!run.seal_lower(directed.lower)) return false;
    combined->directed = static_cast<dicut_certificate&&>(directed);
    return true;
  };
  // Leave very short startup pilots to the existing partition search.
  // A partial graph build alone provides no reusable cut or checkpoint.
  const auto dicut_work = capped(run.share(4), 240'000'000);
  const bool small_partition = !report.plan_available && bracket.active_sites >= 2 &&
      bracket.active_sites <= 128 && dicut_work >= 250'000 * bracket.active_sites;
  const auto* nominated = plan.discover && !plan.count_blocks.empty() ? &plan.count_blocks : nullptr;
  if (automatic && (small_partition || nominated) && !combined->shell.complete &&
      !run.phase(topology_certify_phase::multiblock, dicut_work, [&]() noexcept {
        auto& stats = combined->directed_search;
        const auto began = work.used;
        const bool ok = discover_dicut_partition(run.input, bracket.distinct_floor, memory, work,
                                                  directed, stats, err, nominated);
        stats.work = work.used - began;
        if (!ok) return false;
        return !bracket.upper_available || directed.lower < bracket.upper_bound || publish_directed();
      })) return finish(false);
  if (bracket.globally_optimal) return finish_optimum();
  if (!run.phase(topology_certify_phase::connectors, capped(run.share(combined ? 12 : 5), 32'000'000),
                 [&]() noexcept { return run.all_connectors(); }))
    return finish(false);
  if (bracket.globally_optimal) return finish_optimum();
  const auto portfolio = [&]() noexcept {
    for (uint64_t trial = 0; trial < 2; ++trial) {
      const auto id = projection_first && trial == 0 ? uint64_t{4} : trial + 1;
      if (!run.phase(topology_certify_phase::partition, capped(run.share(combined ? 16 : 5), 32'000'000), [&]() noexcept {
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
    if (!combined && !small && !cheap()) return finish(false);
  } else {
    if (!combined && !small && !proposals.supplied && !portfolio()) return finish(false);
    if (bracket.globally_optimal) return finish_optimum();
    if (!combined && !small && !cheap()) return finish(false);
    if (bracket.globally_optimal) return finish_optimum();
    // At scale a productive projection already covers the full set of
    // coordinates. Spend the next allowance on other projection or
    // structural proofs when the whole-domain conflict menu is too large.
    if ((!projection_first || !report.retained.available) &&
        !run.phase(topology_certify_phase::blocks, proposals.supplied && !combined ? work.limit :
                                          capped(run.share(combined ? 10 : 4), 32'000'000), [&]() noexcept {
            return run.all_mixed(proposals);
          })) return finish(false);
    if (bracket.globally_optimal) return finish_optimum();
    if (!combined && small && !proposals.supplied && !portfolio()) return finish(false);
  }
  if (bracket.globally_optimal) return finish_optimum();
  if (combined) {
    const auto refine = [&](const topology_mixed_certificate* legacy, uint64_t target, size_t attempt) noexcept {
      return run.phase(topology_certify_phase::refinement, run.share(5), [&]() noexcept {
        const auto finished = refine_certification_cutoff(run.input, legacy, target, attempt, memory, work, *combined, err);
        if (!combined->refinement_sealed) return finished;
        const auto& refinement = combined->refinement;
        if (refinement.target_excluded && !run.seal_lower(target + 1)) return false;
        if (!legacy && refinement.chart && refinement.complete && refinement.minimum_available &&
            !run.seal_score_only_upper(refinement.minimum, topology_incumbent_kind::refinement)) return false;
        return finished;
      });
    };
    if (bracket.leaves <= 64 && report.target_available && !proof.mixed.splits.empty()) {
      if (!refine(&proof.mixed, report.target, 0)) return finish(false);
      if (bracket.globally_optimal) return finish_optimum();
    }

    buffer<topology_projected_block> seed{memory, true}, refined{memory, true}, counted{memory, true};
    topology_repartition_report counted_changes{};
    if (structure_first && widths.primary) {
      // Price the original counted winner alongside its challengers. A
      // stronger metric seed becomes the first partition to certify. The
      // independent multiblock proof still owns the original counted floor.
      topology_width_candidates::entry* selected{};
      if (!run.phase(topology_certify_phase::repartition, capped(run.share(12), 180'000'000), [&]() noexcept {
            return select_topology_width(run.input, widths, report.multiblock.lower, memory, work,
                                         selected, err, true);
          })) return finish(false);
      if (selected) seed = static_cast<decltype(seed)&&>(selected->blocks);
      widths = topology_width_candidates{};
    }
    if (plan.count_blocks.empty() && !proof.multiblock.blocks.empty()) {
      if (!run.phase(topology_certify_phase::repartition, capped(run.share(automatic ? 8 : 12), 8'000'000), [&]() noexcept {
            if (seed.empty()) {
              if (!work.take(proof.multiblock.blocks.size()) || !seed.reserve(proof.multiblock.blocks.size(), err))
                return false;
              for (const auto& entry : proof.multiblock.blocks)
                if (!seed.push(entry.block, err)) return false;
            }
            if (!work.take(seed.size()) || !refined.reserve(seed.size(), err)) return false;
            for (const auto& block : seed)
              if (!refined.push(block, err)) return false;
            if (structure_first) return true;
            return refine_topology_partition(run.input, scores.data(), memory, work, refined, combined->partition, err);
          })) return finish(false);
      // Narrow portfolios can afford to carry both cheap and metric
      // exchange paths through the stronger structural proof.
      if (!structure_first && automatic && seed.size() > 1 && seed.size() <= 32 &&
          !run.phase(topology_certify_phase::repartition, run.share(12), [&]() noexcept {
            if (!work.take(seed.size()) || !counted.resize(seed.size(), err)) return false;
            for (size_t i = 0; i < seed.size(); ++i) counted[i] = seed[i];
            return refine_topology_partition(run.input, scores.data(), memory, work, counted, counted_changes, err,
                                             topology_repartition_pricing::counted);
          })) return finish(false);
    }
    if (!compare_widths && !structure_first) scores = buffer<uint64_t>{memory, true};
    const auto& original_partition = plan.count_blocks.empty() ? seed : plan.count_blocks;
    const auto structural_lower = [](const topology_certify_combined& candidate) noexcept {
      if (candidate.surplus_sealed) return candidate.surplus.report.lower;
      return candidate.structure_sealed ? candidate.structure.intrinsic : uint64_t{};
    };
    const auto check_partition = [&](const buffer<topology_projected_block>& partition,
                                     topology_certify_combined& candidate, uint64_t allowance,
                                     bool primary) noexcept {
      if (!run.phase(topology_certify_phase::structure, allowance, [&]() noexcept {
            const auto finished = build_certification_structure(run.input, plan, partition, memory, work, candidate, err);
            return (!primary || !candidate.structure_sealed || run.seal_lower(candidate.structure.intrinsic)) && finished;
          })) return false;
      if (bracket.globally_optimal || !candidate.structure_sealed) return true;
      return run.phase(topology_certify_phase::surplus, capped(run.share(12), 100'000'000), [&]() noexcept {
        const auto finished = solve_certification_surplus(memory, work, candidate, err);
        return (!primary || !candidate.surplus_sealed || run.seal_lower(candidate.surplus.report.lower)) && finished;
      });
    };
    const auto primary_work = structure_first ? capped(run.share(3), 1'250'000'000)
                                              : run.share(plan.version == 2 ? 2 : 4);
    if (!check_partition(original_partition, *combined, primary_work, true))
      return finish(false);
    if (bracket.globally_optimal) return finish_optimum();
    if (structure_first && !refined.empty()) {
      // Never spend a full exchange allowance before sealing the initial
      // checked bank. Leave room to rebuild a successful challenger, do
      // the surplus solve and establish the weighted premises afterwards.
      const auto left = work.limit - work.used;
      const auto reserve = left / 3 < 1'250'000'000 ? left / 3 : 1'250'000'000;
      const auto amount = left > reserve + 400'000'000 ? left - reserve - 400'000'000 : 0;
      if (amount >= 100'000'000 &&
          !run.phase(topology_certify_phase::repartition, capped(amount, 2'400'000'000), [&]() noexcept {
            return refine_topology_partition(run.input, scores.data(), memory, work, refined, combined->partition, err);
          })) return finish(false);
    }
    const auto compare_partition = [&](const buffer<topology_projected_block>& partition,
                                       const topology_repartition_report& changes,
                                       bool new_seed = false) noexcept {
      if (!automatic || (!new_seed && !changes.swaps && !changes.merges && !changes.cycles)) return true;
      topology_certify_combined alternative{memory};
      const auto left = work.limit - work.used;
      const auto allowance = structure_first ? capped(left > 300'000'000 ? left - 300'000'000 : 1,
                                                      1'250'000'000) : run.share(4);
      const auto finished = check_partition(partition, alternative, allowance, false);
      const auto candidate_floor = structural_lower(alternative);
      if (err.code == errc::none && alternative.structure_sealed &&
          (!combined->structure_sealed || candidate_floor > structural_lower(*combined))) {
        combined->structure = static_cast<topology_structure_bank&&>(alternative.structure);
        combined->surplus = static_cast<topology_certify_detail::topology_surplus_result&&>(alternative.surplus);
        combined->structure_sealed = true;
        combined->surplus_sealed = alternative.surplus_sealed;
        combined->partition = changes;
        if (!run.seal_lower(candidate_floor)) return false;
        if (!proof.stages.empty()) {
          auto& checkpoint = proof.stages[proof.stages.size() - 1];
          checkpoint.lower = bracket.lower_bound;
          checkpoint.lower_available = bracket.lower_available;
        }
      }
      return finished || bracket.globally_optimal;
    };
    if (!compare_partition(refined, combined->partition)) return finish(false);
    if (bracket.globally_optimal) return finish_optimum();
    if (!compare_partition(counted, counted_changes)) return finish(false);
    if (bracket.globally_optimal) return finish_optimum();
    // The highest count can conceal a much stronger metric projection.
    // Compare the other widths after sealing the ordinary structural proof.
    // Rebuild the selected proposal through the structural and integer
    // checks. Only those checks can raise the certified bound.
    if (widths.primary) {
      topology_width_candidates::entry* selected{};
      if (combined->structure_sealed && work.limit - work.used >= run.share(3) &&
          !run.phase(topology_certify_phase::repartition, run.share(32), [&]() noexcept {
              return select_topology_width(run.input, widths, bracket.lower_bound, memory, work, selected, err);
            })) return finish(false);
      buffer<topology_projected_block> challenger{memory, true};
      if (selected) challenger = static_cast<decltype(challenger)&&>(selected->blocks);
      widths = topology_width_candidates{};
      if (!challenger.empty()) {
        topology_repartition_report changes{};
        if (!run.phase(topology_certify_phase::repartition, run.share(8), [&]() noexcept {
              return refine_topology_partition(run.input, scores.data(), memory, work, challenger, changes, err);
            })) return finish(false);
        if (!compare_partition(challenger, changes, true)) return finish(false);
        if (bracket.globally_optimal) return finish_optimum();
      }
    }
    scores = buffer<uint64_t>{memory, true};
    if (combined->structure_sealed) {
      if (!run.phase(topology_certify_phase::weighted, capped(run.share(automatic ? 5 : 8), 240'000'000), [&]() noexcept {
            const auto finished = build_certification_weights(run.input, plan, memory, work, *combined, err);
            return (!combined->weighted_sealed || run.seal_lower(combined->weighted_report.lower)) && finished;
          })) return finish(false);
      if (bracket.globally_optimal) return finish_optimum();
    }

    for (size_t attempt = 0; (automatic || attempt < 2) && bracket.lower_available &&
         bracket.lower_bound < UINT64_MAX && (!bracket.upper_available || bracket.lower_bound < bracket.upper_bound);
         ++attempt) {
      const auto target = bracket.lower_bound;
      const auto remaining = work.limit - work.used;
      if (!run.phase(topology_certify_phase::cutoff, capped(automatic ? remaining - remaining / 3 : run.share(7),
                                                          300'000'000), [&]() noexcept {
            const auto before = work.used;
            const auto finished = price_certification_cutoff(run.input, plan, target, memory, work,
                                                               *combined, err);
            if (combined->grammar) combined->grammar->pricing_work += work.used - before;
            return (combined->cutoffs.size() <= attempt || !combined->cutoffs[attempt].excluded ||
                    run.seal_lower(target + 1)) && finished;
          })) return finish(false);
      if (bracket.globally_optimal) return finish_optimum();
      if (bracket.lower_bound > target) continue;
      if (automatic && bracket.leaves <= 512 && combined->cutoffs.size() > attempt) {
        const auto count = combined->continuations.size();
        if (!run.phase(topology_certify_phase::cutoff, capped(run.share(2), 120'000'000), [&]() noexcept {
              const auto finished = continue_certification_cutoff(run.input, plan, attempt, target,
                                                                   memory, work, *combined, err);
              return (combined->continuations.size() == count ||
                      run.seal_lower(combined->continuations[count].lower)) && finished;
            })) return finish(false);
        if (bracket.globally_optimal) return finish_optimum();
        if (bracket.lower_bound > target) continue;
      }
      if ((automatic || bracket.leaves <= 48) && combined->cutoffs.size() > attempt &&
          (bracket.leaves <= topology_certify_detail::topology_refinement_chart_arity ||
           !combined->cutoffs[attempt].required.empty()) && !combined->refinement_sealed) {
        if (!refine(nullptr, target, attempt)) return finish(false);
        if (bracket.globally_optimal) return finish_optimum();
      }
      if (bracket.lower_bound <= target) break;
    }
    if (!report.plan_available && !proposals.supplied && !portfolio()) return finish(false);
  }
  if (bracket.globally_optimal) return finish_optimum();
  if (!publish_directed()) return finish(false);
  if (bracket.globally_optimal) return finish_optimum();
  bool cutoffs_complete = combined && combined->cutoffs.size();
  if (combined) for (size_t i = 0; i < combined->cutoffs.size(); ++i)
    cutoffs_complete &= combined->cutoffs[i].complete;
  const bool combined_complete = !combined ||
      (combined->structure_sealed && combined->structure.complete &&
       combined->surplus_sealed && !combined->surplus.report.node_cap &&
       combined->weighted_report.complete && cutoffs_complete &&
       (!combined->refinement_sealed || combined->refinement.complete));
  if (!report.stage_work_stops && !report.stage_memory_stops &&
      (!report.multiblock.trials || report.multiblock.complete) &&
      (!plan.splits.size() || report.target_available) && combined_complete) {
    report.completed = true;
    report.phase = topology_certify_phase::complete;
  }
  return finish(true);
}

} // namespace matsen::larch3
