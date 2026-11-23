"""Finite public endpoint controls. New producer implementations stay unread."""
import json
import pathlib
import subprocess
import sys
import tempfile

MAX = (1 << 64) - 1
LOG_ROOT = None
CALL_COUNT = 0
REQUEST = ("parent", "clade", "root", "nested_edge", "second_nested_edge",
           "topology", "variant", "donor0_parent", "donor0_clade",
           "donor1_parent", "donor1_clade", "donor2_parent", "donor2_clade")


def check(test, message):
    if not test:
        raise AssertionError(message)


def uint(row, key):
    value = row.get(key)
    check(type(value) is int and 0 <= value <= MAX, (key, row))
    return value


def flag(row, key):
    check(type(row.get(key)) is bool, (key, row))
    return row[key]


def unique(pairs):
    result = {}
    for key, value in pairs:
        check(key not in result, ("duplicate JSON key", key))
        result[key] = value
    return result


def decode(text):
    rows = []
    for line in text.splitlines():
        row = json.loads(line, object_pairs_hook=unique,
                         parse_constant=lambda value: check(False, value))
        check(type(row) is dict and type(row.get("kind")) is str, row)
        rows.append(row)
    return rows


def of(rows, kind):
    return [row for row in rows if row["kind"] == kind]


def one(rows, kind):
    selected = of(rows, kind)
    check(len(selected) == 1, (kind, selected))
    return selected[0]


def run(argv, expected=0):
    global CALL_COUNT
    command = [str(value) for value in argv]
    done = subprocess.run(command, text=True,
                          stdout=subprocess.PIPE, stderr=subprocess.PIPE,
                          timeout=180)
    CALL_COUNT += 1
    if LOG_ROOT is not None:
        stem = LOG_ROOT / f"call-{CALL_COUNT:04d}"
        stem.with_suffix(".json").write_text(json.dumps(
            {"argv": command, "returncode": done.returncode}) + "\n")
        stem.with_suffix(".stdout").write_text(done.stdout)
        stem.with_suffix(".stderr").write_text(done.stderr)
    check(not any(marker in done.stderr for marker in
                  ("AddressSanitizer", "UndefinedBehaviorSanitizer", "LeakSanitizer", "runtime error:")),
          (argv, done.stderr))
    allowed = (expected,) if type(expected) is int else tuple(expected)
    check(done.returncode in allowed,
          (argv, done.returncode, done.stdout, done.stderr))
    return done


def exact_bounds(row, value_key):
    if flag(row, "value_exact"):
        check(uint(row, "lower") == uint(row, "upper") == uint(row, value_key), row)


def oracle(exporter, *args):
    rows = decode(run([exporter, *args]).stdout)
    check(len(rows) == 1, rows)
    return rows[0]


