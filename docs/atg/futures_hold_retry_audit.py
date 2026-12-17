"""Offline byte audit for all independently verified copies, without invoking search."""

from pathlib import Path

from alternatives_rights import read_rows, verify_pins
from construct_panel_donors import seal
from frontier_actions import digest, read, require
from futures_hold_retry import cli, fields
from stitches_rights import save

DROP = (
    b"topology_certify_structural_",
    b"topology_certify_weight_",
    b"topology_certify_reprice",
)


def validate(original, reduced):
    old = original.splitlines(keepends=True)
    new = reduced.splitlines(keepends=True)
    before, after = [
        fields(blob[0].decode(), "topology_certify") for blob in (old, new)
    ]
    require(before.keys() == after.keys(), "header names")
    switched = [k for k in before if before[k] != after[k]]
    for key in switched:
        require(
            key.startswith(("structural_", "weight_", "weighted_"))
            or key == "reprice_rows",
            "independent claim modified",
        )
        require(
            after[key] == ("1" if key.endswith("denominator") else "0"), "bank value"
        )
    kept = [line for line in old[1:] if not line.startswith(DROP)]
    require(new[1:] == kept, "independent row modified")
    return before, len(switched), len(old) - len(new)


def run(archive, check):
    root = archive / "hold/retry"
    base = root / "project"
    verify_pins(base / "project.json")
    verify_pins(root / "ready.json")
    pins = []
    records = []
    raw = {
        (r["group"], r["case"], r["policy"], r["phase"]): r
        for r in read_rows(root / "attempts.tsv")
        if int(r["attempts"])
    }
    for r in read_rows(base / "receipts.tsv"):
        key = r["group"], r["case"], r["policy"], r["phase"]
        previous = raw.pop(key)
        path = Path(r["proof"])
        source = Path(r["original"])
        require(
            source / "proof.txt" != path
            and digest(source / "proof.txt") == r["original_pin"]
            and digest(path) == r["issued_sha"],
            "receipt identity",
        )
        for fname in ("source.pb", "witness.pb", "verify.l3"):
            copy = path.parent / fname
            require(
                digest(copy) == digest(source / fname), "native replay inputs changed"
            )
            pins.append(copy)
        claim, n, removed = validate(
            (source / "proof.txt").read_bytes(), path.read_bytes()
        )
        log = Path(r["receipt"])
        cmd = read(log.with_name("verify.json"))
        require(
            cmd["returncode"] == 0
            and cmd["argv"][-5:]
            == [
                str(archive / "release/final/bin/larch3"),
                "--script-mode",
                "submission",
                "--script",
                "verify.l3",
            ],
            "native verification",
        )
        response = fields(log.read_text().splitlines()[-1], "topology_verify")
        require(
            digest(log) == r["pin"]
            and response["status"] == "verified"
            and response["lower_bound"]
            == claim["lower_bound"]
            == previous["claim"]
            == r["bound"]
            and response["upper_bound"] == claim["upper_bound"]
            and int(response["work"]) <= int(r["grant"]) == 1_000_000,
            "independent endpoint",
        )
        pins.extend([source / "proof.txt", path, log, log.with_name("verify.json")])
        records.append(
            {
                **{k: r[k] for k in ("group", "case", "policy", "phase")},
                "header_changes": n,
                "rows_removed": removed,
                "original_bytes": r["size"],
                "projected_bytes": r["issued"],
                "full_work": previous["work"],
                "projected_work": r["work"],
                "full_success": previous["verified"],
                "projected_success": r["verified"],
                "claim": claim["lower_bound"],
                "upper": claim["upper_bound"],
            }
        )
    require(not raw, "unmatched unprojected receipts")
    dest = base / "audit.tsv"
    save(dest, records, check)
    seal(
        base / "audit.json",
        [
            Path(__file__).resolve(),
            base / "project.json",
            root / "ready.json",
            dest,
            *pins,
        ],
        check,
    )


if __name__ == "__main__":
    args = cli().parse_args()
    run(args.archive.resolve(), args.check)
