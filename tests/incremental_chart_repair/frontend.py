#!/usr/bin/env python3
"""Independent public cross-generation chart controls; Root alone runs Native."""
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
    "incremental_chart_machine",
    Path(__file__).parents[1] / "machine_session_original" / "machine_session.py")
machine = importlib.util.module_from_spec(_spec)
_spec.loader.exec_module(machine)
require = machine.require


def rows(body, prefix):
    return [{key.decode("ascii"): value.decode("ascii")
             for key, value in re.findall(rb"([A-Za-z_][A-Za-z_0-9]*)=([^\s]+)", line)}
            for line in body.splitlines() if line.startswith(prefix.encode("ascii"))]


def row(body, prefix):
    found = rows(body, prefix)
    require(len(found) == 1, "expected one public row: " + prefix)
    return found[0]


def number(record, name):
    require(name in record, "missing public field " + name)
    value = record[name]
    require(re.fullmatch(r"[0-9]+", value) is not None, "noninteger public field " + name)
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


def arguments(context, **overrides):
    options = dict(context.common)
    options.update(overrides)
    return tuple(str(value) for pair in options.items() for value in pair)


def script(context, label, payload, *, overrides=None, success=True):
    path = context.directory / (label + ".script")
    path.write_bytes(payload)
    return invoke(context, label,
                  [context.executable, "--workers", "1", "--script", path,
                   "--script-mode", "submission", *arguments(context, **(overrides or {}))],
                  success=success)


def objects(body, expected):
    equal(row(body, "objects "), "graphs", expected)


def verify(context, label, tree, source, total, actual_ua=None):
    command = ([context.helper, "--verify", tree, source, total] if source is not None else
               [context.helper, "--verify-whole", tree, total])
    checked = row(invoke(context, label, command), "independent_score ")
    equal(checked, "total", total)
    if actual_ua is not None:
        equal(checked, "actual_ua", actual_ua)
    for name in ("observations_verified", "reference_identity_verified"):
        equal(checked, name, 1)
    equal(checked, "source_member_available", int(source is not None))
    if source is not None:
        equal(checked, "source_member", 1)
    return checked


def binding(record):
    return number(record, "source_slot"), number(record, "source_generation")


def numerical_progress(record):
    return {name: number(record, name) for name in (
        "work", "events", "combinations", "states", "preparation_work", "seed_work",
        "bound_work", "frontier_work", "materialization_work")}


def cumulative(before, after):
    for name in ("work", "combinations", "states", "extension_attempts", "extension_applied",
                 "extension_mapping_work", "extension_metadata_work", "extension_remap_work", "extension_repair_work"):
        require(number(after, name) >= number(before, name), "retained chart counter reset: " + name)
    for name, limit in (("work", "max_work"), ("combinations", "max_combinations"), ("states", "max_states")):
        equal(after, limit, number(before, limit))
        require(number(after, name) <= number(after, limit), "retained chart exceeded captured limit: " + name)


def exact(record, total, *, relaxation=False):
    equal(record, "bound_scope", "source_native_topology_family")
    for name in ("initialized", "completed", "exact", "native_upper_bound_available", "family_lower_bound_available"):
        equal(record, name, 1)
    equal(record, "native_upper_bound", total)
    equal(record, "family_lower_bound", total)
    equal(record, "extension_pending", 0)
    equal(record, "relaxation_requested", int(relaxation))
    equal(record, "relaxation", int(relaxation))
    if not relaxation:
        equal(record, "relaxation_complete", 0)
        equal(record, "relaxed_lower_bound_available", 0)


def pending(before, record):
    equal(record, "update_route", "incremental")
    for name in ("extension_attempted", "extended", "extension_adopted", "extension_pending"):
        equal(record, name, 1)
    for name in ("completed", "exact", "native_upper_bound_available", "family_lower_bound_available",
                 "relaxation_complete", "relaxed_lower_bound_available"):
        equal(record, name, 0)
    equal(record, "previous_source_slot", binding(before)[0])
    equal(record, "previous_source_generation", binding(before)[1])
    equal(record, "source_slot", number(record, "proposed_source_slot"))
    equal(record, "source_generation", number(record, "proposed_source_generation"))
    equal(record, "extension_applied", number(before, "extension_applied") + 1)
    equal(record, "extension_previous_value_available", 1)
    equal(record, "extension_previous_value", number(before, "native_upper_bound"))
    equal(record, "extension_observations_rebound", 1)
    cumulative(before, record)


