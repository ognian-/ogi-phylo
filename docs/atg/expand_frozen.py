"""Frozen historical fixed-donor panel. Generate native results before grading.

Run e.g. python3 -B docs/atg/expand_frozen.py run OUT --binary build/larch3
then python3 -B docs/atg/expand_frozen.py grade OUT.
"""

import argparse
import math
import os
import sys
from concurrent.futures import ThreadPoolExecutor
from itertools import combinations
from pathlib import Path
from queue import Empty, SimpleQueue

from d1_contacts import ARCHIVE
from d1_frontier import subsets
from qualify_joint import digest, invoke, read, require, table, write
from root_qualify import CASES, exact_scores, inputs

HISTORY = ARCHIVE / "atg-root.m5SE6Evt/history"
ORDERS = ("direct", "random", "contraction", "spectral")
STEPS = (0, 1, 4, 8, 16, 24, 32, 47)
SEED = 799403361


def sources(case):
    if case != "cross":
        return inputs(case)
    x = ARCHIVE / "atg-joint.Ln5gNkRl/cross"
    paths = [x / "proofs/witness.pb", x / "second/witness.pb", *inputs("FHB")]
    require(
        [digest(p) for p in paths[:2]]
        == [
            "bf3fd62a714f4e1f00ffc1f0d02c6536ab25a0e3a6f6fecb881c1d167a987ad8",
            "bf9eef054968992bd9b2b398eff964f016f0098786551d17295255cd19dd343b",
        ],
        "cross inputs changed",
    )
    return paths


def check_cross(path):
    """Audit the additional pair of archived witnesses on this panel."""
    from root_qualify import Menu, Union, verify_witness

    union = Union()
    for p in sources("cross"):
        union.add(p)
    m = Menu(union)
    record = {}
    for arm in ("repair", "exchange"):
        old = HISTORY.parent / "cross" / arm
        r = read(old / "RESULT.json")
        witness = old / "witness.pb"
        root, marks = verify_witness(m, witness, r["total"], r["ua"])
        record[arm] = {
            "root": root,
            "marks": marks,
            "total": r["total"],
            "ua": r["ua"],
            "sha256": digest(witness),
        }
    path.parent.mkdir(parents=True, exist_ok=True)
    write(path, record)


def jobs(residual=False, boundary=False):
    if boundary:
        for order, k in zip((*ORDERS, "residual"), (25, 45, 38, 37, 14), strict=True):
            yield ("FHB", order, k, False)
        return
    if residual:
        for k in (15, 16, 47, 1, 4, 8, 24, 32):
            yield ("FHB", "residual", k, False)
        yield ("FHB", "direct", 47, False)
        yield ("FHB", "direct", 47, True)
        yield ("FHB", "plain", None, False)
        for order in ORDERS:
            yield ("FHB", order, 15, False)
        return
    # Visit a partial prefix of all orders, then full and negative controls.
    for k in (16, 47):
        for order in ORDERS:
            yield ("FHB", order, k, False)
    for k in (47, 16, 0):
        yield ("FHB", "direct", k, True)
    for order in ("plain", "exchange"):
        yield ("FHB", order, None, False)
    for case in ["cross", *CASES[1:]]:
        yield (case, "direct", 47, False)
    for k in STEPS:
        if k not in (16, 47):
            for order in ORDERS:
                yield ("FHB", order, k, False)


def target(out, job):
    case, order, k, cold = job
    tag = order if k is None else f"{order}-{k}" + ("-cold" if cold else "")
    return out / "native" / case / tag


