"""Founder-paired upper and lower differences including paid stopping rules."""

from pathlib import Path
from unittest.mock import patch

import numpy as np

import reversals_panel_grade as fixed
from alternatives_rights import read_rows, verify_pins
from construct_panel_donors import seal
from frontier_actions import digest, require
from horizons_panel_live import orders
from horizons_panel_start import SEED, parser
from reversals_panel_grade import VALUES, endpoint, frontier, interval, key
from stitches_rights import save


def decisions(labels, left, right):
    side = int(left > right)
    return {
        "probe": labels[0],
        "review": labels[1 + side],
        "price": labels[3 + side],
        "price_turn": labels[5 + side],
        "tbr": labels[-1],
        labels[1]: labels[1],
        labels[2]: labels[2],
    }


def savings(ours, other):
    used = min(ours[-1][0], other[-1][0])
    _, base, start = other[-1]
    _, result, end = ours[-1]
    return {
        "saved": base - result,
        "proof": end - start,
        "work": other[-1][0] - ours[-1][0],
        "matched": endpoint(other, used)[1] - endpoint(ours, used)[1],
        "matched_lb": endpoint(ours, used)[2] - endpoint(other, used)[2],
        "reversed": int((base - result) * (end - start) < 0),
    }


def add_stops(root, labels, out):
    inputs = {key(r): r for r in read_rows(root / "schedule.tsv")}
    accounts = {key(r): r for r in read_rows(root / "accounts.tsv")}
    paid = {key(r): r for r in read_rows(root / "live-all.tsv")}
    pairs = {}
    for r in read_rows(root / "marks.tsv"):
        if r["policy"] == "01" and r["round"] == "2":
            pairs[r["group"], r["case"]] = int(r["left"]), int(r["right"])
    require(len(pairs) == 80, "missing probes")
    details = []
    for group in ("base", "multi"):
        cases = sorted(c for g, c in pairs if g == group)
        draws = np.random.default_rng(SEED).integers(0, len(cases), (5000, len(cases)))
        logs = {}
        batch = {}
        for c in cases:
            left, right = pairs[group, c]
            for method, p in decisions(labels, left, right).items():
                label = (group, c, p)
                r = accounts[label]
                logs[c, method] = frontier(inputs[label], paid[label], r)
                if method in ("price", "price_turn", "tbr"):
                    continue
                batch.setdefault(method, []).append(r)
                out["choices"].append(
                    {
                        "group": group,
                        "case": c,
                        "method": method,
                        "policy": p,
                        "left": left,
                        "right": right,
                        "chart": accounts[group, c, "01"]["score"],
                        **{
                            k: r[k]
                            for k in (
                                "score",
                                "floor",
                                "jobs",
                                "total",
                                "witness",
                                "proof",
                            )
                        },
                    }
                )
        for method, rows in batch.items():
            total = {
                k: sum((float if k.endswith("_cpu") else int)(r[k]) for r in rows)
                for k in VALUES
            }
            out["totals"].append(
                {
                    "group": group,
                    "policy": method,
                    "count": len(rows),
                    **total,
                    "max": max(int(r["total"]) for r in rows),
                    "owners": sum(bool(r["proof"]) for r in rows),
                }
            )
        for a, b in [
            ("review", "probe"),
            ("price", "probe"),
            ("price", "review"),
            ("price_turn", "review"),
            ("review", "tbr"),
            ("probe", "tbr"),
        ]:
            delta = []
            for c in cases:
                r = savings(logs[c, a], logs[c, b])
                delta.append(r)
                details.append(
                    {"group": group, "case": c, "treatment": a, "control": b, **r}
                )
            proof = interval([r["proof"] for r in delta], draws)
            out["comparisons"].append(
                {
                    "group": group,
                    "a": a,
                    "b": labels[-1] if b == "tbr" else b,
                    **interval([r["saved"] for r in delta], draws),
                    **{"lb_" + k: v for k, v in proof.items()},
                    "work_saved": sum(r["work"] for r in delta),
                    "matched_saved": sum(r["matched"] for r in delta),
                    "matched_lower": sum(r["matched_lb"] for r in delta),
                }
            )
    out["effects"] = details


def run(h, long, check):
    root = h / "long" if long else h
    labels = orders(long)
    files = [root / (f + ".json") for f in ("paid", "launch", "audit")]
    for f in files:
        verify_pins(f)
    with patch.object(fixed, "SEED", SEED):
        out = fixed.grade(root, labels[3:])
    add_stops(root, labels, out)
    for name, batch in out.items():
        path = root / (name + ".tsv")
        save(path, batch, check)
        files.append(path)
    seal(
        root / "summary.json",
        [*files, Path(__file__).resolve(), Path(fixed.__file__).resolve()],
        check,
    )
    print(root, digest(root / "summary.json"))


if __name__ == "__main__":
    cli = parser()
    cli.add_argument("--long", action="store_true")
    args = cli.parse_args()
    run(args.archive.resolve(), args.long, args.check)
