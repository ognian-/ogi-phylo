#!/usr/bin/env python3
"""Run pinned d5/d9 score-only proof controls and optional full Startmat."""

import argparse
from collections import defaultdict
import json
from pathlib import Path
import runpy

from repl import (check_bracket, check_identity, check_no_publication, invoke, pin, pinned,
                  proof_plan, quote, receipt, replay_literal_pin, replay_source_choice, require)


def load_json(path):
    return json.loads(path.read_bytes())


def d9_plan(path, blocks, backbone, *, force):
    rows = ["# d9 original columns. Scores and required splits are independently recomputed."]
    for block in blocks["proof"]["joint_blocks"]:
        columns = block["original_columns"]
        rows.append(" ".join(map(str, ("block", len(columns), *columns))))
    if force:
        for round_number, data in enumerate(backbone["forcing_rounds"], 1):
            for split in data["required_splits"]:
                rows.append(f"split {round_number} {split['representative_original_column']}")
    return proof_plan(path, rows)


def check_d9_rows(rows, blocks, backbone, *, force):
    block_rows = [row for row in rows["topology_certify_block"] if row["domain"] == "full"]
    expected_blocks = blocks["proof"]["joint_blocks"]
    require(len(block_rows) == len(expected_blocks), block_rows)
    covered = set()
    for actual, expected in zip(block_rows, expected_blocks):
        columns = [actual[f"site{index}"] for index in range(1, actual["count"] + 1)]
        require(columns == expected["original_columns"] and covered.isdisjoint(columns), actual)
        require(actual["distinct"] == expected["distinct_joint_states"], actual)
        require(actual["floor"] == expected["distinct_joint_states"] - 1, actual)
        covered.update(columns)
    (mixed,) = [row for row in rows["topology_certify_mixed"] if row["domain"] == "full"]
    require(mixed["initial_lower"] == blocks["proof"]["TOTAL_lower_bound"] == 1767, mixed)
    if not force:
        require(not rows["topology_certify_split"], "block-only replay published conditional splits")
        return
    expected_splits = [(round_number, row) for round_number, data in enumerate(backbone["forcing_rounds"], 1)
                       for row in data["required_splits"]]
    actual_splits = [row for row in rows["topology_certify_split"] if row["domain"] == "full"]
    require(len(actual_splits) == len(expected_splits) == 12, actual_splits)
    for actual, (round_number, expected) in zip(actual_splits, expected_splits):
        require(actual["site"] == expected["representative_original_column"], actual)
        require(actual["round"] == round_number and actual["target"] == 1769, actual)
        require(actual["weight"] == expected["residual_group_weight"], actual)
        require(actual["omission_floor"] > 1769, actual)
    require(mixed["conditional_lower"] == backbone["final"]["conditional_TOTAL_lower_bound"] == 1770, mixed)
    rounds = [row for row in rows["topology_certify_round"] if row["domain"] == "full"]
    expected = [data["before"] for data in backbone["forcing_rounds"]] + [backbone["final"]]
    require(len(rounds) == len(expected), rounds)
    for ordinal, (actual, stage) in enumerate(zip(rounds, expected)):
        require(actual["round"] == ordinal, actual)
        require(actual["residual_floor"] == stage["residual_originals_backbone_floor"], actual)
        require(actual["block_floor"] == stage["joint_blocks_floor"], actual)
        require(actual["cover_floor"] == stage["residual_unpaid_conflict_cover"], actual)
        require(actual["conditional_floor"] == stage["conditional_TOTAL_lower_bound"], actual)


