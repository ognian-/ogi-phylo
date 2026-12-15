"""Founder generation and physical c1/c2 donor realization on ternary slots."""

import argparse
import contextlib
import io
import json
import random
import shutil
import subprocess
import sys
import tempfile
from concurrent.futures import ProcessPoolExecutor
from itertools import product
from pathlib import Path

import numpy as np
from overlap_trials import same, sha, table
from survive_companion import Problem, check, solve, verify
from survive_companion_check import call
from survive_companion_volume import posted, thin, volume

N = 10
SEED = 160414
BASE_SHA = "590c223ab0bb5891342c2658f471570307243fa9a881df8c1bc38e246ff37a48"
DNA = b"ACGT"
VARIANTS = ((0, 1, 2), (0, 2, 1), (1, 2, 0))
OPTIONS = [
    "--seconds",
    "60",
    "--rounds",
    "0",
    "--proof-work",
    "1",
    "--proof-candidates",
    "0",
]
BITS = np.indices((3,) * N, dtype=np.int8).reshape((N, -1)).T
POWERS = 3 ** np.arange(N - 1, -1, -1)


def generate(case):
    rng = random.Random(f"{SEED}/ternary/{case}")
    labels = [f"s{i:02d}" for i in range(3 * N + 4)]
    rng.shuffle(labels)
    groups = [labels[i * 3 : i * 3 + 3] for i in range(N)]
    a, b, c, d = labels[-4:]
    roots = [((a, b), (c, d)), ((a, c), (b, d))]
    cols = []

    def add(pattern, tail, count):
        ref, alt = rng.sample("ACGT", 2)
        site = {
            name: alt if bit else ref
            for slot, word in zip(groups, pattern, strict=True)
            for name, bit in zip(slot, word, strict=True)
        }
        site.update(
            {name: alt if v else ref for name, v in zip(labels[-4:], tail, strict=True)}
        )
        cols.extend([(ref, site)] * count)

    for _ in range(38):
        # A three-member clade abstains when its two contrary tips pair.
        # With another resolution it contributes a contrary root vote.
        k = rng.choice([2, 3])
        active = rng.sample(range(N), k)
        anchor = rng.randrange(2)
        fixed = rng.sample([j for j in range(N) if j not in active], 7 - k - 2 * anchor)
        word = [(int(i in fixed),) * 3 for i in range(N)]
        for i in active:
            lone = rng.randrange(3)
            word[i] = tuple(int(j != lone) for j in range(3))
        add(word, (anchor,) * 4, rng.choice([1, 1, 2]))
    # The second root supplies the third choice. Pairing of four additional
    # leaves discriminates the two physical parent partitions.
    add([(0, 0, 0)] * N, (1, 1, 0, 0), 12)
    rng.shuffle(cols)
    return {
        "case": case,
        "groups": groups,
        "anchors": roots,
        "reference": "".join(q for q, _ in cols),
        "leaves": {
            name: "".join(pattern[name] for _, pattern in cols)
            for name in sorted(labels)
        },
    }


def tree(x, r, values):
    def group(part, k):
        a, b, c = VARIANTS[k]
        return ((part[a], part[b]), part[c])

    return (
        tuple(group(part, k) for part, k in zip(x["groups"], values, strict=True))
        + x["anchors"][r]
    )


