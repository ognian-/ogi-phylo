#!/usr/bin/env python3
"""Independent tiny public frontend controls; Root alone runs Native tests."""

import argparse
import hashlib
import importlib.util
import json
from pathlib import Path
import re
import subprocess
import tempfile
import types


_spec = importlib.util.spec_from_file_location(
    "global_feedback_machine",
    Path(__file__).parents[1] / "machine_session_original" / "machine_session.py")
machine = importlib.util.module_from_spec(_spec)
_spec.loader.exec_module(machine)
require = machine.require


def rows(body, prefix):
    return [{k.decode("ascii"): v.decode("ascii")
             for k, v in re.findall(rb"([A-Za-z_][A-Za-z_0-9]*)=([^\s]+)", line)}
            for line in body.splitlines() if line.startswith(prefix.encode("ascii"))]


def row(body, prefix):
    found = rows(body, prefix)
    require(len(found) == 1, "expected one public row: " + prefix)
    return found[0]


def number(record, name):
    require(name in record, "missing public field " + name)
    value = record[name]
    require(re.fullmatch(r"[0-9]+", value) is not None,
            "unavailable/noninteger public field " + name + "=" + value)
    result = int(value)
    require(result <= machine.U64, "public integer overflow: " + name)
    return result


def flag(record, name):
    value = number(record, name)
    require(value in (0, 1), "nonboolean public field " + name)
    return value


def equal(record, name, expected):
    require(record.get(name) == str(expected),
            "public field %s: expected %s, got %s" % (name, expected, record.get(name)))


def invoke(context, label, command, *, success=True):
    argv = [str(value) for value in command]
    result = subprocess.run(argv, stdout=subprocess.PIPE, stderr=subprocess.STDOUT,
                            timeout=context.timeout)
    (context.directory / (label + ".log")).write_bytes(result.stdout)
    (context.directory / (label + ".json")).write_text(
        json.dumps({"argv": argv, "exit_code": result.returncode}, indent=2) + "\n")
    require(result.returncode == 0 if success else result.returncode > 0,
            "unexpected owned child status for " + label + ": " + str(result.returncode))
    return result.stdout


def objects(body, expected):
    equal(row(body, "objects "), "graphs", expected)


def arguments(context, mode, *extra):
    require(len(extra) % 2 == 0, "authored option without a value")
    options = dict(zip(context.common[::2], context.common[1::2]))
    options.update(zip(extra[::2], extra[1::2]))
    if mode is not None:
        options["--enrich-global-feedback"] = mode
    return tuple(item for pair in options.items() for item in pair)


def load_pair(source, incumbent):
    return machine.native_load("S", source) + machine.native_load("W", incumbent)


def handoff(family="F", best="B", builder="M", incumbent="W", *, rounds=3):
    return ("merger_enrich(%s,%s,%s,%s,7,%d,2,3);\n" %
            (family, best, builder, incumbent, rounds)).encode("ascii")


def check_policy(body, mode, *, rounds=3, checkpoints=2, every=1,
                 checkpoint_work=1000000000, total_work=2000000000, neutral=2):
    policy = row(body, "merger_enrich_policy F ")
    equal(policy, "scope", "invocation_captured_policy")
    equal(policy, "global_feedback", mode)
    expected = {"policy_available": 1, "round_limit": rounds,
                "neutral_round_limit": min(neutral, rounds), "seed": 7,
                "target_min_leaves": 5, "target_max_leaves": 5,
                "selection_max_selected": 2, "explore_first": 0, "outcomes": 3}
    for name, value in expected.items():
        equal(policy, name, value)
    if mode != "off":
        for name, value in {"checkpoint_limit": checkpoints, "every_rounds": every,
                            "checkpoint_work_limit": checkpoint_work,
                            "total_work_limit": total_work,
                            "owner_limit_bytes": 256 << 20, "role_limit_bytes": 16 << 20,
                            "work_soft_limit": 1, "peak_soft_limit": 1}.items():
            equal(policy, name, value)
        if checkpoints > 0 and total_work > 0:
            for name, cap in {"raw_limit_bytes": 32 << 20, "chart_work_limit": 200000000,
                              "chart_state_limit": 1000000, "chart_combination_limit": 1000000,
                              "assignment_work_limit": 1000000, "publication_work_limit": 1000000}.items():
                require(0 < number(policy, name) <= cap, "effective feedback cap escaped workspace: " + name)
        require(number(policy, "owner_limit_bytes") > 128 << 20,
                "global owner was coupled to the ordinary local memory limit")
    return policy


