"""Follow-up controls for the d7 replay failure and d8 count stage transition."""

import argparse
from concurrent.futures import ThreadPoolExecutor
from copy import deepcopy
from pathlib import Path

import frontier_natural as base
from survive_long_grade import check, write
from survive_natural import execute


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("dest", type=Path)
    parser.add_argument("--check", action="store_true")
    args = parser.parse_args()
    root = args.dest.resolve()
    spec = base.read(root / "PLAN.json")
    out = root / "controls"
    out.mkdir(exist_ok=True)
    tasks = {}
    for tag in ("d7-compact", "d8-30", "d8-30-discover"):
        key = "series/" + tag[:2]
        task = deepcopy(spec["tasks"][key])
        cmd = task["solve"]
        if tag == "d7-compact":
            cmd.append("--proof-compact")
        else:
            cmd[cmd.index("--proof-work") + 1] = "30000000"
            if tag.endswith("-discover"):
                cmd.append("--proof-discover")
        run = out / "runs" / tag / "run"
        cmd[cmd.index("--out") + 1] = str(run)
        task["replay"][3] = task["legacy"][3] = str(run)
        tasks[tag] = task
    base.store(out / "PLAN.json", {"tasks": tasks, "pins": spec["pins"]})
    base.require(
        all(
            base.pin(Path(file)) == expected for file, expected in spec["pins"].items()
        ),
        "changed inputs",
    )
    if not args.check:

        def lane(cpu):
            for tag, task in tasks.items():
                if task["cpu"] == cpu:
                    execute(out, tag, task)

        with ThreadPoolExecutor(max_workers=2) as pool:
            list(pool.map(lane, {task["cpu"] for task in tasks.values()}))
    rows = []
    proofs = []
    for tag, task in tasks.items():
        row, logs, _ = check(out / "runs" / tag, task, {"panel": tag[:2], "arm": tag})
        rows.append(row)
        proofs.extend(logs)
    write(out / "summary.tsv", rows)
    write(out / "proofs.tsv", proofs)


if __name__ == "__main__":
    main()