def inspect_report(rows, mode, columns, work_limit=20_000_000_000,
                   start_factor=4, target_factor=3):
    policy = one(rows, "endpoint_policy")
    check(policy.get("mode") == mode and flag(policy, "target_guided")
          and not flag(policy, "canonical_union")
          and not flag(policy, "global_search_claim"), policy)
    check(uint(policy, "reserved_bytes") < 16 * (1 << 30), policy)
    check(uint(policy, "work_limit") == work_limit, policy)
    summary = one(rows, "endpoint_summary")
    check(not flag(summary, "search_exhausted")
          and uint(summary, "work") <= work_limit, summary)
    exact_bounds(summary, "final_value")
    for kind in ("replay_step", "subset"):
        for row in of(rows, kind):
            exact_bounds(row, "value")
    for row in of(rows, "reference_union"):
        exact_bounds(row, "score")
    retirement = one(rows, "retirement")
    check(flag(retirement, "execute_succeeded")
          and flag(retirement, "all_owned_roles_retired"), retirement)
    budgets = of(rows, "budget")
    check(budgets and len({row.get("role") for row in budgets}) == len(budgets), budgets)
    for row in budgets:
        check(uint(row, "current_bytes") == 0
              and uint(row, "peak_bytes") <= uint(row, "limit_bytes"), row)
    for row in of(rows, "endpoint_check"):
        if flag(row, "complete"):
            check(flag(row, "whole_verified")
                  and flag(row, "original_observations_verified"), row)
            check(uint(row, "score") == (start_factor if row.get("endpoint") == "start" else target_factor) * columns
                  and uint(row, "actual_ua") == columns, row)
    for row in of(rows, "candidate"):
        check(row.get("producer") in {"three", "four", "join", "fragment"}
              and row.get("source_constructed") is False, row)
        for key in REQUEST:
            uint(row, key)
    for row in of(rows, "coverage"):
        check(row.get("status") in {"root_interface", "nonbinary", "missing_donor",
              "canonical", "represented", "unavailable", "untested"}
              and type(row.get("reason")) is str, row)
    if mode == "structure":
        check(not flag(summary, "value_exact"), summary)
        check(not of(rows, "regional_query"), "structure supplied numerical H")
        check(all(not flag(row, "available") for row in of(rows, "interaction")), rows)
    return summary


def saved(rows, suffix):
    matches = [pathlib.Path(row["path"]) for row in of(rows, "saved")
               if type(row.get("path")) is str and row["path"].endswith(suffix)]
    check(len(matches) == 1 and matches[0].is_file(), (suffix, matches))
    return matches[0]


