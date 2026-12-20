#!/usr/bin/env python3
"""Check named topology grammars using independent insertion and hierarchy counts.

python3 -B tests/topology_family/grammar.py LARCH3 NEW_WORK_DIR
python3 -B tests/topology_family/grammar.py --audit CAMPAIGN_WORK
"""

import json
import random
import sys
from collections import Counter
from hashlib import sha256
from itertools import combinations, product
from math import prod
from pathlib import Path

from covers import BOUND, Oracle
from optimal import clades, expand, invoke, literal, trees

TESTS = Path(__file__).resolve().parents[1]
PUBLICATION = TESTS.parent / "publication"
sys.path.insert(0, str(TESTS / "topology_certify"))
import replay


def resolutions(n, required):
    """Count all resolutions of a laminar set by immediate-parent multiplicity."""
    full = (1 << n) - 1
    assert all(1 < m.bit_count() < n and m < full for m in required)
    if any(a & b not in (0, a, b) for a, b in combinations(required, 2)):
        return 0
    parents = required | {full}
    units = required | {1 << i for i in range(n)}
    arity = Counter(min(b for b in parents if b != a and a & b == a) for a in units)
    assert arity.keys() == parents and min(arity.values()) >= 2
    return prod(prod(range(3, 2 * k - 2, 2)) for k in arity.values())


def read_tree(path):
    graph = replay.native(path)
    tree = replay.parse_tree(graph, literal=True)
    names = [name.decode() for name in sorted(tree[0])]
    pins = replay.bound["reference_and_observations_pin"](tree[0], graph.reference, graph.reference_id)
    return graph, tree, names, pins


def hard_scores(program, oracle):
    """Keep each REFINE unresolved and run scalar Sankoff at its actual arity."""
    roots = []
    for line in program.read_text().splitlines()[1:]:
        i, op, _, args = line.split("\t")
        if op == "leaf":
            roots.append([oracle.names[int(i)]])
            continue
        parts = [roots[int(v)] for v in args.split(",")]
        if op == "choice":
            roots.append([t for part in parts for t in part])
        else:
            roots.append(list(product(*parts)))
    return [BOUND["assign_tree"](t, oracle.leaves, oracle.reference)[1] for t in roots[-1]]