def score(x):
    """Enumerate all 3^10 A trees with coherent site choices, plus B."""
    states = np.frombuffer(DNA, dtype=np.uint8)[None, :]

    def tip(s):
        return (np.frombuffer(s.encode(), dtype=np.uint8)[:, None] != states).astype(
            np.int16
        )

    def msg(v):
        return np.minimum(v, v.min(axis=1, keepdims=True) + 1)

    leaves = {k: tip(v) for k, v in x["leaves"].items()}
    triples = []
    for group in x["groups"]:
        d = [leaves[k] for k in group]
        triples.append(np.stack([msg(msg(d[a] + d[b]) + d[c]) for a, b, c in VARIANTS]))

    def base(root):
        return tip(x["reference"]) + sum(
            msg(leaves[a] + leaves[b]) for a, b in x["anchors"][root]
        )

    rival = int((base(1) + sum(slot[2] for slot in triples)).min(axis=1).sum())
    # Combine two 3^5 batches of conditional costs, then minimize each
    # site at the common root and sum. The mask is shared by all sites.
    half = 3 ** (N // 2)
    left = base(0) + sum(triples[j][BITS[::half, j]] for j in range(N // 2))
    right = sum(triples[j][BITS[:half, j]] for j in range(N // 2, N))
    totals = np.empty((half, half), dtype=np.int32)
    for i, costs in enumerate(left):
        totals[i] = (costs + right).min(axis=2).sum(axis=1)
    return totals.reshape(-1), rival


def instances(x, costs):
    rng = random.Random(f"{SEED}/orders/{x['case']}")
    chosen = set(rng.sample(range(N), 5))

    def trace(allowed):
        ids = np.flatnonzero(allowed)
        best = ids[costs[ids].argmin()]
        return tuple(map(int, BITS[best]))

    best = trace(np.ones(len(costs), bool))
    old = trace((BITS != 2).all(axis=1))
    alternate = trace((BITS[:, :3] != best[:3]).all(axis=1))
    first = trace((BITS[:, sorted(set(range(N)) - chosen)] != 2).all(axis=1))
    active = tuple((j, 2, ()) for j in range(N))
    installed = tuple(tuple((h,) for _ in range(N)) for h in range(2))
    yield (
        "one",
        Problem(installed, tuple(q for q in active if q[0] in chosen), ((first, ()),)),
    )
    yield "joint", Problem(installed, active, ((best, ()), (old, ()), (alternate, ())))
    yield (
        "locked",
        Problem(
            installed,
            tuple((j, 2, (j % 2,)) for j in range(N)),
            ((best, (0,)), (old, (1,)), (alternate, ())),
        ),
    )


def assignment(x, shape, root_genome=None):
    dna = np.frombuffer(DNA, dtype=np.uint8)

    def tip(s):
        return np.frombuffer(s.encode(), dtype=np.uint8)[:, None] != dna

    scores = {}

    def inside(t):
        if isinstance(t, str):
            v = tip(x["leaves"][t]).astype(np.int32) * 100
        else:
            v = sum(inside(c) for c in t)
        scores[t] = v
        return np.minimum(v, v.min(axis=1, keepdims=True) + 1)

    inside(shape)
    states = {}

    def trace(t, parent):
        shift = np.arange(4)[None, :] != parent[:, None]
        take = (4 * (scores[t] + shift) + shift).argmin(axis=1)
        if t == shape and root_genome is not None:
            take = root_genome
        states[t] = take.tolist()
        if isinstance(t, tuple):
            for c in t:
                trace(c, take)

    d = tip(x["reference"])
    trace(shape, d.argmin(axis=1))
    return states, int((scores[shape] + d)[np.arange(len(d)), states[shape]].sum())


def emit(folder, x):
    sys.path.insert(
        0, str(Path(__file__).resolve().parents[2] / "tests/topology_certify")
    )
    from repl import encode_source

    labels = []

    def write(path, r, bits, h=None):
        shape = tree(x, r, bits)
        states, total = assignment(x, shape, h)
        top = states[shape]
        if h is None and not r:
            if top in labels:
                adjusted = np.array(top)
                adjusted[0] = (adjusted[0] + 1) % 4
                states, total = assignment(x, shape, adjusted)
                top = states[shape]
            labels.append(top)
        if not path.exists():
            encode_source(path, x["reference"].encode(), [(shape, states)])
        return total

    for j in (0, 1, 2):
        write(folder / f"{j}.pb", int(j == 2), [j] * N)
    return labels, write


def layout(x, path, labels):
    """Read the actual native merged Source. Reconstruct physical labels,
    child partitions and all reachable triples independently of input ids.
    """
    from paired_clades import Union

    u = Union()
    with contextlib.redirect_stdout(io.StringIO()):
        u.add(path)
    check(u.identity[1] == x["reference"].encode(), "changed reference")

    def ranks(group):
        return tuple(sorted(int(k[1:]) for k in group))

    slots = [ranks(q) for q in x["groups"]]
    parts = [
        tuple(sorted(slots + [ranks(g) for g in x["anchors"][r]])) for r in range(2)
    ]
    result = [None] * 2
    rival = False
    for v in u.roots:
        r = parts.index(u.partitions[v])
        child = []
        for i, group in enumerate(x["groups"]):
            index = u.partitions[v].index(slots[i])
            values = set()
            for c in u.groups[v][index]:
                (pair,) = [q for q in u.partitions[c] if len(q) == 2]
                values.add(
                    next(
                        j
                        for j, (a, b, _) in enumerate(VARIANTS)
                        if ranks((group[a], group[b])) == pair
                    )
                )
            child.append(tuple(sorted(values)))
        if r == 1:
            check(not rival and child == [(2,)] * N, "competitor changed")
            rival = True
        else:
            top = [
                u.states[v].get(i, m).bit_length() - 1
                for i, m in enumerate(u.identity[2])
            ]
            h = labels.index(top)
            check(result[h] is None, "duplicate label")
            result[h] = tuple(child)
    check(rival and all(result), "missing physical labels")
    return tuple(result)


def support(slots):
    return {
        sum(k * int(power) for k, power in zip(row, POWERS, strict=True))
        for cells in slots
        for row in product(*cells)
    }


def run(folder, exe, original, offers):
    if (folder / "ledger.jsonl").exists():
        return
    with tempfile.TemporaryDirectory() as work:
        dst = Path(work) / "run"
        cmd = [
            exe,
            "joint",
            "--shared-grammar",
            "--source",
            original / "0.pb",
            "--out",
            dst,
            *OPTIONS,
        ]
        for p in [original / "1.pb", original / "2.pb", *offers]:
            cmd.extend(["--donor", p])
        done = subprocess.run(cmd, capture_output=True, check=False, timeout=120)
        check(done.returncode in (0, 3), (folder, done.returncode, done.stderr[:300]))
        events = [
            json.loads(line) for line in (dst / "LEDGER.jsonl").read_text().splitlines()
        ]
        commits = [q for q in events if q["event"] == "commit"]
        check(
            len(commits) == 3 + len(offers),
            (folder, "incomplete admissions", events[-1]),
        )
        for name in ("source.pb", "witness.pb"):
            shutil.copyfile(dst / commits[-1]["snapshot"] / name, folder / name)
        shutil.copyfile(dst / "LEDGER.jsonl", folder / "ledger.jsonl")


def probe(job):
    out, exe, case, solver, extra = job
    x = generate(case)
    costs, rival = score(x)
    folder = out / "trials" / case
    folder.mkdir(exist_ok=True, parents=True)
    labels, write = emit(folder, x)
    result = []
    for name, p in instances(x, costs):
        if extra is not None and name != "joint":
            continue
        root = folder / name
        root.mkdir(exist_ok=True)
        same(root / "instance.txt", p.wire())
        exact = solve(p)
        check(exact.status == "exact" and exact.upper <= 4, "action budget")
        donor_rows = exact.donors
        if solver:
            answer = call(root / "instance.txt", solver)
            check(answer["minimum"] == exact.upper, "different native minimum")
            same(
                root / "result.json",
                json.dumps(answer, indent=2, sort_keys=True) + "\n",
            )
            donor_rows = answer["donors"]
        verify(p, donor_rows)
        refine_nodes = 0
        if extra is not None:
            plan = thin(p, exact.upper + extra, incumbent=donor_rows)
            check(plan.status == "exact", "secondary budget")
            donor_rows = plan.donors
            refine_nodes = plan.nodes
        where = root / (
            f"volume-{extra}" if extra is not None else "native" if solver else "python"
        )
        where.mkdir(exist_ok=True)
        active = [[set(v) for v in row] for row in p.installed]
        offers = []
        for j, (h, *bits) in enumerate(donor_rows):
            path = where / f"offer-{j}.pb"
            write(path, 0, bits, np.array(labels[h]))
            offers.append(path)
            for i, k in enumerate(bits):
                active[h][i].add(k)
        active = tuple(tuple(tuple(sorted(a)) for a in row) for row in active)
        if extra is not None:
            same(where / "plan.json", json.dumps(donor_rows) + "\n")
        run(where, exe, folder, offers)
        actual = layout(x, where / "source.pb", labels)
        check(actual == active, (case, name, "physical support"))
        available = support(actual)
        targets = [int(np.dot(q, POWERS)) for q, _ in p.targets]
        check(set(targets) <= available, "target support")
        opt = min(int(costs[list(available)].min()), rival)
        docs = [
            json.loads(line)
            for line in (where / "ledger.jsonl").read_text().splitlines()
        ]
        commits = [q for q in docs if q["event"] == "commit"]
        last = commits[-1]
        check(
            last["total"] == opt and last["source_sha256"] == sha(where / "source.pb"),
            "chart price",
        )
        check(opt == min(int(costs[targets[0]]), rival), "folded minimum")
        result.append(
            {
                "case": case,
                **(
                    {
                        "placed": len(donor_rows),
                        "volume": volume(posted(p, donor_rows)),
                        "refine_nodes": refine_nodes,
                    }
                    if extra is not None
                    else {}
                ),
                "mode": name,
                "requests": len(p.requests),
                "targets": len(p.targets),
                "minimum": exact.upper,
                "nodes": exact.nodes,
                "reachable": len(available),
                "before": commits[2]["total"],
                "physical": opt,
                "target_price": int(costs[targets[0]]),
                "chart": last["chart_work"] - commits[2]["chart_work"],
                "membership": last["membership_work"] - commits[2]["membership_work"],
            }
        )
    return result


def trials(out, exe, n, jobs, solver=None, extra=None):
    check(sha(exe) == BASE_SHA, "controller changed")
    with ProcessPoolExecutor(max_workers=jobs) as pool:
        rows = []
        for result in pool.map(
            probe, [(out, exe, f"ternary-{i:03}", solver, extra) for i in range(n)]
        ):
            print(
                result[0]["case"],
                [(q["minimum"], q["physical"]) for q in result],
                flush=True,
            )
            rows.extend(result)
    table(
        out
        / (
            f"volume-{extra}.tsv"
            if extra is not None
            else "native.tsv"
            if solver
            else "python.tsv"
        ),
        rows,
    )


if __name__ == "__main__":
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("out", type=Path)
    p.add_argument("exe", type=Path)
    p.add_argument("--solver", type=Path)
    p.add_argument("--count", type=int, default=32)
    p.add_argument("--jobs", type=int, choices=(1, 2, 3), default=3)
    p.add_argument("--extra", type=int, choices=(0, 1))
    a = p.parse_args()
    trials(a.out, a.exe.resolve(), a.count, a.jobs, a.solver, a.extra)
