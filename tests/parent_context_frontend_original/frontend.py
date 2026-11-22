#!/usr/bin/env python3
"""Source-blind parent-context frontend controls; Root alone runs Native."""

import argparse
import hashlib
import importlib.util
import json
from pathlib import Path
import re
import signal
import tempfile
import types


def import_qualified(name, relative):
    spec = importlib.util.spec_from_file_location(name, Path(__file__).parents[1] / relative)
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    return module


global_feedback = import_qualified("parent_frontend_qualified_global", "global_chart_feedback/frontend.py")
machine = global_feedback.machine
require = machine.require
number, flag, equal = global_feedback.number, global_feedback.flag, global_feedback.equal
invoke, objects = global_feedback.invoke, global_feedback.objects
NONE = machine.U64
ELIGIBILITY = {"eligible", "invalid_coordinate", "not_edge", "parent_kind", "sibling_groups",
               "not_nested", "leaf_cap", "duplicate_parent", "prefix_cap", "no_ordinary_prefix"}
COORDINATES = ("trigger_child", "source_parent", "trigger_clade", "trigger_slot")
PARENT_COUNTERS = ("parent_requested", "parent_eligible", "parent_in_prefix", "parent_attempted",
                   "parent_matched", "parent_selected", "parent_searched", "parent_caps",
                   "parent_unmatched", "parent_overlaps", "parent_duplicates", "parent_prefix_evictions",
                   "ordinary_prefix_count", "parent_max_leaves")


def rows(body, prefix):
    result = []
    for line in body.splitlines():
        if line.startswith(prefix.encode("ascii")):
            pairs = re.findall(rb"([A-Za-z_][A-Za-z_0-9]*)=([^\s]+)", line)
            require(len({key for key, _value in pairs}) == len(pairs), "duplicate public field: " + prefix)
            result.append({key.decode("ascii"): value.decode("ascii") for key, value in pairs})
    return result


def row(body, prefix):
    found = rows(body, prefix)
    require(len(found) == 1, "expected exactly one public row: " + prefix)
    return found[0]


def indexed(body, prefix):
    found = rows(body, prefix)
    result = {number(record, "ordinal"): record for record in found}
    require(len(result) == len(found), "duplicate public ordinal: " + prefix)
    return result


def grouped(body, prefix, index, trial_keys):
    result = {ordinal: [] for ordinal in trial_keys}
    for record in rows(body, prefix):
        ordinal = number(record, "ordinal")
        require(ordinal in result, "historical row has no producer trial: " + prefix)
        result[ordinal].append(record)
    for records in result.values():
        ids = [number(record, index) for record in records]
        require(len(ids) == len(set(ids)) and set(ids) == set(range(len(ids))),
                "duplicate/noncontiguous bounded row index: " + prefix)
    return result


def options(c, mode, parent, *extra):
    require(len(extra) % 2 == 0, "authored option without value")
    result = dict(zip(c.common[::2], c.common[1::2]))
    result["--enrich-global-feedback"] = mode
    if parent is not None:
        result["--enrich-feedback-parent-context"] = parent
    result.update(zip(extra[::2], extra[1::2]))
    return tuple(item for pair in result.items() for item in pair)


def handoff(*, rounds=3, targets=2):
    return ("merger_enrich(F,B,M,W,7,%d,%d,3);\n" % (rounds, targets)).encode("ascii")


def producer_script(source, incumbent, family, best, *, rounds=3, targets=2):
    return (global_feedback.load_pair(source, incumbent) + b"merger_begin(M,S); drop(S);\n" +
            handoff(rounds=rounds, targets=targets) +
            b"merger_retire(M); drop(W); validate(F,B);\n" +
            machine.save("F", family) + machine.save("B", best) + b"objects;\n")


def owned(c, label, family, best):
    require(family.is_file() and best.is_file(), "missing owned family/best publication")
    checked = global_feedback.verify_owned(c, label, family, best)
    return {"family": hashlib.sha256(family.read_bytes()).hexdigest(),
            "best": hashlib.sha256(best.read_bytes()).hexdigest(),
            "whole": checked}


