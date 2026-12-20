#!/usr/bin/env python3
"""Check direct optimal grammars against exhaustive Sankoff and closed-form families.

python3 -B tests/topology_family/direct.py LARCH3 NEW_WORK_DIR
python3 -B tests/topology_family/direct.py --audit CAMPAIGN_WORK
"""

import json
import random
import sys
from collections import Counter
from hashlib import sha256
from itertools import combinations, combinations_with_replacement, product
from math import prod
from pathlib import Path
from tempfile import TemporaryDirectory

from covers import partition, scores
from grammar import BOUND, PUBLICATION, Family, Oracle, Writer, hard_scores, pinned, read_tree
from independent import hierarchy
from optimal import DNA, expand, invoke, literal


def payload(path):
    return json.loads(path.read_bytes())


def large_language(folder, family):
    """Prove equality to one full hierarchy without expanding its refinements.

    All derivations must contain the marker clades. Disjointness gives the
    exact number of distinct trees. Equality with the closed-form number
    of named refinements then excludes any omission.
    """
    header, *lines = (folder / "grammar.tsv").read_text().splitlines()
    assert header == "\t".join(("L3G1", str(family.n), *family.pins, str(family.score)))
    masks, common, counts, splits, used = [], [], [], [], set()
    edges, operations = 0, Counter()
    for i, line in enumerate(lines):
        idx, op, label, args = line.split("\t")
        mask = int(label, 16)
        assert idx == str(i) and mask > 0 and label == f"{mask:x}"
        operations[op] += 1
        split = None
        if i < family.n:
            assert op == "leaf" and args == "-" and mask == 1 << i
            forced, ways = set(), 1
        else:
            ids = tuple(map(int, args.split(",")))
            assert len(ids) >= 2 and all(0 <= j < i for j in ids)
            used.update(ids)
            edges += len(ids)
            parts = [masks[j] for j in ids]
            if op == "choice":
                assert set(parts) == {mask}
                for a, b in combinations(ids, 2):
                    # Different unordered root splits are disjoint. Otherwise
                    # demand a pair of mutually exclusive compulsory clades.
                    if splits[a] and splits[b] and splits[a] != splits[b]:
                        continue
                    assert any(x & y not in (0, x, y) for x in common[a] for y in common[b]), line
                forced = set.intersection(*(common[j] for j in ids))
                ways = sum(counts[j] for j in ids)
            else:
                assert op == ("join" if len(ids) == 2 else "refine")
                assert sum(parts) == mask and sum(m.bit_count() for m in parts) == mask.bit_count()
                if op == "join":
                    split = min(parts)
                forced = {mask}.union(*(common[j] for j in ids))
                ways = prod(counts[j] for j in ids) * prod(range(3, 2 * len(ids) - 2, 2))
        common.append(forced)
        counts.append(ways)
        masks.append(mask)
        splits.append(split)
    full = (1 << family.n) - 1
    assert used == set(range(len(lines) - 1)) and masks[-1] == full
    assert common[-1] == family.common | {full} and counts[-1] == family.total == family.consensus
    meta = payload(folder / "grammar.json")
    assert meta["nodes"] == len(lines) and meta["edges"] == edges
    assert meta["universal_clades"] == len(family.common)
    assert meta["consensus_refinements"] == meta["distinct_topologies"] == str(family.total)
    assert meta["operations"] == {k: operations[k] for k in ("leaf", "join", "choice", "refine")}
    return operations


def forced(report):
    rows = report["exclusions"]
    keys = [r["mask"] | (r["mask_high"] << 64) for r in rows]
    assert len(set(keys)) == len(keys) == report["forced_clades"]
    return keys


