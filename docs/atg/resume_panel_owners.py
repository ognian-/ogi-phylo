"""Preserve independent proof and tree owners over paired runs without reattaching artifacts."""

import argparse
from pathlib import Path

from construct_panel_donors import seal
from frontier_actions import digest, read, require, table
from resume_panel import STUDY
from survive_predict import read_rows


def owner(name, row, root, basis):
    receipt = root / "check.stdout"
    run = root / "run"
    record = read(receipt)
    require(
        digest(receipt) == row["receipt"]
        and record["scope"] == "all_topologies"
        and record["scoring"] == "unit_free_internal_fixed_reference_ua"
        and record["observations_sha256"] == basis["alignment"]
        and record["reference_sha256"] == basis["reference"],
        ("different alignment", root),
    )
    best = record["best_checked"]
    witness = run / "witness.pb"
    require(
        digest(witness) == best["file_sha256"]
        and best["TOTAL"] == int(row.get("score", basis["admission"])),
        "changed tree",
    )
    for e in record["evidence"]:
        snap = run / e["snapshot"]
        proof = run / e["dir"]
        require(
            e["proof_sha256"] == digest(proof / "proof.txt")
            and e["source_file_sha256"]
            == digest(proof / "source.pb")
            == digest(snap / "source.pb")
            and e["witness_file_sha256"]
            == digest(proof / "witness.pb")
            == digest(snap / "witness.pb")
            and e["commit_sha256"]
            == (snap / "COMMIT.txt").read_text().splitlines()[-1],
            ("changed proof", proof),
        )
    evidence = max(record["evidence"], key=lambda e: e["lower_bound"], default=None)
    score = {
        "tree_owner": name,
        "tree": best["TOTAL"],
        "tree_path": str(witness),
        "tree_sha": best["file_sha256"],
        "tree_receipt": row["receipt"],
    }
    if evidence is None:
        require(not row.get("best_lower", row.get("floor")), "missing evidence")
        return score, None
    require(
        evidence["lower_bound"] == int(row.get("best_lower", row.get("floor"))),
        "lower mismatch",
    )
    lower = {
        "proof_owner": name,
        "lower": evidence["lower_bound"],
        "proof_upper": evidence["upper_bound"],
        "proof_path": str(run / evidence["dir"] / "proof.txt"),
        "proof_sha": evidence["proof_sha256"],
        "proof_commit": evidence["commit_sha256"],
        "proof_receipt": row["receipt"],
    }
    return score, lower


def pool(q, sources):
    hold, wide, history, direct = [read_rows(p) for p in sources]
    by_case = {r["case"]: r for r in hold}
    suffix = {(r["case"], r["method"]): r for r in history + direct}
    require(len(wide) == len(by_case) == 64 and len(suffix) == 512, "panel")
    for spec in wide:
        case = spec["case"]
        runs = [
            ("hold", by_case[case], q / "panel/runs" / case / "hold"),
            ("wide", spec, Path(spec["ledger"]).parent.parent),
        ]
        runs.extend(
            (mode, suffix[case, mode], q / "active" / case / mode)
            for mode in [*STUDY["arms"], "propagate"]
        )
        checked = [owner(mode, row, path, spec) for mode, row, path in runs]
        for group, panel in (
            ("prefix", checked[:2]),
            ("registered", checked[:-1]),
            ("with_direct", checked),
        ):
            tree = min((t for t, _ in panel), key=lambda t: t["tree"])
            proof = max((p for _, p in panel if p), key=lambda p: p["lower"])
            require(
                proof["lower"] <= tree["tree"] <= proof["proof_upper"],
                "cross-run contradiction",
            )
            yield {
                "case": case,
                "group": group,
                "alignment": spec["alignment"],
                "reference": spec["reference"],
                **tree,
                **proof,
            }


def main(q, check):
    root = q / "active"
    files = [
        q / "panel/snapshots.tsv",
        q / "policy/roster.tsv",
        root / "history.tsv",
        root / "direct/history.tsv",
    ]
    rows = list(pool(q, files))
    path = root / "owners.tsv"
    table(path, rows, check=check or path.exists())
    seal(
        root / "owners.json", [Path(__file__), root / "grade.json", *files, path], check
    )
    for group in ("prefix", "registered", "with_direct"):
        panel = [r for r in rows if r["group"] == group]
        print(
            group,
            sum(r["tree"] for r in panel),
            sum(r["lower"] for r in panel),
            sum(r["tree_owner"] != r["proof_owner"] for r in panel),
        )


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("archive", type=Path)
    cli.add_argument("--check", action="store_true")
    args = cli.parse_args()
    main(args.archive.resolve(), args.check)
