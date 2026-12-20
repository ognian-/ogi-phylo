#!/usr/bin/env python3
"""Compare symbolic unions with all rooted binary trees on the original named tips.

Run python3 -B tests/topology_family/refinements.py LARCH3 NEW_WORK_DIR.
"""

import json
import random
import runpy
import sys
from collections import Counter
from functools import cache
from hashlib import sha256
from math import prod
from pathlib import Path

from count import protobuf
from optimal import DNA, clades, field, invoke, literal, trees


TESTS = Path(__file__).resolve().parents[1]
WIRE = runpy.run_path(str(TESTS / "app368/io_cli_oracle.py"))
PINS = runpy.run_path(str(TESTS / "topology_bound/repl.py"))["reference_and_observations_pin"]


@cache
def universe(n):
    # The independent insertion oracle includes the full root in its key.
    result = {frozenset(clades(t)[1][:-1]): t for t in trees(n)}
    assert len(result) == prod(range(1, 2 * n - 2, 2))
    return result


def width(n, required):
    """Count maximal strict subclades of every constrained split, including tips."""
    parts = required | {1 << i for i in range(n)}
    whole = (1 << n) - 1
    parents = Counter(min(b for b in required | {whole} if a != b and a & b == a) for a in parts)
    return max(parents.values())


def masks(text):
    values = [int(x, 16) for x in text.split(",")] if text else []
    assert len(set(values)) == len(values) and text == ",".join(f"{m:x}" for m in values)
    return frozenset(values)


def indexed(path):
    rows = []
    for i, line in enumerate(path.read_text().splitlines()):
        index, rest = line.split("\t", 1)
        assert index == str(i), (path, line)
        rows.append(rest)
    return rows


class Panel:
    def __init__(self, reference, rows):
        self.ref = reference
        self.rows = rows
        self.n = len(rows)
        self.names = sorted(["z", "a", "sample2", "A", "sample10", "β"][:self.n])
        self.manifest = dict(identity_hex=b"tiny-family".hex(), reference=reference, names=self.names,
                             masks=[[1 << DNA.index(base) for base in row] for row in rows])
        deviations = {name.encode(): [(i, 1 << DNA.index(b))
                                      for i, (a, b) in enumerate(zip(reference, row), 1) if a != b]
                      for name, row in zip(self.names, rows)}
        self.ref_pin, self.obs_pin = PINS(deviations, reference.encode(), b"tiny-family")

    def witness(self, keep=(), *, tree=None, stem=False, ambiguous=False):
        """Mutate selected internal edges, leaving other resolutions free to contract."""
        keep = frozenset(keep)
        if tree is None:
            tree = next(t for key, t in universe(self.n).items() if keep <= key)
        assert keep <= set(clades(tree)[1][:-1])
        nodes, edges = [field(2, field(1, 0))], []
        changes = 0

        def emit(t, parent, side, old):
            nonlocal changes
            v = len(nodes)
            node = field(1, v)
            if isinstance(t, int):
                row = self.rows[t]
                node += field(2, self.names[t].encode())
            else:
                change = stem if parent == 0 else clades(t)[0] in keep
                row = DNA[(DNA.index(old[0]) + 1) % 4] + old[1:] if change else old
            nodes.append(field(2, node))
            edge = field(1, len(edges)) + field(2, parent) + field(3, side) + field(4, v)
            for i, (a, b) in enumerate(zip(old, row), 1):
                if a != b:
                    alleles = bytes([DNA.index(b)])
                    if ambiguous and t == 0 and i == 1:
                        alleles += bytes([(DNA.index(b) + 1) % 4])
                    mutation = field(1, i) + field(2, DNA.index(a)) + field(3, alleles)
                    edge += field(5, mutation)
                    changes += 1
            edges.append(field(1, edge))
            if isinstance(t, tuple):
                for slot, child in enumerate(reversed(t)):
                    emit(child, v, slot, row)

        emit(tree, 0, 0, self.ref)
        data = b"".join(edges + nodes + [field(3, b"tiny-family"), field(4, self.ref.encode())])
        return data, keep, changes

    def check_export(self, path, key, score):
        data = path.read_bytes()
        parsed = WIRE["decode"](data, self.manifest)

        def binary(t):
            return t if isinstance(t, int) else tuple(map(binary, t))

        assert frozenset(clades(binary(parsed))[1][:-1]) == key
        fields = WIRE["fields"]
        assert sum(tag == 5 for k, edge in fields(data) if k == 1
                   for tag, _ in fields(edge, edge=True)) == score


