"""Fresh validation of physical action policies using the locked two-job harness.

Generate and launch every action with --launch. Only --grade and --check read
outcomes, and both require the forecast seal in ARCHIVE/predict. Local test IDs
are deliberately unchanged. Join to previous runs only by (seed, case).
"""

import argparse
import csv
import hashlib
import json
import os
import shutil
from concurrent.futures import ProcessPoolExecutor
from pathlib import Path

import realize_actions as ra
import realize_trials as gen
from directed_oracle import native, parse_tree
from frontier_actions import digest, ledger, read, require, table, write

SEED = 7719302


def make(job):
    gen.SEED = SEED
    return gen.make(job)


def observations(path):
    tree = native(path)
    leaves = parse_tree(tree, literal=True)[0]
    key = repr((tree.reference, sorted(leaves.items()))).encode()
    return hashlib.sha256(key).hexdigest()


def roster(base, prior):
    def manifest(root, n):
        parts = sorted((root / "physical/inputs").glob("*/0.pb"))
        names = {p.parent.name: observations(p) for p in parts}
        require(len(names) == n, "incomplete founder roster")
        return names

    previous = manifest(prior, 144)
    cases = manifest(base, 60)
    old = set(previous.values())
    fresh = set(cases.values())
    require(len(fresh) == 60 and old.isdisjoint(fresh), "repeated observations")
    return {"seed": SEED, "previous": previous, "fresh": cases}


def launch(base, folder, args, cpus):
    physical = base / "physical"
    physical.mkdir(parents=True)
    jobs = [(physical, f"test-{j:03}") for j in range(60)]
    with ProcessPoolExecutor(max_workers=len(cpus)) as pool:
        rows = list(pool.map(make, jobs))
    for k, name in enumerate(("test", "test-next")):
        path = physical / (name + ".jsonl")
        path.write_text(
            "".join(json.dumps(r[k], separators=(",", ":")) + "\n" for r in rows)
        )
        print(path.name, digest(path), flush=True)
    folder.mkdir(parents=True)
    write(folder / "founders.json", roster(base, args.prior))
    plan = ra.assemble(base, "held", args.install.resolve())
    script = Path(__file__).resolve()
    for path in (
        script,
        Path(gen.__file__),
        Path(ra.__file__),
        script.with_name("frontier_actions.py"),
        script.with_name("frontier_trials.py"),
        folder / "founders.json",
        physical / "test-next.jsonl",
    ):
        plan["pins"][str(path.resolve())] = digest(path)
    plan.update(seed=SEED, driver=digest(script), prior=str(args.prior.resolve()))
    shutil.copyfile(script, folder / "driver.py")
    write(folder / "PLAN.json", plan)
    ra.run(folder, plan, cpus)


def choices(base, plan, check):
    src = base / "predict"
    frozen = src / "choices.tsv"
    require(
        digest(frozen) == read(src / "freeze.json")["choices_sha256"], "forecast pin"
    )
    with frozen.open() as f:
        choices = list(csv.DictReader(f, delimiter="\t"))
    keys = {(r["case"], r["model"]) for r in choices}
    require(
        len(choices) == len(keys) == 60 * len({m for _, m in keys}) and keys,
        "incomplete forecast",
    )
    # Keep the original grader and its mandatory pin checks unchanged.
    saved = base / "geometry"
    if not check:
        saved.mkdir(exist_ok=True)
    for p in (frozen, src / "freeze.json"):
        target = saved / p.name
        if not check and not target.exists():
            shutil.copyfile(p, target)
        require(digest(target) == digest(p), "changed forecast")
    ra.pin_choices(base, base / "actions/held", plan, check)


def search(folder, check):
    rows = []
    with (folder.parent / "held.tsv").open() as f:
        for r in csv.DictReader(f, delimiter="\t"):
            if r["ok"] != "1":
                continue
            row = {k: r[k] for k in ("case", "candidate_id")}
            root = folder / "runs" / row["case"] / row["candidate_id"] / "run"
            events = [e for e in ledger(root) if e["event"] == "commit"]
            first = max(i for i, e in enumerate(events) if e["reason"] != "search")
            start = events[first]
            end = events[-1]
            require(
                first + 1 + int(r["searches"]) == len(events),
                "unexpected search schedule",
            )
            for k in ra.SESSION:
                row[k] = end[k] - start[k]
                require(end[k] == int(r[k]) and row[k] >= 0, "work mismatch")
            row["search_work"] = sum(
                row[k] for k in ("chart_work", "membership_work", "producer_work")
            )
            row["search_session"] = sum(row[k] for k in ra.SESSION)
            row["jobs"] = end["jobs"] - start["jobs"]
            rows.append(row)
    table(folder.parent / "search.tsv", rows, check)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("archive", type=Path)
    parser.add_argument("--prior", type=Path)
    parser.add_argument("--install", type=Path)
    parser.add_argument("--cpus", default=str(min(os.sched_getaffinity(0))))
    op = parser.add_mutually_exclusive_group(required=True)
    for flag in ("launch", "grade", "check"):
        op.add_argument("--" + flag, action="store_true")
    args = parser.parse_args()
    cpus = list(map(int, args.cpus.split(",")))
    require(
        set(cpus) <= os.sched_getaffinity(0) and len(cpus) == len(set(cpus)),
        "invalid cpus",
    )
    os.sched_setaffinity(0, cpus)
    gen.SEED = SEED
    base = args.archive.resolve()
    folder = base / "actions/held"
    if args.launch:
        require(args.prior and args.install, "need --prior and --install")
        launch(base, folder, args, cpus)
        return
    plan = read(folder / "PLAN.json")
    choices(base, plan, args.check)
    require(
        plan["seed"] == SEED
        and roster(base, Path(plan["prior"])) == read(folder / "founders.json"),
        "changed founders",
    )
    ra.analyze(base, base / "actions", folder, "held", plan, len(cpus), args.check)
    search(folder, args.check)
    ra.pack_report(base, "held", args.check)


if __name__ == "__main__":
    main()
