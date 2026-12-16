"""Independent bank trajectories for forecasting all-terminal partition extensions."""

import argparse
import ctypes as ct
import math
import resource
import time
from collections import Counter, defaultdict
from fractions import Fraction
from pathlib import Path

import memory_shared
import numpy as np
import reach_records as rr
from frontier_actions import digest, require
from scipy.optimize._highspy._core import HighsModelStatus, _Highs

REACH = "atg-reach.AOhb4FEy"
SMALL = ("d2", "d8", "d6", "d10")
LARGE = ("d1", "d4", "d3")
ARMS = (
    "random",
    "paid",
    "history",
    "rare",
    "direct",
    "normalized",
    "spectral",
    "residual",
    "shuffle",
)
SEEDS = (981181, 981211, 981241)


def settings(case):
    if case in LARGE:
        return {
            "warm": 1,
            "steps": 5,
            "width": 12,
            "query": 12,
            "n": 60,
            "arms": ["random", "history", "direct", "residual", "shuffle"],
            "seeds": [SEEDS[0]],
        }
    return {
        "warm": 2,
        "steps": 24 if case in ("d2", "d8") else 12,
        "width": 32,
        "query": 0,
        "n": 0,
        "arms": list(ARMS),
        "seeds": list(SEEDS),
    }


def paths(m, case):
    p = m.parent
    if case in LARGE:
        d = (
            p
            / rr.RESUME
            / {
                "d1": "points/merged",
                "d4": "records/new/d4",
                "d3": "records/stronger/d3",
            }[case]
        )
        f = d / case if case == "d1" else d
        return d / "bank.txt", f / "source.pb", f / "proof.txt"
    folder = p / rr.SHIFT / "records" / case
    bank = (
        p / REACH / "records/replay/staged.txt"
        if case == "d8"
        else folder / "expanded/bank.txt"
    )
    return bank, folder / "expanded/source.pb", folder / "inputs/prior.txt"


def seal(m):
    files = [
        m / "spectral/kernel.so",
        Path(__file__),
        Path(__file__).with_suffix(".cpp"),
        Path(memory_shared.__file__),
        Path(rr.__file__),
        Path(__file__).with_name("reach_intervals.tsv"),
    ]
    for case in (*SMALL, *LARGE):
        files.extend(paths(m, case))
    out = {
        "inputs": {str(p.resolve()): digest(p) for p in files},
        "design": {c: settings(c) for c in (*SMALL, *LARGE)},
    }
    return rr.encode(out)


class Oracle:
    def __init__(self, codes, lib):
        grouped = defaultdict(list)
        for j, c in enumerate(codes):
            grouped[c].append(j)
        tips = len(codes[0])
        groups = [
            (p, idx)
            for p, idx in grouped.items()
            if tips - max(Counter(p).values()) > max(p)
        ]
        self.index = [idx for p, idx in groups]
        self.data = np.array([p for p, idx in groups], np.uint8)
        self.cost = self.data.max(1).astype(float)
        self.codes = codes
        self.n = len(groups)
        self.call = ct.CDLL(str(lib)).project
        self.call.argtypes = [
            ct.c_int,
            ct.c_int,
            ct.c_void_p,
            ct.c_void_p,
            ct.c_int,
            ct.c_int,
            ct.c_void_p,
            ct.c_void_p,
            ct.c_void_p,
            ct.c_void_p,
        ]
        self.call.restype = ct.c_int

    def prices(self, x):
        sites = np.array([min(idx, key=lambda j: x[j]) for idx in self.index])
        return sites, x[sites] + self.cost

    def generate(self, items, sites, costs, round_id, seed, width):
        anchors = np.array(items, np.int32)
        # Query order and the list of other selected patterns do not
        # affect this anchor. Alternative policies use common random numbers.
        seeds = np.array(
            [(int(seed) << 32) + (round_id << 20) + int(a) for a in items], np.uint64
        )
        n = len(items)
        output = np.zeros((n, 34), np.int32)
        work = np.zeros(n, np.uint64)
        require(
            0 <= round_id < 4096 and self.n < 2**20 and len(set(items)) == n,
            "invalid stream",
        )
        code = self.call(
            *self.data.shape,
            self.data.ctypes.data,
            costs.ctypes.data,
            width,
            n,
            anchors.ctypes.data,
            seeds.ctypes.data,
            output.ctypes.data,
            work.ctypes.data,
        )
        require(code == 0, "oracle")
        paths = []
        proposed = {}
        for i, row in enumerate(output):
            keep, length = map(int, row[:2])
            moves = row[2 : 2 + length]
            require(
                len(set(moves)) == length and int(moves[0]) == items[i],
                "invalid extension",
            )
            paths.append([int(keep), list(map(int, sites[moves])), int(work[i])])
            if keep:
                selected = tuple(sorted(map(int, sites[moves[:keep]])))
                b = rr.debit(self.codes, selected)
                margin = b - sum(costs[j] - self.cost[j] for j in moves[:keep])
                require(margin > 1e-8, "proposal not violated")
                proposed[i] = (selected, b)
        return paths, proposed, int(work.sum())


