"""Use the dual of the signed minimax deficit to restore a joint batch."""

import argparse
import json
from pathlib import Path

import construct_records_bank as banks
import numpy as np
from active_counter_face import minimize
from memory_carry import digest
from scipy.sparse import hstack, vstack


def evaluate(folder):
    old = json.loads((folder / "face.json").read_text())
    bank = banks.load(folder / "bank.txt")
    assert old["bank"] == digest(folder / "bank.txt")
    reps = np.array([group[0] for group in banks.groups(bank)])
    a, b = bank.rows[:, reps], bank.rhs
    c = (reps < bank.sites).astype(float)
    scale = np.maximum(1, abs(bank.rows).max(axis=1).toarray().ravel())
    _, *rows = (folder / "active.txt").read_text().splitlines()
    mask = np.zeros(len(b), dtype=bool)
    mask[[int(s.split()[1]) for s in rows]] = True
    steps = []
    for _ in range(16):
        value, x = minimize(c, a[mask], b[mask])
        if old["all"] - value - bank.base <= 1e-7:
            break
        soft = hstack([a, (scale * ~mask)[:, None]], format="csr")
        face = vstack([soft, np.r_[-c, 0][None, :]], format="csr")
        margin, _, prices = minimize(
            np.r_[c * 0, 1], face, np.r_[b, -value - 1e-7], dual=True
        )
        chosen = (~mask) & (prices[:-1] > 1e-10)
        assert margin > 0 and chosen.any()
        deficit = (b - a @ x) / scale
        visible = np.flatnonzero((~mask) & (deficit > 1e-8))
        direct = mask.copy()
        direct[
            visible[np.argsort(-deficit[visible], kind="stable")[: chosen.sum()]]
        ] = True
        comparator, _ = minimize(c, a[direct], b[direct])
        mask |= chosen
        new, _ = minimize(c, a[mask], b[mask])
        steps.append(
            {
                "before": value + bank.base,
                "margin": margin,
                "active": int(mask.sum()),
                "added": np.flatnonzero(chosen).tolist(),
                "hidden": int((chosen & (deficit <= 1e-8)).sum()),
                "direct": comparator + bank.base,
                "joint": new + bank.base,
            }
        )
        if new - value <= 1e-7:
            break
    return steps


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("output", type=Path)
    parser.add_argument("modes", nargs="+")
    parser.add_argument("--check", action="store_true")
    args = parser.parse_args()
    for mode in args.modes:
        folder = args.output / "d1" / mode
        result = evaluate(folder)
        name = folder / "margin.json"
        if not args.check:
            with name.open("x") as stream:
                json.dump(result, stream, indent=2, sort_keys=True)
                stream.write("\n")
        assert json.loads(name.read_text()) == result
        print(
            mode,
            [(len(s["added"]), s["hidden"], s["direct"], s["joint"]) for s in result],
            flush=True,
        )
