#!/usr/bin/env python3
"""Exercise the topology-independent REPL proof and replay its certificates."""

import argparse
import hashlib
import json
from pathlib import Path
import runpy
import subprocess
import tempfile


REPO = Path(__file__).resolve().parents[2]
WORK = 10_000_000
MEMORY = 64 << 20
SINGLETONS = (1, 2, 4, 8)
COVER_TOTALS = {"d2": 415, "d8": 2122, "d9": 1755, "d10": 485}
FIXTURE_REFERENCE_ID = "topology-bound-fixture"


def require(condition, message):
    if not condition:
        raise AssertionError(message)


def pin(path):
    path = Path(path).resolve(strict=True)
    digest = hashlib.sha256()
    with path.open("rb") as stream:
        for chunk in iter(lambda: stream.read(1 << 20), b""):
            digest.update(chunk)
    return {"path": str(path), "bytes": path.stat().st_size, "sha256": digest.hexdigest()}


def pinned(artifact):
    require(pin(artifact["path"]) == artifact, f"archived input has changed {artifact['path']}")
    return Path(artifact["path"])


def fields(parts):
    result = {}
    for token in parts:
        key, value = token.split("=", 1)
        require(key not in result, f"duplicate proof field {key}")
        result[key] = int(value) if value.isascii() and value.isdecimal() else value
    return result


def receipt(output, source):
    tags = {"topology_bound": [], "topology_bound_pair": [], "topology_bound_group": []}
    for line in output.splitlines():
        parts = line.split()
        if len(parts) >= 2 and parts[0] in tags and parts[1] == source:
            tags[parts[0]].append(fields(parts[2:]))
    require(len(tags["topology_bound"]) == 1, f"expected one receipt for {source}\n{output}")
    return tags["topology_bound"][0], tags["topology_bound_pair"], tags["topology_bound_group"]


def quote(path):
    return json.dumps(str(path))


def invoke(executable, directory, label, commands, expect, *, timeout=60):
    script = directory / f"{label}.l3"
    script.write_text("\n".join(commands) + "\n")
    run = subprocess.run([executable, "--workers", "1", "--script-mode", "submission",
                          "--script", script], cwd=directory, text=True, capture_output=True,
                         timeout=timeout, check=False)
    (directory / f"{label}.stdout").write_text(run.stdout)
    (directory / f"{label}.stderr").write_text(run.stderr)
    require(run.returncode == expect,
            f"{label} returned {run.returncode}, expected {expect}\n{run.stdout}\n{run.stderr}")
    return run


def encode_source(path, reference, variants, *, reference_name=FIXTURE_REFERENCE_ID):
    wire = runpy.run_path(str(REPO / "tools" / "generate_workloads.py"))
    varint, integer, message, text = (wire[key] for key in ("varint", "integer", "message", "text"))
    node_keys = {None: 0}
    edge_records = []

    def put(tree, parent, parent_states, clade, states, variant):
        key = tree if isinstance(tree, str) else (variant, tree)
        node = node_keys.setdefault(key, len(node_keys))
        row = states[tree]
        edge = (integer(1, len(edge_records)) + integer(2, parent) + integer(3, clade)
                + integer(4, node))
        for coordinate, (old, new) in enumerate(zip(parent_states, row), start=1):
            if old != new:
                mutation = (integer(1, coordinate) + integer(2, old) + message(3, varint(new))
                            + text(5, "chromosome_1"))
                edge += message(5, mutation)
        edge_records.append(message(1, edge))
        if isinstance(tree, tuple):
            for index, child in enumerate(tree):
                put(child, node, row, index, states, variant)

    ref_states = [b"ACGT".index(symbol) for symbol in reference]
    for variant, (root, states) in enumerate(variants):
        put(root, 0, ref_states, 0, states, variant)
    nodes = []
    for key, node in node_keys.items():
        extra = text(2, key) if isinstance(key, str) else b""
        nodes.append(message(2, integer(1, node) + extra))
    path.write_bytes(b"".join([*edge_records, *nodes, text(3, reference_name), message(4, reference)]))


