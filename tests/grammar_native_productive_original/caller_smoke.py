#!/usr/bin/env python3
"""Finite productive-port screen: earlier barren9, later productive8, honest caps."""
import argparse
import importlib.util
from pathlib import Path
import shutil
import sys
import tempfile

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "grammar_native_port_original"))
from caller_smoke import integer, one, read_report, require, run

_spec = importlib.util.spec_from_file_location("qualified_donor_smoke", Path(__file__).resolve().parents[1] / "grammar_native_donor_original" / "caller_smoke.py")
qualified = importlib.util.module_from_spec(_spec)
_spec.loader.exec_module(qualified)

MAX = (1 << 64) - 1
DIRECTED, FIXED = "directed_donors", "fixed_four_demand"
ROLES = {"source", "witness", "baseline", "base_chart", "repair_chart", "outside", "candidate0", "candidate1", "query", "metadata",
         "witness_preparation", "local_graph", "local_chart", "local_scratch", "raw", "assigned", "verification", "writer",
         "patch_preparation", "profile_bank", "response_novelty"}
COUNTERS = ("attempts", "states", "products", "choices")
NUMERIC = {"directed_catalogue", "directed_seed_value", "directed_seed_choice", "directed_request", "directed_candidate",
           "trial_description", "trial_function", "trial_value", "arm_profile_bank_final"}
BUILDS = {"patch", "patch_comparison", "profile_comparison", "preview_actual_comparison", "admission_comparison", "admission_commit"}
SCREEN_FORBIDDEN = BUILDS | {"chart", "cold_local_extraction", "cold_local_basis", "regional_support", "context_emission", "context_assignment", "context_witness", "saved", "arm_begin", "arm_end"}



def records(rows, kind):
    return [r for r in rows if r["kind"] == kind]


def uints(row, *keys):
    require(all(integer(row.get(k)) and row[k] <= MAX for k in keys), "uint64 fields", keys, row)


def bools(row, *keys):
    require(all(type(row.get(k)) is bool for k in keys), "boolean fields", keys, row)


def split(rows):
    common, probes, arms, active_probe, active_arm = [], [], {}, None, None
    for row in rows:
        kind = row["kind"]
        if kind == "port_probe_begin":
            uints(row, "port_index", "parent", "clade")
            require(active_probe is active_arm is None and row["port_index"] not in {p[0]["port_index"] for p in probes}, "unique ordered probe begin", row)
            active_probe = [row]
        elif kind == "port_probe_end":
            uints(row, "port_index", "parent", "clade")
            require(active_probe is not None and all(row[k] == active_probe[0][k] for k in ("port_index", "parent", "clade")), "matching probe end", row)
            active_probe.append(row); probes.append(active_probe); active_probe = None
        elif active_probe is not None:
            active_probe.append(row)
        elif kind == "arm_begin":
            require(active_arm is None and row.get("arm") in (DIRECTED, FIXED) and row["arm"] not in arms, "unique arm begin", row)
            active_arm = row["arm"]; arms[active_arm] = [row]
        elif kind == "arm_end":
            require(active_arm == row.get("arm"), "matching arm end", row)
            arms[active_arm].append(row); active_arm = None
        elif active_arm is not None:
            require("arm" not in row or row["arm"] == active_arm, "arm frame", row)
            arms[active_arm].append(row)
        elif row.get("arm") in arms:
            arms[row["arm"]].append(row)
        else:
            require(not (row["kind"] in NUMERIC and row.get("arm") == "productive_screen"), "numeric record escaped probe", row)
            common.append(row)
    require(active_probe is active_arm is None, "closed probe and arm scopes")
    return common, probes, arms


