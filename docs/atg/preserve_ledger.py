"""Extend a pinned historical replay with v5 packings or complete v6 integer trees."""

import argparse
import gzip
import json
import tarfile
from io import BytesIO
from pathlib import Path
from tempfile import TemporaryDirectory

import bundles_integer_audit
import response_proof
from construct_records import encode, history, prior, read, require, sha, tab, table
from resume_records import inventory

INTERVALS = "3c2cbc736d606e0585da7f62e48e7f0cf8f44dd6b24d36517330edecdc2a11d5"
RECEIPTS = "ecc007d33f7e0f18cd7fe74099307f4886dcea6b7bee08f8ebe15431a37b71a5"


def package(root, dest, row, name=None):
    folder = root / row["owner"]
    if name is None:
        name = f"{row['case']}-{row['lower']}"
    data = {
        name: read(folder / name, row[key])
        for name, key in [
            ("proof.txt", "proof_sha256"),
            ("source.pb", "source_file_sha256"),
        ]
    }
    data["verify.l3"] = history.SCRIPT.encode()
    if b" kind=f " in data["proof.txt"] or b" kind=h " in data["proof.txt"]:
        extension = " and coherent split and conditional projection (kind=f,h) support"
    elif b" kind=u " in data["proof.txt"]:
        extension = (
            " and projection-pair, triple and disjoint cycle (kind=r,t,u) support"
        )
    elif b" kind=t " in data["proof.txt"]:
        extension = " and projection-pair and triple (kind=r,t) support"
    elif b" kind=r " in data["proof.txt"]:
        extension = " and projection-pair (kind=r) support"
    else:
        extension = ""
    data["REPLAY.md"] = f"""# Verify the Larch3 {name} certificate

Use a public Larch3 binary with receipt version {row["version"]} support{extension}.

~~~sh
sha256sum --quiet -c SHA256SUMS
larch3 --script-mode submission --script verify.l3
~~~

Require accepted=1, status=verified, lower_bound={row["lower"]},
upper_bound={row["upper"]}, actual_ua={row["UA"]} and
globally_optimal={int(row["lower"] == row["upper"])}.
The score is unit parsimony across all topologies, including the fixed
reference edge and allowing free internal assignments.
""".encode()
    data["SHA256SUMS"] = "".join(
        f"{sha(v)}  {k}\n" for k, v in sorted(data.items())
    ).encode()
    with (
        gzip.GzipFile(dest / ("larch3-" + name + ".tar.gz"), "wb", mtime=0) as stream,
        tarfile.open(fileobj=stream, mode="w") as archive,
    ):
        for key, raw in sorted(data.items()):
            entry = tarfile.TarInfo(name + "/" + key)
            entry.size = len(raw)
            archive.addfile(entry, BytesIO(raw))


def select(spec, previous, candidates):
    base = previous[spec["lower_owner"]]
    tree = previous[spec["tree_owner"]]
    for owner, role in ((base, "lower"), (tree, "tree")):
        require(
            owner["case"] == spec["case"]
            and all(
                owner[k] == spec[role + "_" + k]
                for k in ("source_file_sha256", "proof_sha256")
            ),
            "prior owner mismatch",
        )
    # Keep both historical owners on ties. Resolve ties between new records by checked work.
    result = prior.consolidate(spec, previous, [])
    for r in candidates:
        prior.same_source(r, base)
        require(
            r["version"] in (5, 6) and r["lower"] <= tree["upper"], "invalid challenger"
        )
    top = min([base, *candidates], key=lambda r: (-r["lower"], r["work"], r["owner"]))
    if top["lower"] > base["lower"]:
        result.update(
            lower=top["lower"],
            gap=tree["upper"] - top["lower"],
            version=top["version"],
            improvement=top["lower"] - base["lower"],
        )
        for k in ("owner", "work", "proof_sha256", "source_file_sha256"):
            result["lower_" + k] = top[k]
    return result


def issue(t, binary, dest, owners):
    pin = sha(binary.read_bytes())
    previous = t / "release/historical"
    metadata = json.loads((previous / "replay.json").read_bytes())
    require(
        metadata["binary"] == pin
        and metadata["files"] == inventory(previous / "grade"),
        "historical integrity",
    )
    evidence = read(previous / "grade/receipts.tsv", RECEIPTS)
    require(
        read(previous / "grade/intervals.tsv", INTERVALS)
        == read(Path(__file__).with_name("bundles_intervals.tsv"), INTERVALS),
        "old interval mismatch",
    )
    roster = tab(evidence)
    for r in roster:
        for field in ("version", "UA", "work", "peak_bytes", "lower", "upper"):
            r[field] = int(r[field])
    old = {r["owner"]: r for r in roster}
    specs = {r["case"]: r for r in tab((previous / "grade/intervals.tsv").read_bytes())}
    require(
        list(specs) == history.CASES and len(old) == len(roster) == 129, "prior roster"
    )
    (dest / "logs").mkdir(parents=True)
    (dest / "verify.l3").write_text(history.SCRIPT)
    seen = set()
    for item in owners:
        case, where = item.split(",", 1)
        folder = (t / where).resolve()
        require(folder.is_relative_to(t) and case in specs, "study location")
        owner = str(folder.relative_to(t.parent))
        stem = owner.replace("/", "_")
        require(stem not in seen and owner not in old, "duplicate owner")
        seen.add(stem)
        spec = specs[case]
        row = history.verify(
            t.parent,
            binary,
            dest,
            spec,
            owner,
            spec["lower_source_file_sha256"],
            sha((folder / "proof.txt").read_bytes()),
        )
        audit = {5: response_proof.audit, 6: bundles_integer_audit.audit}[
            row["version"]
        ]
        charge = audit(folder / "source.pb", folder / "proof.txt")
        require(charge["lower"] == row["lower"], "charge replay")
        (dest / (stem + ".json")).write_bytes(encode(charge))
        roster.append(row)
    result = [
        select(s, old, [r for r in roster[len(old) :] if r["case"] == s["case"]])
        for s in specs.values()
    ]
    table(dest / "receipts.tsv", roster)
    require(
        (dest / "receipts.tsv").read_bytes().startswith(evidence), "reissued prefix"
    )
    table(dest / "intervals.tsv", result)
    for s in result:
        if s["improvement"]:
            row = next(r for r in roster if r["owner"] == s["lower_owner"])
            package(t.parent, dest, row)
    read(binary, pin)
    return {
        "binary": pin,
        "prior": INTERVALS,
        "old_receipts": RECEIPTS,
        "extra": owners,
        "changes": {s["case"]: s["lower"] for s in result if s["improvement"]},
        "files": inventory(dest),
    }


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("study", type=Path)
    cli.add_argument("dest", type=Path)
    cli.add_argument("--extra", nargs="+", help="case,relative-owner-directory")
    cli.add_argument("--check", action="store_true")
    args = cli.parse_args()
    t = args.study.resolve()
    out = args.dest.resolve()
    binary = t / "release/install/bin/larch3"
    require(
        args.check or (not out.exists() and args.extra),
        "choose fresh output with new receipts",
    )
    owners = args.extra
    if args.check:
        meta = json.loads((out / "replay.json").read_bytes())
        require(meta["files"] == inventory(out / "grade"), "archived replay changed")
        owners = meta["extra"]
    with TemporaryDirectory(dir=out.parent) as tmp:
        target = Path(tmp) / "trial"
        result = issue(t, binary, target / "grade", owners)
        if args.check:
            require(result == meta, "replay mismatch")
        else:
            (target / "replay.json").write_bytes(encode(result))
            target.rename(out)
    print(result["changes"])
