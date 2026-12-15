"""Finite two-root grammars under donor additions and scheduled retirement.

OUT all generates exact trajectories. OUT native EXE archives unscreened
measurements from physical inputs. OUT verify checks all traces against the
coherent-tree oracle. Use separate pilot, train and test splits for forecasting.
"""

import argparse
import json
import random
import subprocess
import sys
import tempfile
from collections import Counter
from concurrent.futures import ProcessPoolExecutor
from itertools import combinations
from pathlib import Path
from shutil import copyfile

import numpy as np
from overlap_trials import COUNT, DNA, SETTINGS, cases, check, same, sha, table

N = 8
STEPS = 4
SEED = 55481201
NATIVE = "aefa04e94fb9dc078b9ec235552fc3b115d93bbbb6c93943fb1871219255f23f"
ROOTS = ("A", "B")
TESTS = Path(__file__).resolve().parents[2] / "tests/topology_certify"


def data(case):
    """Unselected variable-site ensemble. Triplet contacts have both signs."""
    rng = random.Random(f"conflicts/{SEED}/{case}")
    labels = [f"n{i:02}" for i in range(3 * N + 4)]
    rng.shuffle(labels)
    groups = [labels[i * 3 : i * 3 + 3] for i in range(N)]
    a, b, c, d = labels[-4:]
    anchors = [[[a, b], [c, d]], [[a, c], [b, d]]]
    cols = []
    adjust = [0] * N

    def add(pattern, tail, weight):
        s, t = rng.sample("ACGT", 2)
        col = {
            label: t if bit else s
            for g, v in zip(groups, pattern, strict=True)
            for label, bit in zip(g, v, strict=True)
        }
        col.update(
            {
                label: t if bit else s
                for label, bit in zip(labels[-4:], tail, strict=True)
            }
        )
        cols.extend([(s, col)] * weight)

    def vote(indices, weight, phase):
        # The fixed ballots, including the UA, favor the reference by
        # one (pair) or two (triple). Both root anchor pairings see the same.
        other = [i for i in range(N) if i not in indices]
        anchor = rng.randrange(2)
        contrary = rng.sample(other, 6 - len(indices) - 2 * anchor)
        pattern = [(int(i in contrary),) * 3 for i in range(N)]
        for i, k in zip(indices, phase, strict=True):
            pattern[i] = (1, 1, 0) if k else (1, 0, 1)
            adjust[i] += len(indices) * weight * (1 if k else -1)
        add(pattern, [anchor] * 4, weight)

    family = [rng.randrange(2) for _ in range(N)]
    for i, j in combinations(range(N), 2):
        same = family[i] == family[j]
        if rng.random() < 0.45 + 0.20 * same:
            w = rng.choice([1, 1, 2, 2, 3])
            forward = rng.randrange(2)
            vote(
                [i, j],
                w,
                [forward, forward ^ (rng.random() < (0.25 if same else 0.75))],
            )
    for triple in combinations(range(N), 3):
        if rng.random() < 0.27:
            vote(triple, rng.choice([1, 1, 2, 3]), [rng.randrange(2) for _ in triple])
    for i in range(N):
        # Each pair contributes ±w/2 and each triple ±3w/4 on average
        # over a uniform assignment of all other triplets.
        n = round(adjust[i] / 4) + rng.choice([-1, 0, 0, 1])
        if n:
            pattern = [(0, 0, 0)] * N
            pattern[i] = (1, 0, 1) if n > 0 else (1, 1, 0)
            add(pattern, [0] * 4, abs(n))
    # A small founder-specific displacement between the two root costs.
    add(
        [(0, 0, 0)] * N,
        rng.choice([(1, 1, 0, 0), (1, 0, 1, 0)]),
        rng.choice([0, 1, 1, 2]),
    )
    rng.shuffle(cols)
    return {
        "groups": groups,
        "anchors": anchors,
        "reference": "".join(s for s, _ in cols),
        "leaves": {
            label: "".join(col[label] for _, col in cols) for label in sorted(labels)
        },
    }