def small_archive(executable, results, evidence, archive, identity):
    d1_to_d10 = results / "d1-d10-adaptive-comparison.3GiH1X2E"
    original = load_json(archive / "TOPOLOGY-LOWER-BOUNDS.json")
    case = next(row for row in original["cases"] if row["dataset"] == "d5")
    founder = pinned(case["founder"])
    source = pinned(load_json(d1_to_d10 / "adaptive/d5/FINAL.json")["final_source"])
    verification = load_json(d1_to_d10 / "mat/d5/wide/verify/VERIFICATION.json")
    require(verification["status"] == "PASS" and verification["TOTAL"] == 392, verification)
    witness = pinned(verification["native"])
    reference = identity["read_payload"](pinned(case["reference"]))
    literal = identity["native_bytes"](identity["read_payload"](founder), reference)
    observations = identity["leaf_rows"](literal.children, literal.names, literal.changes, literal.root, reference)
    reference_id = next((value for tag, wire, value in identity["fields"](identity["read_payload"](source))
                         if tag == 3 and wire == 2), b"")
    work, memory = 2_000_000_000, 256 << 20
    records = {}
    for label, args, expected_kind in (("d5-dag", "S", "source"), ("d5-witness", "S,W", "witness")):
        run = invoke(executable, evidence, label, [f"load(S,{quote(source)});", f"load(W,{quote(witness)});",
                     "objects;", f"topology_certify({args},{work},{memory});", "objects;"], 0)
        result, rows = receipt(run.stdout)
        check_bracket(result, work, memory)
        check_no_publication(run.stdout)
        check_identity(result, observations, reference, reference_id)
        require(result["incumbent"] == expected_kind, result)
        require(result["globally_optimal"] and result["lower_bound"] == result["upper_bound"] == 392, result)
        require(result["actual_ua"] == 0, result)
        if expected_kind == "source":
            replay_source_choice(source, result, rows["topology_certify_choice"], observations, reference)
        else:
            replay_literal_pin(witness, result, observations, reference)
        records[label] = {"source": pin(source), "witness": pin(witness), "receipt": result}
        print(f"{label}: certified global TOTAL 392", flush=True)

    backbone = load_json(archive / "D9-BACKBONE-BOUND.json")
    blocks = load_json(pinned(backbone["disjoint_block_certificate"]))
    source = pinned(backbone["founder"])
    witness_verification = load_json(pinned(backbone["matOptimize_verification"]))
    require(witness_verification["status"] == "PASS" and witness_verification["TOTAL"] == 1770,
            witness_verification)
    witness = pinned(witness_verification["native"])
    for label, force, expected in (("d9-blocks", False, 1767), ("d9-backbone", True, 1770)):
        plan = d9_plan(evidence / f"{label}.plan", blocks, backbone, force=force)
        run = invoke(executable, evidence, label,
                     [f"load(S,{quote(source)});", f"load(W,{quote(witness)});", "objects;",
                      f"topology_certify(S,W,{work},{memory},{quote(plan)});", "objects;"], 0, timeout=300)
        result, rows = receipt(run.stdout)
        check_bracket(result, work, memory)
        check_no_publication(run.stdout)
        require(result["sites"] == 15584 and result["lower_bound"] == expected, result)
        require(result["upper_bound"] == 1770 and result["target"] == 1769, result)
        require(result["plan_available"] and result["plan_sha256"] == pin(plan)["sha256"], result)
        require(bool(result["globally_optimal"]) == force, result)
        check_d9_rows(rows, blocks, backbone, force=force)
        records[label] = {"source": pin(source), "witness": pin(witness), "plan": pin(plan), "receipt": result}
        print(f"{label}: [{result['lower_bound']}, {result['upper_bound']}]", flush=True)
    plan = Path(records["d9-backbone"]["plan"]["path"])
    complete_work = records["d9-backbone"]["receipt"]["work"]
    for fraction in (45, 50, 55, 60, 35, 40, 65, 75):
        cap = complete_work * fraction // 100
        label = f"d9-capped-{fraction}"
        run = invoke(executable, evidence, label, [f"load(S,{quote(source)});", f"load(W,{quote(witness)});",
                     f"topology_certify(S,W,{cap},{memory},{quote(plan)});"], 0)
        result, rows = receipt(run.stdout)
        check_bracket(result, cap, memory)
        split_attempts = [row for row in rows["topology_certify_split"] if row["domain"] == "full"]
        if result["status"] == "bounded" and split_attempts:
            require(result["upper_bound"] == 1770 and result["lower_bound"] < 1770, result)
            require(all(row["omission_floor"] > 1769 for row in split_attempts), split_attempts)
            records[label] = {"plan": pin(plan), "receipt": result, "splits": split_attempts}
            print(f"{label}: [{result['lower_bound']}, 1770] with {len(split_attempts)} forced split receipts", flush=True)
            break
    else:
        raise AssertionError("d9 caps did not exercise a live split proof")
    return records