def run(args):
    binary = args.binary.resolve(strict=True)
    cpus = list(map(int, args.cpus.split(",")))
    require(
        set(cpus) <= os.sched_getaffinity(0) and len(cpus) == len(set(cpus)), "CPU list"
    )
    todo = SimpleQueue()
    out = args.out
    out.mkdir(parents=True)
    files = {case: sources(case) for case in [*CASES, "cross"]}
    pins = {str(p): digest(p) for paths in files.values() for p in paths}
    pins[str(binary)] = digest(binary)
    write(
        out / "PLAN.json",
        {
            "argv": sys.argv,
            "jobs": list(jobs(args.residual, args.boundary)),
            "pins": pins,
            "driver": digest(Path(__file__)),
        },
    )
    for job in jobs(args.residual, args.boundary):
        todo.put(job)

    def lane(cpu):
        while True:
            try:
                job = todo.get_nowait()
            except Empty:
                return
            case, order, k, cold = job
            d = target(out, job)
            d.mkdir(parents=True)
            paths = files[case]
            cmd = [
                "taskset",
                "-c",
                cpu,
                binary,
                "joint",
                "--root-exchange" if order == "exchange" else "--root-repair",
                "--source",
                paths[0],
                "--out",
                d / "run",
                "--seconds",
                300,
                "--memory-mib",
                4096,
                "--root-work",
                60_000_000_000,
            ]
            for p in paths[1:]:
                cmd.extend(("--donor", p))
            if k is not None:
                cmd.extend(("--root-expand", k, "--root-order", order, "--seed", SEED))
                if cold:
                    cmd.append("--root-cold")
            info = invoke(list(map(str, cmd)), d, "native", 360)
            rc = info["returncode"]
            if rc == 2:
                raise RuntimeError(f"invalid invocation {d}")
            summary = read(d / "run/RESULT.json")
            print(
                cpu,
                case,
                d.name,
                rc,
                summary["total"],
                summary.get("expansion", {}).get("supports"),
                info["elapsed_s"],
                flush=True,
            )
            require(rc == 0 and summary["verified"], f"unverified {d}")

    with ThreadPoolExecutor(max_workers=len(cpus)) as pool:
        list(pool.map(lane, cpus))
    require(all(digest(Path(p)) == h for p, h in pins.items()), "input modified")


def history():
    manifest = HISTORY / "SHA256SUMS"
    require(
        digest(manifest)
        == "1518a808f3bf75069d31fc3e337744b56160eb42568147c71b7ba04bea9e0665",
        "earlier references changed",
    )
    pins = {
        HISTORY / name: h
        for h, name in (r.split("  ", 1) for r in manifest.read_text().splitlines())
    }

    def pinned(path):
        require(digest(path) == pins[path], f"changed {path}")
        return read(path)

    cases = {}
    for case in CASES:
        ref = HISTORY / "final"
        replay = {
            tuple(t["marks"]): t
            for t in pinned(HISTORY / "oracle" / case / "replay.json")
        }
        if case not in ("FHB", "FB", "FBH"):
            pinned(HISTORY / "truth" / case / "truth.json")
        scores = exact_scores(HISTORY, case, replay)
        previous = ref / "repair" / case / "run"
        pinned(previous / "trace.json")
        pinned(previous / "RESULT.json")
        witnesses = pinned(ref / "grade" / case / "witnesses.json")
        cases[case] = (scores, previous, witnesses["repair"]["sha256"])
    cross = HISTORY.parent / "cross/repair"
    require(
        digest(cross / "trace.json")
        == "ea0e6852d9ebf9c5795f8676f9918c0d5852bbd14f39de281e3da2b96b7af722",
        "cross trace",
    )
    cases["cross"] = (
        {(): 59406},
        cross,
        "712959ecf602fddf87222db95638f7e960a5fbd0ed58e2f5462ffd95c42ff172",
    )
    seal = pinned(HISTORY / "expand/FHB/sealed.json")
    prior = pinned(HISTORY / "expand/FHB/replay.json")
    missing = {tuple(s): v for s, v in pinned(HISTORY / "grade-expand/FHB/expand.json")}
    return cases, seal, prior, missing


def conditional(scores, allowed, pivot):
    """Project exact enabled-menu values into the optional-pivot grammar."""
    best = {}
    for marks, cost in scores.items():
        key = tuple(i for i in marks if i != pivot)
        if len(key) <= 3 and allowed.issuperset(marks):
            best[key] = min(cost, best.get(key, math.inf))
    return {
        s: c
        for s, c in best.items()
        if not any(t != s and best.get(t, math.inf) <= c for t in subsets(s))
    }


def uniform(seal, missing):
    """Exact random prefix distribution by projecting onto the useful marks."""
    seeds = set(seal["seed"])
    size = len(set(seal["keep"]) - seeds)
    needs = [set(s) - seeds for s in missing]
    relevant = sorted(set().union(*needs))
    # Every subset of the eleven relevant marks has equal multiplicity at a
    # fixed cardinality. Complete the sample with arbitrary irrelevant marks.
    hist = []
    for n in range(len(relevant) + 1):
        outcomes = [
            sum(a <= set(choice) for a in needs) for choice in combinations(relevant, n)
        ]
        hist.append(outcomes)
    for k in range(size + 1):
        observations = [
            (x, math.comb(size - len(relevant), k - n))
            for n, row in enumerate(hist)
            if 0 <= k - n <= size - len(relevant)
            for x in row
        ]
        count = math.comb(size, k)
        require(count == sum(m for x, m in observations), "sampling count")
        mu = sum(x * m for x, m in observations) / count
        sd = math.sqrt(sum((x - mu) ** 2 * m for x, m in observations) / count)
        yield {
            "k": k,
            "mean": round(mu, 5),
            "sd": round(sd, 5),
            "ceiling": max(x for x, m in observations),
        }


