#!/usr/bin/env python3
"""Exercise and independently check score-only topology certificates."""

import argparse
from collections import defaultdict
from hashlib import sha256
from pathlib import Path
import re
import runpy
import subprocess
import sys
import tempfile


REPO = Path(__file__).resolve().parents[2]
bound = runpy.run_path(str(REPO / "tests/topology_bound/repl.py"))
wire = runpy.run_path(str(REPO / "tests/app368/io_cli_oracle.py"))
require = bound["require"]
pin = bound["pin"]
pinned = bound["pinned"]
quote = bound["quote"]
invoke = bound["invoke"]
assign_tree = bound["assign_tree"]
encode_source = bound["encode_source"]
sparse_rows = bound["sparse_rows"]
WORK = 10_000_000
MEMORY = 64 << 20


def receipt(output, source="S"):
    groups = defaultdict(list)
    for line in output.splitlines():
        parts = line.split()
        if len(parts) >= 2 and parts[1] == source and parts[0].startswith("topology_certify"):
            groups[parts[0]].append(bound["fields"](parts[2:]))
    main = groups.pop("topology_certify", [])
    require(len(main) == 1, f"expected one topology_certify header for {source}\n{output}")
    result, = main
    end = groups.pop("topology_certify_end", [])
    if result["status"] == "invalid":
        require(not end and not groups, "invalid command emitted proof evidence")
    else:
        require(len(end) == 1 and end[0]["work"] == result["work"], "torn certificate")
        for suffix, count in (("choice", "choice_rows"), ("pair", "pair_rows"),
                              ("group", "group_rows"), ("site", "complement_site_rows"),
                              ("stage", "stage_rows"), ("trial", "trial_rows")):
            require(len(groups["topology_certify_" + suffix]) == result[count], (result, suffix))
        after = 0
        for ordinal, stage in enumerate(groups["topology_certify_stage"]):
            require(stage["ordinal"] == ordinal, stage)
            require(after <= stage["before"] <= stage["after"] <= stage["limit"] <= result["work_limit"], stage)
            require(stage["after"] <= result["work"], stage)
            after = stage["after"]
        for split in groups["topology_certify_split"]:
            require(1 <= split["site"] <= result["sites"] and split["omission_floor"] > split["target"], split)
        for case in groups["topology_certify_case"]:
            require(case["lower"] == min(case["omission_floor"], case["presence_floor"]), case)
    return result, groups


def check_bracket(result, work, memory):
    require(result["scope"] == "all_topologies", result)
    require(result["work"] <= work and result["peak_bytes"] <= memory, result)
    if result["lower_available"] and result["upper_available"]:
        require(result["lower_bound"] <= result["upper_bound"], result)
        gap = result["upper_bound"] - result["lower_bound"]
        require(result["gap"] == gap and bool(result["globally_optimal"]) == (gap == 0), result)
    else:
        require(result["globally_optimal"] == 0, result)


def check_identity(result, observations, reference, reference_id):
    ref_sha, observations_sha = bound["reference_and_observations_pin"](observations, reference, reference_id)
    require(result["observations_sha256"] == observations_sha, result)
    require(result["reference_sha256"] == ref_sha, result)


def load_fixture(path, reference, leaves, shapes):
    variants = [(shape, assign_tree(shape, leaves, reference)[0]) for shape in shapes]
    encode_source(path, reference, variants)
    return path


def score_tree(tree, leaves, reference):
    total = ua = 0
    for pos, ref in enumerate(reference):
        def inside(node):
            if isinstance(node, str):
                allowed = b"ACGT".index(leaves[node][pos])
                return [0 if state == allowed else 1000 for state in range(4)]
            children = [inside(child) for child in node]
            return [sum(min(child[alt] + (alt != state) for alt in range(4))
                        for child in children) for state in range(4)]

        costs = inside(tree)
        free = min(costs)
        fixed = costs[b"ACGT".index(ref)]
        # Choose an inside-optimal state in a whole-TOTAL tie. Each site
        # needing a nonreference state under that tie rule pays a UA change.
        actual = int(fixed != free)
        ua += actual
        total += free + actual
    return total, ua