def assign_tree(tree, leaves, reference):
    """Independent tiny Sankoff and traceback, preferring the parent in ties."""
    states = {}
    total = ua = 0
    for index, reference_symbol in enumerate(reference):
        ref_state = b"ACGT".index(reference_symbol)
        rows = {}

        def inside(node):
            if isinstance(node, str):
                allowed = b"ACGT".index(leaves[node][index])
                costs = [0 if state == allowed else 1000 for state in range(4)]
            else:
                children = [inside(child) for child in node]
                costs = [sum(min(child_row[other] + (other != state) for other in range(4))
                             for child_row in children) for state in range(4)]
            rows[node] = costs
            return costs

        def trace(node, parent):
            state = min(range(4), key=lambda x: (rows[node][x] + (x != parent), x != parent, x))
            states.setdefault(node, []).append(state)
            if isinstance(node, tuple):
                for child in node:
                    trace(child, state)

        costs = inside(tree)
        trace(tree, ref_state)
        root_state = states[tree][-1]
        total += costs[root_state] + (root_state != ref_state)
        ua += root_state != ref_state
    return states, total, ua


def sparse_rows(reference, columns):
    return {name.encode("ascii"): tuple((site, 1 << b"ACGT".index(symbol))
                                        for site, symbol in enumerate(row, start=1)
                                        if symbol != reference[site - 1])
            for name, row in columns.items()}


def original_partitions(rows, reference):
    """Obligatory groups expressed as bit sets, including the fixed reference tip."""
    full = (1 << (len(rows) + 1)) - 1
    deviant = {}
    for leaf, row in enumerate(rows.values()):
        for site, mask in row:
            record = deviant.setdefault(site, {})
            record[mask] = record.get(mask, 0) | (1 << leaf)
    groups = {}
    for site, record in deviant.items():
        default = SINGLETONS[b"ACGT".index(reference[site - 1])]
        require(default not in record, "independent sparse basis contains a reference write")
        record[default] = full ^ sum(record.values())
        partition = tuple(sorted(record.get(mask, 0) for mask in SINGLETONS if record.get(mask, 0)))
        if len(partition) > 1:
            groups[site] = partition
    return groups


def observed_cycle(left, right):
    """Independently replay by repeatedly removing degree-zero and degree-one vertices."""
    size = len(left)
    neighbors = [set() for _ in range(size + len(right))]
    for i, first in enumerate(left):
        for j, second in enumerate(right, start=size):
            if first & second:
                neighbors[i].add(j)
                neighbors[j].add(i)
    queue = [vertex for vertex, row in enumerate(neighbors) if len(row) == 1]
    while queue:
        vertex = queue.pop()
        if len(neighbors[vertex]) == 1:
            other = neighbors[vertex].pop()
            neighbors[other].remove(vertex)
            if len(neighbors[other]) == 1:
                queue.append(other)
    return any(neighbors)


def reference_and_observations_pin(rows, reference, reference_id):
    def integer(value):
        return value.to_bytes(8, "little")

    def sized(value):
        return integer(len(value)) + value

    reference_digest = hashlib.sha256(b"larch3-topology-bound:v1\0" + sized(reference_id) + sized(reference))
    observations_digest = reference_digest.copy()
    observations_digest.update(integer(len(rows)))
    for name in sorted(rows):
        row = rows[name]
        observations_digest.update(sized(name) + integer(len(row)))
        for site, mask in row:
            observations_digest.update(integer(site) + bytes([SINGLETONS.index(mask)]))
    return reference_digest.hexdigest(), observations_digest.hexdigest()


def replay(items, rows, reference, reference_id=FIXTURE_REFERENCE_ID.encode("ascii")):
    report, pairs, groups = items
    require(report["accepted"] == 1 and report["scope"] == "all_topologies", report)
    require(report["scoring"] == "unit_free_internal_fixed_reference_ua", report)
    require(report["proof_version"] == report["site_coordinate_base"] == 1, report)
    require(report["leaves"] == len(rows) and report["sites"] == len(reference), report)
    require(report["work"] <= report["work_limit"] and report["peak_bytes"] <= report["bytes_limit"], report)
    require(report["identity_available"] == 1, report)
    ref_sha, observations_sha = reference_and_observations_pin(rows, reference, reference_id)
    require((report["reference_sha256"], report["observations_sha256"]) == (ref_sha, observations_sha), report)
    partitions = original_partitions(rows, reference)
    base = sum(len(partition) - 1 for partition in partitions.values())
    require(report["active_sites"] == len(partitions) and report["distinct_floor"] == base, report)
    used = set()
    for ordinal, row in enumerate(pairs):
        require(row["ordinal"] == ordinal, row)
        a, b = row["first_site"], row["second_site"]
        require(a in partitions and b in partitions and a != b and used.isdisjoint((a, b)), row)
        require(observed_cycle(partitions[a], partitions[b]), f"coordinates {a}, {b} have no cycle")
        used.update((a, b))
    require(report["pair_count"] == report["proof_pair_rows"] == len(pairs), report)
    require(report["proof_group_rows"] == len(groups), report)
    if report["grouping_complete"] and groups:
        weights = {}
        for ordinal, row in enumerate(groups):
            require(row["ordinal"] == ordinal, row)
            key = partitions[row["representative_site"]]
            require(key not in weights and row["weight"] > 0, row)
            weights[key] = row["weight"]
        actual = {key: 0 for key in partitions.values()}
        for key in partitions.values():
            actual[key] += 1
        require(weights == actual, "group receipt does not replay on the original columns")
        require(report["partition_count"] == len(weights), report)
    require(report["lower_available"] == 1, report)
    require(report["lower_bound"] == base + max(len(pairs), report["cover_floor"]), report)
    if report["upper_available"]:
        require(report["gap_available"] == 1 and report["gap"] == report["upper_bound"] - report["lower_bound"],
                report)
        require(report["globally_optimal"] == (report["gap"] == 0), report)
    return report