class Solver:
    def __init__(self, bank, basis=None):
        h = self.h = _Highs()
        self.start = bank
        for k, v in [("output_flag", False), ("threads", 1), ("solver", "simplex")]:
            h.setOptionValue(k, v)
        n = bank.columns
        h.addCols(
            n,
            (np.arange(n) < bank.sites).astype(float),
            np.zeros(n),
            np.full(n, np.inf),
            0,
            [],
            [],
            [],
        )
        self.add(bank.rows, bank.rhs)
        if basis is not None:
            h.setBasis(basis)

    def add(self, a, rhs):
        n = len(rhs)
        if n:
            self.h.addRows(
                n, rhs, np.full(n, np.inf), a.nnz, a.indptr, a.indices, a.data
            )

    def solve(self, bank):
        h = self.h
        h.run()
        require(h.getModelStatus() == HighsModelStatus.kOptimal, "no LP optimum")
        solution = h.getSolution()
        x = np.array(solution.col_value)
        mass = np.array(solution.row_dual)
        cap = np.arange(bank.columns) < bank.sites
        value = float(bank.base + x[cap].sum())
        require(
            min(x) > -1e-6
            and min(mass) > -1e-6
            and min(bank.rows @ x - bank.rhs) > -1e-6
            and max(bank.rows.T @ mass - cap) < 1e-6
            and abs(value - bank.base - mass @ bank.rhs) < 1e-5,
            "LP discrepancy",
        )
        return value, x, mass, int(h.getInfo().simplex_iteration_count)


def exact(bank, x, mass):
    # Recover small common denominators only; integer inequalities decide.
    def recover(v):
        d = 1
        for val in np.unique(v[v > 1e-7].round(9)):
            d = math.lcm(d, Fraction(float(val)).limit_denominator(10000).denominator)
            if d > 10**8:
                return None
        raw = np.maximum(0, (v * d).round())
        a = bank.rows
        if (
            max(float(raw.max()), float(d))
            * max(np.max(np.abs(a.data)) * float(a.nnz), np.abs(bank.rhs).sum())
            >= 2**62
        ):
            return None
        return raw.astype(np.int64), d

    left = recover(x)
    right = recover(mass)
    primal = dual = None
    if left:
        y, d = left
        if np.all(bank.rows @ y >= d * bank.rhs):
            primal = Fraction(int(y[: bank.sites].sum()), d) + bank.base
    if right:
        w, d = right
        if np.all(bank.rows.T @ w <= d * (np.arange(bank.columns) < bank.sites)):
            dual = Fraction(int(bank.rhs @ w), d) + bank.base
    if primal is not None and dual is not None:
        require(primal >= dual, "duality")
    return str(dual) if dual is not None else "", str(
        primal
    ) if primal is not None else ""


