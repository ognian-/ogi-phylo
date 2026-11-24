#!/usr/bin/env python3
"""Public FOUR flow: ordered 15-form parity and exact weighted 7-to-4 publication."""
import argparse
from pathlib import Path
import shutil
import sys
import tempfile

# Reuse only the older qualified strict JSON/subprocess helpers.
sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "grammar_native_port_original"))
from caller_smoke import integer, one, read_report, require, run


TUPLE_FIELDS = ("parent", "clade", "root", "nested_edge", "variant",
                "second_nested_edge", "topology")
U64_MAX = (1 << 64) - 1
ROLES = {"source", "witness", "baseline", "base_chart", "repair_chart", "outside",
         "candidate0", "candidate1", "query", "metadata", "witness_preparation",
         "local_graph", "local_chart", "local_scratch", "raw", "assigned",
         "verification", "writer", "patch_preparation", "profile_bank", "response_novelty"}
EXTRA_ROLES = {"patch_preparation", "profile_bank", "response_novelty"}


def u64(value):
    return integer(value) and value <= U64_MAX


def request_tuple(row, producer):
    require(row.get("producer") == producer and all(u64(row.get(k)) for k in TUPLE_FIELDS),
            "typed full request tuple", row)
    require(row["variant"] == 0 if producer == "four" else row["variant"] in (0, 1),
            "producer variant contract", row)
    return (row["producer"],) + tuple(row[k] for k in TUPLE_FIELDS)


def policy_fields(rows, producer, mode):
    row = one(rows, "reuse_policy")
    require(row.get("producer") == producer and row.get("screen_mode") == mode,
            "effective producer/screening policy", row)
    expected = {"min_leaves": 4, "max_leaves": 4, "accepted_bank_cap": 16,
                "catalogue_prefix": 1 if producer == "four" else 16,
                "raw_recipe_prefix_per_port": 240 if producer == "four" else 16,
                "minimum_outside_rows": 1 if producer == "four" else 2,
                "minimum_changed_attachments": 1 if producer == "four" else 4}
    if producer == "four":
        expected.update(four_skeleton_cap=16, four_forms_per_skeleton=15)
    require(all(u64(row.get(k)) and row[k] == v for k, v in expected.items()),
            "captured independent catalogue/raw/bank limits", row, expected)
    require(row.get("score_based_selection") is False and row.get("replay_port") is True
            and row.get("replay_parent") == 1 and row.get("replay_clade") == 0
            and row.get("response_novelty_selection_gate") is False,
            "structural gates/diagnostic-only novelty", row)



def events(rows, mode, producer):
    result, seen = [], set()
    for row in rows:
        if row["kind"] != "screen_decision" or row.get("mode") != mode:
            continue
        require(row.get("producer") == producer, "captured structural producer", row)
        require(row.get("complete") is True and row.get("decision") in
                ("changed", "represented", "unsupported"), "complete structural classification", row)
        require(all(u64(row.get(k)) for k in ("raw_recipe", "rejection_code") + TUPLE_FIELDS),
                "typed complete request", row)
        require(row["variant"] in (0, 1) and type(row.get("build_called")) is bool,
                "typed variant/build fact", row)
        require(row["parent"] == 1 and row["clade"] == 0 and row["root"] == 2,
                "literal proper replay port and source root", row)
        key = request_tuple(row, producer)
        require(key not in seen, "duplicate complete raw request", key)
        seen.add(key)
        require(row["build_called"] is (mode == "materialize" or row["decision"] == "changed"),
                "preflight only constructs changed requests", row)
        result.append((row["raw_recipe"], key, row["decision"], row["rejection_code"]))
    require(result, "nonempty ordered request stream", mode, producer)
    require([x[0] for x in result] == sorted({x[0] for x in result}),
            "raw ordinals remain unique/in order", result)
    if producer == "four":
        require(len(result) == 15 and [x[1][-1] for x in result] == list(range(15)),
                "all fifteen forms survive geometry-limit1, in public order", result)
        require(all(x[1][4] == 3 and x[1][6] == 4 for x in result),
                "one actual balanced three-connector skeleton", result)
        require(result[3][2] == "represented", "original identity form3 remains represented", result[3])
    else:
        require(len(result) == 4 and [(x[1][4], x[1][5]) for x in result] ==
                [(3, 0), (3, 1), (4, 0), (4, 1)], "legacy stored-edge/rotation order", result)
        require(all(x[1][6] == U64_MAX and x[1][7] == 0 for x in result),
                "legacy request defaults remain explicit", result)
    return result


