"""Evaluate histories using only interventions purchased under the same prefix."""

from pathlib import Path

import numpy as np
from alternatives_rights import read_rows, verify_pins
from frontier_actions import ledger, require
from futures_race_metrics import auc
from reversals_steer_open import GATES, SEED
from reversals_steer_review import METHODS, code, options
from stitches_rights import collection, owner, save


def triple(prices, control, draw):
    gain = control - prices
    bounds = np.quantile(gain[draw].sum(axis=1), [0.025, 0.975])
    return {
        "saving": int(gain.sum()),
        "lo": float(bounds[0]),
        "hi": float(bounds[1]),
        "gross": int(np.maximum(0, gain).sum()),
        "harm": int(np.maximum(0, -gain).sum()),
        "wins": int(sum(gain > 0)),
        "losses": int(sum(gain < 0)),
        "largest": int(max(gain)),
    }


def opens(vote, gate):
    if gate == "positive":
        return int(vote["positive"])
    if gate in ("never", "always"):
        return gate == "always"
    return int(vote["buy_" + gate])


def reconcile(root, trials, choices, period, method="local", file="native"):
    results = []
    for key, live in collection(root, file).items():
        vote = choices[*key, method]
        forced = trials[*key, vote["adaptive"]]
        for field in (
            "order",
            "price",
            "jobs",
            "alignment",
            "reference",
            "limit",
            "spent",
        ):
            require(
                live[field] == forced[field],
                "changed outcome " + str((key, field, live[field], forced[field])),
            )
        for field in ("source.pb", "witness.pb"):
            require(
                (Path(live["checkpoint"]) / field).read_bytes()
                == (Path(forced["checkpoint"]) / field).read_bytes(),
                "changed terminal",
            )
        if method == "local":
            require(live["floor"] == forced["floor"], "changed floor")
        require(int(live["floor"]) <= int(live["price"]), "invalid live floor")
        require(vote["adaptive"].startswith(live["order"]), "predicted path")
        records = [
            e for e in ledger(Path(live["folder"]) / "run") if e["event"] == "search"
        ]
        for i, event in enumerate(records[2:], start=2):
            signed = int(vote["margin" if i < 2 + period else "margin_after"])
            require(
                abs(signed) == event["cursor_margin"]
                and event["cursor_negative"] is (signed < 0),
                "changed margin",
            )
        results.append(
            {
                "group": key[0],
                "case": key[1],
                "policy": vote["adaptive"],
                "order": live["order"],
                "price": live["price"],
                "floor": live["floor"],
                "forced_floor": forced["floor"],
                "native": live["total"],
                "forced": forced["total"],
                "delta": int(live["total"]) - int(forced["total"]),
            }
        )
    require(len(results) * len(METHODS) == len(choices), "native coverage")
    return results