class Suite:
    def __init__(self, tool, work):
        self.tool = tool.resolve(strict=True)
        self.work = work.resolve()
        self.work.mkdir()
        self.runs = self.samples = 0

    def inputs(self, label, witnesses):
        args = []
        for i, (data, _, _) in enumerate(witnesses):
            path = self.work / f"{label}-{i}.pb"
            path.write_bytes(data)
            args.extend(["--union" if i else "--source", path])
        return args

    def solve(self, name, args, reject=False):
        out = self.work / name
        invoke(self.tool, "symbolic-topologies", *args, "--out", out, reject=reject)
        if reject:
            assert not (out / "RESULT.json").exists(), out
            return
        invoke(self.tool, "verify-symbolic", *args, "--result", out)
        self.runs += 1
        return out, json.loads((out / "RESULT.json").read_bytes())

    def check(self, label, panel, witnesses, required=(), *, exact=False, draws=8, seed=13):
        args = self.inputs(label, witnesses)
        filters = "".join(f"{m:x}\n" for m in required)
        if exact:
            path = self.work / f"{label}.txt"
            path.write_text(filters)
            args.extend(["--contains", path])
        else:
            for m in required:
                args.extend(["--require", f"{m:x}"])
        if draws:
            args.extend(["--samples", str(draws), "--seed", str(seed)])
        out, result = self.solve(label, args)
        trees_by_key = universe(panel.n)
        query = frozenset(required)
        allowed = {k for k in trees_by_key if (query == k if exact else query <= k)}
        families = [{k for k in allowed if keep <= k} for _, keep, _ in witnesses]
        union = set.union(*families)
        intersections = [set.intersection(*(f for i, f in enumerate(families) if s >> i & 1))
                         for s in range(1, 1 << len(families))]
        expected = dict(schema="larch3.symbolic-refinements.v1", complete=True, global_coverage=False,
                        scope="binary_refinements_of_contracted_witnesses", mask_order=panel.names,
                        leaves=panel.n, conditions=len(query), exact_membership=exact,
                        reference_sha256=panel.ref_pin, observations_sha256=panel.obs_pin,
                        source_sha256=sha256(witnesses[0][0]).hexdigest(), samples_requested=draws,
                        samples=draws if union else 0, distinct_topologies=str(len(union)),
                        sum_with_multiplicity=str(sum(map(len, families))),
                        intersection_counts=[str(len(f)) for f in intersections])
        if draws:
            expected["seed"] = seed
        for key, value in expected.items():
            assert result[key] == value, (out, key, result[key], value)
        assert (out / "conditions.tsv").read_text() == filters
        assert list(map(masks, indexed(out / "hierarchy.tsv"))) == [w[1] for w in witnesses]
        assert len(result["witnesses"]) == len(families)
        for i, ((data, keep, score), family) in enumerate(zip(witnesses, families)):
            row = result["witnesses"][i]
            assert row["score"] == score and row["sha256"] == sha256(data).hexdigest(), (out, i)
            assert row["required_clades"] == len(keep) and row["trees"] == str(len(family))
            assert row["max_arity"] == (width(panel.n, keep | query) if family else 0), (out, row)

        for file in ("samples.tsv", "scores.tsv"):
            assert (out / file).exists() == bool(draws)
        assert (out / "sample.pb").exists() == bool(result["samples"])
        samples = indexed(out / "samples.tsv") if draws else []
        scores = indexed(out / "scores.tsv") if draws else []
        assert len(samples) == len(scores) == result["samples"]
        seen, costs, proposals = Counter(), {}, 0
        for i, (tree, receipt) in enumerate(zip(samples, scores)):
            key = masks(tree)
            assert key in union, (out, i, key)
            owner, score, tries = map(int, receipt.split("\t"))
            assert owner == next(j for j, f in enumerate(families) if key in f)
            if key not in costs:
                costs[key] = WIRE["score"](trees_by_key[key], panel.manifest)[0]
            assert costs[key] == score <= witnesses[owner][2], (out, i, score, costs[key])
            if not i:
                panel.check_export(out / "sample.pb", key, score)
            assert tries > 0
            proposals += tries
            seen[key] += 1
        assert result["proposals"] == proposals
        if union and len(union) == sum(map(len, families)):
            assert proposals == draws
        self.samples += len(samples)
        return out, args, seen, proposals