def retirement(rows):
    baseline = one(rows, "baseline_witness")
    require(baseline.get("total") == 3 and baseline.get("whole_verified") is True
            and baseline.get("original_observations_verified") is True, "verified old whole3", baseline)
    end = one(rows, "retirement")
    require(end.get("execute_succeeded") is True and end.get("all_owned_roles_retired") is True, "retired owners", end)
    budgets = records(rows, "budget")
    require(len(budgets) == len(ROLES) and {r.get("role") for r in budgets} == ROLES, "unique21 roles", budgets)
    for row in budgets:
        uints(row, "limit_bytes", "current_bytes", "peak_bytes", "copy_bytes")
        require(row["current_bytes"] == 0 and row["peak_bytes"] <= row["limit_bytes"], "finite retired role", row)

def cover(row, groups, port):
    uints(row, "parent", "clade", "root", "donor0_parent", "donor0_clade", "donor1_parent", "donor1_clade")
    require(row.get("producer") == "donor_join" and (row["parent"], row["clade"]) == port and port in groups, "actual request port", row)
    keys = [(row["donor0_parent"], row["donor0_clade"]), (row["donor1_parent"], row["donor1_clade"])]
    require(all(k in groups for k in keys), "actual complete donor families", row, keys)
    left, right = (groups[k] for k in keys)
    require(left and right and not left & right and left | right == groups[port], "full named region exact disjoint cover", row, left, right)
    return left, right


def policy_check(common, probes):
    p = one(common, "port_selection_policy")
    uints(p, "port_probes", "numeric_port_cap", "cheap_pair_cap", "root_cap", "seed_cap", "family_cap", "pair_cap",
          "screen_work", "screen_soft_ns", "aggregate_attempt_cap", "aggregate_state_cap", "aggregate_product_cap", "aggregate_choice_cap")
    require(type(p.get("prefilter_seeds")) is str and type(p.get("numeric_seeds")) is str, "named seed policies", p)
    require(p.get("mode") == "productive" and p.get("heuristic_gate") is True
            and p.get("global_closure_claim") is False and p.get("source_constructed") is False, "bounded heuristic screen", p)
    require(p["numeric_port_cap"] == 1 and p["port_probes"] == probes and p["cheap_pair_cap"] == p["root_cap"] == 32
            and p["seed_cap"] == 4 and p["family_cap"] == p["pair_cap"] == 256, "frozen finite port tiers", p)
    require(p["aggregate_attempt_cap"] == 34 * probes + 290 and p["aggregate_state_cap"] == p["aggregate_product_cap"] == 1000000
            and p["aggregate_choice_cap"] == 4000000 and 0 < p["screen_work"] <= 3200000000
            and 0 < p["screen_soft_ns"] <= 30000000000, "shared captured allowances", p)
    return p