def script_case(c, label, source, incumbent, mode, parent, *extra, rounds=3, targets=2):
    family, best = (c.directory / (label + suffix) for suffix in ("-family.pb", "-best.pb"))
    script = c.directory / (label + ".script")
    script.write_bytes(producer_script(source, incumbent, family, best, rounds=rounds, targets=targets))
    body = invoke(c, label, [c.executable, "--workers", "1", "--script", script,
                            "--script-mode", "submission", *options(c, mode, parent, *extra)])
    objects(body, 2)
    summary = row(body, "merger_enrich F ")
    for key in ("accepted", "published", "checkpoint_available", "family_available",
                "keeper_incumbent_verified", "reference_identity_preserved"):
        equal(summary, key, 1)
    receipt = owned(c, label, family, best)
    equal(summary, "best_global_total", number(receipt["whole"], "total"))
    equal(summary, "best_global_actual_ua", number(receipt["whole"], "actual_ua"))
    result = types.SimpleNamespace(body=body, summary=summary, family=family, best=best,
                                   receipt=receipt, label=label)
    c.outputs[label] = {"family": str(family), "best": str(best), **receipt}
    return result


def function_change(record, prefix):
    available = flag(record, prefix + "available")
    changed = flag(record, prefix + "changed")
    fresh = flag(record, prefix + "new_function")
    for key in ("before_rows", "after_rows", "new_profiles", "cheaper_profiles", "maximum_decrease"):
        number(record, prefix + key)
    require(not changed or available, "unavailable function claimed a known change")
    require(not fresh or (available and changed), "new function lacks available changed evidence")
    # An unavailable payload is deliberately not interpreted as flat or zero.
    return available, changed


def target_evidence(record, selection_complete):
    equal(record, "scope", "historical_producer_input")
    equal(record, "root_bits_scope", "invocation_selected_root_order")
    index = number(record, "selection_index")
    require(index < 8, "parent target escaped selected-root bit width")
    for key in ("target", "source_root", "original_w_carrier", "trigger_child", "trigger_clade", "trigger_slot",
                "starts", "trials"):
        number(record, key)
    available = flag(record, "ids_available")
    require(not available or selection_complete, "unfinished selection granted consumable parent IDs")
    focused = flag(record, "focused")
    region = flag(record, "region_attempted")
    attempted = flag(record, "search_attempted")
    prepared = flag(record, "search_prepared")
    started = flag(record, "search_started")
    completed = flag(record, "search_completed")
    require(not attempted or region, "local search attempt lacks a regional attempt")
    require(not prepared or attempted, "prepared search was never attempted")
    require(not started or (prepared and number(record, "starts") > 0), "search start lacks preparation/actual start")
    require(not completed or attempted, "completed search was never attempted")
    require(not (region or focused) or available, "selection diagnostics were consumed without completed IDs")
    bit = 1 << index if available else 0
    return bit, bit if focused else 0, bit if attempted else 0, bit if completed else 0


def request_evidence(record, parent_cap):
    for key in COORDINATES:
        number(record, key)
    leaves = number(record, "leaves")
    eligible, in_prefix = flag(record, "eligible"), flag(record, "in_prefix")
    flag(record, "child_band_bypassed")
    require(record.get("eligibility") in ELIGIBILITY, "unknown public parent eligibility")
    require(not in_prefix or eligible, "ineligible parent entered prefix")
    require(not eligible or 0 < leaves <= parent_cap, "eligible parent escaped hard parent leaf ceiling")
    return eligible, in_prefix


