"""Generate paired physical donor actions and exact finite costs.

OUT generate writes pilot, training and held prefixes and candidate literal
files. The continuation is generated independently after each action menu.
OUT verify replays the finite oracle without regenerating or fitting policies.
"""

import argparse
import json
import random
import sys
from concurrent.futures import ProcessPoolExecutor
from itertools import product
from pathlib import Path

import frontier_trials as f
import numpy as np
from overlap_trials import check, same, sha

COUNT = {"pilot": 4, "train": 80, "test": 60}
SEED = 7719301
PREFIX = f.DONORS[:4]
PACKS = ("packed", "split", "graft")


def data(case):
    return f.data(f"literal-{SEED}/{case}")


def lineage(case):
    return f.identities(data(case))[1]


def rng(case, role):
    return random.Random(f"literal-{SEED}/{role}/{case}")


def stage(x, costs, t):
    ids = list(range(t + 2))
    names = f.names(x)
    contacts, installed = f.menu(x, ids)
    keys = [names[s] for s in contacts]
    public = {names[s] for s in installed}
    roots = [f.root_price(r, d, keys, public) for r, d in enumerate(costs)]
    return {
        "input": ids,
        "contacts": contacts,
        "installed": installed,
        "slot": [s.rsplit("/", 1)[0] for s in contacts],
        "roots": roots,
        **f.envelope(roots, len(keys)),
    }


def assignment(x, r, bits, graft=None):
    """Unit-cost Sankoff with a fixed UA. Optional fixed internal root label."""
    tree = f.tree(x, r, bits)
    dna = np.frombuffer(b"ACGT", dtype=np.uint8)

    def row(s):
        return np.frombuffer(s.encode(), dtype=np.uint8)[:, None] != dna

    ua = row(x["reference"])
    costs = {}

    def inside(t):
        if isinstance(t, str):
            v = row(x["leaves"][t]).astype(np.int32) * 1000
        else:
            v = sum(inside(c) for c in t)
        costs[t] = v
        return np.minimum(v, v.min(axis=1, keepdims=True) + 1)

    inside(tree)
    states = {}

    def trace(t, parent):
        q = costs[t] + (np.arange(4)[None, :] != parent[:, None])
        chosen = (4 * q + (np.arange(4)[None, :] != parent[:, None])).argmin(axis=1)
        if t == tree and graft is not None:
            chosen = graft
        states[t] = chosen
        if isinstance(t, tuple):
            for c in t:
                trace(c, chosen)

    trace(tree, ua.argmin(axis=1))
    top = states[tree]
    total = int((costs[tree] + ua)[np.arange(len(top)), top].sum())
    return tree, states, top, total


def closure(costs, donors):
    """Independent alias support for this family. Within a top realization
    every bit supplied by any literal can be chosen independently.
    """
    aliases = {}
    for r, bits, top, _ in donors:
        aliases.setdefault((r, top.tobytes()), []).append(bits)
    trees = set()
    for (r, _), rows in aliases.items():
        fixed = rows[0]
        free = 0
        for b in rows:
            free |= b ^ fixed
        current = free
        while True:
            trees.add((r, fixed ^ current))
            if current == 0:
                break
            current = (current - 1) & free
    return min(costs[r][b] for r, b in trees), len(trees), len(aliases)


def select(case, stages):
    """One anchor and three distinct same-root partners plus a cross-root control."""
    before, current = stages[-2:]
    names = current["contacts"]
    rng0 = rng(case, "selection")
    candidates = sorted(set(names) & set(before["contacts"]))
    x = rng0.choice(candidates)
    others = [s for s in names if s != x and s[0] == x[0]]
    cross = [s for s in names if s[0] != x[0]]
    rng0.shuffle(others)
    rng0.shuffle(cross)

    def best(s, options):
        c = s["contacts"]
        i = c.index(x)
        p = {(a, b): v for a, b, v in s["pairs"]}
        return min(
            (y for y in options if y in c),
            key=lambda y: p[tuple(sorted((i, c.index(y))))],
        )

    a = best(current, others)
    others.remove(a)
    b = best(before, others)
    others.remove(b)
    return x, [a, b, rng0.choice(others)], best(current, cross)


