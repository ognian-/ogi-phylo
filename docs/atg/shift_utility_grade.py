"""Founder-paired grading on real arm costs under utility and checkpoint objectives."""

import argparse
from pathlib import Path

import geo_panel as ep
import numpy as np
from construct_spectral_grade import extract
from frontier_actions import digest, read, require
from shift_spectral_graph import MODELS
from shift_utility import ARMS, CAP, LABELS, SEED, acquisition, labels, ridge
from survive_predict import read_rows


def context(e):
    return [e["admission"], e["paid"] / 1e6, e["wide"] / 1e6]


def auxiliary(q, entries, pins):
    """Exploratory ablation. No edit information beyond acquisition charges."""
    old = acquisition(q, pins)
    data = []
    for name in ("history.tsv", "curve/history.tsv"):
        path = q / "policy" / name
        pins[str(path)] = digest(path)
        data += read_rows(path)
    earlier = {(r["case"], r["method"]): r for r in data if r["method"] in ARMS}
    models = {
        a: ridge(
            [context(e) for e in old.values()],
            [labels(e, earlier[c, a]) for c, e in old.items()],
        )
        for a in ARMS
    }
    return {
        (c, a, "context"): dict(zip(LABELS, np.r_[1.0, context(e)] @ b, strict=True))
        for c, e in entries.items()
        for a, b in models.items()
    }


def bootstrap(values):
    z = np.array(values, float)
    rng = np.random.default_rng(SEED)
    lo, hi = np.quantile(rng.choice(z, (5000, len(z))).mean(1), [0.025, 0.975])
    return [round(float(x), 6) for x in (z.mean(), lo, hi)]


def decisions(actual, pred, cases, objective):
    out = []
    for c in cases:
        for m in (*ARMS, *MODELS, "context", "oracle"):
            if m in ARMS:
                a = m
            elif m == "oracle":
                a = max(ARMS, key=lambda k: actual[c, k][objective])
            else:
                a = max(ARMS, key=lambda k: float(pred[c, k, m][objective]))
            item = actual[c, a]
            best = max(actual[c, k][objective] for k in ARMS)
            out.append(
                {
                    "objective": objective,
                    "case": c,
                    "model": m,
                    "choice": a,
                    "target": item[objective],
                    "regret": best - item[objective],
                    **item,
                }
            )
    return out


def evaluate(rows):
    by = {(r["case"], r["model"]): r for r in rows}
    for model in (*ARMS, *MODELS, "context", "oracle"):
        selected = [r for r in rows if r["model"] == model]

        def deltas(other, selected=selected):
            return [r["target"] - by[r["case"], other]["target"] for r in selected]

        w = {
            k: round(sum(r[k] for r in selected), 6)
            for k in (
                "score",
                "work",
                "paths_work",
                "utility",
                "affordable",
                "cap_score",
                "cap_work",
                "regret",
                "all_m",
            )
        }
        counts = {a: sum(r["choice"] == a for r in selected) for a in ARMS}
        summary = {
            "objective": selected[0]["objective"],
            "model": model,
            **counts,
            **w,
            "mean": round(sum(r["target"] for r in selected) / len(selected), 6),
        }
        for rival in ("one", "five", "direct", "shuffle"):
            d = deltas(rival)
            summary.update(
                {
                    k + "_" + rival: v
                    for k, v in zip(("delta", "lo", "hi"), bootstrap(d), strict=True)
                }
            )
            summary["different_" + rival] = sum(
                r["choice"] != by[r["case"], rival]["choice"] for r in selected
            )
        yield summary


def mse(actual, pred, cases):
    for k in LABELS:
        errors = {
            m: np.array(
                [
                    [float(pred[c, a, m][k]) - actual[c, a][k] for a in ARMS]
                    for c in cases
                ]
            )
            for m in (*MODELS, "context")
        }
        scores = {m: (e * e).mean(1) for m, e in errors.items()}
        record = {
            "target": k,
            **{m: round(float(z.mean()), 8) for m, z in scores.items()},
        }
        for m in ("clock", "direct", "shuffle"):
            record.update(
                {
                    x + "_" + m: z
                    for x, z in zip(
                        ("delta", "lo", "hi"),
                        bootstrap(scores["spectral"] - scores[m]),
                        strict=True,
                    )
                }
            )
        yield record


def grade(q, check):
    root = q / "confirm/utility"
    model = read(root / "model.json")
    freeze = read(root / "freeze.json")
    ep.require_pins(ep.SOURCE, model["source"])
    ep.require_pins(root, model["inputs"])
    ep.require_pins(root, freeze["inputs"])
    ep.require_pins(root, freeze["files"])
    base = q / "confirm/policy"
    launch = base / "launch.json"
    h = base / "history.tsv"
    require(
        read(launch)["files"][str(root / "freeze.json")]
        == digest(root / "freeze.json"),
        "dispatch",
    )
    pins = {
        str(p): digest(p) for p in (launch, h, root / "freeze.json", Path(__file__))
    }
    e = acquisition(q / "confirm", pins)
    history = extract(h, ("case", "method"))
    pred = extract(root / "predictions.tsv", ("case", "method", "model"))
    require(len(pred) == 960 and len(history) == 192, "incomplete menu")
    pred.update(auxiliary(q, e, pins))
    actual = {}
    for (c, a), r in history.items():
        spec = e[c]
        receipt = Path(r["ledger"]).parent.parent / "check.stdout"
        require(
            digest(receipt) == r["receipt"]
            and read(receipt)["best_checked"]["TOTAL"] == int(r["score"]),
            "receipt",
        )
        spent = spec["paid"] + spec["wide"]
        require(
            spent + int(r["work"]) == int(r["all_work"])
            and int(pred[c, a, "direct"]["spent"]) == spent,
            "charges",
        )
        targets = dict(zip(LABELS, labels(spec, r), strict=True))
        funded = max(
            (s for s in range(5) if spent + int(r[f"work{s}"]) <= CAP), default=-1
        )
        cost = (
            spec["paid"]
            if spent > CAP
            else spent + (int(r[f"work{funded}"]) if funded >= 0 else 0)
        )
        actual[c, a] = {
            **targets,
            "score": int(r["score"]),
            "all_m": int(r["all_work"]) / 1e6,
            "cap_score": spec["admission"] - targets["affordable"],
            "cap_work": cost / 1e6,
            "funded": funded,
        }
    logs = []
    summary = []
    for k in ("utility", "affordable"):
        d = decisions(actual, pred, sorted(e), k)
        logs += d
        summary += list(evaluate(d))
    errors = list(mse(actual, pred, sorted(e)))
    outputs = {
        "summary.tsv": ep.tsv(summary),
        "choices.tsv": ep.tsv(logs),
        "scores.tsv": ep.tsv(errors),
    }
    outputs["check.json"] = ep.encode(
        {"inputs": pins, "files": {k: ep.sha(v) for k, v in outputs.items()}}
    )
    ep.publish(root / "grade", outputs, check)
    print(ep.sha(outputs["check.json"]))
    for s in summary:
        print(
            *(
                s[k]
                for k in (
                    "objective",
                    "model",
                    "one",
                    "five",
                    "score",
                    "all_m",
                    "mean",
                    "regret",
                    "cap_score",
                )
            )
        )


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("archive", type=Path)
    cli.add_argument("--check", action="store_true")
    args = cli.parse_args()
    grade(args.archive.resolve(), args.check)