def response_joins(body, proposals, target_groups, policy):
    responses = rows(body, "merger_enrich_response F ")
    keyed = {}
    for report in responses:
        ordinal = number(report, "ordinal")
        require(ordinal not in keyed, "duplicate historical response batch")
        keyed[ordinal] = report
        equal(report, "scope", "historical_checkpoint_functions")
        equal(report, "whole_score_authority", "none")
        equal(report, "request_root_bits_scope", "historical_invocation_selected_root_order")
        prime = flag(report, "baseline_prime")
        require((ordinal == NONE) == bool(prime), "response prime escaped sentinel scope")
        require(prime or ordinal in proposals, "response lacks historical producer proposal")
        for key in ("attempted", "available", "complete", "baseline_available", "source_bound",
                    "pattern_bound", "capped", "cancelled"):
            flag(report, key)
        roots = number(report, "requested_roots")
        require(roots <= 8, "response request escaped root bit capacity")
        for key in ("slots", "observations", "paths", "visited_nodes", "maximum_hops", "before_rows", "after_rows",
                    "new_profiles", "cheaper_profiles", "propagated_slots", "blocked_parents", "preferences",
                    "stored_cells", "inspected_cells", "work", "bytes"):
            number(report, key)
        require(number(report, "work") <= number(policy, "response_max_work"), "response escaped captured work")
        if flag(report, "available"):
            for key in ("attempted", "complete", "baseline_available", "source_bound", "pattern_bound"):
                equal(report, key, 1)
            equal(report, "capped", 0)
            equal(report, "cancelled", 0)
    slot_groups = {ordinal: [] for ordinal in keyed}
    for slot in rows(body, "merger_enrich_response_slot F "):
        ordinal = number(slot, "ordinal")
        require(ordinal in keyed, "response slot lacks its own historical batch")
        report = keyed[ordinal]
        slot_groups[ordinal].append(slot)
        bits = number(slot, "request_root_bits")
        require(bits < (1 << number(report, "requested_roots")), "response root bits name an absent invocation root")
        if ordinal != NONE and flag(report, "available") and number(report, "requested_roots"):
            require(bits > 0, "available actual root slot lacks checked invocation-root provenance")
        for key in ("slot", "source_root", "parent", "clade", "hops", "paths", "observations",
                    "ancestor_changes", "ancestor_new_profiles", "ancestor_cheaper_profiles", "deepest_changed"):
            number(slot, key)
        for key in ("complete", "propagated", "path_capped"):
            flag(slot, key)
        # These are different functions: incoming all-alternative P/P-prime port
        # envelope and the actual parent NODE above it. Never substitute one.
        function_change(slot, "port_")
        function_change(slot, "parent_")
        require(not flag(slot, "propagated") or (flag(report, "available") and flag(slot, "complete")),
                "unknown/incomplete batch established propagation")
    for ordinal, report in keyed.items():
        slots = slot_groups[ordinal]
        require(len(slots) == number(report, "slots"), "response batch slot count disagrees with records")
        require(len({number(slot, "slot") for slot in slots}) == len(slots), "duplicate slot in one historical batch")
        if ordinal == NONE or not flag(report, "available"):
            continue
        for target in target_groups[ordinal]:
            if flag(target, "ids_available") and flag(target, "search_attempted"):
                bit = 1 << number(target, "selection_index")
                joined = [slot for slot in slots if number(slot, "request_root_bits") & bit]
                require(joined, "searched parent has no incoming-port response join in available batch")
                # Availability grants only this measured envelope; a capped path
                # neither proves all ancestors flat nor a whole-score gain.
                require(all(flag(slot, "port_available") for slot in joined),
                        "available parent batch omitted incoming-port envelope")
    return keyed, slot_groups


def suggestion_source(suggestion, report, slots):
    trigger = number(suggestion, "trigger_slot")
    joined = [slot for slot in slots if number(slot, "slot") == trigger]
    require(len(joined) == 1, "suggestion trigger slot lacks its own historical response record")
    slot = joined[0]
    for request_key, slot_key in (("trigger_child", "source_root"), ("source_parent", "parent"),
                                  ("trigger_clade", "clade")):
        equal(suggestion, request_key, number(slot, slot_key))
    if flag(suggestion, "available") or flag(suggestion, "planned"):
        for key in ("available", "complete", "baseline_available", "source_bound", "pattern_bound"):
            equal(report, key, 1)
        equal(report, "capped", 0)
        equal(report, "cancelled", 0)
        equal(slot, "complete", 1)
        equal(slot, "port_available", 1)
        equal(slot, "port_changed", 1)
        equal(slot, "parent_available", 1)
        equal(slot, "parent_changed", 0)
        # PATH_CAPPED is allowed: a completed declared prefix can be known
        # without establishing equality at unmeasured ancestors.


def decision_cap(decision, cap):
    number(decision, "parent_max_leaves")
    require("reason" in decision, "feedback decision omitted its reason")
    observed = [flag(decision, key) for key in (
        "current", "attempted", "budget_refused", "cost_available", "estimate_available",
        "response_available", "response_preferred", "parent_context_available", "parent_context_planned")]
    requests = [number(decision, key) for key in (
        "response_preferences", "parent_suggested", "parent_suggestions_omitted", "parent_duplicates", "parent_requests")]
    if any(observed) or any(requests) or decision["reason"] != "none":
        # Produced decisions report the operative captured cap even when no
        # parent suggestion survives the completed comparison.
        equal(decision, "parent_max_leaves", cap)
    else:
        # A never-invoked typed default is an unavailable placeholder. Its
        # numeric defaults do not grant policy, observation or steering rights.
        for key in ("estimate_uncertain", "pressure", "steered", "defer_neutral", "spend_neutral_exploration"):
            equal(decision, key, 0)