class Family:
    """The oracle uses explicit proper clade sets except on d5's two enormous classes."""

    def __init__(self, names, pins, score, *, keys=None, groups=None):
        self.names, self.pins, self.score = names, pins, score
        self.n = len(names)
        self.keys, self.groups = keys, groups
        assert (keys is None) != (groups is None)
        if groups is not None:
            self.disjoint(groups)
        rows = iter(keys if keys is not None else groups)
        common = set(next(rows))
        for row in rows:
            common.intersection_update(row)
        self.common = common
        self.consensus = resolutions(self.n, common)
        self.total = self.count()
        assert 0 < self.total <= self.consensus

    def disjoint(self, groups):
        for a, b in combinations(groups, 2):
            assert not resolutions(self.n, a | b), "ambiguous grammar branches"

    def count(self, required=(), exact=False):
        if exact and len(required) != self.n - 2:
            return 0
        if self.keys is not None:
            if exact:
                return int(tuple(sorted(required)) in self.keys)
            query = set(required)
            return sum(query.issubset(k) for k in self.keys) if query else len(self.keys)
        return sum(resolutions(self.n, g | set(required)) for g in self.groups)

    def verify_native(self, path, key):
        graph, tree, names, pins = read_tree(path)
        assert names == self.names and pins == self.pins, path
        assert tree[3] == replay.sparse_score(graph, tree, replay.Work(10**9))[0] == self.score, path
        children, ua = tree[1:3]
        rank = {label.encode(): 1 << i for i, label in enumerate(names)}
        inner = []

        def mask(v):
            if not children[v]:
                return rank[graph.names[v]]
            a, b = map(mask, children[v])
            assert not a & b
            inner.append(a | b)
            return a | b

        root, = children[ua]
        assert mask(root) == (1 << self.n) - 1 and tuple(sorted(inner[:-1])) == key, path

    def verify_query(self, path, program, required=(), exact=False, requested=None, seed=None):
        result = json.loads((path / "RESULT.json").read_bytes())
        count = self.count(required, exact)
        assert result["complete"] is True and result["scope"] == "displayed_named_rooted_binary"
        assert result["grammar_sha256"] == sha256(program.read_bytes()).hexdigest()
        assert (result["reference_sha256"], result["observations_sha256"]) == self.pins
        assert result["mask_order"] == self.names and result["declared_score"] == self.score
        assert result["membership"] is exact and result["required_clades"] == len(required)
        assert result["distinct_topologies"] == str(count), (path, count, result)
        if required or exact:
            text = "".join(f"{m:x}\n" for m in required)
            assert (path / "conditions.tsv").read_text() == text
        if requested is None:
            requested = result["samples_requested"]
        if seed is not None:
            assert result["seed"] == seed, path
        assert result["samples_requested"] == requested
        assert result["samples"] == (requested if count else 0)
        if not requested:
            return Counter()
        samples = (path / "samples.tsv").read_text().splitlines()
        scores = (path / "scores.tsv").read_text().splitlines()
        assert len(samples) == len(scores) == (requested if count else 0), path
        assert (path / "sample.pb").exists() == bool(samples)
        frequencies = Counter()
        for i, (line, score) in enumerate(zip(samples, scores)):
            index, tokens = line.split("\t")
            assert index == str(i) and score == f"{i}\t{self.score}", (line, score)
            key = tuple(sorted(int(m, 16) for m in tokens.split(","))) if tokens else ()
            assert len(set(key)) == len(key) == self.n - 2
            assert set(required).issubset(key) and self.count(key, exact=True) == 1, (path, key)
            frequencies[key] += 1
            if i == 0:
                self.verify_native(path / "sample.pb", key)
        return frequencies

    def verify_grammar(self, path):
        """Expand each REFINE on its own child labels. Keep d5 split into hierarchies."""
        meta = json.loads((path / "grammar.json").read_bytes())
        assert meta["mask_order"] == self.names
        assert (meta["reference_sha256"], meta["observations_sha256"]) == self.pins
        assert meta["score"] == self.score and meta["global_coverage"] is True
        assert meta["universal_clades"] == len(self.common)
        assert meta["distinct_topologies"] == str(self.total), path
        assert meta["consensus_refinements"] == str(self.consensus), path
        header, *lines = (path / "grammar.tsv").read_text(encoding="ascii").splitlines()
        assert header == "\t".join(("L3G1", str(self.n), *self.pins, str(self.score))), path
        masks, families, used, stars = [], [], set(), []
        ops = Counter()
        edges = 0
        for i, line in enumerate(lines):
            index, op, name, args = line.split("\t")
            mask = int(name, 16)
            assert index == str(i) and mask > 0 and name == f"{mask:x}", line
            ops[op] += 1
            if i < self.n:
                assert op == "leaf" and mask == 1 << i and args == "-", line
                outputs = {()}
                stars.append(1)
            else:
                ids = tuple(map(int, args.split(",")))
                edges += len(ids)
                assert args == ",".join(map(str, ids)) and len(ids) >= 2
                assert len(set(ids)) == len(ids) and all(0 <= j < i for j in ids)
                used.update(ids)
                outputs = set()
                stars.append((sum if op == "choice" else prod)(stars[j] for j in ids))
                if op == "choice":
                    for j in ids:
                        assert masks[j] == mask and outputs.isdisjoint(families[j]), line
                        outputs.update(families[j])
                else:
                    assert op == ("join" if len(ids) == 2 else "refine"), line
                    child_masks = [masks[j] for j in ids]
                    assert sum(child_masks) == mask
                    assert sum(m.bit_count() for m in child_masks) == mask.bit_count()
                    # A JOIN adds just the parent. A REFINE ranges over every binary
                    # tree on its units. With implicit hierarchies it leaves them free.
                    local = [(mask,)]
                    if op == "refine" and self.keys is not None:
                        assert prod(range(3, 2 * len(ids) - 2, 2)) <= self.total
                        local = [tuple(sum(m for j, m in enumerate(child_masks) if s >> j & 1)
                                       for s in clades(t)[1]) for t in trees(len(ids))]
                    for pieces in product(local, *(families[j] for j in ids)):
                        key = tuple(sorted(m for piece in pieces for m in piece))
                        assert key not in outputs
                        outputs.add(key)
            assert outputs and len(outputs) <= self.total, line
            masks.append(mask)
            families.append(outputs)
        assert used == set(range(len(lines) - 1)) and masks[-1] == (1 << self.n) - 1
        assert meta["nodes"] == len(lines) and meta["edges"] == edges
        assert meta["operations"] == {op: ops[op] for op in ("leaf", "choice", "join", "refine")}
        report = path / "RESULT.json"
        if report.is_file():
            result = json.loads(report.read_bytes())
            if result.get("replay") == "all_grammar_stars_sankoff":
                assert result["examined"] == stars[-1]
        if self.keys is not None:
            assert {k[:-1] for k in families[-1]} == self.keys, path
        else:
            classes = [frozenset(k[:-1]) for k in families[-1]]
            self.disjoint(classes)
            # A different factoring is valid iff the two disjoint unions have
            # equal cardinality and their intersection has that cardinality too.
            assert sum(resolutions(self.n, x) for x in classes) == self.total
            assert sum(self.count(x) for x in classes) == self.total
        return ops


