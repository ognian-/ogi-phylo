#!/usr/bin/env python3
"""Independent public chart-seeding frontend controls; Root alone runs Native."""
import argparse
import hashlib
import importlib.util
import itertools
import json
from pathlib import Path
import re
import subprocess
import tempfile
import types

_spec = importlib.util.spec_from_file_location(
    "source_chart_seed_machine",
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


def arguments(context, controls=None, **overrides):
    options = dict(context.common)
    if controls is not None:
        first, reuse, reductions = controls
        options.update({"--chart-seed-mode": "first-parse" if first else "all-nodes",
                        "--chart-singleton-reuse": "on" if reuse else "off",
                        "--chart-reductions": "unit" if reductions else "general"})
    options.update(overrides)
    return tuple(str(value) for pair in options.items() for value in pair)


def script(context, label, payload, controls=None, *, overrides=None, success=True):
    path = context.directory / (label + ".script")
    path.write_bytes(payload)
    return invoke(context, label,
                  [context.executable, "--workers", "1", "--script", path,
                   "--script-mode", "submission",
                   *arguments(context, controls, **(overrides or {}))], success=success)


def objects(body, expected):
    equal(row(body, "objects "), "graphs", expected)


def verify(context, label, path, expected, actual_ua):
    checked = row(invoke(context, label, [context.helper, "--verify-exact", path, expected]),
                  "independent_score ")
    equal(checked, "total", expected)
    equal(checked, "actual_ua", actual_ua)
    for name in ("source_member", "observations_verified", "reference_identity_verified"):
        equal(checked, name, 1)
    return checked


def check_controls(record, requested=(True, True, True), *, prefix="", eligible=True):
    first, reuse, reductions = requested
    for name, value in (("first_parse_seed_requested", first),
                        ("singleton_reuse_requested", reuse),
                        ("unit_reductions_requested", reductions),
                        ("first_parse_seed", first and eligible),
                        ("singleton_reuse", reuse and eligible),
                        ("unit_reductions", reductions)):
        equal(record, prefix + name, int(value))
    equal(record, prefix + "seed_controls_available", 1)
    equal(record, prefix + "first_parse_seed_fallback", int(first and not eligible))
    equal(record, prefix + "singleton_reuse_fallback", int(reuse and not eligible))
    for name in ("seed_plan_ready", "first_parse_value_available"):
        flag(record, prefix + name)
    for name in ("first_parse_value", "seed_planned_nodes", "seed_skipped_nodes",
                 "seed_selection_work", "deterministic_nodes", "deterministic_work",
                 "singleton_frontiers", "binary_join_patterns", "unit_edge_reductions"):
        number(record, prefix + name)
    if not (first and eligible):
        equal(record, prefix + "first_parse_value_available", 0)
    if not (reuse and eligible):
        equal(record, prefix + "singleton_frontiers", 0)
    if not reductions:
        equal(record, prefix + "binary_join_patterns", 0)
        equal(record, prefix + "unit_edge_reductions", 0)


def progress(record):
    names = ("work", "events", "combinations", "states", "preparation_work", "seed_work",
             "bound_work", "frontier_work", "materialization_work", "seeded_nodes",
             "completed_nodes", "bound_patterns_completed")
    result = {name: number(record, name) for name in names}
    for name in ("completed", "exact", "native_upper_bound_available",
                 "family_lower_bound_available", "first_parse_value_available"):
        result[name] = flag(record, name)
    require(record.get("phase") in {"unavailable", "seed", "seed_root", "relaxation", "frontier",
                                    "root", "complete", "stopped"}, "unknown public chart phase")
    result["phase"] = record["phase"]
    return result


def inspect_frontiers(session, identity, node_count, *, complete):
    unseeded = 0
    for node in range(node_count):
        payload = ("chart_frontier(C,%d);\n" % node).encode("ascii")
        record = row(machine.done(session.request(identity, payload), ok=True, committed=1),
                     "chart_frontier C ")
        identity += 1
        equal(record, "node", node)
        if flag(record, "is_ua"):
            equal(record, "bound_scope", "source_native_topology_family")
        else:
            equal(record, "bound_scope", "source_qualified_subtree_inside")
            if complete:
                equal(record, "frontier_complete", 1)
                equal(record, "coherent_inside_available", 1)
            elif not flag(record, "seed_available"):
                unseeded += 1
    require(complete or unseeded > 0, "off-parse Source nodes unexpectedly acquired seed availability")
    return identity


def retained_seed(context, source):
    seed_path = context.directory / "retained-first2.pb"
    best_path = context.directory / "retained-optimum1.pb"
    with machine.Session(context, "retained-seed", arguments(context)) as session:
        session.ready()
        machine.done(session.request(0, machine.native_load("S", source)), ok=True, committed=1)
        begun = row(machine.done(session.request(1, b"chart_begin(C,S);\n"), ok=True, committed=1),
                    "chart_begin C ")
        check_controls(begun)
        equal(begun, "bound_scope", "source_native_topology_family")
        for name in ("native_upper_bound_available", "first_parse_value_available", "family_lower_bound_available"):
            equal(begun, name, 0)
        equal(begun, "initialized", 1)
        equal(begun, "seed_plan_ready", 1)
        require(number(begun, "seed_planned_nodes") + number(begun, "seed_skipped_nodes") ==
                number(begun, "nodes") - 1 and number(begun, "seed_skipped_nodes") > 0,
                "first-parse preparation discarded its actual Source scope")
        observed = row(machine.done(session.request(2, b"chart_advance(C,0);\n"), ok=True, committed=1),
                       "chart_advance C ")
        require(progress(observed) == progress(begun), "zero quota performed numerical chart work")
        identity = 3
        for _ in range(128):
            previous = observed
            observed = row(machine.done(session.request(identity, b"chart_advance(C,1);\n"),
                                        ok=True, committed=1), "chart_advance C ")
            identity += 1
            require(number(observed, "events_delta") <= 1 and
                    number(observed, "combinations_delta") + number(observed, "bound_patterns_delta") <= 1,
                    "one closed-event quota was refilled")
            require(number(observed, "work") >= number(previous, "work") and
                    number(observed, "events") >= number(previous, "events"), "chart counters were reset")
            if flag(observed, "native_upper_bound_available"):
                break
            equal(observed, "completed", 0)
            equal(observed, "terminal", 0)
        require(flag(observed, "native_upper_bound_available"), "tiny first Source parse never closed")
        check_controls(observed)
        for name in ("completed", "exact", "family_lower_bound_available", "checked_upper_bound_available"):
            equal(observed, name, 0)
        equal(observed, "native_upper_bound", 2)
        equal(observed, "first_parse_value_available", 1)
        equal(observed, "first_parse_value", 2)
        equal(observed, "seeded_nodes", number(observed, "seed_planned_nodes"))
        identity = inspect_frontiers(session, identity, number(observed, "nodes"), complete=False)
        finish_and_complete(context, session, identity, observed, seed_path, best_path)
        session.finish()
    verify(context, "retained-seed-independent", seed_path, 2, 0)
    verify(context, "retained-best-independent", best_path, 1, 0)
    return [("retained-first", seed_path, 2, 0), ("retained-best", best_path, 1, 0)]


def finish_and_complete(context, session, identity, seed, seed_path, best_path):
    status = row(machine.done(session.request(identity, b"chart_status(C);\n"), ok=True, committed=1),
                 "chart_status C ")
    identity += 1
    require(progress(status) == progress(seed), "frontier inspection performed numerical chart work")
    finished = row(machine.done(session.request(identity, b"chart_finish(P,C);\n"),
                               ok=True, committed=1), "chart_finish P ")
    identity += 1
    for name in ("finish_attempted", "finish_admitted", "last_finish_published", "last_finish_verified",
                 "last_finish_source_verified", "checked_upper_bound_available", "checked_witness_current"):
        equal(finished, name, 1)
    for name, value in {"last_finish_total": 2, "last_finish_actual_ua": 0,
                        "checked_upper_bound": 2, "checked_actual_ua": 0, "exact": 0}.items():
        equal(finished, name, value)
    completed = row(machine.done(session.request(identity, b"chart_advance(C,1000000);\n"),
                                ok=True, committed=1), "chart_advance C ")
    identity += 1
    check_controls(completed)
    for name in ("completed", "exact", "native_upper_bound_available", "family_lower_bound_available",
                 "first_parse_value_available", "checked_upper_bound_available", "checked_witness_current"):
        equal(completed, name, 1)
    for name, value in {"native_upper_bound": 1, "family_lower_bound": 1, "first_parse_value": 2,
                        "checked_upper_bound": 2, "checked_actual_ua": 0}.items():
        equal(completed, name, value)
    require(number(completed, "work") >= number(finished, "work"), "materialization refilled chart work")
    identity = inspect_frontiers(session, identity, number(completed, "nodes"), complete=True)
    machine.done(session.request(identity, b"chart_finish(NoSecond,C);\n"), ok=False, committed=0)
    identity += 1
    machine.done(session.request(identity, b"drop(S);\n"), ok=False, committed=0)
    identity += 1
    status = row(machine.done(session.request(identity, b"chart_status(C);\n"), ok=True, committed=1),
                 "chart_status C ")
    identity += 1
    require(progress(status) == progress(completed), "inspection/refusal replayed or refilled completed work")
    payload = b"chart_end(C); chart_free(B,S); drop(S); validate(P,B);\n"
    payload += machine.save("P", seed_path) + machine.save("B", best_path) + b"objects;\n"
    body = machine.done(session.request(identity, payload, True), ok=True, committed=7)
    receipt = row(body, "chart_free B ")
    check_controls(receipt)
    for name, value in {"exact": 1, "published": 1, "chart_score": 1, "total": 1, "actual_ua": 0}.items():
        equal(receipt, name, value)
    objects(body, 2)


def capped_seed(context, source):
    options = arguments(context, **{"--chart-combinations": 1})
    with machine.Session(context, "capped-first-parse", options) as session:
        session.ready()
        payload = machine.native_load("S", source) + b"chart_begin(C,S);\n"
        body = machine.done(session.request(0, payload, True), ok=True, committed=2)
        check_controls(row(body, "chart_begin C "))
        capped = row(machine.done(session.request(1, b"chart_advance(C,1000000);\n"),
                                 ok=True, committed=1), "chart_advance C ")
        check_controls(capped)
        equal(capped, "stop", "combination_limit")
        equal(capped, "terminal", 1)
        equal(capped, "initialized", 1)
        for name in ("completed", "exact", "native_upper_bound_available", "family_lower_bound_available",
                     "first_parse_value_available", "checked_upper_bound_available"):
            equal(capped, name, 0)
        require(number(capped, "combinations") <= 1 and
                number(capped, "work") <= number(capped, "max_work"), "capped chart allowance was raised")
        machine.done(session.request(2, b"chart_finish(NoTree,C);\n"), ok=False, committed=0)
        status = row(machine.done(session.request(3, b"chart_status(C);\n"), ok=True, committed=1),
                     "chart_status C ")
        require(progress(status) == progress(capped), "failed seed publication replayed chart work")
        equal(status, "finish_attempted", 1)
        equal(status, "checked_upper_bound_available", 0)
        equal(status, "last_finish_published", 0)
        observed = row(machine.done(session.request(4, b"chart_advance(C,0);\n"), ok=True, committed=1),
                       "chart_advance C ")
        require(progress(observed) == progress(status), "observation refilled a terminal chart")
        body = machine.done(session.request(5, b"chart_end(C); drop(S); objects;\n"),
                            ok=True, committed=3)
        objects(body, 0)
        session.finish()


def one_shot_controls(context, source):
    artifacts = []
    configurations = [("default", None)]
    configurations += [("mode-%d%d%d" % tuple(map(int, controls)), controls)
                       for controls in itertools.product((False, True), repeat=3)]
    for label, controls in configurations:
        output = context.directory / (label + "-best.pb")
        payload = machine.native_load("S", source) + b"chart_free(B,S); drop(S); validate(B);\n"
        payload += machine.save("B", output) + b"objects;\n"
        body = script(context, label, payload, controls)
        receipt = row(body, "chart_free B ")
        equal(receipt, "score_domain", "free_native_topology_family")
        for name in ("accepted", "score_available", "exact", "chart_completed", "chart_optimal",
                     "native_witness_available", "published", "verified", "whole_total_available"):
            equal(receipt, name, 1)
        equal(receipt, "chart_score", 1)
        equal(receipt, "total", 1)
        equal(receipt, "actual_ua", 0)
        requested = controls if controls is not None else (True, True, True)
        check_controls(receipt, requested)
        if requested[0]:
            equal(receipt, "first_parse_value_available", 1)
            equal(receipt, "first_parse_value", 2)
            require(number(receipt, "first_parse_value") > number(receipt, "chart_score"),
                    "first Source parse was presented as the completed family optimum")
        objects(body, 1)
        verify(context, label + "-independent", output, 1, 0)
        if controls is None:
            artifacts.append((label, output, 1, 0))
    for label, controls in (("score-only-first", (True, True, True)),
                            ("score-only-reference", (False, False, False))):
        payload = machine.native_load("S", source) + b"chart_free(Unowned,S); drop(S); objects;\n"
        body = script(context, label, payload, controls, overrides={"--chart-outputs": 0})
        receipt = row(body, "chart_free Unowned ")
        equal(receipt, "score_domain", "free_native_topology_family")
        check_controls(receipt, controls)
        for name in ("accepted", "score_available", "exact", "chart_completed", "chart_optimal",
                     "native_witness_available"):
            equal(receipt, name, 1)
        for name in ("published", "whole_total_available"):
            equal(receipt, name, 0)
        equal(receipt, "chart_score", 1)
        if controls[0]:
            equal(receipt, "first_parse_value_available", 1)
            equal(receipt, "first_parse_value", 2)
        objects(body, 0)
    return artifacts


def whole_source_checkpoint(context, source, incumbent):
    overrides = {"--enrich-global-feedback": "observe", "--enrich-feedback-owner-bytes": 256 << 20,
                 "--enrich-feedback-role-bytes": 16 << 20, "--enrich-feedback-work": 1000000000,
                 "--enrich-feedback-total-work": 2000000000, "--enrich-feedback-checkpoints": 1,
                 "--enrich-feedback-every": 1, "--enrich-target-leaves": "2:2"}
    for label, controls in (("global-first", (True, True, True)),
                            ("global-reference", (False, False, False))):
        output = context.directory / (label + "-best1.pb")
        payload = machine.native_load("S", source) + machine.native_load("W", incumbent)
        payload += b"merger_begin(M,S); drop(S); merger_enrich(F,B,M,W,7,1,1,1);\n"
        payload += b"merger_retire(M); drop(W); validate(F,B); drop(F);\n"
        payload += machine.save("B", output) + b"objects;\n"
        body = script(context, label, payload, controls, overrides=overrides)
        summary = row(body, "merger_enrich F ")
        for name in ("accepted", "published", "checkpoint_available", "family_available",
                     "keeper_incumbent_verified", "reference_identity_preserved"):
            equal(summary, name, 1)
        equal(summary, "best_global_total", 1)
        equal(summary, "best_global_actual_ua", 0)
        equal(summary, "feedback_attempts", 1)
        equal(summary, "published_family_optimum_available", 0)
        policy = row(body, "merger_enrich_policy F ")
        for name, value in zip(("first_parse_seed", "singleton_reuse", "unit_reductions"), controls):
            equal(policy, "chart_" + name + "_requested", int(value))
        observed = row(body, "merger_enrich_global F ")
        proposal = row(body, "merger_enrich_proposal F ")
        check_controls(observed, controls, prefix="chart_")
        equal(observed, "scope", "checkpoint_actual_whole_source")
        equal(observed, "ordinal", 0)
        equal(observed, "generation", number(proposal, "candidate_generation"))
        equal(observed, "source_nodes", number(proposal, "candidate_nodes"))
        equal(observed, "source_edges", number(proposal, "candidate_edges"))
        for name in ("attempted", "report_attempted", "current_candidate", "cost_complete",
                     "family_value_available", "family_value_exact", "whole_total_available", "published",
                     "whole_verified", "family_member_verified", "chart_completed", "chart_optimal",
                     "all_nonua_frontiers_complete"):
            equal(observed, name, 1)
        for name in ("censored", "chart_profile_basis", "published_family_optimum_available", "unrestricted_optimum_claim"):
            equal(observed, name, 0)
        for name, value in {"status": "exact", "cost_scope": "complete_checkpoint", "chart_phase": 6,
                            "family_value": 1, "whole_total": 1, "actual_ua": 0}.items():
            equal(observed, name, value)
        if controls[0]:
            equal(observed, "chart_first_parse_value_available", 1)
            require(number(observed, "chart_first_parse_value") >= number(observed, "family_value"),
                    "first parse was used as a whole-Source lower bound")
        objects(body, 1)
        verify(context, label + "-independent", output, 1, 0)


def objective_fallbacks(context, source, witness, source_root, witness_carrier):
    context_path = context.directory / "fixed-exterior2.pb"
    profile_path = context.directory / "profile-family2.pb"
    payload = machine.native_load("S", source) + machine.native_load("W", witness)
    payload += ("chart_context(X,S,W,%d,0,2);\n" % source_root).encode("ascii")
    payload += ('chart_enrich(F,S,W,"%d",7,0,1,1); validate(F);\n' % source_root).encode("ascii")
    payload += ('chart_join(J,F,W,"%d");\n' % witness_carrier).encode("ascii")
    payload += b"drop(S); drop(W); drop(F); validate(X,J);\n"
    payload += machine.save("X", context_path) + machine.save("J", profile_path) + b"objects;\n"
    body = script(context, "objective-fallbacks", payload)
    fixed = row(body, "chart_context X ")
    profile = row(body, "chart_join J ")
    check_controls(fixed, prefix="chart_", eligible=False)
    check_controls(profile, prefix="chart_", eligible=False)
    for receipt in (fixed, profile):
        for name in ("accepted", "published", "whole_total_available", "whole_verified"):
            equal(receipt, name, 1)
        equal(receipt, "total", 2)
        equal(receipt, "actual_ua", 0)
    equal(fixed, "objective", "fixed_exterior_graft")
    equal(fixed, "bound_scope", "frozen_exterior_graft_family")
    for name in ("source_bound_available", "original_source_membership_available", "unrestricted_optimum_claim"):
        equal(fixed, name, 0)
    for name in ("chart_initialized", "chart_completed", "chart_optimal"):
        equal(fixed, name, 1)
    equal(profile, "scope", "fixed_scaffold_whole_family")
    equal(profile, "family_value_available", 1)
    equal(profile, "family_value_exact", 1)
    equal(profile, "lifted_family_value", 2)
    family = row(body, "chart_enrich F ")
    equal(family, "family_published", 1)
    equal(family, "contains_checked_witness", 1)
    for name in ("whole_total_available", "whole_verified", "whole_publications", "family_optimum_available"):
        equal(family, name, 0)
    objects(body, 2)
    verify(context, "fixed-exterior-independent", context_path, 2, 0)
    verify(context, "profile-family-independent", profile_path, 2, 0)
    return [("fixed-exterior", context_path, 2, 0), ("profile-family", profile_path, 2, 0)]


def reload_owned(context, artifacts):
    copies = []
    payload = b""
    for index, (label, path, total, actual_ua) in enumerate(artifacts):
        name = "P%d" % index
        copied = context.directory / (label + "-fresh-reload.pb")
        copies.append((label, copied, total, actual_ua))
        payload += machine.native_load(name, path)
        payload += ("validate(%s);\n" % name).encode("ascii")
        payload += machine.save(name, copied)
        payload += ("drop(%s);\n" % name).encode("ascii")
    with machine.Session(context, "fresh-owned-reload", arguments(context, (False, False, False))) as session:
        session.ready()
        body = machine.done(session.request(0, payload + b"objects;\n", True),
                            ok=True, committed=4 * len(artifacts) + 1)
        objects(body, 0)
        session.finish()
    for label, path, total, actual_ua in copies:
        verify(context, label + "-fresh-independent", path, total, actual_ua)


def invalid_cli(context):
    script = context.directory / "valid-empty.script"
    script.write_text("objects;\n")
    invalid = (
        ("--chart-seed-mode", "first"), ("--chart-seed-mode", "FIRST-PARSE"),
        ("--chart-seed-mode", ""), ("--chart-singleton-reuse", "yes"),
        ("--chart-singleton-reuse", "0"), ("--chart-singleton-reuse", ""),
        ("--chart-reductions", "none"), ("--chart-reductions", "UNIT"),
        ("--chart-reductions", ""),
    )
    for index, extra in enumerate(invalid):
        label = "invalid-cli-%02d" % index
        body = invoke(context, label + "-script",
                      [context.executable, "--workers", "1", "--script", script,
                       "--script-mode", "submission", *extra], success=False)
        require(not rows(body, "objects "), "invalid chart control executed a script prefix")
        with machine.Session(context, label + "-session", extra) as session:
            session.unframed_refusal()
    for index, option in enumerate(("--chart-seed-mode", "--chart-singleton-reuse", "--chart-reductions")):
        invoke(context, "missing-cli-value-%d" % index, [context.executable, option], success=False)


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
        directory = Path(tempfile.mkdtemp(prefix="source-chart-seed-frontend-original-"))
    else:
        directory.mkdir(parents=True, exist_ok=False)
    print("source chart seeding frontend evidence:", directory, flush=True)
    common = {
        "--memory-bytes": 128 << 20, "--aggregate-bytes": 32 << 30,
        "--controller-bytes": 32 << 20, "--score-bytes": 32 << 20,
        "--working-bytes": 32 << 20, "--output-bytes": 128 << 20,
        "--chart-work": 200000000, "--chart-states": 1000000,
        "--chart-combinations": 1000000, "--chart-patterns": 1000000,
        "--max-node-site-work": 1000000,
    }
    context = types.SimpleNamespace(executable=args.executable, helper=args.fixture_helper,
                                    directory=directory, timeout=args.io_timeout, common=common)
    source, witness = (directory / name for name in ("source.pb", "first-tree2.pb"))
    fixture = row(invoke(context, "fixture-writer",
                         [context.helper, "--write-fixtures", source, witness]), "independent_fixture ")
    equal(fixture, "first_total", 2)
    equal(fixture, "optimum", 1)
    pins = {str(path): hashlib.sha256(path.read_bytes()).hexdigest() for path in (source, witness)}
    verify(context, "fixture-first-independent", witness, 2, 0)
    artifacts = retained_seed(context, source)
    incumbent = artifacts[1][1]
    capped_seed(context, source)
    artifacts += one_shot_controls(context, source)
    artifacts += objective_fallbacks(context, source, witness, number(fixture, "source_root"),
                                    number(fixture, "witness_carrier"))
    whole_source_checkpoint(context, source, incumbent)
    reload_owned(context, artifacts)
    invalid_cli(context)
    require(all(hashlib.sha256(Path(path).read_bytes()).hexdigest() == digest
                for path, digest in pins.items()), "frontend modified an original input fixture")
    (directory / "PASS.json").write_text(json.dumps({
        "passed": True,
        "scope": "tiny Source first-parse UB, complete Source frontiers, scoped fallbacks and owned TOTAL/actualUA",
        "unrestricted_optimum_claim": False,
        "inputs": pins,
    }, indent=2) + "\n")


if __name__ == "__main__":
    main()
