"""Reproduce the two d8 publications by partition growth and one parity cut."""

import argparse
import ctypes as ct
import json
import warnings
from collections import Counter, defaultdict
from fractions import Fraction
from math import ceil
from pathlib import Path

import construct_points
import construct_records_bank as banks
import construct_records_pack as refit
import native_hybrid
import numpy as np
import response_proof
import shift_records_grade
from directed_oracle import native, parse_tree
from resume_records import encode, history, inputs, read, require, sha
from resume_records_project import append
from scipy.optimize import linprog
from scipy.sparse import csr_matrix, vstack

SHIFT = "atg-shift.vh99z6DD"
RESUME = "atg-resume.GAZBbePV"
OLD = "5d9f1b54ebaf32a94b40c2ee07685aa02482cce0440c124694123e5131358f82"
POOL = "cfb96fdd52b86dc67e53a5f4391ee7b88e6d6a0cf40e28e0cfabd913fa916192"
STAGED = "d83c2dd3d3fef5ecfaa1b9f42b38ed6894c2465c340b331dd38edcd387dacac2"
W_COUNT = 1785
PROOFS = {
    "tie": "4019423e01ac92474d522d143e499f267281d13bc05c5e2e6f48ab274495337b",
    "closed": "9a225d503726373c1af01e53e9d5ebe4a1d6a0ea5f4a2a87461aed2e9507dd9f",
}


def data(source):
    graph = native(source)
    raw, *_ = parse_tree(graph)
    obs = [dict(row) for _, row in sorted(raw.items())]
    ref = [1 << b"ACGT".index(v) for v in graph.reference.upper()]
    return obs, ref


def columns(obs, ref):
    codes = []
    for j, s in enumerate(ref):
        ids = {}
        codes.append(
            tuple(
                ids.setdefault(x, len(ids))
                for x in [s, *(a.get(j + 1, s) for a in obs)]
            )
        )
    return codes


def debit(codes, row):
    require(
        2 <= len(row) <= 32 and tuple(sorted(set(row))) == row, "projection coordinates"
    )
    require(0 <= row[0] and row[-1] < len(codes), "projection domain")
    genotypes = set(zip(*(codes[j] for j in row), strict=True))
    return len(genotypes) - 1 - sum(len(set(codes[j])) - 1 for j in row)


def generator(codes, lib):
    groups = defaultdict(list)
    for j, key in enumerate(codes):
        groups[key].append(j)
    tips = len(codes[0])
    # A new split creates at most the number of tips outside its largest class.
    pats = [
        (code, J)
        for code, J in groups.items()
        if tips - max(Counter(code).values()) > max(code)
    ]
    require(2 <= tips <= 512 and len(pats) > 0, "generator extent")
    if tips > 63:
        masks = np.array([code for code, _ in pats], dtype=np.uint8)
    else:
        masks = np.array(
            [
                [sum((int(t == i) << j) for j, t in enumerate(code)) for i in range(4)]
                for code, _ in pats
            ],
            dtype=np.uint64,
        )
    output = np.zeros((len(pats), 33), np.int32)
    core = getattr(ct.CDLL(str(lib)), "wide" if tips > 63 else "grow")
    core.argtypes = [
        ct.c_int,
        ct.c_int,
        ct.c_void_p,
        ct.c_void_p,
        ct.c_uint,
        ct.c_void_p,
    ]
    core.restype = ct.c_int

    def price(u, turn):
        js = np.array([min(J, key=lambda j: u[j]) for code, J in pats])
        costs = np.array([u[j] + (max(codes[j]) + 1) - 1 for j in js], dtype=float)
        n = core(
            tips,
            len(masks),
            masks.ctypes.data,
            costs.ctypes.data,
            turn,
            output.ctypes.data,
        )
        require(0 <= n <= len(masks), "kernel output")
        for row in output[:n]:
            cols = tuple(sorted(map(int, js[row[1 : 1 + row[0]]])))
            rhs = debit(codes, cols)
            require(rhs > u[list(cols)].sum() + 1e-8, "proposal slack")
            yield cols, rhs

    return price


def solve(bank):
    with warnings.catch_warnings():
        warnings.filterwarnings("ignore", message="Unrecognized options detected.*")
        result = linprog(
            (np.arange(bank.columns) < bank.sites).astype(float),
            A_ub=-bank.rows,
            b_ub=-bank.rhs,
            method="highs-ds",
            options={"threads": 1},
        )
    require(result.success, result.message)
    return bank.base + result.fun, result.x, -result.ineqlin.marginals


def extend(bank, pool):
    if not pool:
        return bank
    indptr = [0]
    cols = []
    for row in pool:
        cols.extend(row)
        indptr.append(len(cols))
    a = csr_matrix(
        (np.ones(len(cols), dtype=np.int64), cols, indptr),
        shape=(len(pool), bank.columns),
    )
    return banks.Bank(
        bank.sites,
        bank.base,
        vstack([bank.rows, a]),
        np.r_[bank.rhs, list(pool.values())],
        bank.labels,
    )