# The first six bits differ initially. Two future triplet variants are
# unavailable at t=0. Physical labels are shuffled separately in each case.
DONORS = [(0, 0), (1, 0b00111111), (0, 0b01000001), (1, 0b10111001), (0, 0b10011000)]


def inputs(case, t):
    """IDs in owner-first order, independent of all prices."""
    check(0 <= t < STEPS, "stage")
    retired = int(case.split("-")[-1]) % 2 and t >= 2
    return [i for i in range(t + 2) if i != 1 or not retired]


def names(x):
    return {
        f"{ROOTS[r]}/{'/'.join(g)}/{k}": (r, i, k)
        for r in range(2)
        for i, g in enumerate(x["groups"])
        for k in range(2)
    }


def menu(x, ids):
    """Missing edges require both an observed slot and a seen child state."""
    seen = {
        (r, i, (bits >> i) & 1)
        for r, bits in map(DONORS.__getitem__, ids)
        for i in range(N)
    }
    catalogue = names(x)
    contacts = sorted(
        s
        for s, (r, i, k) in catalogue.items()
        if (r, i, k) not in seen and (1 - r, i, k) in seen
    )
    installed = sorted(s for s, key in catalogue.items() if key in seen)
    return contacts, installed


def tree(x, r, bits):
    return tuple(
        ((a, c), b) if (bits >> i) & 1 else ((a, b), c)
        for i, (a, b, c) in enumerate(x["groups"])
    ) + tuple(tuple(p) for p in x["anchors"][r])


def write_input(path, x, r, bits):
    if str(TESTS) not in sys.path:
        sys.path.insert(0, str(TESTS))
    from repl import load_fixture

    leaves = {k: v.encode() for k, v in x["leaves"].items()}
    return load_fixture(path, x["reference"].encode(), leaves, [tree(x, r, bits)])


def action(case, t, contacts, dest):
    """Install named missing contacts using one physical donor per affected root.

    Each donor starts from its earliest retained literal at t. All changes
    are requested flips. The function uses no scores or future donor state.
    """
    x = data(case)
    ids = inputs(case, t)
    available, _ = menu(x, ids)
    check(
        len(set(contacts)) == len(contacts) and set(contacts) <= set(available),
        "invalid intervention",
    )
    dest = Path(dest)
    dest.mkdir(parents=True, exist_ok=True)
    by_root = {}
    for s in contacts:
        r, i, k = names(x)[s]
        bits = by_root.get(r, next(DONORS[j][1] for j in ids if DONORS[j][0] == r))
        by_root[r] = (bits & ~(1 << i)) | (k << i)
    paths = []
    for r, bits in sorted(by_root.items()):
        path = dest / f"action-{ROOTS[r]}-{bits:02x}.pb"
        check(not path.exists(), "existing action")
        paths.append(write_input(path, x, r, bits))
    return paths


def scores(x):
    """Four-state unit Sankoff costs for all coherent assignments per root."""
    alphabet = np.frombuffer(DNA, dtype=np.uint8)[None, :]

    def tip(s):
        return (np.frombuffer(s.encode(), dtype=np.uint8)[:, None] != alphabet).astype(
            np.int32
        )

    def msg(v):
        return np.minimum(v, v.min(axis=1, keepdims=True) + 1)

    leaves = {k: tip(v) for k, v in x["leaves"].items()}
    all_scores = []
    for anchors in x["anchors"]:
        h = tip(x["reference"]) + sum(msg(leaves[a] + leaves[b]) for a, b in anchors)
        delta = []
        for group in x["groups"]:
            a, b, c = (leaves[k] for k in group)
            u = msg(msg(a + b) + c)
            h += u
            delta.append(msg(msg(a + c) + b) - u)
        costs = [None] * (1 << N)
        for k in range(1 << N):
            if k:
                i = (k & -k).bit_length() - 1
                h += -delta[i] if (k >> (i + 1)) & 1 else delta[i]
            costs[k ^ (k >> 1)] = int(h.min(axis=1).sum())
        all_scores.append(costs)
    return all_scores


