"""Retrospective support-function forecasts on the two physical donor archives.

Run from the checkout with NumPy and SciPy. Only the prefix and known offers
are used for geometry. The two-job outcomes have already been studied.
"""

import argparse
import csv
import json
import sys
from pathlib import Path

import numpy as np
import realize_geometry as charts
import survive_predict as forecast
from directed_geometry import check
from frontier_trials import data, scores

BITS = ((np.arange(256)[:, None] >> np.arange(8)) & 1).astype(int)


def site_costs(x):
    """Free internal SNP costs per assignment including the fixed reference edge."""

    def leaf(s):
        return (
            np.frombuffer(s.encode(), "u1")[:, None] != np.frombuffer(b"ACGT", "u1")
        ).astype(int)

    def send(v):
        return np.minimum(v, v.min(axis=-1, keepdims=True) + 1)

    tips = {k: leaf(v) for k, v in x["leaves"].items()}
    common = leaf(x["reference"])
    for i, group in enumerate(x["groups"]):
        a, b, c = (tips[k] for k in group)
        common = (
            common
            + np.stack([send(send(a + b) + c), send(send(a + c) + b)])[BITS[:, i]]
        )
    rows = np.vstack(
        [
            (common + sum(send(tips[a] + tips[b]) for a, b in anchors)).min(-1)
            for anchors in x["anchors"]
        ]
    )
    check(np.array_equal(rows.sum(1), np.ravel(scores(x))), "assignment costs")
    return rows


def projections(x, rng, draws):
    # A point has a root indicator and eight binary one-hot slot vectors
    # specific to its root. Draw one functional for the *whole* menu.
    g = rng.standard_normal((2, 17, draws))
    slot = np.vstack(
        [v[0] + np.where(BITS[:, :, None], v[2::2], v[1::2]).sum(1) for v in g]
    )
    costs = site_costs(x)
    # Original sites get iid nonnegative multipliers. Include the same fixed
    # reference as the original optimization, with each column's multiplier.
    demand = -costs @ rng.exponential(size=(costs.shape[1], draws))
    return np.column_stack((-costs.sum(1), slot, demand))


def support(trees, fold=False):
    # A union of products over exact parent keys. Project away provenance
    # only after forming all tuples reachable under a single matching key.
    present = np.zeros((2, 256), dtype=bool)
    pool = charts.pool(trees)
    if fold:
        folded = {(r, None): 0 for r, _ in pool}
        for (root, _), mask in pool.items():
            folded[root, None] |= mask
        pool = folded
    for (root, _), mask in pool.items():
        present[root] |= (charts.MASKS & ~mask) == 0
    return np.flatnonzero(present)


def responses(root, row, seed, rng, draws):
    x = data(f"literal-{seed}/{row['case']}")

    def decode(path):
        return charts.literal((root / "physical" / path).read_bytes(), x)

    prefix = list(map(decode, row["prefix"]))
    actions = {a["id"]: list(map(decode, a["paths"])) for a in row["candidates"]}
    values = projections(x, rng, draws)
    out = []
    for stage in row["stages"]:
        old = [prefix[i] for i in stage["input"]]
        base = values[support(old)].max(0)
        out.append(
            [values[support(old + actions[i])].max(0) - base for i in forecast.IDS]
        )
    out = np.asarray(out)
    check(out.min() >= 0, "monotone optional admission")
    sets = [
        [support(prefix + actions[i], fold) for i in forecast.IDS]
        for fold in (False, True)
    ]
    return out, sets


def read(root, seed, files, count, draws, rng):
    p = forecast.panel(root, files, count)
    rows = [responses(root, row, seed, rng, draws) for row in p.records]
    r = np.stack([a for a, _ in rows])
    p.sets = [s for _, s in rows]
    check(np.array_equal(p.x[:, :, 0], r[:, -1, :, 0]), "current quote")
    return p, r[:, :, :, 1:]


def operators(r):
    """Action-local linear and spectral readouts, including temporal transport."""
    # Each row is a response across directions. Preserve marginal summaries
    # separately and study joint variation at a common direction.
    x = r - r.mean(-1, keepdims=True)
    gram = x @ x.T
    gram /= max(np.trace(gram), 1e-12)
    strength, basis = np.linalg.eigh(gram)
    filt = (basis * (strength / (strength + 0.1))) @ basis.T
    return gram, filt


