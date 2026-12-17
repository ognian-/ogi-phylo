"""Exploratory decomposition of exact pair corrections on the two available challengers."""

import argparse
from itertools import product
from pathlib import Path

import numpy as np
from alternatives_race_grade import interval, trace
from alternatives_race_model import ARMS, CASES
from alternatives_race_transfer import inputs
from frontier_actions import require, table
from preserve_fit import contrast, evaluate, load
from preserve_race_model import priority, requests
from survive_predict import read_rows

# Prefix state features, current depth, remaining allowance and incumbent family.
SHARED = (*range(14), 28, 29, 38)


def split(model, both):
    x = np.asarray(both, dtype=float)
    require(x.shape == (2, 39), "need exactly two challenger rows")
    observed = evaluate(model, x)
    z = contrast(x, model["center"], model["scale"], 6)
    require(
        np.array_equal(z[0, list(SHARED)], z[1, list(SHARED)]), "mismatched incumbent"
    )
    m = np.isin(np.arange(z.shape[1]), SHARED)
    same = np.outer(m, m)
    local = np.outer(~m, ~m)
    mixed = ~(same | local)
    q = model["quadratic"][:, :, 0]
    q = (q + q.T) / 2
    pieces = {}
    for k, region in (("shared", same), ("mixed", mixed), ("local", local)):
        weights = region * q
        values = np.sum((z @ weights) * z, 1)
        impact = (z[0] - z[1]) @ weights @ (z[0] + z[1])
        require(abs(impact - (values[0] - values[1])) < 1e-10, "polarization")
        pieces[k] = values
    require(
        abs(pieces["shared"][0] - pieces["shared"][1]) < 1e-10,
        "shared terms changed rank",
    )
    pieces["linear"] = observed["linear"][:, 0]
    pieces["incidence"] = observed["residual"][:, 0] - sum(pieces.values())
    require(np.allclose(sum(pieces.values()), observed["residual"][:, 0]), "lost term")
    return pieces


def chosen(estimate, eligible):
    winner = None
    for i, yes in enumerate(eligible):
        if (
            yes
            and estimate[i] > 0
            and (winner is None or estimate[i] > estimate[winner])
        ):
            winner = i
    return winner


def results(v, previous):
    old = v.parent / "atg-preserve.NpNf9xFy"
    model = load(old / "fit/coefficients.npz")["retain"]
    data, h = inputs(old if previous else v)
    tags = ("incidence", "shared", "mixed", "local")
    candidates = {
        "linear": [],
        "residual": [],
        "without_shared": [],
        "without_mixed": [],
        "without_local": [],
        "mixed_alone": [],
        "local_alone": [],
        "quarter": [],
        "half": [],
        "three_quarters": [],
    }
    decisions = []
    provenance = "prior" if previous else "fresh"
    by = {
        (r["case"], r["model"]): r
        for r in read_rows(v / "race/transfer_rows.tsv")
        if r["cohort"] == provenance and r["gate"] == "repeat"
    }
    per_founder = []
    for c in CASES:
        paid = {a: data[c, a] for a in ARMS}
        leader, *others = priority(paid)
        boot = paid["shared"]["bootstrap"]
        room = 256000000 - boot - sum(x["work"] for x in paid.values())
        items = [r for r in requests(c, paid, boot, 256) if r["action"] == "retain"]
        if not items:
            for x in candidates.values():
                x.append(0)
            per_founder.append([0] * 16)
            continue
        require([r["arm"] for r in items] == others, "wrong comparison")
        pieces = split(model, [r["x"] for r in items])
        eligible = [room >= paid[leader]["work"] + paid[a]["work"] for a in others]
        outcomes = [
            trace(h, c, room, paid[leader]["score"], leader, a)["actual"]
            for a in others
        ]
        base = pieces["linear"]
        full = sum(pieces.values())
        votes = {
            "linear": base,
            "residual": full,
            "without_shared": full - pieces["shared"],
            "without_mixed": full - pieces["mixed"],
            "without_local": full - pieces["local"],
            "mixed_alone": base + pieces["mixed"],
            "local_alone": base + pieces["local"],
            "quarter": base + 0.25 * (full - base),
            "half": base + 0.5 * (full - base),
            "three_quarters": base + 0.75 * (full - base),
        }

        def value(y, eligible=eligible, outcomes=outcomes):
            w = chosen(y, eligible)
            return outcomes[w] if w is not None else 0

        for action, y in votes.items():
            won = value(y)
            if action in ("linear", "residual"):
                require(won == int(by[c, action]["net"]), "sealed policy disagreement")
            candidates[action].append(won)
        per_founder.append(
            [
                value(
                    base + sum(b * pieces[k] for b, k in zip(bits, tags, strict=True))
                )
                for bits in product((0, 1), repeat=4)
            ]
        )
        decisions.append(
            {
                "cohort": provenance,
                "case": c,
                "leader": leader,
                "first": others[0],
                "second": others[1],
                "eligible": sum(eligible),
                "diff": outcomes[0] - outcomes[1],
                **{k: float(q[0] - q[1]) for k, q in pieces.items()},
                "residual": float(full[0] - full[1]),
            }
        )
    figures = []
    for key, net in candidates.items():
        d = np.asarray(net) - np.asarray(candidates["linear"])
        figures.append(
            {"cohort": provenance, "operator": key, "net": sum(net), **interval(d)}
        )
    # Every ordering of the four corrections gets equal weight. The Shapley values
    # describe realized menu choices, not causal effects of the input channels.
    from itertools import permutations

    effects = np.zeros(4)
    vals = np.asarray(per_founder).sum(0)
    for order in permutations(range(4)):
        mask = 0
        for j in order:
            new = mask + 2 ** (3 - j)
            effects[j] += (vals[new] - vals[mask]) / 24
            mask = new
    require(np.isclose(effects.sum(), vals[-1] - vals[0]), "attribution mismatch")
    return {
        "terms": decisions,
        "ablations": figures,
        "attribution": [
            {"cohort": provenance, **dict(zip(tags, effects.tolist(), strict=True))}
        ],
    }


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("v", type=Path)
    cli.add_argument("--check", action="store_true")
    args = cli.parse_args()
    v = args.v.resolve()
    old, new = results(v, True), results(v, False)
    for key in old:
        path = v / "race" / f"{key}.tsv"
        table(path, old[key] + new[key], check=args.check or path.exists())
