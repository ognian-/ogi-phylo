"""Price against the entire former optimal cover face before declaring complementarity."""

import argparse
import time
import warnings
from pathlib import Path

import geo_panel as ep
import numpy as np
from frontier_actions import digest, read, require
from memory_spectral import SEEDS, SMALL, paths, rr
from scipy.optimize import linprog
from scipy.sparse import csr_matrix, hstack, vstack


def lp(c, a, b, bounds, eq=None, target=None):
    with warnings.catch_warnings():
        warnings.filterwarnings("ignore", message="Unrecognized options detected.*")
        result = linprog(
            c,
            A_ub=a,
            b_ub=b,
            A_eq=eq,
            b_eq=target,
            bounds=bounds,
            method="highs-ds",
            options={"threads": 1, "primal_feasibility_tolerance": 1e-8},
        )
    require(result.success, result.message)
    return result


def sample(s):
    k = s.shape[1]
    result = lp(
        np.r_[np.zeros(k), 1],
        np.column_stack((s, -np.ones(len(s)))),
        np.zeros(len(s)),
        [(0, None)] * k + [(None, None)],
        np.array([np.r_[np.ones(k), 0]]),
        [1.0],
    )
    weights = -result.ineqlin.marginals
    require(abs(sum(weights) - 1) < 1e-6 and min(weights) > -1e-7, "bad row mixture")
    return float(result.fun), weights


def play(bank, value, point, offered):
    n = bank.columns
    objective = (np.arange(n) < bank.sites).astype(float)
    whole = rr.extend(bank, offered)
    candidates = whole.rows[len(bank.rhs) :]
    rhs = whole.rhs[len(bank.rhs) :]
    target = value - bank.base
    # A thin sublevel set includes the estimated optimal face while allowing
    # for the numerical cold/warm discrepancy on d6's degenerate late LP.
    budget = target + 1e-6
    start = rhs - candidates[:, : bank.sites] @ point
    require(min(start) > 1e-8, "proposal not violated at birth")
    # The archive saved the site's projection of a feasible optimum.
    # Recover a compatible auxiliary assignment, never impute zeros.
    fixed = np.column_stack(
        (
            np.r_[np.maximum(0, point - 1e-7), np.zeros(n - bank.sites)],
            np.r_[point + 1e-7, np.full(n - bank.sites, np.inf)],
        )
    )
    seed = lp(np.zeros(n), -bank.rows, -bank.rhs, fixed, objective[None, :], [target])
    require(max(abs(seed.x[: bank.sites] - point)) < 1e-6, "site reconstruction")
    s = start[:, None]
    steps = []
    for _ in range(4):
        upper, w = sample(s)
        price = lp(
            -(candidates.T @ w),
            vstack((-bank.rows, csr_matrix(objective[None, :]))),
            np.r_[-bank.rhs, budget],
            (0, None),
        )
        x = price.x
        y = rhs - candidates @ x
        lower = float(w @ y)
        require(
            lower <= upper + 1e-6 and max(bank.rhs - bank.rows @ x) < 1e-6, "pricing"
        )
        steps.append(
            {
                "sample": upper,
                "adverse": lower,
                "strict": int(lower > 1e-7),
                "support": [[int(j), float(w[j])] for j in np.flatnonzero(w > 1e-8)],
                "counterexample": [
                    [int(j), float(x[j])] for j in np.flatnonzero(x > 1e-10)
                ],
            }
        )
        s = np.column_stack((s, y))
        if upper - lower < 1e-7 or upper <= 1e-7:
            break
    signed, w = sample(s)
    clipped, _ = sample(np.maximum(s, 0))
    column = np.r_[np.zeros(len(bank.rhs)), -np.ones(len(rhs))][:, None]
    oracle = lp(
        np.r_[np.zeros(n), 1],
        vstack(
            (
                hstack((-whole.rows, csr_matrix(column))),
                csr_matrix(np.r_[objective, 0][None, :]),
            )
        ),
        np.r_[-whole.rhs, budget],
        [(0, None)] * n + [(None, None)],
    )
    exact_face = float(oracle.fun)
    require(
        min(q["sample"] for q in steps) + 2e-6
        >= exact_face
        >= max(q["adverse"] for q in steps) - 2e-6,
        "bracket",
    )
    require(exact_face <= signed + 2e-6 and signed <= clipped + 2e-6, "sample optimism")
    # Hold the selected subset size fixed. Rank a repaired portfolio by
    # mixture weight, breaking ties by the known first violation.
    k = min(8, len(rhs))
    first = np.argsort(-start, kind="stable")[:k]
    repaired = np.lexsort((-start, -np.round(w, 9)))[:k]

    def subset(order):
        keys = list(offered)
        trial = {keys[j]: offered[keys[j]] for j in order}
        return float(rr.solve(rr.extend(bank, trial))[0] - value)

    return {
        "size": len(rhs),
        "first": steps[0]["sample"],
        "worst": steps[0]["adverse"],
        "turns": len(steps),
        "signed": signed,
        "clipped": clipped,
        "full": exact_face,
        "k": k,
        "initial_gain": subset(first),
        "repaired_gain": subset(repaired),
    }, steps


def main(m, check):
    root = m / "spectral"
    outputs = []
    evidence = {}
    pins = {str(Path(__file__)): digest(Path(__file__))}
    tic = time.process_time()
    for case in SMALL:
        path = paths(m, case)[0]
        pins[str(path)] = digest(path)
        initial = rr.banks.load(path)
        for arm in ("history", "residual"):
            d = root / case / str(SEEDS[0]) / arm
            for f in [d / "trajectory.json", d / "points.npy"]:
                pins[str(f)] = digest(f)
            log = read(d / "trajectory.json")
            points = np.load(d / "points.npy", allow_pickle=False)
            pool = {}
            for t, record in enumerate(log["records"]):
                new = {tuple(k): b for k, b, _ in record["outcomes"]}
                if t in (2, len(points) - 1) and new:
                    bank = rr.extend(initial, pool)
                    report, trace = play(bank, record["initial"], points[t], new)
                    gain = record["value"] - record["initial"]
                    require(report["full"] <= 1e-6 or gain > 1e-8, "missing refit gain")
                    require(gain <= 1e-6 or report["full"] >= -1e-7, "contradiction")
                    require(
                        max(report["initial_gain"], report["repaired_gain"])
                        <= gain + 1e-6,
                        "smaller slate",
                    )
                    row = {"case": case, "arm": arm, "t": t, "realized": gain, **report}
                    outputs.append(row)
                    evidence[f"{case}-{arm}-{t}"] = trace
                    print(row, flush=True)
                pool.update(new)
    files = {"table.tsv": ep.tsv(outputs), "prices.json": ep.encode(evidence)}
    files["check.json"] = ep.encode(
        {"inputs": pins, "files": {k: ep.sha(v) for k, v in files.items()}}
    )
    ep.publish(root / "face", files, check)
    print(ep.sha(files["check.json"]), time.process_time() - tic, flush=True)


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("archive", type=Path)
    cli.add_argument("--check", action="store_true")
    args = cli.parse_args()
    main(args.archive.resolve(), args.check)
