"""Small exact, sign, resource and stale-receipt controls for A19.1."""
from argparse import ArgumentParser
import json
from math import prod
from pathlib import Path
from random import Random
from shutil import copytree
import subprocess

from independent import solve, sankoff
from a19_chai import check, execute, read, result, table
from a19_chai_audit import audit, refinements, replay, score, tree


def source(path, ref, rows, order=None):
    """Cold arbitrary ladder with the reference at every internal vertex."""
    order = range(len(rows)) if order is None else order
    labels = [f"t{i}" for i in order]
    data = {f"t{i}": ["ACGT".index(v) for v in x] for i, x in enumerate(rows)}
    root = labels[0]
    for v in labels[1:]:
        root = (root, v)
        data[root] = ["ACGT".index(v) for v in ref]
    replay.bound["encode_source"](path, ref.encode(), [(root, data)])


def run(tool, scope, out, root):
    root.mkdir(exist_ok=False)
    checks = []

    def store(name, verdict, minimum="-", count="-", note="-"):
        print(name, verdict, minimum, count, note, flush=True)
        checks.append((name, verdict, minimum, count, note))
        table(root/"chai-controls.tsv", "control verdict minimum count detail", checks)

    def positive(name, ref, rows, *, partition=None, order=None, large=False, full=True):
        folder = root/name
        folder.mkdir()
        path = folder/"source.pb"
        source(path, ref, rows, order)
        args = ["--equal-partitions"]
        if partition:
            table(folder/"input.tsv", "left_hex right_hex", [(hex(partition), hex(((1 << len(ref))-1) ^ partition))])
            args.extend(["--partitions", folder/"input.tsv"])
        execute(tool, path, folder/"result", args)
        v = result(folder/"result")
        minimum, count = v["minimum_changes"], int(v["represented_trees"])
        if large:
            expected = prod(range(1, 2*len(rows)-2, 2))
            check(len(set([ref, *rows])) == 1 and count == expected and not v["physical_witness"] and
                  minimum == 0 and not (folder/"result/sample.pb").exists(), "wide residual plan")
        elif not v["physical_witness"]:
            cols = [tuple(1 << "ACGT".index(x) for x in col) for col in zip(ref, *rows, strict=True)]
            optimum, candidates, _, _ = solve(len(rows), cols, [(1 << len(rows))-1], minimum)
            sankoff(len(rows), cols, [], candidates, minimum)
            check(optimum == minimum and len(candidates) == count, "fallback chart")
        else:
            obs = tree(path)
            _, winners = audit(obs, folder/"result")
            if full:
                costs = {t: score(obs[1], ref, t) for t in refinements(len(rows), frozenset())}
                check(min(costs.values()) == minimum and {t for t, c in costs.items() if c == minimum} == winners,
                      "unrestricted comparison")
        store(name, "verified", minimum, count, v["bridge_arity"])
        return v

    positive("distinct-ua", "TT", ["AA", "AC", "CC"])
    positive("duplicate-observations", "AA", ["AA", "AA", "CA", "CA", "AC"])
    positive("invariant-star", "AAA", ["AAA"]*6)
    positive("wide-star", "AAA", ["AAA"]*65, large=True)
    positive("missing-state-connected", "AAA", ["AAA", "ACA", "CCA", "CCA"], partition=3)
    positive("base-four", "AA", ["AA", "CA", "GA", "TA", "TA"])
    positive("coordinate-64", "A"*64, ["A"*64, "A"*63+"C", "T"+"A"*63, "A"*64],
             partition=(1 << 32)-1)
    cube = [a+b+"A" for a in "ACGT" for b in "AC"]
    stats = positive("spanning-cap", "AAA", cube, partition=3, full=False)
    p = read(root/"spanning-cap/result/projections.tsv")[0]
    check(int(p["tree_count"]) > 1024 and p["enumerated"] == "0" and stats["forced_clades"] == 0,
          "partial projection used")
    # Keep names fixed and alter source topology, serialization order and sites.
    fasta = (scope/"chai/p4/clean.fasta").read_text().splitlines()
    rng = Random(1977)
    perm = list(range(len(fasta[1])))
    rng.shuffle(perm)
    rows = ["".join(x[j] for j in perm) for x in fasta[1::2]]
    order = list(range(len(rows)))
    rng.shuffle(order)
    v = positive("permuted", rows[0], rows, order=order, full=False)
    check(v["minimum_changes"] == 29 and v["represented_trees"] == "1", "permuted control")

    def reject(name, path, args=(), *, verify=None, code=2):
        destination = root/name if verify is None else verify
        verb = "optimal-topologies" if verify is None else "verify-topologies"
        cmd = [tool, verb, "--source", path, "--equal-partitions", *args,
               "--out" if verify is None else "--result", destination]
        proc = subprocess.run(cmd, capture_output=True, timeout=30)
        check(proc.returncode == code, f"expected rejection of {name} with {code}, got {proc.returncode}")
        status = json.loads(proc.stderr)
        check(not status["complete"], "unexpected complete negative")
        if verify is None:
            check(not destination.exists() and not list(root.glob(name + ".tmp.*")), "partial result published")
        store(name, "rejected", note=status["error"])

    path = root/"missing-state-connected/source.pb"
    for label, bad in [
        ("overlap", [(3, 5)]),
        ("omission", [(1, 2)]),
        ("repeated", [(3, 4), (4, 3)]),
        ("foreign-column", [(7, 8)]),
    ]:
        request = root/f"{label}.tsv"
        table(request, "left_hex right_hex", [(hex(a), hex(b)) for a, b in bad])
        reject(label, path, ["--partitions", request])
    missing = root/"disconnected.pb"
    source(missing, "AAA", ["AAA", "CCA", "CCA"])
    reject("disconnected", missing, ["--partitions", root/"missing-state-connected/input.tsv"])
    crossed = root/"crossing.pb"
    source(crossed, "AA", ["AA", "AC", "CA", "CC"])
    reject("incompatible-cuts", crossed)
    native = scope/"chai/p3/founder.pb"
    request = out/"requests/p3.base.tsv"
    flags = ["--partitions", request]
    target = out/"base/p3"
    for label, filename, change in (
        ("changed-floor", "RESULT.json", lambda s: s.replace(b'"lower_bound":13', b'"lower_bound":14')),
        ("invented-clade", "bridges.tsv", lambda s: s + b"0\t0\tac\n"),
        ("stale-mask", "partitions.tsv", lambda s: s.replace(b"0xce", b"0xcf", 1)),
        ("lost-option", "options.tsv", lambda s: s[:s.rindex(b"\n", 0, -1)+1]),
        ("missing-resolution", "resolutions.tsv", lambda s: s[:s.rindex(b"\n", 0, -1)+1]),
        ("bad-sample", "sample.pb", lambda s: s[:-1]),
    ):
        folder = root/label
        copytree(target, folder)
        f = folder/filename
        before = f.read_bytes()
        after = change(before)
        check(before != after, "ineffective mutation")
        f.write_bytes(after)
        reject(label, native, flags, verify=folder)
    reject("foreign-source", scope/"chai/p4/founder.pb", flags, verify=target)
    reject("foreign-request", native, ["--partitions", out/"requests/p3.pilot-3771.tsv"], verify=target)
    first = next(int(r["work"]) for r in read(out/"chai-metrics.tsv") if r["sample"] == "p3" and
                 r["arm"] == "base" and r["operation"] == "optimal-topologies")
    reject("early-stop", native, [*flags, "--work", "1"], code=3)
    reject("late-stop", native, [*flags, "--work", str(first-1)], code=3)
    reject("memory-stop", scope/"chai/p11/founder.pb", ["--memory-mib", "1"], code=3)


if __name__ == "__main__":
    cli = ArgumentParser(description=__doc__)
    cli.add_argument("tool", type=Path)
    cli.add_argument("scope", type=Path)
    cli.add_argument("run", type=Path)
    cli.add_argument("output", type=Path)
    args = cli.parse_args()
    run(args.tool, args.scope, args.run, args.output)
