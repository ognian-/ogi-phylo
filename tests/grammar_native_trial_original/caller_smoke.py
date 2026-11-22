#!/usr/bin/env python3
"""Public trial-before-Source admission: exact values, bounded exploration and caps."""
import argparse
from pathlib import Path
import shutil
import sys
import tempfile

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "grammar_native_port_original"))
from caller_smoke import integer, one, read_report, require, run

MAX = (1 << 64) - 1
FIELDS = ("parent", "clade", "root", "nested_edge", "variant", "second_nested_edge", "topology")
GAIN = (7, 7, 7, 7, 4, 7, 7, 4, 7, 7, 7, 7, 7, 4, 7)
WORSEN = (3, 4, 4, 2, 4, 4, 3, 4, 4, 4, 3, 4, 3, 4, 4)
ROLES = {"source", "witness", "baseline", "base_chart", "repair_chart", "outside",
         "candidate0", "candidate1", "query", "metadata", "witness_preparation",
         "local_graph", "local_chart", "local_scratch", "raw", "assigned",
         "verification", "writer", "patch_preparation", "profile_bank", "response_novelty"}
EXTRA = {"patch_preparation", "profile_bank", "response_novelty"}


def u64(value):
    return integer(value) and value <= MAX


def typed(row, *fields):
    require(all(u64(row.get(k)) for k in fields), "uint64 fields", fields, row)


def rows_of(rows, kind):
    return [r for r in rows if r["kind"] == kind]


def split_arms(rows, names):
    arms, common, active = {}, [], None
    for row in rows:
        if row["kind"] == "arm_begin":
            name = row.get("arm")
            require(active is None and name in names and name not in arms, "joined unique arm begin", row)
            active = name
            arms[name] = [row]
        elif row["kind"] == "arm_end":
            require(active == row.get("arm"), "matching arm end", row)
            arms[active].append(row)
            active = None
        elif active is not None:
            require("arm" not in row or row["arm"] == active, "explicit/borrowed arm scope", row)
            arms[active].append(row)
        elif row.get("arm") in arms:
            arms[row["arm"]].append(row)
        else:
            common.append(row)
    require(active is None and set(arms) == set(names), "all requested arms joined", arms.keys())
    return common, arms


def common_checks(rows, common, mode, bank, work, before):
    baseline = one(common, "baseline_witness")
    require(baseline.get("total") == before and baseline.get("whole_verified") is True
            and baseline.get("original_observations_verified") is True, "verified input member", baseline)
    p = one(common, "admission_policy")
    require(p.get("mode") == mode and p.get("trials_construct_source") is False
            and p.get("inter_macro_synergy_claim") is False, "captured admission policy", p)
    typed(p, "max_admissions", "max_exploratory", "max_rounds", "raw_count", "selection_work",
          "selection_soft_ns", "refresh_work", "arm_work", "arm_soft_ns", "max_preparation_attempts",
          "copy_max_rows", "function_storage_limit_bytes", "publication_work_reserve", "novelty_work_reserve")
    require(p["max_admissions"] == bank and p["max_exploratory"] == 2 and 1 <= p["max_rounds"] <= 8
            and p["raw_count"] == 15 and p["arm_work"] == work
            and p["selection_work"] <= 1200000000 and p["refresh_work"] <= 400000000
            and 0 < p["selection_soft_ns"] <= 10000000000 and 0 < p["arm_soft_ns"] <= 30000000000
            and 1 <= p["max_preparation_attempts"] <= 1936
            and p["publication_work_reserve"] <= 200000000 and p["novelty_work_reserve"] <= 200000000
            and 0 < p["copy_max_rows"] <= 1000000 and 0 < p["function_storage_limit_bytes"] <= 128 << 20,
            "finite captured budgets, no raised total", p)
    raw = rows_of(common, "frozen_raw_recipe")
    require(len(raw) == 15, "complete single-skeleton frozen prefix", raw)
    by_id = {}
    for form, row in enumerate(raw):
        typed(row, "raw_recipe", *FIELDS)
        require(row.get("producer") == "four" and row["topology"] == form
                and (row["parent"], row["clade"], row["root"], row["nested_edge"],
                     row["variant"], row["second_nested_edge"]) == (1, 0, 2, 3, 0, 4)
                and row["raw_recipe"] not in by_id, "literal full ordered raw request", row)
        by_id[row["raw_recipe"]] = row
    require(list(by_id) == sorted(by_id), "raw ordinal order")
    budgets = rows_of(common, "budget")
    require(len(budgets) == 21 and {r.get("role") for r in budgets} == ROLES,
            "all21 final global role reports", budgets)
    for r in budgets:
        typed(r, "limit_bytes", "current_bytes", "peak_bytes", "copy_bytes")
        require(r["current_bytes"] == 0 and 0 < r["limit_bytes"] < MAX
                and r["peak_bytes"] <= r["limit_bytes"], "global ownership retirement", r)
        if r["role"] in EXTRA:
            require("scratch_peak_bytes" not in r, "extra role has no invented scratch metric", r)
        else:
            typed(r, "scratch_peak_bytes")
    retirement = one(common, "retirement")
    require(retirement.get("execute_succeeded") is True and retirement.get("all_owned_roles_retired") is True,
            "successful global retirement", retirement)
    require(not any(r["kind"] in ("budget", "retirement") and "arm" in r for r in rows),
            "global cleanup is not mislabelled per-arm")
    return p, by_id