def check_report(result, mode, enabled, effective, *, parent_cap=None, hard_cap=2048,
                 targets=2, checkpoints=2, total_work=2000000000, response=1):
    body = result.body
    policy = row(body, "merger_enrich_policy F ")
    equal(policy, "scope", "invocation_captured_policy")
    equal(policy, "policy_available", 1)
    equal(policy, "global_feedback", mode)
    equal(policy, "selection_max_selected", targets)
    equal(policy, "explore_first", 0)
    equal(policy, "target_min_leaves", 5)
    equal(policy, "target_max_leaves", 5)
    equal(policy, "response_enabled", response)
    equal(policy, "response_effective", int(mode != "off" and checkpoints > 0 and total_work > 0 and response))
    equal(policy, "parent_context_enabled", enabled)
    equal(policy, "parent_context_effective", effective)
    cap = number(policy, "parent_context_max_leaves")
    require(0 < cap <= hard_cap and cap <= (128 if parent_cap is None else parent_cap),
            "parent leaf policy escaped independent requested/hard ceiling")
    if parent_cap is not None:
        equal(policy, "parent_context_max_leaves", parent_cap)
    max_requests = number(policy, "parent_context_max_requests")
    require(0 < max_requests <= 8, "unbounded captured parent requests")
    for short in ("enabled", "effective", "max_requests", "max_leaves"):
        equal(result.summary, "feedback_parent_context_" + short, number(policy, "parent_context_" + short))
    proposals = indexed(body, "merger_enrich_proposal F ")
    require(proposals and set(proposals) == set(range(len(proposals))) and len(proposals) <= 3,
            "missing/noncontiguous real bounded producer trials")
    decisions = indexed(body, "merger_enrich_feedback F ")
    require(set(decisions) == (set(proposals) if mode != "off" else set()), "feedback trial scope mismatch")
    suggestions = grouped(body, "merger_enrich_parent_suggestion F ", "request", proposals)
    requests = grouped(body, "merger_enrich_trial_parent_request F ", "request", proposals)
    target_groups = grouped(body, "merger_enrich_trial_parent_target F ", "target", proposals)
    for ordinal, proposal in proposals.items():
        equal(proposal, "scope", "applied_trial_proposal_policy")
        equal(proposal, "round_complete", 1)
        selected_ceiling = number(proposal, "effective_selected")
        require(1 <= selected_ceiling <= targets and 1 <= number(proposal, "effective_outcomes") <= 3,
                "parent controller raised captured producer selection/outcome ceilings")
        flag(proposal, "effective_explore_first")
        count = number(proposal, "parent_requested")
        equal(proposal, "parent_target_count", len(target_groups[ordinal]))
        require(len(target_groups[ordinal]) <= selected_ceiling, "parent targets escaped actual selected ceiling")
        require(count == len(requests[ordinal]) and count <= 8, "proposal request count lacks bounded input records")
        complete = flag(proposal, "parent_selection_complete")
        actual = [0, 0, 0, 0]
        for target in target_groups[ordinal]:
            evidence = target_evidence(target, complete)
            for index, bits in enumerate(evidence):
                require(not actual[0] & bits if index == 0 else True, "duplicate available parent selected index")
                actual[index] |= bits
        for key, bits in zip(("parent_selected_root_bits", "parent_focused_root_bits",
                              "parent_searched_root_bits", "parent_completed_root_bits"), actual):
            equal(proposal, key, bits)
            require(number(proposal, key) < 256, "parent historical bitfield overflow")
        require(not (actual[1] | actual[2] | actual[3]) & ~actual[0], "parent search/focus lacks structural selection")
        for request in requests[ordinal]:
            equal(request, "scope", "historical_producer_input")
            equal(request, "selection_complete", complete)
            request_evidence(request, cap)
        require(len(target_groups[ordinal]) <= 8, "parent target history exceeds fixed capacity")
        if not effective:
            equal(proposal, "parent_requested", 0)
            require(not target_groups[ordinal], "ineffective parent policy activated producer targets")
        if mode == "off":
            equal(proposal, "feedback_metered_work", 0)
            require(not suggestions[ordinal], "off mode manufactured parent suggestions")
            continue
        decision = decisions[ordinal]
        equal(decision, "scope", "next_policy_heuristic")
        available, planned = flag(decision, "parent_context_available"), flag(decision, "parent_context_planned")
        suggested = number(decision, "parent_suggested")
        require(suggested == len(suggestions[ordinal]) and suggested <= max_requests,
                "suggestion count lacks bounded historical records")
        number(decision, "parent_suggestions_omitted")
        number(decision, "parent_duplicates")
        loans = number(decision, "parent_requests")
        decision_cap(decision, cap)
        require(loans <= suggested and (not loans or planned), "planned request loan lacks suggestions/planning")
        require(not planned or (available and effective), "parent planning bypassed potential/fresh availability")
        for suggestion in suggestions[ordinal]:
            for key in COORDINATES:
                number(suggestion, key)
            require(not flag(suggestion, "planned") or (planned and flag(suggestion, "available")),
                    "historical suggestion claimed an unavailable plan")
        if not enabled:
            require(not (available or planned or suggested or loans), "disabled parent policy emitted active diagnostics")
        if mode == "observe":
            equal(decision, "parent_context_planned", 0)
            equal(decision, "parent_requests", 0)
            equal(decision, "steered", 0)
    retained = row(body, "merger_enrich_retained F ")
    for key in PARENT_COUNTERS:
        number(retained, key)
    for key in ("parent_source_bound", "parent_focus_active", "parent_focus_inactive", "parent_focus_bypassed"):
        flag(retained, key)
    equal(retained, "parent_max_leaves", cap)
    require(number(retained, "parent_selected") <= number(retained, "parent_matched") <=
            number(retained, "parent_attempted") <= number(retained, "parent_in_prefix") <=
            number(retained, "parent_eligible") <= number(retained, "parent_requested") <= 8,
            "LAST parent request/match/selection counters conflate stages")
    require(number(retained, "parent_searched") <= number(retained, "parent_selected"), "unselected LAST parent searched")
    require(number(retained, "ordinary_prefix_count") + number(retained, "parent_in_prefix") <= 64,
            "combined ordinary/parent prefix escaped captured structural capacity")
    last_requests = rows(body, "merger_enrich_parent_request F ")
    require(len(last_requests) == number(retained, "parent_requested"), "LAST ranking request records missing")
    require({number(record, "ordinal") for record in last_requests} == set(range(len(last_requests))),
            "LAST parent request order is not bounded/unique")
    for record in last_requests:
        request_evidence(record, cap)
    for prefix in ("merger_enrich_selection_attempt F ", "merger_enrich_retained_region F "):
        for record in rows(body, prefix):
            require(record.get("kind") in {"ordinary", "parent_context"}, "unknown structural candidate kind")
            require(record.get("origin") in {"coverage", "exploration", "semantic", "parent_context"}, "unknown selection origin")
            for key in ("trigger_child", "trigger_clade", "trigger_slot"):
                number(record, key)
                if record["kind"] == "ordinary":
                    equal(record, key, NONE)
            if "selection_attempt" in prefix:
                require(not flag(record, "selected") or flag(record, "matched"), "unmatched structural attempt became selected")
            else:
                attempted = flag(record, "local_search_attempted")
                prepared = flag(record, "local_search_prepared")
                completed = flag(record, "local_search_completed")
                require(not (prepared or completed) or attempted, "regional preparation/completion lacks actual search attempt")
    responses, slot_groups = response_joins(body, proposals, target_groups, policy)
    for ordinal, records in suggestions.items():
        if records:
            require(ordinal in responses, "parent suggestions lack their own historical response batch")
            for suggestion in records:
                suggestion_source(suggestion, responses[ordinal], slot_groups[ordinal])
    checkpoints_seen = indexed(body, "merger_enrich_global F ")
    require(set(checkpoints_seen) <= set(proposals), "checkpoint row escaped actual producer trials")
    if mode != "off" and checkpoints and total_work:
        require(checkpoints_seen and number(result.summary, "feedback_attempts") > 0 and
                any(flag(record, "attempted") for record in checkpoints_seen.values()),
                "active positive checkpoint control never exercised a trial checkpoint")
        if response:
            require(NONE in responses and any(flag(record, "attempted") for record in responses.values()),
                    "response-effective control never exercised baseline prime/actual response capture")
    else:
        for key in ("feedback_attempts", "feedback_metered_work", "feedback_baseline_attempted",
                    "feedback_baseline_report_attempted", "feedback_baseline_metered_work"):
            equal(result.summary, key, 0)
        require(not any(flag(record, "attempted") for record in checkpoints_seen.values()),
                "disabled checkpoint allowance admitted actual work")
    require(number(result.summary, "feedback_attempts") <= checkpoints and
            number(result.summary, "feedback_metered_work") <= total_work,
            "parent controller raised checkpoint count/total work allowance")
    if mode == "off":
        for prefix in ("merger_enrich_global F ", "merger_enrich_global_budget F ", "merger_enrich_baseline F "):
            require(not rows(body, prefix), "global-off parent toggle acquired hidden checkpoint work")
        for key in ("feedback_attempts", "feedback_metered_work", "feedback_baseline_attempted",
                    "feedback_baseline_report_attempted", "feedback_baseline_metered_work"):
            equal(result.summary, key, 0)
        for report in responses.values():
            for key in ("attempted", "available", "work"):
                equal(report, key, 0)
    return policy