def root_price(r, costs, keys, installed):
    n = len(keys)
    exact = {}
    for bits, score in enumerate(costs):
        need = frozenset((r, i, (bits >> i) & 1) for i in range(N)) - installed
        if len(need) <= 2:
            exact[need] = min(score, exact.get(need, score))
    b = exact[frozenset()]
    c = [min(b, exact.get(frozenset([k]), b)) if k[0] == r else None for k in keys]
    pairs = []
    for i, j in combinations(range(n), 2):
        if c[i] is None or c[j] is None:
            continue
        v = exact.get(frozenset([keys[i], keys[j]]), b)
        pairs.append([i, j, min(c[i], c[j], v)])
    return {"root": ROOTS[r], "B": b, "single": c, "pairs": pairs}


def envelope(roots, n):
    b = min(r["B"] for r in roots)
    c = [
        min([b] + [r["single"][i] for r in roots if r["single"][i] is not None])
        for i in range(n)
    ]
    v = {(i, j): min(c[i], c[j]) for i, j in combinations(range(n), 2)}
    for r in roots:
        for i, j, a in r["pairs"]:
            v[i, j] = min(v[i, j], a)
    return {"B": b, "single": c, "pairs": [[i, j, a] for (i, j), a in v.items()]}


def build(case):
    x = data(case)
    labels = names(x)
    costs = scores(x)
    stages = []
    for t in range(STEPS):
        ids = inputs(case, t)
        contacts, installed = menu(x, ids)
        keys = [labels[s] for s in contacts]
        public = {labels[s] for s in installed}
        roots = [root_price(r, d, keys, public) for r, d in enumerate(costs)]
        stages.append(
            {
                "input": ids,
                "contacts": contacts,
                "installed": installed,
                "slot": [s.rsplit("/", 1)[0] for s in contacts],
                "roots": roots,
                **envelope(roots, len(keys)),
            }
        )
    return {"case": case, "split": case.split("-")[0], "stages": stages}


def summarize(row):
    stats = Counter(founders=1)
    previous = None
    for stage in row["stages"]:
        c, b = stage["single"], stage["B"]
        winners = [r["root"] for r in stage["roots"] if r["B"] == b]
        contacts = stage["contacts"]
        arcs = set()
        negative = set()
        for i, j, v in stage["pairs"]:
            w = c[i] + c[j] - b - v
            if c[i] == b and c[j] > v:
                arcs.add((j, i))
            if c[j] == b and c[i] > v:
                arcs.add((i, j))
            if w < 0:
                negative.add((i, j))
            stats.update(
                pairs=1,
                positive=int(w > 0),
                negative=int(w < 0),
                same_negative=int(w < 0 and contacts[i][0] == contacts[j][0]),
            )
        stats.update(
            stages=1,
            singles=len(c),
            ties=int(len(winners) > 1),
            arrows=len(arcs),
            oneway=sum((j, i) not in arcs for i, j in arcs),
            conflict=int(bool(negative)),
        )
        if previous is not None:
            win0, prior = previous
            lost = prior - set(contacts)
            stats.update(
                transitions=1,
                switch=int(not set(win0) & set(winners)),
                installed=len(lost & set(stage["installed"])),
                absent=len(lost - set(stage["installed"])),
                new=len(set(contacts) - prior),
                kept=len(set(contacts) & prior),
            )
        previous = (winners, set(contacts))
    stats.update(
        switched=int(stats["switch"] > 0),
        both=int(stats["switch"] > 0 and stats["negative"] > 0),
    )
    return stats


def materialize(job):
    out, case = job
    x = data(case)
    folder = out / "native" / case
    folder.mkdir(exist_ok=True, parents=True)
    for i, (r, bits) in enumerate(DONORS):
        p = folder / f"{i}.pb"
        if not p.exists():
            write_input(p, x, r, bits)
    return case


def dump(out, split):
    contents = "".join(
        json.dumps(build(case), separators=(",", ":")) + "\n"
        for case in cases()
        if case.startswith(split + "-")
    )
    out.mkdir(exist_ok=True, parents=True)
    same(out / f"{split}.jsonl", contents)
    print(split, sha(out / f"{split}.jsonl"))


