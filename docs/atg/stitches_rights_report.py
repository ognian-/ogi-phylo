"""Founder-paired reports and guarded contrasts for the opening study."""

from pathlib import Path

import numpy as np
from alternatives_rights import read_rows, verify_pins
from construct_panel_donors import seal
from frontier_actions import require
from stitches_rights import SEED, configuration, save
from stitches_rights_run import MAIN, NATIVE

STAGES = ("opening", "admission", "job2", "job4", "job6", "job8")
COST = ("fees", "scanner", "producer", "proof_work", "verify", "other", "total")
META = ("floor", "retained", "final_floor", "jobs")


def bucket(gain):
    require(gain >= 0, "negative admission gain")
    return "0" if not gain else "1-4" if gain <= 4 else "5-9" if gain <= 9 else "10+"


def compare(a, b):
    # Positive differences favor a, including saved work and higher proofs.
    x = b["admission"] - a["admission"]
    y = b["job8"] - a["job8"]
    return {
        "opening_advantage": x,
        **{f"saved{i}": b[f"job{i}"] - a[f"job{i}"] for i in [2, 4, 6, 8]},
        "lower_gain": a["floor"] - b["floor"],
        "floor_wins": int(a["floor"] > b["floor"]),
        "floor_losses": int(a["floor"] < b["floor"]),
        "saved_work": b["total"] - a["total"],
        "wins": int(y > 0),
        "losses": int(y < 0),
        "ties": int(y == 0),
        "won_open": int(x > 0),
        "lost_open": int(x < 0),
        "kept": int(x > 0 and y > 0),
        "vanished": int(x > 0 and y == 0),
        "reversed": int(x > 0 and y < 0),
        "comeback": int(x < 0 and y > 0),
    }


def compress(rows, keys):
    return {k: sum(r[k] for r in rows) for k in keys}


def summarize(data, group, modes):
    rng = np.random.default_rng(SEED)
    ids = sorted(data)
    index = rng.integers(len(ids), size=(5000, len(ids)))
    pairs, groups, totals, selectors = [], [], [], []
    for case in ids:
        r = data[case]
        a, b = r["tbr"], r["label"]
        chosen = r["pick"]["chosen"]
        require(
            r["pick"]["admission"] == min(a["admission"], b["admission"]),
            "pick changed price",
        )
        best = min(a["job8"], b["job8"])
        selectors.append(
            {
                "group": group,
                "case": case,
                "chosen": chosen,
                "paid_delta": r["pick"]["job8"] - r[chosen]["job8"],
                "regret": r[chosen]["job8"] - best,
                "merged_bonus": min(a["admission"], b["admission"])
                - r["both"]["admission"],
                "race_order": r["race"]["order"],
                **{f"gain_{m}": best - r[m]["job8"] for m in modes},
            }
        )
    for m in modes:
        rows = [data[i][m] for i in ids]
        totals.append(
            {
                "group": group,
                "mode": m,
                "n": len(rows),
                **compress(rows, STAGES + META + COST),
                "coverage": sum(r["floor"] > 0 for r in rows),
                "fresh": sum(r["final_floor"] > 0 for r in rows),
                "complete": sum(r["jobs"] == 8 for r in rows),
                "max_work": max(r["total"] for r in rows),
                "solver_s": round(sum(float(r["cpu"]) for r in rows), 4),
                "replay_s": round(sum(float(r["replay"]) for r in rows), 4),
            }
        )
        for other in modes:
            if other == m:
                continue
            comparisons = [compare(data[i][m], data[i][other]) for i in ids]
            interval = {}
            for metric in ("saved8", "lower_gain"):
                values = np.asarray([c[metric] for c in comparisons])
                low, high = np.percentile(values[index].sum(axis=1), [2.5, 97.5])
                interval[metric + "_lo"] = round(float(low), 3)
                interval[metric + "_hi"] = round(float(high), 3)
            pairs.append(
                {
                    "group": group,
                    "mode": m,
                    "other": other,
                    "n": len(ids),
                    **compress(comparisons, comparisons[0]),
                    **interval,
                }
            )
            if other == "ordinary":
                for tag in ("0", "1-4", "5-9", "10+"):
                    members = [
                        z for z in comparisons if bucket(z["opening_advantage"]) == tag
                    ]
                    groups.append(
                        {
                            "group": group,
                            "mode": m,
                            "gain": tag,
                            "n": len(members),
                            **compress(members, comparisons[0]),
                        }
                    )
    return {"pairs": pairs, "bands": groups, "totals": totals, "selector": selectors}


def run(archive, suite, check):
    strict = suite == "tight"
    root = archive / "rights"
    base = root / ("tight/rights/grade" if strict else "grade")
    lock = base / (suite + ".json")
    verify_pins(lock)
    modes = MAIN if strict else MAIN + NATIVE
    data = {}
    for r in read_rows(base / (suite + "-trials.tsv")):
        row = {**r, **{k: int(r[k]) for k in STAGES + META + COST}}
        data.setdefault(r["group"], {}).setdefault(r["case"], {})[r["mode"]] = row
    require(
        {g: len(d) for g, d in data.items()}
        == ({"base": 16} if strict else {"base": 64, "multi": 16}),
        "coverage",
    )
    summaries = [summarize(d, g, modes) for g, d in data.items()]
    files = [Path(__file__).resolve(), lock]
    for k in summaries[0]:
        dest = base / (suite + "-" + k + ".tsv")
        save(dest, [r for s in summaries for r in s[k]], check)
        files.append(dest)
    seal(base / (suite + "-report.json"), files, check)


if __name__ == "__main__":
    cli = configuration()
    cli.add_argument("suite", choices=["all", "tight"])
    args = cli.parse_args()
    run(args.archive.resolve(), args.suite, args.check)