def audit_report(folder, family, report, meta, factor):
    assert report["global_coverage"] is True and report["scope"] == "named_rooted_binary"
    assert report["scoring"] == "unit_free_internal_fixed_reference_ua"
    assert report["leaves"] == family.n and report["chart_work"] > 0 and report["replay_work"] > 0
    compulsory = forced(report)
    assert set(compulsory) <= family.common
    upper = report.get("witness_upper", report.get("insertion_upper"))
    assert upper >= family.score
    for row in report["exclusions"]:
        assert row.get("exchange") or row["omission_floor"] > upper, (folder, row)
    full = (1 << family.n) - 1
    parts = hierarchy(family.n, [*compulsory, full])
    widths = list(map(len, parts.values()))
    assert max(widths) == report["max_arity"] == max(report["max_free"], report["max_table_arity"])
    assert 0 <= report["free_regions"] <= sum(k > 2 for k in widths)
    if not report["active_sites"]:
        assert report["free_regions"] == sum(k > 2 for k in widths)
        assert report["table_cells"] == 4 * widths.count(2)
    assert ("factor" in report) == factor == (report["factor_work"] > 0)
    if factor:
        before = payload(folder.with_name("direct-" + folder.name) / "grammar.json")
        proof = report["factor"]
        for field in ("nodes", "edges"):
            assert proof["input_" + field] == before[field] and proof[field] == meta[field]
        assert proof["max_arity"] == max(map(len, hierarchy(family.n, [*family.common, full]).values()))
    # One replay derivation chooses an alternative at each reachable CHOICE,
    # leaving each REFINE unresolved. A summarized replay needs no enumeration.
    counts = []
    for line in (folder / "grammar.tsv").read_text().splitlines()[1:]:
        _, op, _, args = line.split("\t")
        parts = [] if op == "leaf" else [counts[int(i)] for i in args.split(",")]
        counts.append(sum(parts) if op == "choice" else prod(parts))
    replay = report["replay"]
    assert replay["stars"] == (0 if replay["summarized"] else counts[-1])
    assert 0 <= replay["charts"] <= replay["stars"]


def validate(folder, family, source_pin, factor):
    result = payload(folder / "RESULT.json")
    meta = payload(folder / "grammar.json")
    assert not (folder / "dag.json").exists() and not (folder / "topologies.pb").exists()
    assert result["complete"] is True and meta["global_coverage"] is True
    assert result["minimum_changes"] == meta["score"] == family.score
    assert result["represented_trees"] == meta["distinct_topologies"] == str(family.total), folder
    assert result["source_sha256"] == meta["source_sha256"] == source_pin
    assert meta["mask_order"] == family.names
    for report in (result, meta):
        assert (report["reference_sha256"], report["observations_sha256"]) == family.pins
    audit_report(folder, family, result, meta, factor)
    return family.verify_grammar(folder) if family.keys is not None else large_language(folder, family)


def audit(work):
    # Compare all three grammars to the same independently expanded A2/A3
    # binary DAG. This also rechecks the A4 language used for comparison.
    published = PUBLICATION / "A4-B4"
    for tag, mask in (("d7", 0x32), ("d8", 0x32), ("d9", 0x7FFFF)):
        family = pinned(tag)
        with TemporaryDirectory() as temporary:
            previous = Path(temporary)
            for artifact in ("grammar.tsv", "grammar.json"):
                (previous / artifact).symlink_to(published / f"{tag}-{artifact}")
            family.verify_grammar(previous)
            source_pin = payload(previous / "grammar.json")["source_sha256"]
        raw = validate(work / ("direct-" + tag), family, source_pin, False)
        factored = validate(work / tag, family, source_pin, True)
        program = work / tag / "grammar.tsv"
        family.verify_query(work / ("count-" + tag), program, requested=64, seed=71)
        family.verify_query(work / ("query-" + tag), program, (mask,), requested=64, seed=101)
        print(f"{tag} trees={family.total} selected={family.count((mask,))} "
              f"nodes={raw.total()} factored={factored.total()}", flush=True)


