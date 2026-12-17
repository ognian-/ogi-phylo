"""Pay active historical continuations. All arms follow the same donor order."""

import argparse
from concurrent.futures import ThreadPoolExecutor
from itertools import batched
from pathlib import Path
from queue import Queue

from construct_panel_donors import seal
from foundry_schedule import request
from frontier_actions import digest, read, require, table
from preserve_rights_open import invoke
from survive_predict import read_rows
from turns_signal import BASE, ORDER

MAIN = ["merged", "alternate", "race", "gain", "0100", "0111"]
FIXED = ["0000", "1111", "prior"]
TRIALS = {
    "main": MAIN,
    "fixed": FIXED,
}


def paths(root, case):
    archive = root.parent / BASE / "integrated" / case / "run"
    src = root.parent / "atg-foundry.uqqJNBeF/history/inputs" / (case + ".pb")
    return archive, src


def purchase(root, donors, mode, cpu, check):
    case = donors[0]["case"]
    folder = root / "signal/live" / case / mode
    pre = root / "release/cursor"
    archive, src = paths(root, case)
    prior = archive / "grammar-000002"
    original = read(archive / "RESULT.json")
    owner = {
        "reference": original["reference_sha256"],
        "alignment": original["observations_sha256"],
    }
    cmd = request(pre / "bin/larch3", src, folder, "early5", prior)
    cmd[cmd.index("--seed") + 1] = 788039
    cmd[cmd.index("--rounds") + 1] = 4
    for r in donors:
        require(digest(Path(r["donor"])) == r["sha256"], "changed donor")
        cmd.extend(["--donor", r["donor"]])
    if mode == "prior":
        cmd.extend(["--cursor", prior / "witness.pb"])
    elif mode != "merged":
        for r in donors:
            cmd.extend(["--cursor", r["donor"]])
        cmd.extend(["--cursor-plan" if mode.isdigit() else "--cursor-policy", mode])
    audit, steps = invoke(pre, folder, cmd, owner, cpu, check)
    require(len(steps) >= 4 and len(steps) <= 7, case)
    require(
        [e["offered_total"] for e in steps[1:3]] == [int(r["price"]) for r in donors],
        case,
    )
    print(
        case,
        mode,
        [s["total"] for s in steps],
        steps[-1]["jobs"],
        audit["work"],
        flush=True,
    )
    return dict(
        case=case,
        mode=mode,
        opening=steps[0]["total"],
        first=steps[1]["total"],
        admission=steps[2]["total"],
        grammar=steps[2]["source_sha256"],
        witness=steps[2]["witness_sha256"],
        jobs=steps[-1]["jobs"],
        score=steps[-1]["total"],
        **audit,
    )


def run(root, group, check, first):
    folder = root / "signal"
    offers = read_rows(folder / "offers.tsv")
    pairs = {a["case"]: (a, b) for a, b in batched(offers, 2, strict=True)}
    require(set(pairs) == set(ORDER), "roster")
    for a, b in pairs.values():
        require(
            a["case"] == b["case"]
            and int(a["price"]) <= int(b["price"])
            and a["topology"] != b["topology"],
            "donors",
        )
    pins = [
        folder / "offers.json",
        folder / "offers.tsv",
        root / "release/cursor/bin/larch3",
        root / "release/cursor/share/larch3/larch3_joint_replay.py",
    ]
    for c in ORDER:
        archive, src = paths(root, c)
        pins.extend([src, archive / "grammar-000002/COMMIT.txt"])
    launch = folder / (group + ".json")
    seal(launch, pins, check or launch.exists())
    entries = TRIALS[group]
    order = ["d10", "d6", "d3", "d4", "d1", "d2", "d5", "d7", "d8", "d9"]
    if first:
        order = first.split(",")
    jobs = [(c, m) for m in entries for c in order]
    queue = Queue()
    for task in jobs:
        queue.put(task)

    def worker(cpu):
        from queue import Empty

        result = {}
        while True:
            try:
                c, m = queue.get_nowait()
            except Empty:
                return result
            result[c, m] = purchase(root, pairs[c], m, cpu, check)

    data = {}
    with ThreadPoolExecutor(2) as pool:
        for records in pool.map(worker, [14, 15]):
            data.update(records)
    for c in order:
        require(
            len({(v["grammar"], v["witness"]) for (k, _), v in data.items() if k == c})
            == 1,
            "admissions",
        )
    suffix = "-" + "-".join(order) if first else ""
    path = folder / (group + suffix + ".tsv")
    table(
        path, [data[key] for key in jobs], check=path.exists() or (check and not first)
    )


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("archive", type=Path)
    cli.add_argument("group", choices=list(TRIALS))
    cli.add_argument("--check", action="store_true")
    cli.add_argument("--cases")
    args = cli.parse_args()
    run(args.archive.resolve(), args.group, args.check, args.cases)
