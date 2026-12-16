"""Refit exact rational packings on exported banks. Prices never certify a bound."""

import argparse
import warnings
from collections import Counter
from fractions import Fraction as Q
from math import ceil
from pathlib import Path
from time import monotonic

import construct_points
import construct_records_bank as banks
import hybrid
import hybrid_search
import native_hybrid
import numpy as np
import response_proof
from construct_records import encode, history, inputs, prior, read, require, sha
from scipy.optimize import linprog


def names(path):
    with path.open("rb") as stream:
        _, _, _, _, n, k = stream.readline().split()
        divisors, keys = [], []
        for _ in range(int(n) + int(k)):
            divisors.append(int(stream.readline().split(maxsplit=3)[2]))
        for _ in range(int(n)):
            tag, *fields = stream.readline().split()
            kind, i, count, *rest = map(int, fields)
            terms = tuple(banks.pairs(rest, count))
            require(tag == b"P" and 0 <= kind <= 4, "primitive")
            if kind == 3:
                i = tuple(sorted(terms)), i
            elif kind == 4:
                i = tuple(t for _, t in terms[:i]), terms[i:]
            keys.append(("wcbmq"[kind], i))
        for _ in range(int(k)):
            tag, *fields = stream.readline().split()
            divisor, count, *rest = map(int, fields)
            require(tag == b"K", "cut")
            keys.append(
                (
                    "g",
                    (divisor, tuple((keys[j], w) for j, w in banks.pairs(rest, count))),
                )
            )
    return keys, divisors


def solve(bank, seconds):
    groups = banks.groups(bank)
    reps = np.array([group[0] for group in groups])
    a = bank.rows[:, reps]
    with warnings.catch_warnings():
        warnings.filterwarnings("ignore", message="Unrecognized options detected.*")
        result = linprog(
            (reps < bank.sites).astype(float),
            A_ub=-a,
            b_ub=-bank.rhs,
            method="highs-ds",
            options={"time_limit": seconds, "threads": 1},
        )
    diag = {
        "status": int(result.status),
        "iterations": int(result.nit),
        "columns": len(groups),
    }
    if not result.success:
        return diag, None
    diag["value"] = result.fun + bank.base
    return diag, -result.ineqlin.marginals


def active(bank, weights):
    rows, masses = {}, {}
    for j in np.flatnonzero(weights > 1e-12):
        i = int(j)
        lo, hi = bank.rows.indptr[i : i + 2]
        row = {
            int(c) if c < bank.sites else ("occ", int(c)): int(v)
            for c, v in zip(
                bank.rows.indices[lo:hi], bank.rows.data[lo:hi], strict=True
            )
        }
        rows[i] = row, int(bank.rhs[i])
        masses[i] = float(weights[i])
    return rows, masses


def clip(rows, masses):
    # Work in integer-scaled rows. Round positive demands down and clip to
    # every resource. Negative occurrence supplies must precede their uses.
    unit = 10**10
    loads = Counter()
    safe = {}
    for i in sorted(masses, key=lambda i: min(rows[i][0].values())):
        a, _ = rows[i]
        n = int(masses[i] * unit)
        n = min(
            n,
            *(
                (int(type(c) is int) * unit - loads[c]) // w
                for c, w in a.items()
                if w > 0
            ),
        )
        if n > 0:
            safe[i] = Q(n, unit)
            for c, w in a.items():
                loads[c] += n * w
    return safe


def charge(path, bank, weights):
    keys, divisors = names(path)
    rows, masses = active(bank, weights)
    exact = hybrid_search.rational_basis(rows, masses)
    if exact:
        objective = hybrid.exact(
            bank.base, {i: (*rows[i], m) for i, m in exact.items()}
        )[0]
        if objective.numerator.bit_length() > 59 or any(
            m.denominator.bit_length() > 41 for m in exact.values()
        ):
            exact = None
    mode = "basis" if exact else "clipped"
    exact = exact or clip(rows, masses)
    normal, selected = {}, Counter()
    for i, mass in exact.items():
        a, b = rows[i]
        d = divisors[i]
        key = keys[i]
        value = {c: Q(v, d) for c, v in a.items()}, Q(b, d)
        require(normal.setdefault(key, value) == value, "semantic key")
        selected[key] += mass * d
    obj = construct_points.charge(normal, bank.base, selected)
    require(obj["endpoint"] == ceil(Q(obj["total"]) + Q(obj["bonus"])), "score")
    obj["method"] = mode
    return obj


def publish(root, out, binary, spec, name, obj):
    folder = out / name
    owner, pin = prior.COLD.get(spec["case"], (None, None))
    if owner:
        raw = read(root / owner / "certify.stdout", pin)
    else:
        raw = read(root / spec["lower_owner"] / "proof.txt", spec["lower_proof_sha256"])
    source = read(
        root / spec["lower_owner"] / "source.pb", spec["lower_source_file_sha256"]
    )
    proof = native_hybrid.attach(
        raw.decode(), obj, obj["prime"], Q(obj["bonus"])
    ).encode()
    (folder / "source.pb").write_bytes(source)
    (folder / "proof.txt").write_bytes(proof)
    result = history.verify(out, binary, out, spec, name, sha(source), sha(proof))
    checked = response_proof.audit(folder / "source.pb", folder / "proof.txt")
    require(result["lower"] == checked["lower"] == obj["endpoint"], "receipt")
    (folder / "checked.json").write_bytes(encode({"receipt": result, "audit": checked}))
    return result


def pack(root, binary, spec, path, out, name, seconds):
    folder = out / name
    folder.mkdir(parents=True)
    start = monotonic()
    bank = banks.load(path)
    diag, weights = solve(bank, seconds)
    diag.update(
        bank=sha(path.read_bytes()),
        case=spec["case"],
        verifier=sha(binary.read_bytes()),
    )
    print(name, "LP", diag, flush=True)
    if weights is not None:
        obj = charge(path, bank, weights)
        (folder / "solution.json").write_bytes(encode(obj))
        diag.update({k: v for k, v in obj.items() if k != "terms"})
        print(name, "rational", diag, flush=True)
        if obj["endpoint"] > int(spec["lower"]):
            result = publish(root, out, binary, spec, name, obj)
            diag["receipt"] = result["proof_sha256"]
            print(name, "verified", result["lower"], flush=True)
    diag["seconds"] = monotonic() - start
    (folder / "run.json").write_bytes(encode(diag))
    return diag


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("archive", type=Path)
    cli.add_argument("binary", type=Path)
    cli.add_argument("out", type=Path)
    cli.add_argument("case")
    cli.add_argument("bank", type=Path)
    cli.add_argument("--seconds", type=int, default=45)
    args = cli.parse_args()
    args.out.mkdir(parents=True, exist_ok=True)
    (args.out / "logs").mkdir(exist_ok=True)
    spec = next(s for s in inputs(args.archive) if s["case"] == args.case)
    pack(
        args.archive,
        args.binary.resolve(),
        spec,
        args.bank,
        args.out,
        args.case,
        args.seconds,
    )