def arm(rows, mode):
    decisions = [r for r in rows if r["kind"] == "screen_decision" and r.get("mode") == mode]
    summaries = [r for r in rows if r["kind"] == "screen_arm" and r.get("mode") == mode]
    require(len(summaries) == 1, "one screen arm", mode, summaries)
    row = summaries[0]
    expected = {"raw_attempts": len(decisions),
                "changed": sum(r["decision"] == "changed" for r in decisions),
                "represented": sum(r["decision"] == "represented" for r in decisions),
                "unsupported": sum(r["decision"] == "unsupported" for r in decisions),
                "build_calls": sum(r["build_called"] for r in decisions),
                "clone_outputs": sum(r["build_called"] and r["decision"] != "unsupported" for r in decisions)}
    require(row.get("complete") is True and all(u64(row.get(k)) and row[k] == v
            for k, v in expected.items()), "arm counts reconcile with actual requests", row, expected)
    require(all(u64(row.get(k)) for k in ("work", "copy_bytes", "initialization_work")),
            "typed bounded screen costs", row)
    return row


def common(rows):
    retired, baseline = one(rows, "retirement"), one(rows, "baseline_witness")
    require(retired.get("execute_succeeded") is True and retired.get("all_owned_roles_retired") is True,
            "all caller-owned roles retire", retired)
    require(baseline.get("total") == 7 and baseline.get("whole_verified") is True
            and baseline.get("original_observations_verified") is True,
            "independent weighted input member7", baseline)
    budgets = [r for r in rows if r["kind"] == "budget"]
    require(len(budgets) == 21 and {r.get("role") for r in budgets} == ROLES,
            "all twenty-one owned roles reported exactly once", budgets)
    for row in budgets:
        require(all(u64(row.get(k)) for k in ("limit_bytes", "current_bytes", "peak_bytes", "copy_bytes"))
                and 0 < row["limit_bytes"] < U64_MAX and row["current_bytes"] == 0
                and row["peak_bytes"] <= row["limit_bytes"], "actual zero-current budget cleanup", row)
        if row["role"] in EXTRA_ROLES:
            require("scratch_peak_bytes" not in row, "extra role does not invent scratch metric", row)
        else:
            require(u64(row.get("scratch_peak_bytes")), "common role scratch metric", row)


def paired(rows, producer):
    materialized, prepared = events(rows, "materialize", producer), events(rows, "preflight", producer)
    require(materialized == prepared, "ordered full-request/decision/rejection parity", materialized, prepared)
    arm(rows, "materialize")
    arm(rows, "preflight")
    parity = one(rows, "screen_mode_comparison")
    require(parity.get("complete") is True and parity.get("equal") is True,
            "complete paired structural audit", parity)
    maps = [r for r in rows if r["kind"] == "screen_source_comparison"]
    require(len(maps) == 2 and all(u64(r.get("direction")) for r in maps)
            and {r.get("direction") for r in maps} == {0, 1}
            and all(all(r.get(k) is True for k in
                        ("complete", "equal", "observations_preserved", "productions_preserved")) for r in maps),
            "bidirectional final private grammar parity", maps)
    return prepared