def binary_shapes(names):
    if len(names) == 1:
        yield names[0]
        return
    for selected in range(1, (1 << len(names)) - 1, 2):
        left = [name for index, name in enumerate(names) if selected >> index & 1]
        right = [name for index, name in enumerate(names) if not selected >> index & 1]
        for a in binary_shapes(left):
            for b in binary_shapes(right):
                yield a, b


def native_productions(path):
    names = {}
    edges = []
    actual_reference = None
    for tag, payload in wire["fields"](path.read_bytes()):
        if tag == 4:
            actual_reference = payload
        elif tag == 2:
            node = dict(wire["fields"](payload))
            names[node.get(1, 0)] = node.get(2, b"")
        elif tag == 1:
            entries = tuple(wire["fields"](payload, edge=True))
            edge = dict((field, value) for field, value in entries if field != 5)
            changes = []
            for field, value in entries:
                if field != 5:
                    continue
                mutation = dict(wire["fields"](value))
                raw = mutation[3]
                require(isinstance(raw, int) or len(raw) == 1, mutation)
                allele = raw if isinstance(raw, int) else raw[0]
                require(0 <= allele < 4, mutation)
                changes.append((mutation[1], 1 << allele))
            edges.append((edge.get(2, 0), edge.get(3, 0), edge.get(4, 0), changes))
    return names, edges, actual_reference


def replay_literal_pin(path, result, expected_rows, reference):
    names, edges, actual_reference = native_productions(path)
    require(actual_reference == reference, "literal witness reference differs")
    order = sorted(names, key=lambda identifier: identifier ^ (1 << 63))
    ranks = {identifier: index for index, identifier in enumerate(order)}
    named_rank = {name: ranks[identifier] for identifier, name in names.items() if name}
    require(set(named_rank) == set(expected_rows), "literal witness's leaf basis differs")
    roots = set(names) - {edge[2] for edge in edges}
    require(len(roots) == 1, roots)
    digest = sha256(b"larch3-topology-certify-literal:v1\0")

    def hash_integers(values):
        for value in values:
            digest.update(value.to_bytes(8, "little"))

    hash_integers((len(names), len(edges), ranks[roots.pop()], len(expected_rows)))
    hash_integers(named_rank[name] for name in sorted(expected_rows))
    for parent, group, child, changes in edges:
        hash_integers((ranks[parent], group, ranks[child], len(changes)))
        for site, mask in changes:
            hash_integers((site, mask.bit_length() - 1))
    require(result["witness_pin_available"] and result["witness_sha256"] == digest.hexdigest(), result)


