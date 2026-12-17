"""Founder-paired commitment, switch value, displaced cursors and cost frontiers."""

from collections import defaultdict
from pathlib import Path

import numpy as np

from alternatives_rights import read_rows, verify_pins
from construct_panel_donors import seal
from frontier_actions import digest, ledger, require
from futures_rights import RESERVE
from reversals_panel_live import LONG, SHORT
from reversals_panel_start import SEED, parser
from stitches_rights import owner, save

VALUES = (
    "score",
    "floor",
    "jobs",
    "total",
    "retained",
    "full",
    "generator",
    "scanner",
    "menu",
    "reserve",
    "producer",
    "proof_work",
    "verify",
    "other",
    "paid_cpu",
    "replay_cpu",
)


def interval(x, draws):
    v = np.asarray(x, dtype=np.int64)
    lo, hi = np.percentile(v[draws].sum(axis=1), [2.5, 97.5])
    return {
        "saved": int(v.sum()),
        "wins": int((v > 0).sum()),
        "losses": int((v < 0).sum()),
        "ties": int((v == 0).sum()),
        "gross": int(v[v > 0].sum()),
        "harm": int(-v[v < 0].sum()),
        "low": float(lo),
        "high": float(hi),
    }


def targets(labels, prices, left, right):
    """Use only the first two prices for the causal baselines. All oracles break ties by schedule order."""
    first = int(left > right)
    return {
        "price": labels[first],
        "price_turn": labels[first + 2],
        "oracle_commit": min(labels[:2], key=prices.get),
        "oracle_turn": min(labels[2:4], key=prices.get),
        "oracle_after_price": min([labels[first], labels[first + 2]], key=prices.get),
        "oracle_dual": min(labels[:4], key=prices.get),
        "oracle_portfolio": min(labels, key=prices.get),
    }


def frontier(plan, r, info):
    start = min(int(plan[x]) for x in ("current", "challenger") if plan[x])
    baseline = int(plan["spent"]) + RESERVE
    score = start
    floor = max(int(info[x]) for x in ("start_floor", "tbr_floor"))
    used = baseline
    trail = [(used, score, floor)]
    for e in ledger(Path(r["folder"]) / "run"):
        if e["event"] == "commit":
            used = baseline + e["online_used"]
            score = min(score, e["total"])
        elif e["event"] == "proof":
            used += e["work"] + e["verify_work"] + e["guide_work"]
            if e["verified"]:
                floor = max(floor, e["lower_bound"])
        else:
            continue
        require(floor <= score and used >= trail[-1][0], "invalid mark")
        trail.append((used, score, floor))
    require(
        (used, score, floor) == tuple(int(r[k]) for k in ("total", "price", "floor")),
        "unreconciled terminal",
    )
    return trail


def endpoint(trail, cap):
    return next(t for t in reversed(trail) if t[0] <= cap)


def key(r):
    return *owner(r), r["policy"]


