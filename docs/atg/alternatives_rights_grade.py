"""Audit each paid publication and compare frozen NNI policies with paired controls."""

import argparse
import itertools
from collections import Counter
from functools import cache
from pathlib import Path

import numpy as np

from alternatives_rights import (
    SEED,
    digest,
    read,
    read_rows,
    require,
    seal,
    table,
    verify_pins,
)
from alternatives_rights_pay import STAGES, ledger
from alternatives_rights_price import MODES, validate_owner
from bundles_paired_live import METER
from response_work import intake

METHODS = ("none", *MODES, "spectral")
CAPS = (64, 128, 256, 512)
LABELS = ("price", "delivery", "job2", "job4", "job6", "job8")


def intervals(values):
    """Negative favors the tested method for an upper-bound comparison."""
    z = np.asarray(values, dtype=np.int64)
    require(len(z) > 0, "no pairs")
    samples = (
        np.random.default_rng(SEED)
        .choice(z, size=(5000, len(z)), replace=True)
        .sum(axis=1)
    )
    lo, hi = np.percentile(samples, [2.5, 97.5])
    return {
        "n": len(z),
        "difference": int(z.sum()),
        "wins": int((z < 0).sum()),
        "ties": int((z == 0).sum()),
        "losses": int((z > 0).sum()),
        "low": float(lo),
        "high": float(hi),
    }


@cache
def publications(folder, receipt, work):
    """Trace exact completed snapshots and independent verifications in ledger order."""
    run = folder / "run"
    result = read(run / "RESULT.json")
    audit = folder / "check.stdout"
    require(digest(audit) == receipt, "tampered replay")
    evidence = {e["dir"]: e for e in read(audit)["evidence"]}
    points = []
    profiles = proof = verify = lower = session = jobs = 0
    score = None
    for event in ledger(run):
        tag = event["event"]
        if tag == "profile":
            profiles += event["work"]
            continue
        if tag == "restore":
            profiles += intake(run, [], [{**event, "snapshot": "import"}])
            manifest = run / "import/COMMIT.txt"
            require(
                manifest.read_text().splitlines()[-1] == event["commit_sha256"],
                "changed restore",
            )
            profiles += manifest.stat().st_size
            continue
        if tag == "commit":
            profiles += intake(run, [], [event])
            require(score is None or event["total"] <= score, "nonmonotone commit")
            score = event["total"]
            jobs = event["jobs"]
            usage = sum(event[k] for k in METER)
            require(session <= usage, "reset counters")
            session = usage
            name = event["snapshot"]
        elif tag == "proof":
            require(
                event["work"] <= event["proof_allowance"]
                and event["verify_work"] <= event["verify_allowance"]
                and not event["guide_work"],
                "cap",
            )
            proof += event["work"]
            verify += event["verify_work"]
            name = event["dir"]
            require((name in evidence) == event["verified"], "verification status")
            if event["verified"]:
                e = evidence.pop(name)
                require(
                    e["lower_bound"] == event["lower_bound"]
                    and e["snapshot"] == event["snapshot"],
                    "verification owner",
                )
                lower = max(lower, e["lower_bound"])
        else:
            continue
        require(score is not None and lower <= score, "invalid published interval")
        points.append(
            {
                "point": name,
                "jobs": jobs,
                "score": score,
                "floor": lower,
                "paid": session + profiles + verify + proof,
            }
        )
    require(
        not evidence
        and points
        and profiles == result["profile_work"]
        and proof == result["fresh_proof_work"]
        and verify == result["fresh_verify_work"]
        and not result["price_work"]
        and points[-1]["paid"] == work
        and lower == (result["lower_bound"] or 0),
        (
            "unbalanced ledger",
            folder,
            evidence,
            profiles,
            result["profile_work"],
            proof,
            result["fresh_proof_work"],
            verify,
            result["fresh_verify_work"],
            points[-1]["paid"],
            work,
            lower,
            result["lower_bound"],
        ),
    )
    return points


def path_events(parts, quote):
    """Expand a logical policy. Charge its own quote once even if two donors coincide."""
    prefix = lower = jobs = 0
    result = []
    for name, row in parts:
        if name == "job2":
            prefix += quote
        for e in publications(Path(row["folder"]), row["receipt"], int(row["work"])):
            lower = max(lower, e["floor"])
            require(lower <= e["score"], "proof exceeds subsequent upper bound")
            result.append(
                {
                    **e,
                    "phase": name,
                    "floor": lower,
                    "paid": prefix + e["paid"],
                    "jobs": jobs + e["jobs"],
                }
            )
        jobs = result[-1]["jobs"]
        prefix = result[-1]["paid"]
    return result