def watch(session, identity, node, total, *, ready=False, name="C"):
    payload = ("chart_frontier(%s,%d);\n" % (name, node)).encode("ascii")
    record = row(machine.done(session.request(identity, payload), ok=True, committed=1), "chart_frontier " + name + " ")
    equal(record, "node", node)
    equal(record, "is_ua", 0)
    equal(record, "bound_scope", "source_qualified_subtree_inside")
    equal(record, "relaxed_inside_available", 0)
    if ready or flag(record, "frontier_complete"):
        equal(record, "frontier_complete", 1)
        equal(record, "coherent_inside_available", 1)
        equal(record, "coherent_inside", total)
    return identity + 1, record


def repaired(before, record, total):
    exact(record, total)
    cumulative(before, record)
    require(number(record, "extension_reused_nodes") > 0, "repair cold-rebuilt all Source frontiers")
    require(number(record, "extension_repaired_nodes") > 0, "changed Source completed without repaired nodes")
    require(number(record, "extension_cheaper_rows") > 0, "same-profile cost decrease was not reported")
    require(number(record, "extension_evaluated_products") > 0, "changed Source products were not evaluated")


def extend_and_repair(session, identity, before, source_name, old_name, node, total):
    payload = ("chart_extend(C,%s);\n" % source_name).encode("ascii")
    extended = row(machine.done(session.request(identity, payload, True), ok=True, committed=1), "chart_extend C ")
    identity += 1
    pending(before, extended)
    machine.done(session.request(identity, ("drop(%s);\n" % old_name).encode("ascii")), ok=True, committed=1)
    identity += 1
    observed = row(machine.done(session.request(identity, b"chart_advance(C,0);\n"), ok=True, committed=1),
                   "chart_advance C ")
    identity += 1
    require(numerical_progress(observed) == numerical_progress(extended), "zero quota repaired Source rows")
    equal(observed, "extension_pending", 1)
    identity, _ = watch(session, identity, node, total)
    advanced = row(machine.done(session.request(identity, b"chart_advance(C,1);\n"), ok=True, committed=1),
                   "chart_advance C ")
    identity += 1
    require(number(advanced, "events_delta") <= 1 and
            number(advanced, "combinations_delta") + number(advanced, "bound_patterns_delta") <= 1,
            "repair refilled a closed-event quota")
    cumulative(extended, advanced)
    if not flag(advanced, "completed"):
        for name in ("exact", "family_lower_bound_available", "relaxed_lower_bound_available"):
            equal(advanced, name, 0)
        if flag(advanced, "native_upper_bound_available"):
            require(number(advanced, "native_upper_bound") >= total, "partial repair invented a suboptimum upper bound")
        advanced = row(machine.done(session.request(identity, b"chart_advance(C,1000000);\n"),
                                    ok=True, committed=1), "chart_advance C ")
        identity += 1
    repaired(extended, advanced, total)
    identity, frontier = watch(session, identity, node, total, ready=True)
    return identity, advanced, frontier


def rejected_extensions(session, identity, before):
    for proposed in ("Subset", "Bad"):
        payload = ("chart_extend(C,%s);\n" % proposed).encode("ascii")
        rejected = row(machine.done(session.request(identity, payload, True), ok=False, committed=0), "chart_extend C ")
        identity += 1
        route = rejected.get("update_route")
        require(route in ("unattempted", "refused"), "refused extension silently ran cold")
        equal(rejected, "extension_attempted", int(route == "refused"))
        equal(rejected, "extended", 0)
        if route == "refused":
            equal(rejected, "extension_adopted", 0)
        require(binding(rejected) == binding(before), "refused update changed current Source authority")
        exact(rejected, 3)
        cumulative(before, rejected)
        equal(rejected, "extension_applied", number(before, "extension_applied"))
        before = row(machine.done(session.request(identity, b"chart_status(C);\n"), ok=True, committed=1),
                     "chart_status C ")
        identity += 1
        exact(before, 3)
    return identity, before