def audit(out, job, ref):
    cases, seal, prior, missing = ref
    case, order, k, cold = job
    scores, previous, pin = cases[case]
    d = target(out, job)
    run = d / "run"
    report = read(run / "RESULT.json")
    receipt = read(d / "native.json")
    require(
        report["verified"]
        and report["stop"] == "verified"
        and receipt["returncode"] == 0,
        "invalid completion",
    )
    body = {
        "case": case,
        "order": order,
        "k": k,
        "cold": cold,
        "total": report["total"],
        "ua": report["ua"],
        "work": report["work"],
        "products": report["products"],
        "peak_bytes": report["peak_bytes"],
        "elapsed_s": receipt["elapsed_s"],
    }
    if order == "exchange":
        full = HISTORY / "final/full/FHB/run"
        require(
            digest(run / "witness.pb") == digest(full / "witness.pb")
            and report["total"] == read(full / "RESULT.json")["total"],
            "exchange changed",
        )
        return body, {}
    trace = read(run / "trace.json")
    baseline = read(previous / "trace.json")
    require(
        trace["offers"] == baseline["offers"] and trace["roots"] == baseline["roots"],
        "first pass changed",
    )
    old = read(previous / "RESULT.json")
    require(
        (report["total"], report["ua"]) == (old["total"], old["ua"])
        and digest(run / "witness.pb") == pin,
        "winner changed",
    )
    if k is None:
        require("expansion" not in report, "unrequested expansion")
        return body, {}
    x = report["expansion"]
    t = trace["expansion"]
    require(all(t[key] == v for key, v in x.items()), "trace and result disagree")
    # The follow-up binary also records whether the residual feature ran.
    x.setdefault("residual_used", False)
    t.setdefault("residual_used", False)
    require(
        x["order"] == order
        and x["cold"] == cold
        and x["before"] == report["total"]
        and x["winner"] is None,
        "settings or score",
    )
    seeds = set(t["seed_ids"])
    ids = [m["id"] for m in t["menu"]]
    require(
        len(ids) == len(set(ids)) == x["neighbors"]
        and not seeds.intersection(ids)
        and len(seeds) == x["seeds"]
        and x["added"] == min(len(ids), k),
        "candidate counts",
    )
    initial = {
        tuple(row["marks"])
        for row in trace["offers"]
        if scores.get(tuple(row["marks"])) == row["total"]
    }
    require(seeds == set().union(*initial), "unexpected seed set")
    pivot = x["pivot"]
    allowed = seeds | set(ids[:k])
    observed = {}
    actual = {}
    for row in t["frontier"]:
        s = tuple(row["marks"])
        nominal = tuple(i for i in s if i != pivot)
        require(
            nominal not in observed
            and allowed.issuperset(s)
            and tuple(sorted(set(s))) == s,
            "bad conditional key",
        )
        observed[nominal] = row["total"]
        actual[s] = row["total"]
    if not seeds:
        require(x["stop"] == "no_seeds" and not observed, "unexpected empty expansion")
    else:
        require(
            x["stop"] == "complete"
            and x["active"] + x["reused"] == report["partitions"],
            "incomplete expansion",
        )
        require(
            observed == conditional(scores, allowed, pivot)
            and min(observed.values()) == x["best"],
            "wrong conditional frontier",
        )
        require(len(observed) == x["supports"], "support count")
    hits = {s for s, c in actual.items() if s and scores.get(s) == c}
    new = hits - initial
    if case in ("FHB", "FBH"):
        require(
            pivot == 10572
            and seeds == set(seal["seed"])
            and seeds | set(ids) == set(seal["keep"]),
            "FHB vocabulary",
        )
        expected = {
            tuple(r["used"]): r["total"] for r in prior if allowed.issuperset(r["used"])
        }
        require(
            actual == expected and new == {s for s in missing if allowed.issuperset(s)},
            "historical coverage mismatch",
        )
    indexed = (
        x["selection_work"] + x["index_work"] + x["chart_work"] + x["frontier_work"]
    )
    data = {
        **body,
        **{("extra_" + key if key == "products" else key): v for key, v in x.items()},
        "expansion_work": indexed,
        "known": len(initial),
        "new": len(new),
        "union": len(hits | initial),
        "truth": len(scores) - 1,
    }
    return data, t