def last(points, cap):
    require(
        all(b["paid"] >= a["paid"] for a, b in itertools.pairwise(points)),
        "out of order",
    )
    return next((e for e in reversed(points) if e["paid"] <= cap), None)


def charge(q, rows):
    return int(q["producer_work"]) + sum(int(e["work"]) for e in rows)


def evaluate(archive):
    root = archive / "rights"
    base = {
        r["case"]: {**r, "folder": str(Path(r["snapshot"]).parent.parent)}
        for r in read_rows(archive / "panel/roster.tsv")
    }
    broad = {r["case"]: r for r in read_rows(root / "roster.tsv")}
    stages = {
        n: {(r["case"], r["branch"]): r for r in read_rows(root / v[2])}
        for n, v in STAGES.items()
    }
    mapping = read_rows(root / "mapping.tsv")
    expected = {(c, m) for c in base for m in METHODS}
    require(
        {(q["case"], q["method"]) for q in mapping} == expected
        and len(mapping) == len(expected),
        "missing policy",
    )
    require(
        all(
            set(v) == {(r["case"], r["branch"]) for r in mapping}
            for v in stages.values()
        ),
        "missing trajectory",
    )
    costs = []
    trajectories = []
    for q in mapping:
        case = q["case"]
        k = (case, q["branch"])
        rows = [base[case], broad[case], *(v[k] for v in stages.values())]
        for r in rows[1:]:
            validate_owner(r)
        a, b, d, f, h = rows
        require(
            int(h["admission"]) == int(q["admission"])
            and int(h["price"]) == int(q["price"])
            and int(h["delivery"]) <= int(q["price"])
            and h["score"] == h["job8"]
            and h["job4"] == f["score"]
            and h["job2"] == d["score"],
            "mapping",
        )
        parts = list(
            zip(("initial", "broad", "job2", "job4", "job8"), rows, strict=True)
        )
        events = path_events(parts, int(q["producer_work"]))
        require(
            events[-1]["paid"]
            == charge(q, rows)
            == int(h["cumulative"]) + int(q["producer_work"])
            and events[-1]["floor"] == int(h["retained"] or 0)
            and events[-1]["jobs"] == 8,
            "paid prefix",
        )
        label = {"case": case, "method": q["method"], "branch": q["branch"]}
        for millions in CAPS:
            cut = last(events, millions * 1_000_000)
            costs.append(
                {
                    **label,
                    "cap_m": millions,
                    "covered": int(cut is not None),
                    **(cut or {}),
                }
            )
        trajectories.append(
            {
                **label,
                "initial": int(a["admission"]),
                "broad": int(b["admission"]),
                **{key: int(h[key]) for key in LABELS},
                "work2": charge(q, rows[:3]),
                "work4": charge(q, rows[:4]),
                "work8": charge(q, rows),
                "floor2": int(d["retained"] or 0),
                "floor4": int(f["retained"] or 0),
                "floor8": int(h["retained"] or 0),
                "quote": int(q["producer_work"]),
                "proxy": int(q["proxy"]),
                "solve_s": round(
                    float(a["solve_cpu"])
                    + sum(float(v["paid_cpu"]) for v in rows[1:])
                    + float(q["producer_cpu"]),
                    6,
                ),
                "replay_s": round(
                    float(a["check_cpu"])
                    + sum(float(v["replay_cpu"]) for v in rows[1:]),
                    6,
                ),
                "peak_kib": max(
                    int(a["rss_kib"]), *(int(r["peak_kib"]) for r in rows[1:])
                ),
            }
        )
    return trajectories, costs


def group(items, method):
    return {r["case"]: r for r in items if r["method"] == method}


def pair(rows, control, method, label, key, work, floor):
    a = group(rows, control)
    b = group(rows, method)
    valid = [c for c in a if key in b[c] and key in a[c]]
    proofs = [c for c in valid if b[c][floor] and a[c][floor]]
    return {
        "method": method,
        "control": control,
        "metric": label,
        **intervals([b[c][key] - a[c][key] for c in valid]),
        "work_delta": sum(b[c][work] - a[c][work] for c in valid) if work else "",
        "proof_pairs": len(proofs),
        "lower_delta": sum(b[c][floor] - a[c][floor] for c in proofs),
        "lower_improved": sum(b[c][floor] > a[c][floor] for c in proofs),
        "lower_regressed": sum(b[c][floor] < a[c][floor] for c in proofs),
    }


