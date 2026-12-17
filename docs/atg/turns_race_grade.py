"""Reconcile paid interventions and score each held challenger against its own controls."""

import argparse
from collections import defaultdict
from pathlib import Path

import numpy as np
from alternatives_race_model import CASES
from frontier_actions import require, table
from reach_panel_runs import pin
from survive_predict import read_rows
from turns_race_model import CAP, METHODS, RANKERS, SEED, choose, order

LIMIT = CAP * 10**6
EXTEND = ("step2", "tail4")


def bootstrap(values):
    sample = np.asarray(values)
    require(sample.shape == (len(CASES),), "one row per founder required")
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


def label(r):
    ints = {
        "cap",
        "room",
        "gap",
        "strict",
        "eligible",
        "deadline_first",
        "deadline_full",
    }
    return {
        k: int(v)
        if k in ints
        else float(v)
        if k in {"linear", "shrunk", "full", "shuffle"}
        else v
        for k, v in r.items()
    }


def registered(w):
    for name in ("opening", "lock"):
        pin(w / f"race/{name}.json")
    plans = {(r["case"], r["method"]): r for r in read_rows(w / "race/decisions.tsv")}
    pairs = defaultdict(list)
    for r in read_rows(w / "race/forecasts.tsv"):
        pairs[r["case"]].append(label(r))
    require(len(plans) == len(CASES) * len(METHODS) + 2 * len(pairs), "missing plans")
    for c, rows in pairs.items():
        require(
            len(rows) == 2
            and len({q["parent"] for q in rows}) == 2
            and rows[0]["gap"] <= rows[1]["gap"],
            "missing pair",
        )
        for m in METHODS:
            require(plans[c, m]["parent"] == choose(m, rows), "different ranking")
        require(
            len({bool(plans[c, m]["parent"]) for m in RANKERS}) == 1,
            "different purchase rule",
        )
        if rows[0]["strict"] != rows[1]["strict"]:
            require(
                len({plans[c, m]["parent"] for m in RANKERS if m.startswith("strict")})
                == 1,
                "spectral override",
            )
    return plans, pairs


def histories(w, plans):
    root = w / "panel/live"
    pin(root / "summary.json")
    calls = {q["folder"]: q for q in read_rows(root / "calls.tsv")}
    results = {(r["case"], r["method"]): r for r in read_rows(root / "results.tsv")}
    by = defaultdict(list)
    for r in read_rows(root / "usages.tsv"):
        key = r["case"], r["method"]
        info = calls[r["folder"]]
        require(
            info["case"] == r["case"]
            and info["step"] == r["step"]
            and info["arm"] == r["arm"]
            and info["work"] == r["bill"]
            and info["limit"] == r["limit"]
            and int(info["work"]) <= int(info["limit"]),
            "usage mismatch",
        )
        by[key].append((r, info))
    require(by.keys() == plans.keys() == results.keys(), "unexpected policy panel")
    paid = {}
    common = {r["case"]: int(r["fee"]) for r in read_rows(w / "panel/fees.tsv")}
    for key, rows in by.items():
        c, m = key
        rr = results[key]
        route = plans[key]
        prior = common[c]
        starts = []
        for i, (r, z) in enumerate(rows):
            require(
                int(r["index"]) == i
                and int(r["before"]) == prior
                and prior + int(r["limit"]) <= LIMIT
                and int(r["after"]) == prior + int(z["work"]),
                "meter",
            )
            prior += int(z["work"])
            if z["step"] == "step0":
                starts.append(z["arm"])
        all_calls = [z for _, z in rows]
        ordered = [("initial", "initial")]
        ordered.extend((a, "step0") for a in starts)
        keep = route["continuation"].split(",") if route["continuation"] else []
        ordered.extend((a, step) for step in EXTEND for a in keep)
        invoked = [(z["arm"], z["step"]) for z in all_calls]
        if invoked[-1][1] == "terminal":
            invoked.pop()
        require(
            invoked == ordered[: len(invoked)]
            and (len(invoked) == len(ordered) or rr["stop"])
            and len(rows) == int(rr["calls"])
            and sum(int(z["jobs"]) for z in all_calls) == int(rr["jobs"]),
            "purchased jobs differ from the schedule",
        )
        best = min(int(z["score"]) for z in all_calls)
        proof = max(int(z["lower"]) for z in all_calls)
        require(
            int(rr["used"]) == prior <= LIMIT
            and int(rr["fee"]) == common[c]
            and proof == int(rr["lower"]) <= int(rr["score"]) == best
            and any(
                z["witness"] == rr["witness"] and int(z["score"]) == best
                for z in all_calls
            )
            and (
                not proof
                or any(
                    z["proof"] == rr["proof"] and int(z["lower"]) == proof
                    for z in all_calls
                )
            ),
            "unowned result",
        )
        require(
            ",".join(starts) == route["prefix"]
            and rr["continuation"] == route["continuation"],
            "unmatched purchases",
        )
        paid[c, m] = all_calls
    return results, paid