def representations(r, early):
    # Aggregate older responses as two lag channels. All historical quotes
    # reprice today's proposed donor, regardless of earlier availability.
    n = len(early)
    today = r[-1]
    stacked = r.reshape(-1, r.shape[-1])
    moments = [r.mean(-1), r.std(-1), (r > 0).mean(-1)]

    def local(op):
        return np.column_stack([op.diagonal(), op.sum(1), op @ early])

    raw, spec = map(local, operators(today))
    full_raw, full_spec = operators(stacked)

    def capture(m):
        # Rows at today's actions. Track cross-action coupling at each lag
        # and distinguish diagonal transport from other actions.
        return np.column_stack(
            [m[-n:, j : j + n].diagonal() for j in range(0, len(m) - n, n)]
        )

    # For temporal readouts keep lag-specific outgoing mass, not just total.
    def lagged(op):
        return np.column_stack(
            [
                capture(op),
                *[op[-n:, j : j + n].sum(1) for j in range(0, len(op) - n, n)],
            ]
        )

    return {
        "marginal": np.column_stack([v[-1] for v in moments]),
        "linear": raw,
        "spectrum": spec,
        "past": np.column_stack([v[:-1].T for v in moments]),
        "time_linear": lagged(full_raw),
        "time_spectrum": lagged(full_spec),
    }


def design(r, early):
    by = [representations(v, e) for v, e in zip(r, early, strict=True)]
    return {k: np.stack([b[k] for b in by]) for k in by[0]}


def models(direct, r, draws):
    yield "immediate", direct[:, :, :2]
    yield "direct", direct
    slot, site = np.split(r, [draws], axis=-1)

    # Equal contribution of each nonconstant view to each snapshot trace.
    # Center each view independently, since the probes have different units.
    def normalize(v):
        x = v - v.mean(-1, keepdims=True)
        return x / np.maximum(np.sqrt((x * x).sum((2, 3), keepdims=True)), 1e-12)

    joint = np.concatenate([normalize(slot), normalize(site)], axis=-1)
    marginals = {"marginal": [], "past": []}
    for name, v in (("slot", slot), ("site", site), ("joint", joint)):
        blocks = design(v, direct[:, :, 0])
        # Use both original marginal summaries including their means.
        for part, items in marginals.items():
            if name == "joint":
                blocks[part] = np.concatenate(items, 2)
            else:
                items.append(blocks[part])
        base = [direct, blocks["marginal"], blocks["linear"]]
        yield name + "_moments", np.concatenate(base[:2], 2)
        yield name + "_cov", np.concatenate(base, 2)
        yield name + "_spectral", np.concatenate(base + [blocks["spectrum"]], 2)
        yield name + "_lag_moments", np.concatenate([*base[:2], blocks["past"]], 2)
        yield (
            name + "_lag_cov",
            np.concatenate([*base, blocks["past"], blocks["time_linear"]], 2),
        )
        hist = base + [blocks["spectrum"], blocks["past"], blocks["time_linear"]]
        yield name + "_history", np.concatenate(hist, 2)
        yield name + "_transport", np.concatenate(hist + [blocks["time_spectrum"]], 2)
        # Preserve every snapshot kernel while breaking the alignment of
        # directions across time. The joint view permutes each half separately.
        rng = np.random.default_rng(167)
        shuffled = v.copy()
        for window in shuffled:
            for stage in window[:-1]:
                for start in range(0, stage.shape[1], draws):
                    view = stage[:, start : start + draws]
                    view[:] = view[:, rng.permutation(draws)]
        null = design(shuffled, direct[:, :, 0])
        for key in ("linear", "spectrum"):
            check(np.allclose(null[key], blocks[key]), "snapshot invariance")
        yield (
            name + "_unaligned",
            np.concatenate(hist[:-1] + [null["time_linear"], null["time_spectrum"]], 2),
        )


