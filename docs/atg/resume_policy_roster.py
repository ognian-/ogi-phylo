"""Pin exact input checkpoints and prior certificate owners before online runs."""

import argparse
from pathlib import Path

from frontier_actions import digest, read, require, table
from resume_policy_plan import PLAN, seal
from survive_predict import read_rows

BASELINE = Path(__file__).with_name("shift_records_intervals.tsv")
OLD = "atg-shift.vh99z6DD"
NATURAL = "atg-construct.Ds7nvgQZ"


def keep(earlier, candidate):
    """Keep earlier owners on ties, preserving missing and zero bounds separately."""
    if candidate is None:
        return earlier
    return candidate if earlier is None or candidate[0] > earlier[0] else earlier


def checked_owner(arm, row):
    receipt = read(arm / "check.stdout")
    require(
        digest(arm / "check.stdout") == row["receipt"]
        and receipt["scope"] == "all_topologies",
        "missing prior replay",
    )
    best = None
    for entry in receipt["evidence"]:
        if entry["lower_bound"] is None:
            continue
        path = arm / "run" / entry["dir"]
        require(
            digest(path / "proof.txt") == entry["proof_sha256"]
            and digest(path / "source.pb") == entry["source_file_sha256"]
            and digest(path / "witness.pb") == entry["witness_file_sha256"],
            "prior owner",
        )
        best = keep(best, (entry["lower_bound"], path, entry["proof_sha256"]))
    require(
        (best[0] if best else None) == receipt["lower_bound"]
        and str(receipt["lower_bound"] if receipt["lower_bound"] is not None else "")
        == row["floor"],
        "prior floor",
    )
    return receipt, best


def fresh(q):
    base = q / "policy"
    roster = read_rows(base / "roster.tsv")
    hold = {r["case"]: r for r in read_rows(q / "panel/snapshots.tsv")}
    require(
        len(roster) == len(hold) == PLAN["n"]
        and set(hold) == {r["case"] for r in roster},
        "panel roster",
    )
    for r in roster:
        case = r["case"]
        h = hold[case]
        source = Path(r["source"])
        snap = Path(r["snapshot"])
        require(
            r["candidate_id"] == "hold"
            and int(r["seed"]) == PLAN["seed"]
            and digest(source) == r["source_sha"] == digest(Path(h["source"]))
            and digest(snap / "COMMIT.txt") == r["commit"]
            and digest(snap / "witness.pb") == r["literal"],
            "wrong founder",
        )
        hold_receipt, original = checked_owner(Path(h["snapshot"]).parent.parent, h)
        wide_receipt, wide = checked_owner(snap.parent.parent, r)
        require(
            all(
                p["observations_sha256"] == r["alignment"]
                and p["reference_sha256"] == r["reference"]
                for p in (hold_receipt, wide_receipt)
            )
            and int(r["admission"])
            == wide_receipt["best_checked"]["TOTAL"]
            <= hold_receipt["best_checked"]["TOTAL"],
            "changed basis",
        )
        owner = keep(original, wide)
        yield {
            "case": case,
            "source": str(source),
            "source_sha": r["source_sha"],
            "snapshot": str(snap),
            "commit": r["commit"],
            "tree": str(snap / "witness.pb"),
            "literal": r["literal"],
            "arrival": r["admission"],
            "alignment": r["alignment"],
            "reference": r["reference"],
            "lower": owner[0] if owner else "",
            "owner": str(owner[1]) if owner else "",
            "proof_sha": owner[2] if owner else "",
            "common_work": int(r["work"]) + int(h["work"]),
            "scope": "fresh",
        }


def historical(q):
    archive = q.parent
    prior = archive / OLD / "records/grade/receipts.tsv"
    require(
        digest(BASELINE)
        == "6b2815508ea542ebfa64cbbe2efe0f1cb05b8780d6b86003d1f82f9b039b8558"
        and digest(prior)
        == "16f003d015d05efc797c061786995a94a978a81f1d7e385e71908f14965ba828",
        "historical register",
    )
    receipts = {r["owner"]: r for r in read_rows(prior)}
    specs = read_rows(BASELINE)
    require(
        [r["case"] for r in specs] == [f"d{i}" for i in range(1, 11)],
        "historical owners",
    )
    for spec in specs:
        case = spec["case"]
        root = archive / NATURAL / "natural" / case
        source = root / "run/witness.pb"
        owner = archive / spec["lower_owner"]
        replay = read(root / "replay.json")
        for role, endpoint in (("lower", "lower"), ("tree", "upper")):
            item = receipts[spec[role + "_owner"]]
            path = archive / spec[role + "_owner"]
            require(
                all(
                    item[k] == spec[k]
                    for k in (
                        "case",
                        "scope",
                        "observations_sha256",
                        "reference_sha256",
                        endpoint,
                    )
                )
                and item["scope"] == "all_topologies"
                and item["proof_sha256"]
                == spec[role + "_proof_sha256"]
                == digest(path / "proof.txt")
                and item["source_file_sha256"]
                == spec[role + "_source_file_sha256"]
                == digest(path / "source.pb"),
                "historical owner drift",
            )
        best = replay["best_checked"]
        require(
            digest(source) == best["file_sha256"]
            and best["TOTAL"] == int(spec["upper"])
            and all(
                replay[k] == spec[k]
                for k in ("observations_sha256", "reference_sha256", "scope")
            ),
            "historical witness",
        )
        yield {
            "case": case,
            "source": str(source),
            "source_sha": digest(source),
            "snapshot": "",
            "commit": "",
            "tree": str(source),
            "literal": digest(source),
            "arrival": spec["upper"],
            "alignment": spec["observations_sha256"],
            "reference": spec["reference_sha256"],
            "lower": spec["lower"],
            "owner": str(owner),
            "proof_sha": spec["lower_proof_sha256"],
            "common_work": 0,
            "scope": "historical",
        }


def inputs(q, scope, check):
    seal(q)
    if scope == "fresh":
        require(
            read(q / "panel/registration.json")[str(q / "policy/plan.json")]
            == digest(q / "policy/plan.json"),
            "unregistered study",
        )
    rows = list((fresh if scope == "fresh" else historical)(q))
    base = q / "policy" / scope
    base.mkdir(exist_ok=True)
    file = base / "owners.tsv"
    table(file, rows, check=check or file.exists())
    print(
        scope, len(rows), sum(r["lower"] != "" for r in rows), digest(file), flush=True
    )
    return read_rows(file)


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("archive", type=Path)
    cli.add_argument("--check", action="store_true")
    args = cli.parse_args()
    for name in ("historical", "fresh"):
        inputs(args.archive.resolve(), name, args.check)
