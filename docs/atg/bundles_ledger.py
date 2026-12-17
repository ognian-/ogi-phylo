"""Reissue the complete foundry register and append current v5 proof owners."""

import argparse
import json
from pathlib import Path
from tempfile import TemporaryDirectory

from active_ledger import audit, inventory
from construct_records import encode, prior, read, require, tab, table

ACTIVE = "atg-foundry.uqqJNBeF"
INTERVALS = "73d661cba82b435c93e8a4fd6ef02edc86b45070c892f5b52537bbaf9dbb45fa"
RECEIPTS = "a0e548121d978816ef42581fe1ae89772a17542466935b892271f982518b4f2a"


def issue(root, dest, binary, jobs, extra):
    """Reuse the pinned 82+41 replay, then rebase improvement to the latter."""
    active = root / ACTIVE / "release/complete/grade"
    evidence = read(active / "receipts.tsv", RECEIPTS)
    roster = tab(evidence)
    require(len(roster) == 123, "receipt count")
    intervals = read(active / "intervals.tsv", INTERVALS)
    require(
        intervals == read(Path(__file__).with_name("foundry_intervals.tsv"), INTERVALS),
        "old register",
    )
    inherited = [r["case"] + "," + r["owner"] for r in roster[82:]]
    report = audit(root, dest, binary, jobs, inherited + extra)
    replay = (dest / "receipts.tsv").read_bytes()
    require(replay.startswith(evidence), "reissued receipts differ")
    rows = tab(replay)
    for r in rows:
        for k in ("lower", "upper", "UA", "version", "work"):
            r[k] = int(r[k])
    mapping = {r["owner"]: r for r in rows[:123]}
    next_table = []
    for spec in tab(intervals):
        name = spec["case"]
        for role in ("lower", "tree"):
            owner = mapping[spec[role + "_owner"]]
            require(
                owner["case"] == name
                and all(
                    owner[k] == spec[role + "_" + k]
                    for k in ("source_file_sha256", "proof_sha256")
                ),
                "wrong prior owner",
            )
        next_table.append(
            prior.consolidate(
                spec, mapping, [r for r in rows[123:] if r["case"] == name]
            )
        )
    (dest / "previous.tsv").write_bytes(evidence)
    path = dest / "intervals.tsv"
    old = tab(path.read_bytes())
    # Both baselines must choose the same current interval and witnesses.
    for a, b in zip(old, next_table, strict=True):
        require(
            all(
                a[k] == str(b[k])
                for k in ("case", "lower", "upper", "tree_owner", "lower_owner")
            ),
            "rebase",
        )
    path.unlink()
    table(path, next_table)
    return {
        **report,
        "prior": INTERVALS,
        "historical": len(roster),
        "extra": extra,
        "records": {r["case"]: r["lower"] for r in next_table if r["improvement"]},
        "files": inventory(dest),
    }


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("archive", type=Path)
    cli.add_argument("binary", type=Path)
    cli.add_argument("out", type=Path)
    cli.add_argument("--jobs", type=int, default=3)
    cli.add_argument("--extra", nargs="*", default=[])
    cli.add_argument("--check", action="store_true")
    args = cli.parse_args()
    root = args.archive.resolve()
    binary = args.binary.resolve()
    path = args.out / "grade"
    meta = args.out / "replay.json"
    args.out.parent.mkdir(parents=True, exist_ok=True)
    if args.check:
        evidence = json.loads(meta.read_bytes())
        require(evidence["files"] == inventory(path), "grade changed")
        require(
            (path / "intervals.tsv").read_bytes()
            == Path(__file__).with_name("bundles_intervals.tsv").read_bytes(),
            "published register changed",
        )
        with TemporaryDirectory() as work:
            result = issue(
                root, Path(work) / "grade", binary, args.jobs, evidence["extra"]
            )
            require(evidence == result, "changed replay")
    else:
        require(not args.out.exists(), "choose a fresh output directory")
        with TemporaryDirectory(dir=args.out.parent) as tmp:
            stage = Path(tmp) / "records"
            result = issue(root, stage / "grade", binary, args.jobs, args.extra)
            (stage / "replay.json").write_bytes(encode(result))
            stage.rename(args.out)
    print(result["records"])
