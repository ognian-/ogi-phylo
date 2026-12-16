"""Exploratory active sampling of the locked four-step refinement simulator.

Only the callback sees terminal simulations. Marginal frequencies alone
suffice for exact comparisons between single-action expectations. We compare
their spectrum with the scenario-wise spectrum and direct priorities.
"""

import argparse
import math
from fractions import Fraction
from pathlib import Path

import numpy as np

import diverge_grade as dg
import frontier_trials as ft
import geo_panel as ep
import response_intervene as model
import response_intervene_bits as packed
import response_intervene_grade as grade
import survive_predict as sp
from directed_geometry import check

RULES = (
    "order",
    "frequency",
    "spread",
    "energy",
    "rank1",
    "rank2",
    "ridge",
    "joint_energy",
    "joint_rank2",
    "joint_ridge",
)
BUDGETS = (0, 1, 2, 3, 4, 6, 8, 12, 100)


def integer_masses(weights):
    law = [Fraction(float(x)).limit_denominator(10000) for x in weights]
    check(
        sum(law) == 1
        and all(v > 0 for v in law)
        and all(abs(float(v) - x) < 1e-14 for v, x in zip(law, weights, strict=True)),
        "law",
    )
    denom = math.lcm(*(v.denominator for v in law))
    check(denom <= 100000, "weight scale")
    return np.array([int(v * denom) for v in law], np.int64)


def intervals(x, words):
    """Minimum over sitewise refinements and price of the initial open node."""
    branch = packed.packed(x)
    low = []
    high = []
    for word in words:
        top = ft.tree(x, *divmod(int(word), 256))
        child = list(map(branch, top))
        offset = sum(v for _, _, v in child)
        r = packed.thresholds(t[0] for t in child)
        m = packed.thresholds(t[1] for t in child)
        low.append(offset + (m[0].bit_count() if m else 0))
        # Extra compulsory reference vote for the UA.
        ua = (1 << len(x["reference"])) - 1
        high.append(
            offset + sum((a & b).bit_count() for a, b in zip([ua, *r], m, strict=False))
        )
    return np.array(low), np.array(high)


def remaining(mass, lower, upper):
    """Exact integer dominance, including hold then published action order."""
    diff = mass[:, None] - mass[None, :]
    worst = (np.maximum(diff, 0) @ upper) + (np.minimum(diff, 0) @ lower)
    # Row i always costs less than j, or costs at most as much and wins
    # the deterministic tie. Columns with any dominator need no further work.
    priority = np.arange(len(mass))
    priority[-1] = -1
    earlier = priority[:, None] < priority[None, :]
    out = np.flatnonzero(~((worst < 0) | ((worst == 0) & earlier)).any(0))
    check(len(out), "dominance cycle")
    return out


def rank_score(rule, matrix):
    gram = matrix.T @ matrix
    if rule == "energy":
        return np.diag(gram)
    power, vec = np.linalg.eigh(gram)
    check(power[-1] > 0, "empty eigensystem")
    power = np.maximum(0, power) / power[-1]
    if rule == "ridge":
        value = power / (power + 0.1)
    else:
        rank = int(rule[-1])
        edge = power[-min(rank, len(power))]
        value = (power > 1e-10) & (power >= edge - 1e-10)
    return (vec * vec) @ value


def choose(rule, survivors, mass, span, cells, weights):
    rows = mass[survivors]
    spread = np.ptp(rows, axis=0) * span
    legal = np.flatnonzero(spread > 0)
    check(len(legal), "uncertain decision without remaining query")
    if rule == "order":
        return legal[0]
    if rule == "frequency":
        value = rows.sum(0)
    elif rule == "spread":
        value = spread
    else:
        if rule.startswith("joint_"):
            current = cells[:, survivors, :]
            v = (current - current.mean(1, keepdims=True)) * np.sqrt(
                weights[:, None, None]
            )
            design = v.reshape(-1, len(span))
        else:
            design = rows - rows.mean(0)
        # Exclude columns that drop out of every live expectation.
        value = rank_score(rule.removeprefix("joint_"), design[:, legal] * span[legal])
        return legal[np.round(value / value.max(), 10).argmax()]
    return legal[value[legal].argmax()]


def probe(rule, mass, weights, cells, low, high, query):
    """Iterate until the exact expected-score policy is known."""
    lower = low.copy()
    upper = high.copy()
    history = []
    measured = slack = 0
    while True:
        valid = remaining(mass, lower, upper)
        # Interpolate unqueried words at the fraction of total observed
        # slack still left after refinement. Initially use the midpoint.
        num, den = (measured, slack) if slack else (1, 2)
        totals = mass @ (lower * den + (upper - lower) * num)
        pick = sp.H if totals[sp.H] == totals.min() else int(totals.argmin())
        check(pick in valid, "eliminated point forecast")
        if len(valid) == 1:
            history.append((pick, len(valid), None))
            return history
        k = choose(rule, valid, mass, upper - lower, cells, weights)
        history.append((pick, len(valid), int(k)))
        answer = query(k)
        check(low[k] <= answer <= high[k], "forecast outside biallelic envelope")
        measured += int(answer - low[k])
        slack += int(high[k] - low[k])
        lower[k] = upper[k] = answer