def grade(out, residual):
    ref = history()
    records = []
    controls = []
    traces = {}
    for followup in [False, True] if residual else [False]:
        base = out.parent if residual and not followup else out
        manifest = read(base / "PLAN.json")
        require(
            all(digest(Path(p)) == h for p, h in manifest["pins"].items()),
            "stale source",
        )
        require(manifest["jobs"] == list(map(list, jobs(followup))), "plan changed")
        for job in jobs(followup):
            row, t = audit(base, job, ref)
            row["followup"] = followup
            if t:
                if job in traces:
                    prior = next(
                        r
                        for r in records
                        if r["case"] == job[0]
                        and r["order"] == job[1]
                        and r["k"] == job[2]
                        and r["cold"] == job[3]
                    )
                    require(
                        t == traces[job] and row["work"] == prior["work"],
                        "release parity changed",
                    )
                records.append(row)
                traces[job] = t
            else:
                controls.append(row)
    for k in (0, 16, 47):
        for key in ("seed_ids", "menu", "frontier"):
            require(
                traces["FHB", "direct", k, True][key]
                == traces["FHB", "direct", k, False][key],
                "cold replay mismatch",
            )
    require(
        traces["FHB", "direct", 47, False] == traces["FBH", "direct", 47, False],
        "donor order changed expansion",
    )
    curves = list(uniform(ref[1], ref[3]))
    orders = (*ORDERS, "residual") if residual else ORDERS
    for order in orders:
        ranking = traces["FHB", order, 47, False]["menu"]
        for k, r in enumerate(curves):
            pool = set(ref[1]["seed"]) | {m["id"] for m in ranking[:k]}
            r[order] = sum(pool.issuperset(s) for s in ref[3])
            if k > 0 and ("FHB", order, k, False) in traces:
                require(
                    ranking == traces["FHB", order, k, False]["menu"],
                    "prefix rank differs",
                )
    rows = [r for r in records if r["case"] == "FHB"]
    plain = next(r["work"] for r in controls if r["order"] == "plain")
    require(
        all(r["work"] == plain for r in controls if r["order"] == "plain"),
        "plain work changed",
    )
    for r in rows:
        r["versus_plain"] = r["work"] - plain
    for r in records:
        if r["case"] != "FHB":
            r["versus_plain"] = None
    table(out / "controls.tsv", controls)
    table(
        out / "measured.tsv",
        sorted(rows, key=lambda r: (r["k"], r["cold"], r["order"])),
    )
    table(
        out / "panel.tsv",
        [
            r
            for r in records
            if r["order"] == "direct"
            and r["k"] == 47
            and not r["cold"]
            and not r["followup"]
        ],
    )
    table(out / "coverage.tsv", curves)
    # Counterfactual upper envelope over the measured prefixes of
    # each policy. An actual scheduler cannot know the best outcome in advance.
    envelope = []
    for cap in sorted({r["work"] for r in rows if not r["cold"]}):
        hits = {
            order: max(
                [0]
                + [
                    r["new"]
                    for r in rows
                    if r["order"] == order and not r["cold"] and r["work"] <= cap
                ]
            )
            for order in orders
        }
        envelope.append({"total_work": cap, "above_plain": cap - plain, **hits})
    table(out / "envelope.tsv", envelope)
    table(
        out / "orders.tsv",
        [
            {
                "order": order,
                "area": sum(row[order] for row in curves),
                "all_39": next(row["k"] for row in curves if row[order] == 39),
                "native_runs": sum(r["order"] == order and not r["cold"] for r in rows),
            }
            for order in orders
        ],
    )
    print("verified", len(records), "expansions plus", len(controls), "controls")