def audit(test, gain):
    a, b = np.triu_indices(forecast.H, 1)
    stage = test.x[:, :, 0]
    tied = stage[:, a] == stage[:, b]
    direction = np.sign(gain[:, a] - gain[:, b])
    eligible = tied & (direction != 0)
    same = np.array(
        [
            [
                [np.array_equal(v[i], v[j]) for i, j in zip(a, b, strict=True)]
                for v in sets
            ]
            for sets in test.sets
        ]
    )
    summary = {}
    for name, keep in (("all", tied), ("strict", tied & (stage[:, a] > 0))):
        discord = keep & eligible
        summary[name] = {
            "ties": int(keep.sum()),
            "discordant": int(discord.sum()),
            "founders": int(discord.any(1).sum()),
            "same_physical_among_ties": int((keep & same[:, 0]).sum()),
            "same_physical_support": int((discord & same[:, 0]).sum()),
            "same_folded_support": int((discord & same[:, 1]).sum()),
        }

    def hits(net):
        return ((1 + np.sign(net[:, a] - net[:, b]) * direction) * 0.5 * eligible).sum(
            1
        )

    return summary, hits, eligible.sum(1)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("archive", type=Path)
    parser.add_argument("--draws", type=int, default=256)
    parser.add_argument("--seed", type=int, default=271828)
    parser.add_argument("--tsv", action="store_true", help="emit one row per model")
    args = parser.parse_args()
    if args.draws < 2:
        parser.error("at least two directions required")
    prior = args.archive / "atg-realize.tKbsBRi2"
    recent = args.archive / "atg-survive.CYM2Q0qV"
    rng = np.random.default_rng(args.seed)
    train, a = read(prior, 7719301, ["train.jsonl", "test.jsonl"], 140, args.draws, rng)
    test, b = read(recent, 7719302, ["test.jsonl"], 60, args.draws, rng)
    check(
        train.names == test.names
        and len(set(train.fingerprints + test.fingerprints)) == 200,
        "founders",
    )
    d = forecast.labels(prior / "actions", ["train.tsv", "held.tsv"], train.cases)
    h = forecast.H
    check(
        np.array_equal(train.x[:, :, 0], (d["prefix"] - d["action"])[:, :h]),
        "training replay",
    )
    predictions = {}
    for name, x in models(
        np.concatenate([train.x, test.x]), np.concatenate([a, b]), args.draws
    ):
        predictions[name] = forecast.fit(
            x[:140], d["gain"][:, :h], d["delta"][:, :h], x[140:]
        )
    outcomes = forecast.labels(recent / "actions", ["held.tsv"], test.cases)
    check(
        np.array_equal(
            test.x[:, :, 0], (outcomes["prefix"] - outcomes["action"])[:, :h]
        ),
        "action replay",
    )
    mask = test.x[:, :, 0] > 0
    reversal = outcomes["gain"][:, :h] < 0
    picks = {
        k: np.where(v["net"].max(1) > 0.5, v["net"].argmax(1), h)
        for k, v in predictions.items()
    }
    draw = np.random.default_rng(413).integers(60, size=(4000, 60))
    summary, hits, pairs = audit(test, outcomes["gain"])
    result = {"pairs": summary}
    baseline = hits(predictions["direct"]["net"])
    # Diagnostic second decision. Keep the direct hold or exact gain,
    # changing only which offer with that price is selected.
    early = np.column_stack((test.x[:, :, 0], np.zeros(len(test.cases))))
    tied = early[:, :h] == early[np.arange(len(early)), picks["direct"], None]
    win = np.where(tied, outcomes["gain"][:, :h], -np.inf).max(1)
    result["tie_oracle"] = int(np.where(picks["direct"] == h, 0, win).sum())
    for name, p in predictions.items():
        choice = picks[name]
        diff = choice != picks["direct"]
        saved = outcomes["gain"][np.arange(60), choice]
        delta = saved - outcomes["gain"][np.arange(60), picks["direct"]]
        error = ((p["loss"] - reversal) ** 2 * mask).sum(1)
        hit = hits(p["net"])
        rescore = np.where(tied, p["net"], -np.inf).argmax(1)
        rescore = np.where(picks["direct"] == h, h, rescore)
        result[name] = {
            "saved": int(saved.sum()),
            "switches": int(diff.sum()),
            "hits": float(hit.sum()),
            "founder_accuracy": round(
                float((hit[pairs > 0] / pairs[pairs > 0]).mean()), 5
            ),
            "tie_only_saved": int(
                outcomes["gain"][np.arange(len(rescore)), rescore].sum()
            ),
            "loss_brier": round(float(error.sum() / mask.sum()), 5),
            "delta_interval": np.quantile(delta[draw].sum(1), [0.025, 0.975]).tolist(),
            "hits_delta_interval": np.quantile(
                (hit - baseline)[draw].sum(1), [0.025, 0.975]
            ).tolist(),
        }
    if args.tsv:
        writer = csv.writer(sys.stdout, delimiter="\t", lineterminator="\n")
        writer.writerow(["draws", "seed", "model", *result["direct"]])
        for name in predictions:
            writer.writerow([args.draws, args.seed, name, *result[name].values()])
    else:
        print(json.dumps(result, indent=2))


if __name__ == "__main__":
    main()
