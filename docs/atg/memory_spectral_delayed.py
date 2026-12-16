"""Find early rows explicitly paid later and remove the whole prefix in a cold LP."""

import argparse
from pathlib import Path

import geo_panel as ep
import numpy as np
from frontier_actions import digest, read, require
from memory_spectral import SEEDS, paths, rr
from memory_spectral_native import ARMS


def rows(m, case, arm, pins):
    root = m / "spectral"
    trace = root / case / str(SEEDS[0]) / arm
    native = root / "native" / case / arm
    bankpath = paths(m, case)[0]
    for f in (
        bankpath,
        trace / "trajectory.json",
        trace / "mass.f64",
        native / "bank.txt",
        native / "proof.txt",
        native / "verified.json",
    ):
        pins[str(f)] = digest(f)
    result = read(native / "verified.json")
    require(
        result["receipt"]["proof_sha256"] == digest(native / "proof.txt"), "wrong proof"
    )
    with bankpath.open() as handle:
        primitive = int(handle.readline().split()[-2])
    pool = {}
    for step in read(trace / "trajectory.json")["records"]:
        for row, b, _ in step["outcomes"]:
            pool[tuple(row)] = (b, step["t"])
    mass = np.fromfile(trace / "mass.f64", dtype="<f8")[-len(pool) :]
    idle = {key for key, v in zip(pool, mass, strict=True) if v <= 1e-8}
    _, weights, _, _, _ = rr.response_proof.residue.read_receipt(native / "proof.txt")
    used = set()
    for line in (native / "proof.txt").read_text().splitlines():
        if line.startswith("topology_certify_hybrid S "):
            meta = dict(v.split("=", 1) for v in line.split()[2:])
            if meta["kind"] != "w" or int(meta["n"]) <= 0:
                continue
            a, b = weights[int(meta["index"])]
            key = tuple(sorted(j - 1 for j in a))
            if key in pool and set(a.values()) == {1} and pool[key][0] == b:
                used.add(key)
    head = rr.banks.load(native / "bank.txt")
    start = primitive
    for j, key in enumerate(pool, start):
        r = head.rows.getrow(j)
        require(
            tuple(sorted(r.indices)) == key
            and np.all(r.data == 1)
            and head.rhs[j] == pool[key][0],
            "wrong prefix",
        )
    keep = np.ones(len(head.rhs), bool)
    keep[start : start + len(pool)] = False
    trimmed = rr.banks.Bank(
        head.sites, head.base, head.rows[keep], head.rhs[keep], head.labels
    )
    refit = rr.solve(trimmed)[0]
    full = rr.solve(head)[0]
    keep[start : start + len(pool)] = mass > 1e-8
    paid_only = (
        rr.solve(
            rr.banks.Bank(
                head.sites, head.base, head.rows[keep], head.rhs[keep], head.labels
            )
        )[0]
        if np.any(mass > 1e-8)
        else refit
    )
    require(full + 1e-6 >= paid_only >= refit - 1e-6, "idle removal")
    require(
        full >= refit - 1e-6
        and full >= result["outputs"]["pack_n"] / result["outputs"]["pack_d"] - 1e-6,
        "drop",
    )
    return {
        "case": case,
        "arm": arm,
        "total": len(pool),
        "idle": len(idle),
        "paid_later": len(used),
        "idle_paid": len(idle & used),
        "adaptive_paid": sum(pool[k][1] >= 2 for k in used),
        "full": full,
        "removed": refit,
        "loss": full - refit,
        "without_idle": paid_only,
        "idle_loss": full - paid_only,
    }


def main(m, check):
    pins = {str(Path(__file__)): digest(Path(__file__))}
    result = []
    for case in ("d6", "d10"):
        for arm in ARMS:
            r = rows(m, case, arm, pins)
            print(r, flush=True)
            result.append(r)
    data = ep.tsv(result)
    ep.publish(
        m / "spectral" / "lag",
        {
            "matched.tsv": data,
            "check.json": ep.encode({"inputs": pins, "table": ep.sha(data)}),
        },
        check,
    )


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("archive", type=Path)
    cli.add_argument("--check", action="store_true")
    args = cli.parse_args()
    main(args.archive.resolve(), args.check)