def replay_source_choice(path, result, choices, expected_rows, reference):
    """Verify native edge selection, named observations, and a fresh Sankoff score."""
    names, edges, actual_reference = native_productions(path)
    require(actual_reference == reference and bool(choices), result)
    rank_ids = sorted(names, key=lambda identifier: identifier ^ (1 << 63))
    selected = defaultdict(dict)
    domain = defaultdict(set)
    incoming = set()
    for parent, group, child, _ in edges:
        incoming.add(child)
        domain[parent].add(group)
    for ordinal, row in enumerate(choices):
        edge = row["edge"]
        require(row["ordinal"] == ordinal and 0 <= edge < len(edges), row)
        parent, group, child, changes = edges[edge]
        require(0 <= row["parent"] < len(rank_ids) and parent == rank_ids[row["parent"]], row)
        require(group == row["group"] and group not in selected[parent], row)
        selected[parent][group] = child, changes
    roots = set(names) - incoming
    require(len(roots) == 1, roots)
    root = roots.pop()
    require(set(selected[root]) == {0}, "Source choice must have one UA edge")
    rank = {identifier: index for index, identifier in enumerate(rank_ids)}
    source_digest = sha256(b"larch3-topology-certify-source:v1\0")

    def hash_integers(values):
        for value in values:
            source_digest.update(value.to_bytes(8, "little"))

    hash_integers((rank[root], len(rank_ids), len(edges), len(expected_rows)))
    for parent, group, child, _ in edges:
        hash_integers((rank[parent], group, rank[child]))
    named_rank = {name: rank[identifier] for identifier, name in names.items() if name}
    hash_integers(named_rank[name] for name in sorted(expected_rows))
    require(result["source_sha256"] == source_digest.hexdigest(), "selection Source pin differs")
    seen = set()
    observed = {}

    def visit(node, states):
        require(node not in seen and set(selected[node]) == domain[node], node)
        seen.add(node)
        if not domain[node]:
            require(names[node] and names[node] not in observed, node)
            observed[names[node]] = tuple(sorted(states.items()))
            return names[node].decode("ascii")
        children = []
        for _, (identifier, assignments) in sorted(selected[node].items()):
            child_state = states.copy()
            for site, mask in assignments:
                if reference[site - 1] == b"ACGT"[mask.bit_length() - 1]:
                    child_state.pop(site, None)
                else:
                    child_state[site] = mask
            children.append(visit(identifier, child_state))
        return tuple(children)

    (tree,) = visit(root, {})
    require(all(node in seen for node in selected), "receipt includes a disconnected production")
    require(observed == expected_rows, "selected parse changes the named leaf observations")
    active = sorted({site for row in observed.values() for site, _ in row})
    ref = bytes(reference[site - 1] for site in active)
    leaves = {}
    for name, row in observed.items():
        deviations = {site: b"ACGT"[mask.bit_length() - 1] for site, mask in row}
        leaves[name.decode("ascii")] = bytes(deviations.get(site, reference[site - 1]) for site in active)
    total, actual_ua = score_tree(tree, leaves, ref)
    require(result["source_total_available"] and result["source_total"] == total, (result, total))
    if result["source_ua_available"]:
        require(result["source_actual_ua"] == actual_ua, (result, actual_ua))
    if result["incumbent"] == "source":
        require(result["upper_available"] and result["upper_bound"] == total, (result, total))
    return tree


def check_no_publication(output):
    snapshots = [bound["fields"](line.split()[1:]) for line in output.splitlines()
                 if line.startswith("objects ")]
    require(len(snapshots) == 2 and snapshots[0] == snapshots[1], snapshots)


def proof_plan(path, rows):
    path.write_text("topology_certify_plan 1\n" + "\n".join(rows) + "\n", encoding="ascii")
    return path


def check_signatures(executable, directory, source, witness):
    plan = proof_plan(directory / "plan with spaces.txt", ["# Check all authored command shapes."])
    script = directory / "signatures.l3"
    lines = [f"load(S,{quote(source)});", f"load(W,{quote(witness)});",
             f"const work = {WORK}; const bytes = {MEMORY};"]
    for names in ("S", "S,W"):
        for time in ("", ",500+1"):
            for file in ("", "," + quote(plan)):
                lines.append(f"topology_certify({names},work,bytes{time}{file});")
    script.write_text("\n".join(lines) + "\n")
    check = subprocess.run([executable, "--workers", "1", "--check", "--script-mode", "submission",
                            "--script", script], cwd=directory, text=True, capture_output=True, timeout=60)
    (directory / "signatures.stdout").write_text(check.stdout)
    (directory / "signatures.stderr").write_text(check.stderr)
    require(check.returncode == 0, f"authored signature checks failed\n{check.stdout}\n{check.stderr}")
    require(not any(line.startswith("topology_certify ") for line in check.stdout.splitlines()),
            "check-only spelling validation executed certification")


def check_standalone_replay(directory, source, output):
    checker = Path(__file__).with_name("replay.py")
    sealed = directory / "exact-steiner.stdout"
    lines = output.splitlines(keepends=True)
    torn = directory / "torn-certificate.stdout"
    torn.write_text("".join(line for line in lines if not line.startswith("topology_certify_end S ")))
    tampered = directory / "tampered-certificate.stdout"
    tampered.write_text("".join(line.replace("steiner_floor=15", "steiner_floor=14", 1)
                               if line.startswith("topology_certify_connector S domain=full ") else line
                               for line in lines))
    for path, code, message in ((sealed, 0, "VERIFIED checked_lower=15 checked_upper=15"),
                                (torn, 2, "INVALID"), (tampered, 2, "INVALID")):
        run = subprocess.run([sys.executable, "-B", checker, path, source], cwd=directory,
                             text=True, capture_output=True, timeout=60)
        require(run.returncode == code and message in run.stdout + run.stderr,
                (path, code, run.returncode, run.stdout, run.stderr))