def price_checks(rows, raw, scores):
    descriptions = rows_of(rows, "trial_description")
    functions = rows_of(rows, "trial_function")
    values = rows_of(rows, "trial_value")
    for records in (descriptions, functions, values):
        keys = []
        for r in records:
            require(r.get("stage") in ("scan", "refresh", "structural"), "valid explicit trial stage", r)
            typed(r, "round", "raw_recipe")
            keys.append((r["stage"], r["round"], r["raw_recipe"]))
        require(len(keys) == len(set(keys)), "no duplicate trial phase/round/raw record", keys)
    for r in descriptions:
        typed(r, "round", "raw_recipe", "work", "copy_bytes", "ns", "error")
        require(r["raw_recipe"] in raw and r.get("stage") in ("scan", "refresh", "structural")
                and r.get("decision") in ("changed", "represented", "unsupported", "unavailable")
                and type(r.get("complete")) is bool and r.get("source_constructed") is False,
                "description grants no Source construction", r)
    for r in functions:
        typed(r, "round", "raw_recipe", "rows", "patterns", "work", "copy_bytes", "bank_copy_bytes", "ns")
        require(r["raw_recipe"] in raw and type(r.get("complete")) is bool
                and type(r.get("unknown")) is bool and r.get("source_constructed") is False,
                "complete numeric function remains Source-free", r)
        if r["complete"]:
            require(r["unknown"] is False and r["rows"] >= 1 and r["patterns"] >= 1,
                    "complete function has real rows", r)
    for r in values:
        typed(r, "round", "raw_recipe", "exact_value", "attained_upper", "queries", "work", "ns",
              "lower_bound", "winning_regional_row", "winning_outside_row")
        require(r["raw_recipe"] in raw and all(type(r.get(k)) is bool for k in
                ("complete", "exact", "attained_upper_available", "unknown")), "typed price availability", r)
        if r["complete"] and r["exact"] and not r["unknown"]:
            require(r["queries"] >= 1 and r["exact_value"] == scores[raw[r["raw_recipe"]]["topology"]]
                    and r["winning_regional_row"] != MAX and r["winning_outside_row"] != MAX,
                    "independently enumerated exact joined value", r)
        else:
            require(r["unknown"] is True and r["exact"] is False and r["exact_value"] == MAX
                    and r["lower_bound"] == 0, "unknown is not an exact selection value", r)
    return descriptions, functions, values