def replay_math(rows, exporter, source, start, target, columns):
    summary = one(rows, "endpoint_summary")
    check(flag(summary, "complete") and flag(summary, "value_exact")
          and flag(summary, "source_start_member") and flag(summary, "target_member")
          and uint(summary, "initial_value") == 4 * columns
          and uint(summary, "final_value") == 3 * columns, summary)
    checks = of(rows, "endpoint_check")
    check({row.get("endpoint") for row in checks if row.get("complete")} == {"start", "target"}, checks)
    diff = one(rows, "topology_diff")
    check(flag(diff, "complete") and flag(diff, "hard_polytomies_present")
          and flag(diff, "root_partition_equal")
          and uint(diff, "missing_target_partitions") > 0
          and uint(diff, "eligible_cuts") > 0, diff)
    for row in of(rows, "cut"):
        check(flag(row, "proper") and uint(row, "leaves") == 4, row)
    family, context = saved(rows, ".family.pb"), saved(rows, ".context.pb")
    for phase, member in (("source_start", True), ("source_target", False),
                          ("main_target", True), ("reference_target", True)):
        check(any(row.get("phase") == phase and row.get("complete") is True
                  and row.get("member") is member
                  and row.get("genotypes_ignored") is True
                  for row in of(rows, "membership")), (phase, of(rows, "membership")))
    owned = oracle(exporter, "owned", source, family, context, target, columns)
    check(uint(owned, "source_value") == 3 * columns
          and uint(owned, "context_value") == 3 * columns
          and uint(owned, "actual_ua") == columns, owned)
    recipes = sorted(of(rows, "recipe"), key=lambda row: uint(row, "macro"))
    check(0 < len(recipes) <= 4 and [uint(row, "macro") for row in recipes] == list(range(len(recipes))), recipes)
    steps = [row for row in of(rows, "replay_step") if uint(row, "branch") == 0]
    check(len(steps) == len(recipes), steps)
    bounds, n, e, previous = [], 17, 16, 4 * columns
    for recipe, step in zip(recipes, steps):
        macro = uint(recipe, "macro")
        for key in REQUEST:
            uint(recipe, key)
        check(uint(recipe, "dependencies") < (1 << macro), recipe)
        check(all(flag(recipe, key) for key in ("changed", "prefix_preserved", "observations_preserved", "single_port", "canonical_keys_unique")), recipe)
        check(uint(step, "macro") == macro and flag(step, "complete")
              and flag(step, "value_exact") and flag(step, "old_parses_preserved")
              and flag(step, "old_payload_preserved")
              and uint(step, "current_before") == previous, step)
        if flag(step, "prediction_available"):
            check(flag(step, "prediction_equal"), step)
        n += uint(step, "added_nodes")
        e += uint(step, "added_edges")
        bounds.append(f"{n}:{e}")
        previous = uint(step, "value")
    check(previous == 3 * columns, steps)
    for index, step in enumerate(steps):
        actual = oracle(exporter, "score", family, columns,
                        (1 << (index + 1)) - 1, len(recipes), *bounds)
        check(uint(actual, "value") == uint(step, "value"), (step, actual))
    # The final independently enumerated prefix is the full-mask edit subset.
    full_set_value = uint(actual, "value")
    for query in of(rows, "regional_query"):
        if flag(query, "exact"):
            check(flag(query, "complete") and flag(query, "profile_equal")
                  and uint(query, "lower") == uint(query, "upper"), query)
            matches = [step for step in of(rows, "replay_step")
                       if uint(step, "branch") == uint(query, "branch")
                       and uint(step, "macro") == uint(query, "macro")]
            for step in matches:
                if step.get("complete") and step.get("prediction_available"):
                    check(uint(step, "value") == min(uint(step, "current_before"),
                                                      uint(query, "upper")), (query, step))
    values = {}
    subset_rows = of(rows, "subset")
    masks = [uint(row, "mask") for row in subset_rows]
    policy = one(rows, "endpoint_policy")
    declared = min(1 << min(uint(policy, "subset_bits"), len(recipes)),
                   uint(policy, "max_subsets"))
    check(len(set(masks)) == len(masks) and masks == sorted(masks)
          and all(mask < declared for mask in masks), masks)
    if not flag(summary, "capped"):
        check(masks == list(range(declared)), ("missing declared subset", masks, declared))
    for row in subset_rows:
        mask = uint(row, "mask")
        check(mask < (1 << len(recipes)), row)
        closed = all(not(mask & (1 << i)) or uint(recipe, "dependencies") & ~mask == 0
                     for i, recipe in enumerate(recipes))
        check(flag(row, "closed") == closed, row)
        if not closed:
            check(not flag(row, "feasible"), row)
        if all(flag(row, key) for key in ("closed", "feasible", "complete", "value_exact", "fixed_meaning")):
            actual = oracle(exporter, "score", family, columns, mask, len(recipes), *bounds)
            check(uint(actual, "value") == uint(row, "value"), (row, actual))
            values[mask] = uint(actual, "value")
    check(0 in values and values[0] == 4 * columns, values)
    nonzero_interactions = 0
    for row in of(rows, "interaction"):
        if not flag(row, "available"):
            continue
        first, second, base = uint(row, "first"), uint(row, "second"), uint(row, "prerequisites")
        check(first < second < len(recipes) and not (base & ((1 << first) | (1 << second))), row)
        masks = (base, base | (1 << first), base | (1 << second), base | (1 << first) | (1 << second))
        check(all(mask in values for mask in masks), (row, values))
        interaction = values[masks[1]] + values[masks[2]] - values[masks[3]] - values[masks[0]]
        low = uint(row, "lower_magnitude") * (-1 if flag(row, "lower_negative") else 1)
        high = uint(row, "upper_magnitude") * (-1 if flag(row, "upper_negative") else 1)
        check(low <= interaction <= high, (row, interaction))
        if flag(row, "exact"):
            check(low == high == interaction, (row, interaction))
            nonzero_interactions += interaction != 0
    check(nonzero_interactions > 0, "finite independent edits need a nonvacuous exact interaction")
    for row in of(rows, "order"):
        if all(flag(row, key) for key in ("feasible", "complete", "value_exact")):
            check(3 * columns <= uint(row, "value") <= 4 * columns, row)
            if flag(row, "fixed_meaning") and uint(row, "recipes") == len(recipes):
                check(uint(row, "value") == full_set_value, (row, full_set_value))
    reference = one(rows, "reference_union")
    check(flag(reference, "complete") and flag(reference, "source_preserved")
          and flag(reference, "target_member") and flag(reference, "value_exact"), reference)
    reference_value = oracle(exporter, "reference", start, target,
                             saved(rows, ".reference.pb"), columns)
    check(uint(reference_value, "value") == uint(reference, "score"), (reference, reference_value))
    check(all(flag(reference_value, key) for key in
              ("start_member", "target_member", "observations_preserved")), reference_value)