def novelty(rows, bank, recipes):
    initial = one(rows, "response_novelty_initialization")
    require(all(type(initial.get(k)) is bool for k in ("complete", "unknown", "selection_gate"))
            and initial["selection_gate"] is False and type(initial.get("reason")) is str,
            "diagnostic-only initialization", initial)
    require(all(u64(initial.get(k)) for k in ("original_children", "imported_rows", "original_union_rows",
                                             "work", "lifetime_work", "copy_bytes", "ns", "error")),
            "typed initialization accounting", initial)
    require(initial["unknown"] is (not initial["complete"]), "initialization availability", initial)
    require(initial["complete"] is True and initial["unknown"] is False
            and initial["original_children"] == initial["original_union_rows"] == initial["imported_rows"] == 1,
            "literal nominal original function: one B6/full[AC,AC,AC,A] row", initial)
    metrics = [r for r in rows if r["kind"] == "response_novelty"]
    adoptions = [r for r in rows if r["kind"] == "response_novelty_adoption"]
    require(len(metrics) == len(adoptions) == bank
            and all(u64(r.get("proposal")) for r in metrics + adoptions)
            and [r["proposal"] for r in metrics] == [r["proposal"] for r in recipes]
            and [r["proposal"] for r in adoptions] == [r["proposal"] for r in recipes],
            "one measured/adopted diagnostic per actual bank entry", metrics, adoptions)
    first, adopted_first = metrics[0], adoptions[0]
    require(recipes[0]["topology"] == 0 and first.get("complete") is True
            and first.get("counts_available") is True and first.get("unknown") is False
            and first.get("pending_rows") == first.get("original_union_rows") == first.get("cumulative_union_rows_before") == 1,
            "literal first form0 repeats the complete original B6/full mask row", recipes[0], first)
    for basis in ("original", "cumulative"):
        require(first.get("equal_represented_vs_" + basis) == 1
                and all(first.get(category + "_vs_" + basis) == 0
                        for category in ("new_masks", "cheaper_existing_masks", "dominated")),
                "independent nominal exact equality classification", basis, first)
    require(adopted_first.get("complete") is True and adopted_first.get("unknown") is False
            and adopted_first.get("cumulative_union_rows") == 1,
            "equal first row leaves the exact cumulative union at one", adopted_first)
    last_work = initial["lifetime_work"]
    for row, adopted, recipe in zip(metrics, adoptions, recipes):
        require(row["proposal"] == adopted["proposal"] == recipe["proposal"], "novelty actual adoption join")
        counts = [category + "_vs_" + basis for basis in ("original", "cumulative")
                  for category in ("new_masks", "cheaper_existing_masks", "equal_represented", "dominated")]
        require(all(u64(row.get(k)) for k in counts + ["pending_rows", "original_union_rows",
                "cumulative_union_rows_before", "work", "lifetime_work", "copy_bytes", "ns", "error"]),
                "typed full-vector/minimum-B diagnostic", row)
        require(all(type(row.get(k)) is bool for k in ("complete", "unknown", "counts_available"))
                and row.get("selection_gate") is False and row.get("future_edit_equivalence_claim") is False
                and row.get("adopted") is False and type(row.get("reason")) is str,
                "response measurement is not a selection or equivalence gate", row)
        require(last_work <= row["lifetime_work"] <= 200000000, "diagnostic lifetime WORK never refills", row)
        last_work = row["lifetime_work"]
        if row["complete"]:
            require(row["counts_available"] is True and row["unknown"] is False
                    and initial["complete"] is True and row["original_union_rows"] == initial["original_union_rows"]
                    and row["cumulative_union_rows_before"] >= row["original_union_rows"],
                    "frozen original versus cumulative complete basis", row)
            for basis in ("original", "cumulative"):
                require(sum(row[c + "_vs_" + basis] for c in
                            ("new_masks", "cheaper_existing_masks", "equal_represented", "dominated")) == row["pending_rows"],
                        "each pending full-mask row classified exactly once", row)
            require(row["new_masks_vs_cumulative"] <= row["new_masks_vs_original"],
                    "cumulative union contains original masks", row)
        else:
            require(row["unknown"] is True and row["counts_available"] is False
                    and all(row[k] == 0 for k in counts), "unknown is not measured zero novelty", row)
        require(adopted.get("adopted") is True and adopted.get("selection_gate") is False
                and all(type(adopted.get(k)) is bool for k in ("complete", "unknown"))
                and all(u64(adopted.get(k)) for k in ("cumulative_union_rows", "precharged_commit_work", "copy_bytes", "ns")),
                "adoption diagnostic only after actual Source/chart/bank adoption", adopted)
        require(adopted["unknown"] is (not adopted["complete"]), "adoption availability", adopted)


