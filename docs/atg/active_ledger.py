"""Recheck the 82 prior owners before grading the active-bank nominations."""

import argparse
import json
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path
from tempfile import TemporaryDirectory

import response_proof
from construct_records import encode, history, prior, read, require, sha, tab, table
from resume_records import inventory

PREVIOUS = "atg-memory.Vqv2L2c4"
INTERVALS = "1663a3baaa760465e463c3a56585f0bfd55db9a8a30afc535c0cc5ab7b556973"
RECEIPTS = "5ee69cb70cb7c2f094371684fce9fc9777bd238edc299f08c8d2d2fa7672f682"


def audit(root, destination, binary, jobs, extra):
    pin = sha(binary.read_bytes())
    original = root / PREVIOUS / "release/records/grade"
    paper = read(Path(__file__).with_name("memory_intervals.tsv"), INTERVALS)
    require(
        read(original / "intervals.tsv", INTERVALS) == paper, "prior intervals changed"
    )
    specs = {r["case"]: r for r in tab(paper)}
    require(list(specs) == history.CASES, "wrong identities")
    evidence = read(original / "receipts.tsv", RECEIPTS)
    rows = tab(evidence)
    n = len(rows)
    require(n == 82, "prior roster")
    (destination / "logs").mkdir(parents=True)
    (destination / "verify.l3").write_text(history.SCRIPT)
    owners = {r["owner"] for r in rows}
    stems = {o.replace("/", "_") for o in owners}
    require(len(stems) == len(owners) == n, "duplicate historical owner")
    for item in extra:
        name, owner = item.split(",", 1)
        require(
            name in specs
            and owner.replace("/", "_") not in stems
            and str(Path(owner)) == owner
            and owner != "."
            and not Path(owner).is_absolute()
            and ".." not in Path(owner).parts,
            "unknown case or invalid owner",
        )
        require((root / owner).resolve().is_relative_to(root), "archive escape")
        stems.add(owner.replace("/", "_"))
        rows.append(
            {
                "case": name,
                "owner": owner,
                "source_file_sha256": specs[name]["lower_source_file_sha256"],
                "proof_sha256": sha((root / owner / "proof.txt").read_bytes()),
            }
        )

    def replay(r):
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
        checked = list(pool.map(replay, rows))
    require(len(checked) == len(stems), "replay inventory")
    old = destination / "previous.tsv"
    table(old, checked[:n])
    require(old.read_bytes() == evidence, "prior native replay changed")
    previous = {r["owner"]: r for r in checked[:n]}
    for s in specs.values():
        for role in ("tree", "lower"):
            owner = previous[s[role + "_owner"]]
            require(
                owner["case"] == s["case"]
                and all(
                    owner[k] == s[role + "_" + k]
                    for k in ("proof_sha256", "source_file_sha256")
                ),
                "wrong endpoint identity",
            )
    arithmetic = []
    for r in checked[n:]:
        before = previous[specs[r["case"]]["lower_owner"]]
        prior.same_source(r, before)
        folder = root / r["owner"]
        proof = response_proof.audit(folder / "source.pb", folder / "proof.txt")
        require(proof["lower"] == r["lower"], "charge replay")
        arithmetic.append({"owner": r["owner"], **proof})
    if arithmetic:
        table(destination / "arithmetic.tsv", arithmetic)
    intervals = [
        prior.consolidate(s, previous, [r for r in checked[n:] if r["case"] == name])
        for name, s in specs.items()
    ]
    table(destination / "receipts.tsv", checked)
    table(destination / "intervals.tsv", intervals)
    for old_spec, current in zip(specs.values(), intervals, strict=True):
        require(
            int(current["lower"]) >= int(old_spec["lower"])
            and current["tree_owner"] == old_spec["tree_owner"]
            and int(current["upper"]) == int(old_spec["upper"]),
            "historical endpoint regression",
        )
    read(binary, pin)
    return {
        "binary": pin,
        "prior": INTERVALS,
        "historical": n,
        "extra": extra,
        "files": inventory(destination),
        "records": {r["case"]: r["lower"] for r in intervals if r["improvement"]},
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
            == Path(__file__).with_name("active_intervals.tsv").read_bytes(),
            "published register changed",
        )
        with TemporaryDirectory() as work:
            result = audit(
                root, Path(work) / "grade", binary, args.jobs, evidence["extra"]
            )
            require(evidence == result, "changed replay")
    else:
        require(not args.out.exists(), "choose a fresh output directory")
        with TemporaryDirectory(dir=args.out.parent) as tmp:
            stage = Path(tmp) / "records"
            result = audit(root, stage / "grade", binary, args.jobs, args.extra)
            (stage / "replay.json").write_bytes(encode(result))
            stage.rename(args.out)
    print(result["records"])