def probe_check(rows, groups):
    begin = rows[0]
    result = one(rows, "productive_port_probe")
    uints(result, "port_index", "parent", "clade", "exact_Q", "work", "ns", *COUNTERS)
    bools(result, "structural_changed", "promoted", "exact_value_available", "prefix_complete", "unknown", "source_constructed")
    require(all(result[k] == begin[k] for k in ("port_index", "parent", "clade")) and not result["source_constructed"], "local probe frame", result)
    require(result["attempts"] <= 324, "one preparation per port", result)
    for row in rows[1:-1]:
        require(row["kind"] not in SCREEN_FORBIDDEN and not row["kind"].startswith("response_novelty"), "no chart/cold/repair/publication/arm work in screen", row)
        if "source_constructed" in row:
            require(row["source_constructed"] is False, "zero Source screen", row)
        if row["kind"] in NUMERIC:
            require(result["promoted"] and row.get("arm") == "productive_screen", "numeric record belongs to promoted probe", row)
            if row["kind"] != "arm_profile_bank_final":
                uints(row, "round")
                require(row["round"] == 0, "screen numeric round", row)
        if row["kind"] == "prefilter_description":
            uints(row, "port_index", "raw_recipe", "work", "copy_bytes", "ns", "error", "rejection_code", "rejection_offset",
                  "parent", "clade", "root", "donor0_parent", "donor0_clade", "donor1_parent", "donor1_clade")
            bools(row, "complete", "unknown")
            require(row["port_index"] == begin["port_index"] and row["raw_recipe"] < 32 and row.get("producer") == "donor_join"
                    and (row["parent"], row["clade"]) == (begin["parent"], begin["clade"])
                    and row.get("decision") in ("changed", "represented", "unsupported", "unavailable")
                    and type(row.get("rejection_reason")) is str, "separate typed cheap stream", row)
            cover(row, groups, (begin["parent"], begin["clade"]))
    cats = [r for r in rows if r["kind"] in ("prefilter_catalogue", "directed_catalogue")]
    revisions = []
    generations = set()
    for row in cats:
        uints(row, "round", "preparation_generation", "preparation_revision", "requests", "families", "compatible_pairs", "work", "error")
        bools(row, "complete", "unknown", "family_truncated", "request_truncated", "source_constructed")
        require(row.get("stage") in ("roots", "donors") and (row["kind"] != "directed_catalogue" or row["round"] == 0) and not row["source_constructed"], "local catalogue frame", row)
        revisions.append(row["preparation_revision"])
        generations.add(row["preparation_generation"])
    require(len(generations) <= 1, "one preparation generation across both tiers", generations)
    require(all(a < b for a, b in zip(revisions, revisions[1:])), "one non-refilled preparation lease across both tiers", revisions)
    snapshots = records(rows, "arm_profile_bank_final")
    if result["promoted"]:
        require(len(snapshots) == 1, "promoted attempt always has final bank snapshot", snapshots)
        snapshot = snapshots[0]
        bools(snapshot, "available", "initialized", "pending", "trial", "complete", "trial_complete")
        uints(snapshot, "states", "products", "choices", "work", "attempts", "trial_attempts", "trial_discards")
        require(not snapshot["pending"] and not snapshot["trial"], "trial cleanup before probe retirement", snapshot)
        for key in ("states", "products", "choices"):
            require(snapshot[key] == result[key], "captured lifetime bank counter", key, snapshot, result)
    else:
        require(not snapshots and not any(records(rows, k) for k in NUMERIC)
                and result["states"] == result["products"] == result["choices"] == 0, "cheap negative creates no numeric owners", rows)
    preparation = records(rows, "patch_preparation")
    require(all(r.get("phase") in ("productive_initialize", "productive_discard", "productive_final") for r in preparation),
            "only declared additive preparation snapshots in legacy per-port probes", preparation)
    init = [r for r in preparation if r.get("phase") == "productive_initialize"]
    finals = [r for r in preparation if r.get("phase") == "productive_final"]
    require(len(finals) == 1 and finals[0].get("work_delta") == 0, "one non-debit final preparation snapshot", finals)
    require(len(init) == 1 and init[0].get("phase") == "productive_initialize", "one charged preparation initialization", init)
    uints(init[0], "port_index", "work", "work_delta", "total_ns")
    require(init[0]["port_index"] == begin["port_index"], "initialization belongs to probe", init)
    outside = records(rows, "screen_outside")
    require(len(outside) == int(result["promoted"]), "promotion consumed before outside initialization", outside, result)
    for row in outside:
        uints(row, "port_index", "work", "ns")
        require(row["port_index"] == begin["port_index"], "outside owner belongs to probe", row)
    descriptions = records(rows, "trial_description")
    preflights = records(rows, "prefilter_description")
    observed_calls = len(cats) + len(descriptions) + len(preflights)
    require(observed_calls <= result["attempts"], "all observed operations remain charged", observed_calls, result)
    for row in descriptions + records(rows, "trial_function") + records(rows, "trial_value"):
        uints(row, "work")
    prep_work = max(init[0]["work"], init[0]["work_delta"]) + sum(r["work"] for r in cats + descriptions + preflights)
    bank_work = snapshots[0]["work"] if snapshots and snapshots[0]["available"] else 0
    captured_work = sum(r["work"] for r in records(rows, "trial_function"))
    lower = prep_work + sum(r["work"] for r in outside + records(rows, "trial_value")) + max(bank_work, captured_work)
    require(lower <= result["work"], "disjoint observed WORK cannot disappear or double-charge bank work", lower, result)
    if snapshots:
        require(rows.index(snapshots[0]) < rows.index(result) < len(rows) - 1, "bank-final -> result -> probe end", rows)
    return result


