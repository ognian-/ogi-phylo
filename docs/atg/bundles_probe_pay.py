"""Purchase both and each donor on the same job-two prefix and verify every receipt."""

import argparse
from pathlib import Path
from unittest.mock import patch

import foundry_panel_runs as runs
from bundles_panel_starts import audit, install
from construct_panel_donors import seal
from directed_oracle import native
from frontier_actions import digest, ledger, require, table
from geo_actions import affinity
from memory_panel_runs import lanes
from reach_panel_runs import pin
from reach_policy_language import grammar
from survive_predict import read_rows

ARMS = {"both": (1, 2), "left": (1,), "right": (2,)}
SCHEDULE = (("step2", 2), ("tail4", 4))


def pay(root, out, spec, prefix, r, arm, cpu, check):
    parent = r["parent"]
    case = spec["case"]
    start = Path(prefix["snapshot"])
    require(
        digest(start / "COMMIT.txt") == prefix["end_pin"]
        and digest(start / "witness.pb") == prefix["literal"]
        and int(prefix["score"]) == int(r["job2"]),
        "wrong prefix",
    )
    now = {
        **spec,
        "snapshot": str(start),
        "commit": prefix["end_pin"],
        "literal": prefix["literal"],
        "admission": int(prefix["score"]),
    }
    results = []
    for name, count in SCHEDULE:
        folder = out / "branches" / case / parent / arm / name
        ids = ARMS[arm] if name == "step2" else ()
        donors = [Path(r[f"file{i}"]) for i in ids]
        for i, path in zip(ids, donors, strict=True):
            require(digest(path) == r[f"sha{i}"], "wrong offer")
        entry, current, _ = runs.execute(
            root, now, folder, 0, 5000000, count, donors, cpu, check
        )
        item, cp, jobs, endpoint = audit(folder, spec, Path(now["snapshot"]))
        require(
            item["before"] == now["admission"]
            and endpoint == Path(current["snapshot"]),
            "wrong import",
        )
        commits = [
            e
            for e in ledger(folder / "run")
            if e["event"] == "commit" and e["reason"] == "donor"
        ]
        require(len(commits) == len(ids), "missing donor")
        accepted = 0
        for j, (i, event) in enumerate(zip(ids, commits, strict=True)):
            kind = "left" if i == 1 else arm
            path = folder / "run" / event["snapshot"]
            require(
                digest(folder / "run" / f"donor-{j:06}.pb") == r[f"sha{i}"],
                "changed donor",
            )
            require(
                int(r[f"literal{i}"]) == event["offered_total"], ("literal", r, event)
            )
            require(
                int(r[kind]) == event["total"]
                and int(r[kind + "_paths"])
                == grammar(native(path / "source.pb")).paths,
                ("price", case, arm, r[kind], event),
            )
            accepted += int(event["accepted"])
        require(not ids or item["admission"] == int(r[arm]), "incorrect joint score")
        results.append(
            {
                "case": case,
                "parent": parent,
                "arm": arm,
                "segment": name,
                "offered": len(ids),
                "accepted": accepted,
                "score_mid": cp[-2]["price"] if count == 4 else "",
                "steps": ",".join(str(j["end"]) for j in jobs),
                **entry,
                **item,
            }
        )
        now = current
    print(case, parent, arm, results[0]["admission"], results[-1]["score"], flush=True)
    return results


def run(root, subdir, cpus, check):
    out = root / subdir
    inputs = [
        out / "freeze.json",
        out / "selected.tsv",
        root / "panel/none.tsv",
        root / "panel/roster.tsv",
        Path(__file__),
        Path(runs.__file__),
        install(root) / "bin/larch3",
        install(root) / "share/larch3/larch3_joint_replay.py",
    ]
    pin(inputs[0])
    seal(out / "dispatch.json", inputs, check or (out / "dispatch.json").exists())
    prefixes = {r["case"]: r for r in read_rows(inputs[2])}
    specs = {r["case"]: r for r in read_rows(inputs[3])}
    tasks = [(r, k) for r in read_rows(inputs[1]) for k in ARMS]

    def job(task, cpu):
        row, arm = task
        case = row["case"]
        return pay(root, out, specs[case], prefixes[case], row, arm, cpu, check)

    with patch.object(runs, "install", install):
        records = [item for group in lanes(tasks, cpus, job) for item in group]
    target = out / "calls.tsv"
    table(target, records, check=check or target.exists())
    print(target, len(records), digest(target), flush=True)


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("root", type=Path)
    cli.add_argument("--subdir", default="probe")
    cli.add_argument("--cpus", default="15")
    cli.add_argument("--check", action="store_true")
    args = cli.parse_args()
    run(args.root.resolve(), args.subdir, affinity(args.cpus), args.check)
