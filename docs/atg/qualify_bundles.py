"""Price named contact bundles on byte-identical historical phase G inputs.

Run from the checkout with the historical results in a sibling directory.

    python3 -B docs/atg/qualify_bundles.py --larch3 build/larch3 \
        --out /tmp/paired --cpus 0,2,4,6
    python3 -B docs/atg/qualify_bundles.py --larch3 build/larch3 \
        --out /tmp/prices --cases d1,d2,d4,d7 --arms direct,bank,check,random,order-direct

'legacy' runs the original guided request. 'direct', 'bank' and 'check'
change pricing at fixed signed order.
'random', 'order-direct' and 'exposure' change order with checked pricing.
'preserve' requests a retained clade at signed order with checked pricing.
'single', 'pair', 'triple' vary the contact cap.
'shape' and 'check-shape' add a separate shape budget to legacy or check.
Only the first request is used to compare quotes across arms. Every
verified materialization and the final interval are independently checked.
"""

import argparse
import os
import subprocess
import sys
from collections import Counter
from concurrent.futures import ThreadPoolExecutor
from itertools import combinations
from pathlib import Path

import qualify_grammar as grammar
from qualify_joint import (
    PANEL,
    ROOT,
    digest,
    invoke,
    ledger,
    read,
    require,
    table,
    write,
)

CASES = PANEL + ["Startmat"]
WIDTH = {"single": 1, "pair": 2, "triple": 3}
PRICERS = ("direct", "bank", "check")
ORDERS = {
    "random": "random",
    "order-direct": "direct",
    "exposure": "exposure",
    "preserve": "signed",
}
ARMS = ("legacy", *PRICERS, *ORDERS, *WIDTH, "shape", "check-shape")
METERS = (
    "trials",
    "contacts",
    "bank_hits",
    "bank_misses",
    "bank_fallbacks",
    "bank_bytes",
    "bank_work",
    "direct_work",
    "triple_realized",
)


def settings(args, spec, arm):
    start = spec["case"] == "Startmat"
    limits = spec["settings"].copy()
    if not args.full:
        limits.update(
            search_seconds=16,
            rounds=1,
            slice_jobs=1,
            proof_work=700_000_000 if start else 300_000_000,
        )
    limits["request_work"] = 3_000_000_000 if start else 100_000_000
    for name in ("proof_work", "request_work", "proof_candidates"):
        if getattr(args, name) is not None:
            limits[name] = getattr(args, name)
    if arm in ("shape", "check-shape"):
        limits["shape_work"] = args.shape_work
    if arm == "preserve":
        limits["preserve_clade"] = True
    if arm not in ("legacy", "shape"):
        limits.update(
            contacts=WIDTH.get(arm, args.contacts),
            bundle_trials=args.bundle_trials,
            bundle_order=ORDERS.get(arm, "signed"),
            bundle_pricing=arm if arm in PRICERS else "check",
        )
    return limits


def literal(run, path, basis, total, ua, pin, triple=None, rescore=False):
    """Reconstruct observations and every changed original from the literal."""
    from repl import check_identity
    from replay import Work, literal_pin, native, parse_tree, sparse_score

    require(path.resolve().is_relative_to(run), "unbound literal")
    graph = native(path)
    tree = parse_tree(graph, literal=True)
    check_identity(basis, tree[0], graph.reference, graph.reference_id)
    require(
        tree[-2:] == (total, ua) and literal_pin(graph, tree) == pin, "stale literal"
    )
    if rescore:
        # Alternate optimal assignments can disagree on the UA contribution.
        score, _ = sparse_score(graph, tree, Work(120_000_000_000))
        require(score == total, "trial has a cheaper assignment")
    sites = Counter(i for _, _, _, changes in graph.edges for i, _ in changes)
    # Each mutation records at most one change. Equality excludes redundant
    # or repeated mutations before the per-site counts can be used.
    require(sum(sites.values()) == total, "noncanonical transitions")
    realized = None
    if triple:
        names = sorted(tree[0])
        ids = {graph.names[u]: u for u, kids in tree[1].items() if not kids}
        parent = {child: u for u, kids in tree[1].items() for child in kids}

        def ancestors(rank):
            node = ids[names[rank]]
            seen = set()
            while node in parent:
                node = parent[node]
                seen.add(node)
            return seen

        a, b, c = map(ancestors, triple)
        realized = bool((a & b) - c)
    return sites, realized


