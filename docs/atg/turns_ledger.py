"""Reissue the 171 historical checks, then grade new v5/v6 proofs and archive a replay kit."""

import argparse
import json
import shutil
from concurrent.futures import ThreadPoolExecutor
from fractions import Fraction
from pathlib import Path
from tempfile import TemporaryDirectory
from typing import NamedTuple

from construct_records import encode, history, read, require, sha, tab, table
from directed_oracle import native, parse_tree
from preserve_ledger import bundles_integer_audit, package, response_proof, select
from resume_records import inventory


class Baseline(NamedTuple):
    archive: str
    intervals: str
    receipts: str
    table: str
    owners: int
    challenger_install: str = "install"


ORIGINAL = Baseline(
    archive="atg-cursors.dIplKHsI",
    intervals="bba9a2e01d96d9caab902422d6c1605b8d6f62a6aa2735a3ec15f89f2e525e70",
    receipts="92a52ecf0204265ee1fe5620b2d84c2842b30fa655a4296c647e91ebaa29bfe5",
    table="cursors_intervals.tsv",
    owners=171,
)
INTERVALS = ORIGINAL.intervals


def cached(folder, pin, evidence, out, root):
    meta = json.loads((folder / "replay.json").read_bytes())
    grade = folder / "grade"
    require(
        meta["binary"] == pin
        and meta["files"] == inventory(grade)
        and not meta["extra"],
        "changed baseline",
    )
    require((grade / "receipts.tsv").read_bytes() == evidence, "stale baseline")
    records = tab(evidence)
    for r in records:
        for field in ("version", "UA", "work", "peak_bytes", "lower", "upper"):
            r[field] = int(r[field])
        for file, key in (
            ("source.pb", "source_file_sha256"),
            ("proof.txt", "proof_sha256"),
        ):
            read(root / r["owner"] / file, r[key])
    shutil.copytree(grade / "logs", out / "logs", dirs_exist_ok=True)
    return records


def charge(row):
    return sum(
        Fraction(
            int(row["hybrid_" + name + "numerator"]),
            int(row["hybrid_" + name + "denominator"]),
        )
        for name in ("", "extra_")
    )


def grade_tree(folder, case, spec, verify):
    """Keep the original global proof owner while independently validating a replacement literal."""
    data = native(folder / "source.pb")
    _, _, _, total, ua = parse_tree(data, literal=True)
    require(
        folder.name == f"{case}-{total}" and total < int(spec["upper"]), "tree claim"
    )
    row = verify(
        {
            "case": case,
            "owner": str(folder.relative_to(folder.parents[2])),
            "source_file_sha256": sha((folder / "source.pb").read_bytes()),
            "proof_sha256": sha((folder / "proof.txt").read_bytes()),
        }
    )
    require(
        row["upper"] == total
        and row["UA"] == ua
        and row["lower"] <= int(spec["lower"]),
        "literal mismatch",
    )
    return row