def marker_panel(path, n, groups=(), triangle=False):
    """Every marker is binary with a named carrier set, excluding the UA."""
    fixed = set(groups)
    full = (1 << n) - 1
    names = [f"leaf{i:03d}" for i in range(n)]
    # No column below has two repeated states, counting the reference.
    # This includes a change on the stem, three singleton nonreference
    # alleles and many unique rows despite a completely free topology.
    columns = ["A" * (n + 1), "A" + "C" * n, "AGT" + "C" * (n - 2), "ACGT" + "A" * (n - 3)]
    columns.extend("A" * (i + 1) + "G" + "A" * (n - 1 - i) for i in range(n))
    minimum = sum(len(set(col)) - 1 for col in columns)
    markers = sorted(fixed)
    minimum += len(markers)
    # Three pairwise crossing pairs. Each costs one if present and two
    # otherwise. Every resolution of their forced triple saves exactly one.
    if triangle:
        assert 7 in fixed
        markers += [3, 5, 6]
        minimum += 5
    for m in markers:
        columns.append("A" + "".join("C" if m >> i & 1 else "A" for i in range(n)))
    reference = "".join(c[0] for c in columns).encode()
    leaves = {name: "".join(c[i] for c in columns).encode() for i, name in enumerate(names, 1)}
    # Supply an attainable tree even for the multiword witness route.
    witness = fixed | ({3} if triangle else set())
    children = hierarchy(n, [*witness, full])

    def build(mask):
        if mask not in children:
            return names[mask.bit_length() - 1]
        return tuple(build(x) for x in reversed(children[mask]))

    root = build(full)
    states, cost, _ = BOUND["assign_tree"](root, leaves, reference)
    assert cost == minimum
    BOUND["encode_source"](path, reference, [(root, states)])
    _, _, order, pins = read_tree(path)
    assert names == order
    return Family(names, pins, minimum, groups=[fixed])


