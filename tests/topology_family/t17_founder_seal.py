"""Seal all anonymous slots before any T17 third-choice scan."""

from argparse import ArgumentParser
from pathlib import Path

from a15_founder import check
from a15_founder_native import digest, read
from t16_founder_predict import check_lock
from t17_founder_starts import FIT, FOLDERS, PROTOCOL, assignments, lock


def attest(out, create=False):
    check(lock(out) == (out / "assignment.sha256").read_text(), "assignment or inputs changed")
    for slot in FOLDERS:
        folder = out / slot
        if create:
            check(not (folder / "orders.tsv").exists(), "labels already present")
        check((digest(folder / "weights.json"), digest(folder / "precommit.txt")) == (FIT, PROTOCOL),
              "changed weights or protocol")
        check_lock(folder)
    files = ("assignment.sha256", *(k + "/forecast.sha256" for k in FOLDERS))
    stamp = out / "forecast.sha256"
    if create:
        check(not stamp.exists(), "use a fresh directory")
        stamp.write_text(assignments(out, files))
    check(stamp.read_text() == assignments(out, files), "forecast lock failed")


if __name__ == "__main__":
    p = ArgumentParser(description=__doc__)
    p.add_argument("out", type=Path)
    p.add_argument("--check", action="store_true")
    args = p.parse_args()
    attest(args.out, not args.check)
    if args.check:
        for name in ("parent-history.tsv", "warm-parent-history.tsv"):
            for record in read(args.out / name):
                check(digest(args.out / record["path"]) == record["sha256"], "parent witness changed")