def complete_numeric(rows, groups):
    di, fi, vi = qualified.phases(rows, {}, True, True, 1)
    requests, candidates, seeds = qualified.directed_checks(rows, di, fi, vi, True, groups, groups[(1, 0)], 1)
    expected_desc = {("seed", 0, k) for k in range(2)} | {("scan", 0, k) for k in range(5)}
    require(set(di).issubset(expected_desc) and {("seed", 0, k) for k in range(2)}.issubset(di) and set(requests) == set(candidates) == {(0, k) for k in range(5)}, "entire finite seed/request/candidate coverage", di, requests, candidates)
    changed = {("scan",) + key for key, row in candidates.items() if row["decision"] == "changed"}
    expected_numeric = {("seed", 0, k) for k in range(2)} | changed
    require(len(changed) == 3 and set(fi) == set(vi) == expected_numeric, "complete function and exact H for every changed/seed request", fi, vi)
    cats = {(r["stage"], r["round"]): r for r in records(rows, "directed_catalogue")}
    require(set(cats) == {("roots", 0), ("donors", 0)} and cats[("roots", 0)]["roots"] == 2
            and cats[("donors", 0)]["families"] == 20 and cats[("donors", 0)]["compatible_pairs"] == cats[("donors", 0)]["requests"] == 5,
            "complete later full-R catalogue", cats)
    require({r["root"] for r in seeds.values()} == {2, 6} and all(r["current_before"] == r["exact_value"] == 3 for r in seeds.values()), "independent full-R attached H3", seeds)
    snapshot = one(rows, "arm_profile_bank_final")
    uints(snapshot, "trial_attempts", "states")
    require(snapshot.get("available") is True and snapshot.get("initialized") is True
            and snapshot["trial_attempts"] >= len(fi) and snapshot["states"] > 0, "complete positive lifetime counters cannot be reset/refunded", snapshot)
    position = {id(r): i for i, r in enumerate(rows)}
    for key in expected_numeric:
        desc, function, value = di[key], fi[key], vi[key]
        require(position[id(desc)] < position[id(function)] < position[id(value)], "description -> entire function -> exact H", key)
        require(function["rows"] == 1 and function["patterns"] == 2 and value["complete"] and value["exact"] and not value["unknown"]
                and value["attained_upper_available"] and value["attained_upper"] == value["exact_value"], "complete full-vector H", key, value)
    exact_values = []
    for key, candidate in candidates.items():
        request = requests[key]
        masks = cover(request, groups, (1, 0))
        require(candidate["current_before"] == 3 and not candidate["used_key_skip"] and not candidate["unknown"], "unchanged screen Current/known prefix", candidate)
        phase = ("scan",) + key
        if phase in di:
            require(di[phase]["decision"] == candidate["decision"] and di[phase]["complete"], "classification joins its actual request", candidate)
        if candidate["decision"] == "changed":
            expected = 2 if set(masks) == {groups[(5, 0)], groups[(9, 0)]} else 3
            require(candidate["complete"] and candidate["exact"] and vi[phase]["exact_value"] == candidate["exact_value"] == expected
                    and candidate["completion_margin"] == str(2 - expected) and candidate["strict_eligible"] is (expected < 3), "independent candidate through-H/margin", request, candidate)
            exact_values.append((expected, key[1]))
        else:
            require(candidate["decision"] == "represented" and not candidate["complete"] and not candidate["exact"]
                    and candidate["exact_value"] == MAX and candidate["completion_margin"] == "" and not candidate["strict_eligible"]
                    and phase not in fi and phase not in vi, "known represented skip has no fake price", candidate)
    require(len(exact_values) == 3 and min(exact_values)[0] == 2, "observed exact whole demand2", exact_values)
    for key, seed in seeds.items():
        require(vi[("seed",) + key]["exact_value"] == 3, "seed H joins its actual complete function", seed)
        cover(seed, groups, (1, 0))


