"""Fresh finite donor trajectories for directed conditional-gain prediction.

Run with OUT all, then OUT native EXE and OUT verify. Use pilot, train, test
or combine to regenerate just one part of the finite experiment. Three extra
donors share the original top partition and each adds an alternative at a
different context triplet. The ten focal contacts remain missing throughout.
"""

import argparse
import csv
import hashlib
import json
import random
import subprocess
import sys
from collections import Counter
from concurrent.futures import ProcessPoolExecutor
from itertools import combinations, pairwise
from pathlib import Path

import numpy as np

N = 10
CONTEXT = 3
ANCHORS = 3
K = N + CONTEXT
SEED = 25913017
COUNT = {"pilot": 12, "train": 120, "test": 80}
SUBSETS = [(), *((i,) for i in range(N)), *combinations(range(N), 2)]
DNA = b"ACGT"


def check(ok, why):
    if not ok:
        raise ValueError(why)


def sha(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def data(case):
    """Simulate competing binary site patterns inside four-state DNA."""
    rng = random.Random(f"root-ports/{SEED}/{case}")
    letters = [f"n{i:02}" for i in range(3 * K + 2 * ANCHORS)]
    rng.shuffle(letters)
    groups = [letters[i * 3 : i * 3 + 3] for i in range(K)] + [
        letters[i : i + 2] for i in range(3 * K, len(letters), 2)
    ]
    sites = []
    adjustment = [0] * K

    def add(pattern, weight=1):
        a, b = rng.sample(list("ACGT"), 2)
        col = {
            label: b if bit else a
            for g, word in zip(groups, pattern, strict=True)
            for label, bit in zip(g, word, strict=True)
        }
        sites.extend([(a, col)] * weight)

    def fixed(value):
        return [(value,) * len(group) for group in groups]

    def vote(i, j, k, weight):
        # With the incoming UA vote, fixed groups favour the reference by
        # exactly two. Each triplet supplies a contrary vote or an abstention.
        loc = [a for a in range(K + ANCHORS) if a not in (i, j, k)]
        rng.shuffle(loc)
        pattern = fixed(0)
        for t in loc[: (len(loc) - 1) // 2]:
            pattern[t] = (1,) * len(groups[t])
        for h in (i, j, k):
            forward = h < N or rng.randrange(2)
            pattern[h] = (1, 1, 0) if forward else (1, 0, 1)
            if forward:
                adjustment[h] += weight
        add(pattern, weight)

    # A shared latent clade background changes compatibility across sites.
    # No trajectory is accepted or rejected based on a measured price.
    family = [rng.randrange(2) for _ in range(N)]
    affinity = [rng.uniform(-0.15, 0.15) for _ in range(N)]
    for i, j in combinations(range(N), 2):
        same = family[i] == family[j]
        if rng.random() < 0.23 + 0.38 * same + affinity[i] + affinity[j]:
            context = (
                rng.choice([family[i], family[j], 2])
                if rng.randrange(2)
                else rng.randrange(CONTEXT)
            )
            vote(i, j, N + context, rng.choice([1, 1, 2, 2, 3]))
    for i in range(N):
        if rng.random() < 0.60:
            j, k = rng.sample(range(N, K), 2)
            vote(i, j, k, rng.randint(1, 2))
    for i in range(K):
        # Conflicting single-clade characters balance varying vote loads.
        # Opening a context is voluntary, though strongly favoured here.
        n = adjustment[i] + (rng.choice([-2, -1, -1, 0, 0, 0, 1, 2]) if i < N else 1)
        if n:
            pattern = fixed(0)
            pattern[i] = (1, 0, 1) if n > 0 else (1, 1, 0)
            add(pattern, abs(n))
    # Prefer the top preserving the paired anchor over the less resolved
    # exchange donor. The competing top is still priced exactly.
    pattern = fixed(0)
    pattern[-1] = (1, 1)
    add(pattern, 28)
    rng.shuffle(sites)
    leaves = {n: "".join(col[n] for _, col in sites) for n in sorted(letters)}
    return {
        "reference": "".join(a for a, _ in sites),
        "leaves": leaves,
        "groups": groups,
    }


def shapes(x):
    groups = x["groups"]

    def variant(i, k):
        a, b, c = groups[i]
        return ((a, c), b) if k else ((a, b), c)

    def main(context):
        return tuple(variant(i, i in context) for i in range(K)) + tuple(
            tuple(q) for q in groups[K:]
        )

    def alt(k):
        return tuple(variant(i, k) for i in range(N)) + tuple(
            a for g in groups[N:] for a in g
        )

    return [main(()), alt(0), alt(1), *(main((i,)) for i in range(N, K))]


def score(x):
    """Sankoff messages for each permitted child topology. Minimize over complete
    trees per subset only after summing the UA-inclusive score across sites.
    """
    states = np.frombuffer(DNA, dtype=np.uint8)[None, :]

    def tip(s):
        return (np.frombuffer(s.encode(), dtype=np.uint8)[:, None] != states).astype(
            np.int32
        )

    def cross(a):
        return np.minimum(a, a.min(axis=1, keepdims=True) + 1)

    observed = {n: tip(s) for n, s in x["leaves"].items()}
    triples = []
    for group in x["groups"][:K]:
        a, b, c = (observed[n] for n in group)
        triples.append((cross(cross(a + b) + c), cross(cross(a + c) + b)))
    ua = tip(x["reference"])
    primary = ua + sum(cross(observed[a] + observed[b]) for a, b in x["groups"][K:])
    competitor = ua + sum(observed[n] for g in x["groups"][N:] for n in g)
    base = sum(v[0] for v in triples[:N])
    delta = [b - a for a, b in triples[:N]]

    def evaluate(a):
        return int(a.min(axis=1).sum())

    # All 2^N focal settings of the alternate root are installed at every
    # stage. Enumerate them with a Gray walk to avoid huge batch allocations.
    h = competitor + base
    other = evaluate(h)
    for i in range(1, 1 << N):
        k = (i & -i).bit_length() - 1
        h += -delta[k] if (i >> (k + 1)) & 1 else delta[k]
        other = min(other, evaluate(h))
    rows = {}
    for mask in range(1 << CONTEXT):
        m = (
            primary
            + base
            + sum(triples[N + k][(mask >> k) & 1] for k in range(CONTEXT))
        )
        rows[mask] = {s: evaluate(m + sum(delta[i] for i in s)) for s in SUBSETS}
    return rows, other


def quote(F):
    b = F[()]
    c = [min(b, F[i,]) for i in range(N)]
    return {
        "B": b,
        "single": c,
        "pairs": [
            [i, j, min(c[i], c[j], F[i, j])] for i, j in combinations(range(N), 2)
        ],
    }


def build(case):
    split = case.split("-")[0]
    x = data(case)
    rows, other = score(x)
    contacts = ["-".join(g) for g in x["groups"][:N]]
    slots = ["-".join(sorted(g)) for g in x["groups"][:N]]
    stages = []
    history = []
    for t in range(CONTEXT + 1):
        prices = {s: min(rows[m][s] for m in range(1 << t)) for s in SUBSETS}
        # Cross-check the analytic mechanism against the full enumeration.
        # These checks cannot change the denominator or filter founders.
        check(prices == rows[(1 << t) - 1], "admitted context unavailable")
        for i, j in combinations(range(N), 2):
            w = prices[i,] + prices[j,] - prices[i, j] - prices[()]
            check(0 <= w <= 3, "unexpected interaction weight")
        history.append(prices)
        stage = quote({s: min(c, other) for s, c in prices.items()})
        stage.update(
            contacts=contacts,
            slot=slots,
            roots=[
                dict(root="resolved", **quote(prices)),
                {"root": "exchange", "B": other, "single": [None] * N, "pairs": []},
            ],
        )
        stages.append(stage)
    for i, j in combinations(range(N), 2):
        w = [p[i,] + p[j,] - p[i, j] - p[()] for p in history]
        check(
            sum(a != b for a, b in pairwise(w)) <= 1,
            "multiple forced toggles",
        )
    return {"case": case, "split": split, "stages": stages}


def census(row):
    stats = Counter()
    before = None
    for stage in row["stages"]:
        c, b = stage["single"], stage["B"]
        arcs = set()
        for i, j, v in stage["pairs"]:
            if c[i] == b and c[j] > v:
                arcs.add((j, i))
            if c[j] == b and c[i] > v:
                arcs.add((i, j))
        active = {i for i, j in arcs} | {j for i, j in arcs}
        overlap = {
            a
            for a in active
            if len({k for i, j in arcs if a in (i, j) for k in (i, j) if k != a}) >= 2
        }
        stats.update(
            stages=1,
            arrows=len(arcs),
            oneway=sum((j, i) not in arcs for i, j in arcs),
            overlap=int(bool(overlap)),
            nodes=len(active),
            any=int(bool(arcs)),
            winner=int(b == stage["roots"][1]["B"]),
        )
        if before is not None:
            stats.update(
                transitions=1,
                birth=len(arcs - before),
                death=len(before - arcs),
                persistent=len(arcs & before),
                changed=int(arcs != before),
            )
        before = arcs
    stats.update(
        founders=1,
        multiple=int(stats["overlap"] >= 2),
        asymmetric=int(stats["oneway"] > 0),
        no_overlap=int(not stats["overlap"]),
    )
    return stats


def dump(out, stage):
    cases = [f"{stage}-{j:03}" for j in range(COUNT[stage])]
    with ProcessPoolExecutor(max_workers=3) as pool:
        rows = list(pool.map(build, cases))
    out.mkdir(exist_ok=True, parents=True)
    file = out / (stage + ".jsonl")
    contents = "".join(json.dumps(r, separators=(",", ":")) + "\n" for r in rows)
    if file.exists():
        check(file.read_text() == contents, "changed output")
    else:
        file.write_text(contents)
    print(stage, sha(file), sum((census(r) for r in rows), Counter()))


def motifs(rows):
    """Stronger controls for overlap. Count distinct incident neighbours,
    conservation across snapshots and multiple strictly one-way neighbours.
    """
    stats = Counter()
    for row in rows:
        seen = Counter()
        for stage in row["stages"]:
            c, b = stage["single"], stage["B"]
            arcs = set()
            for i, j, v in stage["pairs"]:
                interaction = c[i] + c[j] - b - v
                stats.update(
                    pairs=1,
                    positive=int(interaction > 0),
                    negative=int(interaction < 0),
                )
                if c[i] == b and c[j] > v:
                    arcs.add((j, i))
                if c[j] == b and c[i] > v:
                    arcs.add((i, j))
            asymmetric = {(i, j) for i, j in arcs if (j, i) not in arcs}

            def degree(i, edges):
                return len({a + b - i for a, b in edges if i in (a, b)})

            hubs = [i for i in range(N) if degree(i, arcs) >= 3]
            seen.update(hubs)
            stats.update(
                stages=1,
                three=int(bool(hubs)),
                three_asymmetric=int(any(degree(i, asymmetric) >= 3 for i in hubs)),
                three_out=int(any(sum(a == i for a, _ in arcs) >= 3 for i in hubs)),
                three_in=int(any(sum(b == i for _, b in arcs) >= 3 for i in hubs)),
            )
        stats.update(
            founders=1,
            same_hub_twice=int(any(n >= 2 for n in seen.values())),
            same_hub_all=int(any(n == len(row["stages"]) for n in seen.values())),
        )
    return stats


NATIVE = "d599cc94191ec8ca4b18833fb2075fe46c1107a90509940c6b137922df33f941"
SETTINGS = [
    "--seconds",
    "10",
    "--rounds",
    "1",
    "--slice-jobs",
    "1",
    "--search-seconds",
    "16",
    "--route",
    "abstain",
    "--access-rounds",
    "1",
    "--proof-work",
    "1",
    "--route-work",
    "5000000",
    "--access-panel",
    "64",
    "--seed",
    "799403361",
    "--access-work",
    "5000000",
    "--proof-candidates",
    "0",
]


def cases():
    return [f"{s}-{j:03}" for s, n in COUNT.items() for j in range(n)]


def native(job):
    """Retain the first access measurement for each jointly loaded donor prefix."""
    import tempfile
    from shutil import copyfile

    sys.path.insert(
        0, str(Path(__file__).resolve().parents[2] / "tests/topology_certify")
    )
    from repl import load_fixture

    out, exe, case = job
    x = data(case)
    folder = out / "native" / case
    folder.mkdir(parents=True, exist_ok=True)
    leaves = {k: v.encode() for k, v in x["leaves"].items()}
    paths = []
    for i, tree in enumerate(shapes(x)):
        p = folder / f"{i}.pb"
        if not p.exists():
            load_fixture(p, x["reference"].encode(), leaves, [tree])
        paths.append(p)
    for t in range(CONTEXT + 1):
        save = folder / f"access-{t}.json"
        if save.exists():
            continue
        with tempfile.TemporaryDirectory() as work:
            dst = Path(work) / "run"
            cmd = [exe, "joint", "--shared-grammar", "--source", paths[0], "--out", dst]
            for p in paths[1 : t + 3]:
                cmd.extend(["--donor", p])
            result = subprocess.run(
                cmd + SETTINGS, check=False, capture_output=True, timeout=60
            )
            check(result.returncode in (0, 3), (case, t, result.stderr[:500]))
            copyfile(dst / "LEDGER.jsonl", folder / f"ledger-{t}.jsonl")
            copyfile(dst / "access-000000.json", save)
    return case


def capture(out, exe):
    check(sha(exe) == NATIVE, "native binary changed")
    with ProcessPoolExecutor(max_workers=3) as pool:
        for i, k in enumerate(pool.map(native, [(out, exe, case) for case in cases()])):
            if not i % 20:
                print(i, k, flush=True)
    check(sha(exe) == NATIVE, "native binary changed")


def identities(x):
    """Derive both native lineage words from the partition of named leaf ranks."""
    mask = (1 << 64) - 1
    groups = x["groups"]

    def mix(a):
        a = ((a ^ (a >> 30)) * 0xBF58476D1CE4E5B9) & mask
        a = ((a ^ (a >> 27)) * 0x94D049BB133111EB) & mask
        return a ^ (a >> 31)

    def column(seed):
        def tag(s, a):
            return mix((a & mask) ^ (int.from_bytes(s.encode(), "big") << 32))

        def slot(group):
            return tag("SLOT", sum(mix(int(label[1:]) ^ seed) for label in group))

        def rule(parts):
            return tag("RULE", sum(map(slot, parts)) ^ len(parts))

        parent = rule(groups)
        sibling = rule(groups[:N] + [[n] for g in groups[N:] for n in g])

        def edge(a, b, c):
            return tag(
                "EDGE", tag("PORT", parent + slot([a, b, c])) + rule([[a, c], [b]])
            )

        return [parent, sibling, *(edge(*g) for g in groups[:N])]

    ids = list(zip(column(0x243F6A8885A308D3), column(0xA4093822299F31D0), strict=True))
    check(len(set(ids)) == N + 2, "ambiguous identity")
    return ids[:2], ids[2:]


def verify_prices(stage, actual, order):
    """Compare every optional price plus the native signed and oriented fields."""
    b = stage["B"]
    c = [stage["single"][i] for i in order]
    p = {(i, j): v for i, j, v in stage["pairs"]}
    curve = [b, min([b] + [v for v in c if v is not None]), min([b] + list(p.values()))]
    check(
        actual["curve"] == curve and actual["single"] == c, "access curve or singleton"
    )
    expected = []
    for i, j in combinations(range(N), 2):
        if c[i] is None or c[j] is None:
            continue
        v = p[tuple(sorted((order[i], order[j])))]
        expected.append([i, j, v, str(c[i] + c[j] - b - v), c[i] - v, c[j] - v])
    check(
        actual["pairs"] == expected and actual["priced"] == len(expected), "pair prices"
    )


def verify_trace(x, stage, trace):
    roots, contacts = identities(x)
    check(
        trace["mode"] == "observe" and not trace["screened"] and trace["marks"] == N,
        "diagnostic",
    )
    check(len(trace["contacts"]) == N and len(trace["roots"]) == 2, "panel")
    order = []
    for row in trace["contacts"]:
        key = row["hi"], row["lo"]
        order.append(contacts.index(key))
        check(row["status"] == "missing" and not row["screened"], "status")
        check([row["mark"], *key] in trace["catalog"], "wrong local mark")
    check(sorted(order) == list(range(N)), "duplicate mark")
    verify_prices(stage, trace["envelope"], order)
    seen = set()
    for root in trace["roots"]:
        k = roots.index((root["hi"], root["lo"]))
        check(not root["ambiguous"] and not root["censored"], "root availability")
        check(root["reachable"] == [k == 0] * N, "structural reachability")
        verify_prices(stage["roots"][k], root, order)
        seen.add(k)
    check(seen == {0, 1}, "duplicate root")


def checked_stage(folder, t, x, stage, pins):
    docs = [
        json.loads(line)
        for line in (folder / f"ledger-{t}.jsonl").read_text().splitlines()
    ]
    profiles = [
        d for d in docs if d["event"] == "profile" and d["kind"] in ("founder", "donor")
    ]
    check(
        len(profiles) == t + 3
        and all(
            d["tree"] and (d["reference_sha256"], d["observations_sha256"]) == pins
            for d in profiles
        ),
        "native profile",
    )
    [event] = [d for d in docs if d["event"] == "access" and d["stage"] == "before"]
    check(
        event["complete"]
        and event["stop"] == "diagnostic"
        and event["id"] == 0
        and event["work"] <= event["allowance"]
        and not event["screened"],
        "early stop",
    )
    check(event["generation"] == t + 2, "donor admission")
    trace_path = folder / f"access-{t}.json"
    trace = json.loads(trace_path.read_text())
    check(event["curve"] == trace["envelope"]["curve"], "access ledger")
    verify_trace(x, stage, trace)
    return {
        "case": folder.name,
        "t": t,
        "sites": len(x["reference"]),
        "work": event["work"],
        "products": event["products"],
        "rows": event["rows"],
        "peak_bytes": event["peak_bytes"],
        "B": event["curve"][0],
        "A1": event["curve"][1],
        "A2": event["curve"][2],
        "alternate": stage["roots"][1]["B"],
        "pairs": trace["envelope"]["priced"],
        "trace_sha256": sha(trace_path),
    }


def check_one(out, row):
    from repl import bound

    case = row["case"]
    folder = out / "native" / case
    x = data(case)
    reference = x["reference"].encode()
    leaves = {k: v.encode() for k, v in x["leaves"].items()}
    pins = bound["reference_and_observations_pin"](
        bound["sparse_rows"](reference, leaves),
        reference,
        bound["FIXTURE_REFERENCE_ID"].encode(),
    )
    result = []
    for t, stage in enumerate(row["stages"]):
        try:
            result.append(checked_stage(folder, t, x, stage, pins))
        except Exception as e:
            raise ValueError(f"{case} t={t}") from e
    return result


def same(path, contents):
    if path.exists():
        check(path.read_text() == contents, f"changed {path}")
    else:
        path.write_text(contents)


def table(path, rows):
    import io

    buf = io.StringIO()
    w = csv.DictWriter(
        buf, delimiter="\t", fieldnames=rows[0].keys(), lineterminator="\n"
    )
    w.writeheader()
    w.writerows(rows)
    same(path, buf.getvalue())


def combine(out):
    contents = "".join((out / (s + ".jsonl")).read_text() for s in COUNT)
    rows = [json.loads(line) for line in contents.splitlines()]
    check([r["case"] for r in rows] == cases(), "missing founder")
    same(out / "series.jsonl", contents)
    coverage = []
    for split, n in COUNT.items():
        stats = Counter()
        for row in rows:
            if row["split"] == split:
                stats.update(census(row))
        check(stats["founders"] == n, "wrong split")
        coverage.append(dict(split=split, **stats))
    table(out / "coverage.tsv", coverage)
    table(
        out / "motifs.tsv",
        [{"split": s, **motifs(r for r in rows if r["split"] == s)} for s in COUNT],
    )
    print("series", sha(out / "series.jsonl"))
    return rows


def verify(out, limit):
    sys.path.insert(
        0, str(Path(__file__).resolve().parents[2] / "tests/topology_certify")
    )
    rows = combine(out)
    results = [s for r in rows[:limit] for s in check_one(out, r)]
    if limit is None:
        table(out / "native.tsv", results)
    print("checked stages", len(results), "pairs", sum(r["pairs"] for r in results))


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("out", type=Path)
    parser.add_argument(
        "action", choices=["all", *COUNT, "native", "combine", "verify"]
    )
    parser.add_argument("exe", nargs="?", type=Path)
    parser.add_argument(
        "--limit",
        type=int,
        help="check only a prefix, without writing the full native table",
    )
    a = parser.parse_args()
    if a.limit is not None and (
        a.action != "verify" or not 1 <= a.limit <= sum(COUNT.values())
    ):
        parser.error("--limit requires verify and a valid founder count")
    if a.action == "native":
        if not a.exe:
            parser.error("supply the pinned executable for native")
        capture(a.out, a.exe.resolve())
    elif a.action == "verify":
        verify(a.out, a.limit)
    elif a.action == "combine":
        combine(a.out)
    elif a.action == "all":
        for s in COUNT:
            dump(a.out, s)
        combine(a.out)
    else:
        dump(a.out, a.action)


if __name__ == "__main__":
    main()