def possible(menu, pivot, allowed, roots):
    """Minimum nonpivot marks needed to use each candidate and the pivot together."""
    from heapq import nsmallest

    # Every unused sibling has an unmarked completion, so forcing the
    # pivot in a subtree costs only the path down to its parent.
    inf = math.inf
    down = {}
    via = {}
    slots = {}
    for p in menu.order:
        slots[p] = [
            [
                (c, a, int(a is not None and a != pivot))
                for c, a in slot
                if a is None or a in allowed
            ]
            for slot in menu.slots.get(p, ())
        ]
        via[p] = nsmallest(
            2,
            (
                (min(0 if a == pivot else cost + down[c] for c, a, cost in slot), j)
                for j, slot in enumerate(slots[p])
            ),
        )
        down[p] = via[p][0][0] if via[p] else inf
    # With the chosen edge fixed, its context can contain the pivot
    # above the parent, in another slot, or below the chosen child.
    plain = {p: 0 if p in roots else inf for p in menu.order}
    armed = dict.fromkeys(menu.order, inf)
    costs = {}
    for p in reversed(menu.order):
        for j, slot in enumerate(slots[p]):
            sibling = next((v for v, i in via[p] if i != j), inf)
            outside = min(armed[p], plain[p] + sibling)
            for c, a, cost in slot:
                plain[c] = min(plain[c], plain[p] + cost)
                armed[c] = min(armed[c], plain[p] if a == pivot else outside + cost)
                if a is not None and a != pivot:
                    costs[a] = cost + min(outside, plain[p] + down[c])
    return costs


def reach(out):
    from collections import Counter

    from root_qualify import Menu, Union

    u = Union()
    for path in sources("FHB"):
        u.add(path)
    menu = Menu(u)
    trace = read(target(out, ("FHB", "direct", 47, False)) / "run/trace.json")
    x = trace["expansion"]
    pivot = x["pivot"]
    seeds = set(x["seed_ids"])
    extras = {row["id"] for row in x["menu"]}
    root = Counter(
        r["root"] for r in trace["offers"] if pivot in r["marks"]
    ).most_common(1)[0][0]
    rankings = {}
    for order in (*ORDERS, "residual"):
        base = out / "residual" if order == "residual" else out
        t = read(target(base, ("FHB", order, 47, False)) / "run/trace.json")
        rankings[order] = [r["id"] for r in t["expansion"]["menu"]]
    reachability = {}
    for name, roots in (
        ("all", menu.tops),
        (str(root), [p for p in menu.tops if menu.rank[p] == root]),
    ):
        costs = possible(menu, pivot, seeds | extras, roots)
        reachability[name] = sorted(
            (a, None if costs[a] == math.inf else costs[a]) for a in extras
        )
    write(out / "reachable.json", reachability)
    missing = history()[3]
    rows = []
    for name, pairs in reachability.items():
        for limit in (1, 2, 3):
            eligible = {a for a, n in pairs if n is not None and n <= limit}
            row = {"roots": name, "limit": limit, "eligible": len(eligible)}
            for order, ranking in rankings.items():
                priority = [a for a in ranking if a in eligible]
                hits = [
                    sum((set(s) - seeds) <= set(priority[:k]) for s in missing)
                    for k in range(len(priority) + 1)
                ]
                row["ceiling"] = hits[-1]
                row[order] = hits.index(len(missing)) if len(missing) in hits else None
            rows.append(row)
    table(out / "reachable.tsv", rows)


def boundary(out):
    manifest = read(out / "PLAN.json")
    require(
        manifest["jobs"] == list(map(list, jobs(boundary=True))),
        "boundary plan changed",
    )
    require(
        all(digest(Path(p)) == h for p, h in manifest["pins"].items()),
        "boundary inputs",
    )
    ref = history()
    table(out / "points.tsv", [audit(out, j, ref)[0] for j in jobs(boundary=True)])


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("mode", choices=("run", "grade", "check-cross", "reach"))
    parser.add_argument("out", type=Path)
    parser.add_argument("--binary", type=Path)
    parser.add_argument(
        "--boundary",
        action="store_true",
        help="additional retrospective coverage checks",
    )
    parser.add_argument(
        "--residual",
        action="store_true",
        help="additional ranking arm, in a child of the first batch",
    )
    parser.add_argument("--cpus", default=str(min(os.sched_getaffinity(0))))
    args = parser.parse_args()
    args.out = args.out.resolve()
    if args.mode == "reach":
        reach(args.out)
    elif args.mode == "grade" and args.boundary:
        boundary(args.out)
    elif args.mode == "check-cross":
        check_cross(args.out)
    elif args.mode == "run":
        if not args.binary:
            parser.error("--binary required")
        run(args)
    else:
        grade(args.out, args.residual)


if __name__ == "__main__":
    main()