def synthetic(executable, directory):
    reference = b"AGCTAGCAGAA"
    leaves = {"alpha": b"CTGAAGCAGCA", "beta": b"AGCTCTGAGCA",
              "gamma": b"AGCTAGCCTCA", "delta": b"CTGACTGCTCA"}
    start = (("alpha", "beta"), ("gamma", "delta"))
    finish = (("alpha", "delta"), ("beta", "gamma"))
    start_states, start_total, _ = assign_tree(start, leaves, reference)
    finish_states, finish_total, finish_ua = assign_tree(finish, leaves, reference)
    require((start_total, finish_total, finish_ua) == (17, 15, 1), "synthetic Sankoff control drift")
    source, witness, union = (directory / f"{name}.pb" for name in ("from", "candidate", "combined"))
    encode_source(source, reference, [(start, start_states)])
    encode_source(witness, reference, [(finish, finish_states)])
    encode_source(union, reference, [(start, start_states), (finish, finish_states)])
    setup = [f"load(S,{quote(source)});", f"load(W,{quote(witness)});", f"load(G,{quote(union)});"]
    commands = [*setup, f"topology_bound(S,{WORK},{MEMORY});", f"topology_bound(W,{WORK},{MEMORY});",
                f"topology_bound(G,{WORK},{MEMORY});"]
    run = invoke(executable, directory, "same-observations", commands, 0)
    observed = sparse_rows(reference, leaves)
    counts = []
    for name in ("S", "W", "G"):
        result = replay(receipt(run.stdout, name), observed, reference)
        require(result["lower_bound"] == 15 and result["cover_complete"] == 1, result)
        require(result["globally_optimal"] == result["upper_available"] == 0, result)
        counts.append(tuple(result[key] for key in ("distinct_floor", "pair_count", "cover_floor",
                                                    "observations_sha256", "reference_sha256")))
    require(counts[0] == counts[1] == counts[2], "topology or route changed the observation identity and bound")

    # Find the adjacent budgets on either side of the typed census. The last
    # floor-phase receipt still carries the already sealed workspace census.
    cap_low, cap_high = 1, receipt(run.stdout, "S")[0]["work"]
    while cap_high - cap_low > 1:
        cap = (cap_low + cap_high) // 2
        run = invoke(executable, directory, f"census-work-{cap}",
                     [setup[0], f"topology_bound(S,{cap},{MEMORY});"], 0)
        capped = receipt(run.stdout, "S")[0]
        if capped["phase"] in ("intake", "floor"):
            cap_low = cap
        else:
            cap_high = cap
    for cap, phase in ((cap_low, "floor"), (cap_high, "pairs")):
        run = invoke(executable, directory, f"sealed-census-{phase}",
                     [setup[0], f"topology_bound(S,{cap},{MEMORY});"], 0)
        result = replay(receipt(run.stdout, "S"), observed, reference)
        require(result["phase"] == phase and result["stop"] == "work_limit", result)
        require(result["lower_bound"] == result["distinct_floor"] == 10, result)

    run = invoke(executable, directory, "external-witness",
                 [*setup[:2], f"topology_bound(S,W,{WORK},{MEMORY});"], 0)
    result = replay(receipt(run.stdout, "S"), observed, reference)
    require(result["globally_optimal"] == 1 and result["upper_bound"] == finish_total, result)
    require(result["actual_ua"] == finish_ua, result)

    run = invoke(executable, directory, "open-gap",
                 [setup[0], f"topology_bound(S,S,{WORK},{MEMORY});"], 0)
    result = replay(receipt(run.stdout, "S"), observed, reference)
    require(result["upper_bound"] == start_total and result["gap"] == 2, result)

    changed_reference = b"C" + reference[1:]
    changed_leaves = dict(leaves, alpha=b"A" + leaves["alpha"][1:])
    changed_names = dict(leaves)
    changed_names["alphaNew"] = changed_names.pop("alpha")
    renamed = (("alphaNew", "delta"), ("beta", "gamma"))
    for label, sequence, rows, shape in (("reference", changed_reference, leaves, finish),
                                          ("observations", reference, changed_leaves, finish),
                                          ("names", reference, changed_names, renamed)):
        altered = directory / f"changed-{label}.pb"
        states, _, _ = assign_tree(shape, rows, sequence)
        encode_source(altered, sequence, [(shape, states)])
        commands = [setup[0], f"load(X,{quote(altered)});", f"topology_bound(S,X,{WORK},{MEMORY});"]
        run = invoke(executable, directory, f"reject-{label}", commands, 1)
        result, pairs, groups = receipt(run.stdout, "S")
        require(result["accepted"] == result["upper_available"] == result["globally_optimal"] == 0, result)
        require(not pairs and not groups, "invalid witness produced proof data")

    run = invoke(executable, directory, "reject-dag-witness",
                 [setup[0], setup[2], f"topology_bound(S,G,{WORK},{MEMORY});"], 1)
    result, pairs, groups = receipt(run.stdout, "S")
    require(result["accepted"] == result["upper_available"] == result["globally_optimal"] == 0, result)
    require(not pairs and not groups, "DAG witness produced proof data")

    corrupted = directory / "inconsistent-routes.pb"
    changed, _, _ = assign_tree(finish, changed_leaves, reference)
    encode_source(corrupted, reference, [(start, start_states), (finish, changed)])
    run = invoke(executable, directory, "reject-inconsistent-routes",
                 [f"load(X,{quote(corrupted)});", f"topology_bound(X,{WORK},{MEMORY});"], 1)
    require("accepted=1" not in "\n".join(line for line in run.stdout.splitlines()
                                          if line.startswith("topology_bound ")),
            "inconsistent source supplied certified observations")

    for label, work, memory in (("work", 1, MEMORY), ("memory", WORK, 1)):
        run = invoke(executable, directory, f"resource-{label}",
                     [setup[0], f"topology_bound(S,{work},{memory});"], 0)
        result, pairs, groups = receipt(run.stdout, "S")
        require(result["accepted"] == 1 and result["stop"] == f"{label}_limit", result)
        require(result["upper_available"] == result["globally_optimal"] == 0, result)
        require(result["work"] <= work and result["peak_bytes"] <= memory, result)
        require(not pairs and not groups, "intake resource exhaustion leaked incomplete proof artifacts")