def complement_preserving_observations(observations, count):
    """Remove active coordinates in order, preserving all distinct sequences."""
    rows = sorted(set(observations.values()) | {()})
    groups = defaultdict(list)
    for index, row in enumerate(rows):
        for site, _ in row:
            groups[site].append(index)
    remaining = set(rows)
    chosen = []
    for site, indices in sorted(groups.items()):
        shortened = [tuple(entry for entry in rows[index] if entry[0] != site) for index in indices]
        if len(set(shortened)) != len(indices) or any(row in remaining for row in shortened):
            continue
        for index, short in zip(indices, shortened):
            remaining.remove(rows[index])
            remaining.add(short)
            rows[index] = short
        chosen.append(site)
        if len(chosen) == count:
            break
    require(len(chosen) == count and len(remaining) == len(rows), (len(chosen), len(remaining)))
    return chosen


def too_close(left, right, needed):
    i = j = different = 0
    while i < len(left) and j < len(right) and different < needed:
        a, b = left[i], right[j]
        if a[0] == b[0]:
            different += a != b
            i += 1
            j += 1
        elif a[0] < b[0]:
            different += 1
            i += 1
        else:
            different += 1
            j += 1
    return different + len(left) - i + len(right) - j < needed


def replay_packing(observations, choices, expected, *, excluded=()):
    skip = set(excluded)
    rows = [tuple(pair for pair in observations[name] if pair[0] not in skip) for name in sorted(observations)]
    rows.append(())
    selected = [rows[row["rank"]] for row in choices]
    require(len(selected) == expected["packed"] and len(selected) == len(set(selected)), expected)
    distinct = set(rows)
    require(len(distinct) == expected["genomes"], expected)
    floor = len(distinct) + len(selected) - 1
    if expected["components_complete"] and expected["components"] > 1:
        floor = max(floor, len(distinct))
    require(not expected["steiner_complete"] and expected["lower"] == floor, expected)
    for universe, needed in ((distinct, 2), (set(selected), 3)):
        # A pair differing on fewer sites than the number of disjoint
        # coordinate projections shares at least one complete projection.
        for residue in range(needed):
            buckets = defaultdict(list)

            def projected(row):
                return tuple(entry for entry in row if entry[0] % needed == residue)

            for row in universe:
                buckets[projected(row)].append(row)
            for row in selected:
                for other in buckets[projected(row)]:
                    require(other == row or not too_close(row, other, needed), (needed, row, other))


