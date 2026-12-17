"""Signed normalized minimax selection on an entire optimal covering face.

All solutions are LP diagnostics. The separate v5 replay is authoritative.
"""

import argparse
import json
import shutil
import time
import warnings
from pathlib import Path

import construct_records_bank as banks
import numpy as np
from memory_carry import digest
from scipy.optimize import linprog
from scipy.sparse import hstack, vstack

EPS = 1e-7
ARCHIVE = "atg-active.yHXtlBEJ"
PREVIOUS = "atg-resume.GAZBbePV"


def require(test, label):
    if not test:
        raise ValueError(label)


def minimize(c, a, b, *, dual=False):
    """Cold dual simplex with residual checks and a longer shared-host cap."""
    with warnings.catch_warnings():
        warnings.filterwarnings("ignore", message="Unrecognized options detected.*")
        res = linprog(
            c,
            A_ub=-a,
            b_ub=-b,
            method="highs-ds",
            options={"threads": 1, "time_limit": 300},
        )
    require(res.success, res.message)
    prices = -res.ineqlin.marginals
    require(
        min(res.x) >= -1e-7
        and min(prices) >= -1e-7
        and min(a @ res.x - b) >= -1e-6
        and max(a.T @ prices - c) <= 1e-6
        and abs(prices @ b - res.fun) <= 1e-6,
        "LP residual",
    )
    return (res.fun, res.x, prices) if dual else (res.fun, res.x)


class Game:
    def __init__(self, path):
        self.bank = b = path if isinstance(path, banks.Bank) else banks.load(Path(path))
        self.reps = np.array([group[0] for group in banks.groups(b)], np.int64)
        self.a, self.b = b.rows[:, self.reps], b.rhs
        self.scale = np.maximum(1, abs(b.rows).max(axis=1).toarray().ravel()).astype(
            float
        )
        self.c = (self.reps < b.sites).astype(float)
        self.ids = np.arange(len(self.b))
        self.weights = np.empty(0)
        self.advice = np.empty(0)

    def index(self, values):
        raw = np.asarray(values)
        require(
            raw.ndim == 1 and (not raw.size or raw.dtype.kind in "iu"),
            "expected row ids",
        )
        i = raw.astype(np.int64)
        require(
            len(i) == len(np.unique(i)) and np.all((0 <= i) & (i < len(self.b))),
            "invalid row IDs",
        )
        return np.sort(i)

    def expand(self, x):
        out = np.zeros(self.bank.columns)
        out[self.reps] = x
        return out

    def solve(self, active):
        keys = self.index(active)
        x = np.zeros(self.bank.columns)
        mass = np.zeros(len(self.b))
        value = float(self.bank.base)
        if keys.size:
            obj, assignment, prices = minimize(
                self.c, self.a[keys], self.b[keys], dual=True
            )
            value += obj
            x = self.expand(assignment)
            mass[keys] = prices
        return value, x, mass

    def face(self, active, cost, candidates):
        active, pool = self.index(active), self.index(candidates)
        require(not np.intersect1d(active, pool).size, "candidate already active")
        require(np.isfinite(cost) and cost >= self.bank.base - EPS, "invalid target")
        ids = np.union1d(active, pool)
        soft = np.zeros(len(self.b))
        soft[pool] = self.scale[pool]
        cols = hstack([self.a[ids], soft[ids, None]], format="csr")
        a = vstack([cols, np.r_[-self.c, 0][None, :]], format="csr")
        b = np.r_[self.b[ids], self.bank.base - cost - EPS]
        value, x, prices = minimize(np.r_[0 * self.c, 1], a, b, dual=True)
        self.advice = np.zeros(len(self.b))
        self.advice[ids] = prices[:-1]
        chosen = pool[self.advice[pool] > 1e-10] if value > EPS else pool[:0]
        self.weights = self.advice[chosen] * self.scale[chosen]
        require(
            value <= EPS or chosen.size and abs(sum(self.weights) - 1) <= 1e-6,
            "empty support",
        )
        return value, chosen, self.expand(x[:-1])


