"""Audit mixed policies and attribute post-probe savings by initial price gap."""

import argparse
from pathlib import Path

from alternatives_rights import read_rows
from frontier_actions import require
from futures_tail_fit import MODES
from stitches_rights import collection, owner, save


def reconcile(root):
    decisions = collection(root, "choices")
    gates = collection(root / "race", "decisions")

    def index(path):
        rows = read_rows(root / path)
        keyed = {(*owner(r), r["policy"]): r for r in rows}
        require(len(keyed) == len(rows) == 240, "trajectory coverage")
        return keyed

    proofs = index("retry/project/routes.tsv")
    trials = index("live.tsv")
    for key, r in trials.items():
        p = proofs[key]
        require(
            int(p["baseline"]) == int(r["floor"])
            and int(p["revised"]) >= int(r["floor"])
            and int(p["total"]) == int(r["total"]) + int(p["extra"]) <= 56_000_000,
            "proof accounting",
        )
    for rule in read_rows(root / "summary.tsv"):
        g, gate, method = rule["group"], rule["gate"], rule["method"]
        keys = []
        for key, row in decisions.items():
            if key[0] != g:
                continue
            dual = gate == "always" or (
                gate != "never" and int(gates[key]["buy_" + gate])
            )
            keys.append((*key, MODES[int(row[method])] if dual else "tbr24"))
        require(len(keys) == (64 if g == "base" else 16), "coverage")
        for field in ("floor", "price", "total"):
            require(
                sum(int(trials[k][field]) for k in keys) == int(rule[field]),
                "selection",
            )
        revised = {
            field: sum(int(proofs[k][field]) for k in keys)
            for field in ("revised", "extra", "total", "strict", "verified")
        }
        yield {
            field: rule[field]
            for field in ("group", "gate", "method", "price", "floor")
        } | revised


def attribute(study):
    for cohort in ("tail", "hold"):
        root = study / cohort
        if cohort == "hold":
            gaps = {
                owner(r): int(r["local_advantage"])
                for r in read_rows(root / "benefit.tsv")
            }
            policies = collection(root, "choices")
        else:
            gaps = {}
            policies = {}
            for r in read_rows(root / "choices.tsv"):
                key = owner(r)
                gaps[key] = int(r["price_margin"])
                policies.setdefault(key, {})[r["policy"]] = int(r["selected"])
            paths = {
                (*owner(r), int(r["position"])): int(r["greedy4"])
                for r in read_rows(root / "paths.tsv")
            }
            for key, item in policies.items():
                item["greedy4"] = int(
                    (paths[*key, 0] - paths[*key, 1] or gaps[key]) > 0
                )
        prices = {
            (*owner(r), r["policy"]): int(r["price"])
            for r in read_rows(root / "live.tsv")
        }
        for g in ("base", "multi"):
            subset = [k for k in policies if k[0] == g]
            require(len(subset) == (64 if g == "base" else 16), "coverage")
            for label, lo, hi in (
                ("tie", 0, 0),
                ("one", 1, 1),
                ("two_or_more", 2, 10**9),
            ):
                keys = [k for k in subset if lo <= abs(gaps[k]) <= hi]

                def scores(method, keys=keys, prices=prices, policies=policies):
                    return [prices[*k, MODES[int(policies[k][method])]] for k in keys]

                cur = scores("price")
                best = [min(prices[*k, mode] for mode in MODES) for k in keys]
                for method in ("forecast", "local", "greedy4"):
                    diff = [x - y for x, y in zip(cur, scores(method), strict=True)]
                    yield {
                        "cohort": cohort,
                        "group": g,
                        "gap": label,
                        "method": method,
                        "n": len(keys),
                        "opportunities": sum(
                            x > y for x, y in zip(cur, best, strict=True)
                        ),
                        "available": sum(cur) - sum(best),
                        "wins": sum(x > 0 for x in diff),
                        "losses": sum(x < 0 for x in diff),
                        "gain": sum(diff),
                        "gross": sum(max(x, 0) for x in diff),
                        "cost": sum(max(-x, 0) for x in diff),
                    }


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("study", type=Path)
    cli.add_argument("--check", action="store_true")
    args = cli.parse_args()
    base = args.study.resolve()
    save(base / "hold/joint.tsv", list(reconcile(base / "hold")), args.check)
    save(base / "hold/attribution.tsv", list(attribute(base)), args.check)