def request(run, basis, records, q):
    """Check all published request trees, including rejected offers."""
    number = q["id"]
    key = f"request-{number:06}"
    before = next(
        e for e in records if e["event"] == "profile" and e["index"] == q["candidate"]
    )
    offer = next(
        (e for e in records if e["event"] == "offer" and e["request"] == number), {}
    )
    path = run / f"{key}.json"
    trace = read(path) if path.exists() and q["status"] != "resource_limit" else {}
    bundle = trace.get("bundles", {})
    prices = bundle.get("prices", [])
    pin = saved = lost = None
    started = None
    if bundle:
        require(len(prices) == bundle["trials"], "incomplete price list")
        require(
            bundle["bank_work"] + bundle["direct_work"] <= bundle["work"] <= q["work"],
            "pricing meter",
        )
        require(
            all(q.get(k, v) == v for k, v in bundle.items() if k in METERS),
            "pricing ledger mismatch",
        )
    if q["verified"]:
        pin = trace["checked_trial"]["literal_sha256"]
        triple = bundle.get("induced_triple")
        after, realized = literal(
            run,
            run / f"{key}.pb",
            basis,
            q["total"],
            q["actual_ua"],
            pin,
            triple,
            rescore=True,
        )
        old, started = literal(
            run,
            Path(before["file"]),
            basis,
            before["total"],
            before["actual_ua"],
            before["literal_sha256"],
            triple,
        )
        if triple:
            require(realized == q["triple_realized"], "induced request shape mismatch")
        saved, lost = sum((old - after).values()), sum((after - old).values())
        require(
            trace["input_total"] == before["total"]
            and trace["literal_sha256"] == before["literal_sha256"],
            "stale starting literal",
        )
        if prices:
            winner = prices[bundle["winner"]]
            require(
                (winner["total"], winner["ua"]) == (q["total"], q["actual_ua"]),
                "proposal differs from winning quote",
            )
            require(
                (saved, lost) == (bundle["saved"], bundle["lost"]),
                "stale site accounting",
            )
            require(
                all(
                    old[i] == a and after[i] == b for i, a, b in bundle["site_changes"]
                ),
                "wrong changed position",
            )
    total = q["total"] if q["verified"] else None
    row = dict(
        id=number,
        epoch=q["epoch"],
        generation=q["generation"],
        input_pin=before["literal_sha256"],
        source_pin=trace.get("source_structure_sha256"),
        status=q["status"],
        verified=q["verified"],
        decision=offer.get("decision"),
        input_total=before["total"],
        total=total,
        ua=q.get("actual_ua"),
        literal_pin=pin,
        saved=saved,
        lost=lost,
        triple_before=started,
        gain=before["total"] - total if total is not None else None,
        work=q["work"],
        peak_bytes=q["peak_bytes"],
        menu_work=bundle.get("work"),
        winner=bundle.get("winner"),
        construction_direction=trace.get(
            "construction_direction", bundle.get("construction_direction")
        ),
        work_capped=bundle.get("work_capped"),
        **{k: q.get(k, bundle.get(k)) for k in METERS},
    )
    return row, prices


def shape_report(run, entries):
    """Reconstruct the effect of delaying the minimum on replayed G4 rows."""
    attempts = [
        e
        for e in entries
        if e.get("format") == "g4-v1"
        and e.get("method") == "shape"
        and e["event"] == "proof"
    ]
    first = next((e for e in attempts if e["verified"]), None)
    single = independent = lower = shared = None
    if first:
        lines = (run / first["dir"] / "proof.txt").read_text().splitlines()
        require(lines[0] == "LARCH3-G4-1 shape", "unknown shape receipt")
        single, independent, x, y, z, lower, _ = map(int, lines[5].split())
        cells = [list(map(int, s.split()[-3:])) for s in lines[6:]]
        totals = [independent + sum(c[i] - min(c) for c in cells) for i in range(3)]
        require(
            totals == [x, y, z] and min(totals) == lower == first["lower_bound"],
            "wrong delayed minimum",
        )
        shared = lower - independent
    return {
        "shape_work": sum(e["work"] for e in attempts),
        "shape_verify": sum(e["verify_work"] for e in attempts),
        "singleton": single,
        "independent": independent,
        "shape_lower": lower,
        "shape_gain": shared,
    }