def read_index(path, bank, target):
    head, *body = path.read_text().splitlines()
    tag, pin, size, count = head.split()
    require(
        tag == "ACTIVE1" and pin == digest(bank) and int(count) == len(body),
        "index pin",
    )
    with bank.open() as stream:
        require(
            int(size) == sum(map(int, stream.readline().split()[-2:])), "index size"
        )
    ids = np.array([int(s.split()[1]) for s in body], np.int64)
    require(
        np.all(np.diff(ids) > 0) and np.all((ids >= 0) & (ids < int(size))),
        "index order",
    )
    if target != bank:
        raw = bank.read_text().splitlines()
        full = target.read_text().splitlines()
        n, k = map(int, raw[0].split()[-2:])
        m, l = map(int, full[0].split()[-2:])
        require(
            n <= m and k <= l and raw[0].split()[:4] == full[0].split()[:4],
            "prefix dimensions",
        )
        shifted = ids + (ids >= n) * (m - n)
        for i, j in zip(ids, shifted, strict=True):
            require(
                raw[1 + i] == full[1 + j] and raw[1 + n + k + i] == full[1 + m + l + j],
                "prefix row identity",
            )
        ids = shifted
    return ids


def sources(archive, case):
    prev = archive / PREVIOUS / "records"
    u = archive / ARCHIVE
    return {
        "d1": u / "counter/run/d1/compact",
        "d3": prev / "stronger/d3",
        "d4": prev / "new/d4",
        "d7": u / "retention",
        "d10": u / "connect/finish",
    }[case]


def initial(case, folder, game, archive):
    path = folder / "bank.txt"
    if case == "d1":
        return read_index(folder / "active.txt", path, path)
    if case == "d7":
        return read_index(folder / "prefix.idx", path, path)
    if case == "d10":
        source = archive / ARCHIVE / "connect/first"
        return read_index(source / "active.txt", source / "bank.txt", path)
    header, *body = path.read_text().splitlines()
    n, k = map(int, header.split()[-2:])
    # Keep only paid support from the catalog before projected shape
    # discovery. No information about the withheld debits enters this mask.
    earlier = np.array([int(s.split()[1]) != 4 for s in body[n + k : 2 * n + k]])
    _, _, mass = game.solve(np.flatnonzero(earlier))
    return np.flatnonzero(mass > 1e-9)


def generate(archive, out, case, cap):
    start = time.process_time()
    src = sources(archive, case)
    dest = out / case
    dest.mkdir(parents=True, exist_ok=False)
    shutil.copyfile(src / "bank.txt", dest / "bank.txt")
    game = Game(dest / "bank.txt")
    active = initial(case, src, game, archive)
    initial_cpu = time.process_time() - start
    t = time.process_time()
    value, x, mass = game.solve(active)
    initial_fit = time.process_time() - t
    t = time.process_time()
    target, _, final_payment = game.solve(game.ids)
    full_cpu = time.process_time() - t
    np.save(dest / "initial.npy", active)
    records = []
    print(case, len(active), value, target, flush=True)
    for i in range(cap):
        if target - value <= EPS:
            break
        pool = np.setdiff1d(game.ids, active)
        t = time.process_time()
        margin, bundle, adverse = game.face(active, value, pool)
        face_cpu = time.process_time() - t
        if margin <= EPS:
            break
        new = np.union1d(active, bundle)
        t = time.process_time()
        after, new_x, payment = game.solve(new)
        refit_cpu = time.process_time() - t
        require(after > value + EPS, "face support failed to transfer")
        payload = {
            "active": active,
            "x": x,
            "mass": mass,
            "before": value,
            "bundle": bundle,
            "weights": game.weights,
            "margin": margin,
            "adverse": adverse,
            "after": after,
            "payment": payment,
        }
        tmp = dest / ".frame.npz"
        np.savez_compressed(tmp, **payload)
        tmp.rename(dest / f"frame-{i:03}.npz")
        records.append(
            {
                "before": value,
                "after": after,
                "margin": margin,
                "rows": len(active),
                "support": len(bundle),
                "face_cpu": face_cpu,
                "refit_cpu": refit_cpu,
            }
        )
        print(case, i, margin, len(bundle), after, flush=True)
        x, mass, value, active = new_x, payment, after, new
    np.save(dest / "end.npy", active)
    np.save(dest / "ultimate.npy", final_payment)
    result = {
        "source": str(src.relative_to(archive)),
        "sha": digest(dest / "bank.txt"),
        "limit": cap,
        "full": target,
        "initial_cpu": initial_cpu,
        "initial_fit": initial_fit,
        "full_cpu": full_cpu,
        "frames": records,
        "cpu": time.process_time() - start,
    }
    (dest / "trajectory.json").write_text(json.dumps(result, indent=2) + "\n")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("out", type=Path)
    parser.add_argument("cases", nargs="+")
    parser.add_argument("--archive", type=Path, default=Path("../ogi-phylo-results"))
    parser.add_argument("--cap", type=int, default=16)
    args = parser.parse_args()
    for c in args.cases:
        generate(args.archive, args.out, c, args.cap)
