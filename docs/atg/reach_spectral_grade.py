"""Audit forecast errors, policy disagreements and physical opportunity ceilings."""

import argparse
from collections import defaultdict
from itertools import combinations
from pathlib import Path

import geo_panel as ep
import numpy as np
from construct_spectral_grade import extract
from frontier_actions import digest, read, require
from reach_spectral import MODELS, SEED, STEPS, TARGETS

REPORT = (*STEPS, "work", "utility")


def interval(x):
    means = np.random.default_rng(SEED).choice(x, (5000, len(x))).mean(axis=1)
    return tuple(np.quantile(means, [0.025, 0.975]).round(6))


def verify(q):
    root = q / "spectral"
    freeze = root / "freeze.json"
    frozen = read(freeze)
    ep.require_pins(root, frozen["files"])
    ep.require_pins(root, frozen["inputs"])
    ep.require_pins(ep.SOURCE, frozen["code"])
    launch = q / "panel/launch.json"
    ep.require_pins(q, read(launch))
    require(read(launch)[str(freeze)] == digest(freeze), "lock mismatch")
    history = q / "panel/history.tsv"
    calls = q / "panel/calls.tsv"
    parent = q / "temporal/fresh/parents.tsv"
    pins = {
        str(f): digest(f)
        for f in (freeze, launch, history, parent, calls, Path(__file__))
    }
    forecasts = extract(root / "predictions.tsv", ("case", "method", "model"))
    policies = extract(root / "decisions.tsv", ("case", "model"))
    labels = extract(history, ("case", "method"))
    received = extract(calls, ("case", "parent"))
    parents = extract(parent, ("case", "parent"))
    menus = {c: [] for c, m in labels if m == "ordinary"}
    require(len(menus) == 64 and len(forecasts) == len(parents) * len(MODELS), "cohort")
    actual = {}
    for key, r in labels.items():
        c, a = key
        path = q / "panel/branches" / c / a / "check.stdout"
        receipt = read(path)
        require(
            digest(path) == received[key]["receipt"]
            and receipt["best_checked"]["TOTAL"] == int(r["search4"])
            and r["score"] == r["search4"]
            and int(r["work"]) == int(r["work4"]),
            "outcome drift",
        )
        scores = {s: int(r[s]) for s in STEPS}
        charge = int(r["work"]) / 1e6
        actual[key] = {
            **scores,
            "work": charge,
            "utility": round(scores["search4"] + charge / 5, 8),
            "witness": receipt["best_checked"]["file_sha256"],
            "child": "ordinary",
        }
        if key in parents:
            menus[c].append(a)
            quote = int(parents[key]["price"])
            require(
                int(r["quoted"]) == quote
                and scores["arrival"] <= quote
                and all(float(forecasts[c, a, m]["arrival"]) == quote for m in MODELS),
                "arrival",
            )
            actual[key]["child"] = parents[key]["child_sha"]
    require(sum(len(x) for x in menus.values()) == len(parents), "missing parent")
    return dict(sorted(menus.items())), actual, forecasts, policies, pins


def losses(menus, actual, pred):
    for target in REPORT:
        data = []
        bias = []
        centered = []
        for c, arms in menus.items():
            if not arms:
                continue
            err = np.array(
                [
                    [
                        float(pred[c, a, m][target]) - actual[c, a][target]
                        for m in MODELS
                    ]
                    for a in arms
                ]
            )
            data.append(np.mean(err**2, axis=0))
            bias.append(np.mean(err, axis=0))
            if len(arms) > 1:
                centered.append(((err - err.mean(0)) ** 2).mean(0))
        for mode, rows in (("mse", data), ("bias", bias), ("within_mse", centered)):
            mat = np.array(rows)
            out = {
                "target": target,
                "metric": mode,
                "founders": len(rows),
                **dict(zip(MODELS, mat.mean(0).round(8), strict=True)),
            }
            for rival in ("price", "direct", "normalized", "shuffle"):
                d = mat[:, MODELS.index("spectral")] - mat[:, MODELS.index(rival)]
                out["lo_" + rival], out["hi_" + rival] = interval(d)
            yield out


def select(menus, actual, policies):
    for c, offers in menus.items():
        arms = sorted(offers) or ["ordinary"]
        best = {k: min(actual[c, a][k] for a in arms) for k in TARGETS}
        for decision in TARGETS:
            for m in (*MODELS, "hindsight"):
                if m == "hindsight":
                    arm = min(arms, key=lambda a: actual[c, a][decision])
                else:
                    require(
                        int(policies[c, m]["parents"]) == len(offers), "parent count"
                    )
                    arm = policies[c, m][decision]
                require(arm in arms, "illegal decision")
                r = actual[c, arm]
                yield {
                    "case": c,
                    "horizon": decision,
                    "model": m,
                    "choice": arm,
                    **r,
                    **{"regret_" + s: round(r[s] - best[s], 8) for s in TARGETS},
                }