def finish(session, identity, output, owner, total, *, checkpoint=False):
    operation = "checkpoint" if checkpoint else "finish"
    verb = "chart_" + operation
    payload = f"{verb}({output},{owner});\n".encode("ascii")
    record = row(machine.done(session.request(identity, payload), ok=True, committed=1), verb + " " + output + " ")
    for name in (operation + "_attempted", operation + "_admitted", "last_finish_published", "last_finish_verified",
                 "last_finish_source_verified", "checked_upper_bound_available", "checked_witness_current"):
        equal(record, name, 1)
    if checkpoint:
        equal(record, "finish_attempted", 0)
        equal(record, "finish_admitted", 0)
    equal(record, "last_finish_total", total)
    equal(record, "checked_upper_bound", total)
    equal(record, "checked_source_slot", binding(record)[0])
    equal(record, "checked_source_generation", binding(record)[1])
    return identity + 1, record


def direct_updates(context, fixtures, node):
    s0, s1, s2, subset, bad, baseline = fixtures
    paths = [context.directory / name for name in ("owned-old5.pb", "owned-repaired3.pb", "owned-cold3.pb")]
    with machine.Session(context, "direct-updates", arguments(context)) as session:
        session.ready()
        payload = b"".join(machine.native_load(name, path) for name, path in
                            zip(("S0", "S1", "S2", "Subset", "Bad", "W"), fixtures))
        payload += b"chart_begin(C,S0); chart_advance(C,1000000);\n"
        body = machine.done(session.request(0, payload, True), ok=True, committed=8)
        current = row(body, "chart_advance C "); exact(current, 5)
        base_work = number(current, "work")
        identity, current = finish(session, 1, "Cp0", "C", 5, checkpoint=True)
        equal(current, "extension_applied", 0)
        machine.done(session.request(identity, b"drop(Cp0);\n"), ok=True, committed=1)
        identity, _ = watch(session, identity + 1, node, 5, ready=True)
        identity, current, _ = extend_and_repair(session, identity, current, "S1", "S0", node, 4)
        equal(current, "checkpoint_attempted", 0)
        identity, current = finish(session, identity, "Cp1", "C", 4, checkpoint=True)
        equal(current, "extension_applied", 1)
        machine.done(session.request(identity, b"drop(Cp1);\n"), ok=True, committed=1)
        identity += 1
        identity, current, warm_frontier = extend_and_repair(session, identity, current, "S2", "S1", node, 3)
        warm_binding = binding(current)
        identity, current = rejected_extensions(session, identity, current)
        identity, warm = finish(session, identity, "Warm", "C", 3)
        machine.done(session.request(identity, b"chart_end(C); chart_begin(D,S2); chart_advance(D,1000000);\n"),
                     ok=True, committed=3)
        identity += 1
        cold = row(machine.done(session.request(identity, b"chart_status(D);\n"), ok=True, committed=1), "chart_status D ")
        identity += 1
        exact(cold, 3)
        require(binding(cold) == warm_binding, "cold comparison changed its final immutable Source")
        equal(cold, "extension_applied", 0)
        identity, cold_frontier = watch(session, identity, node, 3, ready=True, name="D")
        identity, cold = finish(session, identity, "Cold", "D", 3)
        payload = b"chart_end(D); drop(S2); drop(Subset); drop(Bad); validate(W,Warm,Cold);\n"
        payload += machine.save("W", paths[0]) + machine.save("Warm", paths[1]) + machine.save("Cold", paths[2])
        body = machine.done(session.request(identity, payload + b"objects;\n", True), ok=True, committed=9)
        objects(body, 3); session.finish()
    artifacts = [("old", paths[0], s0, 5, 0),
                 ("warm", paths[1], s2, 3, number(warm, "last_finish_actual_ua")),
                 ("cold", paths[2], s2, 3, number(cold, "last_finish_actual_ua"))]
    for label, path, source, total, ua in artifacts:
        verify(context, label + "-independent", path, source, total, ua)
    return base_work, artifacts


