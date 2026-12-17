"""Reprice the locked top-24 shortlists on the complete old optimal face."""

import argparse
import csv
import json
import time
from pathlib import Path

import numpy as np
from foundry_face import EPS, Game, digest, require

POLICIES = (
    "rule",
    "history",
    "contact",
    "direct",
    "spectral",
    "residual",
    "shuffle",
    "coherent",
)
COUNTS = {"d1": 16, "d7": 16, "d10": 16, "d3": 4, "d4": 4}


def read(game, folder, signal, case):
    n = COUNTS[case]
    path = signal / case / "frames.tsv"
    manifest = json.loads((path.parent / "freeze.json").read_text())
    require(
        manifest["case"] == case
        and manifest["quota"] == 24
        and manifest["bank"] == digest(folder / "bank.txt")
        and manifest["picks"] == digest(path)
        and all(
            manifest["frames"][str(i)]["input"] == digest(folder / f"frame-{i:03}.npz")
            for i in range(n)
        ),
        "bank or shortlist pin",
    )
    with path.open() as stream:
        table = list(csv.DictReader(stream, delimiter="\t"))
    keys = {(int(r["frame"]), r["policy"]) for r in table if r["case"] == case}
    require(
        len(table) == len(keys) == n * len(POLICIES)
        and keys == {(i, name) for i in range(n) for name in POLICIES},
        "incomplete shortlist file",
    )
    return table


def reprice(game, frame, ids):
    active = frame["active"]
    before = float(frame["before"])
    t = time.process_time()
    margin, admitted, adverse = game.face(active, before, ids)
    face_cpu = time.process_time() - t
    strict = margin > EPS
    if strict:
        t = time.process_time()
        value, _, payment = game.solve(np.union1d(active, admitted))
        refit_cpu = time.process_time() - t
        require(value > before - 1e-6, "nonmonotone gain")
    else:
        value, payment, refit_cpu = before, frame["mass"], 0.0
    sl = game.bank.rows @ adverse - game.b
    require(
        all(sl[active] >= -1e-6)
        and all(sl[ids] + game.scale[ids] * margin >= -1e-6)
        and game.bank.base + adverse[: game.bank.sites].sum() <= before + 2e-6,
        "face residual",
    )
    return {
        "margin": float(margin),
        "support": admitted.tolist(),
        "weights": game.weights.tolist(),
        "objective": float(value),
        "gain": float(value - before),
        "after_paid": admitted[payment[admitted] > 1e-9].tolist(),
        "face_cpu": face_cpu,
        "refit_cpu": refit_cpu,
    }


def grade(case, out, signal):
    folder = out / case
    t = time.process_time()
    game = Game(folder / "bank.txt")
    table = read(game, folder, signal, case)
    count = COUNTS[case]
    saved = [dict(np.load(folder / f"frame-{i:03}.npz")) for i in range(count)]
    records = []
    for i, frame in enumerate(saved):
        future = np.zeros(len(game.ids), bool)
        for f in saved[i + 1 :]:
            future |= f["payment"] > 1e-9
        terminal = saved[-1]["payment"] > 1e-9
        deficit = (game.b - game.bank.rows @ frame["x"]) / game.scale
        for row in table:
            if int(row["frame"]) != i:
                continue
            ids = game.index([int(x) for x in row["ids"].split(",")])
            require(len(ids) == 24, "quota")
            s = reprice(game, frame, ids)
            new = np.asarray(s["support"], np.int64)
            ideal = frame["bundle"]
            require(
                s["margin"] <= float(frame["margin"]) + 2e-6, "larger restricted margin"
            )
            records.append(
                dict(
                    case=case,
                    frame=i,
                    policy=row["policy"],
                    feature_cpu=float(row["cpu_seconds"]),
                    before=float(frame["before"]),
                    oracle_gain=float(frame["after"] - frame["before"]),
                    oracle_margin=float(frame["margin"]),
                    oracle_size=len(ideal),
                    hit=np.intersect1d(ids, ideal).size,
                    hit_mass=float(frame["weights"][np.isin(ideal, ids)].sum()),
                    invisible=new[deficit[new] <= EPS].tolist(),
                    future_paid=new[future[new]].tolist(),
                    terminal_paid=new[terminal[new]].tolist(),
                    **s,
                )
            )
        print(case, i, round(time.process_time() - t, 3), flush=True)
    return {
        "picks": digest(signal / case / "frames.tsv"),
        "bank": digest(folder / "bank.txt"),
        "cpu": time.process_time() - t,
        "frames": records,
    }


def comparable(value):
    return {
        k: [{j: v for j, v in r.items() if not j.endswith("_cpu")} for r in a]
        if k == "frames"
        else a
        for k, a in value.items()
        if k != "cpu"
    }


if __name__ == "__main__":
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("out", type=Path)
    p.add_argument("signal", type=Path)
    p.add_argument("cases", nargs="+")
    p.add_argument("--check", action="store_true")
    a = p.parse_args()
    for case in a.cases:
        result = grade(case, a.out, a.signal)
        path = a.out / case / "grades.json"
        if not a.check:
            with path.open("x") as stream:
                json.dump(result, stream, indent=2)
                stream.write("\n")
        require(
            comparable(json.loads(path.read_text())) == comparable(result),
            "inconsistent grade",
        )