def run_arm(args, spec, arm, cpu):
    case = spec["case"]
    folder = args.out / case / arm
    folder.mkdir(parents=True)
    run = folder / "run"
    limits = spec["arms"][arm]
    cmd = [
        args.larch3,
        "joint",
        "--shared-grammar",
        "--source",
        spec["files"][0],
        "--donor",
        spec["files"][1],
        "--out",
        str(run),
    ]
    for key, value in limits.items():
        cmd.append("--" + key.replace("_", "-"))
        if value is not True:
            cmd.append(str(value))
    invoke(cmd, folder, "joint", limits["seconds"] + 90)
    # This includes replay in a fresh process, observation identity, literal
    # edge tally (including actual UA), commit and global endpoint checks.
    row = grammar.collect(args, dict(spec, cpu=cpu, settings=limits), "guided", folder)
    entries = ledger(run)
    requests, prices = [], []
    for q in (e for e in entries if e["event"] == "request"):
        info, quotes = request(run, spec["basis"], entries, q)
        requests.append(dict(case=case, arm=arm, **info))
        if q["id"] == 0:
            prices = quotes
    require(len(requests) == row["requests"], "request count")
    require(sum(q["work"] for q in requests) == row["request_work"], "request meter")
    first = requests[0] if requests else {}
    row.update(
        arm=arm,
        request_status=first.get("status"),
        proposal=first.get("total"),
        direct_gain=first.get("gain"),
        decision=first.get("decision"),
        **{k: first.get(k) for k in METERS},
    )
    row.update(shape_report(run, entries))
    for k in ("lower", "upper"):
        row["phase_c_" + k] = row.pop("previous_" + k)
    print(
        case,
        arm,
        row["lower"],
        row["upper"],
        row["checked"],
        row["proposal"],
        row["trials"],
        row["decision"],
        flush=True,
    )
    return row, requests, prices


def compare(first, second):
    a, left, p = first
    b, right, q = second

    def gain(x, y, k):
        return x[k] - y[k] if x[k] is not None and y[k] is not None else None

    n = 0
    if left and right and left[0]["verified"] and right[0]["verified"]:
        for k in ("input_pin", "source_pin", "generation", "epoch"):
            require(left[0][k] == right[0][k], f"unmatched first request {k}")
        if a["arm"] == "legacy" and q and q[0]["ids"] == [None]:
            require(
                (left[0]["total"], left[0]["ua"]) == (q[0]["total"], q[0]["ua"]),
                "control trial differs",
            )
    if p and q and a["arm"] in PRICERS and b["arm"] in PRICERS:
        for x, y in zip(p, q):
            for k in ("method", "opening", "ids", "total", "ua"):
                require(x[k] == y[k], f"pricing changed signed request {n} {k}")
            n += 1
    return {
        "case": a["case"],
        "reference": a["arm"],
        "challenger": b["arm"],
        "common_prefix": n,
        "reference_prices": len(p),
        "challenger_prices": len(q),
        "proposal_gain": gain(a, b, "proposal"),
        "literal_gain": gain(a, b, "checked"),
        "upper_gain": gain(a, b, "upper"),
        "lower_gain": gain(b, a, "lower"),
        "gap_reduction": gain(a, b, "gap"),
        "same_literal": a["literal_sha256"] == b["literal_sha256"],
        "request_work_saved": gain(a, b, "request_work"),
        "wall_saved_s": round(gain(a, b, "wall_s"), 6),
    }


def lane(args, cpu, tasks):
    os.sched_setaffinity(0, {cpu})
    rows, requests, comparisons, failures = [], [], [], []
    for spec in tasks:
        done = {}
        for arm in spec["order"]:
            try:
                result = run_arm(args, spec, arm, cpu)
                rows.append(result[0])
                requests.extend(result[1])
                done[arm] = result
            except (
                OSError,
                ValueError,
                TypeError,
                KeyError,
                IndexError,
                StopIteration,
                AssertionError,
                subprocess.SubprocessError,
            ) as err:
                failures.append((spec["case"], arm, repr(err)))
                print(failures[-1], file=sys.stderr, flush=True)
        for a, b in combinations(args.arms, 2):
            if a in done and b in done:
                try:
                    comparisons.append(compare(done[a], done[b]))
                except (ValueError, KeyError, TypeError) as err:
                    failures.append((spec["case"], a, b, repr(err)))
                    print(failures[-1], file=sys.stderr, flush=True)
    return rows, requests, comparisons, failures