def combine(out):
    combined = "".join((out / f"{s}.jsonl").read_text() for s in COUNT)
    rows = [json.loads(line) for line in combined.splitlines()]
    check([r["case"] for r in rows] == cases(), "changed roster")
    same(out / "series.jsonl", combined)
    coverage = []
    for s in COUNT:
        stats = Counter()
        for row in rows:
            if row["split"] == s:
                stats.update(summarize(row))
        coverage.append({"split": s, **stats})
    table(out / "coverage.tsv", coverage)
    print("series", sha(out / "series.jsonl"))
    return rows


def identities(x):
    """Stable rule and contact identities from named leaf ranks."""
    mask = (1 << 64) - 1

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

        roots = [rule(x["groups"] + a) for a in x["anchors"]]

        def edge(r, i, k):
            a, b, c = x["groups"][i]
            child = rule([[a, c], [b]] if k else [[a, b], [c]])
            return tag("EDGE", tag("PORT", roots[r] + slot([a, b, c])) + child)

        return roots + [edge(*q) for q in names(x).values()]

    ids = list(zip(column(0x243F6A8885A308D3), column(0xA4093822299F31D0), strict=True))
    check(len(set(ids)) == len(ids), "ambiguous identity")
    return ids[:2], dict(zip(names(x), ids[2:], strict=True))


def lineage(case):
    return identities(data(case))[1]


def native(job):
    out, exe, case = job
    materialize((out, case))
    folder = out / "native" / case
    for t in range(STEPS):
        save = folder / f"access-{t}.json"
        if save.exists():
            continue
        paths = [folder / f"{j}.pb" for j in inputs(case, t)]
        with tempfile.TemporaryDirectory() as work:
            dst = Path(work) / "run"
            cmd = [exe, "joint", "--shared-grammar", "--source", paths[0], "--out", dst]
            for p in paths[1:]:
                cmd.extend(["--donor", p])
            result = subprocess.run(
                cmd + SETTINGS, check=False, capture_output=True, timeout=60
            )
            check(result.returncode in (0, 3), (case, t, result.stderr[:500]))
            copyfile(dst / "LEDGER.jsonl", folder / f"ledger-{t}.jsonl")
            copyfile(dst / "access-000000.json", save)
    return case


def capture(out, exe, jobs):
    check(sha(exe) == NATIVE, "native binary changed")
    with ProcessPoolExecutor(max_workers=jobs) as pool:
        for i, k in enumerate(pool.map(native, [(out, exe, case) for case in cases()])):
            if not i % 20:
                print(i, k, flush=True)
    check(sha(exe) == NATIVE, "native binary changed")


def verify_prices(stage, actual, order):
    b = stage["B"]
    c = [stage["single"][i] for i in order]
    p = {(i, j): v for i, j, v in stage["pairs"]}
    a1 = min([b] + [v for v in c if v is not None])
    check(
        actual["curve"] == [b, a1, min([a1] + list(p.values()))]
        and actual["single"] == c,
        "access curve or singleton",
    )
    expected = []
    for i, j in combinations(range(len(order)), 2):
        if c[i] is None or c[j] is None:
            continue
        v = p[tuple(sorted((order[i], order[j])))]
        expected.append([i, j, v, str(c[i] + c[j] - b - v), c[i] - v, c[j] - v])
    check(
        actual["pairs"] == expected and actual["priced"] == len(expected), "pair prices"
    )