def pinned(tag):
    base = PUBLICATION / ("A2-B2" if tag == "d9" else "A3-B3")
    result = json.loads((base / f"{tag}-result.json").read_bytes())
    total, score = int(result["represented_trees"]), result["minimum_changes"]
    pins = result["reference_sha256"], result["observations_sha256"]
    if tag == "d5":
        assert result["all_resolved"] and len(result["covers"]) == 2
        groups = [set(), set()]
        for line in (base / "d5-hierarchy.tsv").read_text().splitlines():
            index, mask = line.split("\t")
            groups[int(index)].add(int(mask, 16))
        family = Family(result["mask_order"], pins, score, groups=groups)
    else:
        dag = json.loads((base / f"{tag}-dag.json").read_bytes())
        assert dag["minimum_changes"] == score and dag["represented_trees"] == str(total)
        assert (dag["reference_sha256"], dag["observations_sha256"]) == pins
        names = dag["mask_order"]
        keys = {k[:-1] for k in expand(dag, names, total)}
        family = Family(names, pins, score, keys=keys)
    assert family.total == total
    return family


def audit(work):
    required = dict(d5=0x1F90000004EFB51000000200000000188864802007AEA0000,
                    d7=0x32, d8=0x32, d9=0x7FFFF)
    for tag, clade in required.items():
        family = pinned(tag)
        ops = family.verify_grammar(work / tag)
        program = work / tag / "grammar.tsv"
        family.verify_query(work / ("count-" + tag), program, requested=64, seed=71)
        query = work / ("query-" + tag)
        draws = family.verify_query(query, program, (clade,), requested=64, seed=101)
        first = (query / "samples.tsv").read_text().splitlines()[0].split("\t")[1]
        member = tuple(int(m, 16) for m in first.split(","))
        assert family.count(member, exact=True) == 1
        family.verify_query(work / ("member-" + tag), program, member, exact=True, requested=0)
        family.verify_query(work / ("empty-" + tag), program, (3, 5), requested=1)
        print(f"{tag} trees={family.total} consensus={family.consensus} "
              f"required={clade:x} selected={family.count((clade,))} draws={draws.total()} "
              f"gates={dict(ops)}", flush=True)


def panel_source(path, n):
    path.write_bytes(literal("A", [(f"s{i:02d}", "A") for i in reversed(range(n))]))
    _, _, names, pins = read_tree(path)
    return names, pins


class Writer:
    """Small hand-authored languages for exercising the reader independently."""

    def __init__(self, n, pins):
        self.lines = ["\t".join(("L3G1", str(n), *pins, "0"))]
        self.masks = [1 << i for i in range(n)]
        self.lines.extend(f"{i}\tleaf\t{m:x}\t-" for i, m in enumerate(self.masks))

    def add(self, op, *ids):
        i = len(self.masks)
        mask = self.masks[ids[0]] if op == "choice" else sum(self.masks[k] for k in ids)
        self.masks.append(mask)
        self.lines.append(f"{i}\t{op}\t{mask:x}\t" + ",".join(map(str, ids)))
        return i

    def text(self):
        return "\n".join(self.lines) + "\n"


