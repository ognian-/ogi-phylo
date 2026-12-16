"""Screen for exact policies by intersecting sets of optimal actions.

The certificate is conditional on the entire deterministic forecast and
compares actions in this menu only. It grants no phylogenetic bound.
"""

import argparse
from pathlib import Path

from adapt_value import Plan, Portfolio
from adapt_value_grade import table
from adapt_value_lock import ACTIONS, inputs, publish, read, require, sha


def cover(menu, terminal=False):
    """Return a two-call witness if one exists, and the all-depth call bound.

    Each forecast scenario gets an integer bit mask of its optimal actions.
    In a feedback cell every scenario has the same observed incumbent.
    Only those still above their menu minimum impose a requirement.
    """
    winners = [
        sum(1 << j for j in menu.actions if row[j][-1] == best)
        for row, best in zip(menu.rows, menu.winners, strict=True)
    ]
    lower = upper = 2 * menu.mass + 1
    witness = None
    for j in menu.actions:
        cells = {}
        for row, weight, mask in zip(menu.rows, menu.w, winners, strict=True):
            obs = row[j][-1:] if terminal else row[j]
            mass, common = cells.get(obs, (0, None))
            if not (mask & (1 << j)):
                common = mask if common is None else common & mask
            cells[obs] = (mass + weight, common)
        need = menu.mass + sum(
            mass for mass, common in cells.values() if common is not None
        )
        lower = min(need, lower)
        if need >= upper or any(common == 0 for _, common in cells.values()):
            continue
        after = {
            obs: None if common is None else (common & -common).bit_length() - 1
            for obs, (_, common) in cells.items()
        }
        witness = (j, after)
        upper = need
    return witness, lower, upper if witness is not None else None


def screened(menu, cap, terminal=False):
    """Emit the same feedback tree as Bellman, using a fast sufficient test."""
    if cap < 2:
        return menu.adaptive(cap, terminal=terminal)
    witness, lower, calls = cover(menu, terminal=terminal)
    if witness is None or (cap > 2 and calls != lower):
        return menu.adaptive(cap, terminal=terminal)
    j, after = witness

    def key(x):
        return x[-1:] if terminal else x

    # Preserve the global observation order of the reference DP even for
    # a subtree in which the first occurrence of an observation was removed.
    counts = dict.fromkeys(after, 0)
    losses = dict.fromkeys(after, 0)
    edges = {obs: [] for obs in after}
    order = {
        k: {key(x): {} for x in menu.columns[k]}
        for k in set(after.values())
        if k is not None
    }
    for row, w, target in zip(menu.rows, menu.w, menu.winners, strict=True):
        obs = key(row[j])
        counts[obs] += w
        losses[obs] += target * w
        k = after[obs]
        if k is not None:
            group = order[k][key(row[k])]
            group[obs] = group.get(obs, 0) + w * target
    for by_feedback in order.values():
        for label, totals in by_feedback.items():
            for obs, score in totals.items():
                edges[obs].append((label, Plan(score, 0)))
    branches = []
    for obs, k in after.items():
        if k is None:
            child = Plan(losses[obs], 0)
        else:
            child = Plan(losses[obs], counts[obs], k, tuple(edges[obs]))
        branches.append((obs, child))
    return Plan(menu.floor, calls, j, tuple(branches)), 0


def audit(root, cohort, check):
    path = root / "value" / cohort
    payload = path / "policies.json"
    require(sha(payload) == read(path / "freeze.json")["policy"], "policy pin")
    plans = {(x["case"], x["cap"]): x for x in read(payload) if x["panel"] == "oracle"}
    predictions, w, v, _ = inputs(root, cohort)
    rows = []
    for i, f in enumerate(predictions):
        names = f["queue"]["full"]
        menu = Portfolio(w[i], v[i][:, [ACTIONS.index(x) for x in names], :])
        for rule in ("trajectory", "terminal"):
            witness, lo, hi = cover(menu, terminal=rule == "terminal")
            two, three = (plans[f["case"], cap]["plans"][rule] for cap in (2, 3))
            require(
                (witness is None) == (two["loss"] > menu.floor),
                "incomplete two-call test",
            )
            if three["loss"] == menu.floor:
                require(lo <= three["calls"], "inadmissible call bound")
            if witness is not None:
                j, after = witness
                require(
                    two["calls"] == hi and two["tree"][0] == names[j],
                    "suboptimal cover",
                )
                for key, node in two["tree"][1]:
                    action = after[tuple(key)]
                    require(
                        (node[0] if node else None)
                        == (names[action] if action is not None else None),
                        "second action",
                    )
                if lo == hi:
                    require(
                        two["tree"] == three["tree"] and three["calls"] == lo,
                        "three-call continuation",
                    )
            rows.append(
                {
                    "case": f["case"],
                    "rule": rule,
                    "weight": menu.mass,
                    "bound": lo,
                    "witness_calls": hi,
                    "first": names[witness[0]] if witness else "",
                    "certified_two": int(witness is not None),
                    "certified_any": int(hi == lo),
                    "two_states": two["states"],
                    "three_states": three["states"],
                }
            )
    publish(path / "cover.tsv", table(rows), check)
    for rule in ("trajectory", "terminal"):
        subset = [r for r in rows if r["rule"] == rule]
        print(
            cohort,
            rule,
            len(subset),
            "two",
            sum(r["certified_two"] for r in subset),
            "any",
            sum(r["certified_any"] for r in subset),
            "lower",
            sum(r["bound"] for r in subset) / 120,
            "fallback states",
            sum(r["two_states"] for r in subset if not r["certified_two"]),
            sum(r["three_states"] for r in subset if not r["certified_any"]),
        )


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("archive", type=Path)
    cli.add_argument("cohort", choices=("history", "fresh"))
    cli.add_argument("--check", action="store_true")
    args = cli.parse_args()
    audit(args.archive.resolve(), args.cohort, args.check)
