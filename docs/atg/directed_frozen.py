"""Price context and full-parent discovery on the 18 pinned donor menus."""

import argparse
import os
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

from d1_contacts import ARCHIVE
from expand_frozen import history
from qualify_joint import digest, read, require, write
from retention_frozen import price
from route_frozen import WORK, report
from temporal_frozen import ORDER, invoke
from wait_frozen import PINS, available, commands, prior

REFERENCE = ARCHIVE / "atg-wait.5ey9ExxY/frozen/runs.tsv"
PIN = "33bdd082483c32935f62b35d3b13d96620e56c60dd827876a29077f1c2b10d8d"
ARMS = ("parent", "context")


def plan(binary, folder):
    for path, pin in {**PINS, REFERENCE: PIN}.items():
        require(digest(path) == pin, str(path))
    old, pins = commands(binary, folder)
    tasks = {}
    for case in ORDER:
        for arm in ARMS:
            key = f"{case}/{arm}"
            cmd = old[case + "/positive"].copy()
            cmd[cmd.index("--out") + 1] = str(folder / key / "run")
            cmd[cmd.index("--neutral-mode") + 1] = arm
            tasks[key] = cmd
    return {"commands": tasks, "pins": pins, "control": PIN, "binary": str(binary)}


def run(folder, binary, cpus):
    require(
        len(set(cpus)) == len(cpus) and set(cpus) <= os.sched_getaffinity(0), "CPUs"
    )
    manifest = plan(binary, folder)
    folder.mkdir(parents=True)
    write(folder / "PLAN.json", manifest)
    (folder / "runner.py").write_bytes(Path(__file__).read_bytes())

    def lane(i):
        for key in list(manifest["commands"])[i :: len(cpus)]:
            out = folder / key
            out.mkdir(parents=True)
            record = invoke(out, manifest["commands"][key], cpus[i], "solve", (0,))
            print(key, record["cpu_s"], flush=True)

    with ThreadPoolExecutor(len(cpus)) as pool:
        list(pool.map(lane, range(len(cpus))))


def grade(folder):
    manifest = read(folder / "PLAN.json")
    require(manifest == plan(Path(manifest["binary"]), folder), "frozen plan changed")
    old = history()[0]
    control = prior(REFERENCE, "arm", "positive")
    slots = prior(REFERENCE, "arm", "slots")
    rows = []
    for key, cmd in manifest["commands"].items():
        case, arm = key.split("/")
        ref = control[case]
        t = read(folder / key / "solve.json")
        d = folder / key / "run"
        r = read(d / "RESULT.json")
        q = r["neutral"]
        trace = read(d / "trace.json")
        require(t["returncode"] == 0 and t["argv"][-len(cmd) :] == cmd, key)
        require(
            r["verified"]
            and r["scope"] == "witness_only"
            and r["work"] <= WORK
            and r["total"] == q["total"]
            and r["baseline"] == int(ref["baseline"])
            and r["marks"] == int(ref["marks"])
            and trace["neutral"] == q
            and q["mode"] == arm
            and q["complete"]
            and q["work"] == r["discovery_work"],
            key,
        )
        if q["hub"] is not None:
            require(
                q["hub"] == int(ref["hub"])
                and q["fallback_total"] == int(ref["panel_total"])
                and q["fallback"] == list(map(int, ref["panel"].split(","))),
                key,
            )
        require(r["total"] <= int(ref["total"]), key)
        if case != "cross":
            scores = old[case][0]
            require(price(scores, q["marks"]) == q["total"], key)
            if q["hub"] is not None:
                require(
                    available(scores, q["hub"], q["panel"]) == q["panel_total"], key
                )
        rows.append(
            {
                "case": case,
                "arm": arm,
                "hub": q["hub"],
                "mode_stop": q["stop"],
                "base": q["base_total"],
                "positive": ref["total"],
                "slots": slots[case]["total"],
                "total": r["total"],
                "ua": r["ua"],
                "winner": q["winner"],
                "arrows": q.get("arrow_count", 0),
                "positive_work": ref["work"],
                "work": r["work"],
                "discovery_work": q["work"],
                "cpu_s": t["cpu_s"],
                "sha256": digest(d / "witness.pb"),
            }
        )
    report(folder, "runs", rows)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("folder", type=Path)
    parser.add_argument("--binary", type=Path, help="capture first with this binary")
    parser.add_argument("--cpus", default="3,4")
    a = parser.parse_args()
    if a.binary:
        run(a.folder, a.binary, list(map(int, a.cpus.split(","))))
    grade(a.folder)


if __name__ == "__main__":
    main()
