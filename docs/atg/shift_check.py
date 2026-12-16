"""Reissue every retained and new lower-bound receipt with the integrated binary."""

import argparse
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path
from tempfile import TemporaryDirectory

from construct_records import history, require, sha, tab, table
from shift_records import inputs


def replay(q, binary, jobs):
    study = q / "records/grade"
    evidence = (study / "receipts.tsv").read_bytes()
    rows = tab(evidence)
    root = q.parent
    cases = {s["case"]: s for s in inputs(root)}
    pin = sha(binary.read_bytes())
    with TemporaryDirectory() as temp:
        dest = Path(temp)
        (dest / "logs").mkdir()
        (dest / "verify.l3").write_text(history.SCRIPT)

        def verify(r):
            return history.verify(
                root,
                binary,
                dest,
                cases[r["case"]],
                r["owner"],
                r["source_file_sha256"],
                r["proof_sha256"],
            )

        with ThreadPoolExecutor(max_workers=jobs) as pool:
            checked = list(pool.map(verify, rows))
        result = dest / "replayed.tsv"
        table(result, checked)
        require(
            result.read_bytes() == evidence and sha(binary.read_bytes()) == pin,
            "changed records",
        )
    print(pin, len(checked), sha(evidence))


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("archive", type=Path)
    cli.add_argument("binary", type=Path)
    cli.add_argument("--jobs", type=int, default=2)
    args = cli.parse_args()
    replay(args.archive.resolve(), args.binary.resolve(), args.jobs)