def check_count_block_plan(executable, directory):
    reference = b"AAAAA"
    leaves = {"a": b"CACAA", "b": b"CCAAA", "c": b"AACCA", "d": b"AAAAT"}
    star = tuple(leaves)
    exact = min(score_tree(shape, leaves, reference)[0] for shape in binary_shapes(list(leaves)))
    require(exact == 6 and score_tree(star, leaves, reference)[0] == 7, (leaves, exact))
    source = load_fixture(directory / "counted-bridge.pb", reference, leaves, [star])
    declaration = f"load(S,{quote(source)});"
    plan = proof_plan(directory / "counted-bridge.plan", ["count_block 2 1 2", "count_block 2 3 4"])
    run = invoke(executable, directory, "counted-bridge", [declaration, "objects;",
                 f"topology_certify(S,{WORK},{MEMORY},{quote(plan)});", "objects;"], 0)
    result, rows = receipt(run.stdout)
    check_bracket(result, WORK, MEMORY)
    check_no_publication(run.stdout)
    require(result["multiblock_complete"] and result["multiblock_lower"] == exact, result)
    require(result["lower_bound"] == exact and result["upper_bound"] == 7, result)
    require(result["multiblock_connector_lower"] == 5 and result["multiblock_split_lower"] == 6, result)
    require(len(rows["topology_certify_count_block"]) == result["multiblock_rows"] == 2, rows)
    require(len(rows["topology_certify_count_pair"]) == result["multiblock_pair_rows"] == 1, rows)

    checker = Path(__file__).with_name("replay.py")
    sealed = directory / "counted-bridge.stdout"
    bad_pair = directory / "counted-bridge-tampered.stdout"
    bad_pair.write_text("".join(re.sub(r"\bleft_first=\d+", "left_first=3", line, count=1)
                                if line.startswith("topology_certify_count_pair S ") else line
                                for line in run.stdout.splitlines(keepends=True)))
    require(bad_pair.read_text() != run.stdout, "fixture did not tamper with a bridge endpoint")

    chart_leaves = dict(zip("abcdef", [b"CCAAA", b"CAACA", b"ACACC", b"AACCC", b"AACAA", b"CCCCC"]))
    chart_star = tuple(chart_leaves)
    chart_exact = min(score_tree(shape, chart_leaves, reference)[0] for shape in binary_shapes(list(chart_leaves)))
    require(chart_exact == 9 and score_tree(chart_star, chart_leaves, reference)[0] == 15, chart_exact)
    chart_source = load_fixture(directory / "counted-chart.pb", reference, chart_leaves, [chart_star])
    chart_plan = proof_plan(directory / "counted-chart.plan", ["count_block 5 1 2 3 4 5"])
    run = invoke(executable, directory, "counted-chart", [f"load(S,{quote(chart_source)});",
                 f"topology_certify(S,{WORK},{MEMORY},{quote(chart_plan)});"], 0)
    result, rows = receipt(run.stdout)
    check_bracket(result, WORK, MEMORY)
    block, = rows["topology_certify_count_block"]
    require(block["distinct"] == 7 and block["components"] == 6 and block["connectors"] == 2, block)
    require(block["chart_gain"] == result["multiblock_chart_exclusions"] == 1, (block, result))
    require(result["multiblock_complete"] and result["lower_bound"] == chart_exact and result["upper_bound"] == 15,
            result)
    chart_output = directory / "counted-chart.stdout"

    for path, dataset, proposal, code, message in (
            (sealed, source, plan, 0, "VERIFIED checked_lower=6 checked_upper=7"),
            (bad_pair, source, plan, 2, "INVALID"),
            (chart_output, chart_source, chart_plan, 0, "VERIFIED checked_lower=9 checked_upper=15")):
        replay = subprocess.run([sys.executable, "-B", checker, path, dataset, "--plan", proposal],
                                cwd=directory, text=True, capture_output=True, timeout=60)
        require(replay.returncode == code and message in replay.stdout + replay.stderr,
                (path, code, replay.returncode, replay.stdout, replay.stderr))

    overlap = proof_plan(directory / "counted-overlap.plan", ["count_block 2 1 2", "count_block 2 2 3"])
    run = invoke(executable, directory, "counted-overlap", [declaration,
                 f"topology_certify(S,{WORK},{MEMORY},{quote(overlap)});"], 1)
    result, _ = receipt(run.stdout)
    require(result["status"] == "invalid" and not result["globally_optimal"], result)


