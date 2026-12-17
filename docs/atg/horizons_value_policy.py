"""The fixed choice and stopping rules. Inputs are pre-proof observations only."""

from pathlib import Path

import numpy as np
from alternatives_rights import read_rows
from frontier_actions import require
from futures_hold_grade import packed, path, snapshot
from futures_tail_grade import decision, quotes
from horizons_panel_start import inputs
from horizons_value_fit import GRID, OLD, SCALE, STOP, decode, quote

METHODS = (
    "native",
    "kernel",
    "direct",
    "flat",
    "reversed",
    "probability",
    "magnitude",
    "price",
    "local",
    "greedy4",
    "forecast",
    "rate",
)
BUDGET = (8, 16, 24, 40)


def geometry(x):
    """Compare local distances to chart, zero ties, age, progress and repair counts."""
    z = np.asarray(x, float).reshape((-1, 27))
    pair = np.log1p(np.maximum(z[:, 3:7], 0))
    gains = np.log1p(np.maximum(z[:, [7, 12, 17, 22]], 0))
    return np.column_stack(
        (
            z[:, 1] * 0.5,
            z[:, 2] / 100.0,
            1.5 * pair,
            (z[:, 3:5] == 0).astype(float),
            gains,
            0.2 * np.log1p(np.abs(z[:, 7:])),
        )
    )


class Model:
    def __init__(self, root):
        q = root / "value"
        self.native = decode((q / "native.txt").read_text())
        self.legacy = {
            r["name"]: r["token"]
            for r in read_rows(root.parent / OLD / "tail/models.tsv")
        }
        records = read_rows(q / "training.tsv")
        curves = read_rows(q / "curves.tsv")
        self.pool = {}
        for h in GRID:
            idx = [i for i, r in enumerate(records) if int(r["jobs"]) == h]
            x = np.array(
                [list(map(int, records[i]["features"].split(","))) for i in idx]
            )
            y = np.array(
                [
                    [int(records[i]["gain"]), *(int(curves[i][str(b)]) for b in BUDGET)]
                    for i in idx
                ],
                float,
            )
            fee = np.array([int(records[i]["used"]) for i in idx], float)
            self.pool[h] = (geometry(x), y, fee)

    def estimate(self, x, h):
        """Nadaraya-Watson conditional moments, bandwidth adapts to local density."""
        z, y, fee = self.pool[h]
        d = ((z - geometry(x)) ** 2).sum(axis=1)
        k = min(len(d) - 1, 24)
        w = np.exp(-2 * (d - d.min()) / max(0.5, np.partition(d, k)[k]))
        w /= w.sum()
        v = w @ y
        prob = w @ (y > 0)
        size = v / np.maximum(prob, 1e-10)
        values = np.rint(SCALE * np.column_stack((prob, size, v))).astype(np.int64)
        return values, int(np.rint(w @ fee))

    def measures(self, mark, h):
        require(mark.complete(), "incomplete")
        results = []
        for side in range(2):
            x = mark.inputs(side)
            native = quote(self.native, x, h)
            flat = quote(self.native, x, 4)
            inv = (*x[:7], *x[12:17], *x[7:12], *x[22:], *x[17:22])
            reverse = quote(self.native, inv, h)
            kernel, fee = self.estimate(x, h)
            _, y, _ = self.pool[h]
            rate = int(kernel[0, 2]) - fee // 10
            pooled = np.rint(
                SCALE
                * np.array(
                    [(y[:, 0] > 0).mean(), y[y[:, 0] > 0, 0].mean(), y[:, 0].mean()]
                )
            ).astype(int)
            results.append(
                {
                    "native": native,
                    "flat": flat,
                    "reversed": reverse,
                    "kernel": kernel[0],
                    "pooled": pooled,
                    "curve": kernel[1:],
                    "fee": fee,
                    "rate": rate,
                }
            )
        return results

    def greedy(self, mark, k):
        score = packed(inputs(k[1], k[0] == "multi"))
        values = []
        for prev, file in zip(mark.prices, mark.paths, strict=True):
            tree, _, literal = snapshot(Path(file))
            prices = path(tree, score)
            require(literal == prices[0] == prev, "cursor price")
            values.append(prices[-1])
        return values


def choose(prices, values):
    return min((0, 1), key=lambda j: (-values[j], prices[j], j))


def native(mark, h, measures):
    if not mark.complete():
        heads = [(0, 0, 0)] * 2
    else:
        heads = [d["native"] for d in measures]
    values = [a[2] for a in heads]
    return dict(
        jobs=h,
        horizon=h,
        total=mark.total,
        **{f"age{i}": mark.order[::-1].index(str(i)) for i in (0, 1)},
        complete=int(mark.complete()),
        **{
            key + str(j): v
            for j in (0, 1)
            for key, v in zip(("probability", "size", "return"), heads[j], strict=True)
        },
        cursor=choose(mark.prices, values),
        stop=int(mark.complete() and max(values) <= STOP),
    )


def evaluate(model, mark, h, identity):
    """All active choices observe only the latest two paid jobs on each side."""
    samples = list(zip(mark.prices, mark.probes, strict=True))
    price = choose(mark.prices, (0, 0))
    if not mark.complete():
        return native(mark, h, []), {m: price for m in METHODS} | {"rate_stop": 0}, []
    data = model.measures(mark, h)
    local = quotes(samples, model.legacy, identity)
    greedy = model.greedy(mark, identity)
    votes = {m: decision(samples, local[m]) for m in ("price", "local", "forecast")}
    votes["greedy4"] = choose(mark.prices, [-n for n in greedy])
    for m in ("native", "kernel", "flat", "reversed"):
        votes[m] = choose(mark.prices, [a[m][2] for a in data])
    votes["direct"] = choose(
        mark.prices,
        [
            max(
                0, sum(job[0] for job in mark.probes[j]) - (mark.prices[j] - mark.total)
            )
            for j in range(2)
        ],
    )
    votes["probability"] = choose(mark.prices, [a["native"][0] for a in data])
    votes["magnitude"] = choose(mark.prices, [a["native"][1] for a in data])
    votes["rate"] = choose(mark.prices, [a["rate"] for a in data])
    votes["rate_stop"] = int(max(a["rate"] for a in data) <= 0)
    return native(mark, h, data), votes, data


def select(decisions, period):
    """Route names include the already charged probe and any review."""
    initial = decisions["01"]
    policies = {"tbr": "tbr24" if period == 1 else "tbr32", "stop_probe": "01"}
    for m in METHODS:
        a = initial[m]
        touched = "01" + str(a) * period
        second = decisions.get(touched)
        b = second[m] if second else a
        policies[m + "_fixed"] = touched + str(a) * period
        policies[m + "_review"] = touched + str(b) * period
        if m in ("native", "price"):
            policies[m + "_switch"] = touched + str(1 - a) * period
            policies[m + "_short"] = touched
        if m in ("native", "rate"):
            policies[m + "_stop"] = (
                "01"
                if initial[m + "_stop"]
                else touched
                if second and second[m + "_stop"]
                else policies[m + "_review"]
            )
    return policies