def discover(staged, codes, old, lib, out):
    price = generator(codes, lib)
    pool = {}
    bank = staged
    steps = []
    for i in range(29):
        value, point, _ = solve(bank)
        proposals = dict(price(point, i))
        count = len(proposals)
        if i == 0:
            proposals.update(price(old, 123))
        for key in pool:
            proposals.pop(key, None)
        pool.update(proposals)
        bank = extend(bank, proposals)
        steps.append(
            {
                "turn": i,
                "value": value,
                "lp": count,
                "added": len(proposals),
                "pool": len(pool),
            }
        )
        print(steps[-1], flush=True)
    wire = json.dumps(list(pool.items())).encode()
    (out / "candidates.json").write_bytes(wire)
    (out / "trajectory.json").write_bytes(encode(steps))
    require(
        sha(wire) == POOL, "different discovery order, use archived pool for replay"
    )
    return pool


def parity(bank, point, mass):
    """Eliminate only columns positive at this face point. Round all columns."""
    active = np.flatnonzero(bank.rows @ point - bank.rhs < 1e-6)
    support = {v: i + 1 for i, v in enumerate(np.flatnonzero(point > 1e-6))}
    basis = {}
    for j in sorted(map(int, active), key=lambda j: -mass[j]):
        start, end = bank.rows.indptr[j : j + 2]
        key = int(bank.rhs[j]) % 2
        for col, v in zip(
            bank.rows.indices[start:end], bank.rows.data[start:end], strict=True
        ):
            if v % 2 and col in support:
                key |= 1 << support[col]
        entry = 1 << j
        while key > 1:
            col = key.bit_length()
            if col not in basis:
                basis[col] = key, entry
                break
            k, previous = basis[col]
            key ^= k
            entry ^= previous
        if key == 1:
            return [i for i in range(len(bank.rhs)) if entry >> i & 1]
    return []


