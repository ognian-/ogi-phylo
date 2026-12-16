"""Ablate intermediate publication at a fixed physical strict child, exploratorily."""

import argparse
from collections import Counter
from itertools import pairwise
from pathlib import Path

from construct_panel_donors import lanes, seal
from frontier_actions import digest, ledger, read, require, table
from geo_actions import affinity
from geo_actions_grade import checked_tree, replay
from phase_tie_repair import snapshot
from reach_panel import install
from reach_panel_runs import jobs
from response_schedule import save
from shift_policy_audit import charges, check_clock
from shift_policy_prefix import dispatch
from survive_predict import read_rows

SELECTORS = ("price", "direct", "spectral")
STUDY = {
    "scope": "Exploratory supplement after the decision lock, during primary dispatch. No fresh outcome-dependent selection. Only actual strict proposals are eligible.",
    "sample": "Union of held price, direct and filtered eight-job nominations. Add all same-child groups with more than one neutral parent. Deduplicate control payments by founder and exact child bytes.",
    "intervention": "Fully restore the same shared wide grammar and admit only the physical strict child nominated on the actual neutral. Charge unchanged follow-up work. Replay independently. The offline parent search still runs in both arms.",
    "outcomes": "Compare scores, checked witness bytes, producer histories and native charges with and without admitting the intermediate neutral.",
}


def collect(q, check):
    root = q / "panel/child"
    if not check:
        root.mkdir(exist_ok=True)
    save(root / "plan.json", STUDY, check)
    tasks = jobs(q, True)
    options = {(s["case"], r["parent"]): (s, r) for s, r in tasks if r.get("child_sha")}
    selected = {
        (r["case"], r["search4"])
        for r in read_rows(q / "spectral/decisions.tsv")
        if r["model"] in SELECTORS and r["search4"] != "ordinary"
    }
    counts = Counter((k[0], r["child_sha"]) for k, (_, r) in options.items())
    trials = {}
    links = []
    for key, (s, r) in sorted(options.items()):
        group = key[0], r["child_sha"]
        if counts[group] > 1 or key in selected:
            trials.setdefault(group, (s, r))
            links.append(
                {
                    "case": key[0],
                    "parent": key[1],
                    "trial": trials[group][1]["parent"],
                    "child": group[1],
                    "repeated": int(counts[group] > 1),
                    "selected": int(key in selected),
                }
            )
    path = root / "pairs.tsv"
    table(path, links, check=check or path.exists())
    seal(
        root / "launch.json",
        [
            Path(__file__),
            root / "plan.json",
            q / "panel/launch.json",
            q / "spectral/decisions.tsv",
            path,
        ],
        check,
    )
    return list(trials.values())


def pay(q, task, cpu, check):
    s, r = task
    root = q / "panel/child" / s["case"] / r["parent"]
    calls = dispatch(
        root,
        install(q),
        s,
        cpu,
        check,
        ["--paths-after", "5", "--donor", r["child"]],
        4,
    )
    run = root / "run"
    events = ledger(run)
    result = read(run / "RESULT.json")
    receipt = read(root / "check.stdout")
    commits = [e for e in events if e["event"] == "commit"]
    proofs = replay(run, events, commits, result, receipt)
    _, basis, before = snapshot(run / "import/witness.pb")
    issued = snapshot(Path(r["child"]))
    require(
        before == commits[0]["total"] == int(r["before"])
        and digest(run / "import/COMMIT.txt") == s["commit"]
        and digest(run / "import/witness.pb") == s["literal"]
        and digest(run / "source.pb") == s["source_sha"]
        and receipt["scope"] == "all_topologies"
        and receipt["observations_sha256"] == s["alignment"]
        and receipt["reference_sha256"] == s["reference"]
        and not result["pending"]
        and not result["deferred_donors"]
        and [c["reason"] for c in commits] == ["bootstrap", "donor"] + ["search"] * 4
        and digest(run / "donor-000000.pb")
        == digest(Path(r["child"]))
        == r["child_sha"]
        and issued[1:] == (basis, int(r["price"]))
        and snapshot(run / commits[1]["snapshot"] / "donor.pb") == issued
        and commits[1]["total"] <= issued[2] == commits[1]["offered_total"]
        and all(a["total"] >= b["total"] for a, b in pairwise(commits))
        and receipt["best_checked"]["TOTAL"] == commits[-1]["total"],
        "wrong child",
    )
    for c in commits:
        checked_tree(run / c["snapshot"] / "witness.pb", basis, c["total"], c["ua"])
    jobs = []
    searches = [e for e in events if e["event"] == "search"]
    for i, (c, x) in enumerate(zip(commits[2:], searches, strict=True)):
        block = [
            j for j in ledger(run / c["snapshot"]) if j["event"] == "enrichment-job"
        ]
        jobs.extend(block)
        require(
            len(block) == 2
            and len(jobs) == c["jobs"]
            and sum(j["work"] for j in jobs) == c["producer_work"]
            and x["seed"] == 788039 + i
            and x["dir"] == c["snapshot"]
            and not x["guided"]
            and x["exact"],
            "changed producer",
        )
    check_clock("ordinary", jobs)
    costs = charges(run, events, commits, result, proofs)
    return {
        "case": s["case"],
        "trial": r["parent"],
        "child": r["child_sha"],
        "before": before,
        "quoted": issued[2],
        "arrival": commits[1]["total"],
        "admission_sha": commits[1]["witness_sha256"],
        "work0": costs[1],
        **{f"search{i}": c["total"] for i, c in enumerate(commits[2:], 1)},
        "score": commits[-1]["total"],
        "witness_sha": commits[-1]["witness_sha256"],
        "work": costs[-1],
        "producer_work": commits[-1]["producer_work"],
        "producers": ",".join(j["kind"] + str(j["depth"]) for j in jobs),
        "best_lower": receipt["lower_bound"],
        "receipt": digest(root / "check.stdout"),
        "solve_cpu": calls[0]["cpu_s"],
        "check_cpu": calls[1]["cpu_s"],
    }


def main(q, cpus, check):
    tasks = collect(q, check)
    print("locked", len(tasks), digest(q / "panel/child/launch.json"), flush=True)
    entries = lanes(tasks, cpus, lambda t, cpu: pay(q, t, cpu, check))
    path = q / "panel/child/history.tsv"
    table(path, entries, check=check or path.exists())
    print(path, len(entries), digest(path))


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("archive", type=Path)
    cli.add_argument("--cpus", required=True)
    cli.add_argument("--check", action="store_true")
    args = cli.parse_args()
    main(args.archive.resolve(), affinity(args.cpus), args.check)