def make(job):
    if str(f.TESTS) not in sys.path:
        sys.path.insert(0, str(f.TESTS))
    from repl import encode_source

    out, case = job
    base = out / "inputs" / case
    base.mkdir(exist_ok=True, parents=True)
    x = data(case)
    names = f.names(x)
    costs = f.scores(x)
    stages = [stage(x, costs, t) for t in range(3)]

    def emit(name, r, bits, graft=None):
        shape, states, top, total = assignment(x, r, bits, graft)
        check(
            total >= costs[r][bits] and (graft is not None or total == costs[r][bits]),
            "assignment cost",
        )
        p = base / f"{name}.pb"
        check(not p.exists(), str(p))
        encode_source(
            p,
            x["reference"].encode(),
            [(shape, {n: s.tolist() for n, s in states.items()})],
        )
        return str(p.relative_to(out)), (r, bits, top, total)

    prefix = []
    old = []
    mode = int(case.split("-")[-1]) % 4
    for j, (r, bits) in enumerate(PREFIX):
        graft = old[r][2] if j >= 2 and mode & (1 << r) else None
        name, lit = emit(j, r, bits, graft)
        prefix.append(name)
        old.append(lit)
    b, n0, k0 = closure(costs, old)
    x0, ys, z = select(case, stages)
    menu = []
    post = []

    def candidate(label, pack, marks):
        files = []
        donors = []
        pieces = (
            [[m] for m in marks]
            if pack in ("split", "cross")
            else ([marks] if marks else [])
        )
        for j, part in enumerate(pieces):
            r = names[part[0]][0]
            bits = PREFIX[r][1]
            for m in part:
                parent, i, k = names[m]
                check(parent == r, "incoherent root")
                bits = (bits & ~(1 << i)) | (k << i)
            path, lit = emit(
                f"{label}-{j}", r, bits, old[r][2] if pack == "graft" else None
            )
            files.append(path)
            donors.append(lit)
        chart, n, k = closure(costs, old + donors)
        all_folded = [(r, bits, np.array([0]), v) for r, bits, _, v in old + donors]
        folded = closure(costs, all_folded)[0]
        distances = [
            min(int((a != top).sum()) for q, _, a, _ in old if q == r)
            for r, _, top, _ in donors
        ]
        features = {
            "literal": min((v for _, _, _, v in donors), default=b),
            "donor_count": len(donors),
            "root_hamming": sum(distances),
            "root_matches": distances.count(0),
            "top_aliases": k,
            "support_size": n,
            "new_support": n - n0,
            "new_aliases": k - k0,
            "assignment_excess": sum(v - costs[r][bits] for r, bits, _, v in donors),
        }
        check(folded <= chart <= b, "alias sandwich")
        menu.append(
            {
                "id": label,
                "pack": pack,
                "anchor": marks[0] if marks else None,
                "partner": marks[1] if len(marks) > 1 else None,
                "root": marks[0][0] if marks else None,
                "installed": marks,
                "paths": files,
                "features": features,
                "physical": {"before": b, "after": chart, "folded": folded},
            }
        )
        post.append(old + donors)

    candidate("hold", "hold", [])
    candidate("anchor", "anchor", [x0])
    for i, y in enumerate(ys):
        for pack in PACKS:
            candidate(f"{i}-{pack}", pack, [x0, y])
    candidate("cross", "cross", [x0, z])
    # Isolate all continuation information from the preceding action menu.
    nxt = rng(case, "continuation")
    r = nxt.randrange(2)
    bits = PREFIX[r][1]
    pool = [s for s in stages[-1]["contacts"] if names[s][0] == r]
    for s in nxt.sample(pool, 2):
        bits ^= 1 << names[s][1]
    _, arrival = emit(4, r, bits, old[r][2] if nxt.randrange(2) else None)
    future = [
        {"id": entry["id"], "physical": closure(costs, q + [arrival])[0]}
        for entry, q in zip(menu, post, strict=True)
    ]
    return {
        "case": case,
        "split": case.split("-")[0],
        "stages": stages,
        "prefix": prefix,
        "candidates": menu,
    }, {"case": case, "next": future}


def generate(out, workers):
    out.mkdir(exist_ok=True, parents=True)
    with ProcessPoolExecutor(max_workers=workers) as pool:
        for split, n in COUNT.items():
            jobs = [(out, f"{split}-{j:03}") for j in range(n)]
            rows = list(pool.map(make, jobs))
            for k, name in enumerate((split, split + "-next")):
                path = out / (name + ".jsonl")
                same(
                    path,
                    "".join(
                        json.dumps(r[k], separators=(",", ":")) + "\n" for r in rows
                    ),
                )
                print(name, sha(path), flush=True)
    same(out / "series.jsonl", "".join((out / f"{s}.jsonl").read_text() for s in COUNT))