def cumulative_cap(context, fixtures, base_work):
    require(0 < base_work < machine.U64 - 1, "fixture work cannot form finite cap")
    output = context.directory / "cap-preserved5.pb"
    options = arguments(context, **{"--chart-work": base_work + 1})
    with machine.Session(context, "cumulative-cap", options) as session:
        session.ready()
        payload = machine.native_load("S0", fixtures[0]) + machine.native_load("S1", fixtures[1])
        payload += machine.native_load("W", fixtures[5]) + b"chart_begin(C,S0); chart_advance(C,1000000);\n"
        before = row(machine.done(session.request(0, payload, True), ok=True, committed=5), "chart_advance C ")
        exact(before, 5); equal(before, "work", base_work)
        for identity in (1, 3):
            refused = row(machine.done(session.request(identity, b"chart_extend(C,S1);\n"), ok=False, committed=0), "chart_extend C ")
            equal(refused, "extended", 0)
            require(refused.get("update_route") in ("unattempted", "refused"), "work cap silently ran cold")
            require(binding(refused) == binding(before), "work refusal replaced the Source")
            after = row(machine.done(session.request(identity + 1, b"chart_status(C);\n"), ok=True, committed=1), "chart_status C ")
            exact(after, 5); cumulative(before, after)
            equal(after, "max_work", base_work + 1)
            equal(after, "extension_applied", 0)
            before = after
        machine.done(session.request(5, b"drop(S1);\n"), ok=True, committed=1)
        machine.done(session.request(6, b"drop(S0);\n"), ok=False, committed=0)
        payload = b"chart_end(C); drop(S0); validate(W);\n" + machine.save("W", output) + b"objects;\n"
        objects(machine.done(session.request(7, payload, True), ok=True, committed=5), 1)
        session.finish()
    verify(context, "cap-preserved-independent", output, fixtures[0], 5, 0)


def check_history(history, observed, previous, mode, *, exhausted=False):
    equal(history, "scope", "merger_retained_checkpoint_history")
    if mode == "cold":
        equal(history, "active", 0)
        equal(observed, "route", "cold_reference")
        equal(observed, "incremental_accepted", 0)
        equal(observed, "cold_fallback_used", 0)
    else:
        for name in ("observed", "active", "supplied", "has_source"):
            equal(history, name, 1)
        equal(history, "created", int(previous is None))
        equal(history, "calls_before", number(previous, "calls") if previous else 0)
        equal(history, "work_before", number(previous, "lifetime_work") if previous else 0)
        if previous:
            equal(history, "generation_before", number(previous, "retained_generation"))
        require(number(history, "calls") >= number(history, "calls_before") and
                number(history, "lifetime_work") >= number(history, "work_before"), "merger session was reset/refilled")
        require(number(history, "lifetime_work") <= number(history, "session_work_limit"), "session work cap was raised")
        require(number(history, "reserved_bytes") > 0 and number(history, "owned_bytes") > 0,
                "retained Source/chart ownership was not charged")
        if exhausted:
            equal(observed, "route", "retained_refused")
            equal(observed, "owner_exhausted", 1)
            equal(observed, "cold_fallback_used", 0)
            for name in ("family_value_available", "family_value_exact", "whole_total_available", "cost_complete"):
                equal(observed, name, 0)
            return
        equal(history, "calls", number(history, "calls_before") + 1)
        require(number(history, "lifetime_work") > number(history, "work_before"), "checkpoint call had no newly paid work")
        if previous:
            require(observed.get("route") in ("retained_repair", "retained_unchanged"), "ordinary route silently rebuilt cold")
            equal(observed, "reused_frontiers", 1)
            if observed["route"] == "retained_repair":
                equal(observed, "incremental_accepted", 1)
                require(number(observed, "chart_extension_reused_nodes") > 0, "ordinary route did not reuse Source rows")
        else:
            equal(observed, "route", "retained_initialize")
    if mode != "cold":
        equal(observed, "repair_ready", 1)
    for name in ("current_source_ready", "family_value_available", "family_value_exact",
                 "whole_total_available", "whole_verified", "family_member_verified", "cost_complete"):
        equal(observed, name, 1)
    equal(observed, "chart_relaxation_requested", 0)
    equal(observed, "chart_relaxation", 0)
    equal(observed, "chart_relaxed_lower_bound_available", 0)
    equal(observed, "published_family_optimum_available", 0)
    equal(observed, "unrestricted_optimum_claim", 0)
    require(number(observed, "chart_work_delta") <= number(observed, "chart_work"), "per-call chart delta exceeded lifetime chart work")


