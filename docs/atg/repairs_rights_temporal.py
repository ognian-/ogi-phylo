"""Credit states remaining reachable through the next two turns."""

from itertools import combinations
from pathlib import Path

import numpy as np

from alternatives_rights import native, read_rows, verify_pins
from cursors_rights_relax import collapse
from frontier_actions import digest, ledger
from memory_temporal_physical import rights
from repairs_rights import configuration, inputs, require, seal, table
from repairs_rights_grade import index, pairs
from repairs_rights_predict import MODES, SEQUENCES, phases


def detail(r):
    _, charts, slices, _ = phases(r["folder"])
    first, second, third, fourth = [charts[s["dir"]] for s in slices]
    costs = [
        (v["producer_work"] - second["producer_work"]) / 1e6 for v in (third, fourth)
    ]
    price = [0, 0]
    for s in slices:
        price[s["cursor"]] = s["cursor_after"]
    require(fourth["total"] <= min(price), "lost admitted improvement")
    return {
        "price2": first["total"],
        "price4": second["total"],
        "price6": third["total"],
        "price8": fourth["total"],
        "gain3": second["total"] - third["total"],
        "gain4": second["total"] - fourth["total"],
        "cost3": costs[0],
        "cost4": costs[1],
        "local_new": price[0],
        "local_old": price[1],
        "mixed": min(price) - fourth["total"],
    }


def travel(r, lane):
    run = Path(r["folder"]) / "run"
    return [
        (e["after"], digest(Path(e["path"])))
        for i in range(4)
        for e in ledger(run / f"search-{i:06d}")
        if e["event"] == "cursor" and e["index"] == lane
    ]


def displacement(runs):
    out = {}
    for lane, paired, solo, label in [
        (0, "0100", "pin_new", "a"),
        (1, "0111", "keep", "b"),
    ]:
        full = travel(runs[paired], lane)
        other = travel(runs[solo], 0)
        require(len(full) == 6 and len(other) == 8, "trajectory length")
        out[label + "_equal"] = int(full == other[:6])
        out[label + "_local"] = other[5][0] - full[5][0]
        out[label + "_same_jobs"] = int(runs[solo]["job6"]) - int(runs[paired]["job8"])
        out[label + "_paid"] = int(runs[solo]["job8"]) - int(runs[paired]["job8"])
    return out


def access(group, case, runs):
    tips = {
        v: 1 << i
        for i, v in enumerate(sorted(inputs(case, group == "multi")["leaves"]))
    }

    def graph(r, i):
        return rights(native(Path(r["folder"]) / f"run/search-{i:06d}/source.pb"), tips)

    prefix = graph(runs["race"], 0)
    old = graph(runs["race"], 1)
    only = graph(runs["pin_new"], 3)
    require(prefix <= old and prefix <= only, "different first turn")
    return {
        "added": len(old - prefix),
        "exclusive": len(old - only),
        "distinct": len(collapse(old) - collapse(only)),
    }


def decompose(values, selected):
    final = values[selected]["price8"]
    best = min(v["price8"] for v in values.values())
    lead = min(v["price8"] for k, v in values.items() if k[2] == selected[2])
    return {
        "score": final,
        "regret": final - best,
        "third": lead - best,
        "fourth": final - lead,
    }


def margin(values, k):
    return min(v[k] for code, v in values.items() if code[2] == "1") - min(
        v[k] for code, v in values.items() if code[2] == "0"
    )


def predictions(found, modes):
    for (g,), obs in pairs(found, "group"):
        for feature in ["gain3", "gain4", "cost3", "cost4"]:
            truth = np.array([r[feature] for r in obs], float).reshape(-1, 4)
            truth -= truth.mean(axis=1, keepdims=True)
            a, b = np.array(list(combinations(range(4), 2))).T
            ranks = np.sign(truth[:, a] - truth[:, b])
            for mode in modes:
                pred = np.array([float(r[mode + "_" + feature]) for r in obs]).reshape(
                    -1, 4
                )
                pred -= pred.mean(axis=1, keepdims=True)
                agreement = ranks * np.sign(pred[:, a] - pred[:, b])
                count = np.count_nonzero(ranks)
                yield {
                    "group": g,
                    "target": feature,
                    "mode": mode,
                    "pairs": count,
                    "accuracy": float(
                        (
                            np.sum(agreement > 0)
                            + 0.5 * np.sum((ranks != 0) & (agreement == 0))
                        )
                        / count
                    )
                    if count
                    else "",
                    "mae": float(np.abs(truth - pred).mean()),
                    "zero_mae": float(np.abs(truth).mean()),
                }


def run(archive, check):
    root = archive / "rights"
    base = root / "temporal"
    base.mkdir(exist_ok=True)
    files = [root / "forecast.json", root / "remaining.json", root / "grade/audit.json"]
    for p in files:
        verify_pins(p)
    forecasts = {
        (r["group"], r["case"], r["plan"]): r
        for r in read_rows(root / "predictions.tsv")
    }
    decisions = index(root, "decisions")
    paths = []
    summaries = []
    regrets = []
    for (g, c), rows in pairs(read_rows(root / "remaining.tsv"), "group", "case"):
        runs = {r["mode"]: r for r in rows}
        values = {m: detail(runs[m]) for m in SEQUENCES}
        for m, v in values.items():
            paths.append({**forecasts[g, c, m], **v})
        selected = {
            "race": runs["race"]["order"],
            **{m: decisions[g, c][m] for m in MODES},
            **{m: m for m in SEQUENCES},
        }
        for m, code in selected.items():
            regrets.append(
                {
                    "group": g,
                    "case": c,
                    "mode": m,
                    "plan": code,
                    **decompose(values, code),
                }
            )
        _, _, slices, _ = phases(runs["race"]["folder"])
        now = slices[1]["cursor_after"] - slices[0]["cursor_after"]
        after = margin(values, "price6")
        future = margin(values, "price8")
        summaries.append(
            {
                "group": g,
                "case": c,
                "local": now,
                "lead6": after,
                "lead8": future,
                "reversal": int(now * future < 0),
                "tie6": int(not after and bool(future)),
                "new_first": int(future > 0),
                "old_first": int(future < 0),
                "preservation": decompose(values, "0100")["regret"],
                "race_gain": int(runs["pin_new"]["price"]) - int(runs["race"]["price"]),
                **access(g, c, runs),
                **displacement(runs),
            }
        )
    rows = []
    for (g, m), items in pairs(regrets, "group", "mode"):
        rows.append(
            {
                "group": g,
                "method": m,
                "n": len(items),
                "miss": sum(r["regret"] > 0 for r in items),
                "old_next": sum(r["plan"][2] == "1" for r in items),
                **{
                    f: sum(r[f] for r in items)
                    for f in ["score", "regret", "third", "fourth"]
                },
            }
        )
    for name, val in [
        ("detail", paths),
        ("credit", summaries),
        ("regret", regrets),
        ("totals", rows),
        ("metrics", list(predictions(paths, MODES))),
    ]:
        path = base / (name + ".tsv")
        table(path, val, check=check or path.exists())
        files.append(path)
    seal(base / "audit.json", [Path(__file__).resolve(), *files], check)


if __name__ == "__main__":
    cli = configuration()
    args = cli.parse_args()
    run(args.archive.resolve(), args.check)
