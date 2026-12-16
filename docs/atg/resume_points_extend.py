"""Combine independently proposed d1 projection and rounded menus for v5 replay."""

import argparse
import json
from pathlib import Path
from tempfile import TemporaryDirectory

import construct_records_pack as records
import resume_points as policy
import resume_records_project as project
from construct_records import history, inputs, require


def attach(source, proposed, rounds, folder):
    bank = policy.banks.load(source)
    n = policy.count(source)
    cuts = policy.parse(rounds.read_bytes(), bank, n)
    obs, ref = project.checker.observations("d1")
    ids, seq = project.columns("d1")
    lookup = dict(zip(ids, seq, strict=True))
    cache = {}
    q = {}
    for factors, h in json.loads(proposed.read_bytes()) if proposed else []:
        k, row = project.materialize(obs, ref, lookup, factors, h, cache)
        q[k] = row
    n, k, joined = project.append(source, q)
    parts = joined.splitlines()
    m = n + len(q)
    header = parts[0].split()
    header[-1] = str(k + len(cuts)).encode()
    rd = policy.wire(bank, m, cuts)
    lines = rd.splitlines()[1:]
    body = b"\n".join(
        [
            b" ".join(header),
            *parts[1 : 1 + m + k],
            *lines[1::2],
            *parts[1 + m + k :],
            *lines[::2],
            b"",
        ]
    )
    folder.mkdir(parents=True)
    (folder / "bank.txt").write_bytes(body)
    (folder / "round.txt").write_bytes(rd)
    if q:
        (folder / "pool.txt").write_bytes(project.wire(q, bank.sites))
    return len(q), len(cuts)


def merge(source, donor, dest):
    """Append the additional d1star projections, preserving prior primitive ordinals."""
    old = policy.banks.load(source)
    new = policy.banks.load(donor)
    require(
        (old.sites, old.columns, old.base) == (new.sites, new.columns, new.base),
        "shape",
    )
    known = {}
    for i in range(len(old.rhs)):
        a, b = policy.extract(old, i)
        key = tuple(sorted(a.items()))
        known[key] = max(known.get(key, -1), b)
    present = set(records.names(source)[0])
    keep = {}
    for i, key in enumerate(records.names(donor)[0]):
        if key[0] != "q" or key in present:
            continue
        a, h = policy.extract(new, i)
        if known.get(tuple(sorted(a.items())), -1) >= h:
            continue
        require(a == {j - 1: v for j, v in key[1][1]}, "projection columns")
        keep[key] = dict(key[1][1]), h
    dest.mkdir()
    (dest / "bank.txt").write_bytes(project.append(source, keep)[-1])
    return len(keep)


def reconstruct(run, root):
    fixture = run / "points"
    first = run / "bridge/d1plus/bank.txt"
    donor = run / "bridge/d1star/bank.txt"
    issued = root / "issued"
    joint = root / "joint"
    merged = root / "merged"
    require(
        attach(first, fixture / "exp1.json", fixture / "exp1.txt", issued) == (35, 24),
        "d1plus extension",
    )
    require(
        (issued / "bank.txt").read_bytes()
        == (fixture / "endorse/bank.txt").read_bytes(),
        "native bank differs",
    )
    require(merge(issued / "bank.txt", donor, joint) == 65, "d1star merge")
    require(
        attach(joint / "bank.txt", None, fixture / "joint/iter2.txt", merged)
        == (0, 11),
        "final cuts",
    )
    return merged


def main(args):
    with TemporaryDirectory() as d:
        out = Path(d) if args.check else args.out
        out.mkdir(exist_ok=True, parents=True)
        merged = reconstruct(args.study, out)
        for stage in ("issued", "joint", "merged"):
            raw = (out / stage / "bank.txt").read_bytes()
            require(
                raw == (args.study / "points" / stage / "bank.txt").read_bytes(), stage
            )
            print(stage, len(raw), records.sha(raw))
        if args.check:
            return
        (merged / "logs").mkdir()
        (merged / "verify.l3").write_text(history.SCRIPT)
        spec = next(s for s in inputs(args.study.parent) if s["case"] == "d1")
        diag = records.pack(
            args.study.parent, args.binary, spec, merged / "bank.txt", merged, "d1", 120
        )
        require(diag["endpoint"] >= 11015, "record not recovered")


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("study", type=Path)
    cli.add_argument("--out", type=Path)
    cli.add_argument("--binary", type=Path)
    cli.add_argument(
        "--check", action="store_true", help="only reconstruct frozen input banks"
    )
    args = cli.parse_args()
    if not args.check and not (args.out and args.binary):
        cli.error("use --check or provide --out and --binary")
    if args.binary:
        args.binary = args.binary.resolve()
    main(args)
