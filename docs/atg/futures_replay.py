"""Recheck both endpoint owners and the new receipts with the final executable."""

import argparse
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path
from tempfile import TemporaryDirectory

from construct_records import history, require, tab, table
from preserve_ledger import package


def run(study, jobs, check):
    release = study / "release"
    grade = release / "register/grade"
    binary = release / "final/bin/larch3"
    specs = {s["case"]: s for s in tab((grade / "intervals.tsv").read_bytes())}
    owners = {r[k] for r in specs.values() for k in ("lower_owner", "tree_owner")}
    records = tab((grade / "receipts.tsv").read_bytes())
    require(len(records) >= 212 and list(specs) == history.CASES, "register coverage")
    selected = [
        r
        for r in records
        if r["owner"] in owners or r["owner"].startswith(study.name + "/")
    ]
    require(len(selected) == len(owners) + len(records) - 212, "receipt selection")
    with TemporaryDirectory() as work:
        root = Path(work)
        (root / "logs").mkdir()
        (root / "verify.l3").write_text(history.SCRIPT)

        def verify(r):
            receipt = history.verify(
                study.parent,
                binary,
                root,
                specs[r["case"]],
                r["owner"],
                r["source_file_sha256"],
                r["proof_sha256"],
            )
            require(
                {k: "" if v is None else str(v) for k, v in receipt.items()} == r,
                r["owner"],
            )
            return receipt

        with ThreadPoolExecutor(jobs) as pool:
            checked = list(pool.map(verify, selected))
        table(root / "final-replay.tsv", checked)
        owner = next(r for r in checked if r["owner"] == study.name + "/split/final")
        package(study.parent, root, owner, "d10-628-layers")
        for file in ("final-replay.tsv", "larch3-d10-628-layers.tar.gz"):
            data = (root / file).read_bytes()
            if check:
                require(data == (release / file).read_bytes(), file)
            else:
                with (release / file).open("xb") as f:
                    f.write(data)
        print(len(checked), "verified")


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("study", type=Path)
    cli.add_argument("--check", action="store_true")
    cli.add_argument("--jobs", type=int, default=3)
    args = cli.parse_args()
    run(args.study.resolve(), args.jobs, args.check)