def rounded(bank, rows):
    require(
        rows and rows == sorted(set(rows)) and 0 <= rows[0] <= rows[-1] < len(bank.rhs),
        "parity ingredients",
    )
    # Python integers also handle negative occurrence coefficients.
    vector = Counter()
    for i in rows:
        row = bank.rows[i]
        for j, v in zip(row.indices, row.data, strict=True):
            vector[int(j)] += int(v)
    rhs = sum(int(bank.rhs[i]) for i in rows)
    require(rhs % 2 == 1, "odd right side")
    return {j: -((-v) // 2) for j, v in vector.items() if -((-v) // 2)}, (rhs + 1) // 2


def record(coeffs, debit):
    return f"R {debit} 1 {len(coeffs)} " + " ".join(
        f"{j} {v}" for j, v in sorted(coeffs.items())
    )


def join(text, records, recipes, cuts=False):
    lines = text.splitlines()
    header = lines[0].split()
    n = int(header[-2])
    require(
        int(header[-1]) == 0
        and len(lines) == 2 * n + 1
        and len(records) == len(recipes),
        "bank join",
    )
    header[-1 if cuts else -2] = str((0 if cuts else n) + len(records))
    return "\n".join(
        [" ".join(header), *lines[1 : n + 1], *records, *lines[n + 1 :], *recipes, ""]
    )


def attach_weights(raw, selected, wcount=W_COUNT):
    lines = raw.splitlines(True)
    at = (
        next(
            i
            for i, z in enumerate(lines)
            if z.startswith(f"topology_certify_weight_row S ordinal={wcount - 1} ")
        )
        + 1
    )
    while lines[at].startswith(
        ("topology_certify_weight_site ", "topology_certify_weight_component ")
    ):
        at += 1
    updates = []
    for i, (row, w) in enumerate(selected.items(), wcount):
        updates.append(
            f"topology_certify_weight_row S ordinal={i} count={len(row)} kind=0 left=0 right=0 witness=0 numerator={w} denominator=1\n"
        )
        for j, col in enumerate(row):
            updates.append(
                f"topology_certify_weight_site S row={i} ordinal={j} site={col + 1} numerator=1 denominator=1\n"
            )
    lines[at:at] = updates
    return "".join(lines).replace(
        f"weight_rows={wcount} ", f"weight_rows={wcount + len(selected)} "
    )


def clipped(path, bank, weights):
    # Convert the retained integer-scaled rows to the verifier's native units.
    keys, divisors = refit.names(path)
    rows, masses = refit.active(bank, weights)
    safe = refit.clip(rows, masses)
    weighted = {}
    for i, a in safe.items():
        key = keys[i]
        weighted[key] = weighted.get(key, Fraction()) + a * divisors[i]
    total = refit.hybrid.exact(bank.base, {i: (*rows[i], m) for i, m in safe.items()})[
        0
    ]
    terms = [
        [*construct_points.describe(k), m.numerator, m.denominator]
        for k, m in weighted.items()
    ]
    return {
        "total": str(total),
        "terms": terms,
        "prime": 0,
        "bonus": "0",
        "endpoint": ceil(total),
    }


def publish(stage, directory, binary, spec, source, prior, wire, weights):
    out = directory / stage
    dst = out / "d8"
    dst.mkdir(parents=True, exist_ok=True)
    (out / "logs").mkdir(exist_ok=True)
    path = dst / "bank.txt"
    path.write_text(wire)
    bank = banks.load(path)
    obj = clipped(path, bank, weights)
    (dst / "solution.json").write_bytes(encode(obj))
    proof = native_hybrid.attach(prior, obj).encode()
    require(sha(proof) == PROOFS[stage], "historical receipt changed")
    (dst / "source.pb").write_bytes(source)
    (dst / "proof.txt").write_bytes(proof)
    result = history.verify(out, binary, out, spec, "d8", sha(source), sha(proof))
    audit = response_proof.audit(dst / "source.pb", dst / "proof.txt")
    require(result["lower"] == audit["lower"] == obj["endpoint"], "independent replay")
    (dst / "checked.json").write_bytes(encode({"receipt": result, "audit": audit}))
    print(stage, obj["total"], obj["endpoint"], sha(proof), flush=True)
    return bank


def run(q, binary, out, lib=None):
    out.mkdir(parents=True)
    spec = inputs(q.parent)["d8"]
    folder = q.parent / SHIFT / "records/d8"
    path = folder / "expanded/bank.txt"
    read(path, OLD)
    raw = read(folder / "inputs/prior.txt", spec["lower_proof_sha256"]).decode()
    src = folder / "expanded/source.pb"
    source = read(src, spec["lower_source_file_sha256"])
    obs, ref = data(src)
    codes = columns(obs, ref)
    bridge = q.parent / RESUME / "bridge"
    body = read(
        bridge / "d8-new-pool.txt",
        "63e903ef9dff13ba494dd0879586fefa0a74387ad825bbd8688dea4ec3343d65",
    )
    extras = {
        k: (None, v) for k, v in shift_records_grade.reconstruct(body, obs, ref, {})
    }
    n, k, joined = append(path, extras)
    require(
        n == 4900 and k == 0 and len(extras) == 118 and sha(joined) == STAGED,
        "historical bank",
    )
    (out / "staged.txt").write_bytes(joined)
    bank = banks.load(out / "staged.txt")
    if lib:
        old = banks.decode((bridge / "d8-cap.txt").read_bytes(), b"POINTS2")[0]
        pool = discover(bank, codes, old, lib, out)
    else:
        pool = {
            tuple(row): w
            for row, w in json.loads(read(q / "records/tie/pool.json", POOL))
        }
    require(
        len(pool) == 7334
        and all(w == debit(codes, row) > 0 for row, w in pool.items()),
        "projection debit",
    )
    value, _, weights = solve(extend(bank, pool))
    n = len(bank.rhs)
    selected = {
        row: w
        for (row, w), u in zip(pool.items(), weights[n:], strict=True)
        if u > 1e-10
    }
    require(abs(value - 2216) < 1e-6 and len(selected) == 288, "historical fit")
    print("Positive support", len(selected), "of", len(pool), flush=True)
    records = [record(dict.fromkeys(row, 1), w) for row, w in selected.items()]
    keys = [f"P 0 {j} 0" for j in range(W_COUNT, W_COUNT + len(records))]
    wire = join(joined.decode(), records, keys)
    prior = attach_weights(raw, selected)
    (out / "premises.txt").write_text(prior)
    # One-based lists are convenient for transfer to proposal consumers.
    (out / "sites.txt").write_text(
        "".join(" ".join(str(j + 1) for j in row) + "\n" for row in selected)
    )
    use = np.r_[weights[:n], weights[n:][weights[n:] > 1e-10]]
    retained = publish("tie", out, binary, spec, source, prior, wire, use)
    before, point, mass = solve(retained)
    rows = parity(retained, point, mass)
    coeff, rhs = rounded(retained, rows)
    activity = sum(v * point[j] for j, v in coeff.items())
    require(
        len(rows) == 138 and rhs == 517 and abs(activity - 516.5) < 1e-6,
        "historical separator",
    )
    recipe = f"K 2 {len(rows)} " + " ".join(f"{j} 1" for j in rows)
    proofbank = join(wire, [record(coeff, rhs)], [recipe], cuts=True)
    (out / "rounded.txt").write_text(
        f"ROUNDED1 {bank.sites} {bank.columns} {bank.base} {len(retained.rhs)} 1\n"
        + recipe
        + "\n"
        + record(coeff, rhs)
        + "\n"
    )
    (out / "augmented.txt").write_text(proofbank)
    after, _, weights = solve(banks.load(out / "augmented.txt"))
    print("Parity", len(rows), len(coeff), activity, rhs, before, after, flush=True)
    publish("closed", out, binary, spec, source, prior, proofbank, weights)


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("archive", type=Path)
    cli.add_argument("binary", type=Path)
    cli.add_argument("output", type=Path)
    cli.add_argument("--discover", type=Path, metavar="LIBRARY")
    args = cli.parse_args()
    run(
        args.archive.resolve(),
        args.binary.resolve(),
        args.output.resolve(),
        args.discover.resolve() if args.discover else None,
    )
