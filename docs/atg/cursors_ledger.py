"""Reissue all 161 receipts and compare optional new d10 certificates with the prior maximum."""

import argparse
import json
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path
from tempfile import TemporaryDirectory

from construct_records import encode, history, read, require, sha, tab, table
from preserve_ledger import bundles_integer_audit, package, response_proof, select
from resume_records import inventory

INTERVALS = "4fa8b2924131323ab00de7f98b7fa4d7f6c740a5ad7cfe485cd43036ef57702b"
RECEIPTS = "db0683ea8bbb4aba71569674a1721906f20c534697d5ae0da5961d767f76a2ca"


def issue(t, dest, jobs, extra):
    root = t.parent
    binary = t / "release/final-install/bin/larch3"
    pin = sha(binary.read_bytes())
    previous = root / "atg-alternatives.IorJGfXi/release/full/grade"
    evidence = read(previous / "receipts.tsv", RECEIPTS)
    intervals = read(previous / "intervals.tsv", INTERVALS)
    require(
        intervals
        == read(Path(__file__).with_name("alternatives_intervals.tsv"), INTERVALS),
        "published history",
    )
    specs = {r["case"]: r for r in tab(intervals)}
    records = tab(evidence)
    require(len(records) == 161 and list(specs) == history.CASES, "historical coverage")
    (dest / "logs").mkdir(parents=True)
    (dest / "verify.l3").write_text(history.SCRIPT)

    def verify(r):
        return history.verify(
            root,
            binary,
            dest,
            specs[r["case"]],
            r["owner"],
            r["source_file_sha256"],
            r["proof_sha256"],
        )

    with ThreadPoolExecutor(jobs) as pool:
        roster = list(pool.map(verify, records))
    table(dest / "previous.tsv", roster)
    require(
        (dest / "previous.tsv").read_bytes() == evidence, "historical replay changed"
    )
    owners = {r["owner"]: r for r in roster}
    require(len(owners) == len(roster), "duplicate historical owner")
    prior = specs["d10"]
    folders = [(t / key).resolve() for key in extra]
    require(len(set(folders)) == len(folders), "duplicate challenger")
    for folder in folders:
        require(folder.is_relative_to(t) and folder != t, "invalid challenger location")
        require(str(folder.relative_to(root)) not in owners, "duplicate owner")

    def challenge(folder):
        owner = str(folder.relative_to(root))
        row = verify(
            {
                "case": "d10",
                "owner": owner,
                "source_file_sha256": prior["lower_source_file_sha256"],
                "proof_sha256": sha((folder / "proof.txt").read_bytes()),
            }
        )
        charge = {5: response_proof.audit, 6: bundles_integer_audit.audit}[
            row["version"]
        ](folder / "source.pb", folder / "proof.txt")
        require(charge["lower"] == row["lower"], "charge replay")
        (dest / (owner.replace("/", "_") + ".json")).write_bytes(encode(charge))
        return row

    with ThreadPoolExecutor(jobs) as pool:
        added = list(pool.map(challenge, folders))
    result = [
        select(spec, owners, added if name == "d10" else [])
        for name, spec in specs.items()
    ]
    table(dest / "receipts.tsv", roster + added)
    require((dest / "receipts.tsv").read_bytes().startswith(evidence), "prior prefix")
    table(dest / "intervals.tsv", result)
    for r in result:
        if r["improvement"]:
            chosen = next(x for x in added if x["owner"] == r["lower_owner"])
            package(root, dest, chosen)
            for other in added:
                if (
                    other["lower"] == chosen["lower"]
                    and other["version"] != chosen["version"]
                ):
                    alternate = dest / "alternate"
                    alternate.mkdir()
                    package(root, alternate, other)
                    break
    read(binary, pin)
    return {
        "binary": pin,
        "prior": INTERVALS,
        "old_receipts": RECEIPTS,
        "extra": extra,
        "changes": {s["case"]: s["lower"] for s in result if s["improvement"]},
        "files": inventory(dest),
    }


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("study", type=Path)
    cli.add_argument("dest", type=Path)
    cli.add_argument("--jobs", type=int, default=3)
    cli.add_argument("--extra", nargs="+", default=[])
    cli.add_argument("--check", action="store_true")
    args = cli.parse_args()
    t = args.study.resolve()
    out = args.dest.resolve()
    owners = args.extra
    if args.check:
        meta = json.loads((out / "replay.json").read_bytes())
        require(meta["files"] == inventory(out / "grade"), "archive changed")
        owners = meta["extra"]
    else:
        require(not out.exists(), "choose fresh output")
    with TemporaryDirectory(dir=out.parent) as tmp:
        target = Path(tmp) / "trial"
        result = issue(t, target / "grade", args.jobs, owners)
        if args.check:
            require(result == meta, "replay mismatch")
        else:
            (target / "replay.json").write_bytes(encode(result))
            target.rename(out)
    print(result["changes"])