def screen_check(common, probes, count, mode, groups):
    policy = policy_check(common, count)
    values = [probe_check(p, groups) for p in probes]
    summary = one(common, "productive_screen_summary")
    uints(summary, "matched_ports", "promoted_ports", "unknown_ports", *COUNTERS)
    bools(summary, "selected", "incomplete", "global_closure_claim")
    require(not summary["global_closure_claim"] and len(probes) <= summary["matched_ports"] <= count, "bounded matched prefix", summary)
    for key in COUNTERS:
        require(summary[key] == sum(p[key] for p in values), "retired owners never refund aggregate counters", key, summary, values)
    require(summary["attempts"] <= policy["aggregate_attempt_cap"] and summary["states"] <= policy["aggregate_state_cap"]
            and summary["products"] <= policy["aggregate_product_cap"] and summary["choices"] <= policy["aggregate_choice_cap"]
            and sum(p["work"] for p in values) <= policy["screen_work"], "one finite screen allowance", summary, policy)
    require(summary["promoted_ports"] == sum(p["promoted"] for p in values) <= 1
            and summary["unknown_ports"] == sum(p["unknown"] for p in values), "count before initialization", summary)
    require(values and (values[0]["parent"], values[0]["clade"]) == (25, 0), "nine-leaf barren port first", values)
    barren = values[0]
    cheap = [r for r in records(probes[0], "prefilter_catalogue") if r["stage"] == "donors"]
    require(len(cheap) == 1 and cheap[0]["complete"] and cheap[0]["families"] == 22
            and cheap[0]["compatible_pairs"] == cheap[0]["requests"] == 1, "complete nine-leaf one-cover catalogue", cheap)
    described = records(probes[0], "prefilter_description")
    require(len(described) == 1 and described[0].get("complete") is True and described[0].get("unknown") is False
            and described[0].get("decision") == "represented", "known represented cheap cover", described)
    require(not barren["structural_changed"] and not barren["promoted"] and not barren["unknown"]
            and barren["prefix_complete"] and not barren["exact_value_available"] and barren["exact_Q"] == MAX,
            "known cheap barren is not numeric zero/rejection", barren)
    if mode == "full":
        require(len(values) == summary["matched_ports"] == 2 and summary["selected"] and not summary["incomplete"]
                and summary["unknown_ports"] == 0 and summary["promoted_ports"] == 1, "later productive reached within numeric cap1", summary)
        productive = values[1]
        require((productive["parent"], productive["clade"]) == (1, 0) and productive["structural_changed"] and productive["promoted"]
                and productive["prefix_complete"] and not productive["unknown"] and productive["exact_value_available"]
                and productive["exact_Q"] == 2, "whole-demand2 beats barren prefix", productive)
        complete_numeric(probes[1], groups)
    elif mode == "probes1":
        require(len(values) == summary["matched_ports"] == 1 and not summary["selected"] and not summary["promoted_ports"]
                and not summary["unknown_ports"], "bounded known-none, no all-port claim", summary)
    else:
        require(len(values) == 2 and summary["promoted_ports"] == 1 and not summary["selected"]
                and summary["incomplete"] and summary["unknown_ports"] >= 1, "capped init stays unknown and consumes promotion", summary)
        require(values[1]["promoted"] and values[1]["unknown"] and not values[1]["exact_value_available"]
                and values[1]["exact_Q"] == MAX, "unknown is not flat/exact", values[1])
    return summary


