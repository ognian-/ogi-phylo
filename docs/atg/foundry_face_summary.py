"""Audit saved states and compare complete versus restricted face pricing."""

import argparse
import csv
import json
from pathlib import Path

import numpy as np
from foundry_face import EPS, Game, digest, require
from foundry_face_grade import COUNTS, POLICIES


def audit_fit(game, active, val, x, mass):
    require(
        min(x) >= -1e-6
        and min(mass) >= -1e-6
        and min((game.bank.rows @ x - game.b)[active]) >= -1e-6,
        "invalid covering point",
    )
    require(
        max(game.bank.rows.T @ mass - (np.arange(game.bank.columns) < game.bank.sites))
        <= 1e-6,
        "invalid packing",
    )
    require(
        abs(mass @ game.b + game.bank.base - val) < 1e-6
        and abs(sum(x[: game.bank.sites]) + game.bank.base - val) < 1e-6,
        "duality gap",
    )
    require(np.isin(np.flatnonzero(mass), active).all(), "inactive payment")


def profile(out, case, n):
    folder = out / case
    game = Game(folder / "bank.txt")
    trajectory = json.loads((folder / "trajectory.json").read_text())
    require(trajectory["sha"] == digest(folder / "bank.txt"), "catalog")
    frames = [dict(np.load(folder / f"frame-{i:03}.npz")) for i in range(n)]
    records = trajectory["frames"][:n]
    require(len(records) == n, "incomplete trajectory")
    active = np.load(folder / "initial.npy")
    hidden = future = eligible = paid = terminal = 0
    for i, (f, r) in enumerate(zip(frames, records, strict=True)):
        s = f["bundle"]
        require(
            np.array_equal(f["active"], active)
            and all(f[k] == r[k] for k in ("before", "after", "margin")),
            "trajectory mismatch",
        )
        if i:
            require(
                f["before"] == frames[i - 1]["after"]
                and np.array_equal(f["mass"], frames[i - 1]["payment"]),
                "refit",
            )
        audit_fit(game, active, f["before"], f["x"], f["mass"])
        require(
            np.intersect1d(active, s).size == 0
            and len(s) == r["support"]
            and abs(f["weights"].sum() - 1) < 1e-6,
            "support mismatch",
        )
        require(
            abs(f["payment"] @ game.b + game.bank.base - f["after"]) < 1e-6,
            "payment total",
        )
        require(
            max(
                game.bank.rows.T @ f["payment"]
                - (np.arange(game.bank.columns) < game.bank.sites)
            )
            <= 1e-6,
            "payment load",
        )
        deficit = (game.b - game.bank.rows @ f["x"]) / game.scale
        adv = game.bank.rows @ f["adverse"] - game.b
        require(
            min(adv[active]) >= -1e-6
            and min(adv + game.scale * f["margin"]) >= -1e-6
            and min(f["adverse"]) >= -1e-6
            and sum(f["adverse"][: game.bank.sites]) + game.bank.base
            <= f["before"] + 2e-6,
            "adversary",
        )
        hidden += int(sum(deficit[s] <= EPS))
        paid += int(sum(f["payment"][s] > 1e-9))
        terminal += int(sum(frames[-1]["payment"][s] > 1e-9))
        if i + 1 < n:
            future += int(
                sum(
                    np.any(
                        [other["payment"][s] > 1e-9 for other in frames[i + 1 :]],
                        axis=0,
                    )
                )
            )
            eligible += len(s)
        active = np.union1d(active, s)
        require(np.isin(np.flatnonzero(f["payment"]), active).all(), "inactive payment")

    def cpu(k):
        return sum(r[k] for r in records)

    data = {
        "case": case,
        "starting": records[0]["rows"],
        "dormant": len(game.ids) - records[0]["rows"],
        "frames": n,
        "adds": len(active) - records[0]["rows"],
        "multi": sum(r["support"] > 1 for r in records),
        "largest": max(r["support"] for r in records),
        "hidden": hidden,
        "paid": paid,
        "future": future,
        "eligible": eligible,
        "terminal": terminal,
        "start": records[0]["before"],
        "end": records[-1]["after"],
        "full": trajectory["full"],
        "setup": trajectory["initial_cpu"],
        "initial_fit": trajectory["initial_fit"],
        "full_cpu": trajectory["full_cpu"],
        "oracle_cpu": cpu("face_cpu") + cpu("refit_cpu"),
        "refit_cpu": cpu("refit_cpu"),
    }
    data["recovery"] = (data["end"] - data["start"]) / (data["full"] - data["start"])
    return data, records


def statistics(case, policy, rows):
    n = len(rows)

    def count(k):
        return sum(len(r[k]) for r in rows)

    def total(k):
        return sum(r[k] for r in rows)

    return {
        "case": case,
        "policy": policy,
        "frames": n,
        "strict": sum(r["margin"] > EPS for r in rows),
        "gainful": sum(r["gain"] > EPS for r in rows),
        "oracle_hits": total("hit"),
        "oracle_size": total("oracle_size"),
        "mass": total("hit_mass") / n,
        "margin_ratio": sum(r["margin"] / r["oracle_margin"] for r in rows) / n,
        "selected": count("support"),
        "invisible": count("invisible"),
        "paid": count("after_paid"),
        "future": count("future_paid"),
        "eligible": sum(
            len(r["support"]) for r in rows if r["frame"] + 1 < COUNTS[r["case"]]
        ),
        "terminal": count("terminal_paid"),
        "gain": total("gain"),
        "oracle_gain": total("oracle_gain"),
        "feature_cpu": total("feature_cpu"),
        "face_cpu": total("face_cpu"),
        "refit_cpu": total("refit_cpu"),
        "fallback_cpu": sum(r["oracle_cpu"] for r in rows if r["gain"] <= EPS),
        "full_cpu": total("oracle_cpu"),
    }


def table(path, rows, check):
    if not check:
        with path.open("x") as stream:
            writer = csv.DictWriter(
                stream, fieldnames=rows[0], delimiter="\t", lineterminator="\n"
            )
            writer.writeheader()
            writer.writerows(rows)
    with path.open() as stream:
        require(
            list(csv.DictReader(stream, delimiter="\t"))
            == [{k: str(v) for k, v in row.items()} for row in rows],
            "table changed",
        )


def report(out, check):
    overview, results, held = [], [], []
    for case, n in COUNTS.items():
        data, steps = profile(out, case, n)
        overview.append(data)
        grade = json.loads((out / case / "grades.json").read_text())
        require(grade["bank"] == digest(out / case / "bank.txt"), "row pin")
        for r in grade["frames"]:
            o = steps[r["frame"]]
            require(
                r["before"] == o["before"]
                and r["oracle_margin"] == o["margin"]
                and r["oracle_gain"] == o["after"] - o["before"],
                "oracle",
            )
            r["oracle_cpu"] = o["face_cpu"] + o["refit_cpu"]
        for policy in POLICIES:
            rows = [r for r in grade["frames"] if r["policy"] == policy]
            require(len(rows) == n and len({r["frame"] for r in rows}) == n, "frames")
            results.append(statistics(case, policy, rows))
            if case != "d1":
                held.extend(rows)
    for policy in POLICIES:
        results.append(
            statistics("held", policy, [r for r in held if r["policy"] == policy])
        )
    table(out / "pricing.tsv", overview, check)
    table(out / "policies.tsv", results, check)


if __name__ == "__main__":
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("out", type=Path)
    p.add_argument("--check", action="store_true")
    a = p.parse_args()
    report(a.out, a.check)
