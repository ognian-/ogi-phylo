"""Audit ledger accounting and report paired contrasts after both native sweeps."""

import argparse
import csv
from collections import Counter
from pathlib import Path

import numpy as np
import temporal_lineage as lineage
from rank_trials import CONTROLS, PAID, digest, read, save, validate

RESAMPLES = 10000
SEED = 510731


def audit(folder, plan, models):
    counts = Counter()
    charges = Counter()

    def emit(table, row):
        counts[table] += 1
        if table == "events" and row["event"] == "route_skip":
            counts["unchanged"] += 1
        if table == "runs":
            if not row["replay_checked"]:
                raise ValueError("unverified literal")
            for key in ("decision", "root", "exchange", "conditional", "request"):
                charges[key] += row.get(key + "_work", 0)

    for split in ("train", "held"):
        for case in plan[split]:
            arms = list(PAID)
            if split == "held":
                arms += ["heuristic", *models]
                # Both experiments share the very same three original receipts.
                if "study" not in plan:
                    arms += list(CONTROLS)
            for arm in arms:
                path = folder / "runs" / case / arm
                with lineage.replay.directory(path) as run:
                    result = lineage.load(run, "RESULT.json")
                    lineage.extract(run, result, path / "replay.json", emit)
                    if (
                        sum(result.get(k + "_work", 0) for k in charges)
                        != result["route_work"]
                    ):
                        raise ValueError(f"unreconciled charge {path}")
                    counts["proofs"] += len(result["proofs"])
                    counts["optimal"] += int(result["globally_optimal"])
    return {
        "counts": counts,
        "work": charges,
        "extractor": digest(Path(lineage.__file__)),
    }


def contrast(left, right):
    # Positive savings favor left. Each bootstrap draw resamples founders
    # jointly across schedules, retaining the original family sizes.
    keys = sorted(left)
    rng = np.random.default_rng(SEED)
    parts = []
    for group in ("fresh5", "fresh7"):
        index = [i for i, k in enumerate(keys) if k.startswith(group)]
        if len(index) != 30:
            raise ValueError("wrong family sizes")
        parts.append(rng.choice(index, size=(RESAMPLES, len(index))))
    picks = np.hstack(parts)

    def delta(k):
        return np.array([int(right[c][k]) - int(left[c][k]) for c in keys])

    score = delta("total")
    work = delta("work")
    gap = delta("gap")
    lo, hi = np.quantile(score[picks].sum(axis=1), [0.025, 0.975])
    return {
        "wins": int((score > 0).sum()),
        "ties": int((score == 0).sum()),
        "losses": int((score < 0).sum()),
        "saved": int(score.sum()),
        "gap_saved": int(gap.sum()),
        "work_saved": int(work.sum()),
        "benefit": round(float(gap.sum() + 0.2 * work.sum() / 1e6), 4),
        "lower95": float(lo),
        "upper95": float(hi),
        "changed_first": sum(left[c]["first"] != right[c]["first"] for c in keys),
        "changed_literal": sum(left[c]["literal"] != right[c]["literal"] for c in keys),
        "changed_grammar": sum(left[c]["grammar"] != right[c]["grammar"] for c in keys),
    }


def summarize(data):
    summary = {}
    for arm, values in data.items():

        def column(k, values=values):
            return [int(row[k]) for row in values.values()]

        total = {
            k: sum(column(k))
            for k in (
                "total",
                "floor",
                "upper",
                "gap",
                "work",
                "wall_ns",
                "proofs",
                "pilot",
                "prefix",
                "extra",
            )
        }
        choices = Counter(r["first"] for r in values.values())
        total["objective"] = round(total["gap"] + 0.2 * total["work"] / 1e6, 4)
        summary[arm] = {**total, **{a: choices[a] for a in PAID}}
    return summary


def hindsight(data):
    """Keep gap and TOTAL minima separate, including proof changes on abstention."""
    for case in sorted(data["wide"]):
        fixed = {a: data[a][case] for a in PAID}

        def minimum(key, arms, fixed=fixed):
            return min(int(fixed[a][key]) for a in arms)

        pair = ("wide", "exchange")
        gap = minimum("gap", PAID)
        total = minimum("total", PAID)
        yield (
            case,
            {
                "pair_total": minimum("total", pair),
                "three_total": total,
                "pair_gap": minimum("gap", pair),
                "three_gap": gap,
                "gap_winners": ",".join(a for a in PAID if int(fixed[a]["gap"]) == gap),
                "abstain_gap_saved": minimum("gap", pair)
                - int(fixed["abstain"]["gap"]),
                "abstain_floor_delta": int(fixed["abstain"]["floor"])
                - int(fixed["wide"]["floor"]),
                **{
                    f"{a}_gap_excess": int(data[a][case]["gap"]) - gap
                    for a in ("old_joint", "direct", "spectral")
                },
            },
        )


def write(folder, name, table):
    with (folder / name).open("x") as f:
        writer = csv.DictWriter(
            f, fieldnames=["comparison", *next(iter(table.values()))], delimiter="\t"
        )
        writer.writeheader()
        for k, r in table.items():
            writer.writerow({"comparison": k, **r})


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("study", type=Path)
    parser.add_argument("interaction", type=Path)
    parser.add_argument("dest", type=Path)
    args = parser.parse_args()
    args.dest.mkdir()
    all_arms = {}
    checks = {}
    comparison = {}
    opportunity = {}
    for tag, folder in (("votes", args.study), ("interaction", args.interaction)):
        plan = validate(folder)
        models = read(folder / "models.json")["tokens"]
        if tag == "interaction" and plan["study"] != digest(args.study / "PLAN.json"):
            raise ValueError("mismatched study")
        checks[tag] = audit(folder, plan, models)
        with (folder / "held.tsv").open() as f:
            rows = list(csv.DictReader(f, delimiter="\t"))
        data = {}
        for arm in (*CONTROLS, *PAID, "heuristic", *models):
            key = arm if arm in CONTROLS else f"{tag}-{arm}"
            group = {r["case"]: r for r in rows if r["arm"] == arm}
            if set(group) != set(plan["held"]) or (
                key in all_arms and all_arms[key] != group
            ):
                raise ValueError(f"changed controls or missing cases {key}")
            data[arm] = all_arms[key] = group
        for case, values in hindsight(data):
            opportunity[f"{tag}/{case}"] = values
        for arm in [*PAID, "heuristic", *models]:
            for baseline in (*CONTROLS, "direct"):
                if arm != baseline:
                    comparison[f"{tag}-{arm}/{baseline}"] = contrast(
                        data[arm], data[baseline]
                    )
        comparison[f"{tag}-spectral/shuffled"] = contrast(
            data["spectral"], data["shuffled"]
        )
    for arm in (*PAID, "heuristic", *models):
        comparison[f"interaction-{arm}/votes-{arm}"] = contrast(
            all_arms[f"interaction-{arm}"], all_arms[f"votes-{arm}"]
        )
    save(args.dest / "audit.json", checks)
    write(args.dest, "totals.tsv", summarize(all_arms))
    write(args.dest, "contrasts.tsv", comparison)
    write(args.dest, "hindsight.tsv", opportunity)


if __name__ == "__main__":
    main()
