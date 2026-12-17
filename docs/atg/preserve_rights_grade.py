"""Measure suffix response to matched broad versus thin physical openings."""

import argparse
from itertools import batched
from pathlib import Path

import numpy as np

from preserve_rights_continue import (
    STAGES,
    ledger,
    ordered,
    read_rows,
    require,
    table,
    verify_pins,
)
from response_schedule import save


def intervals(values):
    z = np.array(values, dtype=np.int64)
    if not z.size:
        return None
    samples = (
        np.random.default_rng(7719322)
        .choice(z, size=(5000, len(z)), replace=True)
        .sum(axis=1)
    )
    lo, hi = np.percentile(samples, [2.5, 97.5])
    return {
        "n": len(z),
        "difference": int(z.sum()),
        "negative": int((z < 0).sum()),
        "positive": int((z > 0).sum()),
        "ties": int((z == 0).sum()),
        "low": float(lo),
        "high": float(hi),
    }


def path_data(record, rounds):
    folder = Path(record["folder"]) / "run"
    entries = [q for i in range(rounds) for q in ledger(folder / f"search-{i:06d}")]
    visits = [
        r for r in entries if r["event"] == "enrichment-offer" and r.get("settled")
    ]
    generated = [int(r["TOTAL"]) for r in visits]
    settled = [int(r["settled_TOTAL"]) for r in visits]
    responses = sum(
        min(int(r["start_TOTAL"]), int(r["TOTAL"])) - int(r["settled_TOTAL"])
        for r in visits
    )
    return generated, settled, responses


def grade(archive, horizon, check):
    root = archive / "rights"
    verify_pins(root / f"dispatch-{horizon}.json")
    _, _, file, rounds = STAGES[horizon]
    group = read_rows(root / file)
    results = []
    for a, b in batched(group, 2, strict=True):
        case = a["case"]
        require(
            a["arm"] == "thin"
            and b["arm"] == "broad"
            and case == b["case"]
            and a["debt"] == b["debt"],
            "pair",
        )
        u, v, w = path_data(a, rounds)
        x, y, z = path_data(b, rounds)
        if horizon == 2:
            require(
                ordered(Path(a["folder"]) / "run/grammar-000000/witness.pb")
                == ordered(Path(b["folder"]) / "run/grammar-000000/witness.pb"),
                "changed input",
            )
        t, h = int(a[f"job{horizon}"]), int(b[f"job{horizon}"])
        lower = all(s["retained"] for s in [a, b])
        results.append(
            {
                "case": case,
                "debt": a["debt"],
                "same_bytes": a["same_bytes"],
                "new_paths": int(b["paths"]) - int(a["paths"]),
                "thin": t,
                "broad": h,
                "delta": h - t,
                "start_delta": int(b["start"]) - int(a["start"]),
                "same_offers": int(u == x),
                "same_settled": int(v == y),
                "surplus": z - w,
                "same_final_bytes": int(a["sha256"] == b["sha256"]),
                "thin_offers": str(u),
                "broad_offers": str(x),
                "thin_settled": str(v),
                "broad_settled": str(y),
                "lower": int(b["retained"]) - int(a["retained"]) if lower else "",
                "work": int(b["work"]) - int(a["work"]),
                "full_work": int(b["cumulative"]) - int(a["cumulative"]),
                "producer": int(b["producer"]) - int(a["producer"]),
                "verify": int(b["verify"]) - int(a["verify"]),
            }
        )
    dest = root / f"effects-{horizon}.tsv"
    table(dest, results, check=check or dest.exists())
    cuts = {
        "all": results,
        "byte_identical": [r for r in results if int(r["same_bytes"])],
        "zero": [r for r in results if int(r["debt"]) == 0],
        "positive": [r for r in results if int(r["debt"]) > 0],
    }
    summary = {
        g: {
            metric: intervals([int(r[metric]) for r in rows if r[metric] != ""])
            for metric in [
                "delta",
                "surplus",
                "lower",
                "work",
                "full_work",
                "producer",
                "verify",
            ]
        }
        for g, rows in cuts.items()
    }
    for arm in ["thin", "broad"]:
        data = [r for r in group if r["arm"] == arm]
        summary[arm] = {
            k: sum(float(r[k] or 0) for r in data)
            for k in [
                f"job{horizon}",
                "work",
                "cumulative",
                "retained",
                "paid_cpu",
                "replay_cpu",
                "producer",
                "verify",
            ]
        }
    save(root / f"effects-{horizon}.json", summary, check)
    print(summary["all"], summary["thin"], summary["broad"], flush=True)


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("archive", type=Path)
    cli.add_argument("--horizon", type=int, choices=(2, 4, 8), default=2)
    cli.add_argument("--check", action="store_true")
    args = cli.parse_args()
    grade(args.archive.resolve(), args.horizon, args.check)
