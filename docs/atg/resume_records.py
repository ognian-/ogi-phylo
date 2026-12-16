"""Reissue the 24 historical certificates, retaining the best tree and proof separately."""

import argparse
import json
import shutil
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path
from tempfile import TemporaryDirectory

import response_proof
from construct_records import encode, history, prior, read, require, sha, tab, table

PREVIOUS = "atg-shift.vh99z6DD"
INTERVALS = "6b2815508ea542ebfa64cbbe2efe0f1cb05b8780d6b86003d1f82f9b039b8558"
OWNERS = "16f003d015d05efc797c061786995a94a978a81f1d7e385e71908f14965ba828"
MANIFEST = "1afdb9bde4908a2a12e54a6c5dbfb9228692a5da85faa1539c752330e1c981ff"


def inputs(root):
    path = root / PREVIOUS / "records/grade/intervals.tsv"
    wire = read(Path(__file__).with_name("shift_records_intervals.tsv"), INTERVALS)
    require(read(path, INTERVALS) == wire, "previous ledger")
    result = {s["case"]: s for s in tab(wire)}
    require(list(result) == history.CASES, "roster")
    return result


def frozen(root, key):
    path = root / PREVIOUS / "records"
    pins = json.loads(read(path / "run.json", MANIFEST))["files"]
    file = path / key
    read(file, pins[key])
    return file


def audit(root, destination, binary, jobs, extra, cached=None):
    pin = sha(binary.read_bytes())
    specs = inputs(root)
    (destination / "logs").mkdir(parents=True)
    (destination / "verify.l3").write_text(history.SCRIPT)
    evidence = read(root / PREVIOUS / "records/grade/receipts.tsv", OWNERS)
    rows = tab(evidence)

    replays = {}
    arithmetic_by_owner = {}
    if cached:
        previous = json.loads((cached / "replay.json").read_bytes())
        grade = cached / "grade"
        require(
            previous["binary"] == pin and previous["files"] == inventory(grade),
            "changed previous replays",
        )
        shutil.copytree(grade / "logs", destination / "logs", dirs_exist_ok=True)
        for row in tab((grade / "receipts.tsv").read_bytes()):
            for k in ("lower", "upper", "UA", "version", "work", "peak_bytes"):
                row[k] = int(row[k])
            replays[row["owner"]] = row
        for row in tab((grade / "arithmetic.tsv").read_bytes()):
            row["lower"] = int(row["lower"])
            arithmetic_by_owner[row["owner"]] = row
        extra = [*previous["extra"], *extra]

    def verify(r):
        if r["owner"] in replays:
            found = replays[r["owner"]]
            require(
                all(
                    r[k] == found[k]
                    for k in ("proof_sha256", "source_file_sha256", "case")
                ),
                "stale rerun",
            )
            for k, key in (
                ("source.pb", "source_file_sha256"),
                ("proof.txt", "proof_sha256"),
            ):
                read(root / r["owner"] / k, r[key])
            return found
        return history.verify(
            root,
            binary,
            destination,
            specs[r["case"]],
            r["owner"],
            r["source_file_sha256"],
            r["proof_sha256"],
        )

    with ThreadPoolExecutor(max_workers=jobs) as pool:
        checked = list(pool.map(verify, rows))
    original = destination / "previous.tsv"
    table(original, checked)
    require(original.read_bytes() == evidence, "historical replay")
    owners = {r["owner"]: r for r in checked}
    require(len(owners) == len(rows) == 24, "owners")
    for s in specs.values():
        for role in ("tree", "lower"):
            row = owners[s[role + "_owner"]]
            require(
                row["case"] == s["case"]
                and row["proof_sha256"] == s[role + "_proof_sha256"]
                and row["source_file_sha256"] == s[role + "_source_file_sha256"],
                "owner pin",
            )

    candidates = []
    arithmetic = []
    require(len(extra) == len(set(extra)), "duplicate receipt")

    def check_item(item):
        name, owner = item.split(",", 1)
        folder = root / owner
        old = owners[specs[name]["lower_owner"]]
        row = verify(
            {
                "case": name,
                "owner": owner,
                "source_file_sha256": old["source_file_sha256"],
                "proof_sha256": sha((folder / "proof.txt").read_bytes()),
            }
        )
        prior.same_source(row, old)
        proof = arithmetic_by_owner.get(owner) or response_proof.audit(
            folder / "source.pb", folder / "proof.txt"
        )
        require(proof["lower"] == row["lower"], "charge replay")
        return row, {"owner": owner, **proof}

    with ThreadPoolExecutor(max_workers=jobs) as pool:
        for record, item in pool.map(check_item, extra):
            candidates.append(record)
            arithmetic.append(item)
    if arithmetic:
        table(destination / "arithmetic.tsv", arithmetic)
    intervals = [
        prior.consolidate(s, owners, [r for r in candidates if r["case"] == name])
        for name, s in specs.items()
    ]
    table(destination / "intervals.tsv", intervals)
    table(destination / "receipts.tsv", [*checked, *candidates])
    read(binary, pin)
    result = {
        "binary": pin,
        "historical": len(rows),
        "prior": INTERVALS,
        "extra": extra,
        "records": {r["case"]: r["lower"] for r in intervals if r["improvement"]},
    }
    print(result, flush=True)
    return result


def inventory(folder):
    return {
        str(p.relative_to(folder)): sha(p.read_bytes())
        for p in sorted(folder.rglob("*"))
        if p.is_file()
    }


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("archive", type=Path)
    cli.add_argument("binary", type=Path)
    cli.add_argument("out", type=Path)
    cli.add_argument("--jobs", type=int, default=2)
    cli.add_argument("--extra", nargs="*", default=[])
    cli.add_argument("--check", action="store_true")
    cli.add_argument(
        "--extend",
        type=Path,
        help="reuse pinned same-binary replays from a previous pass",
    )
    args = cli.parse_args()
    root = args.archive.resolve()
    binary = args.binary.resolve()
    path = args.out / "grade"
    meta = args.out / "replay.json"
    if args.check:
        evidence = json.loads(meta.read_bytes())
        require(evidence["files"] == inventory(path), "grade changed")
        with TemporaryDirectory() as work:
            fresh = Path(work) / "grade"
            record = audit(root, fresh, binary, args.jobs, evidence["extra"])
            require(evidence == dict(record, files=inventory(fresh)), "replay mismatch")
    else:
        record = audit(root, path, binary, args.jobs, args.extra, args.extend)
        meta.write_bytes(encode(dict(record, files=inventory(path))))
