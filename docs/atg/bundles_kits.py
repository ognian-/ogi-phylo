"""Reissue compact v5 and v6 d10 proof kits from the same historical source."""

import argparse
from pathlib import Path
from tempfile import TemporaryDirectory

import bundles_integer_audit
import response_proof
from bundles_ledger import INTERVALS
from construct_records import encode, history, read, require, sha, tab, table
from resume_records import inventory

PROOFS = (
    ("connect/direct-624", 5, 624, "d10-624"),
    ("connect/q-624", 5, 624, None),
    ("integer/compact", 6, 623, None),
    ("integer/w4", 6, 624, "d10-624-split"),
    ("integer/z", 6, 624, None),
)


def issue(study, binary, dest):
    roster = tab(read(Path(__file__).with_name("foundry_intervals.tsv"), INTERVALS))
    (spec,) = [r for r in roster if r["case"] == "d10"]
    (dest / "logs").mkdir(parents=True)
    records = []
    for owner, version, lower, kit in PROOFS:
        path = study / owner
        source = read(path / "source.pb", spec["lower_source_file_sha256"])
        proof = (path / "proof.txt").read_bytes()
        audit = response_proof.audit if version == 5 else bundles_integer_audit.audit
        original = audit(path / "source.pb", path / "proof.txt")
        (dest / (owner.replace("/", "_") + ".json")).write_bytes(encode(original))
        record = history.verify(
            study, binary, dest, spec, owner, sha(source), sha(proof)
        )
        records.append(record)
        require(
            record["lower"] == original["lower"] == lower
            and record["version"] == version
            and record["upper"] == int(spec["upper"]) == 629
            and record["UA"] == 0,
            owner,
        )
        if kit is None:
            continue
        folder = dest / kit
        folder.mkdir()
        (folder / "source.pb").write_bytes(source)
        (folder / "proof.txt").write_bytes(proof)
        (folder / "verify.l3").write_text(history.SCRIPT)
        (folder / "REPLAY.md").write_text(f"""# Larch3 d10 version {version} proof

From this directory use a public Larch3 build with version {version} verification.

~~~sh
sha256sum --quiet -c SHA256SUMS
larch3 --script-mode submission --script verify.l3
~~~

Require accepted=1, status=verified, lower_bound={lower}, upper_bound=629,
actual_ua=0 and globally_optimal=0. The remaining gap is {629 - lower}.
Both endpoints use unit parsimony across all topologies, fixed reference
and freely reassigned internal states.
""")
        (folder / "SHA256SUMS").write_text(
            "".join(
                f"{sha(p.read_bytes())}  {p.name}\n" for p in sorted(folder.iterdir())
            )
        )
    table(dest / "receipts.tsv", records)


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("study", type=Path)
    cli.add_argument("binary", type=Path)
    cli.add_argument("out", type=Path)
    cli.add_argument("--check", action="store_true")
    args = cli.parse_args()
    require(args.check or not args.out.exists(), "choose fresh output")
    with TemporaryDirectory(dir=args.out.parent) as tmp:
        target = Path(tmp) / "kits"
        issue(args.study.resolve(), args.binary.resolve(), target)
        if args.check:
            require(inventory(target) == inventory(args.out), "kit mismatch")
        else:
            target.rename(args.out)