def nested(n, pins, overlap, *, unequal=False):
    # With equal partitions, only choices one level down distinguish the
    # languages. Also test a strict refinement on just one side.
    w = Writer(n, pins)

    def alternative(a, b, split=False):
        choices = []
        for tip in (a, b):
            other = w.add("refine", *(i for i in range(4) if i != tip))
            choices.append(w.add("join", tip, other))
        inner = w.add("choice", *choices)
        if split:
            return w.add("join", w.add("join", inner, 4), 5)
        return w.add("join", inner, 4) if n == 5 else w.add("refine", inner, 4, 5)

    w.add("choice", alternative(0, 1), alternative(0 if overlap else 2, 3, unequal))
    return w.text()


def paired(pins, overlap):
    # Each three-tip block separately matches the second alternative. Their
    # joint choice excludes the first pair unless one whole pair is replaced.
    w = Writer(8, pins)
    a = w.add("join", w.add("join", 0, 1), 2)
    b = w.add("join", w.add("join", 3, 4), 5)
    a2 = w.add("join", w.add("join", 0, 2), 1)
    b2 = b if overlap else w.add("join", w.add("join", 3, 5), 4)
    first = w.add("refine", a, b, 6, 7)
    pairs = w.add("choice", w.add("join", a, b2), w.add("join", a2, b))
    w.add("choice", first, w.add("refine", pairs, 6, 7))
    return w.text()