class Suite:
    def __init__(self, tool, work):
        self.tool = tool.resolve(strict=True)
        self.work = work.resolve()
        self.work.mkdir()
        self.runs = self.rejections = self.queries = self.enumerated = 0

    def reject(self, label, source, *args):
        path = self.work / label
        invoke(self.tool, "optimal-topologies", "--source", source, "--out", path, *args, reject=True)
        assert not (path / "RESULT.json").exists() and not (path / "grammar.tsv").exists()
        self.rejections += 1

    def query(self, folder, source, family, required):
        args = ["--source", source, "--grammar", folder / "grammar.tsv", "--samples", "8", "--seed", "0"]
        for m in required:
            args.extend(["--require", f"{m:x}"])
        out = self.work / ("query-" + folder.name)
        invoke(self.tool, "query-grammar", *args, "--out", out)
        invoke(self.tool, "verify-grammar", *args, "--result", out)
        family.verify_query(out, folder / "grammar.tsv", required, requested=8, seed=0)
        self.queries += 1

    def exercise(self, tag, source, family, query=None):
        data = sha256(source.read_bytes()).hexdigest()
        for factor in (False, True):
            folder = self.work / (tag if factor else "direct-" + tag)
            args = ["--source", source, "--direct"]
            if factor:
                args.append("--factor")
            invoke(self.tool, "optimal-topologies", *args, "--out", folder)
            invoke(self.tool, "verify-topologies", *args, "--result", folder)
            operations = validate(folder, family, data, factor)
            self.runs += 1
            if factor and tag in ("arity5", "arity6"):
                assert operations["choice"] and operations["refine"] >= 2, (tag, operations)
            if query is not None:
                self.query(folder, source, family, query)
            if factor and tag == "coupled":
                self.corrupt(folder, args, family)
        assert sha256(source.read_bytes()).hexdigest() == data

    def tiny(self, tag, columns, query=None, binary=False):
        oracle = Oracle(columns)
        source = self.work / (tag + ".pb")
        oracle.witness(source)
        _, _, names, pins = read_tree(source)
        keys = {k[:-1] for k in oracle.winners}
        family = Family(names, pins, oracle.best, keys=keys)
        self.enumerated += prod(range(1, 2 * oracle.n - 2, 2))
        if tag == "coupled":
            assert (family.total, family.consensus) == (5, 9)
            assert family.count((3,)) and family.count((23,)) and not family.count((3, 23))
        if tag in ("arity5", "arity6"):
            assert (family.total, family.consensus) == ((30, 105) if tag == "arity5" else (315, 945))
        if binary:
            out = self.work / ("binary-" + tag)
            invoke(self.tool, "optimal-topologies", "--source", source, "--bounded-chart", "--out", out)
            dag = payload(out / "dag.json")
            assert dag["minimum_changes"] == oracle.best
            assert expand(dag, oracle.names, family.total) == oracle.winners
        self.exercise(tag, source, family, query)
        # Check each claimed omission floor on the exhaustive domain, keeping
        # all other premises. These are one-based original coordinates.
        report = payload(self.work / tag / "RESULT.json")
        assert report["sites"] == len(columns)
        informative = sum(sum(n > 1 for n in Counter(c).values()) >= 2 for c in columns)
        assert report["active_sites"] + report["retired_informative_sites"] == informative
        mandatory = forced(report)
        if mandatory:
            costs = [scores(partition(c)) for c in columns]
            for m, row in zip(mandatory, report["exclusions"]):
                assert 1 <= row["site"] <= len(columns)
                site = columns[row["site"] - 1]
                assert m == sum(1 << i for i, symbol in enumerate(site[1:]) if symbol != site[0])
                others = set(mandatory) - {m}
                least = min(sum(col[k] for col in costs) for k in costs[0] if m not in k and others.issubset(k))
                assert row["omission_floor"] <= least
        if tag == "triangle":
            assert oracle.best == 5 and family.total == 3
            # The unresolved star costs six. The binary optimum is still five.
            assert hard_scores(self.work / tag / "grammar.tsv", oracle) == [6]
            assert report["replay"]["charts"] == 1

    def corrupt(self, folder, args, family):
        paths = {f: folder / f for f in ("RESULT.json", "grammar.json", "grammar.tsv")}
        original = {f: p.read_bytes() for f, p in paths.items()}

        def reject():
            invoke(self.tool, "verify-topologies", *args, "--result", folder, reject=True)
            self.rejections += 1

        # A semantically equivalent child order still changes a canonical replay.
        lines = original["grammar.tsv"].decode().splitlines()
        children = lines[-1].split("\t")[-1]
        lines[-1] = lines[-1].removesuffix(children) + ",".join(reversed(children.split(",")))
        paths["grammar.tsv"].write_text("\n".join(lines) + "\n")
        assert paths["grammar.tsv"].read_bytes() != original["grammar.tsv"]
        reject()
        paths["grammar.tsv"].write_bytes(original["grammar.tsv"])
        for f, key in (("RESULT.json", "minimum_changes"), ("grammar.json", "distinct_topologies")):
            record = payload(paths[f])
            record[key] = type(record[key])(int(record[key]) + 1)
            paths[f].write_text(json.dumps(record, separators=(",", ":")) + "\n")
            reject()
            paths[f].write_bytes(original[f])

        # An independently valid consensus grammar admits all nine pairings.
        # Neither editing both reported counts nor keeping the compulsory
        # clade makes those four extra topologies optimal.
        w = Writer(5, family.pins)
        w.add("refine", w.add("refine", 0, 1, 2), 3, 4)
        paths["grammar.tsv"].write_text(w.text().replace("\t0\n", f"\t{family.score}\n", 1))
        meta = payload(paths["grammar.json"])
        meta.update(distinct_topologies="9", nodes=7, edges=6,
                    operations=dict(leaf=5, join=0, choice=0, refine=2))
        paths["grammar.json"].write_text(json.dumps(meta, separators=(",", ":")) + "\n")
        report = payload(paths["RESULT.json"])
        report["represented_trees"] = "9"
        paths["RESULT.json"].write_text(json.dumps(report, separators=(",", ":")) + "\n")
        reject()
        for name, path in paths.items():
            path.write_bytes(original[name])
        invoke(self.tool, "verify-topologies", *args, "--result", folder)


