"""Audit deferred schedules and controls, then compare paired held trajectories."""

import argparse
import csv
import json
from collections import Counter
from pathlib import Path

import numpy as np
import temporal_lineage as lineage
from wait_fit import ENDPOINTS, FEE, fit, gather, write
from wait_trials import (
    CHEAP,
    CONTROLS,
    DISCOVER,
    PAID,
    digest,
    read,
    save,
    validate,
)

SEED, DRAWS = 748121, 10000


def audit(folder, rows):
    counts = Counter()

    def emit(table, row):
        counts[table] += 1
        if table == "runs" and not row["replay_checked"]:
            raise ValueError("unverified literal")
        if table == "events" and row["event"] == "route_skip":
            counts["unchanged"] += 1

    for r in rows:
        path = folder / "runs" / r["case"] / r["arm"]
        with lineage.replay.directory(path) as run:
            result = lineage.load(run, "RESULT.json")
            lineage.extract(run, result, path / "replay.json", emit)
        counts["proofs"] += r["proofs"]
        counts["optimal"] += int(r["optimal"])
    return dict(counts)


def objective(r):
    return r["gap"] + FEE * r["work"] / 1e6


def totals(data):
    for arm, group in data.items():
        choices = Counter(r["first"] for r in group.values())
        stats = {
            k: sum(r[k] for r in group.values())
            for k in (
                "total",
                "floor",
                "upper",
                "gap",
                "work",
                "wall_ns",
                "proofs",
                "paid",
                "pilot",
                "complete",
            )
        }
        yield {
            "arm": arm,
            **stats,
            "priced": round(objective(stats), 5),
            **{a: choices[a] for a in (*PAID, "discover")},
        }


def contrast(data, draws, a, b):
    # Positive differences favor the first schedule, including higher floors.
    def delta(k):
        return np.array([data[b][case][k] - data[a][case][k] for case in data[a]])

    gap = delta("gap")
    priced = gap + FEE * delta("work") / 1e6
    row = {
        "arm": a,
        "reference": b,
        "wins": int(sum(gap > 0)),
        "ties": int(sum(gap == 0)),
        "losses": int(sum(gap < 0)),
        "total_saved": sum(delta("total")),
        "floor_added": -sum(delta("floor")),
        "gap_saved": sum(gap),
        "work_saved": sum(delta("work")),
        "priced_saved": round(sum(priced), 5),
        **{
            f"changed_{k}": sum(
                data[b][case][k] != data[a][case][k] for case in data[a]
            )
            for k in ("first", "literal", "grammar", "floor")
        },
    }
    for key, values in (("gap", gap), ("priced", priced)):
        lo, hi = np.quantile(values[draws].sum(axis=1), [0.025, 0.975])
        row[key + "_lo95"] = round(lo, 5)
        row[key + "_hi95"] = round(hi, 5)
    return row


def hindsight(data):
    for case in data["wide"]:
        for label, arms in (("cheap", CHEAP), ("paid", PAID)):
            gaps = [data[a][case]["gap"] for a in arms]
            best = min(gaps)
            yield {
                "case": case,
                "measurement": label,
                "immediate": min(gaps[:2]),
                "with_abstention": min(gaps[:3]),
                "with_wait": best,
                "wait_saves": min(gaps[:3]) - best,
                "abstain_saves": min(gaps[:2] + gaps[3:]) - best,
                "best": ",".join(
                    a for a, g in zip(PAID, gaps, strict=True) if g == best
                ),
                **{a: g for a, g in zip(PAID, gaps, strict=True)},
            }


def matched(data, cases, families):
    # Each purchase has a checked pair of counterfactual trajectories. A blind
    # purchase uses the same spectral model and the same per-founder cap.
    bought = np.array([data["select"][k]["paid"] for k in cases], dtype=bool)
    rng = np.random.default_rng(SEED + 1)
    mask = np.zeros((DRAWS, len(cases)), dtype=bool)
    for indices in families:
        n = int(bought[indices].sum())
        p = rng.random((DRAWS, len(indices))).argsort(axis=1)[:, :n]
        mask[np.arange(DRAWS)[:, None], indices[p]] = True

    def sums(key):
        high = np.array([data["spectral"][k][key] for k in cases])
        low = np.array([data["cheap"][k][key] for k in cases])
        return np.where(mask, high, low).sum(axis=1)

    for arm, hi in (
        ("select", "spectral"),
        ("select-direct", "direct"),
        ("blind", "spectral"),
    ):
        for case in cases:
            row = data[arm][case]
            control = data[hi if row["paid"] else "cheap"][case]
            if any(row[k] != control[k] for k in (*ENDPOINTS, "pilot", "first")):
                raise ValueError(f"{case} inconsistent gate trajectory for {arm}")
    cost = sums("pilot")
    work = sums("work")
    gap = sums("gap")

    def observed(k):
        return sum(data["select"][case][k] for case in cases)

    observed_cost = observed("pilot")
    observed_gap = observed("gap")
    observed_priced = observed_gap + FEE * observed("work") / 1e6
    gains = gap - observed_gap
    priced = gap + FEE * work / 1e6 - observed_priced
    close_pilot = np.abs(cost - observed_cost) <= observed_cost * 0.01
    close_work = np.abs(work - observed("work")) <= observed("work") * 0.01
    for name, use in (
        ("same_count", np.ones(DRAWS, dtype=bool)),
        ("pilot_1pct", close_pilot),
        ("route_1pct", close_work),
        ("both_1pct", close_work & close_pilot),
    ):
        if not use.any():
            continue

        def stats(key, values, use=use):
            x = values[use]
            return {
                key + "_mean": round(float(x.mean()), 5),
                key + "_p025": round(float(np.quantile(x, 0.025)), 5),
                key + "_p975": round(float(np.quantile(x, 0.975)), 5),
            }

        yield {
            "comparison": name,
            "draws": int(sum(use)),
            "buys": int(sum(bought)),
            "pilot": observed_cost,
            "work": observed("work"),
            "strict_priced_wins": int(sum(priced[use] > 1e-8)),
            **stats("gap_saved", gains),
            **stats("priced_saved", priced),
        }


