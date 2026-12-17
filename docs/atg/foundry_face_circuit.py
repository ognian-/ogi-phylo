"""Audit the minimum size of a face-separating bundle on the d7 prefix."""

import argparse
import json
import time
from fractions import Fraction
from pathlib import Path

import numpy as np
from construct_records_bank import decode
from foundry_face import ARCHIVE, Game, digest, require
from memory_carry import stats
from response_proof import audit
from scipy.optimize import Bounds, LinearConstraint, milp


def integer_point(game, x, ids, goal):
    # First try rounding the continuous optimum, then solve only the
    # floor/ceiling box around its fractional coordinates.
    lo, hi = np.floor(x + 1e-7).astype(np.int64), np.ceil(x - 1e-7).astype(np.int64)
    free = np.flatnonzero(lo != hi)
    if not len(free):
        return lo
    a = game.bank.rows[ids]
    c = (free < game.bank.sites).astype(float)
    trial = milp(
        c,
        integrality=np.ones_like(c),
        bounds=Bounds(0, 1),
        constraints=[
            LinearConstraint(a[:, free], game.b[ids] - a @ lo, np.inf),
            LinearConstraint(c, 0, goal - game.bank.base - lo[: game.bank.sites].sum()),
        ],
        options={"time_limit": 5},
    )
    if trial.x is None:
        return None
    lo[free] += trial.x.round().astype(np.int64)
    return lo


def exact_slack(game, y, d, ids, goal):
    require(d >= 1 and 2 * d * int(game.b.max(initial=0)) < 2**63, "scaling")
    # evaluate checks for int64 overflow on an unscaled row.
    form = game.bank.evaluate(y[None, :])[:, 0] + game.b
    require(int(form.min()) - d * int(game.b.max()) >= -(2**63), "scaled subtraction")
    sl = form - d * game.b
    require(
        min(sl[ids]) >= 0
        and sum(map(int, y[: game.bank.sites])) == d * (goal - game.bank.base),
        "bad survivor",
    )
    return sl


def recover(game, ids, goal):
    value, x, _ = game.solve(ids)
    require(abs(value - goal) < 1e-7, "bad deletion price")
    y = integer_point(game, x, ids, goal)
    if y is not None:
        return y, 1
    for d in range(2, 4097):
        if abs(x * d - np.round(x * d)).max() < 1e-5:
            return np.round(x * d).astype(np.int64), d
    raise ValueError("unrecovered witness")


def run(root, archive, check):
    start = time.process_time()
    folder = root / "d7"
    out = folder / "circuit"
    if not check:
        out.mkdir()
    game = Game(folder / "bank.txt")
    frame = np.load(folder / "frame-000.npz")
    full = np.union1d(frame["active"], frame["bundle"])
    native = folder / "native/first"
    checked = json.loads((native / "checked.json").read_text())
    require(
        checked["archive"] == digest(folder / "bank.txt")
        and checked["proof"]["sha"] == digest(native / "proof.txt"),
        "native files",
    )
    require(stats((native / "stdout").read_text())["lower"] == 4247, "native endpoint")
    actual = audit(native / "source.pb", native / "proof.txt")
    require(
        actual["lower"] == 4247
        and Fraction(actual["total"]) == Fraction(checked["raw"]) > 4246,
        "charges",
    )
    goal = 4246
    paid = set(checked["admitted"])
    bundle = set(map(int, frame["bundle"]))
    require(paid <= set(full) and bundle <= paid, "subset certification")
    forced = 20691
    require(bundle == {21, forced, 21203}, "unexpected triple")
    survivors = decode(
        (archive / ARCHIVE / "retention/survivor.txt").read_bytes(), b"POINTS2"
    )
    sl = exact_slack(game, survivors[0], 1, frame["active"], goal)
    require(np.flatnonzero(sl < 0).tolist() == [forced], "unique forcing row")
    covering = np.setdiff1d(game.ids, np.union1d(frame["active"], [forced]))
    witnesses = []
    for label in [*sorted(bundle), "last"]:
        ids = (
            np.union1d(frame["active"], np.append(covering, forced))
            if label == "last"
            else full[full != label]
        )
        dest = out / (str(label) + ".npz")
        if not check:
            y, d = recover(game, ids, goal)
            np.savez_compressed(dest, y=y, divisor=d)
        data = np.load(dest)
        d = int(data["divisor"])
        slack = exact_slack(game, data["y"], d, ids, goal)
        if label != "last":
            require(slack[label] < 0, "failed exclusion")
        if label != forced:
            covering = covering[slack[covering] < 0]
        witnesses.append(
            {
                "missing": label,
                "divisor": d,
                "defects": (-slack[frame["bundle"]]).tolist(),
                "fails": int(sum(slack < 0)),
                "uncovered": len(covering),
            }
        )
    require(not len(covering), "uncovered pair")
    report = {
        "paid": len(paid),
        "bundle": sorted(bundle),
        "total": actual["total"],
        "witnesses": witnesses,
    }
    if not check:
        (out / "results.json").write_text(json.dumps(report, indent=2) + "\n")
        (out / "cpu").write_text(str(time.process_time() - start) + "\n")
    require(json.loads((out / "results.json").read_text()) == report, "report changed")
    print(report)


if __name__ == "__main__":
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("root", type=Path)
    p.add_argument("--archive", type=Path, default=Path("../ogi-phylo-results"))
    p.add_argument("--check", action="store_true")
    a = p.parse_args()
    run(a.root, a.archive, a.check)