def ordinary(context, fixtures, *, mode="incremental", calls_limit=8, fallback="refuse"):
    label = mode + "-calls" + str(calls_limit)
    options = arguments(context, **{"--enrich-global-feedback": "observe", "--enrich-feedback-update": mode,
        "--enrich-feedback-fallback": fallback, "--enrich-feedback-owner-bytes": 256 << 20,
        "--enrich-feedback-role-bytes": 16 << 20, "--enrich-feedback-source-bytes": 128 << 20,
        "--enrich-feedback-session-calls": calls_limit, "--enrich-feedback-session-work": 4000000000,
        "--enrich-feedback-work": 1000000000, "--enrich-feedback-total-work": 2000000000,
        "--enrich-feedback-checkpoints": 1, "--enrich-feedback-every": 1, "--enrich-target-leaves": "2:2"})
    reports = []; artifacts = []
    with machine.Session(context, label, options) as session:
        session.ready()
        payload = machine.native_load("S0", fixtures[0]) + machine.native_load("A1", fixtures[1])
        payload += machine.native_load("A2", fixtures[2]) + machine.native_load("W", fixtures[5])
        payload += b"merger_begin(M,S0); drop(S0);\n"
        machine.done(session.request(0, payload, True), ok=True, committed=6)
        for index in range(3):
            family, best = "F%d" % index, "B%d" % index
            fpath = context.directory / (label + "-" + family + ".pb")
            bpath = context.directory / (label + "-" + best + ".pb")
            payload = b""; prefix_count = 0
            if index:
                payload += ("merger_add(M,F%d); drop(F%d); merger_add(M,A%d); drop(A%d);\n" %
                            (index - 1, index - 1, index, index)).encode("ascii")
                prefix_count = 4
            prior = "W" if not index else "B%d" % (index - 1)
            payload += ("merger_enrich(%s,%s,M,%s,7,1,1,1); validate(%s,%s);\n" %
                        (family, best, prior, family, best)).encode("ascii")
            payload += machine.save(family, fpath) + machine.save(best, bpath)
            payload += ("drop(%s);\n" % prior).encode("ascii")
            body = machine.done(session.request(index + 1, payload, True), ok=True, committed=prefix_count + 5)
            summary = row(body, "merger_enrich " + family + " ")
            for key in ("accepted", "published", "checkpoint_available", "family_available"):
                equal(summary, key, 1)
            equal(summary, "published_family_optimum_available", 0)
            policy = row(body, "merger_enrich_policy " + family + " ")
            equal(policy, "checkpoint_update", mode); equal(policy, "checkpoint_fallback", fallback)
            equal(policy, "chart_relaxation_requested", 0)
            history = row(body, "merger_enrich_session " + family + " ")
            observed = row(body, "merger_enrich_global " + family + " ")
            proposal = row(body, "merger_enrich_proposal " + family + " ")
            equal(observed, "scope", "checkpoint_actual_whole_source")
            equal(observed, "candidate_generation", number(proposal, "candidate_generation"))
            if not (mode == "incremental" and index >= calls_limit):
                equal(observed, "source_nodes", number(proposal, "candidate_nodes"))
                equal(observed, "source_edges", number(proposal, "candidate_edges"))
            check_history(history, observed, reports[-1][0] if reports else None,
                          mode, exhausted=mode == "incremental" and index >= calls_limit)
            reports.append((history, observed))
            artifacts.append((label + "-" + best, bpath, fpath if flag(summary, "best_member_verified") else None,
                              number(summary, "best_global_total"), number(summary, "best_global_actual_ua")))
        body = machine.done(session.request(4, b"merger_retire(M); drop(F2); validate(B2); objects;\n"),
                            ok=True, committed=4)
        objects(body, 1); session.finish()
    for item in artifacts:
        verify(context, item[0] + "-independent", *item[1:])
    return artifacts[-1:]


def reload_owned(context, artifacts):
    payload = b""; copies = []
    for index, (label, path, source, total, ua) in enumerate(artifacts):
        name = "P%d" % index; copied = context.directory / (label + "-reloaded.pb")
        payload += machine.native_load(name, path) + ("validate(%s);\n" % name).encode("ascii")
        payload += machine.save(name, copied) + ("drop(%s);\n" % name).encode("ascii")
        copies.append((label, copied, source, total, ua))
    with machine.Session(context, "fresh-owned-reload", arguments(context)) as session:
        session.ready()
        body = machine.done(session.request(0, payload + b"objects;\n", True), ok=True, committed=4 * len(artifacts) + 1)
        objects(body, 0); session.finish()
    for label, path, source, total, ua in copies:
        verify(context, label + "-reloaded-independent", path, source, total, ua)