def summary(choices):
    for decision in TARGETS:
        for m in (*MODELS, "hindsight"):
            rows = [r for r in choices if r["horizon"] == decision and r["model"] == m]
            totals = {
                k: round(sum(r[k] for r in rows), 8)
                for k in (*REPORT, *("regret_" + s for s in TARGETS))
            }
            yield {
                "horizon": decision,
                "model": m,
                "optimal": sum(r["regret_" + decision] == 0 for r in rows),
                **totals,
            }


def disagreements(menus, choices):
    for target in TARGETS:
        policy = {(r["case"], r["model"]): r for r in choices if r["horizon"] == target}
        for m, b in combinations(
            ("spectral", *(s for s in MODELS if s != "spectral")), 2
        ):
            changed = [
                c for c in menus if policy[c, m]["choice"] != policy[c, b]["choice"]
            ]
            diff = [
                round(policy[c, b][target] - policy[c, m][target], 8) for c in menus
            ]
            wins = sum(d > 0 for d in diff)
            losses = sum(d < 0 for d in diff)
            lo, hi = interval(diff)
            out = {
                "horizon": target,
                "model": m,
                "rival": b,
                "changed": len(changed),
                "different_child": sum(
                    policy[c, m]["child"] != policy[c, b]["child"] for c in changed
                ),
                "different_final": sum(
                    policy[c, m]["witness"] != policy[c, b]["witness"] for c in changed
                ),
                "win": wins,
                "tie": len(changed) - wins - losses,
                "loss": losses,
                "saving": round(sum(diff), 8),
                "lo": lo,
                "hi": hi,
                **{
                    "saving_" + k: round(
                        sum(policy[c, b][k] - policy[c, m][k] for c in changed), 8
                    )
                    for k in REPORT
                },
                "cases": ",".join(changed),
            }
            yield out


def opportunity(menus, actual, policies):
    for c, arms in menus.items():
        if not arms:
            continue
        quotes = min(actual[c, a]["arrival"] for a in arms)
        cheapest = [a for a in arms if actual[c, a]["arrival"] == quotes]
        by_child = defaultdict(list)
        for a in arms:
            by_child[actual[c, a]["child"]].append(a)
        nominated = {policies[c, m]["search4"] for m in MODELS}
        scores = [actual[c, a]["search4"] for a in arms]
        best = min(scores)

        def distinct(group, k, owner=c):
            return len({actual[owner, a][k] for a in group})

        duplicated = [group for group in by_child.values() if len(group) > 1]
        yield {
            "case": c,
            "parents": len(arms),
            "children": len(by_child),
            "repeated_children": len(duplicated),
            "repeated_new_score": sum(distinct(g, "search4") > 1 for g in duplicated),
            "repeated_new_final": sum(distinct(g, "witness") > 1 for g in duplicated),
            "repeated_new_work": sum(distinct(g, "work") > 1 for g in duplicated),
            "arrivals": distinct(arms, "arrival"),
            "finals": distinct(arms, "witness"),
            "scores": len(set(scores)),
            "best": best,
            "spread": max(scores) - best,
            "tied_cheapest": len(cheapest),
            "price_regret": actual[c, policies[c, "price"]["search4"]]["search4"]
            - best,
            "cheapest_regret": min(actual[c, a]["search4"] for a in cheapest) - best,
            "nominated": len(nominated),
            "nominated_children": distinct(nominated, "child"),
            "nominated_regret": min(actual[c, a]["search4"] for a in nominated) - best,
        }


def main(q, check):
    menus, actual, pred, policies, pins = verify(q)
    choices = list(select(menus, actual, policies))
    tables = {
        "choices": choices,
        "losses": list(losses(menus, actual, pred)),
        "summary": list(summary(choices)),
        "disagreements": list(disagreements(menus, choices)),
        "opportunity": list(opportunity(menus, actual, policies)),
    }
    out = {k + ".tsv": ep.tsv(v) for k, v in tables.items()}
    out["check.json"] = ep.encode(
        {"inputs": pins, "files": {k: ep.sha(v) for k, v in out.items()}}
    )
    ep.publish(q / "spectral/grade", out, check)
    print(ep.sha(out["check.json"]))
    print(ep.tsv([r for r in tables["summary"] if r["horizon"] == "search4"]).decode())


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("archive", type=Path)
    cli.add_argument("--check", action="store_true")
    args = cli.parse_args()
    main(args.archive.resolve(), args.check)
