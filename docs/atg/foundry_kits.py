"""Rebind d7 to the verified optimal tree and issue standalone native replay kits."""

import argparse
from pathlib import Path
from tempfile import TemporaryDirectory

import response_proof
from construct_records import encode, history, read, require, sha, tab, table
from foundry_growth_parity import audit as check_threshold
from foundry_ledger import INTERVALS
from reach_optima import bind
from resume_records import inventory

REPLAY = """# Standalone Larch3 receipt for {case}

Run in this directory with a public Larch3 build at ed43753 or later.

~~~sh
sha256sum --quiet -c SHA256SUMS
larch3 --script-mode submission --script verify.l3
~~~

Require verified status, accepted=1, lower_bound={lower}, upper_bound={upper},
actual_ua=0 and globally_optimal={optimal}. This is a fixed-reference,
free-internal-state unit parsimony result over all topologies.
{note}
"""


def issue(study, binary, dest):
    specs = tab(read(Path(__file__).with_name("active_intervals.tsv"), INTERVALS))
    (dest / "logs").mkdir(parents=True)
    (dest / "verify.l3").write_text(history.SCRIPT)
    records = []
    for name, folder, kit in (
        ("d7", "growth/threshold-orbit-paid", None),
        ("d7", "growth/threshold-paid", "d7-4247"),
        ("d10", "parity/join-622", None),
        ("d10", "parity/grow-622", "d10-622"),
    ):
        spec = next(r for r in specs if r["case"] == name)
        base = study / folder
        source = read(base / "source.pb", spec["lower_source_file_sha256"])
        proof = (base / "proof.txt").read_bytes()
        audit = check_threshold if name == "d7" else response_proof.audit
        expected = 4247 if name == "d7" else 622
        grade = history.verify(
            study, binary, dest, spec, folder, sha(source), sha(proof)
        )
        original = audit(base / "source.pb", base / "proof.txt")
        require(grade["lower"] == original["lower"] == expected, "initial claim")
        records.append(grade)
        if kit is None:
            continue
        if name == "d7":
            owner = study.parent / spec["tree_owner"]
            source = read(owner / "source.pb", spec["tree_source_file_sha256"])
            proof = bind(proof, read(owner / "proof.txt", spec["tree_proof_sha256"]))
            note = (
                "The binary residue threshold test is required. The lower proof "
                "was independently rediscovered. The tree is the existing record."
            )
        else:
            note = "An improvement in the global lower bound leaves a gap of seven."
        path = dest / kit
        path.mkdir()
        (path / "source.pb").write_bytes(source)
        (path / "proof.txt").write_bytes(proof)
        (path / "verify.l3").write_text(history.SCRIPT)
        grade = history.verify(dest, binary, dest, spec, kit, sha(source), sha(proof))
        records.append(grade)
        require(
            grade["lower"] == expected
            and grade["upper"] == int(spec["upper"])
            and grade["UA"] == 0,
            "wrong endpoints",
        )
        final = audit(path / "source.pb", path / "proof.txt")
        require({**original, "sha256": sha(proof)} == final, "changed arithmetic")
        (dest / (kit + ".json")).write_bytes(encode(final))
        (path / "REPLAY.md").write_text(
            REPLAY.format(
                case=name,
                lower=expected,
                upper=grade["upper"],
                optimal=int(expected == grade["upper"]),
                note=note,
            )
        )
        sums = "".join(
            f"{sha(p.read_bytes())}  {p.name}\n" for p in sorted(path.iterdir())
        )
        (path / "SHA256SUMS").write_text(sums)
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
            require(inventory(target) == inventory(args.out), "changed kits")
        else:
            target.rename(args.out)