def same_producer(left, right):
    require(left.family.read_bytes() == right.family.read_bytes(), "parent control changed neutral saved family")
    require(left.best.read_bytes() == right.best.read_bytes(), "parent control changed neutral saved best")
    fields = ("ordinal", "seed", "effective_selected", "effective_outcomes", "effective_explore_first",
              "proposal_best", "candidate_best", "candidate_actual_ua", "source_nodes", "source_edges",
              "candidate_nodes", "candidate_edges", "round_metered_work", "round_complete")
    def observed(result):
        return [{key: record.get(key) for key in fields}
                for record in rows(result.body, "merger_enrich_proposal F ")]
    require(observed(left) == observed(right), "parent control changed neutral actual producer policy/trajectory")


def fresh_reload(c, result):
    family = c.directory / (result.label + "-reloaded-family.pb")
    best = c.directory / (result.label + "-reloaded-best.pb")
    with machine.Session(c, result.label + "-reload", options(c, "off", "on")) as session:
        session.ready()
        payload = machine.native_load("F", result.family) + machine.native_load("B", result.best)
        payload += b"validate(F,B);\n" + machine.save("F", family) + machine.save("B", best) + b"objects;\n"
        body = machine.done(session.request(0, payload, True), ok=True, committed=6)
        objects(body, 2)
        require(not rows(body, "merger_enrich_global "), "owned reload fabricated a checkpoint")
        objects(machine.done(session.request(1, b"drop(F); drop(B); objects;\n"), ok=True, committed=3), 0)
        session.finish()
    require(result.family.read_bytes() == family.read_bytes() and result.best.read_bytes() == best.read_bytes(),
            "fresh reload changed owned bytes after producer/input retirement")
    receipt = owned(c, result.label + "-reloaded", family, best)
    require(receipt == result.receipt, "fresh reload changed independent Source/observation/whole verification")
    c.outputs[result.label]["reloaded"] = {"family": str(family), "best": str(best), **receipt}