def check_tied_attainment(executable, directory):
    # Each topology has TOTAL two. The literal assignment keeps A at
    # the biological root. The Source checker puts C there, paying UA one.
    reference = b"A"
    leaves = {"a": b"A", "b": b"C", "c": b"C"}
    shapes = [(("a", "b"), "c"), (("a", "c"), "b")]
    source = load_fixture(directory / "tied-source.pb", reference, leaves, shapes)
    witness = load_fixture(directory / "tied-witness.pb", reference, leaves, shapes[:1])
    load = [f"load(S,{quote(source)});", f"load(W,{quote(witness)});"]
    run = invoke(executable, directory, "tied", [*load, f"topology_certify(S,W,{WORK},{MEMORY});"], 0)
    result, _ = receipt(run.stdout)
    require(result["incumbent"] == "witness" and result["source_total"] == result["upper_bound"] == 2, result)
    require(result["source_ua_available"] and result["source_actual_ua"] == 1 and
            result["ua_available"] and result["actual_ua"] == 0, result)

    def replay(name, text, expected_ua):
        proof = directory / f"tied-{name}.txt"
        proof.write_text(text)
        command = f"topology_verify(S,W,{quote(proof)},{WORK},{MEMORY});"
        checked = invoke(executable, directory, f"tied-{name}", [*load, command], int(expected_ua is None))
        row, = [bound["fields"](line.split()[2:]) for line in checked.stdout.splitlines()
                if line.startswith("topology_verify S ")]
        if expected_ua is None:
            require(row["status"] == "invalid" and not row["upper_available"], row)
        else:
            require(row["status"] == "verified" and row["upper_bound"] == 2 and
                    row["ua_available"] and row["actual_ua"] == expected_ua, row)

    replay("literal", run.stdout, 0)
    other = run.stdout.replace(" incumbent=witness ", " incumbent=source ", 1)
    replay("source", other.replace(" actual_ua=0 ", " actual_ua=1 ", 1), 1)
    replay("bad-source", other, None)
    replay("bad-literal", run.stdout.replace(" actual_ua=0 ", " actual_ua=1 ", 1), None)
    replay("bad-secondary", run.stdout.replace(" source_actual_ua=1 ", " source_actual_ua=0 ", 1), None)