def summarize(folder, rows, arms):
    cases = sorted({r["case"] for r in rows})
    data = {a: {r["case"]: r for r in rows if r["arm"] == a} for a in arms}
    if any(list(group) != list(data["wide"]) for group in data.values()):
        raise ValueError("case order changed")
    # Keep one common ordering for all paired draws.
    data = {arm: {k: group[k] for k in cases} for arm, group in data.items()}
    parts = [
        np.array([i for i, k in enumerate(cases) if k.startswith(family)])
        for family in ("new5", "new7")
    ]
    if len(cases) != 60 or any(len(part) != 30 for part in parts):
        raise ValueError("wrong held set")
    rng = np.random.default_rng(SEED)
    draws = np.hstack([rng.choice(ids, (DRAWS, len(ids))) for ids in parts])
    write(folder / "totals.tsv", list(totals(data)))
    write(
        folder / "contrasts.tsv",
        [contrast(data, draws, a, b) for a in data for b in data if a != b],
    )
    write(folder / "hindsight.tsv", list(hindsight(data)))
    write(folder / "matched.tsv", list(matched(data, cases, parts)))


def discovery(folder, rows):
    """Keep local prices separate from publication and later search."""
    for row in rows:
        if row["arm"] not in DISCOVER:
            continue
        path = folder / "runs" / row["case"] / row["arm"]
        events = [
            json.loads(line)
            for line in (path / "LEDGER.jsonl").read_text().splitlines()
        ]
        initial = next(e for e in events if e["event"] == "root_repair")
        n = initial["neutral"]
        if initial["route"] or not initial["complete"] or not n["complete"]:
            raise ValueError(f"incomplete first discovery {path}")
        if initial["eligible"] and initial["total"] != n["total"]:
            raise ValueError(f"unmatched discovery price {path}")
        search = [e["total"] for e in events if e["event"] == "search"]
        yield {
            "case": row["case"],
            "arm": row["arm"],
            "incumbent": initial["incumbent"],
            "degree2": n["base_total"],
            "price": n["total"],
            "source": n["winner"],
            "eligible": initial["eligible"],
            "checked": initial["total"],
            "first_request": next(
                (
                    e["total"]
                    for e in events
                    if e["event"] == "request" and e["route"] == 0
                ),
                None,
            ),
            **{f"search_{i + 1}": value for i, value in enumerate(search)},
            "total": row["total"],
            "floor": row["floor"],
            "gap": row["gap"],
        }


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("folder", type=Path)
    parser.add_argument("out", type=Path)
    args = parser.parse_args()
    folder = args.folder.resolve()
    plan = validate(folder)
    models = read(folder / "models.json")
    held = read(folder / "held.json")
    if (
        digest(folder / "models.json") != held["models"]
        or held["tools"] != read(folder / "train.json")["tools"]
        or models["plan"] != digest(folder / "PLAN.json")
        or models["training"] != digest(folder / "train.tsv")
    ):
        raise ValueError("changed model or build")
    train, seen = gather(folder, plan, "train", {})
    if (
        fit(train, plan["held"]) != models["tokens"]
        or sorted(seen) != models["founders"]
    ):
        raise ValueError("changed training function")
    rows, observed = gather(folder, plan, "held", models["tokens"])
    if observed.intersection(seen):
        raise ValueError("overlapping split")
    for name, records in (("train", train), ("held", rows)):
        with (folder / f"{name}.tsv").open() as stream:
            if list(csv.DictReader(stream, delimiter="\t")) != [
                {k: str(v) for k, v in row.items()} for row in records
            ]:
                raise ValueError("changed grades")
    checks = {
        "train": audit(folder, train),
        "held": audit(folder, rows),
        "extractor": digest(Path(lineage.__file__)),
        "seed": SEED,
        "draws": DRAWS,
    }
    args.out.mkdir()
    summarize(args.out, rows, (*CONTROLS, *models["tokens"]))
    write(args.out / "discovery.tsv", list(discovery(folder, rows)))
    save(args.out / "audit.json", checks)
    print(checks)


if __name__ == "__main__":
    main()
