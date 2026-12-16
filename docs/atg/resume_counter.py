"""Reproduce the native d1, d7 and d8 target and retention trials."""

import argparse
import subprocess
from fractions import Fraction as F
from pathlib import Path
from tempfile import TemporaryDirectory
from time import monotonic

import construct_points_check as checker
import construct_records as earlier
import construct_records_bank as banks
import construct_records_pack as refit
import construct_records_run as previous
import numpy as np
from construct_records import encode, history, read, require, sha, table
from response_proof import audit
from shift_records_grade import check_bank, reconstruct, selected
from shift_records_run import command

SOURCE = "atg-shift.vh99z6DD"
GOALS = {"d1": F(132073, 12), "d7": F(16821, 4), "d8": F(2208)}
PRIOR_ENDPOINTS = {"d1": 11007, "d7": 4208, "d8": 2213}


def plans(case, minimum):
    yield "all", None
    yield "paid", F(0)
    yield "sparse", GOALS[case]
    if case == "d1":
        for tag, margin in [
            ("low", F(1, 30)),
            ("edge", F(1, 6)),
            ("six", F(3, 14)),
            ("high", F(3, 10)),
            ("miss", F(1, 3)),
        ]:
            yield tag, 11006 + margin
    yield "resume", GOALS[case]
    if case == "d7" and minimum:
        yield "minimum", GOALS[case]


def save(path, payload, check):
    if not check:
        with path.open("xb") as f:
            f.write(payload)
    read(path, sha(payload))


def trial(args, spec, tag, goal, cache):
    case = spec["case"]
    branch = f"{case}-{tag}"
    old = args.archive / SOURCE
    path = args.out / branch
    if not args.check:
        path.mkdir()
    d1 = case == "d1"
    if d1:
        root = old / "points/release/choice21.learned.5.all"
        base = old.parent / "atg-construct.Ds7nvgQZ/records/d1/first/bank.txt"
        pool = old / "points/d1/pool.txt"
        panel = old / "points/d1/old.txt"
        stop = old / "points/d1/stop.txt"
    else:
        root = old / "records" / case / "inputs"
        base = root / "bank.txt"
        pool = root.parent / "expanded/pool.txt"
        panel = root / "prices.txt"
        stop = (
            old
            / ("records-small" if case == "d7" else "records-caps")
            / f"{case}-expanded.txt"
        )
    if tag == "resume":
        base = args.out / f"{case}-sparse/bank.txt"
        panel = stop
    elif tag == "minimum":
        pool = args.minimum / "d7-minimum.txt"
    cmd = command("cells")
    cmd[3] = "prior.txt"
    cmd[cmd.index("--bank-in") + 1] = "base.txt"
    cap = 73 if d1 else 2048
    cmd[cmd.index("--projections") + 2] = str(cap)
    cmd[-1] = "points.txt"
    if goal is not None:
        cmd[-3:-3] = [
            "--target",
            str(goal.numerator),
            str(goal.denominator),
        ]
    files = {
        "source.pb": read(root / "source.pb", spec["lower_source_file_sha256"]),
        "prior.txt": read(root / "prior.txt", spec["lower_proof_sha256"]),
        "base.txt": base.read_bytes(),
        "pool.txt": pool.read_bytes(),
        "points.txt": panel.read_bytes(),
        "argv.json": encode(cmd),
        "binary.txt": (sha(args.binary.read_bytes()) + "\n").encode(),
    }
    for f, raw in files.items():
        save(path / f, raw, args.check)
    if not args.check:
        start = monotonic()
        result = subprocess.run(
            [args.binary, *cmd], cwd=path, capture_output=True, timeout=560, check=False
        )
        (path / "elapsed").write_text(str(monotonic() - start) + "\n")
        (path / "stdout").write_bytes(result.stdout)
        (path / "stderr").write_bytes(result.stderr)
        require(not result.stderr and not result.returncode, (branch, result.stderr))
    v = previous.parse(path, spec, "start")
    require(
        v["status"] == "verified" and v["converge"] and v["solves"] == v["converged"],
        "solve",
    )
    before = banks.load(base)
    keys, div = refit.names(base)
    original = {
        (k[1][1], int(before.rhs[j])) for j, k in enumerate(keys) if k[0] == "q"
    }
    points = banks.decode(files["points.txt"], b"POINTS2")
    before.verify(points)
    if pool not in cache:
        cache[pool] = reconstruct(files["pool.txt"], *checker.observations(case), {})
    offers = cache[pool]
    shortlist = selected(offers, original, points, "all", v, cap)
    bank = path / "bank.txt"
    new = set(refit.names(bank)[0]) - set(keys)
    kept = [(k, d) for k, d in shortlist if k in new]
    require(len(kept) == v.get("target_kept", v["proj_kept"]), "retained count")
    result = check_bank(before, keys, div, bank, kept, points, v)
    ids = [offers.index(entry) for entry in kept]
    charge = F(v["pack_n"], v["pack_d"])
    bonus = F(v["pack_extra"], v["pack_d"])
    if goal is not None:
        full = F(v["target_full_n"], v["target_full_d"])
        require(F(v["target_n"], v["target_d"]) == goal, "target")
        require(v["target_reached"] == (charge >= goal), "attainment")
        require(
            v["target_stage"] in (0, 1, 2, 3) and v["target_fallback"] == (full < goal),
            "selection",
        )
        require(
            v["target_solved"]
            == v["target_passes"]
            == v["solves"] - 2 - int(v["target_stage"] == 3),
            "solver count",
        )
        if goal == 0 or full < goal:
            require(full == charge, "lost full support")
    if tag == "resume":
        require(
            not ids and bank.read_bytes() == files["base.txt"],
            "changed compacted checkpoint",
        )
    require(
        v["lower"] == PRIOR_ENDPOINTS[case],
        "controlled reproduction of previous endpoints",
    )
    report = {
        "input": {k: sha(x) for k, x in files.items()},
        "ids": ids,
        "stats": v,
        "bank": sha(bank.read_bytes()),
    }
    if v["published"]:
        proof = path / "proof.txt"
        p = sha(proof.read_bytes())
        if p not in cache:
            with TemporaryDirectory() as work:
                tmp = Path(work)
                (tmp / "logs").mkdir()
                replay = history.verify(
                    args.out,
                    args.verifier,
                    tmp,
                    spec,
                    branch,
                    sha(files["source.pb"]),
                    p,
                )
            cross = audit(path / "source.pb", proof)
            cache[p] = replay, cross
        replay, cross = cache[p]
        require(
            replay["lower"] == cross["lower"] == v["lower"]
            and F(cross["total"]) == charge
            and F(cross["extra"]) == bonus,
            "mismatched proof",
        )
        report.update(replay=replay, audit=cross)
    elif tag in ("sparse", "minimum"):
        # Obtain a separate exact witness of the charge on the retained rows.
        packing(path, result, charge, args.check)
    save(path / "result.json", encode(report), args.check)
    row = {
        "trial": branch,
        "target": str(goal) if goal is not None else "",
        "admitted": len(shortlist),
        "first": v.get("target_first", ""),
        "second": v.get("target_second", ""),
        "retained": len(ids),
        "stage": v.get("target_stage", ""),
        "charge": str(charge),
        "extra": str(bonus),
        "lower": v["lower"],
        "work": v["work"],
        "peak": v["peak_bytes"],
    }
    print(*row.values(), flush=True)
    return row