def arm_checks(name, rows, policy, raw, scores, before, final, expected_forms, nominal=True):
    start = one(rows, "arm_begin")
    require(start.get("arm") == name and start.get("baseline") == before, "same baseline/arm", start)
    summary = one(rows, "arm_summary")
    typed(summary, "initial_value", "retained_value", "adoptions", "strict_adoptions", "exploratory_adoptions",
          "descriptions", "complete_trials", "unknown_trials", "prepared_build_calls", "cold_build_calls",
          "prepared_clone_outputs", "cold_clone_outputs", "selection_work", "selection_ns", "refresh_work", "arm_work", "ns")
    require(summary["initial_value"] == before and summary["retained_value"] == final
            and summary["adoptions"] <= policy["max_admissions"]
            and summary["strict_adoptions"] + summary["exploratory_adoptions"] == summary["adoptions"]
            and summary["selection_work"] <= min(policy["selection_work"], policy["arm_work"])
            and summary["refresh_work"] <= policy["refresh_work"] and summary["arm_work"] <= policy["arm_work"],
            "retained value and non-refilled captured work", summary, policy)
    require(type(summary.get("stop")) is str and all(type(summary.get(k)) is bool for k in
            ("complete", "capped", "deadline", "retained_root_exact", "staged_chart_matches_retained", "publication_verified")),
            "honest arm completion fields", summary)
    if nominal:
        require(all(summary[k] is True for k in
                    ("complete", "retained_root_exact", "staged_chart_matches_retained", "publication_verified"))
                and summary["capped"] is False and summary["deadline"] is False,
                "nominal bounded rule complete, not a global exhaustion claim", summary)
    descriptions, functions, values = price_checks(rows, raw, scores)
    require(summary["descriptions"] == len(descriptions)
            and summary["complete_trials"] == sum(r.get("complete") is True and r.get("unknown") is False for r in functions)
            and summary["unknown_trials"] == sum(r.get("unknown") is True for r in functions),
            "description and trial counters reconcile with actual phase events", summary, descriptions, functions)
    if nominal and name == "demand":
        first = [r for r in descriptions if r["stage"] == "scan" and r["round"] == 0]
        require(len(first) == 15 and {r["raw_recipe"] for r in first} == set(raw)
                and all(r.get("complete") is True for r in first), "first CURRENT scan describes all15", first)
        changed_first = {r["raw_recipe"] for r in first if r["decision"] == "changed"}
        require(len(changed_first) == 14 and {raw[i]["topology"] for i in changed_first} == set(range(15)) - {3},
                "all14 nonidentity descriptions are supported changes", first)
        for description in descriptions:
            if description["stage"] != "scan" or description.get("complete") is not True or description["decision"] != "changed":
                continue
            key = (description["round"], description["raw_recipe"])
            fs = [r for r in functions if r["stage"] == "scan" and (r["round"], r["raw_recipe"]) == key]
            vs = [r for r in values if r["stage"] == "scan" and (r["round"], r["raw_recipe"]) == key]
            require(len(fs) == len(vs) == 1 and fs[0].get("complete") is True and fs[0].get("unknown") is False
                    and vs[0].get("complete") is True and vs[0].get("exact") is True and vs[0].get("unknown") is False,
                    "each changed CURRENT description has one complete function/exact price", description, fs, vs)
    choices, comparisons, commits = (rows_of(rows, k) for k in
                                     ("admission_choice", "admission_comparison", "admission_commit"))
    previews = rows_of(rows, "preview_actual_comparison")
    require(len(commits) == summary["adoptions"], "actual Source commits count", commits, summary)
    if nominal:
        require(len(choices) == len(comparisons) == len(previews) == len(commits),
                "every selected nominal build fully checked before commit", choices, comparisons, previews, commits)
    ids = list(range(len(commits)))
    if nominal and name == "structural":
        supported = [r["raw_recipe"] for r in descriptions if r["stage"] == "scan"
                     and r.get("complete") is True and r["decision"] == "changed"]
        require(supported == sorted(supported) and [r.get("raw_recipe") for r in commits] == supported[:policy["max_admissions"]],
                "structural commits exactly the first supported changed raw descriptions", supported, commits)
    for records in (choices, comparisons, previews, commits):
        require(all(u64(r.get("proposal")) and u64(r.get("raw_recipe")) and r["raw_recipe"] in raw for r in records),
                "typed actual proposal/recipe join", records)
    require([r["proposal"] for r in commits] == ids, "ordered accepted Source IDs", commits)
    actual_patches = [r for r in rows if r["kind"] == "patch" and r.get("phase") in ("prepared", "cold")]
    for phase in ("prepared", "cold"):
        records = [r for r in actual_patches if r["phase"] == phase]
        require(summary[phase + "_build_calls"] == len(records)
                and summary[phase + "_clone_outputs"] == sum(r.get("complete") is True for r in records),
                "Source build/clone counters reconcile with actual patch phase records", phase, records, summary)
    choice_ids = {r["proposal"] for r in choices}
    for r in actual_patches:
        typed(r, "recipe", "port_index", "work", "charged_work", "ns", "copy_bytes")
        require(r["recipe"] in choice_ids and r["port_index"] == MAX
                and all(type(r.get(k)) is bool for k in ("complete", "changed", "single_port", "prefix_preserved",
                                                        "observations_preserved", "canonical_keys_unique")),
                "actual patch invocation binds accepted proposal scope", r)
        if nominal:
            require(r["recipe"] in ids and all(r[k] is True for k in
                    ("complete", "changed", "single_port", "prefix_preserved", "observations_preserved", "canonical_keys_unique")),
                    "nominal selected build produces one finalized Source clone", r)
    if nominal:
        for i in ids:
            records = [r for r in actual_patches if r["recipe"] == i]
            require(len(records) == 2 and {r["phase"] for r in records} == {"prepared", "cold"},
                    "one actual prepared/cold build per selected recipe", i, records)
    if nominal:
        require(all([r["proposal"] for r in records] == ids for records in (choices, comparisons, previews)),
                "preview/price/repair joins exact accepted range")
    positions = {id(r): index for index, r in enumerate(rows)}
    current, strict_count, exploratory_count = before, 0, 0
    forms = []
    for i, commit in enumerate(commits):
        choice, compared, preview = choices[i], comparisons[i], previews[i]
        recipe = commit["raw_recipe"]
        require(positions[id(preview)] < positions[id(compared)] < positions[id(commit)],
                "function equality precedes exact private root check, then Source commit", preview, compared, commit)
        require(choice["raw_recipe"] == compared["raw_recipe"] == preview["raw_recipe"] == recipe,
                "all selected phases use the same frozen raw tuple")
        typed(choice, "round", "current_before", "ranked_exact_value")
        typed(compared, "current_before", "joined_exact", "predicted_union", "repaired_root", "work", "ns")
        typed(preview, "rows", "patterns", "work", "ns")
        typed(commit, "current_best", "nodes", "edges")
        q = scores[raw[recipe]["topology"]]
        fresh_stage = "refresh"
        fresh = [r for r in values if r.get("stage") == fresh_stage and r["round"] == choice["round"]
                 and r["raw_recipe"] == recipe and r.get("complete") is True and r.get("exact") is True
                 and r.get("unknown") is False]
        builds = [r for r in actual_patches if r["recipe"] == i]
        require(len(fresh) == 1 and len(builds) == 2 and fresh[0]["exact_value"] == q
                and positions[id(fresh[0])] < positions[id(compared)]
                and max(positions[id(r)] for r in builds) < positions[id(preview)],
                "fresh exact price and actual builds precede full verification/repair", choice, fresh, builds, preview)
        if name == "demand":
            require(positions[id(fresh[0])] < min(positions[id(r)] for r in builds),
                    "selected CURRENT refresh price precedes every actual Source build", choice, fresh, builds)
        require(choice["current_before"] == compared["current_before"] == current
                and compared["joined_exact"] == q,
                "fresh CURRENT exact H, not an old or attained-only price", choice, compared)
        strict = q < current
        if name == "demand":
            require(choice["ranked_exact_value"] == q and choice.get("strict") is strict
                    and choice.get("exploratory") is (not strict), "exact demand choice ranking/classification", choice)
        else:
            require(choice["ranked_exact_value"] == MAX and choice.get("strict") is False
                    and choice.get("exploratory") is False, "structural choice is explicitly unranked", choice)
        require(commit.get("strict") is strict and commit.get("exploratory") is (not strict),
                "commit classifies the actual strict/non-improving outcome", commit)
        require(choice.get("refresh_required") is True and choice.get("global_ranking_claim") is False,
                "refresh required; ranking is only over frozen prefix", choice)
        require(all(preview.get(k) is True for k in ("complete", "equal", "h_verified_by_full_function_equality"))
                and preview.get("actual_h_requeried") is False and preview["rows"] >= 1 and preview["patterns"] >= 1,
                "full copied preview equals complete actual function before H transfer", preview)
        expected = min(current, q)
        require(compared.get("repair_exact") is True and compared.get("equal") is True
                and compared.get("source_adopted") is False and type(compared.get("private_chart_adopted")) is bool
                and compared["predicted_union"] == compared["repaired_root"] == expected
                and commit.get("source_adopted") is True and commit["current_best"] == expected,
                "exact private root before Source commit; old best preserved", compared, commit)
        if name == "demand":
            require(choice.get("ranking_complete_prefix") is True, "complete nominal frozen-prefix ranking", choice)
            round_id = choice["round"]
            changed = {r["raw_recipe"] for r in descriptions if r.get("stage") == "scan"
                       and r["round"] == round_id and r.get("complete") is True and r.get("decision") == "changed"}
            complete = {r["raw_recipe"] for r in functions if r.get("stage") == "scan"
                        and r["round"] == round_id and r.get("complete") is True and r.get("unknown") is False}
            priced = [r for r in values if r.get("stage") == "scan" and r["round"] == round_id
                      and r["raw_recipe"] in changed & complete and r.get("complete") is True
                      and r.get("exact") is True and r.get("unknown") is False]
            require(priced and (q, recipe) == min((r["exact_value"], r["raw_recipe"]) for r in priced),
                    "CURRENT exact-value then raw-ordinal deterministic priority", choice, priced)
            refreshed = [r for r in values if r.get("stage") == "refresh" and r["round"] == round_id
                         and r["raw_recipe"] == recipe and r.get("complete") is True
                         and r.get("exact") is True and r.get("unknown") is False]
            require(len(refreshed) == 1 and refreshed[0]["exact_value"] == q,
                    "selected price refreshed in exact CURRENT frame", choice, refreshed)
        strict_count += strict
        exploratory_count += not strict
        current = expected
        forms.append(raw[recipe]["topology"])
    require(current == final and strict_count == summary["strict_adoptions"]
            and exploratory_count == summary["exploratory_adoptions"], "retained best/counter prefix", summary)
    if name == "demand":
        require(exploratory_count <= 2 and forms == expected_forms,
                "bounded independently predicted strict/exploratory sequence", forms, expected_forms)
    if nominal:
        profiles = rows_of(rows, "profile_comparison")
        patches = rows_of(rows, "patch_comparison")
        require(len(profiles) == len(commits) and [r.get("proposal") for r in profiles] == ids
                and all(u64(r.get("proposal")) and r.get("complete") is True and r.get("equal") is True for r in profiles),
                "complete actual prepared/cold function equality", profiles)
        require(len(patches) == 2 * len(commits), "both actual Source patch directions", patches)
        for i in ids:
            pair = [r for r in patches if r.get("proposal") == i]
            require(len(pair) == 2 and all(u64(r.get("proposal")) and u64(r.get("direction")) for r in pair)
                    and {r["direction"] for r in pair} == {0, 1}
                    and all(all(r.get(k) is True for k in
                                ("complete", "observations_preserved", "productions_preserved")) for r in pair),
                    "actual Source structure/observation preservation", pair)
    snapshot = one(rows, "arm_profile_bank_final")
    require(all(type(snapshot.get(k)) is bool for k in
                ("available", "initialized", "pending", "trial", "complete", "trial_complete"))
            and snapshot["pending"] is False and snapshot["trial"] is False, "no final live numeric lease", snapshot)
    typed(snapshot, "stop", "error", "work", "copy_bytes", "states", "active_states", "products", "choices",
          "attempts", "adoptions", "discards", "imported_nodes", "imported_rows", "reused_nodes", "composed_nodes",
          "composition_rows", "cached_families", "family_hits", "family_profile_rows", "pending_rows", "trial_rows",
          "trial_attempts", "trial_discards", "trial_work", "trial_states", "trial_products", "trial_choices",
          "trial_composed_nodes", "owner_current_bytes", "owner_peak_bytes")
    if nominal:
        require(snapshot["available"] is True and snapshot["initialized"] is True
                and snapshot["adoptions"] == summary["adoptions"]
                and snapshot["trial_attempts"] >= len(functions)
                and snapshot["trial_work"] <= snapshot["work"]
                and snapshot["trial_states"] <= snapshot["states"]
                and snapshot["trial_products"] <= snapshot["products"]
                and snapshot["trial_choices"] <= snapshot["choices"],
                "live cumulative owner statistics include trials and all adoptions", snapshot)
    return summary