def small(suite):
    suite.tiny("two", ["ACC"], (), binary=True)
    suite.tiny("coupled", ["ACCCAA", "AACCCA", "ACCCAA"], (3, 23), binary=True)
    suite.tiny("triangle", ["ACCA", "ACAC", "AACC"], (3,), binary=True)
    suite.tiny("arity5", ["ACCAAA", "ACACAA"], (3,), binary=True)
    suite.tiny("arity6", ["ACCAAAA", "ACACAAA", "ACAACAA"], (3, 12), binary=True)
    # A universal clade may hide variable attachment states and a correlation
    # with a sibling. The two hidden response profiles must both survive.
    suite.tiny("wide-sites", ["ACCCAA", "AACCCA", "ACCCAA"] * 67, (6, 23))
    suite.tiny("four-state", ["ACGTA", "ACCCC", "GATTG", "AATCG"], (), binary=True)
    # All unordered pairs of binary columns after relabeling the UA as A.
    columns = ["A" + "".join(row) for row in product("AC", repeat=3)]
    for i, pair in enumerate(combinations_with_replacement(columns, 2)):
        suite.tiny(f"pair-{i}", pair)
    rng = random.Random(912768)
    for i in range(18):
        n = 4 + i % 3
        alphabet = DNA[:2 + (i // 3) % 3]
        rows = ["".join(rng.choices(alphabet, k=n + 1)) for _ in range(2 + i % 4)]
        if i % 4 == 2:
            rows.append(rows[0])
        suite.tiny(f"random-{i}", rows, binary=i < 3)


def large(suite):
    # Homogeneous and mixed regions cross native mask and count boundaries.
    for n in (30, 63, 65, 127):
        name = f"star-{n}"
        path = suite.work / (name + ".pb")
        family = marker_panel(path, n)
        assert family.total == prod(range(1, 2 * n - 2, 2)) > 2**64
        suite.exercise(name, path, family, ((1 << (n - 1)) | 1,))
    cases = (
        ("regions-30", 30, [31 << k for k in range(0, 30, 5)], False, (3,)),
        ("nested-63", 63, [7, (1 << 33) - 8, (1 << 63) - (1 << 33)], True, (3, 24)),
        ("boundary-65", 65, [1 | (1 << 64)], False, (1 | (1 << 64), 6)),
        ("wide-127", 127, [(1 << 64) - 1, (1 << 127) - (1 << 64)], False,
         (3 << 124, 3)),
    )
    for name, n, groups, triangle, query in cases:
        path = suite.work / (name + ".pb")
        family = marker_panel(path, n, groups, triangle)
        assert family.count(query) > 0
        suite.exercise(name, path, family, query)


def failures(suite):
    source = suite.work / "coupled.pb"
    suite.reject("work", source, "--direct", "--work", "1")
    suite.reject("limbs", suite.work / "star-63.pb", "--direct", "--max-limbs", "1")
    suite.reject("no-direct", source, "--factor")
    suite.reject("twice", source, "--direct", "--direct")
    suite.reject("factor-twice", source, "--direct", "--factor", "--factor")
    for label, data in {
        "one": literal("A", [("only", "C")]),
        "oversized": literal("A", [(f"s{i}", "A") for i in range(128)]),
        "truncated": source.read_bytes()[:-1],
        "duplicate": literal("A", [("same", "C"), ("same", "A")]),
    }.items():
        bad = suite.work / (label + ".pb")
        bad.write_bytes(data)
        suite.reject(label, bad, "--direct")
    original = suite.work / "arity5"
    # Same names and lengths with a single changed observation.
    altered = suite.work / "altered.pb"
    Oracle(["ACCAAA", "ACACAC"]).witness(altered)
    for witness, flags in ((altered, ["--factor"]), (suite.work / "arity5.pb", [])):
        invoke(suite.tool, "verify-topologies", "--result", original, "--source", witness,
               "--direct", *flags, reject=True)
        suite.rejections += 1
    snapshot = {p: p.read_bytes() for p in original.iterdir()}
    invoke(suite.tool, "optimal-topologies", "--source", source, "--direct", "--out", original, reject=True)
    assert {p: p.read_bytes() for p in original.iterdir()} == snapshot
    suite.rejections += 1


if __name__ == "__main__":
    if not __debug__ or len(sys.argv) != 3:
        sys.exit(__doc__)
    if sys.argv[1] == "--audit":
        audit(Path(sys.argv[2]))
    else:
        run = Suite(Path(sys.argv[1]), Path(sys.argv[2]))
        small(run)
        large(run)
        failures(run)
        print(f"Checked {run.runs} direct grammars against {run.enumerated} scored tiny trees and "
              f"closed-form families through 127 tips, {run.queries} queries, {run.rejections} rejections")