def indexed(body, prefix):
    found = rows(body, prefix)
    result = {number(record, "ordinal"): record for record in found}
    require(len(result) == len(found), "duplicate public trial ordinal: " + prefix)
    return result


def check_observation(observed, decision, mode, actual_attempt):
    available, exact = flag(observed, "family_value_available"), flag(observed, "family_value_exact")
    require(not exact or available, "exact chart value is unavailable")
    if not exact:
        equal(observed, "exact_nonwinner", 0)
    equal(observed, "current_candidate_value_available",
          int(bool(available and flag(observed, "current_candidate"))))
    # Payloads are always decimal, including unavailable historical fields.
    # Only availability flags grant permission to interpret their values.
    for name in ("family_value", "family_lower_bound", "whole_total", "actual_ua"):
        number(observed, name)
    if flag(observed, "family_lower_bound_available") and available:
        require(number(observed, "family_lower_bound") <= number(observed, "family_value"),
                "whole grammar bound exceeds its value")
    if flag(observed, "whole_total_available"):
        for name in ("published", "whole_verified", "family_member_verified"):
            equal(observed, name, 1)
        require(number(observed, "actual_ua") <= number(observed, "whole_total"),
                "checkpoint literal UA exceeds TOTAL")
        require(exact and number(observed, "whole_total") == number(observed, "family_value"),
                "owned checkpoint does not attain its own exact Source value")
    complete, censored = flag(observed, "cost_complete"), flag(observed, "censored")
    require(not (complete and censored), "completed checkpoint cost is censored")
    equal(observed, "cost_scope", "complete_checkpoint" if complete else
          "censored_prefix" if censored and flag(observed, "report_attempted") else "unavailable")
    if complete:
        equal(observed, "status", "exact")
        equal(observed, "chart_completed", 1)
        equal(observed, "chart_optimal", 1)
        require(exact and number(observed, "metered_work") > 0,
                "complete checkpoint manufactured an unknown/zero result")
        if mode in ("observe", "steer") and flag(decision, "current"):
            for name in ("cost_available", "estimate_available", "estimate_uncertain", "pressure"):
                equal(decision, name, 1)
    for name in ("estimated_work", "estimated_peak_bytes"):
        number(decision, name)
    if flag(decision, "estimate_available"):
        equal(decision, "cost_available", 1)
        equal(decision, "estimate_uncertain", 1)
        require(complete and flag(decision, "current"), "censored/stale cost became an estimate")
        require(number(decision, "estimated_work") > 0 and
                number(decision, "estimated_peak_bytes") > 0,
                "positive measured cost became a zero estimate")
    if not complete or not flag(decision, "current"):
        equal(decision, "cost_available", 0)
        equal(decision, "estimate_available", 0)
    metered = sum(number(observed, name) for name in (
        "price_work", "chart_work_delta", "frontier_work", "map_work",
        "assignment_node_site_cells", "assignment_edge_site_cells",
        "verification_node_site_cells", "verification_edge_site_cells"))
    if observed["route"] == "cold_fallback":
        # Fresh cold phase rows omit the refused prefix's nonchart work.
        # Its total is not printed, so no exact decomposition is claimed here.
        require(number(observed, "metered_work") >= number(observed, "chart_work_delta"),
                "cold fallback omitted newly paid chart work")
    else:
        equal(observed, "metered_work", metered)
    if not flag(observed, "caller_held_bytes_known"):
        equal(observed, "coexistence_peak_available", 0)
    if flag(observed, "coexistence_peak_available"):
        require(number(observed, "coexistence_observed_peak_bytes") >=
                number(observed, "source_provider_current_bytes") + number(observed, "caller_held_bytes"),
                "known coexisting provider charges omitted held owners")
    if mode == "steer" and actual_attempt and complete:
        for name in ("cost_available", "estimate_available", "estimate_uncertain", "pressure", "steered"):
            equal(decision, name, 1)
        equal(decision, "next_selected", 1)
        equal(decision, "next_outcomes", 2)
        equal(decision, "next_explore_first", 1)