def candidate(c, a, b, results, paid):
    event = "candidate-" + b
    base = results[c, "leader"]
    resp = results[c, event]
    route = paid[c, event]
    leader = paid[c, "leader"]
    same = lambda row: row["step"] in ("initial", "step0")
    require(
        [r["receipt"] for r in route if same(r)]
        == [r["receipt"] for r in leader if same(r)],
        "different starts",
    )
    retained = [r for r in route if r["step"] in EXTEND and r["arm"] == b]
    keep = [r for r in route if same(r) or (r["step"] in EXTEND and r["arm"] == a)]
    delayed = min(int(r["score"]) for r in keep)
    other = min([delayed, *[int(r["score"]) for r in retained]])
    require(other == int(resp["score"]), "unexpected search from proof call")
    raw_work = sum(int(r["work"]) for r in retained)
    shared_lower = max(int(r["lower"]) for r in keep)
    candidate_lower = max([shared_lower, *[int(r["lower"]) for r in retained]])
    out = {
        "leader_price": int(base["score"]),
        "delayed": delayed,
        "price": other,
        "margin": int(base["score"]) - other,
        "gain": delayed - other,
        "delay": delayed - int(base["score"]),
        "leader_floor": int(base["lower"]),
        "lower": int(resp["lower"]),
        "floor_change": int(resp["lower"]) - int(base["lower"]),
        "via_candidate": candidate_lower - shared_lower,
        "via_final": int(resp["lower"]) - candidate_lower,
        "jobs": sum(int(r["jobs"]) for r in retained),
        "work": raw_work,
        "extra": int(resp["used"]) - int(base["used"]),
        "used": int(resp["used"]),
    }
    for stage, name in (("step2", "first"), ("tail4", "full")):
        subset = [
            r
            for r in route
            if r["step"] == stage or (stage == "tail4" and r["step"] == "step2")
        ]
        complete = len(subset) == (2 if stage == "step2" else 4) and all(
            int(r["complete"]) for r in subset
        )
        out[name + "_work"] = sum(int(r["work"]) for r in subset) if complete else ""
        out[name + "_deferred"] = int(any(int(r["deferred"]) for r in subset))
    return out


def evaluate(plans, pairs, results, paid):
    rows = []
    for c, labels in pairs.items():
        for q in labels:
            b = q["parent"]
            record = candidate(c, q["leader"], b, results, paid)
            require(record["margin"] == record["gain"] - record["delay"], "lost time")
            rows.append({**q, **record})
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
    return rows


