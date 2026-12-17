"""Audit each paid plan and separate the costs of ranking, admission and displacement."""

import argparse
from collections import defaultdict
from pathlib import Path

import numpy as np
from alternatives_race_model import CASES
from frontier_actions import require, table
from reach_panel_runs import pin
from repairs_race_model import METHODS, MINIMUM, SEED, select
from survive_predict import read_rows
from turns_race_grade import candidate, histories
from turns_race_inspect import decomposition
from turns_race_model import choose


def interval(values):
    sample = np.asarray(values)
    require(sample.shape == (len(CASES),), "missing founder difference")
    draws = np.random.default_rng(SEED).integers(
        0, len(sample), size=(5000, len(sample))
    )
    lo, hi = np.percentile(sample[draws].sum(1), [2.5, 97.5])
    return {
        "saving": int(sample.sum()),
        "wins": int(sum(sample > 0)),
        "losses": int(sum(sample < 0)),
        "lo": float(lo),
        "hi": float(hi),
    }


def registered(root):
    for name in ("opening", "lock"):
        pin(root / f"race/{name}.json")
    plans = {
        (r["case"], r["method"]): r for r in read_rows(root / "race/decisions.tsv")
    }
    pairs = defaultdict(list)
    for r in read_rows(root / "race/forecasts.tsv"):
        pairs[r["case"]].append(
            {
                k: v
                if k in ("case", "leader", "parent")
                else float(v)
                if "." in v or "e" in v
                else int(v)
                for k, v in r.items()
            }
        )
    require(len(plans) == len(CASES) * len(METHODS) + 2 * len(pairs), "plan support")
    for c, rows in pairs.items():
        require(
            len(rows) == 2
            and len({r["parent"] for r in rows}) == 2
            and rows[0]["gap"] <= rows[1]["gap"],
            "lost alternatives",
        )
        for m in METHODS:
            expected = (
                choose(m, rows)
                if m in METHODS[:8]
                else select(m, rows, rows[0]["owner"])
            )
            require(plans[c, m]["parent"] == expected, "forecast drift")
        require(
            len({bool(plans[c, m]["parent"]) for m in METHODS[9:]}) == 1,
            "unequal mode comparisons",
        )
    return plans, pairs


def evaluate(plans, pairs, results, paid):
    observed = defaultdict(list)
    for c, labels in pairs.items():
        for q in labels:
            b = q["parent"]
            outcome = candidate(c, q["leader"], b, results, paid)
            require(not (q.keys() & outcome.keys()), "forecast overwritten")
            require(
                outcome["margin"] == outcome["gain"] - outcome["delay"], "lost time"
            )
            observed[c].append({**q, **outcome})
        for m in METHODS[1:]:
            b = plans[c, m]["parent"]
            reference = "candidate-" + b if b else "leader"
            require(
                all(
                    results[c, m][k] == results[c, reference][k]
                    for k in ("score", "lower", "used", "jobs", "witness", "proof")
                ),
                ("unmatched arm", c, m, reference),
            )
    return observed


def summary(results, plans, pairs):
    for m in METHODS:
        rows = [results[c, m] for c in CASES]
        chosen = [
            q
            for c, values in pairs.items()
            for q in values
            if q["parent"] == plans[c, m]["parent"]
        ]
        record = {
            "method": m,
            "n": len(rows),
            "purchased": len(chosen),
            **{
                k: sum(int(r[k]) for r in rows)
                for k in (
                    "score",
                    "lower",
                    "used",
                    "jobs",
                    "producer_work",
                    "verify_work",
                    "terminal",
                )
            },
            "owners": sum(int(r["lower"]) > 0 for r in rows),
            "max": max(int(r["used"]) for r in rows),
            **{
                k: sum(r[k] for r in chosen)
                for k in (
                    "margin",
                    "gain",
                    "delay",
                    "via_candidate",
                    "via_final",
                    "extra",
                )
            },
        }
        if m != "single":
            require(
                record["margin"]
                == sum(int(results[c, "leader"]["score"]) for c in CASES)
                - record["score"],
                "lost contribution",
            )
        yield record


def compare(results, plans, pairs):
    for base in (
        "single",
        "leader",
        "linear",
        "strict-linear",
        "guarded",
        "mode",
        "temporal",
        "shuffle",
    ):
        for m in METHODS:
            if m == base:
                continue
            ours = [results[c, m] for c in CASES]
            theirs = [results[c, base] for c in CASES]
            gains = [
                int(b["score"]) - int(a["score"])
                for a, b in zip(ours, theirs, strict=True)
            ]
            floors = [
                int(a["lower"]) - int(b["lower"])
                if int(a["lower"]) and int(b["lower"])
                else 0
                for a, b in zip(ours, theirs, strict=True)
            ]
            yield {
                "method": m,
                "base": base,
                "changes": sum(
                    plans[c, m]["parent"] != plans[c, base]["parent"] for c in pairs
                ),
                "used_delta": sum(
                    int(a["used"]) - int(b["used"])
                    for a, b in zip(ours, theirs, strict=True)
                ),
                **interval(gains),
                **{"lb_" + k: v for k, v in interval(floors).items()},
            }


def admitted(m, values):
    override = (
        m == "guarded"
        and not any(q["eligible"] for q in values)
        and values[0]["owner"]
        and values[0]["room"] >= 2 * MINIMUM
    )
    return [
        {
            **q,
            "eligible": int(override or q["eligible"])
            if m not in METHODS[9:]
            else int(q["horizon"] >= 4),
        }
        for q in values
    ]


def losses(plans, pairs):
    for m in METHODS[2:]:
        data = [
            decomposition(admitted(m, q), plans[c, m]["parent"])
            for c, q in pairs.items()
        ]
        yield {"method": m, **{k: sum(r[k] for r in data) for k in data[0]}}


def grade(w):
    plans, labels = registered(w)
    results, paid = histories(w, plans)
    pairs = evaluate(plans, labels, results, paid)
    return {
        "candidates": [q for batch in pairs.values() for q in batch],
        "totals": summary(results, plans, pairs),
        "comparisons": compare(results, plans, pairs),
        "loss": losses(plans, pairs),
    }


def run(fn):
    cli = argparse.ArgumentParser(description=fn.__doc__)
    cli.add_argument("w", type=Path)
    cli.add_argument("--check", action="store_true")
    args = cli.parse_args()
    for name, batch in fn(args.w.resolve()).items():
        path = args.w / "race" / f"{name}.tsv"
        rows = list(batch)
        table(path, rows, check=args.check or path.exists())
        print(name, len(rows))


if __name__ == "__main__":
    run(grade)