class Suite:
    def __init__(self, tool, work):
        self.tool = tool.resolve(strict=True)
        self.work = work.resolve()
        self.work.mkdir()
        self.produced = self.queried = self.rejected = self.draws = 0

    def query(self, label, family, source, program, required=(), *, exact=False, draws=0):
        out = self.work / label
        args = ["--source", source, "--grammar", program]
        if exact:
            path = self.work / (label + ".txt")
            path.write_text("".join(f"{m:x}\n" for m in required))
            args.extend(["--contains", path])
        else:
            for m in required:
                args.extend(["--require", f"{m:x}"])
        if draws:
            args.extend(["--samples", str(draws), "--seed", "0"])
        invoke(self.tool, "query-grammar", *args, "--out", out)
        invoke(self.tool, "verify-grammar", *args, "--result", out)
        samples = family.verify_query(out, program, required, exact, draws, seed=0 if draws else None)
        self.queried += 1
        self.draws += samples.total()
        if label == "coupled-uniform":
            assert len(samples) == 5 and all(225 <= n <= 405 for n in samples.values()), samples
            self.tamper("verify-grammar", args, out,
                        ("samples.tsv", "scores.tsv", "sample.pb", "RESULT.json"))

    def reject(self, label, source, program, *flags):
        if isinstance(program, str):
            text, program = program, self.work / (label + ".tsv")
            program.write_text(text)
        out = self.work / label
        invoke(self.tool, "query-grammar", "--source", source, "--grammar", program, *flags,
               "--out", out, reject=True)
        assert not (out / "RESULT.json").exists(), out
        self.rejected += 1

    def tamper(self, command, args, folder, files):
        for suffix in files:
            path = folder / suffix
            original = path.read_bytes()
            if suffix.endswith(".json"):
                result = json.loads(original)
                if "examined" in result:
                    result["examined"] -= 1
                else:
                    result["distinct_topologies"] = str(int(result["distinct_topologies"]) + 1)
                changed = (json.dumps(result, separators=(",", ":")) + "\n").encode()
            elif suffix == "grammar.tsv":
                changed = original.replace(b"\tchoice\t", b"\trefine\t", 1)
            else:
                changed = original[original.index(b"\n") + 1:] if suffix.endswith(".tsv") else original[:-1]
            assert original != changed
            path.write_bytes(changed)
            invoke(self.tool, command, *args, "--result", folder, reject=True)
            path.write_bytes(original)
            self.rejected += 1

    def symbolic(self, label, family, source, program, oracle):
        scores = hard_scores(program, oracle)
        reject = any(c != oracle.best for c in scores)
        if label == "triangle":
            assert oracle.best == 5 and scores == [6] and family.total == 3
        if label == "two-stars":
            assert scores == [6, 6] and family.total == 6
        folder = self.work / (label + "-symbolic")
        args = ["--source", source, "--bounded-chart", "--grammar", "--symbolic-replay"]
        invoke(self.tool, "optimal-topologies", *args, "--out", folder, reject=reject)
        if reject:
            assert not (folder / "RESULT.json").exists(), folder
            self.rejected += 1
            return
        invoke(self.tool, "verify-topologies", *args, "--result", folder)
        result = json.loads((folder / "RESULT.json").read_bytes())
        assert result["replay"] == "all_grammar_stars_sankoff" and result["examined"] == len(scores)
        assert result["minimum_changes"] == family.score and result["represented_trees"] == str(family.total)
        family.verify_grammar(folder)
        assert hard_scores(folder / "grammar.tsv", oracle) == scores
        self.produced += 1
        if label == "coupled":
            self.tamper("verify-topologies", args, folder, ("RESULT.json",))
            for missing in ("--grammar", "--bounded-chart"):
                destination = self.work / ("missing" + missing)
                invoke(self.tool, "optimal-topologies", *(v for v in args if v != missing),
                       "--out", destination, reject=True)
                assert not (destination / "RESULT.json").exists()
                self.rejected += 1

    def generate(self, label, columns, *options, reject=False):
        oracle = Oracle(columns)
        source = self.work / (label + ".pb")
        oracle.witness(source)
        folder = self.work / label
        args = ["--source", source, "--grammar", *options]
        invoke(self.tool, "optimal-topologies", *args, "--out", folder, reject=reject)
        if reject:
            assert not (folder / "RESULT.json").exists()
            self.rejected += 1
            return
        invoke(self.tool, "verify-topologies", *args, "--result", folder)
        _, _, names, pins = read_tree(source)
        keys = {k[:-1] for k in oracle.winners}
        family = Family(names, pins, oracle.best, keys=keys)
        ops = family.verify_grammar(folder)
        self.produced += 1
        program = folder / "grammar.tsv"
        self.query(label + "-all", family, source, program, draws=8)
        first = min(keys)
        self.query(label + "-exact", family, source, program, first, exact=True, draws=3)
        if first:
            self.query(label + "-one", family, source, program, first[-1:], draws=5)
        if label == "coupled":
            # The clade 7 is compulsory. Three inside resolutions and three
            # outside resolutions admit only five correlated combinations.
            assert ops["choice"] and (family.total, family.consensus) == (5, 9)
            assert family.count((3,)) and family.count((23,)) and not family.count((3, 23))
            self.query("coupled-uniform", family, source, program, draws=1536)
            self.query("lost-pair", family, source, program, (3, 23), draws=12)
            self.query("present-pair", family, source, program, (6, 23), draws=12)
            self.query("absent", family, source, program, (3, 7, 23), exact=True)
            self.query("incomplete", family, source, program, (7,), exact=True)
            self.query("crossing", family, source, program, (3, 6), draws=4)
            self.tamper("verify-topologies", args, folder, ("grammar.tsv", "grammar.json"))
            self.reject("budget", source, program, "--work", "1")
            self.reject("duplicate-filter", source, program, "--require", "7", "--require", "7")
            self.reject("invalid-filter", source, program, "--require", "1f")
        if label == "factor":
            assert ops["refine"] and family.total == family.consensus == 105
        if label in ("coupled", "factor", "triangle", "two-stars", "stem"):
            self.symbolic(label, family, source, program, oracle)

    def handwritten(self):
        for n in (5, 6):
            source = self.work / f"hand-{n}.pb"
            names, pins = panel_source(source, n)
            text = nested(n, pins, False)
            program = self.work / f"hand-{n}.tsv"
            program.write_text(text)
            keys = {clades(t)[1][:-1] for t in trees(n)}
            keys = {k for k in keys if 15 in k and set(k).intersection((7, 11, 13, 14))}
            assert len(keys) == (12 if n == 5 else 36)
            family = Family(names, pins, 0, keys=keys)
            self.query(f"nested-{n}", family, source, program, draws=64)
            self.query(f"nested-{n}-part", family, source, program, (7, 3), draws=12)
            if n == 6:
                self.query("nested-upper", family, source, program, (31, 7, 3), draws=8)
                program = self.work / "unequal.tsv"
                program.write_text(nested(n, pins, False, unequal=True))
                asymmetric = {k for k in keys if 14 in k or 13 in k or 31 in k}
                assert len(asymmetric) == 24
                family = Family(names, pins, 0, keys=asymmetric)
                self.query("unequal", family, source, program, draws=64)
                self.query("unequal-upper", family, source, program, (47,), draws=16)
                self.reject("unequal-overlap", source, nested(n, pins, True, unequal=True))
            self.reject(f"nested-overlap-{n}", source, nested(n, pins, True))

        source = self.work / "paired.pb"
        names, pins = panel_source(source, 8)
        program = self.work / "paired.tsv"
        program.write_text(paired(pins, False))
        groups = [{7, 56, 3, 24}, {7, 56, 63, 3, 40}, {7, 56, 63, 5, 24}]
        family = Family(names, pins, 0, groups=groups)
        assert family.total == 21 and family.count((63,)) == 9
        self.query("paired", family, source, program, draws=72)
        self.query("paired-part", family, source, program, (63,), draws=48)
        self.query("paired-missing", family, source, program, (5, 40), draws=4)
        self.reject("paired-overlap", source, paired(pins, True))

        source = self.work / "plain.pb"
        _, pins = panel_source(source, 4)
        w = Writer(4, pins)
        ab = w.add("join", 0, 1)
        cd = w.add("join", 2, 3)
        # One shared balanced tree, with different partitions at the root.
        w.add("choice", w.add("refine", ab, 2, 3), w.add("join", ab, cd))
        self.reject("partial-overlap", source, w.text())

        w = Writer(4, pins)
        w.add("refine", 0, 1, 2, 3)
        star = w.text()
        for label, bad in {
            "duplicate-branch": star + "5\tchoice\tf\t4,4\n",
            "unused": star + "5\trefine\tf\t3,2,1,0\n",
            "wrong-pin": star.replace(pins[1], "0" * 64),
            "foreign-leaf": star.replace("leaf\t8", "leaf\t10"),
            "wrong-order": star.replace("0,1,2,3", "0,1,2,4"),
            "duplicate-slot": star.replace("0,1,2,3", "0,1,2,2"),
            "child-range": star.replace("0,1,2,3", "0,1,2,9"),
            "join-width": star.replace("refine", "join"),
            "short-root": star.replace("f\t0,1,2,3", "7\t0,1,2"),
            "noncanonical-mask": star.replace("f\t0,1,2,3", "0f\t0,1,2,3"),
            "noncanonical-id": star.replace("0,1,2,3", "0,01,2,3"),
            "unterminated": star[:-1],
        }.items():
            self.reject(label, source, bad)
        self.reject("wrong-score", source, star.replace("\t0\n", "\t1\n", 1), "--samples", "1")

        n = 65
        source = self.work / "wide.pb"
        names, pins = panel_source(source, n)
        w = Writer(n, pins)
        w.add("refine", *range(n))
        program = self.work / "wide.tsv"
        program.write_text(w.text())
        family = Family(names, pins, 0, groups=[set()])
        self.query("wide-mask", family, source, program, (1 | 1 << 64, 6), draws=5)
        self.reject("wide-limbs", source, program, "--max-limbs", "1")