NATIVE = "d7469a11b115a94ed2fb960e003a141fa8750a9938d23d59479e4b509767e200"


def records(path):
    return [json.loads(line) for line in path.read_text().splitlines()]


def capture(job):
    """Initial access tables for each prefix. Full action checks for pilots only."""
    import subprocess
    import tempfile
    from shutil import copyfile

    out, exe, row = job
    case = row["case"]
    dest = out / "checks" / case
    dest.mkdir(exist_ok=True, parents=True)
    jobs = [(str(t), row["prefix"][: 2 + t]) for t in range(3)]
    if row["split"] == "pilot":
        jobs.extend(
            (c["id"], row["prefix"] + c["paths"] + [f"inputs/{case}/4.pb"])
            for c in row["candidates"]
        )
    for label, paths in jobs:
        path = dest / f"{label}.json"
        if path.exists():
            continue
        with tempfile.TemporaryDirectory() as tmp:
            dst = Path(tmp) / "run"
            cmd = [
                exe,
                "joint",
                "--shared-grammar",
                "--source",
                out / paths[0],
                "--out",
                dst,
            ]
            for p in paths[1:]:
                cmd.extend(["--donor", out / p])
            run = subprocess.run(
                cmd + f.SETTINGS, capture_output=True, check=False, timeout=60
            )
            check(run.returncode in (0, 3), (case, label, run.stderr[:300]))
            copyfile(dst / "LEDGER.jsonl", dest / f"{label}.jsonl")
            copyfile(dst / "access-000000.json", path)
    return case


def native(out, exe, jobs):
    check(sha(exe) == NATIVE, "native binary mismatch")
    with ProcessPoolExecutor(max_workers=jobs) as pool:
        for i, k in enumerate(
            pool.map(capture, [(out, exe, r) for r in records(out / "series.jsonl")])
        ):
            if not i % 20:
                print(i, k, flush=True)
    check(sha(exe) == NATIVE, "native binary mismatch")


def physical_literal(path, x, observations):
    """Read the actual emitted topology and top genome, independent of the bit schedule."""
    from replay import native as load
    from replay import parse_tree

    graph = load(path)
    leaves, children, ua, total, _ = parse_tree(graph, literal=True)
    check(
        graph.reference == x["reference"].encode() and leaves == observations,
        "physical observations",
    )
    (top,) = children[ua]

    def branch(v):
        return (
            tuple(branch(w) for w in children[v])
            if children[v]
            else graph.names[v].decode()
        )

    tree = branch(top)
    r = next(i for i in range(2) if tree[-2:] == tuple(map(tuple, x["anchors"][i])))
    bits = sum(1 << i for i in range(f.N) if tree[i][1] == x["groups"][i][1])
    check(tree == f.tree(x, r, bits), "unrecognized topology")
    (changes,) = [v for p, _, q, v in graph.edges if p == ua and q == top]
    genome = bytearray(graph.reference)
    for position, mask in changes:
        genome[position - 1] = f.DNA[mask.bit_length() - 1]
    return (r, bits, bytes(genome), total)


def support(rows, fold=False):
    """Enumerate a Cartesian product at each physical parent, deduplicating final trees."""
    slots = {}
    for r, bits, top, _ in rows:
        key = r, None if fold else top
        bag = slots.setdefault(key, [set() for _ in range(f.N)])
        for i, col in enumerate(bag):
            col.add(bits & (1 << i))
    trees = {(r, sum(b)) for (r, _), bag in slots.items() for b in product(*bag)}
    return trees, len(slots)


def commitments(folder, label, pins):
    docs = records(folder / f"{label}.jsonl")
    profiles = [
        d for d in docs if d["event"] == "profile" and d["kind"] in ("founder", "donor")
    ]
    check(
        all(
            d["tree"] and (d["reference_sha256"], d["observations_sha256"]) == pins
            for d in profiles
        ),
        "native basis",
    )
    commits = [d for d in docs if d["event"] == "commit"]
    check(len(commits) == len(profiles), "incomplete admissions")
    (event,) = [d for d in docs if d["event"] == "access" and d["stage"] == "before"]
    check(
        event["complete"] and not event["screened"] and event["mode"] == "observe",
        "native access",
    )
    return commits, profiles, event


