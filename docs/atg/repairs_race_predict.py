"""Founder-paired future gains, rank error, split support and the value of temporal shifts.

The residual split into incidence and pair terms and all shrinkages here are
post-lock diagnostics. Neither can change purchases, proof owners or charges.
"""

import json

import numpy as np
from frontier_actions import require
from preserve_fit import evaluate
from repairs_race_grade import registered, run
from repairs_race_model import ARMS, features, observations, prior
from survive_predict import read_rows


def channels(w, pairs):
    model = features(prior(w))
    physical = {
        (r["case"], r["arm"]): {
            k: v if k == "strict_keys" else json.loads(v)
            for k, v in r.items()
            if k not in ("case", "arm")
        }
        for r in read_rows(w / "race/features.tsv")
    }
    qs = [q for rows in pairs.values() for q in rows]
    design = [observations({a: physical[q["case"], a] for a in ARMS}, q) for q in qs]
    check = evaluate(model, design)
    stripped = evaluate(
        {**model, "quadratic": np.zeros_like(model["quadratic"])}, design
    )
    for i, r in enumerate(qs):
        for j, h in enumerate((4, 6, 8)):
            for mode, name in (
                ("linear", "temporal"),
                ("residual", "spectral"),
                ("shuffle", "shuffle"),
            ):
                require(
                    abs(check[mode][i, j] - r[f"{name}{h}"]) < 1e-8,
                    "frozen prediction differs",
                )
            r[f"incidence{h}"] = float(stripped["residual"][i, j])
            r[f"quadratic{h}"] = float(
                check["residual"][i, j]
                - stripped["residual"][i, j]
                + check["linear"][i, j]
            )
        for name in ("incidence", "quadratic"):
            r[name] = (
                0.1 * r[f"{name}4"] + 0.3 * r[f"{name}6"] + 0.6 * r[f"{name}8"]
                if r["horizon"] == 8
                else r[f"{name}4"]
            )


LEARNED = ("temporal", "spectral", "shuffle", "incidence", "quadratic")
MODELS = ("price", "strict", "linear", "full", *LEARNED)
HORIZONS = ("4", "6", "8", "final")


def contrasts(w, pairs):
    obs = {(r["case"], r["parent"]): r for r in read_rows(w / "race/follow.tsv")}
    for c, (x, y) in pairs.items():
        a, b = obs[c, x["parent"]], obs[c, y["parent"]]
        for h in HORIZONS:
            key = "net" + h if h != "final" else "margin"
            if a[key] == "" or b[key] == "":
                continue
            suffix = "" if h == "final" else h
            yield {
                "case": c,
                "stage": h,
                "first": x["parent"],
                "second": y["parent"],
                "gap": int(a[key]) - int(b[key]),
                "best_gain": max(0, int(a[key]), int(b[key])),
                "first_gain": int(a[key]),
                "second_gain": int(b[key]),
                "price": y["gap"] - x["gap"],
                **{k: x[k] - y[k] for k in ("strict", "linear", "full")},
                **{k: x[k + suffix] - y[k + suffix] for k in LEARNED},
            }


def split(rows):
    for h in HORIZONS:
        for scope in ("all", "equal", "unequal"):
            subset = [
                r
                for r in rows
                if r["stage"] == h
                and (scope == "all" or (scope == "equal") == (r["strict"] == 0))
            ]
            if subset:
                yield h, scope, subset


def ranks(rows):
    for h, scope, batch in split(rows):
        for m in MODELS:
            decisions = [r[m] >= 0 for r in batch]
            truth = [r["gap"] for r in batch]
            yield {
                "stage": h,
                "scope": scope,
                "model": m,
                "pairs": len(batch),
                "informative": sum(v != 0 for v in truth),
                "right": sum(r[m] * r["gap"] > 0 for r in batch),
                "ties": sum(r[m] == 0 and r["gap"] != 0 for r in batch),
                "switched": sum(not b for b in decisions),
                "benefit": sum(
                    0 if take_first else -gap
                    for take_first, gap in zip(decisions, truth, strict=True)
                ),
                "regret": sum(
                    max(0, -gap if take_first else gap)
                    for take_first, gap in zip(decisions, truth, strict=True)
                ),
                "mae": sum(abs(r["gap"] - r[m]) for r in batch) / len(batch)
                if m not in ("price", "strict")
                else "",
            }


def energy(rows):
    for h, scope, batch in split(rows):
        truth = np.array([r["gap"] for r in batch])
        baseline = np.array([r["temporal"] for r in batch])
        error = truth - baseline
        for m in LEARNED[1:]:
            shift = np.array([r[m] for r in batch]) - baseline
            dot = float(error @ shift)
            norm = float(shift @ shift)
            reduction = 2 * dot - norm
            require(
                abs(np.sum(error**2 - (error - shift) ** 2) - reduction) < 1e-6,
                "residual energy",
            )
            yield {
                "stage": h,
                "scope": scope,
                "model": m,
                "pairs": len(batch),
                "base_error": float(error @ error),
                "dot": dot,
                "energy": norm,
                "reduction": reduction,
                "quarter": 0.5 * dot - 0.0625 * norm,
                "changes": int(((baseline >= 0) != (baseline + shift >= 0)).sum()),
            }


def reversals(rows):
    by = {(r["case"], r["stage"]): r for r in rows}
    for c in sorted({r["case"] for r in rows}):
        f = by[c, "final"]
        final = f["gap"]
        yield {
            "case": c,
            "equal": int(f["strict"] == 0),
            "leader": f["first"],
            "alternate": f["second"],
            **{"gap" + h: by.get((c, h), {}).get("gap", "") for h in HORIZONS},
            **{
                f"pred_{k}": int(np.sign(f[k]))
                for k in ("linear", "strict", "temporal", "spectral", "shuffle")
            },
            "turn": int(by.get((c, "4"), {}).get("gap", 0) * final < 0),
        }


def predict(w):
    _, pairs = registered(w)
    channels(w, pairs)
    rows = list(contrasts(w, pairs))
    return {
        "contrasts": rows,
        "ranking": ranks(rows),
        "energy": energy(rows),
        "changes": reversals(rows),
    }


if __name__ == "__main__":
    run(predict)