def small(tool, work):
    suite = Suite(tool, work)
    suite.generate("two", ["ACC"])
    suite.generate("coupled", ["ACCCAA", "AACCCA", "ACCCAA"])
    suite.generate("factor", ["AAAAAA"])
    suite.generate("stem", ["ACGTA", "ACCCC"])
    suite.generate("two-stars", ["ACCAAA", "ACACAA", "ACCACA", "AAACCA"])
    suite.generate("triangle", ["ACCA", "ACAC", "AACC"])
    suite.generate("components", ["ACCAAAA", "ACACAAA", "AAAACCA", "AAAACAC"], "--tight-covers")
    suite.generate("unresolved", ["AACCG", "ACACG"], "--tight-covers", reject=True)
    rng = random.Random(14721)
    for i in range(12):
        n = 3 + i % 3
        columns = ["".join(rng.choices("ACGT"[:2 + i % 3], k=n + 1)) for _ in range(2 + i % 5)]
        suite.generate(f"random-{i}", columns)
    suite.handwritten()
    print(f"Checked {suite.produced} generated grammars, {suite.queried} queries, "
          f"{suite.draws} sampled trees and {suite.rejected} rejection controls")


if __name__ == "__main__":
    if not __debug__ or len(sys.argv) != 3:
        sys.exit(__doc__)
    if sys.argv[1] == "--audit":
        audit(Path(sys.argv[2]))
    else:
        small(Path(sys.argv[1]), Path(sys.argv[2]))