def selected(common, parent, root, leaves, exact=None):
    port = one(common, "selected_port")
    uints(port, "parent", "clade", "source_root", "witness_carrier", "leaves")
    require((port["parent"], port["clade"], port["source_root"], port["leaves"]) == (parent, 0, root, leaves), "actual selected proper region", port)
    matches = [r for r in records(common, "port_match") if (r.get("parent"), r.get("clade"), r.get("carrier")) ==
               (port["parent"], port["clade"], port["witness_carrier"])]
    require(matches and all(r.get("matched") is True and r.get("error") == 0 for r in matches), "actual W-clade proof", port, matches)
    uints(matches[0], "catalogue", "parent", "clade", "carrier", "work", "error")
    if exact is not None:
        uints(port, "screen_exact_Q")
        require(port["screen_exact_Q"] == exact and port.get("screen_evidence_not_authority") is True, "scalar evidence is not a screen lease", port)
    return port

def arm_check(rows, score, policy, generation, raw, groups, members, first=False):
    begin = one(rows, "arm_begin")
    require(begin.get("baseline") == 3 and begin.get("source_nodes") == 27 and begin.get("source_edges") == 34, "fresh original Source, no screen lease", begin)
    if not first:
        result = qualified.arm_checks(begin["arm"], rows, policy, generation, raw, score, True, groups, members)
        di, fi, vi = qualified.phases(rows, raw, begin["arm"] == DIRECTED, True, policy["max_rounds"])
        positions = {id(row): k for k, row in enumerate(rows)}
        for key, function in fi.items():
            require(key in vi and positions[id(di[key])] < positions[id(function)] < positions[id(vi[key])], "description -> full function -> H in actual arm", key)
        for choice in records(rows, "admission_choice"):
            key = ("refresh", choice["round"], choice["raw_recipe"])
            builds = [r for r in records(rows, "patch") if r.get("phase") in ("prepared", "cold") and r.get("recipe") == choice["proposal"]]
            require(key in di and di[key]["complete"] and di[key]["decision"] == "changed" and len(builds) == 2
                    and max(positions[id(choice)], positions[id(vi[key])]) < min(positions[id(r)] for r in builds), "fresh chosen Current lease before either build", choice)
        return result
    summary = one(rows, "arm_summary")
    uints(summary, "initial_value", "retained_value", "adoptions", "strict_adoptions", "exploratory_adoptions", "descriptions", "complete_trials", "unknown_trials",
          "prepared_build_calls", "cold_build_calls", "prepared_clone_outputs", "cold_clone_outputs", "arm_work")
    bools(summary, "complete", "capped", "deadline", "retained_root_exact", "staged_chart_matches_retained", "publication_verified")
    require(summary["complete"] and not summary["capped"] and not summary["deadline"] and summary["retained_root_exact"]
            and summary["staged_chart_matches_retained"] and summary["publication_verified"] and summary["initial_value"] == summary["retained_value"] == 3 and summary["arm_work"] <= policy["arm_work"],
            "known barren first arm complete and verified", summary)
    require(all(summary[k] == 0 for k in ("adoptions", "strict_adoptions", "exploratory_adoptions", "prepared_build_calls", "cold_build_calls", "prepared_clone_outputs", "cold_clone_outputs", "unknown_trials")), "no admitted barren Source", summary)
    di, fi, vi = qualified.phases(rows, {}, True, True, policy["max_rounds"])
    require({("seed", 0, 0)}.issubset(di) and set(di).issubset({("seed", 0, 0), ("scan", 0, 0)}) and set(fi) == set(vi) == {("seed", 0, 0)}, "one outer full-R seed and known represented pair", di, fi, vi)
    require(fi[("seed", 0, 0)]["rows"] == 2 and vi[("seed", 0, 0)]["exact_value"] == 3, "entire outer R9 function has independent wholeH3", fi, vi)
    seeds = records(rows, "directed_seed_value")
    require(len(seeds) == 1 and seeds[0].get("root") == 1 and seeds[0].get("current_before") == seeds[0].get("exact_value") == 3
            and seeds[0].get("complete") is True and seeds[0].get("exact") is True and seeds[0].get("unknown") is False
            and seeds[0].get("represented") is True and seeds[0].get("existing_root_invariant_ok") is True, "enclosing R9 seed, not inner member-map key", seeds)
    cover(seeds[0], groups, (25, 0))
    candidates = records(rows, "directed_candidate")
    require(len(candidates) == 1 and candidates[0].get("decision") == "represented" and candidates[0].get("unknown") is False
            and candidates[0].get("exact_value") == MAX and candidates[0].get("completion_margin") == "", "known terminal skip is not a numerical rejection", candidates)
    for kind in BUILDS | {"admission_choice"}:
        require(not records(rows, kind), "barren default produces no build/adoption/equality", kind)
    require(summary["descriptions"] == len(di) and summary["complete_trials"] == len(fi), "observed first-arm counters", summary)
    return summary


