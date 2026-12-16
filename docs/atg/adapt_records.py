"""Reopen the old bounds, witnesses and proposed replacements, matching the original observations."""

import argparse
import csv
from pathlib import Path
from tempfile import TemporaryDirectory

import diverge_records
import flow_records as history
import response_proof
from frontier_actions import digest, read, require, table, write
from response_records import HISTORY


def inputs():
    data = history.read(Path(__file__).with_name("diverge_intervals.tsv"), HISTORY)
    rows = list(csv.DictReader(data.decode().splitlines(), delimiter="\t"))
    require([r["case"] for r in rows] == history.CASES, "roster")
    return rows


def replay(root, folder, binary, candidates):
    """Use one separate native process per proof and an independent arithmetic check."""
    target = folder / "logs"
    target.mkdir(exist_ok=True, parents=True)
    records = {}
    manifest = folder / "receipts.json"
    if manifest.exists():
        records = read(manifest)
    pin = digest(binary)
    if records:
        require(records["verifier"] == pin, "changed public binary")
    else:
        records = {"verifier": pin, "baseline": {}, "new": {}}
    specs = inputs()
    for spec in specs:
        name = spec["case"]
        if name not in records["baseline"]:
            old = diverge_records.baseline(root, binary, folder, spec)
            records["baseline"][name] = list(old.values())
            write(manifest, records)
    for path in candidates:
        owner = str(path.resolve().relative_to(root))
        name = path.name
        spec = next(s for s in specs if s["case"] == name)
        source = digest(path / "source.pb")
        proof = digest(path / "proof.txt")
        if owner in records["new"]:
            before = records["new"][owner]
            require(
                (source, proof)
                == (before["source_file_sha256"], before["proof_sha256"]),
                "changed proposal",
            )
            continue
        r = history.verify(root, binary, folder, spec, owner, source, proof)
        require(r["version"] == 5, "unexpected proposal version")
        independent = response_proof.audit(path / "source.pb", path / "proof.txt")
        require(r["lower"] == independent["lower"], "independent reconstruction")
        r["audit"] = independent
        records["new"][owner] = r
        write(manifest, records)
    return records


def aggregate(records):
    totals = []
    for spec in inputs():
        name = spec["case"]
        old = records["baseline"][name]
        gains = sorted(
            [
                r
                for r in records["new"].values()
                if r["case"] == name and r["lower"] > int(spec["lower"])
            ],
            key=lambda r: r["owner"],
        )
        # Keep the published historical tree owner when scores tie.
        best = history.consolidate(spec, old, gains)
        tree = next(r for r in old if r["owner"] == spec["tree_owner"])
        require(
            tree["upper"] == best["upper"]
            and tree["UA"] == best["UA"]
            and all(
                str(tree[k]) == spec["tree_" + k]
                for k in ("work", "proof_sha256", "source_file_sha256")
            ),
            "tree owner mismatch",
        )
        for field in (
            "tree_owner",
            "tree_proof_sha256",
            "tree_source_file_sha256",
            "tree_work",
        ):
            best[field] = spec[field]
        totals.append(best)
    return totals


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("archive", type=Path)
    cli.add_argument("out", type=Path)
    cli.add_argument("binary", type=Path)
    cli.add_argument("candidates", type=Path, nargs="*")
    cli.add_argument("--check", action="store_true")
    args = cli.parse_args()
    paths = args.candidates
    if args.check:
        require(not paths and not args.out.exists(), "use an empty replay folder")
        previous = read(args.archive / "records/receipts.json")
        paths = [args.archive.parent / name for name in previous["new"]]
    result = replay(
        args.archive.resolve().parent, args.out, args.binary.resolve(), paths
    )
    path = args.out / "intervals.tsv"
    totals = aggregate(result)
    with TemporaryDirectory(dir=args.out) as temp:
        staged = Path(temp) / path.name
        table(staged, totals)
        staged.replace(path)
    if args.check:
        expected = Path(__file__).with_name("adapt_intervals.tsv").read_bytes()
        require(
            path.read_bytes()
            == expected
            == (args.archive / "records/intervals.tsv").read_bytes(),
            "record mismatch",
        )
    print("verified", digest(path), flush=True)