def startmat(executable, results, evidence, archive, identity, work, memory, millis):
    historical = results / "startmat-hamming-one.js9vnYuf"
    hybrid = historical / "historical-best-graft-source-union"
    source = pinned(load_json(hybrid / "FINAL.json")["source"])
    verified = load_json(historical / "historical-best-graft-source-union-audit.json")
    require(verified["status"] == "checked" and verified["TOTAL"] == 59420 and verified["actual_UA"] == 1, verified)
    witness = pinned(verified["native"])
    start = next(row for row in load_json(archive / "DATASET-PINS.json")["rows"] if row["case"] == "startmat")
    founder = pinned(start["founder"])
    reference_path = Path(start["dataset"]["path"]).with_name("refseq.txt.gz")
    require(pin(reference_path)["sha256"] == "7967bb554ba007ae65589f1f16a8f59dbd154c8b15b8439ef96576ae76a00073",
            "pinned Startmat reference changed")
    reference = identity["read_payload"](reference_path).strip()
    literal = identity["native_bytes"](identity["read_payload"](founder), reference)
    observations = identity["leaf_rows"](literal.children, literal.names, literal.changes, literal.root, reference)
    dropped = complement_preserving_observations(observations, 6108)
    plan = proof_plan(evidence / "startmat-6108-complement.plan",
                      ["# Ascending greedy removal, retaining every observed sequence including fixed UA.",
                       *("complement " + " ".join(map(str, dropped[index:index + 32]))
                         for index in range(0, len(dropped), 32))])
    records = {}
    verified_full = False
    for label, args, tail in (("startmat-dag", "S", ""), ("startmat-direct", "S,W", ""),
                              ("startmat-mixed", "S,W", "," + quote(plan))):
        run = invoke(executable, evidence, label, [f"load(S,{quote(source)});", f"load(W,{quote(witness)});",
                    "objects;", f"topology_certify({args},{work},{memory},{millis}{tail});", "objects;"], 0,
                     timeout=max(300, millis // 1000 + 60))
        result, rows = receipt(run.stdout)
        check_bracket(result, work, memory)
        check_no_publication(run.stdout)
        check_identity(result, observations, reference, b"")
        require(result["sites"] == 29903 and result["leaves"] == 33039, result)
        require(result["upper_bound"] == 59420 and result["actual_ua"] == 1, result)
        connector = {row["domain"]: row for row in rows["topology_certify_connector"]}
        full = connector["full"]
        require(full["genomes"] == 33040 and full["components"] == 15517 and full["forest_edges"] == 17523, full)
        require(full["isolates"] == 12772 and full["packed"] >= 11503 and full["lower"] >= 44542, full)
        require(result["lower_bound"] >= 44542, result)
        if not verified_full:
            replay_packing(observations, [row for row in rows["topology_certify_packing"] if row["domain"] == "full"], full)
            verified_full = True
        if label == "startmat-mixed":
            listed = [row["site"] for row in rows["topology_certify_site"] if row["domain"] == "complement"]
            require(listed == dropped, "mixed proof differs from pinned complement")
            require(connector["retained"]["genomes"] == 33040, connector)
            chosen = [row for row in rows["topology_certify_packing"] if row["domain"] == "retained"]
            replay_packing(observations, chosen, connector["retained"], excluded=dropped)
            (complement,) = [row for row in rows["topology_certify_mixed"] if row["domain"] == "complement"]
            require(result["partition_lower"] == connector["retained"]["lower"] + complement["lower"], result)
        records[label] = {"source": pin(source), "witness": pin(witness), "plan": pin(plan) if tail else None,
                          "receipt": result, "stdout": pin(evidence / f"{label}.stdout")}
        print(f"{label}: [{result['lower_bound']}, {result['upper_bound']}] {result['stop']}", flush=True)
    return records


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("larch3", type=Path)
    parser.add_argument("--results-root", type=Path, default=Path(__file__).resolve().parents[2].parent / "ogi-phylo-results")
    parser.add_argument("--evidence-dir", type=Path, required=True)
    parser.add_argument("--startmat", action="store_true", help="also run the three full-size Startmat controls")
    parser.add_argument("--startmat-work", type=int, default=240_000_000_000)
    parser.add_argument("--startmat-bytes", type=int, default=4 << 30)
    parser.add_argument("--startmat-millis", type=int, default=180_000)
    args = parser.parse_args()
    executable = args.larch3.resolve(strict=True)
    evidence = args.evidence_dir.resolve()
    evidence.mkdir(parents=True, exist_ok=True)
    archive = args.results_root / "same-tree-drift-qualification.lvUGGl18"
    original = load_json(archive / "TOPOLOGY-LOWER-BOUNDS.json")
    identity = runpy.run_path(str(pinned(original["identity_parser"])))
    records = small_archive(executable, args.results_root, evidence, archive, identity)
    if args.startmat:
        records.update(startmat(executable, args.results_root, evidence, archive, identity,
                                args.startmat_work, args.startmat_bytes, args.startmat_millis))
    (evidence / "ARCHIVED-REPLAY.json").write_text(json.dumps({"binary": pin(executable), "runs": records}, indent=2) + "\n")
    print("pinned score-only topology certification controls passed")


if __name__ == "__main__":
    main()