def invoke(args, directory, fixture, name, productive=False, probes=2, paired=False, outside=100000000):
    case = directory / name; case.mkdir()
    report, prefix = case / "report.jsonl", case / "owned"
    command = [str(args.caller.resolve()), str(fixture / "SOURCE.pb"), str(fixture / "WITNESS.pb"), str(report),
               "--output-prefix", str(prefix), "--producer", "four", "--generation", "directed", "--admission", "paired" if paired else "demand",
               "--expected-score", "3", "--min-leaves", "8", "--max-leaves", "9", "--bank", "2", "--geometry-limit", "256",
               "--screen-ports", "1", "--outside-work", str(outside)]
    if productive:
        command += ["--port-selection", "productive", "--port-probes", str(probes)]
    run(command, "caller", case, args.timeout_seconds)
    rows = read_report(report); retirement(rows)
    return rows, prefix, case

def owned(args, directory, fixture, prefix, arm, score, stem):
    family, context = Path(str(prefix) + f".{arm}.family.pb"), Path(str(prefix) + f".{arm}.context.pb")
    require(family.is_file() and context.is_file(), "owned outputs", family, context)
    run([str(args.exporter.resolve()), "--check", str(fixture / "SOURCE.pb"), str(family), str(context), str(score)],
        stem, directory, args.timeout_seconds)
    output = read_report(directory / (stem + ".stdout"))
    check = one(output, "owned_check")
    require(check.get("complete") is True and check.get("observations_preserved") is True
            and check.get("old_span_preserved") is True and check.get("context_source_member") is True
            and check.get("source_optimum") == check.get("context_optimum") == check.get("assigned_total") == score
            and check.get("actual_ua") == 0 and check.get("leaves") == 10 and check.get("sites") == 2,
            "independent saved whole-score/member/UA proof", check)
    if score == 2:
        require(check.get("new_parse") is True and check.get("source_parses", 0) >= 3, "actual donor output", check)
    members = {}
    for row in records(output, "family_member"):
        uints(row, "root", "exact_value")
        require(row["root"] not in members, "unique independent actual-root value", row)
        members[row["root"]] = row["exact_value"]
    require(len(members) == check.get("source_parses"), "all owned Source members independently priced", members, check)
    return qualified.group_map(output), members


def arm_inputs(common):
    policy, generation = one(common, "admission_policy"), one(common, "generation_policy")
    uints(policy, "max_admissions", "max_exploratory", "max_rounds", "raw_count", "selection_work", "refresh_work", "arm_work", "max_preparation_attempts")
    require(policy["max_admissions"] == 2 and policy["max_exploratory"] == 2 and 0 < policy["max_rounds"] <= 8
            and policy["arm_work"] == 6400000000, "captured complete arm limits", policy)
    uints(generation, "description_attempt_cap", "catalogue_call_cap", "total_preparation_attempt_cap")
    raw = {}
    for row in records(common, "frozen_raw_recipe"):
        qualified.typed(row, "raw_recipe", *qualified.BASE_FIELDS)
        require(row["raw_recipe"] not in raw and row.get("producer") == "four" and row["parent"] == 1
                and row["clade"] == 0 and row["root"] in (2, 6), "original fixed stream at chosen port", row)
        raw[row["raw_recipe"]] = row
    require(list(raw) == list(range(30)) and policy["raw_count"] == 30, "complete original30 fixed controls", raw)
    return policy, generation, raw