def check_output(args, work, prefix, arm, worsening, total, stem, baseline=False):
    family = Path(str(prefix) + "." + arm + ".family.pb")
    context = Path(str(prefix) + "." + arm + ".context.pb")
    require(family.is_file() and context.is_file(), "verified owned per-arm outputs", family, context)
    command = [str(args.exporter.resolve()), "--check-context", str(context)]
    if worsening:
        command.append("--worsening")
    if baseline:
        command.append("--baseline")
    run(command, stem, work, args.timeout_seconds)
    row = one(read_report(work / (stem + ".stdout")), "owned_context_check")
    require(row.get("complete") is True and row.get("observations_preserved") is True
            and row.get("raw_optimum") == row.get("assigned_total") == total
            and row.get("actual_ua") == (0 if worsening else 1), "independent owned reload/whole/UA", row)


def invoke(args, fixture, report, prefix, mode, before, bank=8, work=6400000000):
    run([str(args.caller.resolve()), str(fixture / "SOURCE.pb"), str(fixture / "WITNESS.pb"), str(report),
         "--producer", "four", "--admission", mode, "--expected-score", str(before),
         "--min-leaves", "4", "--max-leaves", "4", "--geometry-limit", "1", "--replay-port", "1:0",
         "--bank", str(bank), "--pair-work", str(work), "--scan-seconds", "30", "--output-prefix", str(prefix)],
        report.stem, report.parent, args.timeout_seconds)
    return read_report(report)


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("--caller", required=True, type=Path)
    p.add_argument("--exporter", required=True, type=Path)
    p.add_argument("--timeout-seconds", type=int, default=60)
    args = p.parse_args()
    require(1 <= args.timeout_seconds <= 180, "finite subprocess timeout")
    work = Path(tempfile.mkdtemp(prefix="grammar-native-trial-smoke-"))
    try:
        fixtures = {}
        raw_reference = None
        for case, worsening, before, final, sequence in (
                ("gain", False, 7, 4, [4, 7, 13]), ("worsening", True, 2, 2, [0, 6])):
            fixture = work / (case + "-fixture")
            command = [str(args.exporter.resolve()), str(fixture)]
            if worsening:
                command.append("--worsening")
            run(command, case + "-export", work, args.timeout_seconds)
            exported = one(read_report(work / (case + "-export.stdout")), "fixture_export")
            require(exported.get("complete") is True and exported.get("source_optimum") == before
                    and exported.get("witness_score") == before and exported.get("witness_ua") == (0 if worsening else 1),
                    "independent verified initial fixture", exported)
            fixtures[case] = fixture
            report, prefix = work / (case + ".jsonl"), work / case
            rows = invoke(args, fixture, report, prefix, "paired", before)
            common, arms = split_arms(rows, ("structural", "demand"))
            policy, raw = common_checks(rows, common, "paired", 8, 6400000000, before)
            signature = [(r["raw_recipe"],) + tuple(r[k] for k in FIELDS) for r in raw.values()]
            if raw_reference is None:
                raw_reference = signature
            else:
                require(signature == raw_reference, "same geometry/raw stream independent of leaf scores")
            summaries = {}
            for arm in ("structural", "demand"):
                summaries[arm] = arm_checks(arm, arms[arm], policy, raw, WORSEN if worsening else GAIN,
                                            before, final, sequence)
                check_output(args, work, prefix, arm, worsening, final, case + "-" + arm + "-owned")
            demand = summaries["demand"]
            require(demand["strict_adoptions"] == (0 if worsening else 1)
                    and demand["exploratory_adoptions"] == 2, "finite strict-plus-two law", demand)
            if worsening:
                chosen = rows_of(arms["demand"], "admission_choice")
                require(all(r["ranked_exact_value"] == 3 > r["current_before"] == 2
                            and r.get("strict") is False and r.get("exploratory") is True for r in chosen),
                        "actual genuinely worsening admissions, not only neutral", chosen)
            paired = one(common, "admission_summary")
            typed(paired, "structural_clone_outputs", "demand_clone_outputs", "saved_clone_outputs")
            control = summaries["structural"]["prepared_clone_outputs"] + summaries["structural"]["cold_clone_outputs"]
            selected = demand["prepared_clone_outputs"] + demand["cold_clone_outputs"]
            require(paired["structural_clone_outputs"] == control and paired["demand_clone_outputs"] == selected
                    and paired["saved_clone_outputs"] == max(0, control - selected)
                    and paired.get("demand_uses_fewer_clones") is (selected < control)
                    and selected < control, "observed actual Source clones saved in this fixed control", paired, summaries)
        fixture = fixtures["gain"]
        report, prefix = work / "bank1.jsonl", work / "bank1"
        rows = invoke(args, fixture, report, prefix, "demand", 7, bank=1)
        common, arms = split_arms(rows, ("demand",))
        policy, raw = common_checks(rows, common, "demand", 1, 6400000000, 7)
        summary = arm_checks("demand", arms["demand"], policy, raw, GAIN, 7, 4, [4])
        require(summary["adoptions"] == summary["strict_adoptions"] == 1
                and summary["exploratory_adoptions"] == 0, "one-admission cap never refilled", summary)
        check_output(args, work, prefix, "demand", False, 4, "bank1-owned")
        report, prefix = work / "low-work.jsonl", work / "low-work"
        rows = invoke(args, fixture, report, prefix, "demand", 7, work=1)
        common, arms = split_arms(rows, ("demand",))
        policy, raw = common_checks(rows, common, "demand", 8, 1, 7)
        summary = arm_checks("demand", arms["demand"], policy, raw, GAIN, 7, 7, [], nominal=False)
        require(summary["complete"] is False and summary["capped"] is True
                and summary["adoptions"] == 0 and summary["arm_work"] <= 1
                and summary["prepared_clone_outputs"] == summary["cold_clone_outputs"] == 0,
                "low total stops without fake trial/Source adoption or allowance refill", summary)
        if summary["publication_verified"]:
            check_output(args, work, prefix, "demand", False, 7, "low-work-owned", baseline=True)
    except Exception:
        print(f"trial caller smoke failure artifacts retained: {work}", flush=True)
        raise
    shutil.rmtree(work)
    print("grammar trial caller smoke passed: exact strict/worsening demand, owned best, finite caps, actual clones")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