def verify_trace(x, stage, trace):
    roots, all_ids = identities(x)
    contacts = [all_ids[s] for s in stage["contacts"]]
    n = len(contacts)
    check(
        trace["mode"] == "observe" and not trace["screened"] and trace["marks"] == n,
        "diagnostic",
    )
    check(len(trace["contacts"]) == n and len(trace["roots"]) == 2, "panel")
    catalog = {(hi, lo): mark for mark, hi, lo in trace["catalog"]}
    check(len(catalog) == len(trace["catalog"]), "ambiguous catalog")
    check(
        all(catalog.get(all_ids[s], False) is None for s in stage["installed"]),
        "installed",
    )
    for s, k in all_ids.items():
        check(
            (k in catalog) == (s in stage["contacts"] or s in stage["installed"]),
            "missing or absent",
        )
    order = []
    for row in trace["contacts"]:
        key = row["hi"], row["lo"]
        order.append(contacts.index(key))
        check(row["status"] == "missing" and not row["screened"], "status")
        check(
            row["mark"] is not None and catalog[key] == row["mark"], "wrong local mark"
        )
    check(sorted(order) == list(range(n)), "duplicate mark")
    verify_prices(stage, trace["envelope"], order)
    seen = set()
    for root in trace["roots"]:
        k = roots.index((root["hi"], root["lo"]))
        check(not root["ambiguous"] and not root["censored"], "root availability")
        expected = stage["roots"][k]
        check(
            root["reachable"] == [expected["single"][i] is not None for i in order],
            "reachability",
        )
        verify_prices(expected, root, order)
        seen.add(k)
    check(seen == {0, 1}, "duplicate root")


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
    observed = {}
    result = []
    for t, stage in enumerate(row["stages"]):
        docs = [
            json.loads(line)
            for line in (folder / f"ledger-{t}.jsonl").read_text().splitlines()
        ]
        profiles = [
            d
            for d in docs
            if d["event"] == "profile" and d["kind"] in ("founder", "donor")
        ]
        ids = inputs(case, t)
        check(stage["input"] == ids, "active donors")
        for i, d in zip(ids, profiles, strict=True):
            check(
                d["tree"] and (d["reference_sha256"], d["observations_sha256"]) == pins,
                "native basis",
            )
            check(
                observed.setdefault(i, d["literal_sha256"]) == d["literal_sha256"],
                "changed donor",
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
        check(event["generation"] == len(ids) - 1, "admission")
        path = folder / f"access-{t}.json"
        trace = json.loads(path.read_text())
        check(event["curve"] == trace["envelope"]["curve"], "access ledger")
        try:
            verify_trace(x, stage, trace)
        except Exception as e:
            raise ValueError((case, t)) from e
        result.append(
            {
                "case": case,
                "t": t,
                "sites": len(reference),
                "work": event["work"],
                "products": event["products"],
                "rows": event["rows"],
                "peak_bytes": event["peak_bytes"],
                "A": stage["roots"][0]["B"],
                "B": stage["roots"][1]["B"],
                "A0": event["curve"][0],
                "A1": event["curve"][1],
                "A2": event["curve"][2],
                "singles": len(stage["contacts"]),
                "pairs": trace["envelope"]["priced"],
                "trace_sha256": sha(path),
            }
        )
    return result


def verify(out, limit):
    sys.path.insert(0, str(TESTS))
    rows = combine(out)
    results = [s for r in rows[:limit] for s in check_one(out, r)]
    if limit is None:
        table(out / "native.tsv", results)
    print("checked stages", len(results), "pairs", sum(r["pairs"] for r in results))


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("out", type=Path)
    parser.add_argument(
        "command", choices=["all", *COUNT, "native", "combine", "verify"]
    )
    parser.add_argument("exe", type=Path, nargs="?")
    parser.add_argument("--jobs", type=int, default=2, choices=[1, 2, 3])
    parser.add_argument("--limit", type=int)
    args = parser.parse_args()
    if args.limit is not None and (
        args.command != "verify" or not 1 <= args.limit <= sum(COUNT.values())
    ):
        parser.error("--limit requires verify and a valid founder count")
    if args.command == "native":
        if not args.exe:
            parser.error("supply the pinned executable")
        capture(args.out, args.exe.resolve(), args.jobs)
    elif args.command == "all":
        for split in COUNT:
            dump(args.out, split)
        combine(args.out)
    elif args.command == "combine":
        combine(args.out)
    elif args.command == "verify":
        verify(args.out, args.limit)
    else:
        dump(args.out, args.command)


if __name__ == "__main__":
    main()