def grade(root, policies):
    schedule = {key(r): r for r in read_rows(root / "schedule.tsv")}
    paid = {key(r): r for r in read_rows(root / "live.tsv")}
    accounts = {key(r): r for r in read_rows(root / "accounts.tsv")}
    marks = defaultdict(list)
    for r in read_rows(root / "marks.tsv"):
        marks[key(r)].append(r)
    totals = []
    comparisons = []
    decisions = []
    cases = []
    dynamic = []
    for group in ("base", "multi"):
        names = sorted({c for g, c, p in accounts if g == group})
        draws = np.random.default_rng(SEED).integers(0, len(names), (5000, len(names)))
        choices = defaultdict(list)
        journal = {}
        for c in names:
            prices = {p: int(accounts[group, c, p]["score"]) for p in policies}
            pair = marks[group, c, policies[0]][1]
            left, right = int(pair["left"]), int(pair["right"])
            known = targets(policies, prices, left, right)
            for p in policies:
                journal[c, p] = frontier(
                    schedule[group, c, p], paid[group, c, p], accounts[group, c, p]
                )
            for rule, p in {**{p: p for p in policies}, **known}.items():
                r = accounts[group, c, p]
                choices[rule].append(r)
                decisions.append(
                    {
                        "group": group,
                        "case": c,
                        "method": rule,
                        "policy": p,
                        "left": left,
                        "right": right,
                        "chart": pair["price"],
                        **{
                            x: r[x]
                            for x in (
                                "score",
                                "floor",
                                "jobs",
                                "total",
                                "witness",
                                "proof",
                            )
                        },
                    }
                )
            best0 = prices[known["oracle_commit"]]
            best1 = prices[known["oracle_turn"]]
            cases.append(
                {
                    "group": group,
                    "case": c,
                    "gap": left - right,
                    "price": known["price"],
                    "cheapest": prices[known["price"]],
                    "control": prices[policies[-1]],
                    "commitment": best0,
                    "switch": best1,
                    "opportunity": max(0, best0 - best1),
                    "price_regret": prices[known["price"]] - best0,
                    "best": known["oracle_dual"],
                    **prices,
                }
            )
            for i in range(2):
                stay = marks[group, c, policies[i]]
                turn = marks[group, c, policies[i + 2]]
                n = 2 + (len(policies[i]) - 2) // 2
                cut = min(n, len(stay), len(turn)) - 1
                stamp = stay[cut]
                gap = int(stamp["left"]) - int(stamp["right"])
                behind = (1 if i else -1) * gap
                delta = prices[policies[i]] - prices[policies[i + 2]]
                dynamic.append(
                    {
                        "group": group,
                        "case": c,
                        "first": i,
                        "price_pick": known["price"] == policies[i],
                        "gap": left - right,
                        "switch_gap": behind,
                        "before": stamp["price"],
                        "eligible": int(cut == n - 1),
                        "complete": int(
                            int(accounts[group, c, policies[i]]["full"])
                            and int(accounts[group, c, policies[i + 2]]["full"])
                        ),
                        "gain": delta,
                        "won_both": int(delta > 0 and prices[policies[i + 2]] < best0),
                        "source": stamp["source"],
                        "witness": stamp["witness"],
                    }
                )
        for rule, batch in choices.items():
            total = {
                k: sum((float if k.endswith("_cpu") else int)(r[k]) for r in batch)
                for k in VALUES
            }
            totals.append(
                {
                    "group": group,
                    "policy": rule,
                    "count": len(names),
                    **total,
                    "max": max(int(r["total"]) for r in batch),
                    "owners": sum(bool(r["proof"]) for r in batch),
                }
            )
        for a, b in [
            (policies[2], policies[0]),
            (policies[3], policies[1]),
            ("price_turn", "price"),
            ("oracle_dual", "oracle_commit"),
            ("oracle_after_price", "price"),
            ("oracle_commit", "price"),
            ("oracle_dual", "price"),
            ("oracle_turn", "oracle_commit"),
            *[(k, policies[-1]) for k in choices if k != policies[-1]],
        ]:
            change = []
            for l, r in zip(choices[a], choices[b], strict=True):
                c = l["case"]
                require(r["case"] == c, "unpaired founder")
                work = min(int(l["total"]), int(r["total"]))
                _, ls, lf = endpoint(journal[c, l["policy"]], work)
                _, rs, rf = endpoint(journal[c, r["policy"]], work)
                change.append(
                    (
                        int(r["score"]) - int(l["score"]),
                        int(l["floor"]) - int(r["floor"]),
                        int(r["total"]) - int(l["total"]),
                        rs - ls,
                        lf - rf,
                    )
                )
            scores, floors, costs, common, common_bound = zip(*change, strict=True)
            comparisons.append(
                {
                    "group": group,
                    "a": a,
                    "b": b,
                    **interval(scores, draws),
                    **{"lb_" + k: v for k, v in interval(floors, draws).items()},
                    "work_saved": sum(costs),
                    "matched_saved": sum(common),
                    "matched_lower": sum(common_bound),
                }
            )
    return {
        "totals": totals,
        "comparisons": comparisons,
        "choices": decisions,
        "gaps": cases,
        "opportunity": dynamic,
    }


def run(h, long, check):
    root = h / "long" if long else h
    files = [root / (f + ".json") for f in ("paid", "launch", "audit")]
    for f in files:
        verify_pins(f)
    for name, batch in grade(root, LONG if long else SHORT).items():
        target = root / (name + ".tsv")
        save(target, batch, check)
        files.append(target)
    seal(root / "summary.json", [*files, Path(__file__).resolve()], check)
    print(root, digest(root / "summary.json"))


if __name__ == "__main__":
    cli = parser()
    cli.add_argument("--long", action="store_true")
    a = cli.parse_args()
    run(a.archive.resolve(), a.long, a.check)