def verify_row(job):
    """Reconstruct physical supports from the emitted bytes. Held continuations are excluded."""
    if str(f.TESTS) not in sys.path:
        sys.path.insert(0, str(f.TESTS))
    from repl import bound

    out, row, future = job
    case = row["case"]
    logs = out / "checks" / case
    x = data(case)
    costs = f.scores(x)
    reference = x["reference"].encode()
    observations = bound["sparse_rows"](
        reference, {k: v.encode() for k, v in x["leaves"].items()}
    )
    pins = bound["reference_and_observations_pin"](
        observations, reference, bound["FIXTURE_REFERENCE_ID"].encode()
    )
    prefix = [physical_literal(out / p, x, observations) for p in row["prefix"]]

    def best(s):
        return min(costs[r][b] for r, b in s)

    stats = []
    for t, st in enumerate(row["stages"]):
        check(stage(x, costs, t) == st, "folded reconstruction")
        doc = json.loads((logs / f"{t}.json").read_text())
        f.verify_trace(x, st, doc)
        commits, profiles, event = commitments(logs, str(t), pins)
        active = prefix[: 2 + t]
        check([d["total"] for d in profiles] == [v for *_, v in active], "prefix label")
        trees, k = support(active)
        check(commits[-1]["total"] == best(trees), "committed physical prefix")
        stats.append(
            {
                "case": case,
                "stage": t,
                "work": event["work"],
                "pairs": len(st["pairs"]),
                "singles": len(st["contacts"]),
                "aliases": k,
                "support": len(trees),
                "physical": best(trees),
                "folded": st["B"],
            }
        )
    old, _ = support(prefix)
    for candidate in row["candidates"]:
        donors = [
            physical_literal(out / p, x, observations) for p in candidate["paths"]
        ]
        trees, k = support(prefix + donors)
        folded, _ = support(prefix + donors, True)
        attrs = candidate["features"]
        check(old <= trees <= folded, "physical nesting")
        check(
            len(trees) == attrs["support_size"] and k == attrs["top_aliases"],
            "support counts",
        )
        check(
            min((d[-1] for d in donors), default=best(old)) == attrs["literal"],
            "literal value",
        )
        check(
            candidate["physical"]
            == {"before": best(old), "after": best(trees), "folded": best(folded)},
            "price mismatch",
        )
        if future is not None:
            label = candidate["id"]
            commits, _, _ = commitments(logs, label, pins)
            arrival = physical_literal(out / f"inputs/{case}/4.pb", x, observations)
            future_price = best(support(prefix + donors + [arrival])[0])
            check(commits[-2]["total"] == best(trees), "action cost")
            check(commits[-1]["total"] == future[label] == future_price, "next cost")
    return stats


def verify(out, workers):
    from overlap_trials import table

    rows = records(out / "series.jsonl")
    check(
        [r["case"] for r in rows]
        == [f"{s}-{i:03}" for s, n in COUNT.items() for i in range(n)],
        "roster",
    )
    for s in COUNT:
        check(
            [r for r in rows if r["split"] == s] == records(out / f"{s}.jsonl"), "split"
        )
    pilot = {
        r["case"]: {d["id"]: d["physical"] for d in r["next"]}
        for r in records(out / "pilot-next.jsonl")
    }
    check(
        set(pilot) == {r["case"] for r in rows if r["split"] == "pilot"}, "pilot rows"
    )
    with ProcessPoolExecutor(max_workers=workers) as pool:
        stats = [
            s
            for batch in pool.map(
                verify_row, [(out, row, pilot.get(row["case"])) for row in rows]
            )
            for s in batch
        ]
    table(out / "snapshots.tsv", stats)
    print(
        "verified",
        len(rows),
        "founders",
        len(stats),
        "snapshots",
        sum(s["pairs"] for s in stats),
        "pairs",
    )


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("out", type=Path)
    parser.add_argument("command", choices=("generate", "native", "verify"))
    parser.add_argument("exe", type=Path, nargs="?")
    parser.add_argument("--workers", type=int, choices=(1, 2, 3), default=2)
    a = parser.parse_args()
    if a.command == "generate":
        generate(a.out, a.workers)
    elif a.command == "verify":
        verify(a.out, a.workers)
    elif a.exe:
        native(a.out, a.exe.resolve(), a.workers)
    else:
        parser.error("native requires executable")


if __name__ == "__main__":
    main()
