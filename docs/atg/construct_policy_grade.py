"""Founder-paired continuation and all-topology owner comparisons."""

import argparse
from collections import Counter
from pathlib import Path

import numpy as np

from construct_policy_freeze import PLAN
from frontier_actions import digest, require, table
from survive_predict import read_rows


def contrast(values):
    return {
        "n": len(values),
        "sum": sum(values),
        "win": sum(x > 0 for x in values),
        "tie": values.count(0),
        "loss": sum(x < 0 for x in values),
    }


def interval(values):
    n, seed = PLAN["bootstrap"]
    samples = np.random.default_rng(seed).choice(values, (n, len(values)), replace=True)
    lo, hi = np.quantile(samples.mean(axis=1), [0.025, 0.975])
    return {"mean": sum(values) / len(values), "lo": float(lo), "hi": float(hi)}


def pair(a, b, k):
    return int(a[k]) - int(b[k])


def founders(root):
    roster = read_rows(root / "roster.tsv")
    history = {(r["case"], r["method"]): r for r in read_rows(root / "history.tsv")}
    require(len(history) == len(roster) * 3, "unmatched history")
    for row in roster:
        case = row["case"]
        arms = [history[case, m] for m in PLAN["arms"]]
        for r in arms:
            require(
                all(r[k] == row[k] for k in ("seed", "candidate_id", "four", "spread")),
                "wrong comparison",
            )
        require(
            arms[0]["donor"] == row["ordered_quote"] and arms[1]["donor"] == row["low"],
            "quote mismatch",
        )
        yield case, arms


def continuation(root, seed):
    matched = list(founders(root))
    result = []
    costs = []
    for j, m in enumerate(PLAN["arms"]):
        rows = [arms[j] for _, arms in matched]
        costs.append(
            dict(
                seed=seed,
                method=m,
                n=len(rows),
                unfilled=sum(int(r["jobs"]) < 8 for r in rows),
                strict=sum(r["status"] == "offered" for r in rows),
                proven=sum(bool(r["floor"]) for r in rows),
                **{
                    k: sum(int(r[k]) for r in rows)
                    for k in (
                        "four",
                        "donor",
                        "arrival",
                        "score",
                        "jobs",
                        "work",
                        "construct_work",
                        "chart_work",
                        "producer_work",
                        "proof_work",
                        "verify_work",
                    )
                },
                **{
                    k: round(sum(float(r[k]) for r in rows), 4)
                    for k in ("solve_cpu", "check_cpu")
                },
                **{k: max(int(r[k]) for r in rows) for k in ("peak_bytes", "rss_kib")},
            )
        )
        if j == 0:
            continue
        for stage in (
            "donor",
            "arrival",
            "search1",
            "search2",
            "search3",
            "score",
            "future_gain",
        ):
            delta = [
                pair(a[0], a[j], stage)
                if stage != "future_gain"
                else pair(a[0], a[j], "score") - pair(a[0], a[j], "arrival")
                for _, a in matched
            ]
            previous = [pair(a[0], a[j], "arrival") for _, a in matched]
            result.append(
                dict(
                    seed=seed,
                    method=m,
                    stage=stage,
                    **contrast(delta),
                    **interval(delta),
                    strict_to_loss=sum(
                        x > 0 and y < 0 for x, y in zip(previous, delta)
                    ),
                    strict_to_tie=sum(
                        x > 0 and y == 0 for x, y in zip(previous, delta)
                    ),
                    tie_to_win=sum(x == 0 and y > 0 for x, y in zip(previous, delta)),
                )
            )
    return result, costs


def join(receipts):
    """Report each endpoint's owner, even if different arms supplied them."""
    usable = [r for r in receipts if r["lower"]]
    if not usable:
        return None
    best = max(usable, key=lambda r: int(r["lower"]))
    smallest = min(usable, key=lambda r: int(r["upper"]))
    lower, upper = int(best["lower"]), int(smallest["upper"])
    require(lower <= upper, "crossed interval")
    return {
        "lower": lower,
        "upper": upper,
        "gap": upper - lower,
        "lower_owner": best["owner_path"],
        "upper_owner": smallest["owner_path"],
    }