def main():
    global LOG_ROOT
    check(len(sys.argv) == 3, "caller_smoke.py CALLER EXPORTER")
    caller, exporter = map(pathlib.Path, sys.argv[1:])
    root = pathlib.Path(tempfile.mkdtemp(prefix="grammar-endpoint-original-"))
    LOG_ROOT = root
    print(root, flush=True)
    common = ["--max-macros", "4", "--subset-bits", "4", "--max-subsets", "16",
              "--min-leaves", "4", "--max-leaves", "4", "--max-candidates", "256"]

    def invoke(name, directory, target="TARGET", extra=(), source=True,
               start="START", source_name="SOURCE"):
        report, prefix = root / (name + ".jsonl"), root / name
        options = dict(zip(common[::2], common[1::2]))
        check(len(extra) % 2 == 0, extra)
        options.update(zip(extra[::2], extra[1::2]))
        argv = [caller, directory / (start + ".pb"), directory / (target + ".pb"), report,
                "--output-prefix", prefix,
                *(value for pair in options.items() for value in pair)]
        if source:
            argv += ["--source", directory / (source_name + ".pb")]
        run(argv)
        return decode(report.read_text())

    for name, columns, aliases in (("ordinary", 1, 0), ("weighted", 3, 0), ("aliases", 1, 1)):
        directory = root / (name + "-input")
        exported = oracle(exporter, directory, columns, aliases)
        check(uint(exported, "start_value") == 4 * columns
              and uint(exported, "target_value") == 3 * columns, exported)
        target = "TARGET_REORDERED" if aliases else "TARGET"
        if aliases:
            rows = invoke(name, directory, target,
                          extra=["--mode", "structure", "--reference", "off"])
            summary = inspect_report(rows, "structure", columns)
            check(summary.get("stop") == "numeric_sdk_unsupported"
                  and flag(summary, "complete") and not flag(summary, "capped")
                  and flag(summary, "source_start_member")
                  and not flag(summary, "target_member")
                  and uint(summary, "recipes") == 0, summary)
            difference = one(rows, "topology_diff")
            check(flag(difference, "complete") and flag(difference, "root_partition_equal")
                  and flag(difference, "hard_polytomies_present")
                  and uint(difference, "common_clades") > 0
                  and uint(difference, "target_only_clades") > 0
                  and uint(difference, "missing_target_partitions") > 0, difference)
            for phase, member in (("source_start", True), ("source_target", False)):
                matches = [row for row in of(rows, "membership") if row.get("phase") == phase]
                check(len(matches) == 1, (phase, matches))
                row = matches[0]
                check(flag(row, "complete") and flag(row, "member") is member
                      and flag(row, "genotypes_ignored")
                      and uint(row, "source_nodes") == 17, row)
                if member:
                    check(uint(row, "selected_edges") == 16, row)
            numeric = invoke("alias-numeric-unsupported", directory, target)
            summary = inspect_report(numeric, "replay", columns)
            check(summary.get("stop") == "numeric_sdk_unsupported" and not flag(summary, "value_exact"), summary)
            check("sdk" in json.dumps(numeric).lower(), "numeric SDK refusal has no explicit reason")
            for comparison in (rows, numeric):
                check(not any(of(comparison, kind) for kind in
                              ("recipe", "replay_step", "regional_query")), comparison)
                check(not any(row.get("path", "").endswith(".context.pb")
                              for row in of(comparison, "saved")), "unsupported lowering invented a context")
            refused = invoke("incompatible-group", directory, "TARGET_BAD_GROUP",
                             extra=["--mode", "structure", "--reference", "off"])
            summary = one(refused, "endpoint_summary")
            check(summary.get("stop") == "unsupported" and not flag(summary, "target_member"), summary)
            check(flag(one(refused, "retirement"), "all_owned_roles_retired"), refused)
            check("group" in json.dumps(refused).lower(), "group refusal has no explicit reason")
            continue
        rows = invoke(name, directory, target,
                      ["--expected-start", str(4 * columns), "--expected-target", str(3 * columns)])
        inspect_report(rows, "replay", columns)
        replay_math(rows, exporter, directory / "SOURCE.pb", directory / "START.pb",
                    directory / (target + ".pb"), columns)
        if name == "ordinary":
            existing = root / "ordinary.jsonl"
            before = existing.read_bytes()
            run([caller, directory / "START.pb", directory / "TARGET.pb", existing],
                expected=(1, 2))
            check(existing.read_bytes() == before,
                  "existing report was overwritten or failed unsafely")
            identity = invoke("identity", directory, "START", source=False)
            summary = inspect_report(identity, "replay", columns, target_factor=4)
            check(flag(summary, "complete") and flag(summary, "target_member")
                  and flag(summary, "value_exact") and uint(summary, "recipes") == 0
                  and uint(summary, "final_value") == 4, summary)
            root_only = invoke("root-only", directory, "TARGET_ROOT_ONLY",
                               extra=["--mode", "structure", "--reference", "off"])
            summary = inspect_report(root_only, "structure", columns, target_factor=4)
            check(uint(summary, "recipes") == 0 and not flag(summary, "target_member")
                  and any(row.get("status") == "root_interface" for row in of(root_only, "coverage")), root_only)
            nonbinary = invoke("nonbinary", directory, start="START_NONBINARY",
                               source_name="SOURCE_NONBINARY", extra=["--mode", "structure", "--reference", "off"])
            inspect_report(nonbinary, "structure", columns, start_factor=5)
            check(any(row.get("status") == "nonbinary" for row in of(nonbinary, "coverage")), nonbinary)
            structure = invoke("structure", directory, extra=["--mode", "structure", "--reference", "off"])
            inspect_report(structure, "structure", columns)
            check(not of(structure, "reference_union"), structure)
            capped = invoke("work-cap", directory, extra=["--work", "1"])
            summary = inspect_report(capped, "replay", columns, 1)
            check(flag(summary, "capped") and not flag(summary, "complete"), summary)
            limited = invoke("candidate-prefix", directory,
                             extra=["--max-macros", "1", "--max-candidates", "1",
                                    "--max-subsets", "2", "--subset-bits", "1", "--orders", "1"])
            inspect_report(limited, "replay", columns)
            for option, value in (("--work", "0"), ("--call-work", str(MAX)),
                                  ("--seconds", "nan"), ("--seconds", "0"),
                                  ("--max-cuts", "5"), ("--max-macros", "17"),
                                  ("--subset-bits", "7"), ("--orders", "3"),
                                  ("--work", str(MAX + 1)), ("--mode", "unknown")):
                invalid = root / ("invalid-" + option[2:] + "-" + value + ".jsonl")
                run([caller, directory / "START.pb", directory / "TARGET.pb", invalid,
                     option, value], expected=2)
                check(not invalid.exists(), invalid)
            run([caller, directory / "START.pb", directory / "TARGET_BAD_REFERENCE.pb",
                 root / "bad-ref.jsonl"], expected=(1, 2))
    print("endpoint_original: PASS (finite raw-column, fixed-subset, membership and boundary controls)")


if __name__ == "__main__":
    main()