def feature_table(actions, oracle, cost, mass, owners, logs, t):
    # Back-price issued rows only on the segment ending at their discovery.
    n = len(actions)
    paid = np.zeros(n)
    for i, ids in owners:
        paid[ids] += max(0, mass[i]) / len(ids)
    hist = np.zeros((n, max(t, 1)))
    signed = np.zeros((n, max(t, 1)))
    eligible = np.zeros((n, max(t, 1)))
    extra = np.zeros((n, 9))
    for ids, y, success in logs:
        length = y.shape[1]
        hist[ids, :length] += np.maximum(0, y)
        signed[ids, :length] += y
        eligible[ids, :length] += 1
        ok = success[:, None] > 0
        tight = (np.abs(y) <= 1e-8) & ok
        pos = y > 1e-8
        extra[ids] += np.column_stack(
            [
                success,
                y[:, -1],
                (tight).mean(1),
                pos.mean(1),
                np.maximum(0, -y).mean(1),
                np.abs(np.diff(y, axis=1)).sum(1) / length,
                (tight[:, :-1] & pos[:, 1:]).sum(1) / length,
                ((y[:, :-1] < -1e-8) & pos[:, 1:]).sum(1) / length,
                y[:, -1] / (1 + t - length),
            ]
        )
    freq = np.maximum(1, eligible)
    h = hist / freq
    rarity = h @ np.reciprocal(np.maximum(1.0, (hist > 1e-8).sum(0).astype(float)))
    total = h.sum(1)
    summaries = extra / freq[:, 0, None]
    return np.column_stack(
        [
            cost[actions],
            oracle.cost[actions],
            paid,
            total,
            rarity,
            (signed / freq).sum(1),
            eligible[:, 0],
            summaries,
        ]
    )


