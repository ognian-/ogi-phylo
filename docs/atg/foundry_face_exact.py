"""Recover and audit the exact d7 minimax margin and prefix optimum."""

import argparse
import json
import time
from collections import defaultdict
from fractions import Fraction
from pathlib import Path

import hybrid_search
import numpy as np
from construct_records_pack import active as sparse
from foundry_face import Game, digest, require
from foundry_face_circuit import exact_slack


def recover(game, f, margin):
    if margin:
        game.face(f["active"], 4246.0, f["bundle"])
        hint = game.advice
    else:
        hint = f["mass"]
    rows, masses = sparse(game.bank, hint)
    if margin:
        # Encode all site and occurrence prices as zero-capacity resources.
        # Only the common deficit cap has a unit upper bound.
        rows = {
            i: ({("raw", k): v for k, v in a.items()}, b) for i, (a, b) in rows.items()
        }
        for i in f["bundle"]:
            rows[i][0][-1] = int(game.scale[i])
        rows[-1] = (
            {("raw", i): -1 for i in range(game.bank.sites)},
            game.bank.base - 4246,
        )
        masses[-1] = max((game.bank.rows.T @ hint)[: game.bank.sites])
    m = hybrid_search.rational_basis(rows, masses)
    require(m is not None, "dual reconstruction")
    return {str(k): str(v) for k, v in sorted(m.items())}


def verify(game, f, raw, margin):
    exact = {int(k): Fraction(v) for k, v in raw.items()}
    active = set(f["active"])
    target = 4246 - game.bank.base
    budget = 0
    multiplier = exact.pop(-1) if margin else Fraction(1)
    require(multiplier >= 0, "target multiplier")
    total = 0
    load = defaultdict(Fraction)
    for i, w in exact.items():
        require(0 <= i < len(game.b) and w >= 0, "row payment")
        if i not in active:
            require(margin and i in f["bundle"], "prohibited row")
            budget += w * int(game.scale[i])
        total += w * int(game.b[i])
        row = game.bank.rows.getrow(i)
        for k, v in zip(row.indices, row.data, strict=True):
            load[int(k)] += int(v) * w
    require(
        all(v <= multiplier * int(k < game.bank.sites) for k, v in load.items())
        and budget <= 1,
        "dual overload",
    )
    val = total - target * multiplier
    require(val == (Fraction(1, 4) if margin else 0), "claimed margin")
    return val


def prove(out, check):
    root = out / "d7"
    bank = root / "bank.txt"
    f = np.load(root / "frame-000.npz")
    t = time.process_time()
    game = Game(bank)
    fpath = root / "exact.json"
    if not check:
        data = {
            "old": recover(game, f, False),
            "margin": recover(game, f, True),
            "bank": digest(bank),
        }
        data.update(cpu=time.process_time() - t)
        fpath.write_text(json.dumps(data, indent=2) + "\n")
    data = json.loads(fpath.read_text())
    require(data["bank"] == digest(bank), "changed bank")
    # Integer checks on every row. The same point certifies both primal values.
    y = np.round(f["adverse"] * 4).astype(np.int64)
    sl = exact_slack(game, y, 4, f["active"], 4246)
    require(all(sl >= -game.scale.astype(np.int64)), "primal slack")
    verify(game, f, data["old"], False)
    value = verify(game, f, data["margin"], True)
    print(
        "minimum",
        4246,
        "exact margin",
        value,
        "dual",
        [(i, data["margin"][str(i)]) for i in f["bundle"]],
        flush=True,
    )


if __name__ == "__main__":
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("out", type=Path)
    p.add_argument("--check", action="store_true")
    a = p.parse_args()
    prove(a.out, a.check)