def controls(suite):
    p = Panel("AC", ["CA", "CG", "GC", "GA"])
    ab, cd, ac = p.witness([3]), p.witness([12], stem=True), p.witness([5])
    # Each cherry has three refinements. Their intersection contains one tree.
    out, args, seen, tries = suite.check("overlap", p, [ab, cd], draws=2048, seed=0)
    assert len(seen) == 5 and 2048 < tries < 2900
    assert all(320 <= k <= 500 for k in seen.values()), seen
    for name in ("RESULT.json", "hierarchy.tsv", "conditions.tsv", "samples.tsv", "scores.tsv", "sample.pb"):
        path = out / name
        original = path.read_bytes()
        if name == "RESULT.json":
            changed = original.replace(b'"distinct_topologies":"5"', b'"distinct_topologies":"6"')
        else:
            changed = original[:-1] if original else b"3\n"
        assert original != changed
        path.write_bytes(changed)
        invoke(suite.tool, "verify-symbolic", *args, "--result", out, reject=True)
        path.write_bytes(original)
    invoke(suite.tool, "verify-symbolic", *args[:-1], "1", "--result", out, reject=True)
    invoke(suite.tool, "verify-symbolic", *args[:2], *args[4:], "--result", out, reject=True)

    suite.check("conflict", p, [ab, ac])
    suite.check("disjoint", p, [ab, ac], [12])
    suite.check("covered", p, [ab, cd, ab, ac, cd, ac, ab, p.witness()], draws=40)
    _, _, _, tries = suite.check("duplicates", p, [ab] * 8, draws=64)
    assert tries > 64
    suite.check("nested", p, [p.witness([3, 7]), ab, cd], [7, 3])
    suite.check("crossing", p, [p.witness()], [3, 5])
    suite.check("incompatible", p, [ab], [5])
    suite.check("exact", p, [cd, ab], [12, 3], exact=True)
    suite.check("exact-miss", p, [ac], [3, 12], exact=True)
    suite.check("exact-partial", p, [ab], [3], exact=True)
    suite.check("exact-crossing", p, [ab], [3, 5], exact=True)
    suite.check("exact-empty", p, [ab], exact=True)
    two = Panel("A", ["C", "C"])
    suite.check("two", two, [two.witness(stem=True)], exact=True)
    constant = Panel("A", ["C"] * 6)
    star = literal("A", [(name, "C") for name in constant.names], root="C"), frozenset(), 1
    suite.check("ua-star", constant, [star], draws=16)
    suite.check("no-draws", constant, [star], draws=0)


