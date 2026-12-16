"""Recheck universal projection caps by exact substitution, without an LP or MIP."""

import argparse
import warnings
from pathlib import Path

import construct_records_bank as banks
import numpy as np
from directed_oracle import native, parse_tree
from frontier_actions import digest, require, table
from scipy.optimize import LinearConstraint, milp
from survive_predict import read_rows

SHIFT = "atg-shift.vh99z6DD"
CONSTRUCT = "atg-construct.Ds7nvgQZ"


def paths(q, name):
    old = q.parent / SHIFT
    if name == "d1":
        return old / "points/refresh/round-2", old / "points/refresh/round-2/answer.txt"
    return old / f"records/{name}/expanded", old / (
        "records-small" if name == "d7" else "records-caps"
    ) / f"{name}-expanded.txt"


def excess(source, witness):
    s = native(source)
    raw, *_ = parse_tree(s)
    g = native(witness)
    obs, children, root, expected, _ = parse_tree(g, literal=True)
    require(
        s.reference == g.reference and s.reference_id == g.reference_id and raw == obs,
        "basis",
    )
    fixed = np.fromiter((1 << b"ACGT".index(v) for v in g.reference), np.uint8)
    leaves = {}
    for name, row in obs.items():
        data = fixed.copy()
        for i, v in row:
            require(v in (1, 2, 4, 8), "nonliteral")
            data[i - 1] = v
        leaves[name] = data
    costs = np.zeros(len(fixed), np.int64)

    def visit(i):
        if not children[i]:
            return leaves[g.names[i]]
        a = visit(children[i][0])
        for j in children[i][1:]:
            b = visit(j)
            costs[:] += (a & b) == 0
            a = np.where(a & b, a & b, a | b)
        return a

    costs += (visit(root) & fixed) == 0
    require(int(costs.sum()) == expected, "comb completion price")
    masks = np.bitwise_or.reduce([fixed, *leaves.values()], axis=0)
    floor = np.fromiter((int(v).bit_count() - 1 for v in masks), np.int64)
    require((costs >= floor).all(), "negative excess")
    return costs - floor, int(floor.sum())


def search(bank, prices):
    # Residual supplies over the clipped tree. An optimizer only proposes a
    # completion. Every coordinate is then checked by exact substitution.
    point = np.zeros(bank.columns, np.int64)
    point[: bank.sites] = prices
    reps = np.array([v[0] for v in banks.groups(bank)])
    rhs = bank.rhs - bank.rows @ point
    with warnings.catch_warnings():
        warnings.filterwarnings("ignore", message="Unrecognized options detected.*")
        result = milp(
            (reps < bank.sites).astype(float),
            integrality=1,
            constraints=LinearConstraint(bank.rows[:, reps], rhs, np.inf),
            options={"threads": 1, "time_limit": 60},
        )
    require(result.x is not None, "no cap assignment")
    point[reps] += np.rint(result.x).astype(np.int64)
    return point[None, :]


def run(q, check):
    root = q / "bridge"
    root.mkdir(exist_ok=True)
    archive = q.parent / CONSTRUCT / "natural"
    roster = {r["case"]: r for r in read_rows(archive / "results.tsv")}
    results = []
    for name in ("d1", "d7", "d8"):
        folder, initial = paths(q, name)
        tree = archive / name / "run/witness.pb"
        require(digest(tree) == roster[name]["witness"], "changed witness")
        x, base = excess(folder / "source.pb", tree)
        bank = banks.load(folder / "bank.txt")
        prior = banks.decode(initial.read_bytes(), b"POINTS2")
        require(base == bank.base and len(x) == bank.sites, "incorrect floor")
        clipped = np.minimum(x, 3)
        file = root / f"{name}-cap.txt"
        if not file.exists() and not check:
            file.write_bytes(banks.wire(search(bank, clipped)))
        assignment = banks.decode(file.read_bytes(), b"POINTS2")
        require(
            len(assignment) == 1 and (assignment[0, : bank.sites] >= clipped).all(),
            "missing projection",
        )
        cap = int(bank.verify(assignment)[0])
        results.append(
            {
                "case": name,
                "old_assignment": int(bank.verify(prior)[0]),
                "tree": base + int(x.sum()),
                "clipped": base + int(clipped.sum()),
                "ceiling": cap,
                "bank": digest(folder / "bank.txt"),
                "assignment": digest(file),
                "witness": digest(tree),
            }
        )
        print(name, cap, flush=True)
    output = root / "caps.tsv"
    table(output, results, check=check or output.exists())


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("archive", type=Path)
    cli.add_argument("--check", action="store_true")
    args = cli.parse_args()
    run(args.archive.resolve(), args.check)