def choose(X, training, arm, k, t, warm, seed):
    n = len(X)
    rng = np.random.default_rng(seed + t)
    order = rng.permutation(n)
    if t < warm:
        return np.arange(n), np.zeros(n)
    if arm == "random":
        y = np.zeros(n)
    elif arm in ("history", "paid", "rare"):
        y = X[:, {"history": 3, "paid": 2, "rare": 4}[arm]]
    else:
        z = np.vstack([u for u, v in training])
        labels = np.concatenate([v for u, v in training])
        groups = np.concatenate(
            [np.full(len(v), j) for j, (u, v) in enumerate(training)]
        )
        y = memory_shared.scores(z, labels, X, arm, seed + 5000 + t, groups=groups)
    # Reserve one eighth of each budget for a random action unseen by ranking.
    reserve = max(1, k // 8)
    exploit = order[np.argsort(-np.round(y[order], 9), kind="stable")[: k - reserve]]
    keep = np.ones(n, bool)
    keep[exploit] = False
    ids = np.r_[exploit, order[keep[order]][:reserve]]
    return ids, y


def run(folder, case, seed, arm, oracle, initial, basis, config, check=False):
    begin = time.process_time()
    wall = time.monotonic()
    if not check:
        folder.mkdir(parents=True)
    bank = initial
    solver = Solver(bank, basis)
    start = solver.solve(bank)
    pay0 = time.process_time() - begin
    actions = np.arange(oracle.n)
    if config["n"]:
        actions = np.sort(
            np.random.default_rng(seed).choice(actions, config["n"], replace=False)
        )
    quota = config["query"] or (len(actions) + 3) // 4
    logs = []
    owners = []
    points = []
    training = []
    pool = {}
    records = []
    cost_trace = []
    elapsed = 0
    base_spent = 0

    def save(name, data):
        path = folder / name
        if check:
            require(path.read_bytes() == data, "changed " + str(path))
        else:
            with path.open("xb") as f:
                f.write(data)

    for t in range(config["steps"] + config["warm"]):
        tic = time.process_time()
        value, x, mass, pivots = start
        if not t:
            base_spent = value
        points.append(x[: bank.sites].copy())
        sites, cost = oracle.prices(x)
        X = feature_table(actions, oracle, cost, mass, owners, logs, t)
        ids, y = choose(X, training, arm, quota, t, config["warm"], seed)
        # Commit before the generator is called.
        picks = list(map(int, actions[ids]))
        turn = {
            "t": t,
            "value": value,
            "price": rr.sha(x.astype("<f8").tobytes()),
            "actions": picks,
            "forecast": np.round(y, 9).tolist(),
            "X": rr.sha(X.astype("<f8").tobytes()),
        }
        save(f"pick-{t:02}.json", rr.encode(turn))
        decision = time.process_time() - tic
        tic = time.process_time()
        traces, proposals, work = oracle.generate(
            picks, sites, cost, t, seed, config["width"]
        )
        batch = {}
        families = defaultdict(list)
        z = np.zeros((len(ids), t + 1))
        success = np.zeros(len(ids))
        for i, (support, b) in proposals.items():
            require(support not in pool, "previously active violated")
            batch[support] = b
            families[support].append(i)
            z[i] = (b - np.array([p[list(support)].sum() for p in points])) / np.sqrt(
                len(support)
            )
            success[i] = 1
        before = len(bank.rhs)
        pool.update(batch)
        bank = rr.extend(bank, batch)
        solver.add(bank.rows[before:], bank.rhs[before:])
        generation = time.process_time() - tic
        tic = time.process_time()
        start = solver.solve(bank)
        after, point, weights, pivots = start
        require(after + 1e-6 >= value, "nonmonotone")
        dual, primal = exact(bank, point, weights)
        target = z[:, -1].copy()
        for row, key in enumerate(batch, before):
            family = families[key]
            owners.append((row, ids[family]))
            target[family] += max(0, weights[row]) / len(family)
        logs.append((ids, z, success))
        training.append((X[ids], target))
        elapsed += work
        records.append(
            {
                "t": t,
                "initial": value,
                "value": after,
                "dual": dual,
                "primal": primal,
                "queries": len(ids),
                "attempts": int(sum(success)),
                "new": len(batch),
                "pool": len(pool),
                "positive": int(sum(weights[before:] > 1e-8)),
                "pivots": pivots,
                "tip_work": work,
                "work": elapsed,
                "paths": traces,
                "outcomes": [[list(key), batch[key], families[key]] for key in batch],
                "supported": int(sum(weights[len(initial.rhs) :] > 1e-8)),
                "nnz": int(bank.rows.nnz),
            }
        )
        fitting = time.process_time() - tic
        cost_trace.append(
            [
                decision,
                generation,
                fitting,
                time.process_time() - begin,
                time.monotonic() - wall,
            ]
        )
    save(
        "trajectory.json",
        rr.encode(
            {
                "case": case,
                "seed": seed,
                "arm": arm,
                "anchors": actions.tolist(),
                "records": records,
            }
        ),
    )
    for key, v in (("x", point), ("mass", weights)):
        save(key + ".f64", v.astype("<f8").tobytes())
    if not check:
        np.save(folder / "points.npy", np.array(points))
        (folder / "cost.json").write_bytes(
            rr.encode(
                {
                    "initial": pay0,
                    "rounds": cost_trace,
                    "cpu": time.process_time() - begin,
                    "wall": time.monotonic() - wall,
                    "peak_kib": resource.getrusage(resource.RUSAGE_SELF).ru_maxrss,
                }
            )
        )
    print(
        case,
        seed,
        arm,
        base_spent,
        after,
        dual,
        len(pool),
        elapsed,
        round(time.process_time() - begin, 3),
        flush=True,
    )


def main(m, case, check, seed=None, arm=None):
    root = m / "spectral"
    require((root / "plan.json").read_bytes() == seal(m), "configuration changed")
    path, source, _ = paths(m, case)
    cfg = settings(case)
    tic = time.process_time()
    bank = rr.banks.load(path)
    oracle = Oracle(rr.columns(*rr.data(source)), root / "kernel.so")
    h = Solver(bank)
    value, x, mass, pivots = h.solve(bank)
    basis = h.h.getBasis()
    prefix = {
        "cpu": time.process_time() - tic,
        "pivots": pivots,
        "sites": bank.sites,
        "initial": value,
        "anchors": oracle.n,
        "tips": len(oracle.codes[0]),
        "exact": exact(bank, x, mass),
    }
    dest = root / case
    if not check:
        dest.mkdir(exist_ok=True)
        if not (dest / "prefix.json").exists():
            (dest / "prefix.json").write_bytes(rr.encode(prefix))
    print(case, prefix, flush=True)
    for chosen in [seed] if seed else cfg["seeds"]:
        order = np.random.default_rng(chosen + int(case[1:])).permutation(cfg["arms"])
        for rule in [arm] if arm else order:
            run(
                dest / str(chosen) / rule,
                case,
                chosen,
                str(rule),
                oracle,
                bank,
                basis,
                cfg,
                check,
            )


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("archive", type=Path)
    cli.add_argument("case", choices=("lock", *SMALL, *LARGE))
    cli.add_argument("--check", action="store_true")
    cli.add_argument("--seed", type=int)
    cli.add_argument("--arm", choices=ARMS)
    args = cli.parse_args()
    m = args.archive.resolve()
    if args.case == "lock":
        with (m / "spectral/plan.json").open("xb") as f:
            f.write(seal(m))
    else:
        main(m, args.case, args.check, args.seed, args.arm)