def randomized(suite):
    rng = random.Random(34992)
    for n in range(3, 7):
        for trial in range(8):
            columns = rng.randrange(1, 7)
            rows = ["".join(rng.choices(DNA, k=columns)) for _ in range(n + 1)]
            p = Panel(rows[0], rows[1:])
            witnesses = []
            for _ in range(rng.randint(1, 5)):
                tree = rng.choice(trees(n))
                keep = [m for m in clades(tree)[1][:-1] if rng.randrange(2)]
                witnesses.append(p.witness(keep, tree=tree, stem=bool(rng.randrange(2))))
            target = list(clades(rng.choice(trees(n)))[1][:-1])
            rng.shuffle(target)
            exact = trial == 7
            required = target if exact else target[:rng.randrange(n - 1) if trial % 2 else 0]
            suite.check(f"random-{n}-{trial}", p, witnesses, required, exact=exact,
                        draws=12, seed=rng.getrandbits(64))


def reject(suite):
    p = Panel("A", ["C", "C", "G", "A"])
    source = p.witness([3])
    args = suite.inputs("bad", [source])
    for i, token in enumerate(("0", "03", "1", "f", "F", "x", "10")):
        suite.solve(f"mask-{i}", [*args, "--require", token], reject=True)
    duplicate = suite.work / "duplicate.txt"
    duplicate.write_text("3\n3\n")
    for label, flags in {
        "duplicate-mask": ["--require", "3", "--require", "3"],
        "duplicate-file": ["--contains", duplicate],
        "mixed": ["--contains", duplicate, "--require", "3"],
        "work": ["--work", "1"],
        "seed": ["--seed", "0"],
        "ninth": ["--union", args[1]] * 8,
    }.items():
        suite.solve(label, args + flags, reject=True)
    wrong = Panel("A", ["G", "C", "G", "A"]).witness()
    suite.solve("changed-tips", suite.inputs("changed", [source, wrong]), reject=True)
    wrong = Panel("C", p.rows).witness()
    suite.solve("changed-ref", suite.inputs("ref", [source, wrong]), reject=True)
    names = {0: b"A", 1: b"B", 2: b"C"}
    for label, data in {
        "empty": b"",
        "truncated": source[0][:-1],
        "ambiguous": p.witness(ambiguous=True)[0],
        "unnamed": literal("A", [("", "A"), ("b", "A")]),
        "aliases": literal("A", [("a", "C"), ("a", "A")]),
        "unary": literal("A", [("a", "A")]),
        "dag": protobuf(names, {3: ((0,), (1,), (2,)), 4: ((0,), (1,), (2,)), 5: ((3, 4),)}),
    }.items():
        path = suite.work / f"{label}.pb"
        path.write_bytes(data)
        suite.solve(label, ["--source", path], reject=True)


def large(suite):
    # Pairing the lowest and highest named ranks spans two mask words and
    # leaves 64 exchangeable units. Its count exceeds the native word size.
    tips = [(f"tip{i:02d}", "A") for i in range(65)]
    path = suite.work / "wide.pb"
    path.write_bytes(literal("A", tips))
    pair = 1 | (1 << 64)
    args = ["--source", path, "--require", f"{pair:x}", "--samples", "4", "--seed", "17"]
    out, result = suite.solve("wide", args)
    assert result["distinct_topologies"] == str(prod(range(1, 126, 2)))
    assert result["witnesses"][0]["max_arity"] == 64
    assert indexed(out / "scores.tsv") == ["0\t0\t1"] * 4
    for line in indexed(out / "samples.tsv"):
        key = masks(line)
        assert len(key) == 63 and pair in key
        assert all(1 < m.bit_count() < 65 and m < (1 << 65) for m in key)
        assert all(a & b in (0, a, b) for a in key for b in key)
    suite.solve("limbs", [*args, "--max-limbs", "1"], reject=True)


if __name__ == "__main__":
    if not __debug__ or len(sys.argv) != 3:
        sys.exit("usage: python3 -B tests/topology_family/refinements.py LARCH3 NEW_WORK_DIR")
    run = Suite(Path(sys.argv[1]), Path(sys.argv[2]))
    controls(run)
    randomized(run)
    reject(run)
    large(run)
    print(f"Checked {run.runs} symbolic unions including {run.samples} tiny sampled trees and rejection controls")