def run(study, out, jobs, extra, reuse, baseline=ORIGINAL):
    root = study.parent
    binary = study / "release/install/bin/larch3"
    pin = sha(binary.read_bytes())
    previous = root / baseline.archive / "release/register/grade"
    evidence = read(previous / "receipts.tsv", baseline.receipts)
    intervals = read(previous / "intervals.tsv", baseline.intervals)
    require(
        intervals == read(Path(__file__).with_name(baseline.table), baseline.intervals),
        "historical table",
    )
    specs = {s["case"]: s for s in tab(intervals)}
    records = tab(evidence)
    require(
        len(records) == baseline.owners and list(specs) == history.CASES,
        "historical coverage",
    )
    (out / "logs").mkdir(parents=True)
    (out / "verify.l3").write_text(history.SCRIPT)

    def verify(r):
        return history.verify(
            root,
            binary,
            out,
            specs[r["case"]],
            r["owner"],
            r["source_file_sha256"],
            r["proof_sha256"],
        )

    if reuse:
        roster = cached(reuse, pin, evidence, out, root)
    else:
        with ThreadPoolExecutor(jobs) as pool:
            roster = list(pool.map(verify, records))
    table(out / "previous.tsv", roster)
    require(
        (out / "previous.tsv").read_bytes() == evidence, "historical replay changed"
    )
    old = {r["owner"]: r for r in roster}
    require(len(old) == baseline.owners, "duplicate owner")
    # A new primitive can require a newer verifier. Preserve the prior
    # binary and byte-for-byte historical billing, pin both installations.
    read(binary, pin)
    if extra and baseline.challenger_install != "install":
        binary = study / "release" / baseline.challenger_install / "bin/larch3"
        challenger_pin = sha(binary.read_bytes())
    else:
        challenger_pin = pin
    folders = [(study / key).resolve() for key in extra]
    require(
        all(p.is_relative_to(study) and p != study for p in folders),
        "invalid challenger location",
    )
    stems = [p.relative_to(root).as_posix().replace("/", "_") for p in folders]
    require(len(set(stems)) == len(folders), "duplicate challenger")

    def challenge(folder):
        owner = str(folder.relative_to(root))
        if folder.parent == study / "trees":
            case = folder.name.split("-")[0]
            return grade_tree(folder, case, specs[case], verify)
        r = verify(
            {
                "case": "d10",
                "owner": owner,
                "source_file_sha256": specs["d10"]["lower_source_file_sha256"],
                "proof_sha256": sha((folder / "proof.txt").read_bytes()),
            }
        )
        audit = {5: response_proof.audit, 6: bundles_integer_audit.audit}[r["version"]]
        a = audit(folder / "source.pb", folder / "proof.txt")
        require(r["lower"] == a["lower"], "charge replay")
        (out / (owner.replace("/", "_") + ".json")).write_bytes(encode(a))
        return r

    with ThreadPoolExecutor(jobs) as pool:
        added = list(pool.map(challenge, folders))
    bounds = [r for r in added if Path(r["owner"]).parent.name != "trees"]
    rows = [
        select(spec, old, bounds if name == "d10" else [])
        for name, spec in specs.items()
    ]
    trees = {}
    for row in rows:
        name = row["case"]
        replacements = [
            r for r in added if r["case"] == name and r["upper"] < row["upper"]
        ]
        if not replacements:
            continue
        top = min(replacements, key=lambda r: (r["upper"], r["work"], r["owner"]))
        require(row["lower"] <= top["upper"], "inconsistent independent endpoints")
        for field in ("owner", "work", "proof_sha256", "source_file_sha256"):
            row["tree_" + field] = top[field]
        row.update(upper=top["upper"], gap=top["upper"] - row["lower"], UA=top["UA"])
        trees[name] = row["upper"]
        package(root, out, top, f"{name}-tree-{row['upper']}")
    table(out / "receipts.tsv", roster + added)
    table(out / "intervals.tsv", rows)
    require((out / "receipts.tsv").read_bytes().startswith(evidence), "prior prefix")
    best = rows[-1]
    require(best["case"] == "d10", "d10 record")
    if best["improvement"]:
        package(root, out, next(r for r in added if r["owner"] == best["lower_owner"]))
    fractional = [r for r in bounds if r["version"] == 5]
    if fractional:
        top = min(fractional, key=lambda r: (-charge(r), r["work"], r["owner"]))
        (out / "packing").mkdir()
        package(root, out / "packing", top)
        (out / "packing/selection.json").write_bytes(
            encode({"owner": top["owner"], "charge": str(charge(top))})
        )
    read(binary, challenger_pin)
    return {
        "binary": pin,
        **({"challenger": challenger_pin} if challenger_pin != pin else {}),
        "prior": baseline.intervals,
        "old_receipts": baseline.receipts,
        "extra": extra,
        **({"trees": trees} if trees else {}),
        "changes": {s["case"]: s["lower"] for s in rows if s["improvement"]},
        "files": inventory(out),
    }


def main(baseline=ORIGINAL, description=__doc__):
    cli = argparse.ArgumentParser(description=description)
    cli.add_argument("study", type=Path)
    cli.add_argument("dest", type=Path)
    cli.add_argument("--jobs", type=int, default=3)
    cli.add_argument("--extra", nargs="+", default=[])
    group = cli.add_mutually_exclusive_group()
    group.add_argument(
        "--reuse", type=Path, help="reuse pinned baseline only during acquisition"
    )
    group.add_argument(
        "--check",
        action="store_true",
        help="fresh native replays including historical baseline",
    )
    args = cli.parse_args()
    out = args.dest.resolve()
    keys = args.extra
    if args.check:
        meta = json.loads((out / "replay.json").read_bytes())
        require(meta["files"] == inventory(out / "grade"), "archive changed")
        keys = meta["extra"]
    else:
        require(not out.exists(), "choose fresh output")
    with TemporaryDirectory(dir=out.parent) as tmp:
        target = Path(tmp) / "trial"
        result = run(
            args.study.resolve(),
            target / "grade",
            args.jobs,
            keys,
            args.reuse,
            baseline,
        )
        if args.check:
            require(result == meta, "replay mismatch")
        else:
            (target / "replay.json").write_bytes(encode(result))
            target.rename(out)
    print(result["changes"])


if __name__ == "__main__":
    main()