def summarize(trajectories, costs, prices):
    comparisons = []
    budgets = []
    totals = []
    quotes = []
    leads = []
    for method in METHODS:
        y = list(group(trajectories, method).values())
        sums = {
            k: sum(r[k] for r in y)
            for k in (
                "initial",
                "broad",
                *LABELS,
                "work2",
                "work4",
                "work8",
                "quote",
                "proxy",
                "floor2",
                "floor4",
                "floor8",
            )
        }
        totals.append(
            {
                "method": method,
                **sums,
                "donors": sum(r["price"] < r["broad"] for r in y),
                "chart_extra": sum(r["delivery"] < r["price"] for r in y),
                **{
                    f"verified{i}": sum(r[f"floor{i}"] > 0 for r in y)
                    for i in [2, 4, 8]
                },
                "solve_s": round(sum(r["solve_s"] for r in y), 6),
                "replay_s": round(sum(r["replay_s"] for r in y), 6),
                "peak_kib": max(r["peak_kib"] for r in y),
            }
        )
        if method in MODES:
            p = list(group(prices, method).values())
            surplus = Counter(int(r["source"]) - int(r["start"]) for r in p)
            quotes.append(
                {
                    "method": method,
                    **{
                        k: sum(int(r[k]) for r in p)
                        for k in (
                            "start",
                            "best",
                            "scanned",
                            "unique",
                            "eligible",
                            "moves",
                            "novel",
                            "improving",
                            "hits",
                            "misses",
                            "work",
                        )
                    },
                    "novel_cases": sum(int(r["novel"]) > 0 for r in p),
                    "peak_bytes": max(int(r["peak_bytes"]) for r in p),
                    "cpu_s": round(sum(float(r["cpu_s"]) for r in p), 6),
                    "parent_slack": str(sorted(surplus.items())),
                }
            )
        for cap in CAPS:
            z = [
                r
                for r in costs
                if r["cap_m"] == cap and r["method"] == method and r["covered"]
            ]
            budgets.append(
                {
                    "method": method,
                    "cap_m": cap,
                    "covered": len(z),
                    "score": sum(r["score"] for r in z),
                    "work": sum(r["paid"] for r in z),
                    "verified": sum(r["floor"] > 0 for r in z),
                    "lower_sum": sum(r["floor"] for r in z),
                    **{
                        f"jobs_{i}": sum(r["jobs"] == i for r in z)
                        for i in (0, 2, 4, 6, 8)
                    },
                }
            )
        for ctrl in ("none", "incumbent", "random2", "ranked2", "all4"):
            if method == ctrl:
                continue
            for key in LABELS:
                idx = {"job2": 2, "job4": 4, "job8": 8}.get(key)
                work = f"work{idx}" if idx else ("quote" if key == "price" else None)
                floor = f"floor{idx}" if idx else None
                if floor:
                    comparisons.append(
                        pair(trajectories, ctrl, method, key, key, work, floor)
                    )
                else:
                    alt = [{**r, "missing": 0} for r in trajectories]
                    comparisons.append(
                        pair(alt, ctrl, method, key, key, work, "missing")
                    )
            for cap in CAPS:
                comparisons.append(
                    pair(
                        [r for r in costs if r["cap_m"] == cap],
                        ctrl,
                        method,
                        f"cap{cap}",
                        "score",
                        "paid",
                        "floor",
                    )
                )
        anchor = group(trajectories, "incumbent")
        for r in y:
            c = r["case"]
            ref = anchor[c]
            if r["branch"] != ref["branch"]:
                leads.append(
                    {
                        "case": c,
                        "method": method,
                        "different_branch": 1,
                        **{k: r[k] - ref[k] for k in (*LABELS, "work8", "floor8")},
                    }
                )
    return {
        "totals": totals,
        "budgets": budgets,
        "comparisons": comparisons,
        "sources": quotes,
        "deltas": leads,
    }


def grade(archive, check):
    root = archive / "rights"
    locks = [root / f"dispatch-{n}.json" for n in STAGES]
    locks.extend(
        [
            root / "lock.json",
            root / "purchases.json",
            root / "quotes/dispatch.json",
            root / "opening.json",
            root / "ready.json",
        ]
    )
    for lock in locks:
        verify_pins(lock)
    trajectories, costs = evaluate(archive)
    out = {
        "outcomes": trajectories,
        "frontiers": costs,
        **summarize(trajectories, costs, read_rows(root / "price.tsv")),
    }
    dest = root / "grade"
    dest.mkdir(exist_ok=True)
    for name, rows in out.items():
        path = dest / f"{name}.tsv"
        table(path, rows, check=check or path.exists())
    seal(
        dest / "audit.json",
        [
            Path(__file__).resolve(),
            root / "eight.tsv",
            *locks,
            *sorted(dest.glob("*.tsv")),
        ],
        check,
    )
    print(
        "verified",
        publications.cache_info().currsize,
        "distinct archives",
        digest(dest / "audit.json"),
    )


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("archive", type=Path)
    cli.add_argument("--check", action="store_true")
    args = cli.parse_args()
    grade(args.archive.resolve(), args.check)