def controls(c, source, incumbent):
    cases = {}
    for label, mode, parent, enabled, effective in (
            ("omitted", "steer", None, 0, 0), ("explicit-off", "steer", "off", 0, 0),
            ("global-off-parent-off", "off", "off", 0, 0),
            ("global-off-parent-on", "off", "on", 1, 0),
            ("observe-parent-off", "observe", "off", 0, 0),
            ("observe-parent-on", "observe", "on", 1, 0),
            ("steer-parent-on", "steer", "on", 1, 1)):
        result = script_case(c, label, source, incumbent, mode, parent)
        check_report(result, mode, enabled, effective)
        cases[label] = result
    same_producer(cases["omitted"], cases["explicit-off"])
    same_producer(cases["global-off-parent-off"], cases["global-off-parent-on"])
    same_producer(cases["observe-parent-off"], cases["observe-parent-on"])
    variations = (
        # This global ceiling also admits the fixture's whole CURRENT sample
        # before retained enrichment; it still must narrow parent128 exactly.
        ("hard-parent-sixty-four", ("--max-search-leaves", "64", "--enrich-feedback-parent-leaves", "128"),
         {"parent_cap": 64, "hard_cap": 64}, 2, 1),
        ("explicit-parent-seven", ("--enrich-feedback-parent-leaves", "7"), {"parent_cap": 7}, 2, 1),
        ("one-selected", (), {"targets": 1}, 1, 0),
        ("response-off", ("--enrich-feedback-response", "off"), {"response": 0}, 2, 0),
        ("checkpoint-zero", ("--enrich-feedback-checkpoints", "0"), {"checkpoints": 0}, 2, 0),
        ("total-work-zero", ("--enrich-feedback-total-work", "0"), {"total_work": 0}, 2, 0),
    )
    for label, extra, expected, targets, effective in variations:
        result = script_case(c, label, source, incumbent, "steer", "on", *extra, targets=targets)
        check_report(result, "steer", 1, effective, **expected)
        if "parent_cap" in expected:
            policy = row(result.body, "merger_enrich_policy F ")
            require(number(policy, "parent_context_max_leaves") > number(policy, "target_max_leaves"),
                    "parent cap incorrectly narrowed to ordinary child band")
    fresh_reload(c, cases["observe-parent-on"])
    fresh_reload(c, cases["steer-parent-on"])