def check_budgets(body, ordinal):
    budgets = [record for record in rows(body, "merger_enrich_global_budget F ")
               if number(record, "ordinal") == ordinal]
    require(len(budgets) == 5 and {record.get("role") for record in budgets} ==
            {"owner", "scratch", "working", "raw", "output"}, "missing distinct provider charges")
    observed = indexed(body, "merger_enrich_global F ")[ordinal]
    retained = observed["route"] in {"retained_initialize", "retained_repair",
                                      "retained_unchanged", "retained_refused"}
    equal(observed, "private_copy_scope", "provider_lifetime_history"
          if retained or observed["route"] == "cold_fallback"
          else "checkpoint_invocation_provider_charge")
    for budget in budgets:
        equal(budget, "scope", "provider_lifetime_history"
              if budget["role"] == "output" or retained
              else "checkpoint_invocation_provider_charge")
        require(number(budget, "current_bytes") <= number(budget, "peak_bytes") <=
                number(budget, "limit_bytes"), "provider accounting exceeded its own limit")
        for name in ("scratch_peak_bytes", "copy_bytes", "allocations"):
            number(budget, name)


def check_expectation(observations, expectation, attempted, work):
    first = observations[min(observations)] if observations else None
    require(expectation == "disabled" or first is not None, "required checkpoint receipt is absent")
    if expectation == "exact":
        for name in ("scheduled", "attempted", "cost_complete", "family_value_exact", "whole_total_available"):
            equal(first, name, 1)
    elif expectation == "disabled":
        if first:
            equal(first, "scheduled", 0)
        require(attempted == 0 and work == 0, "disabled feedback spent a checkpoint allowance")
        for observed in observations.values():
            equal(observed, "status", "unattempted")
            for name in ("current_candidate_value_available", "family_value_available", "family_value_exact",
                         "whole_total_available", "cost_complete", "censored", "report_attempted"):
                equal(observed, name, 0)
    elif expectation == "censored":
        for name, value in {"scheduled": 1, "attempted": 1, "censored": 1, "cost_complete": 0,
                            "family_value_available": 0, "whole_total_available": 0}.items():
            equal(first, name, value)
        require(first.get("status") in ("refused", "incomplete"), "capped prefix became exact")
    elif expectation == "budget_refused":
        for name, value in {"scheduled": 1, "attempted": 0, "budget_refused": 1,
                            "status": "refused", "censored": 1, "cost_complete": 0}.items():
            equal(first, name, value)
        require(attempted == 0 and work == 0, "closed cumulative allowance was retried/refilled")
    else:
        require(False, "unknown authored checkpoint expectation")