def archived(executable, directory, archive_path, witness_path, dataset_pins):
    archive = json.loads(archive_path.read_bytes())
    independent_path = pinned(archive["identity_parser"])
    independent = runpy.run_path(str(independent_path))
    witness_report = json.loads(witness_path.read_bytes())
    require(witness_report["status"] == "PASS" and witness_report["case"] == "d5", witness_report)
    require(witness_report["score"] == {"TOTAL": 392, "actual_UA": 0}, witness_report)
    witness = pinned(witness_report["native"])
    require(witness_report["sankoff"]["status"] == "PASS" and witness_report["sankoff"]["total"] == 392,
            "d5 witness lacks its independent Sankoff grade")
    work = 1_000_000_000
    evidence = {"binary": pin(executable), "archive": pin(archive_path), "d5_verified_input": pin(witness_path),
                "cases": {}}

    def reference_id(tree_path):
        ids = [value for tag, wire, value in independent["fields"](independent["read_payload"](tree_path))
               if tag == 3 and wire == 2]
        require(len(ids) <= 1, "native source has conflicting reference IDs")
        return ids[0] if ids else b""

    def observations(tree_path, reference):
        tree = independent["native_bytes"](independent["read_payload"](tree_path), reference)
        independent["native_biological_root"](tree)
        return independent["leaf_rows"](tree.children, tree.names, tree.changes, tree.root, reference)

    for case in archive["cases"]:
        label = case["dataset"]
        founder = pinned(case["founder"])
        reference = independent["read_payload"](pinned(case["reference"]))
        rows = observations(founder, reference)
        commands = [f"load(S,{quote(founder)});"]
        if label == "d5":
            require(observations(witness, reference) == rows, "d5 oracle found different named observations")
            commands += [f"load(W,{quote(witness)});", f"topology_bound(S,W,{work},{MEMORY});"]
        else:
            commands.append(f"topology_bound(S,{work},{MEMORY});")
        run = invoke(executable, directory, label, commands, 0, timeout=300)
        ref_id = reference_id(founder)
        result = replay(receipt(run.stdout, "S"), rows, reference, ref_id)
        require(result["distinct_floor"] + result["pair_count"] == case["unconditional_TOTAL_lower_bound"],
                f"{label} differs from the original-coordinate pairing archive: {result}")
        require(result["lower_bound"] <= case["archived_matOptimize_verified_TOTAL"], result)
        if label in COVER_TOTALS:
            require(result["cover_complete"] == 1 and result["lower_bound"] == COVER_TOTALS[label], result)
        if label == "d5":
            require(result["globally_optimal"] == 1 and result["upper_bound"] == 392, result)
            require(result["actual_ua"] == 0 and result["lower_bound"] == 392, result)
            if dataset_pins:
                original_pins = json.loads(dataset_pins.read_bytes())
                require(original_pins["status"] == "PASS", "original datasets lack validation")
                dag_pin, = [item["dataset"] for item in original_pins["rows"] if item["case"] == "d5"]
                dag = pinned(dag_pin)
                run_dag = invoke(executable, directory, "d5-original-dag",
                                 [f"load(S,{quote(dag)});", f"load(W,{quote(witness)});",
                                  f"topology_bound(S,W,{work},{MEMORY});"], 0)
                enriched = replay(receipt(run_dag.stdout, "S"), rows, reference, ref_id)
                require(enriched["globally_optimal"] == 1 and enriched["upper_bound"] == 392, enriched)
                evidence["d5_original_dag"] = {"source": dag_pin, "receipt": enriched,
                                               "stdout": pin(directory / "d5-original-dag.stdout")}
        evidence["cases"][label] = {"receipt": result, "source": case["founder"], "reference": case["reference"],
                                    "stdout": pin(directory / f"{label}.stdout")}
        print(f"{label} distinct={result['distinct_floor']} pairs={result['pair_count']} "
              f"cover={result['cover_floor']} lower={result['lower_bound']} stop={result['stop']}", flush=True)
    require(set(evidence["cases"]) == {f"d{index}" for index in range(1, 11)}, "archive must contain d1–d10")
    (directory / "ARCHIVED-REPLAY.json").write_text(json.dumps(evidence, indent=2) + "\n")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("larch3", type=Path)
    parser.add_argument("--archive", type=Path, help="pinned TOPOLOGY-LOWER-BOUNDS.json from the earlier audit")
    parser.add_argument("--d5-witness", type=Path, help="independent matOptimize d5 VERIFICATION.json")
    parser.add_argument("--dataset-pins", type=Path, help="optional DATASET-PINS.json for the original d5 DAG")
    parser.add_argument("--evidence-dir", type=Path, help="retain scripts, logs, and replay receipts")
    args = parser.parse_args()
    if bool(args.archive) != bool(args.d5_witness):
        parser.error("--archive and --d5-witness must be supplied together")
    if args.archive and not args.evidence_dir:
        parser.error("--evidence-dir is required for archived receipts")
    if args.dataset_pins and not args.archive:
        parser.error("--dataset-pins requires --archive")
    executable = args.larch3.resolve(strict=True)
    with tempfile.TemporaryDirectory(prefix="larch3-topology-bound-test-") as temporary:
        if args.evidence_dir:
            directory = args.evidence_dir.resolve()
            directory.mkdir(parents=True, exist_ok=True)
            synthetic_dir = directory / "synthetic"
            synthetic_dir.mkdir(exist_ok=True)
        else:
            synthetic_dir = Path(temporary)
        synthetic(executable, synthetic_dir)
        if args.archive:
            real = directory / "archived"
            real.mkdir(exist_ok=True)
            archived(executable, real, args.archive, args.d5_witness, args.dataset_pins)
    print("topology bound REPL passed")


if __name__ == "__main__":
    main()
