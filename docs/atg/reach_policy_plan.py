"""Pin previous global records and exact matched controls for online regional jobs."""

import argparse
from pathlib import Path

from frontier_actions import digest, read, require, table, write
from resume_policy_plan import PLAN as PREVIOUS_PLAN
from resume_policy_run import PROOF, VERIFY
from survive_predict import read_rows

HERE = Path(__file__).resolve().parent
OLD = "atg-resume.GAZBbePV"
PRIOR = "4c0d823e50fb43181a82a097814a49dec4555f87c6efbe5b68f79fd229d3aff4"
FIXED = {
    "final/records/grade/receipts.tsv": "bf84cb2dc5825be06dce64c927a2d87aa3a34e9276a7cc46f40c4581c45b221f",
    "final/records/grade/intervals.tsv": PRIOR,
    "policy/historical/history.tsv": "5082e51af149f9c451a290da62514dbc5145c3509071b2276af246f54fd12e14",
    "policy/historical/owners.tsv": "be55fb19df8603443f9ca4bbe842d19bdf0454bb5c5684500533dd8eb780b376",
    "policy/historical/jobs.tsv": "db5feb32201b6422367d23644404336a7288bb044ddc0fb572f62ca20c1765e0",
}
ARMS = {"base": [], "regions": ["--online-regions"], "release": ["--online-release"]}
CASES = [f"d{i}" for i in range(1, 11)]
PANELS = {
    "main": {"cases": CASES, "slice": 2, "rounds": 8, "cap": 512_000_000},
    "tight": {"cases": ["d2", "d5", "d10"], "slice": 2, "rounds": 8, "cap": 48_000_000},
    "single": {"cases": ["d1", "d4"], "slice": 1, "rounds": 8, "cap": 512_000_000},
}
PLAN = {
    "arms": ARMS,
    "panels": PANELS,
    "schedule": PREVIOUS_PLAN["schedules"]["resume"],
    "seed": PREVIOUS_PLAN["search_seed"],
    "seconds": 240,
    "search_seconds": 60,
    "proof_work": PROOF,
    "verify_work": VERIFY,
    "unit": "Paired historical dataset and incumbent. Every arm restarts on the same checked literal.",
    "primary": "Compare admitted regional and exchange jobs, work used, checked terminal tree and retained proof floor on all ten early stoppers. Match lifetime work, proof, verifier, seeds and cadence. Also compare the first six base jobs with the earlier schedule.",
    "supplements": "Probe smaller allowances on three small datasets and the one-job cadence on the two previous profile stops.",
    "accounting": "Measure all native counters, overshoots, search and run elapsed time, stop reasons and offers. Keep failed attempts. Track the best checked literal and independently verified global proof at every release. Prior work outside the allowance. External replay CPU separate.",
}


def owners(archive):
    old = archive.parent / OLD
    for name, pin in FIXED.items():
        require(digest(old / name) == pin, ("previous archive", name))
    local = HERE / "resume_records_intervals.tsv"
    require(digest(local) == PRIOR, "changed register")
    lower = {r["owner"]: r for r in read_rows(old / "final/records/grade/receipts.tsv")}
    sources = {r["case"]: r for r in read_rows(old / "policy/historical/owners.tsv")}
    specs = read_rows(local)
    require(
        len(lower) == 36 and len(sources) == 10 and [r["case"] for r in specs] == CASES,
        "roster",
    )
    for spec in specs:
        case = spec["case"]
        r = sources[case]
        require(
            r["tree"] == r["source"]
            and digest(Path(r["source"])) == r["literal"] == r["source_sha"]
            and r["arrival"] == spec["upper"]
            and r["lower"] == spec["previous_lower"]
            and r["alignment"] == spec["observations_sha256"]
            and r["reference"] == spec["reference_sha256"]
            and spec["scope"] == "all_topologies"
            and spec["scoring"] == "unit_free_internal_fixed_reference_ua"
            and int(spec["upper"]) - int(spec["lower"]) == int(spec["gap"]) >= 0,
            ("record", case),
        )
        for role, endpoint in (("lower", "lower"), ("tree", "upper")):
            item = lower[spec[role + "_owner"]]
            path = archive.parent / item["owner"]
            require(
                all(
                    item[k] == spec[k]
                    for k in (
                        "case",
                        "scope",
                        "scoring",
                        "observations_sha256",
                        "reference_sha256",
                        endpoint,
                    )
                )
                and item["source_file_sha256"]
                == spec[role + "_source_file_sha256"]
                == digest(path / "source.pb")
                and item["proof_sha256"]
                == spec[role + "_proof_sha256"]
                == digest(path / "proof.txt"),
                ("owner", case, role),
            )
        yield {
            **r,
            "lower": spec["lower"],
            "owner": str(archive.parent / spec["lower_owner"]),
            "proof_sha": spec["lower_proof_sha256"],
            "previous_lower": spec["previous_lower"],
        }


def seal(archive, check):
    root = archive / "policy"
    if not check:
        root.mkdir(exist_ok=True, parents=True)
    records = list(owners(archive))
    path = root / "owners.tsv"
    table(path, records, check=check or path.exists())
    record = {
        **PLAN,
        "owners_sha256": digest(path),
        "script_sha256": digest(Path(__file__)),
        "prior_archive": OLD,
        "prior_sha256": FIXED,
    }
    lock = root / "plan.json"
    if not check and not lock.exists():
        write(lock, record)
    require(read(lock) == record, "changed plan")
    print("sealed", digest(lock), len(records), flush=True)
    return {r["case"]: r for r in records}


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("archive", type=Path)
    cli.add_argument("--check", action="store_true")
    args = cli.parse_args()
    seal(args.archive.resolve(), args.check)
