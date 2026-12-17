"""Look for smaller numerical supports crossing a requested ceiling and replay."""

import argparse
import json
import time
from pathlib import Path

import numpy as np
from bundles_cap import add, price, setup, solve
from bundles_cap_pool import FOUND, fingerprint, fresh
from foundry_face import Game, digest, require
from foundry_parity_round import publish
from memory_carry import stats

SAFE = 1e-5


def shrink(g, active, candidates, ordering, goal):
    rows = np.r_[active, candidates]
    h = setup(g.c)
    add(h, g.a[rows], g.b[rows])
    idx = {int(i): j for j, i in enumerate(rows)}
    kept = set(candidates.tolist())
    trace = []
    for i in ordering:
        h.changeRowBounds(idx[i], -np.inf, np.inf)
        x, m, it = solve(h)
        value = float(g.bank.base + x @ g.c)
        accepted = value > goal + SAFE
        if accepted:
            kept.remove(i)
        else:
            h.changeRowBounds(idx[i], float(g.b[i]), np.inf)
        trace.append([int(i), value, bool(accepted), it])
    selected = np.asarray(sorted(kept), np.int64)
    fit, z, m = price(g, np.union1d(active, selected), [])
    require(fit["objective"] > goal + SAFE, "deletion lost crossing")
    return (
        {"trace": trace, "selected": selected.tolist(), "objective": fit["objective"]},
        z,
        m,
    )


def run(out, archive, check):
    root = out / "fresh"
    t = time.process_time()
    s, b, _, _ = fresh(archive)
    g = Game(b)
    r = json.loads((root / "pricing.json").read_text())
    require(fingerprint(g) == r["sha"] and r["target"] == 622, "expected threshold")
    source = np.load(root / "start.npz")
    active = source["active"]
    binary = archive / FOUND / "release/latest/bin/larch3"
    game = next(p for p in r["probes"] if p["label"] == "target")
    frac = np.load(root / "target.npz")["m"] / game["lag"]
    support = np.flatnonzero(frac > 1e-10)
    require(abs(frac @ g.b + g.bank.base - game["forecast"]) < 1e-6, "rescaled dual")

    def reproduce(tag, ids, weights):
        import tempfile

        with tempfile.TemporaryDirectory() as tmp:
            s.a.work = Path(tmp) if check else root
            s.a.binary = binary
            s.q = s.a.work
            publish(s, ids, weights, s.extent, s.cuts, tag)
            if check:
                for name in ["source.pb", "proof.txt", "solution.json", "bank.txt"]:
                    require(
                        digest(s.a.work / tag / name) == digest(root / tag / name),
                        "regenerated receipt mismatch",
                    )

    reproduce("rescaled", support, frac[support])
    trials = []
    winner = None
    for p in r["probes"]:
        if p["after"] < 622 + SAFE:
            continue
        path = root / (p["label"] + ".npz")
        rows = np.array(p["new"], np.int64)
        weights = np.load(path)["mass"][rows]
        order = rows[np.argsort(weights, kind="stable")]
        q, z, m = shrink(g, active, rows, order, 622)
        q.update(start=p["label"], attempt=0)
        trials.append(q)
        score = len(q["selected"]), -q["objective"]
        if not winner or score < winner[0]:
            winner = (score, q, z, m)
        print(
            p["label"], len(rows), score, round(time.process_time() - t, 3), flush=True
        )
    _, best, z, m = winner
    proposal = np.array(best["selected"], np.int64)
    selected = np.union1d(active, proposal)
    require(np.isin(np.flatnonzero(m), selected).all(), "foreign receipt rows")
    verify = []
    for j in proposal:
        info, _, _ = price(g, selected[selected != j], [])
        verify.append(info["objective"])
    report = {
        "pin": r["sha"],
        "selected": best["selected"],
        "after": best["objective"],
        "deletions": verify,
        "seconds": time.process_time() - t,
        "trials": trials,
    }
    if not check:
        (root / "pruned.json").write_text(json.dumps(report, indent=2) + "\n")
        np.savez_compressed(root / "pruned.npz", active=selected, x=z, mass=m)
    old = json.loads((root / "pruned.json").read_text())
    require(all(report[k] == old[k] for k in report if k != "seconds"), "changed path")
    reproduce("certificate", selected, m[selected])
    folder = root / "certificate"
    import subprocess

    from response_proof import audit

    result = subprocess.run(
        [binary.resolve(), "--script-mode", "submission", "--script", "verify.l3"],
        cwd=folder,
        capture_output=True,
        check=True,
    )
    replay = stats(result.stdout.decode().splitlines()[-1])
    independent = audit(folder / "source.pb", folder / "proof.txt")
    require(
        replay["accepted"] and replay["lower_bound"] == independent["lower"] == 623,
        "replay",
    )
    receipt = {
        "binary": digest(binary),
        "source": digest(folder / "source.pb"),
        "proof": digest(folder / "proof.txt"),
        "work": replay["work"],
        "charge": independent["total"],
    }
    if not check:
        (root / "receipt.json").write_text(json.dumps(receipt, indent=2) + "\n")
    require(
        json.loads((root / "receipt.json").read_text()) == receipt, "receipt changed"
    )
    print(receipt, flush=True)


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("out", type=Path)
    cli.add_argument("--archive", type=Path, default=Path("../ogi-phylo-results"))
    cli.add_argument("--check", action="store_true")
    a = cli.parse_args()
    run(a.out, a.archive, a.check)