def numerical_flow(rows, prefix, requests):
    summary, screen = one(rows, "summary"), one(rows, "screen_summary")
    require(screen.get("qualified") is True and all(summary.get(k) is True for k in
            ("qualified", "complete", "final_repair_exact", "selected_context_verified")),
            "qualified complete FOUR pipeline", screen, summary)
    bank = summary.get("bank")
    require(u64(bank) and 1 <= bank <= 16, "finite accepted bank", bank)
    recipes = [r for r in rows if r["kind"] == "frozen_recipe"]
    require(len(recipes) == bank and all(u64(r.get("proposal")) for r in recipes)
            and [r["proposal"] for r in recipes] == list(range(bank)),
            "complete ordered accepted-bank recipe join", recipes)
    changed = {entry[1] for entry in requests if entry[2] == "changed"}
    frozen = [request_tuple(r, "four") for r in recipes]
    require(len(set(frozen)) == bank and all(key in changed for key in frozen),
            "frozen recipes come from actual changed raw requests", frozen, changed)
    patches_built = [r for r in rows if r["kind"] == "patch" and r.get("phase") in ("prepared", "cold")]
    require(len(patches_built) == 2 * bank and all(u64(r.get("recipe")) and r["recipe"] < bank for r in patches_built),
            "one cold and prepared structural patch per accepted bank entry", patches_built)
    for proposal in range(bank):
        pair = [r for r in patches_built if r.get("recipe") == proposal]
        require(len(pair) == 2 and {r.get("phase") for r in pair} == {"prepared", "cold"},
                "cold/prepared actual recipe binding", pair)
        for row in pair:
            require(row.get("connector_count") == 3 and row.get("block_count") == 4,
                    "four whole blocks/three actual connectors", row)
            for index in range(3):
                require(all(u64(row.get("connector" + str(index) + "_" + k)) for k in ("node", "anchor", "origin"))
                        and type(row.get("connector" + str(index) + "_reused")) is bool,
                        "typed connector receipt", row)
            for index in range(4):
                require(all(u64(row.get("block" + str(index) + "_" + k)) for k in ("parent", "clade")),
                        "typed whole-family block receipt", row)
    comparisons = [r for r in rows if r["kind"] == "comparison"]
    profiles = [r for r in rows if r["kind"] == "profile_comparison"]
    patches = [r for r in rows if r["kind"] == "patch_comparison"]
    require(len(comparisons) == len(profiles) == bank and len(patches) == 2 * bank,
            "every bank entry has full patch/profile/root checks", bank, comparisons, profiles, patches)
    proposals = [r.get("proposal") for r in comparisons]
    accepted = [r["proposal"] for r in recipes]
    require(all(u64(i) for i in proposals) and proposals == accepted
            and all(u64(r.get("proposal")) for r in profiles + patches)
            and [r["proposal"] for r in profiles] == accepted
            and list(dict.fromkeys(r["proposal"] for r in patches)) == accepted,
            "ordered comparison/profile/patch IDs join actual accepted recipes", accepted, proposals, profiles, patches)
    for proposal in proposals:
        pair = [r for r in patches if r.get("proposal") == proposal]
        require(len(pair) == 2 and all(u64(r.get("direction")) for r in pair)
                and {r.get("direction") for r in pair} == {0, 1}
                and all(all(r.get(k) is True for k in
                            ("complete", "observations_preserved", "productions_preserved")) for r in pair),
                "complete production/observation patch equality", pair)
        profile = [r for r in profiles if r.get("proposal") == proposal]
        require(len(profile) == 1 and profile[0].get("complete") is True and profile[0].get("equal") is True,
                "complete full-vector/minimum-baseline profile equality", profile)
    values = []
    for row in comparisons:
        require(all(row.get(k) is True for k in ("repair_exact", "outside_exact_for_accumulated_bank", "equal"))
                and u64(row.get("repaired_root")) and u64(row.get("predicted_root_upper"))
                and row["predicted_root_upper"] == row["repaired_root"],
                "exact accumulated-outside/full-root equality", row)
        values.append(row["repaired_root"])
    require(all(v in (4, 7) for v in values) and values == sorted(values, reverse=True) and values[-1] == 4,
            "independently enumerated exact weighted7-to4 result", values)
    require(Path(str(prefix) + ".family.pb").is_file() and Path(str(prefix) + ".context.pb").is_file(),
            "owned final grammar/context publication")
    novelty(rows, bank, recipes)