def check_report(body, mode, *, rounds=3, checkpoints=2, every=1,
                 checkpoint_work=1000000000, total_work=2000000000, neutral=2,
                 expectation="exact"):
    policy = check_policy(body, mode, rounds=rounds, checkpoints=checkpoints, every=every,
                          checkpoint_work=checkpoint_work, total_work=total_work, neutral=neutral)
    proposals = indexed(body, "merger_enrich_proposal F ")
    observations = indexed(body, "merger_enrich_global F ")
    decisions = indexed(body, "merger_enrich_feedback F ")
    trials = indexed(body, "merger_enrich_trial F ")
    require(proposals and list(sorted(proposals)) == list(range(len(proposals))) and
            len(proposals) <= rounds, "missing/noncontiguous bounded trials")
    require(proposals.keys() == trials.keys() and observations.keys() <= proposals.keys(),
            "proposal/checkpoint trial scopes diverged")
    require(decisions.keys() == (proposals.keys() if mode != "off" else {}.keys()),
            "active-mode decision row presence changed")
    if mode == "off":
        require(not observations and not rows(body, "merger_enrich_global_budget F "),
                "off mode acquired global checkpoint diagnostics")
    else:
        require({number(record, "ordinal") for record in rows(body, "merger_enrich_global_budget F ")}
                == observations.keys(), "budget charge has no matching checkpoint scope")
    attempted = work = budget_refusals = uninformative_skips = round_work = 0
    for ordinal in sorted(proposals):
        proposal = proposals[ordinal]
        trial = trials[ordinal]
        generation = number(proposal, "candidate_generation")
        equal(proposal, "scope", "applied_trial_proposal_policy")
        equal(proposal, "proposal_total_available", 1)
        equal(proposal, "round_complete", 1)
        equal(trial, "round_complete", 1)
        equal(trial, "scope", "candidate")
        for name in ("seed", "candidate_best", "candidate_actual_ua", "source_nodes", "source_edges",
                     "candidate_nodes", "candidate_edges"):
            equal(proposal, name, number(trial, name))
        require(number(proposal, "candidate_best") <= number(proposal, "proposal_best"),
                "optional checkpoint erased a better proposal")
        require(number(proposal, "candidate_actual_ua") <= number(proposal, "candidate_best"),
                "candidate literal UA exceeds TOTAL")
        selected, outcomes = number(proposal, "effective_selected"), number(proposal, "effective_outcomes")
        require(1 <= selected <= 2 and 1 <= outcomes <= 3, "trial escaped captured proposal caps")
        flag(proposal, "effective_explore_first")
        if ordinal == 0 or mode in ("off", "observe"):
            equal(proposal, "effective_selected", 2)
            equal(proposal, "effective_outcomes", 3)
            equal(proposal, "effective_explore_first", 0)
        equal(proposal, "round_metered_work", number(trial, "metered_work"))
        debit = number(proposal, "feedback_metered_work")
        work += debit
        round_work += number(trial, "metered_work")
        if mode == "off":
            require(debit == 0, "off mode paid global checkpoint work")
            continue
        decision = decisions[ordinal]
        equal(decision, "candidate_generation", generation)
        equal(decision, "scope", "next_policy_heuristic")
        equal(decision, "mode", mode)
        equal(decision, "estimated_peak_basis", "checkpoint_private_provider_high_water")
        equal(decision, "score_bound_available", 0)
        equal(decision, "policy_fallback", 0)
        equal(decision, "policy_code", 0)
        produced = decision.get("reason") != "none"
        if produced:
            require(1 <= number(decision, "next_selected") <= 2 and
                    1 <= number(decision, "next_outcomes") <= 3,
                    "feedback raised or removed captured coverage")
            flag(decision, "next_explore_first")
        if mode == "observe":
            for name in ("steered", "defer_neutral", "spend_neutral_exploration"):
                equal(decision, name, 0)
            if produced:
                equal(decision, "next_selected", 2)
                equal(decision, "next_outcomes", 3)
                equal(decision, "next_explore_first", 0)
        elif ordinal:
            previous = decisions[ordinal - 1]
            if flag(previous, "steered"):
                for applied, requested in (("effective_selected", "next_selected"),
                                           ("effective_outcomes", "next_outcomes"),
                                           ("effective_explore_first", "next_explore_first")):
                    equal(proposal, applied, number(previous, requested))
        actual_attempt = flag(decision, "attempted")
        attempted += actual_attempt
        budget_refusals += flag(decision, "budget_refused")
        uninformative_skips += flag(decision, "uninformative_skipped")
        require(not flag(decision, "scheduled") or ordinal % every == 0,
                "checkpoint was scheduled outside captured cadence")
        if ordinal not in observations:
            for name in ("scheduled", "attempted", "budget_refused", "current", "cost_available",
                         "estimate_available", "pressure", "steered", "defer_neutral",
                         "spend_neutral_exploration"):
                equal(decision, name, 0)
            require(debit == 0, "absent checkpoint acquired a current work debit")
            continue
        observed = observations[ordinal]
        equal(observed, "candidate_generation", generation)
        equal(observed, "scope", "checkpoint_actual_whole_source")
        equal(observed, "generation_scope", "call_local_tag")
        equal(observed, "publication_scope", "historical_native_checkpoint")
        equal(observed, "published_family_optimum_available", 0)
        equal(observed, "unrestricted_optimum_claim", 0)
        equal(observed, "chart_profile_basis", 0)
        equal(proposal, "feedback_witness_selected", flag(observed, "feedback_witness_selected"))
        equal(proposal, "feedback_exact_nonwinner", flag(observed, "exact_nonwinner"))
        for name in ("scheduled", "attempted", "budget_refused", "uninformative_skipped"):
            equal(decision, name, flag(observed, name))
        if actual_attempt:
            equal(observed, "scheduled", 1)
            equal(observed, "report_attempted", 1)
            equal(observed, "generation", generation)
            equal(observed, "current_candidate", 1)
            equal(decision, "observation_generation", generation)
            equal(decision, "current", 1)
            equal(observed, "source_nodes", number(proposal, "candidate_nodes"))
            equal(observed, "source_edges", number(proposal, "candidate_edges"))
            equal(observed, "source_columns", 3)
        require(number(observed, "metered_work") <= checkpoint_work,
                "checkpoint exceeded its captured total work")
        equal(observed, "new_metered_work", debit)
        if actual_attempt:
            equal(observed, "metered_work", debit)
        check_observation(observed, decision, mode, actual_attempt)
        if flag(decision, "estimate_available"):
            original_size = number(proposal, "source_nodes") + number(proposal, "source_edges")
            candidate_size = number(proposal, "candidate_nodes") + number(proposal, "candidate_edges")
            require(original_size > 0, "estimate omitted its measured Source basis")
            numerator = number(observed, "metered_work") * max(original_size, candidate_size)
            equal(decision, "estimated_work", (numerator + original_size - 1) // original_size)
        check_budgets(body, ordinal)
    require(attempted <= checkpoints and work <= total_work, "feedback count/cumulative work escaped cap")
    summary = row(body, "merger_enrich F ")
    for name, value in {"feedback_attempts": attempted, "feedback_metered_work": work,
                        "feedback_budget_refusals": budget_refusals,
                        "feedback_uninformative_skips": uninformative_skips,
                        "metered_work": round_work + work,
                        "published_family_optimum_available": 0}.items():
        equal(summary, name, value)
    check_expectation(observations, expectation, attempted, work)
    return policy, proposals, observations, decisions


def verify_owned(context, label, family, best, *, maximum=8):
    checked = row(invoke(context, label + "-independent-best",
                         [context.helper, "--verify", best, maximum]), "independent_score ")
    require(number(checked, "total") <= maximum, "saved best erased carried incumbent")
    require(number(checked, "actual_ua") <= number(checked, "total"),
            "literal UA exceeds whole TOTAL")
    invoke(context, label + "-independent-family", [context.helper, "--verify-family", family])
    return checked


def script_handoff(context, label, source, incumbent, mode, *extra, rounds=3):
    family = context.directory / (label + "-family.pb")
    best = context.directory / (label + "-best.pb")
    script = context.directory / (label + ".script")
    script.write_bytes(load_pair(source, incumbent) + b"merger_begin(M,S); drop(S);\n" +
                       handoff(rounds=rounds) +
                       b"merger_retire(M); drop(W); validate(F,B);\n" +
                       machine.save("F", family) + machine.save("B", best) + b"objects;\n")
    body = invoke(context, label, [context.executable, "--workers", "1", "--script", script,
                                  "--script-mode", "submission",
                                  *arguments(context, mode, *extra)])
    objects(body, 2)
    checked = verify_owned(context, label, family, best)
    summary = row(body, "merger_enrich F ")
    for name in ("accepted", "published", "checkpoint_available", "family_available",
                 "keeper_incumbent_verified", "reference_identity_preserved"):
        equal(summary, name, 1)
    equal(summary, "best_global_total", number(checked, "total"))
    equal(summary, "best_global_actual_ua", number(checked, "actual_ua"))
    return body, summary, family, best


def fresh_reload(context, family, best):
    family_copy = context.directory / "fresh-reloaded-family.pb"
    best_copy = context.directory / "fresh-reloaded-best.pb"
    with machine.Session(context, "fresh-owned-reload",
                         arguments(context, "off", "--enrich-feedback-checkpoints", "0",
                                   "--enrich-feedback-total-work", "0")) as session:
        session.ready()
        payload = machine.native_load("F", family) + machine.native_load("B", best)
        payload += b"validate(F,B);\n" + machine.save("F", family_copy)
        payload += machine.save("B", best_copy) + b"objects;\n"
        body = machine.done(session.request(0, payload, True), ok=True, committed=6)
        objects(body, 2)
        require(not rows(body, "merger_enrich_global "), "reload manufactured checkpoint scope")
        body = machine.done(session.request(1, b"drop(F); drop(B); objects;\n"),
                            ok=True, committed=3)
        objects(body, 0)
        session.finish()
    before = verify_owned(context, "pre-reload", family, best)
    after = verify_owned(context, "fresh-reload", family_copy, best_copy)
    require(before == after, "fresh reload changed independently checked whole observations/score")


def framed_fresh_caps(context, source, incumbent):
    results = []
    artifacts = []
    with machine.Session(context, "fresh-invocation-caps",
                         arguments(context, "observe", "--enrich-feedback-checkpoints", "1")) as session:
        session.ready()
        for index in range(2):
            label = "fresh-invocation-%d" % index
            family = context.directory / (label + "-family.pb")
            best = context.directory / (label + "-best.pb")
            payload = load_pair(source, incumbent) + b"merger_begin(M,S); drop(S);\n"
            payload += handoff() + b"merger_retire(M); drop(W); validate(F,B);\n"
            payload += machine.save("F", family) + machine.save("B", best) + b"objects;\n"
            body = machine.done(session.request(index * 2, payload, True), ok=True, committed=11)
            objects(body, 2)
            results.append(body)
            artifacts.append((label, family, best))
            body = machine.done(session.request(index * 2 + 1, b"drop(F); drop(B); objects;\n"),
                                ok=True, committed=3)
            objects(body, 0)
        session.finish()
    for label, family, best in artifacts:
        verify_owned(context, label, family, best)
    return results


def standalone_scope(context, source, witness):
    best = context.directory / "standalone-best.pb"
    family = context.directory / "standalone-family.pb"
    script = context.directory / "standalone.script"
    script.write_bytes(load_pair(source, witness) +
                       b"enrich_round(F,B,S,W,7,2,3,0); drop(S); drop(W); validate(F,B);\n" +
                       machine.save("F", family) + machine.save("B", best) + b"objects;\n")
    body = invoke(context, "standalone-rf-scope",
                  [context.executable, "--workers", "1", "--script", script,
                   "--script-mode", "submission", *arguments(context, "steer")])
    receipt = row(body, "enrich_round F ")
    for name in ("accepted", "published", "retained_path", "rf_value_available", "rf_value_exact"):
        equal(receipt, name, 1)
    for name in ("initial_chart_attempted", "final_chart_attempted",
                 "published_family_optimum_available", "final_span_optimum_available"):
        equal(receipt, name, 0)
    for prefix in ("merger_enrich_global ", "merger_enrich_feedback ",
                   "merger_enrich_global_budget "):
        require(not rows(body, prefix), "standalone RF command acquired whole-Source feedback")
    objects(body, 2)
    verify_owned(context, "standalone", family, best, maximum=12)


def command_refusals(context, source, incumbent):
    invalid = (b"merger_enrich(S,B,M,W,7,1,2,3);\n",
               b"merger_enrich(F,F,M,W,7,1,2,3);\n",
               b"merger_enrich(F,B,missing,W,7,1,2,3);\n",
               b"merger_enrich(F,B,M,missing,7,1,2,3);\n",
               b"merger_enrich(F,B,M,W,7,0,2,3);\n",
               b"merger_enrich(F,B,M,W,7,9,2,3);\n",
               b"merger_enrich(F,B,M,W,7,1,0,3);\n",
               b"merger_enrich(F,B,M,W,7,1,2,0);\n")
    for mode in ("off", "observe", "steer"):
        with machine.Session(context, "command-refusals-" + mode,
                             arguments(context, mode)) as session:
            session.ready()
            body = machine.done(session.request(0, load_pair(source, incumbent) +
                                                b"merger_begin(M,S); objects;\n", True),
                                ok=True, committed=4)
            objects(body, 2)
            identity = 1
            for payload in invalid:
                body = machine.done(session.request(identity, payload, True), ok=False, committed=0)
                require(not rows(body, "merger_enrich_global "),
                        "invalid command started an optional Source checkpoint")
                identity += 1
                body = machine.done(session.request(identity, b"objects;\n"), ok=True, committed=1)
                objects(body, 2)
                identity += 1
            machine.done(session.request(identity, b"merger_retire(M); drop(S); drop(W);\n"),
                         ok=True, committed=3)
            session.finish()
        for index, payload in enumerate(invalid):
            forbidden = context.directory / ("refused-%s-%d.pb" % (mode, index))
            script = context.directory / ("refused-%s-%d.script" % (mode, index))
            script.write_bytes(load_pair(source, incumbent) + b"merger_begin(M,S);\n" +
                               payload + machine.save("W", forbidden))
            invoke(context, "command-refusal-%s-%d" % (mode, index),
                   [context.executable, "--workers", "1", "--script", script,
                    "--script-mode", "submission", *arguments(context, mode)], success=False)
            require(not forbidden.exists(), "failed submission executed its save suffix")


def invalid_cli(context):
    script = context.directory / "valid-empty.script"
    script.write_text("objects;\n")
    positive = ("--enrich-feedback-work", "--enrich-feedback-owner-bytes",
                "--enrich-feedback-role-bytes", "--enrich-feedback-every",
                "--enrich-feedback-soft-work", "--enrich-feedback-soft-peak-bytes")
    invalid = [("--enrich-global-feedback", value) for value in ("invalid", "ON", "")]
    invalid += [(option, "0") for option in positive]
    invalid += [("--enrich-feedback-checkpoints", "9"), ("--enrich-neutral-rounds", "9")]
    numeric = (*positive, "--enrich-feedback-checkpoints",
               "--enrich-feedback-total-work", "--enrich-neutral-rounds")
    invalid += [(option, "-1") for option in numeric]
    invalid += [(option, str(machine.U64)) for option in numeric]
    invalid += [("--enrich-feedback-total-work", str(machine.U64 + 1)),
                ("--enrich-feedback-every", "1x")]
    for index, args in enumerate(invalid):
        label = "invalid-cli-%02d" % index
        body = invoke(context, label + "-script",
                      [context.executable, "--workers", "1", "--script", script,
                       "--script-mode", "submission", *args], success=False)
        require(not rows(body, "objects "), "invalid CLI executed its script")
        with machine.Session(context, label + "-session", args) as session:
            session.unframed_refusal()
    for index, option in enumerate(("--enrich-global-feedback", *numeric)):
        invoke(context, "missing-cli-value-%02d" % index,
               [context.executable, option], success=False)


def mode_and_cap_controls(context, source, incumbent):
    baseline = []
    owned = None
    for label, requested, reported in (("default", None, "off"), ("off", "off", "off"),
                                        ("observe", "observe", "observe"),
                                        ("steer", "steer", "steer")):
        body, summary, family, best = script_handoff(context, "mode-" + label,
                                                    source, incumbent, requested)
        check_report(body, reported, expectation="disabled" if reported == "off" else "exact")
        if reported == "off":
            baseline.append((number(summary, "best_global_total"), number(summary, "best_global_actual_ua")))
        if reported == "observe":
            owned = (family, best)
    require(baseline[0] == baseline[1], "default feedback differs from explicit off")
    scenarios = (
        ("count-zero", ("--enrich-feedback-checkpoints", "0"),
         {"checkpoints": 0, "expectation": "disabled"}, 3),
        ("total-zero", ("--enrich-feedback-total-work", "0"),
         {"total_work": 0, "expectation": "disabled"}, 3),
        ("work-prefix", ("--enrich-feedback-work", "1"),
         {"checkpoint_work": 1, "expectation": "censored"}, 3),
        ("cumulative-refusal", ("--enrich-feedback-total-work", "1"),
         {"total_work": 1, "expectation": "budget_refused"}, 3),
        ("cadence-count", ("--enrich-feedback-every", "2", "--enrich-feedback-checkpoints", "1"),
         {"every": 2, "checkpoints": 1}, 3),
        ("strict-neutral", ("--enrich-neutral-rounds", "0"), {"neutral": 0}, 3),
        ("neutral-narrow", ("--enrich-neutral-rounds", "8"), {"neutral": 8, "rounds": 1}, 1),
    )
    for label, extra, expected, rounds in scenarios:
        body, _summary, _family, _best = script_handoff(
            context, label, source, incumbent, "observe", *extra, rounds=rounds)
        check_report(body, "observe", **expected)
    repeated = framed_fresh_caps(context, source, incumbent)
    generations = []
    for body in repeated:
        _policy, _proposal, observed, _decision = check_report(body, "observe", checkpoints=1)
        equal(row(body, "merger_enrich F "), "feedback_attempts", 1)
        generations.append(number(observed[0], "generation"))
    require(generations[0] == generations[1], "candidate generation/cap scope leaked across invocations")
    fresh_reload(context, *owned)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--executable", required=True)
    parser.add_argument("--fixture-helper", required=True)
    parser.add_argument("--owned-directory", type=Path)
    parser.add_argument("--io-timeout", type=float, default=180)
    args = parser.parse_args()
    require(args.io_timeout > 0, "positive timeout required")
    directory = args.owned_directory
    if directory is None:
        directory = Path(tempfile.mkdtemp(prefix="global-feedback-frontend-original-"))
    else:
        directory.mkdir(parents=True, exist_ok=False)
    print("global feedback frontend evidence:", directory, flush=True)
    common = (
        "--memory-bytes", str(128 << 20), "--aggregate-bytes", str(32 << 30),
        "--controller-bytes", str(32 << 20), "--working-bytes", str(32 << 20),
        "--score-bytes", str(32 << 20), "--output-bytes", str(128 << 20),
        "--chart-work", "200000000", "--chart-states", "1000000",
        "--chart-combinations", "1000000", "--chart-patterns", "1000000",
        "--max-node-site-work", "1000000", "--enrich-target-leaves", "5:5",
        "--enrich-feedback-owner-bytes", str(256 << 20),
        "--enrich-feedback-role-bytes", str(16 << 20),
        "--enrich-feedback-work", "1000000000",
        "--enrich-feedback-total-work", "2000000000",
        "--enrich-feedback-checkpoints", "2", "--enrich-feedback-every", "1",
        "--enrich-feedback-soft-work", "1", "--enrich-feedback-soft-peak-bytes", "1",
        "--enrich-neutral-rounds", "2")
    context = types.SimpleNamespace(executable=args.executable, helper=args.fixture_helper,
                                    directory=directory, timeout=args.io_timeout, common=common)
    source, witness, external = (directory / name for name in
                                 ("source.pb", "raw-witness.pb", "external-best8.pb"))
    invoke(context, "fixture-writer", [context.helper, "--write-fixtures", source, witness, external])
    pins = {str(path): hashlib.sha256(path.read_bytes()).hexdigest()
            for path in (source, witness, external)}
    invoke(context, "fixture-source-span", [context.helper, "--verify-family", source])
    invoke(context, "fixture-witness-observations", [context.helper, "--verify-observations", witness])
    equal(row(invoke(context, "fixture-external-best",
                     [context.helper, "--verify", external, 8]), "independent_score "), "total", 8)
    mode_and_cap_controls(context, source, external)
    standalone_scope(context, source, witness)
    command_refusals(context, source, external)
    invalid_cli(context)
    require(all(hashlib.sha256(Path(path).read_bytes()).hexdigest() == digest
                for path, digest in pins.items()), "frontend modified an original fixture")
    (directory / "PASS.json").write_text(json.dumps({
        "passed": True,
        "scope": "actual Source-generation feedback, RF separation, owned tiny outputs and CLI controls",
        "inputs": pins,
    }, indent=2) + "\n")


if __name__ == "__main__":
    main()
