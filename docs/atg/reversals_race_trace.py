"""Exploratory forecast error split into local and shared-chart response, with physical uptake."""

from pathlib import Path

import numpy as np
from frontier_actions import ledger, require
from futures_tail_fit import MODES
from futures_tail_paths import snapshot
from reversals_race_geometry import SEED, alignment, prefix, state_function
from reversals_race_grade import inspect, locked, run
from reversals_race_history import SIZES


def similarities(a, b, c):
    """Signed singleton and paired transitions a→b against a→c.

    The pair basis counts two mutations on one production. Recover cross products
    via the overlap of the two binary response vectors, choosing two positions.
    """
    states = (a, b, c)
    vectors = [np.asarray(list(d.values()), float) for d in states]
    v = np.concatenate(vectors)
    n = len(vectors[0])
    require(all(len(row) == n for row in states), "different tree sizes")
    sign = np.kron(np.array([[1, -1, 0], [1, 0, -1]]), np.ones((1, n)))
    dot = v @ v.T
    result = {}
    for name, k in (("sites", dot), ("pairs", dot * (dot - 1) / 2)):
        g = sign @ k @ sign.T
        norm = np.sqrt(max(0, g[0, 0]) * max(0, g[1, 1]))
        result[name] = float(g[0, 1] / norm) if norm else ""
    return result


def compare(k, q, destinations):
    """Replay the held physical NNI path, then bind it to each purchased response."""
    x = alignment(SEED, k[1], k[0] == "multi")
    _pair, projected, chart, pins, price = prefix(destinations[0]["folder"], x, [])
    require(pins == q["pins"], "changed cursor")
    obs = state_function(x)
    prior = obs(chart[-1])
    out = []
    for arm, result in enumerate(destinations):
        run = result["folder"] / "run"
        updates = [e for e in ledger(run) if e["event"] == "search"][2:]
        start = obs(projected[arm][2])
        predicted = obs(projected[arm][-1])
        tree = projected[arm][2]
        literal = price(tree)
        first = literal
        all_local = set()
        actual = tree
        ending = chart[-1]
        for update in updates:
            require(
                update["cursor"] == arm and update["cursor_before"] == literal,
                "wrong branch",
            )
            part = run / update["dir"]
            for e in ledger(part):
                if e["event"] == "cursor":
                    require(
                        e["before"] == literal and e["index"] == arm, "stale cursor"
                    )
                    actual, _, literal = snapshot(Path(e["path"]))
                    require(literal == e["after"] == price(actual), "physical ledger")
                    all_local.update(obs(actual))
            ending, _, cost = snapshot(part / "witness.pb")
            require(
                cost == price(ending) == update["total"]
                and literal == update["cursor_after"],
                "chart",
            )
        final = obs(ending)
        realized = obs(actual)
        proposal = predicted.keys() - start.keys()
        private = proposal - prior.keys()
        predicted_price = q["prices"][arm][-1]
        chart_floor = price(chart[-1])
        score = result["price"]
        pure = min(literal, chart_floor)
        require(score == price(ending) <= pure <= literal <= first, "chart dominance")
        row = {
            "group": k[0],
            "case": k[1],
            "arm": arm,
            "gap": q["gap"],
            "chart": chart_floor,
            "initial": first,
            "predicted": predicted_price,
            "projected": min(predicted_price, chart_floor),
            "local": literal,
            "final": score,
            "optimism": literal - predicted_price,
            "saved": literal - score,
            "protected": literal - pure,
            "external": pure - score,
            "births": len(proposal),
            "private": len(private),
            "offered": len(proposal & all_local),
            "local_hits": len(proposal & realized.keys()),
            "chart_hits": len(proposal & final.keys()),
            "private_hits": len(private & final.keys()),
            **similarities(start, predicted, realized),
            **{
                "chart_" + a: b
                for a, b in similarities(prior, predicted, final).items()
            },
        }
        out.append(row)
    return out


def decompose(a, b):
    observed = a["final"] - b["final"]
    projected = a["predicted"] - b["predicted"]
    local = a["local"] - b["local"]
    retained = b["protected"] - a["protected"]
    recombined = b["external"] - a["external"]
    require(observed == local + retained + recombined, "accounting drift")
    return {
        "group": a["group"],
        "case": a["case"],
        "gap": a["gap"],
        "target": observed,
        "local": local,
        "greedy": projected,
        "error": observed - projected,
        "local_error": local - projected,
        "capped": a["projected"] - b["projected"],
        "retained": retained,
        "external": recombined,
        "crossed": int(observed * local < 0),
        "flattened": int(observed == 0 and local != 0),
        "rescued": int(observed != 0 and local == 0),
    }


def attribution(diffs, states, forecasts):
    for group in SIZES:
        for scope in ("all", "close", "far"):
            sample = [
                r
                for r in diffs
                if r["group"] == group
                and (scope == "all" or (abs(r["gap"]) >= 2) == (scope == "far"))
            ]
            keys = {(group, x["case"]) for x in sample}
            physical = [r for r in states if (r["group"], r["case"]) in keys]

            def values(name, records=sample):
                return np.array([a[name] for a in records], float)

            def corr(name, records=physical):
                y = [r[name] for r in records if r[name] != ""]
                return float(np.mean(y)) if y else ""

            raw = values("error")
            cap = values("capped") - values("greedy")
            y = values("target")
            header = {
                "group": group,
                "scope": scope,
                "n": len(sample),
                **{
                    k: int(values(k).sum()) for k in ("crossed", "flattened", "rescued")
                },
                **{
                    k: int(values(k, physical).sum())
                    for k in (
                        "saved",
                        "protected",
                        "external",
                        "births",
                        "private",
                        "offered",
                        "local_hits",
                        "chart_hits",
                        "private_hits",
                    )
                },
                **{
                    k: corr(k) for k in ("sites", "pairs", "chart_sites", "chart_pairs")
                },
                "greedy_mae": float(np.abs(raw).mean()),
                "clipped_mae": float(np.abs(raw - cap).mean()),
                "local_mae": float(np.abs(values("local_error")).mean()),
                "clipped_sse_gain": float((2 * raw - cap) @ cap),
            }
            for method in sorted({m for _, m in forecasts}):
                h = np.array(
                    [forecasts[(group, p["case"]), method]["margin"] for p in sample]
                )
                delta = h - values("greedy")
                yield {
                    **header,
                    "method": method,
                    "local_fit": float(2 * delta @ values("local_error")),
                    "prior_fit": float(2 * delta @ values("retained")),
                    "external_fit": float(2 * delta @ values("external")),
                    "norm": float(delta @ delta),
                    "sse_gain": float(delta @ (2 * raw - delta)),
                    "vs_capped": float(
                        (h - values("capped")) @ (2 * y - values("capped") - h)
                    ),
                }


def trace(root):
    votes, design, _ = locked(root)
    trials = inspect(root / "panel", design)
    records = []
    diffs = []
    for k, q in design.items():
        local = compare(k, q, [trials[k, m] for m in MODES])
        records.extend(local)
        diffs.append(decompose(*local))
    return {
        "trace": records,
        "shifts": diffs,
        "attribution": attribution(diffs, records, votes),
    }


if __name__ == "__main__":
    run(trace)
