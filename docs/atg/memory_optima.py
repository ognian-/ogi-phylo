"""Issue and verify six self-contained globally optimal source receipts."""

import argparse
from pathlib import Path
from tempfile import TemporaryDirectory

import response_proof
from construct_records import history, read, require, sha, tab, table
from memory_ledger import INTERVALS
from reach_optima import bind
from resume_records import inventory


def issue(study, binary, out):
    specs = tab(read(Path(__file__).with_name("reach_intervals.tsv"), INTERVALS))
    inputs = {
        "d2": "growth/main/d2",
        "d5": None,
        "d6": "exchange/autonomous/d6",
        "d7": "archive/cold",
        "d8": "parity/d8-wide",
        "d9": None,
    }
    (out / "logs").mkdir(parents=True)
    records = []
    for spec in specs:
        name = spec["case"]
        if name not in inputs:
            continue
        tree = study.parent / spec["tree_owner"]
        source = read(tree / "source.pb", spec["tree_source_file_sha256"])
        prior = read(tree / "proof.txt", spec["tree_proof_sha256"])
        folder = inputs[name]
        raw = (study / folder / "proof.txt").read_bytes() if folder else prior
        proof = bind(raw, prior) if raw != prior else prior
        case = out / name
        case.mkdir()
        (case / "source.pb").write_bytes(source)
        (case / "proof.txt").write_bytes(proof)
        (case / "verify.l3").write_text(history.SCRIPT)
        grade = history.verify(out, binary, out, spec, name, sha(source), sha(proof))
        require(
            grade["lower"] == grade["upper"] == int(spec["upper"]) and grade["UA"] == 0,
            "unclosed",
        )
        if grade["version"] == 5:
            require(
                response_proof.audit(case / "source.pb", case / "proof.txt")["lower"]
                == grade["upper"],
                "charge replay",
            )
        records.append(
            dict(grade, incoming_sha256=sha(raw), tree_owner=spec["tree_owner"])
        )
    require(list(inputs) == [r["case"] for r in records], "optimal roster")
    table(out / "receipts.tsv", records)


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("study", type=Path)
    cli.add_argument("binary", type=Path)
    cli.add_argument("out", type=Path)
    cli.add_argument("--check", action="store_true")
    args = cli.parse_args()
    require(args.check or not args.out.exists(), "choose a fresh output directory")
    args.out.parent.mkdir(parents=True, exist_ok=True)
    with TemporaryDirectory(dir=args.out.parent) as tmp:
        dest = Path(tmp) / "optima"
        issue(args.study.resolve(), args.binary.resolve(), dest)
        if args.check:
            require(
                inventory(dest) == inventory(args.out), "changed standalone receipts"
            )
        else:
            dest.rename(args.out)