def check_context_prefixes(rows, enabled):
    probes = [row for row in rows if row["kind"] == "query_prefix"]
    policy = one(rows, "reuse_policy")
    if not enabled:
        require("probe_context_prefixes" not in policy and not probes,
                "ordinary run leaves the optional probes disabled")
        return
    require(policy.get("probe_context_prefixes") is True, "opt-in prefix policy")
    full = {(row["proposal"], row["regional_row"]): row
            for row in rows if row["kind"] == "query"}
    patterns = one(rows, "bootstrap_basis_copy")["patterns"]
    remaining = {(proposal, regional, size) for proposal, regional in full for size in (1, 3)}
    for row in probes:
        key = (row["proposal"], row["regional_row"], row["requested_rows"])
        require(key in remaining, "unique probe for a paid, full-basis regional query", row)
        remaining.remove(key)
        complete = full[key[:2]]
        count = min(key[2], complete["rows_evaluated"])
        require(count > 0 and row.get("expected_rows") == row.get("rows_evaluated") == count
                and row.get("attempted") is True and row.get("available") is True
                and row.get("work") == (count + 1) * (patterns + 1)
                and 0 <= row["outside_row"] < count
                and row["upper"] >= complete["upper"], "coherent prefix price and work", row)
        if count == complete["rows_evaluated"]:
            require(row["upper"] == complete["upper"], "complete prefix price agrees", row)
    require(full and not remaining, "both prefix probes cover every complete query", remaining)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--caller", required=True, type=Path)
    parser.add_argument("--exporter", required=True, type=Path)
    parser.add_argument("--timeout-seconds", type=int, default=60)
    args = parser.parse_args()
    require(1 <= args.timeout_seconds <= 180, "finite subprocess timeout")
    work = Path(tempfile.mkdtemp(prefix="grammar-native-four-smoke-"))
    try:
        fixture = work / "fixture"
        run([str(args.exporter.resolve()), str(fixture)], "export", work, args.timeout_seconds)
        exported = one(read_report(work / "export.stdout"), "fixture_export")
        require(exported.get("complete") is True and exported.get("source_optimum") == 7
                and exported.get("witness_score") == 7 and exported.get("witness_ua") == 1
                and exported.get("four_optimum") == 4, "verified literal export", exported)
        source, witness = fixture / "SOURCE.pb", fixture / "WITNESS.pb"
        require(source.is_file() and witness.is_file(), "fixture inputs")
        base = [str(args.caller.resolve()), str(source), str(witness)]
        options = ["--expected-score", "7", "--scan-seconds", "30", "--min-leaves", "4",
                   "--max-leaves", "4", "--bank", "16", "--replay-port", "1:0"]
        streams = {}
        for mode in ("preflight", "paired"):
            report, prefix = work / (mode + ".jsonl"), work / (mode + "-output")
            context_options = ["--probe-context-prefixes"] if mode == "preflight" else []
            run(base + [str(report)] + options + ["--producer", "four", "--geometry-limit", "1",
                "--screen-mode", mode, "--output-prefix", str(prefix)] + context_options,
                mode, work, args.timeout_seconds)
            rows = read_report(report)
            common(rows)
            policy_fields(rows, "four", mode)
            if mode == "paired":
                streams[mode] = paired(rows, "four")
            else:
                streams[mode] = events(rows, "preflight", "four")
                arm(rows, "preflight")
            numerical_flow(rows, prefix, streams[mode])
            check_context_prefixes(rows, mode == "preflight")
            stem = mode + "-owned-check"
            run([str(args.exporter.resolve()), "--check-context", str(prefix) + ".context.pb"],
                stem, work, args.timeout_seconds)
            checked = one(read_report(work / (stem + ".stdout")), "owned_context_check")
            require(checked.get("complete") is True and checked.get("observations_preserved") is True
                    and checked.get("raw_optimum") == checked.get("assigned_total") == 4
                    and checked.get("actual_ua") == 1, "independent owned reload/all-column score4", checked)
        require(streams["preflight"] == streams["paired"], "standalone/paired ordered full-request parity")
        report = work / "sampled.jsonl"
        run(base + [str(report)] + options + ["--producer", "four", "--geometry-limit", "1",
            "--screen-mode", "preflight", "--screen-only", "--proposal-seed", "0",
            "--proposal-attempts", "6"], "sampled", work, args.timeout_seconds)
        rows = read_report(report)
        common(rows)
        policy_fields(rows, "four", "preflight")
        sampled = [r for r in rows if r["kind"] == "screen_decision"]
        expected_draws = [10, 9, 3, 7, 11, 5]
        require([r.get("draw_ordinal") for r in sampled] == list(range(6)) and
                [r.get("raw_recipe") for r in sampled] == expected_draws,
                "seeded raw ordinals sampled without replacement", sampled)
        literal_request = {r[0]: r[1] for r in streams["preflight"]}
        require(all(request_tuple(r, "four") == literal_request[raw_id] and
                    r.get("complete") is True for r, raw_id in zip(sampled, expected_draws)),
                "sample uses original full tuples and actual structural checks", sampled)
        bank = one(rows, "screen_bank")
        require(bank.get("raw_recipes") == 15 and bank.get("attempted") == 6 and
                bank.get("proposal_seed") == 0 and bank.get("proposal_attempts_limit") == 6 and
                bank.get("draw_limit") == 6 and bank.get("draw_limit_reached") is True and
                bank.get("sampling_work") == 27 and bank.get("capped") is False and
                bank.get("score_read") is False, "fixed draw limit and charged sampling scope", bank)
        report = work / "census.jsonl"
        run(base + [str(report)] + options + ["--producer", "four", "--census-ports", "2"],
            "census", work, args.timeout_seconds)
        rows = read_report(report)
        common(rows)
        census, summary = one(rows, "exterior_census"), one(rows, "summary")
        require(census.get("parent") == 1 and census.get("clade") == 0 and
                census.get("outside_rows") == census.get("outside_prefix") == 1 and
                census.get("available") is True and census.get("outside_complete") is True and
                census.get("inside_sample") == census.get("work") == 0 and
                census.get("score_authority") is False,
                "singleton outside census skips irrelevant profile comparison", census)
        require(summary.get("complete") is True and summary.get("catalogue_exhausted") is True and
                summary.get("census_matched") == summary.get("census_complete") == 1,
                "census exhausts the one requested catalogue entry", summary)
        require(not any(row["kind"] in ("screen_decision", "query", "comparison") or
                        row.get("phase") == "repair_baseline" for row in rows),
                "census performs no new candidate scoring or repair")
        report, prefix = work / "three.jsonl", work / "three-output"
        run(base + [str(report)] + options + ["--producer", "three", "--geometry-limit", "16",
            "--screen-mode", "paired", "--screen-only", "--output-prefix", str(prefix)],
            "three", work, args.timeout_seconds)
        rows = read_report(report)
        common(rows)
        policy_fields(rows, "three", "paired")
        paired(rows, "three")
        summary, screen = one(rows, "summary"), one(rows, "screen_summary")
        require(screen.get("qualified") is False and summary.get("qualified") is False
                and summary.get("stop") == "no_qualifying_port", "legacy THREE honest no qualifier", summary)
        require(not any(r["kind"] in ("comparison", "profile_comparison", "patch_comparison") for r in rows),
                "no numerical pair authority from failed legacy qualification")
        require(not Path(str(prefix) + ".family.pb").exists() and not Path(str(prefix) + ".context.pb").exists(),
                "no publication for unqualified THREE")
    except Exception:
        print(f"four-block caller smoke failure artifacts retained: {work}", flush=True)
        raise
    shutil.rmtree(work)
    print("grammar FOUR caller smoke passed:15 ordered forms, exact7-to4, verified owned reload, legacy noqual")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