def framed(c, source, incumbent):
    family, best = c.directory / "framed-family.pb", c.directory / "framed-best.pb"
    with machine.Session(c, "framed-parent-on", options(c, "observe", "on")) as session:
        session.ready()
        body = machine.done(session.request(0, global_feedback.load_pair(source, incumbent) +
                                          b"merger_begin(M,S); objects;\n", True), ok=True, committed=4)
        objects(body, 2)
        body = machine.done(session.request(1, handoff() + b"validate(F,B);\n" + machine.save("F", family) +
                                          machine.save("B", best) + b"objects;\n", True), ok=True, committed=5)
        objects(body, 4)
        result = types.SimpleNamespace(body=body, summary=row(body, "merger_enrich F "))
        check_report(result, "observe", 1, 0)
        # Command refusal is request-local and cannot start a checkpoint.
        refusal = machine.done(session.request(2, b"merger_enrich(F,F,M,W,7,1,2,3);\n", True),
                               ok=False, committed=0)
        require(not rows(refusal, "merger_enrich_global "), "refused command started a hidden checkpoint")
        body = machine.done(session.request(3, b"merger_retire(M); drop(S); drop(W); validate(F,B); objects;\n"),
                            ok=True, committed=5)
        objects(body, 2)
        objects(machine.done(session.request(4, b"drop(F); drop(B); objects;\n"), ok=True, committed=3), 0)
        session.finish()
    c.outputs["framed"] = {"family": str(family), "best": str(best), **owned(c, "framed", family, best)}


def invalid_cli(c):
    script = c.directory / "invalid-cli-sentinel.script"
    script.write_text("objects;\n")
    invalid = [("--enrich-feedback-parent-context", value) for value in ("invalid", "ON", "")]
    invalid += [("--enrich-feedback-parent-leaves", value) for value in
                ("0", str(NONE), str(NONE + 1), "-1", "1x")]
    for index, args in enumerate(invalid):
        label = "invalid-parent-cli-%02d" % index
        body = invoke(c, label, [c.executable, "--workers", "1", "--script", script,
                                 "--script-mode", "submission", *args], success=False)
        require(not rows(body, "objects "), "invalid parent CLI executed the script sentinel")
        with machine.Session(c, label + "-session", args) as session:
            session.unframed_refusal()
    for index, option in enumerate(("--enrich-feedback-parent-context", "--enrich-feedback-parent-leaves")):
        invoke(c, "missing-parent-value-%d" % index, [c.executable, option], success=False)