def study(q):
    cases, early, _, picks, preview = model.load(q)
    records = sp.read_rows(q / "intervene/cases.tsv")[model.HISTORY :]
    _, data = grade.tables(q, "oracle", cases, early)
    trace = []
    steps = []
    panel = {}
    for i, case in enumerate(cases):
        x = ft.data(f"literal-{model.SEED}/{case}")
        check(ep.sha(ep.encode(x["leaves"])) == records[i]["obs"], "wrong word basis")
        codes = preview["codes"][i]
        words = np.unique(codes)
        cells = (codes[:, :, None] == words[None, None, :]).astype(np.int64)
        weights = integer_masses(preview["weights"][i])
        mass = np.einsum("s,sak->ak", weights, cells)
        lower, upper = intervals(x, words)
        check(
            np.array_equal(
                upper[np.searchsorted(words, codes)], preview["scores"][i, :, :, 0]
            ),
            "initial score",
        )
        forecast = preview["scores"][i, :, :, -1]
        truth = data["search4"][i]
        rhs = np.round(weights @ forecast, 8)
        target = picks["free_depth4"][i]
        for rule in RULES:
            sampled = []

            def query(k, sampled=sampled, forecast=forecast, codes=codes, words=words):
                sampled.append(k)
                values = forecast[codes == words[k]]
                check(values.min() == values.max(), "inconsistent projected trajectory")
                return int(values[0])

            route = probe(rule, mass, weights, cells, lower, upper, query)
            check(
                route[-1][0] == target and len(set(sampled)) == len(sampled), "decision"
            )
            steps.append(
                {
                    "case": case,
                    "rule": rule,
                    "words": len(words),
                    "informative": int((np.ptp(mass, axis=0) > 0).sum()),
                    "simulated": len(sampled),
                    "queries": ",".join(str(words[k]) for k in sampled),
                    "survivors": ",".join(str(n) for _, n, _ in route),
                }
            )
            for budget in BUDGETS:
                j = min(budget, len(sampled))
                action, live, _ = route[j]
                excess = (rhs[action] - rhs.min()) / weights.sum()
                row = {
                    "case": case,
                    "rule": rule,
                    "budget": budget,
                    "simulations": j,
                    "known": int(live == 1),
                    "pick": sp.ALL[action],
                    "same": int(action == target),
                    "expected_excess": float(excess),
                    "score": int(truth[action]),
                    "regret": int(truth[action] - truth.min()),
                }
                trace.append(row)
                panel.setdefault((rule, budget), []).append(row)
    summary = []
    paired = []
    draws = np.random.default_rng(814903).integers(len(cases), size=(4000, len(cases)))
    weights = np.stack([np.bincount(d, minlength=len(cases)) for d in draws])
    for (rule, budget), rows in panel.items():
        summary.append(
            {
                "rule": rule,
                "budget": budget,
                **{
                    k: sum(r[k] for r in rows)
                    for k in (
                        "simulations",
                        "known",
                        "same",
                        "expected_excess",
                        "score",
                        "regret",
                    )
                },
            }
        )
        for ref in ("frequency", "energy", "joint_energy"):
            if ref == rule:
                continue
            for key in ("simulations", "expected_excess", "score"):
                diff = np.array(
                    [
                        b[key] - r[key]
                        for b, r in zip(panel[ref, budget], rows, strict=True)
                    ]
                )
                paired.append(
                    {
                        "rule": rule,
                        "control": ref,
                        "budget": budget,
                        "endpoint": key,
                        **dg.comparison(diff, weights),
                    }
                )
    files = {
        k + ".tsv": ep.tsv(v)
        for k, v in (
            ("plans", steps),
            ("cases", trace),
            ("totals", summary),
            ("paired", paired),
        )
    }
    seal = {
        "study": "Post-lock exploratory simulation. Only selected terminal words are revealed to the query policy.",
        "inputs": ep.pins(
            q, ["intervene/freeze.json", "schedule/oracle/actions/held.tsv"]
        ),
        "source": ep.pins(
            ep.SOURCE,
            [
                "response_intervene_probe.py",
                "response_intervene_bits.py",
                "response_intervene_grade.py",
            ],
        ),
        "files": {k: ep.sha(v) for k, v in files.items()},
    }
    files["manifest.json"] = ep.encode(seal)
    return files


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("q", type=Path)
    cli.add_argument("--verify", action="store_true")
    args = cli.parse_args()
    root = args.q.resolve()
    out = study(root)
    ep.publish(root / "intervene/probe", out, args.verify)
    print(out["totals.tsv"].decode())