def ranking(rows, plans):
    grouped = defaultdict(list)
    for r in rows:
        grouped[r["case"]].append(r)
    for c, (x, y) in grouped.items():
        truth = x["margin"] - y["margin"]
        for m in RANKERS:
            dx, dy = order(m, x), order(m, y)
            sign = (dx > dy) - (dx < dy)
            best = x if sign >= 0 else y
            yield {
                "case": c,
                "method": m,
                "a": x["parent"],
                "b": y["parent"],
                "a_count": x["strict"],
                "b_count": y["strict"],
                "tied": int(x["strict"] == y["strict"]),
                "eligible": x["eligible"] + y["eligible"],
                "both_paid": int(min(x["jobs"], y["jobs"]) >= 2),
                "purchased": int(bool(plans[c, m]["parent"])),
                "truth": truth,
                "predicted": sign,
                "hit": float(0.5 + 0.5 * np.sign(sign * truth)) if truth else "",
                "regret": max(x["margin"], y["margin"]) - best["margin"],
                "pick": best["parent"],
                "linear_gap": x["linear"] - y["linear"],
                "correction": x["full"] - y["full"] - (x["linear"] - y["linear"]),
            }


def strata(ordering):
    filters = {
        "all": lambda r: True,
        "equal": lambda r: r["tied"],
        "unequal": lambda r: not r["tied"],
        "zero": lambda r: not (r["a_count"] or r["b_count"]),
        "positive_tie": lambda r: r["tied"] and r["a_count"] > 0,
        "comparable": lambda r: r["both_paid"],
        "voted": lambda r: r["purchased"] and r["eligible"] == 2,
        "voted_tie": lambda r: r["tied"] and r["purchased"] and r["eligible"] == 2,
    }
    for scope, condition in filters.items():
        for m in RANKERS:
            group = [r for r in ordering if r["method"] == m and condition(r)]
            hits = [r["hit"] for r in group if r["truth"]]
            yield {
                "scope": scope,
                "method": m,
                "pairs": len(group),
                "different": len(hits),
                "correct": sum(hits),
                "accuracy": float(np.mean(hits)) if hits else "",
                "regret": sum(r["regret"] for r in group),
                "max_gap": max([0, *[abs(r["truth"]) for r in group]]),
            }


def comparisons(results, plans, pairs):
    for base in ("leader", "linear", "strict-linear"):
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
                **bootstrap(gains),
                **{"lb_" + k: v for k, v in bootstrap(floors).items()},
            }


def aggregate(results, plans, pairs, candidates):
    lookup = {(r["case"], r["parent"]): r for r in candidates}
    for m in METHODS:
        rows = [results[c, m] for c in CASES]
        chosen = [
            lookup[c, plans[c, m]["parent"]] for c in pairs if plans[c, m]["parent"]
        ]
        result = {
            "method": m,
            "n": len(rows),
            "purchased": len(chosen),
            **{
                k: sum(int(r[k]) for r in rows)
                for k in ("score", "lower", "used", "jobs")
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
                result["margin"]
                == sum(int(results[c, "leader"]["score"]) for c in CASES)
                - result["score"],
                "lost contribution",
            )
        yield result


def clocks(rows):
    for k in ("first", "full"):
        for group in ("all", "ordinary", "deferred"):
            batch = [
                r
                for r in rows
                if r[k + "_work"]
                and (
                    group == "all" or bool(r[k + "_deferred"]) == (group == "deferred")
                )
            ]
            y = np.array([r[k + "_work"] for r in batch]) / 1e6
            p = np.array([r["deadline_" + k] for r in batch]) / 1e6
            yield {
                "clock": k,
                "group": group,
                "n": len(batch),
                "actual": float(y.mean()) if batch else "",
                "mae": float(np.mean(abs(p - y))) if batch else "",
                "bias": float(np.mean(p - y)) if batch else "",
            }


def grade(w):
    plans, pairs = registered(w)
    results, paid = histories(w, plans)
    rows = evaluate(plans, pairs, results, paid)
    ranks = list(ranking(rows, plans))
    return {
        "candidates": rows,
        "ranking": ranks,
        "strata": strata(ranks),
        "comparisons": comparisons(results, plans, pairs),
        "totals": aggregate(results, plans, pairs, rows),
        "clock": clocks(rows),
    }


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("w", type=Path)
    cli.add_argument("--check", action="store_true")
    args = cli.parse_args()
    for name, batch in grade(args.w.resolve()).items():
        path = args.w / "race" / f"{name}.tsv"
        rows = list(batch)
        table(path, rows, check=args.check or path.exists())
        print(name, len(rows))