def grade(study, long, check):
    root = study / "steer"
    menu = collection(root, "votes")
    verify_pins(root / "lock.json")
    panel = study / "panel"
    period, cap, tbr = (3, 88_000_000, "tbr32") if long else (1, 56_000_000, "tbr24")
    if long:
        panel = panel / "long"
        root = root / "long"
    verify_pins(root / "decisions.json")
    verify_pins(panel / "paid.json")
    files = read_rows(panel / "live.tsv")
    trials = {(*owner(r), r["policy"]): r for r in files}
    choices = {(*owner(r), r["method"]): r for r in read_rows(root / "choices.tsv")}
    n = 32 if long else 80
    require(len(trials) == len(files) == 5 * n and len(choices) == 4 * n, "coverage")
    require(
        all(
            int(r["floor"]) <= int(r["price"]) and int(r["total"]) <= cap for r in files
        ),
        "invalid pair",
    )
    summary = []
    changes = []
    rankings = []
    for g in ("base", "multi"):
        keys = sorted(owner(r) for r in files if r["policy"] == tbr and r["group"] == g)
        size = len(keys)
        require(size == (16 if long or g == "multi" else 64), "group")
        draw = np.random.default_rng(SEED).integers(0, size, (5000, size))

        def field(selected, name, keys=keys):
            return np.array(
                [
                    int(trials[*key, s][name])
                    for key, s in zip(keys, selected, strict=True)
                ]
            )

        incumbent = [tbr] * size
        price = [choices[*key, "price"]["fixed"] for key in keys]
        baseline = field(incumbent, "price")
        for method in METHODS:
            votes = [choices[*key, method] for key in keys]
            for k, vote in zip(keys, votes, strict=True):
                a, b = int(vote["first"]), int(vote["last"])
                require(
                    vote["fixed"] == code(period, a, a)
                    and vote["adaptive"] == code(period, a, b),
                    "switched before review",
                )
                options_paid = [
                    int(trials[*k, code(period, a, j)]["price"]) for j in (0, 1)
                ]
                changes.append(
                    {
                        **vote,
                        "stay": options_paid[a],
                        "switch": options_paid[1 - a],
                        "take": options_paid[b],
                        "opportunity": options_paid[a] - min(options_paid),
                        "saved": options_paid[a] - options_paid[b],
                    }
                )
            for gate in ("always", "never", *GATES, "positive"):
                if long and gate not in ("always", "never"):
                    continue
                buys = [opens(menu[k], gate) for k in keys]
                fixed = [
                    v["fixed"] if buy else tbr
                    for buy, v in zip(buys, votes, strict=True)
                ]
                for rule in ("fixed", "adaptive"):
                    if gate == "never" and (rule != "fixed" or method != "price"):
                        continue
                    chosen = [
                        v[rule] if buy else tbr
                        for buy, v in zip(buys, votes, strict=True)
                    ]
                    measure = field(chosen, "price")
                    row = {
                        "group": g,
                        "method": method,
                        "gate": gate,
                        "rule": rule,
                        "bought": int(sum(buys)),
                        "changed": sum(
                            a != b for a, b in zip(chosen, fixed, strict=True)
                        ),
                    }
                    for name in ("price", "floor", "total", "jobs"):
                        row[name] = int(field(chosen, name).sum())
                    for comparator, base in (
                        ("tbr", baseline),
                        ("price", field(price, "price")),
                        ("fixed", field(fixed, "price")),
                    ):
                        row.update(
                            {
                                comparator + "_" + label: number
                                for label, number in triple(measure, base, draw).items()
                            }
                        )
                    summary.append(row)
                    if (
                        not long
                        and rule == "fixed"
                        and method == "local"
                        and gate in GATES
                    ):
                        earned = baseline - field([v["fixed"] for v in votes], "price")
                        rankings.append(
                            {
                                "group": g,
                                "gate": gate,
                                "positives": sum(earned > 0),
                                "auc": auc(
                                    [float(menu[k][gate]) for k in keys],
                                    list(earned > 0),
                                ),
                                "hits": sum(
                                    b and x > 0
                                    for b, x in zip(buys, earned, strict=True)
                                ),
                                "saving": row["tbr_saving"],
                            }
                        )
    save(root / "summary.tsv", summary, check)
    save(root / "returns.tsv", changes, check)
    if rankings:
        save(root / "ranking.tsv", rankings, check)
    released = root / "released"
    verify_pins(released / "dispatch.json")
    for method in ("local", "forecast"):
        results = reconcile(released, trials, choices, period, method, method)
        save(released / (method + "-replay.tsv"), results, check)
        for g in ("base", "multi"):
            group = [r for r in results if r["group"] == g]
            print(
                method,
                g,
                len(group),
                {
                    k: sum(int(r[k]) for r in group)
                    for k in ("native", "forced", "price", "floor", "forced_floor")
                },
            )
    if not long:
        candidate = reconcile(root, trials, choices, period)
        save(
            root / "reproduction.tsv",
            [{k: v for k, v in r.items() if k != "forced_floor"} for r in candidate],
            check,
        )


if __name__ == "__main__":
    opts = options()
    grade(opts.study.resolve(), opts.long, opts.check)