def no_outputs(common, arms, prefix, stop):
    summary = one(common, "summary")
    require(summary.get("qualified") is False and summary.get("stop") == stop and not arms
            and not records(common, "selected_port") and not list(prefix.parent.glob(prefix.name + "*.pb")),
            "honest bounded none without publication", summary, arms)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--caller", required=True, type=Path)
    parser.add_argument("--exporter", required=True, type=Path)
    parser.add_argument("--timeout-seconds", type=int, default=60)
    args = parser.parse_args()
    require(1 <= args.timeout_seconds <= 180, "finite timeout")
    directory = Path(tempfile.mkdtemp(prefix="grammar-native-productive-smoke-"))
    try:
        fixture = directory / "fixture"
        run([str(args.exporter.resolve()), str(fixture)], "export", directory, args.timeout_seconds)
        exported_rows = read_report(directory / "export.stdout")
        exported = one(exported_rows, "fixture_export")
        original_groups = qualified.group_map(exported_rows)
        require(exported.get("complete") is True and exported.get("source_parses") == 2 and exported.get("leaves") == 10
                and exported.get("sites") == 2 and exported.get("source_optimum") == exported.get("witness_score") == 3
                and exported.get("witness_ua") == 0 and exported.get("donor_optimum") == 2, "independent nested fixture", exported)
        rows, prefix, case = invoke(args, directory, fixture, "legacy-first")
        common, probes, arms = split(rows)
        require(not probes and set(arms) == {DIRECTED}, "legacy default scope preserved", probes, arms.keys())
        selected(common, 25, 1, 9)
        groups, members = owned(args, case, fixture, prefix, DIRECTED, 3, "owned-first")
        first = arm_check(arms[DIRECTED], 3, one(common, "admission_policy"), one(common, "generation_policy"), {}, groups, members, first=True)
        require(first["adoptions"] == first["prepared_clone_outputs"] == first["cold_clone_outputs"] == 0, "early represented-only port", first)
        rows, prefix, case = invoke(args, directory, fixture, "productive", productive=True, paired=True)
        common, probes, arms = split(rows)
        require(set(arms) == {FIXED, DIRECTED}, "both policies use the one chosen port", arms.keys())
        screen_check(common, probes, 2, "full", original_groups)
        selected(common, 1, 2, 8, 2)
        summary = one(common, "summary")
        require(summary.get("screen_incomplete") is False, "complete bounded positive screen", summary)
        policy, generation, raw = arm_inputs(common)
        require(summary.get("qualified") is True and summary.get("complete") is True, "complete qualified positive screen", summary)
        for arm, score in ((FIXED, 3), (DIRECTED, 2)):
            groups, members = owned(args, case, fixture, prefix, arm, score, "owned-" + arm)
            require(all(groups.get(k) == v for k, v in original_groups.items()), "original full group footprints preserved", groups)
            arm_check(arms[arm], score, policy, generation, raw, groups, members)
        rows, prefix, case = invoke(args, directory, fixture, "probes1", productive=True, probes=1)
        common, probes, arms = split(rows)
        screen_check(common, probes, 1, "probes1", original_groups)
        no_outputs(common, arms, prefix, "no_qualifying_port")
        rows, prefix, case = invoke(args, directory, fixture, "outside-work1", productive=True, outside=1)
        common, probes, arms = split(rows)
        screen_check(common, probes, 2, "outside1", original_groups)
        no_outputs(common, arms, prefix, "screen_cap")
        limits = one(common, "reuse_policy")
        require(limits.get("outside_work_per_port") == 1, "requested owner WORK cap preserved", limits)
    except Exception:
        print(f"productive caller smoke failure artifacts retained: {directory}", flush=True)
        raise
    shutil.rmtree(directory)
    print("productive caller smoke passed: barren9 first, productive8 whole3-to2, probes1/WORK unknown, retired roles")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
