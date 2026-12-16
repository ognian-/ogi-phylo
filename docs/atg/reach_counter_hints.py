"""Generate projection-bank restart hints, or check them against the archived inputs."""

import argparse
import json
from math import lcm
from pathlib import Path

import construct_records_bank as banks
import construct_records_grade as grade
import construct_records_pack as records
import numpy as np
from construct_records import encode, read, require, sha
from reach_counter import BANK, OLD
from scipy.linalg import qr


def independent(a, indices):
    """Select a square panel. The native implementation verifies its rank."""
    _, r, order = qr(a.toarray(), mode="economic", pivoting=True)
    require(
        a.shape[0] <= a.shape[1] and np.all(np.abs(np.diag(r)) > 1.0e-10),
        "numerical rank",
    )
    return sorted(indices[order[: a.shape[0]]])


def basis(header, indices, columns):
    require(len(indices) == len(columns), "square basis")
    lines = [
        f"BASIS1 {header} {len(indices)}",
        *(f"B {i} {j}" for i, j in zip(indices, columns, strict=True)),
    ]
    return ("\n".join(lines) + "\n").encode()


def historical(folder, bank, header):
    # The archived solution is needed only for these two reference controls.
    raw = json.loads((folder / "d1/solution.json").read_bytes())
    keys, divisors = records.names(folder / "bank.txt")
    ids = {key: i for i, key in enumerate(keys)}
    picks = sorted((ids[k], v) for k, v in grade.projected(raw) if v)
    ii = [i for i, _ in picks]
    mass = [v / divisors[i] for i, v in picks]
    d = lcm(*(x.denominator for x in mass))
    eq = bank.rows[ii].T
    # Bound every integer product and sum before calling sparse int64 kernels.
    require(
        d + len(ii) * int(np.abs(eq.data).max()) * int(max(mass) * d) < 2**63,
        "hint overflow",
    )
    slack = d * (np.arange(bank.columns) < bank.sites) - eq @ np.array(
        [int(x * d) for x in mass], dtype=np.int64
    )
    require(min(slack) >= 0, "capacity")
    tight = np.flatnonzero((slack == 0) & (eq.getnnz(axis=1) > 0))
    cols = independent(eq[tight, :].T, tight)
    lines = [
        f"WARM1 {header} {len(picks)}",
        *(f"M {i} {v.numerator} {v.denominator}" for i, v in picks),
    ]
    return {
        "warm": ("\n".join(lines) + "\n").encode(),
        "basis": basis(header, ii, cols),
    }


def fresh(bank, header, cover=None):
    # This optional regeneration experiment uses the interface bundled
    # with SciPy 1.18.1. No previous selections or scores enter the solve.
    from scipy.optimize._highspy._core import HighsBasisStatus, HighsModelStatus, _Highs

    reps = np.array([group[0] for group in banks.groups(bank)])
    a = bank.rows[:, reps]
    m, n = a.shape
    h = _Highs()
    for k, v in [
        ("output_flag", False),
        ("solver", "simplex"),
        ("threads", 1),
        ("time_limit", 180),
    ]:
        h.setOptionValue(k, v)
    h.addCols(
        n,
        (reps < bank.sites).astype(float),
        np.zeros(n),
        np.full(n, np.inf),
        0,
        [],
        [],
        [],
    )
    h.addRows(m, bank.rhs, np.full(m, np.inf), a.nnz, a.indptr, a.indices, a.data)
    h.run()
    require(h.getModelStatus() == HighsModelStatus.kOptimal, "numerical solve")
    result = h.getBasis()
    ib = np.array(
        [i for i, x in enumerate(result.row_status) if x != HighsBasisStatus.kBasic]
    )
    cb = np.array(
        [i for i, x in enumerate(result.col_status) if x == HighsBasisStatus.kBasic]
    )
    pos = np.flatnonzero(np.asarray(h.getSolution().row_dual) > 1e-10)
    active = independent(a[pos, :][:, cb], reps[cb])
    if cover is not None:
        # A separate diagnostic after selecting the bases. Try the
        # denominator of the checked objective on the covering assignment.
        den = 47187365
        values = np.rint(np.asarray(h.getSolution().col_value) * den)
        cover.update(
            denominator=den,
            prices=[[int(c), int(v)] for c, v in zip(reps, values, strict=True) if v],
        )
    print("basic", len(ib), "positive", len(pos), "dimension", m, n, flush=True)
    return {
        "positive": basis(header, pos, active),
        "highs": basis(header, ib, sorted(reps[cb])),
    }


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("study", type=Path)
    cli.add_argument("out", type=Path)
    cli.add_argument("--check", action="store_true")
    cli.add_argument("--fresh-only", action="store_true")
    args = cli.parse_args()
    folder = args.study.parent / OLD / "points/merged"
    path = folder / "bank.txt"
    header = read(path, BANK).split(b"\n", 1)[0].decode().split(" ", 1)[1]
    bank = banks.load(path)
    cover = {}
    files = fresh(bank, header, cover)
    if not args.fresh_only:
        files.update(historical(folder, bank, header))
    args.out.mkdir(exist_ok=True, parents=True)
    for name, payload in files.items():
        dest = args.out / (name + ".txt")
        if not args.check:
            with dest.open("xb") as f:
                f.write(payload)
        read(dest, sha(payload))
        print(name, len(payload), sha(payload))
    dest = args.out / "cover.json"
    if not args.check:
        with dest.open("xb") as f:
            f.write(encode(cover))
    read(dest, sha(encode(cover)))