def main():
    parser = argparse.ArgumentParser(
        description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter
    )
    parser.add_argument("--larch3", type=Path, required=True)
    parser.add_argument("--out", type=Path, required=True)
    parser.add_argument("--archive", type=Path, default=grammar.ARCHIVE)
    parser.add_argument("--cpus", default=str(min(os.sched_getaffinity(0))))
    parser.add_argument("--cases", default=",".join(CASES))
    parser.add_argument("--arms", default="legacy,check")
    parser.add_argument("--contacts", type=int, choices=range(1, 5), default=4)
    parser.add_argument("--bundle-trials", type=int, default=16)
    parser.add_argument("--shape-work", type=int, default=300_000_000)
    parser.add_argument("--proof-work", type=int)
    parser.add_argument("--proof-candidates", type=int, choices=range(7))
    parser.add_argument("--request-work", type=int)
    parser.add_argument(
        "--full",
        action="store_true",
        help="restore archived proof, search and round allowances",
    )
    parser.add_argument("--plan-only", action="store_true")
    args = parser.parse_args()
    args.larch3 = str(args.larch3.resolve(strict=True))
    args.archive = args.archive.resolve(strict=True)
    args.out = args.out.resolve()
    args.phase_c = False
    cpus = list(map(int, args.cpus.split(",")))
    args.arms = args.arms.split(",")
    cases = args.cases.split(",")
    for group, options in (
        (args.arms, ARMS),
        (cases, CASES),
        (cpus, os.sched_getaffinity(0)),
    ):
        if len(set(group)) != len(group) or set(group) - set(options):
            parser.error(f"choose distinct values from {options}")
    if args.out.exists() or args.out.is_relative_to(args.archive):
        parser.error("choose a fresh output directory outside the input archive")
    if not 1 <= args.bundle_trials <= 4096:
        parser.error("use 1 to 4096 trials")
    if any(
        v is not None and v < 1
        for v in (args.shape_work, args.proof_work, args.request_work)
    ):
        parser.error("use positive work limits")
    tests = ROOT / "tests/topology_certify"
    sys.path.insert(0, str(tests))
    args.out.mkdir(parents=True)
    # Keep one immutable checker even during development of separate proofs.
    frozen = args.out / "larch3_joint_replay.py"
    frozen.write_bytes(grammar.REPLAY.read_bytes())
    grammar.REPLAY = frozen
    paths = [
        Path(args.larch3),
        Path(__file__).resolve(),
        Path(grammar.__file__),
        frozen,
        ROOT / "docs/atg/qualify_joint.py",
        tests / "repl.py",
        tests / "replay.py",
    ]
    pins = {str(p): digest(p) for p in paths}
    specs = [grammar.trial(args.archive, c, pins) for c in cases]
    loads = dict.fromkeys(cpus, 0)
    for spec in sorted(
        specs, key=lambda t: -sum(r["wall_ns"] for r in t["prior"].values())
    ):
        cpu = min(loads, key=loads.get)
        loads[cpu] += sum(r["wall_ns"] for r in spec["prior"].values())
        spec["cpu"] = cpu
        spec["order"] = args.arms if spec["order"][0] == "guided" else args.arms[::-1]
        spec["arms"] = {a: settings(args, spec, a) for a in args.arms}
    write(
        args.out / "PLAN.json",
        {"pins": pins, "arms": args.arms, "argv": sys.argv, "trials": specs},
    )
    if args.plan_only:
        return 0
    with ThreadPoolExecutor(max_workers=len(cpus)) as pool:
        jobs = [
            pool.submit(lane, args, c, [t for t in specs if t["cpu"] == c])
            for c in cpus
        ]
        rows, requests, comparisons, failures = (
            [row for group in groups for row in group]
            for groups in zip(*(job.result() for job in jobs))
        )
    for k, h in pins.items():
        if digest(Path(k)) != h:
            failures.append((k, "pin changed"))
    for name, data in (("runs", rows), ("requests", requests), ("paired", comparisons)):
        table(
            args.out / f"{name}.tsv",
            sorted(data, key=lambda row: cases.index(row["case"])),
        )
    write(args.out / "failures.json", failures)
    return int(bool(failures))


if __name__ == "__main__":
    sys.exit(main())