def parser_controls():
    def refuses(function, *args):
        try:
            function(*args)
        except machine.Failure:
            return
        raise machine.Failure("public evidence checker accepted authored contradictory metadata")
    refuses(rows, b"merger_enrich F parent_context_enabled=0 parent_context_enabled=1\n", "merger_enrich F ")
    empty_function = {key: "0" for key in ("available", "changed", "new_function", "before_rows", "after_rows",
                                            "new_profiles", "cheaper_profiles", "maximum_decrease")}
    function_change(empty_function, "")
    refuses(function_change, {**empty_function, "changed": "1"}, "")
    refuses(function_change, {**empty_function, "new_function": "1"}, "")
    request = {key: "1" for key in COORDINATES}
    request.update(leaves="9", eligible="1", in_prefix="1", child_band_bypassed="1", eligibility="eligible")
    refuses(request_evidence, request, 8)
    refuses(request_evidence, {**request, "leaves": "5", "eligible": "0"}, 8)
    target = {key: "0" for key in ("target", "selection_index", "source_root", "original_w_carrier", "trigger_child",
                                  "trigger_clade", "trigger_slot", "starts", "trials", "focused", "region_attempted",
                                  "search_attempted", "search_prepared", "search_started", "search_completed", "ids_available")}
    target.update(scope="historical_producer_input", root_bits_scope="invocation_selected_root_order")
    refuses(target_evidence, {**target, "search_attempted": "1"}, True)
    refuses(target_evidence, {**target, "ids_available": "1"}, False)
    refuses(target_evidence, {**target, "search_started": "1"}, True)
    refuses(target_evidence, {**target, "search_completed": "1"}, True)
    report = {key: "0" for key in ("available", "complete", "baseline_available", "source_bound",
                                    "pattern_bound", "capped", "cancelled")}
    slot = {key: "0" for key in ("slot", "complete", "port_available", "port_changed",
                                  "parent_available", "parent_changed")}
    slot.update(source_root="1", parent="2", clade="3")
    suggestion = dict(trigger_slot="0", trigger_child="1", source_parent="2", trigger_clade="3",
                      available="0", planned="0")
    suggestion_source(suggestion, report, [slot])
    refuses(suggestion_source, {**suggestion, "trigger_child": "9"}, report, [slot])
    refuses(suggestion_source, {**suggestion, "available": "1"}, report, [slot])
    refuses(suggestion_source, {**suggestion, "planned": "1"}, report, [slot])
    placeholder = {key: "0" for key in (
        "current", "attempted", "budget_refused", "cost_available", "estimate_available",
        "response_available", "response_preferred", "parent_context_available", "parent_context_planned",
        "response_preferences", "parent_suggested", "parent_suggestions_omitted", "parent_duplicates", "parent_requests",
        "estimate_uncertain", "pressure", "steered", "defer_neutral", "spend_neutral_exploration")}
    placeholder.update(reason="none", parent_max_leaves="128")
    decision_cap(placeholder, 64)
    decision_cap({**placeholder, "current": "1", "parent_max_leaves": "64"}, 64)
    refuses(decision_cap, {**placeholder, "current": "1"}, 64)
    refuses(decision_cap, {**placeholder, "parent_requests": "1"}, 64)
    refuses(decision_cap, {**placeholder, "steered": "1"}, 64)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--executable", required=True)
    parser.add_argument("--fixture-helper", required=True)
    parser.add_argument("--owned-directory", type=Path)
    parser.add_argument("--io-timeout", type=float, default=180)
    args = parser.parse_args()
    require(args.io_timeout > 0, "positive host I/O timeout required")
    directory = args.owned_directory
    if directory is None:
        directory = Path(tempfile.mkdtemp(prefix="parent-context-frontend-original-"))
    else:
        directory.mkdir(parents=True, exist_ok=False)
    print("parent-context frontend evidence:", directory, flush=True)
    for sig in (signal.SIGINT, signal.SIGTERM):
        signal.signal(sig, machine.interrupted)
    common = ("--memory-bytes", str(128 << 20), "--aggregate-bytes", str(32 << 30),
              "--controller-bytes", str(32 << 20), "--working-bytes", str(32 << 20),
              "--score-bytes", str(32 << 20), "--output-bytes", str(128 << 20),
              "--chart-work", "200000000", "--chart-states", "1000000", "--chart-combinations", "1000000",
              "--chart-patterns", "1000000", "--max-node-site-work", "1000000", "--enrich-target-leaves", "5:5",
              "--enrich-feedback-response", "on", "--enrich-feedback-owner-bytes", str(256 << 20),
              "--enrich-feedback-role-bytes", str(16 << 20), "--enrich-feedback-work", "1000000000",
              "--enrich-feedback-total-work", "2000000000", "--enrich-feedback-checkpoints", "2",
              "--enrich-feedback-every", "1", "--enrich-feedback-soft-work", "1000000000",
              "--enrich-feedback-soft-peak-bytes", str(256 << 20), "--enrich-neutral-rounds", "2")
    c = types.SimpleNamespace(executable=args.executable, helper=args.fixture_helper,
                              directory=directory, timeout=args.io_timeout, common=common, outputs={})
    parser_controls()
    source, raw, incumbent = (directory / name for name in ("source.pb", "raw-witness.pb", "external-best8.pb"))
    invoke(c, "fixture-writer", [c.helper, "--write-fixtures", source, raw, incumbent])
    pins = {str(path): hashlib.sha256(path.read_bytes()).hexdigest() for path in (source, raw, incumbent)}
    invoke(c, "fixture-source-span", [c.helper, "--verify-family", source])
    invoke(c, "fixture-raw-observations", [c.helper, "--verify-observations", raw])
    equal(row(invoke(c, "fixture-external-best", [c.helper, "--verify", incumbent, 8]), "independent_score "), "total", 8)
    controls(c, source, incumbent)
    framed(c, source, incumbent)
    invalid_cli(c)
    require(all(hashlib.sha256(Path(path).read_bytes()).hexdigest() == digest for path, digest in pins.items()),
            "frontend changed an original qualified fixture")
    (directory / "PASS.json").write_text(json.dumps({
        "passed": True, "scope": "parent CLI policy, neutral producers, bounded historical stages and port joins",
        "positive_parent_selection_required": False, "inputs": pins, "owned_outputs": c.outputs,
        "source_contracts": ["parent-context.apuoixy7/PUBLIC-PARENT-CONTEXT-v1.md",
                             "chart-propagation.ftoctmia/PUBLIC-ADAPTER-FORMAT-v1.md"],
    }, indent=2) + "\n")


if __name__ == "__main__":
    main()
