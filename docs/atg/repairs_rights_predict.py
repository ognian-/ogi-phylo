"""Frozen historical action-response model for two turns after the shared probe."""

from pathlib import Path

import numpy as np

from alternatives_rights import read_rows, verify_pins
from frontier_actions import ledger
from memory_shared import scores
from repairs_rights import configuration, prior, require, seal, table

SEQUENCES = {
    "0100": "plan_0100",
    "0101": "alternate",
    "0110": "plan_0110",
    "0111": "plan_0111",
}
MODES = ("direct", "spectral", "residual", "shuffle")


def phases(folder):
    run = Path(folder) / "run"
    logs = ledger(run)
    charts = {r["snapshot"]: r for r in logs if r["event"] == "commit"}
    slices = [r for r in logs if r["event"] == "search"]
    start = next(
        r for k, r in reversed(list(charts.items())) if k.startswith("grammar-")
    )
    return run, charts, slices, start


def features(folder):
    run, charts, slices, start = phases(folder)
    require([v["cursor"] for v in slices[:2]] == [0, 1], "wrong probe")
    current = start
    signals = []
    for r in slices[:2]:
        nested = ledger(run / r["dir"])
        nxt = charts[r["dir"]]
        paid = [q for q in nested if q["event"] == "enrichment-job"]
        steps = [q for q in nested if q["event"] == "cursor"]
        offers = [q for q in nested if q["event"] == "enrichment-offer"]
        require(len(steps) == len(paid) == 2, "incomplete probe")
        before = r["cursor_before"]
        after = r["cursor_after"]
        signals.append(
            [
                before - start["total"],
                after - start["total"],
                before - after,
                current["total"] - nxt["total"],
                steps[0]["before"] - steps[0]["after"],
                steps[1]["before"] - steps[1]["after"],
                sum(j["work"] for j in paid) / 1e6,
                sum(j.get("repair_strict", 0) for j in paid),
                sum(j.get("eligible", 0) for j in paid),
                sum(j.get("repair_quotes", 0) for j in paid),
                sum(j["admitted"] for j in offers),
                sum(j.get("recombined_strict", False) for j in offers),
                *(
                    nxt[k] - current[k]
                    for k in (
                        "edges",
                        "nodes",
                        "combinations",
                        "states",
                        "membership_work",
                        "chart_work",
                    )
                ),
            ]
        )
        current = nxt
    a, b = np.array(signals, float)
    for code in SEQUENCES:
        i, j = map(int, code[2:])
        first, other = (a, b) if i == 0 else (b, a)
        repeat = i == j
        gap = other[1] - first[1]
        trajectory = [other[0] - first[0], other[0] - first[1], gap]
        x = np.r_[
            first,
            other,
            (first - other) * repeat,
            [
                i,
                j,
                repeat,
                gap,
                max(0, gap),
                current["total"],
                current["edges"],
                current["states"],
            ],
        ]
        yield code, x, trajectory


def historical(archive):
    base = prior(archive) / "rights"
    source = read_rows(base / "native.tsv") + read_rows(base / "extra/native.tsv")
    runs = {(r["group"], r["case"], r["method"]): r["folder"] for r in source}
    for g, c in sorted({k[:2] for k in runs}):
        rows = []
        for code, x, t in features(runs[g, c, "alternate"]):
            _, charts, slices, _ = phases(runs[g, c, SEQUENCES[code]])
            require(
                "".join(str(s["cursor"]) for s in slices) == code, "historical order"
            )
            steps = [charts[s["dir"]] for s in slices]
            first = steps[1]
            y = [first["total"] - steps[i]["total"] for i in [2, 3]] + [
                (steps[i]["producer_work"] - first["producer_work"]) / 1e6
                for i in [2, 3]
            ]
            rows.append((x, t, y))
        # Remove founder level effects from labels. All four responses concern the same prefix.
        center = np.mean([v for _, _, v in rows], axis=0)
        for x, t, y in rows:
            yield g + "." + c, x, t, np.asarray(y) - center


def freeze(archive, check):
    root = archive / "rights"
    files = [
        root / "plan.json",
        root / "entry/paid.json",
        prior(archive) / "rights/schedules/audit.json",
    ]
    for path in files[1:]:
        verify_pins(path)
    script = Path(__file__).resolve()
    files.extend(
        [
            script,
            script.with_name("memory_shared.py"),
            script.with_name("repairs_rights_run.py"),
        ]
    )
    groups, x, t, y = zip(*historical(archive), strict=True)
    require(len(groups) == 92, "prior count")
    training = [
        {"owner": g, "x": list(v), "history": z, "response": list(q)}
        for g, v, z, q in zip(groups, x, t, y, strict=True)
    ]
    p = root / "training.tsv"
    table(p, training, check=check or p.exists())
    seal(root / "model.json", [*files, p], check)


def predict(archive, check):
    root = archive / "rights"
    for name in ("model", "probe"):
        verify_pins(root / (name + ".json"))
    groups, x, t, y = zip(*historical(archive), strict=True)
    records = []
    predictors = []
    signals = []
    for r in read_rows(root / "probe.tsv"):
        for code, row, hist in features(r["folder"]):
            records.append({"group": r["group"], "case": r["case"], "plan": code})
            predictors.append(row)
            signals.append(hist)
    for mode in MODES:
        yhat = scores(x, y, predictors, mode=mode, groups=groups, history=(t, signals))
        for r, v in zip(records, yhat, strict=True):
            for name, value in zip(
                ("gain3", "gain4", "cost3", "cost4"), v, strict=True
            ):
                r[mode + "_" + name] = f"{value:.8f}"
    decisions = []
    for offset in range(0, len(records), 4):
        rows = records[offset : offset + 4]
        key = {k: rows[0][k] for k in ("group", "case")}
        for mode in MODES:
            rank = lambda r, m=mode: (
                -float(r[m + "_gain4"]),
                float(r[m + "_cost4"]),
                r["plan"],
            )
            winner = min(rows, key=rank)
            key[mode] = winner["plan"]
        decisions.append(key)
    files = [root / "model.json", root / "probe.json"]
    for name, rows in [("predictions", records), ("decisions", decisions)]:
        path = root / (name + ".tsv")
        table(path, rows, check=check or path.exists())
        files.append(path)
    seal(root / "forecast.json", files, check)


if __name__ == "__main__":
    cli = configuration()
    cli.add_argument("--predict", action="store_true")
    args = cli.parse_args()
    (predict if args.predict else freeze)(args.archive.resolve(), args.check)