def invalid_cli(context):
    path = context.directory / "valid-empty.script"; path.write_text("objects;\n")
    options = (("--chart-relaxation", "yes"), ("--enrich-feedback-update", "warm"),
               ("--enrich-feedback-fallback", "retry"), ("--enrich-feedback-source-bytes", "0"),
               ("--enrich-feedback-session-calls", "0"), ("--enrich-feedback-session-work", "0"),
               ("--enrich-feedback-source-bytes", str(machine.U64)),
               ("--enrich-feedback-session-calls", "-1"),
               ("--enrich-feedback-session-work", str(machine.U64 + 1)))
    for index, extra in enumerate(options):
        label = "invalid-cli-%d" % index
        body = invoke(context, label + "-script", [context.executable, "--script", path,
                      "--script-mode", "submission", *extra], success=False)
        require(not rows(body, "objects "), "invalid CLI executed a script prefix")
        with machine.Session(context, label + "-session", extra) as session:
            session.unframed_refusal()
    for index, option in enumerate(("--chart-relaxation", "--enrich-feedback-update", "--enrich-feedback-fallback",
                                    "--enrich-feedback-source-bytes", "--enrich-feedback-session-calls", "--enrich-feedback-session-work")):
        invoke(context, "missing-cli-%d" % index, [context.executable, option], success=False)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--executable", required=True); parser.add_argument("--fixture-helper", required=True)
    parser.add_argument("--owned-directory", type=Path); parser.add_argument("--io-timeout", type=float, default=180)
    args = parser.parse_args(); require(args.io_timeout > 0, "positive timeout required")
    directory = args.owned_directory
    if directory is None:
        directory = Path(tempfile.mkdtemp(prefix="incremental-chart-frontend-original-"))
    else:
        directory.mkdir(parents=True, exist_ok=False)
    print("incremental chart frontend evidence:", directory, flush=True)
    common = {"--memory-bytes": 128 << 20, "--aggregate-bytes": 32 << 30,
              "--controller-bytes": 32 << 20, "--score-bytes": 32 << 20,
              "--working-bytes": 32 << 20, "--output-bytes": 128 << 20,
              "--chart-work": 200000000, "--chart-states": 1000000,
              "--chart-combinations": 1000000, "--chart-patterns": 1000000,
              "--max-node-site-work": 1000000, "--chart-relaxation": "off"}
    context = types.SimpleNamespace(executable=args.executable, helper=args.fixture_helper,
                                    directory=directory, timeout=args.io_timeout, common=common)
    fixtures = tuple(directory / name for name in ("source0.pb", "source1.pb", "source2.pb", "subset.pb", "badobs.pb", "baseline5.pb"))
    fixture = row(invoke(context, "fixture-writer", [context.helper, "--write-fixtures", *fixtures]), "independent_fixture ")
    for name, value in (("source0_total", 5), ("source1_total", 4), ("source2_total", 3), ("subset_total", 4), ("observations", 7)):
        equal(fixture, name, value)
    pins = {str(path): hashlib.sha256(path.read_bytes()).hexdigest() for path in fixtures}
    verify(context, "baseline-independent", fixtures[5], fixtures[0], 5, 0)
    base_work, artifacts = direct_updates(context, fixtures, number(fixture, "changed"))
    cumulative_cap(context, fixtures, base_work)
    artifacts += ordinary(context, fixtures)
    artifacts += ordinary(context, fixtures, mode="cold")
    artifacts += ordinary(context, fixtures, calls_limit=1, fallback="cold")
    reload_owned(context, artifacts); invalid_cli(context)
    require(all(hashlib.sha256(Path(path).read_bytes()).hexdigest() == digest for path, digest in pins.items()),
            "frontend modified an original fixture")
    (directory / "PASS.json").write_text(json.dumps({"passed": True, "inputs": pins,
        "scope": "current-Source repair/readiness, current root/node cold parity, bounded retained ordinary integration and owned trees",
        "full_profile_dictionary_equivalence_claim": False, "unrestricted_optimum_claim": False}, indent=2) + "\n")


if __name__ == "__main__":
    main()
