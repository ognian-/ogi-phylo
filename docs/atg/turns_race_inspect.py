"""Diagnostic ranking error, paid regret decomposition and held physical response probe."""

import argparse
from pathlib import Path

import numpy as np
from frontier_actions import read, require, table
from reach_panel_runs import pin
from survive_predict import read_rows
from turns_race_grade import CASES, bootstrap, registered
from turns_race_model import RANKERS


def feature(name, q):
    if name == "price":
        return -q["gap"]
    if name == "compat_rank":
        return -q[name] if q["support"] else -1e9
    return q[name]


def panel(w):
    rows = {}
    for r in read_rows(w / "race/candidates.tsv"):
        rows[r["case"], r["parent"]] = {
            k: float(v) if k not in ("case", "parent", "leader") and v != "" else v
            for k, v in r.items()
        }
    for p in read_rows(w / "race/probes.tsv"):
        index = p["case"], p["arm"]
        if index in rows:
            require(
                int(p["strict"]) == rows[index]["strict"], "strict feature mismatch"
            )
            rows[index].update(
                {
                    k: float(v)
                    for k, v in p.items()
                    if k not in ("case", "arm", "strict_keys")
                }
            )
    plans, pairs = registered(w)
    return plans, {
        c: [rows[c, r["parent"]] for r in labels] for c, labels in pairs.items()
    }


def decomposition(q, vote):
    best = max([0, *[r["margin"] for r in q]])
    viable = [r for r in q if r["eligible"]]
    real = max([0, *[r["margin"] for r in viable]])
    base = max([r["margin"] for r in viable], default=0)
    net = next(r["margin"] for r in viable if vote == r["parent"]) if vote else 0
    veto = real if not vote else 0
    loss = real - base if vote else 0
    regret = base - net if vote else 0
    require(
        best == net + (best - real) + veto + loss + regret
        and min(veto, loss, regret) >= 0,
        "loss identity",
    )
    return {
        "opportunity": int(best),
        "timing": int(best - real),
        "abstention": int(veto),
        "overspend": int(loss),
        "ranking": int(regret),
        "net": int(net),
    }


def lost(plans, pairs):
    for m in ("price", *RANKERS):
        group = [decomposition(q, plans[c, m]["parent"]) for c, q in pairs.items()]
        yield {"method": m, **{k: sum(r[k] for r in group) for k in group[0]}}


def variants(names, plans, pairs):
    for mode in ("alone", "after-count"):
        for name in names:
            for tag in ("all", "equal", "unequal"):
                batch = []
                effects = {}
                for c, (x, y) in pairs.items():
                    tied = x["strict"] == y["strict"]
                    if tag != "all" and tied != (tag == "equal"):
                        continue
                    values = [
                        (r["strict"] if mode == "after-count" else 0, feature(name, r))
                        for r in (x, y)
                    ]
                    orientation = int(values[0] > values[1]) - int(
                        values[0] < values[1]
                    )
                    gap = x["margin"] - y["margin"]
                    base = plans[c, "strict"]["parent"]
                    eligible = [r for r in (x, y) if r["eligible"]]
                    chosen = (
                        max(
                            eligible,
                            key=lambda r, name=name, mode=mode: (
                                r["strict"] if mode == "after-count" else 0,
                                feature(name, r),
                            ),
                        )
                        if base
                        else None
                    )
                    if chosen:
                        baseline = x if x["parent"] == base else y
                        effects[c] = chosen["margin"] - baseline["margin"]
                    batch.append(
                        {
                            "distinct": int(gap != 0),
                            "correct": (0.5 + 0.5 * np.sign(gap * orientation))
                            if gap
                            else 0,
                            "change": int(bool(chosen and chosen["parent"] != base)),
                            "net": int(chosen["margin"]) if chosen else 0,
                        }
                    )
                yield {
                    "mode": mode,
                    "measure": name,
                    "scope": tag,
                    "n": len(batch),
                    **{k: sum(r[k] for r in batch) for k in batch[0]},
                    **bootstrap([effects.get(c, 0) for c in CASES]),
                }


def residual(pairs):
    for scope in ("all", "equal", "zero", "positive_tie", "unequal"):
        for m in ("linear", "shrunk", "full", "shuffle"):
            batch = []
            for x, y in pairs.values():
                same = x["strict"] == y["strict"]
                if not {
                    "all": True,
                    "equal": same,
                    "unequal": not same,
                    "zero": same and not x["strict"],
                    "positive_tie": same and x["strict"] > 0,
                }[scope]:
                    continue
                truth = x["margin"] - y["margin"]
                base = x["linear"] - y["linear"]
                guess = x[m] - y[m]
                batch.append((truth, base, guess))
            if not batch:
                continue
            t, b, z = np.asarray(batch).T
            e = t - z
            r = t - b
            d = z - b
            # Improvement in squared error decomposes into alignment less added variance.
            alignment = 2 * d @ r
            power = d @ d
            require(np.isclose(r @ r - e @ e, alignment - power), "energy accounting")
            yield {
                "scope": scope,
                "model": m,
                "pairs": len(t),
                "nonzero": int(np.count_nonzero(t)),
                "mae": float(abs(e).mean()),
                "rmse": float(np.sqrt(np.mean(e**2))),
                "alignment": float(alignment),
                "power": float(power),
                "reduction": float(alignment - power),
                "flips": int(np.sum((z >= 0) != (b >= 0))),
            }


def run(w):
    pin(w / "race/probe.json")
    plans, pairs = panel(w)
    opts = read(w / "race/probes-ranks.json")
    return {
        "loss": lost(plans, pairs),
        "probe-ranks": variants(opts["controls"], plans, pairs),
        "energy": residual(pairs),
    }


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("w", type=Path)
    cli.add_argument("--check", action="store_true")
    args = cli.parse_args()
    for name, batch in run(args.w.resolve()).items():
        path = args.w / "race" / f"{name}.tsv"
        rows = list(batch)
        table(path, rows, check=args.check or path.exists())
        print(name, len(rows))
