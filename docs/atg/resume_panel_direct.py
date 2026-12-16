"""Exploratory control buying the same strict search directly on the original incumbent."""

import argparse
from pathlib import Path

from construct_panel_donors import lanes, propose, seal
from frontier_actions import digest, require, table
from geo_actions import affinity
from response_schedule import save
from resume_panel_audit import audit, inputs
from resume_panel_runs import dispatch
from survive_predict import read_rows

MODE = "propagate"


def one(q, spec, hold, physical, cpu, check):
    root = q / "active/direct"
    exe = q / "active-build/install/bin/larch3"
    probe = propose(
        (
            {
                **spec,
                "sha256": spec["literal"],
                "job4": spec["admission"],
                "kind": hold["kind"],
                "shape": spec["literal"],
            },
            MODE,
        ),
        root / "quotes",
        exe,
        cpu,
        check,
    )
    if physical:
        require(
            spec["literal"] == physical["source"]
            and physical["terminal"] == probe["terminal"]
            and physical["work"] == probe["work"]
            and (probe["donor_sha256"] or spec["literal"]) == physical["digest"],
            "standalone drift",
        )
    else:
        require(
            hold["kind"] == "ternary" and probe["status"] == "skip",
            "unavailable incumbent",
        )
    quote = {
        **probe,
        "sha": probe["donor_sha256"],
        "price": probe["terminal"],
        "single": probe["work"],
        "source": str(Path(spec["snapshot"]) / "witness.pb"),
    }
    calls = dispatch(q, spec, MODE, cpu, check)
    return {
        **audit(q, spec, MODE, {MODE: quote}, hold, calls),
        "eligible": int(physical is not None),
        "quote_cpu": probe["proposal_cpu"],
    }


def main(q, cpus, check):
    roster, hold, _ = inputs(q)
    root = q / "active/direct"
    root.mkdir(exist_ok=True)
    physical = q / "temporal/physical.tsv"
    prior = {
        r["case"]: r
        for r in read_rows(physical)
        if r["arm"] == "initial" and r["policy"] == MODE
    }
    save(
        root / "plan.json",
        {
            "scope": "Post hoc. Same strict job as active from the original incumbent instead of first installing a neutral. Include the unsupported ternary as a skip and report supported subset separately. Match remaining schedule and retain both verified owners."
        },
        check,
    )
    seal(
        root / "launch.json",
        [
            Path(__file__),
            Path(__file__).with_name("resume_panel_audit.py"),
            root / "plan.json",
            q / "active/launch.json",
            physical,
        ],
        check,
    )
    rows = lanes(
        roster,
        cpus,
        lambda spec, cpu: one(
            q, spec, hold[spec["case"]], prior.get(spec["case"]), cpu, check
        ),
    )
    path = root / "history.tsv"
    table(path, rows, check=check or path.exists())
    print(path, len(rows), digest(path))


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("archive", type=Path)
    cli.add_argument("--cpus", required=True)
    cli.add_argument("--check", action="store_true")
    args = cli.parse_args()
    main(args.archive.resolve(), affinity(args.cpus), args.check)