def allocation(root, seed):
    proofs = {
        (r["case"], r["method"], r["witness"], int(r["cap"])): r
        for name in ("proof", "cross")
        for r in read_rows(root / (name + ".tsv"))
    }
    rows = []
    for case, arms in founders(root):
        old = arms[0]
        new = min(arms, key=lambda r: int(r["arrival"]))
        different = old is not new
        for m in PLAN["arms"]:
            for cap in (3, 12, 24, 48):
                r = proofs[case, m, m, cap]
                h = next(h for h in arms if h["method"] == m)
                require(
                    r["source_sha"] == h["source_sha"]
                    and r["witness_sha"] == h["witness_sha"],
                    "unmatched source",
                )

        def price(source, witness, cap, case=case):
            r = proofs[case, source["method"], witness["method"], cap]
            require(
                source["source_sha"] == r["source_sha"]
                and witness["witness_sha"] == r["witness_sha"],
                "owner change",
            )
            owner = root / r["owner_path"]
            require(
                digest(owner / "proof.txt") == r["sha256"]
                and digest(owner / "verify.stdout") == r["verify_sha"],
                "changed receipt",
            )
            return r

        for cap in (3, 12, 24, 48):
            a = price(old, old, cap)
            b = price(new, new, cap)
            group = {"ordered": [a], "selected": [b], "both": [a, b]}
            if cap == 48:
                group["sweep"] = [price(new, new, t) for t in (3, 12, 24, 48)]
                group["selective"] = (
                    [price(old, old, 24), price(new, new, 24)] if different else [b]
                )
            if cap == 12 and different:
                group.update(
                    old_new=[price(old, new, cap)], new_old=[price(new, old, cap)]
                )
            for policy, receipts in group.items():
                result = join(receipts) or {}
                rows.append(
                    dict(
                        seed=seed,
                        case=case,
                        cap=cap,
                        policy=policy,
                        method=new["method"],
                        saving=pair(old, new, "arrival"),
                        different=int(different),
                        charge=sum(int(x["cap"]) for x in receipts),
                        work=sum(int(r["work"]) for r in receipts),
                        verify_work=sum(int(r["verify_work"]) for r in receipts),
                        accepted=sum(bool(r["lower"]) for r in receipts),
                        **result,
                    )
                )
    return rows


def contrasts(rows, seed):
    out = []
    lookup = {(r["case"], r["policy"], r["cap"]): r for r in rows}
    keys = sorted({r["case"] for r in rows})
    changed = [k for k in keys if lookup[k, "selected", 12]["different"]]
    for cap in (3, 12, 24, 48):
        comparisons = [("selected", "ordered", cap), ("both", "selected", cap)]
        if cap == 12:
            comparisons.extend(
                [
                    ("old_new", "ordered", 12),
                    ("new_old", "ordered", 12),
                    ("new_old", "selected", 12),
                    ("selected", "old_new", 12),
                ]
            )
        if cap == 48:
            comparisons.extend(
                [
                    ("both", "selected", 24),
                    ("both", "ordered", 24),
                    ("selective", "selected", 48),
                    ("sweep", "selected", 48),
                ]
            )
        for p, q, b in comparisons:
            for endpoint in ("lower", "gap"):
                cases = changed if "_" in p or "_" in q else keys
                pairs = [(lookup[k, p, b], lookup[k, q, cap]) for k in cases]
                diff = [
                    pair(x, y, endpoint) * (1 if endpoint == "lower" else -1)
                    for x, y in pairs
                    if endpoint in x and endpoint in y
                ]
                out.append(
                    dict(
                        seed=seed,
                        method=p,
                        cap=b,
                        control=q,
                        control_cap=cap,
                        endpoint=endpoint,
                        **contrast(diff),
                        missing=len(cases) - len(diff),
                        work=sum(x["work"] for x, _ in pairs),
                        control_work=sum(y["work"] for _, y in pairs),
                        verify_work=sum(x["verify_work"] for x, _ in pairs),
                        control_verify_work=sum(y["verify_work"] for _, y in pairs),
                    )
                )
    return out


def run(q, seeds, history_only, check):
    root = q / "policy"
    files = {"history_summary": [], "costs": []}
    if not history_only:
        files.update(allocation=[], comparisons=[])
    for seed in seeds:
        src = root / str(seed)
        result, costs = continuation(src, seed)
        files["history_summary"].extend(result)
        files["costs"].extend(costs)
        print(
            seed,
            [
                (r["method"], r["sum"], r["win"], r["tie"], r["loss"], r["lo"], r["hi"])
                for r in result
                if r["stage"] == "score"
            ],
        )
        if not history_only:
            rows = allocation(src, seed)
            files["allocation"].extend(rows)
            files["comparisons"].extend(contrasts(rows, seed))
            print(
                seed,
                Counter(
                    (r["cap"], r["accepted"]) for r in rows if r["policy"] == "both"
                ),
            )
    if set(seeds) == {*PLAN["train"], PLAN["held"]}:
        for name, rows in files.items():
            path = root / (name + ".tsv")
            table(path, rows, check=check or path.exists())
            print(name, len(rows), digest(path))


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("archive", type=Path)
    cli.add_argument(
        "--seeds", type=int, nargs="+", default=[*PLAN["train"], PLAN["held"]]
    )
    cli.add_argument("--history-only", action="store_true")
    cli.add_argument("--check", action="store_true")
    args = cli.parse_args()
    run(args.archive.resolve(), args.seeds, args.history_only, args.check)