def synthetic(executable, directory):
    reference = b"AGCTAGCAGAA"
    leaves = {"alpha": b"CTGAAGCAGCA", "beta": b"AGCTCTGAGCA",
              "gamma": b"AGCTAGCCTCA", "delta": b"CTGACTGCTCA"}
    weak = (("alpha", "beta"), ("gamma", "delta"))
    optimal = (("alpha", "delta"), ("beta", "gamma"))
    exact = min(score_tree(shape, leaves, reference)[0] for shape in binary_shapes(list(leaves)))
    require(exact == 15, f"synthetic topology oracle changed {exact}")
    variants = load_fixture(directory / "dag.pb", reference, leaves, [weak, optimal])
    witness = load_fixture(directory / "witness.pb", reference, leaves, [optimal])
    singleton = load_fixture(directory / "weak.pb", reference, leaves, [weak])
    check_signatures(executable, directory, variants, witness)
    intended = sparse_rows(reference, leaves)
    declaration = f"load(S,{quote(variants)});"
    checked = f"topology_certify(S,{WORK},{MEMORY});"
    run = invoke(executable, directory, "coherent", [declaration, "objects;", checked, "objects;"], 0)
    result, rows = receipt(run.stdout)
    check_bracket(result, WORK, MEMORY)
    check_identity(result, intended, reference, bound["FIXTURE_REFERENCE_ID"].encode())
    require(result["status"] == "optimal" and result["incumbent"] == "source", result)
    require(result["upper_bound"] == exact and result["ua_available"] and result["actual_ua"] == 1, result)
    chosen = rows["topology_certify_choice"]
    require(replay_source_choice(variants, result, chosen, intended, reference) == optimal,
            "DAG chart did not choose the independently checked optimum")
    check_no_publication(run.stdout)

    for altered, damaged in (({**result, "source_total": 16}, chosen),
                             ({**result, "source_sha256": "0" * 64}, chosen),
                             (result, chosen[:-1]),
                             (result, [{**chosen[0], "group": 9999}, *chosen[1:]])):
        try:
            replay_source_choice(variants, altered, damaged, intended, reference)
        except AssertionError:
            pass
        else:
            raise AssertionError("damaged source evidence replayed")

    source_relative_work = 25_000
    run = invoke(executable, directory, "source-relative", [f"load(S,{quote(singleton)});",
                 f"topology_certify(S,{source_relative_work},{MEMORY});"], 0)
    result, _ = receipt(run.stdout)
    check_bracket(result, source_relative_work, MEMORY)
    require(result["status"] == "bounded" and result["upper_bound"] == 17, result)
    require(0 < result["lower_bound"] <= exact and result["globally_optimal"] == 0, result)
    run = invoke(executable, directory, "exact-steiner", [f"load(S,{quote(singleton)});",
                 "objects;", checked, "objects;"], 0)
    result, rows = receipt(run.stdout)
    check_bracket(result, WORK, MEMORY)
    exact_connector, = [row for row in rows["topology_certify_connector"] if row["domain"] == "full"]
    require(result["source_total"] == 17 and result["incumbent"] == "connector", result)
    require(result["globally_optimal"] and result["upper_bound"] == exact, result)
    require(not result["ua_available"] and exact_connector["steiner_complete"], exact_connector)
    require(exact_connector["steiner_floor"] == exact, exact_connector)
    replay_source_choice(singleton, result, rows["topology_certify_choice"], intended, reference)
    check_no_publication(run.stdout)
    check_standalone_replay(directory, singleton, run.stdout)

    # Check scoring on a unary and multifurcating selected Source, including
    # an independent whole-tree endpoint outside the Source family.
    multifurcation = (("alpha",), "gamma", "beta", "delta")
    nary = load_fixture(directory / "nary.pb", reference, leaves, [multifurcation])
    nary_source = f"load(S,{quote(nary)});"
    run = invoke(executable, directory, "nary", [nary_source, checked], 0)
    result, rows = receipt(run.stdout)
    total, ua = score_tree(multifurcation, leaves, reference)
    require(result["source_total"] == total, result)
    require(not result["source_ua_available"] or result["source_actual_ua"] == ua, result)
    if rows["topology_certify_choice"]:
        replay_source_choice(nary, result, rows["topology_certify_choice"], intended, reference)
    run = invoke(executable, directory, "external-witness",
                 [nary_source, f"load(W,{quote(witness)});", "objects;",
                  f"topology_certify(S,W,{WORK},{MEMORY});", "objects;"], 0)
    result, _ = receipt(run.stdout)
    require(result["incumbent"] == "witness" and result["upper_bound"] == 15 and result["actual_ua"] == 1, result)
    replay_literal_pin(witness, result, intended, reference)
    check_no_publication(run.stdout)

    zero = load_fixture(directory / "zero.pb", b"A", {"a": b"A"}, ["a"])
    run = invoke(executable, directory, "zero", [f"load(S,{quote(zero)});", checked], 0)
    result, _ = receipt(run.stdout)
    require(result["globally_optimal"] == 1 and result["lower_bound"] == result["upper_bound"] == 0, result)
    require(result["target_available"] == 0, result)

    # A unary biological root can put its one change above or below the
    # root at equal TOTAL. The independent Source checker chooses the
    # inside-optimal root, while a literal witness retains the stored edge.
    unary = load_fixture(directory / "ua-tie.pb", b"A", {"c": b"C"}, [("c",)])
    for label, args, expected_ua in (("ua-tie-source", "S", 1), ("ua-tie-literal", "S,S", 0)):
        run = invoke(executable, directory, label, [f"load(S,{quote(unary)});",
                     f"topology_certify({args},{WORK},{MEMORY});"], 0)
        result, rows = receipt(run.stdout)
        require(result["globally_optimal"] == 1 and result["upper_bound"] == 1, result)
        require(result["ua_available"] and result["actual_ua"] == expected_ua, result)
        if expected_ua:
            replay_source_choice(unary, result, rows["topology_certify_choice"], {b"c": ((1, 2),)}, b"A")
    check_tied_attainment(executable, directory)

    for label, work, memory in (("work", 1, MEMORY), ("memory", WORK, 1)):
        run = invoke(executable, directory, f"cap-{label}",
                     [declaration, "objects;", f"topology_certify(S,{work},{memory});", "objects;"], 0)
        result, _ = receipt(run.stdout)
        check_bracket(result, work, memory)
        require(result["proof_version"] == 2 and result["stop"] == f"{label}_limit" and
                not result["upper_available"], result)
        check_no_publication(run.stdout)

    # Locate a censored run after feasible-score checking but before the full
    # proof. Work accounts include the checker, so an unsealed chart score
    # cannot serve as this fixture's endpoint.
    found = False
    for work in (150, 500, 1000, 2000, 3500, 5500, 8000, 12000, 20000, 30000):
        run = invoke(executable, directory, f"sealed-cap-{work}", [f"load(S,{quote(singleton)});",
                     f"topology_certify(S,{work},{MEMORY});"], 0)
        result, _ = receipt(run.stdout)
        check_bracket(result, work, MEMORY)
        if result["upper_available"] and "work_limit" in (result["stop"], result["stage_stop"]):
            require(result["upper_bound"] == 17 and result["lower_bound"] <= exact
                    and not result["globally_optimal"], result)
            found = True
            break
    require(found, "no predecessor budget preserved a sealed incumbent")

    bad = load_fixture(directory / "changed.pb", b"C" + reference[1:], leaves, [optimal])
    run = invoke(executable, directory, "mismatched-reference",
                 [declaration, f"load(W,{quote(bad)});", f"topology_certify(S,W,{WORK},{MEMORY});"], 1)
    result, _ = receipt(run.stdout)
    require(result["status"] == "invalid" and not result["upper_available"], result)

    for label, lines in (("unknown", ["unknown 5"]), ("overlap", ["block 2 1 4", "block 2 4 5"])):
        plan = proof_plan(directory / f"bad-{label}.plan", lines)
        run = invoke(executable, directory, f"reject-{label}", [f"load(S,{quote(singleton)});",
                     f"topology_certify(S,{WORK},{MEMORY},{quote(plan)});"], 1)
        result, _ = receipt(run.stdout)
        require(result["status"] == "invalid" and not result["globally_optimal"], result)

    # Ten full genomes form one unit-connected component and one more is
    # four changes away. One coordinate leaves three genomes and eleven names.
    connected = {f"tip{word}": bytes(b"AC"[(word >> site) & 1] for site in range(4))
                 for word in range(10)}
    connected["isolated"] = b"TTTT"
    star = load_fixture(directory / "star.pb", b"AAAA", connected, [tuple(connected)])
    projected = proof_plan(directory / "star.plan", ["complement 2 3 4"])
    run = invoke(executable, directory, "projection-duplicates", [f"load(S,{quote(star)});",
                 f"topology_certify(S,{WORK},{MEMORY},{quote(projected)});"], 0)
    result, rows = receipt(run.stdout)
    check_bracket(result, WORK, MEMORY)
    connectors = {row["domain"]: row for row in rows["topology_certify_connector"]}
    require(11 <= result["lower_bound"] <= 13 and connectors["full"]["genomes"] == 11, result)
    require(connectors["retained"]["genomes"] == 3 and connectors["retained"]["lower"] == 2, connectors)
    check_count_block_plan(executable, directory)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("larch3", type=Path)
    parser.add_argument("--evidence-dir", type=Path)
    options = parser.parse_args()
    executable = options.larch3.resolve(strict=True)
    with tempfile.TemporaryDirectory(prefix="larch3-topology-certify-test-") as temporary:
        directory = options.evidence_dir or Path(temporary)
        directory.mkdir(parents=True, exist_ok=True)
        synthetic(executable, directory.resolve())
    print("score-only certification REPL and independent attainment replay passed")


if __name__ == "__main__":
    main()