def packing(path, bank, charge, check):
    import json

    answer = path / "packing.json"
    if check:
        raw = json.loads(answer.read_bytes())
        weight = {k: F(v) for k, v in raw}
        require(
            len(raw) == len(weight)
            and all(0 <= i < len(bank.rhs) and m > 0 for i, m in weight.items()),
            "packing coordinates",
        )
        rows, _ = refit.active(
            bank, np.array([float(weight.get(i, 0)) for i in range(len(bank.rhs))])
        )
    else:
        _, w = refit.solve(bank, 60)
        require(w is not None, "packing search")
        rows, m = refit.active(bank, w)
        weight = refit.hybrid_search.rational_basis(rows, m)
        require(weight, "packing reconstruction")
    exact = refit.hybrid.exact(
        bank.base, {i: (*rows[i], m) for i, m in weight.items()}
    )[0]
    require(exact == charge, "exact refit")
    save(answer, encode([[i, str(m)] for i, m in sorted(weight.items())]), check)


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("archive", type=Path)
    cli.add_argument("out", type=Path)
    cli.add_argument("binary", type=Path)
    cli.add_argument("--check", action="store_true")
    cli.add_argument("--verifier", type=Path)
    cli.add_argument("--cases", nargs="+", default=list(GOALS))
    cli.add_argument("--minimum", type=Path)
    cli.add_argument("--branches", nargs="+")
    args = cli.parse_args()
    args.binary = args.binary.resolve()
    args.verifier = args.verifier.resolve() if args.verifier else args.binary
    args.out.mkdir(exist_ok=True, parents=True)
    specs = {s["case"]: s for s in earlier.inputs(args.archive)}
    cache = {}
    rows = [
        trial(args, specs[case], tag, goal, cache)
        for case in args.cases
        for tag, goal in plans(case, args.minimum)
        if not args.branches or tag in args.branches
    ]
    with TemporaryDirectory() as work:
        tmp = Path(work) / "trials.tsv"
        table(tmp, rows)
        save(args.out / "trials.tsv", tmp.read_bytes(), args.check)
