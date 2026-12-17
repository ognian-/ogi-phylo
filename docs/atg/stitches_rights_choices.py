"""Pay conditional relabeling, primary TBR and serial TBR before comparing openings."""

from pathlib import Path
from unittest.mock import patch

import repairs_rights as old
import repairs_rights_menu as menus
from alternatives_rights import read_rows, verify_pins
from construct_panel_donors import call, lanes, seal
from frontier_actions import digest, require
from repairs_rights import observations, snapshot
from stitches_rights import (
    ADMISSION,
    SCAN,
    SEED,
    budget,
    collection,
    command,
    configuration,
    fee,
    installed,
    owner,
    purchase,
    save,
)


def generator(r):
    return int(r["generator"]) + int(r["pilot"])


def opening(r):
    return generator(r) + int(r["work"])


def quote(pre, input_path, folder, k, cpu, check):
    """Meter the native standalone producer, including comparisons on tied starts."""
    output = folder / "donor.pb"
    cmd = [
        pre / "bin/larch3",
        "joint",
        "--tbr-donor",
        input_path,
        output,
        k,
        SCAN,
        536870912,
        120000,
    ]
    report = call(folder, cmd, cpu, "price", (0,), check)
    tag, *values = (folder / "price.stdout").read_text().split()
    data = dict(t.split("=", 1) for t in values)
    require(
        tag == "tbr" and data.pop("status") == "complete", "non-complete TBR receipt"
    )
    numbers = {k: int(v) for k, v in data.items()}
    require(
        numbers["work"] <= SCAN
        and numbers["best"] <= numbers["start"] == numbers["literal"],
        "budget or score",
    )
    require(
        observations(input_path) == observations(output)
        and snapshot(output)[2] == numbers["best"],
        "TBR observations",
    )
    return {
        "input": str(input_path),
        "k": k,
        "path": str(output),
        "pin": digest(output),
        "cpu_s": report["cpu_s"],
        **numbers,
    }


def run(archive, cpus, check):
    root = archive / "rights"
    pre = installed(archive)
    with patch.object(old, "SEED", SEED):
        menus.plan(archive, False, check)
    verify_pins(root / "entry/menu.json")
    files = [
        root / "opening.json",
        root / "entry/menu.json",
        root / "start.json",
        Path(__file__).resolve(),
        pre / "bin/larch3",
        pre / "share/larch3/larch3_joint_replay.py",
    ]
    files.extend(sorted((root / "argument-pilot/open").glob("*/*/run/RESULT.json")))
    seal(root / "choice-plan.json", files, check)
    starts = collection(root, "opening")
    props = collection(root, "entry/roster")
    donations = read_rows(root / "entry/donors.tsv")
    costs = {
        owner(r): fee(
            sum(
                int(r[k]) for k in ("parse_inside_outside_ns", "beam_ns", "assembly_ns")
            )
        )
        for r in read_rows(root / "entry/timing.tsv")
    }

    def assess(pair, cpu):
        r, mode = pair
        g, c = key = owner(r)
        folder = root / "candidate" / g / c / mode
        snap = Path(r["checkpoint"])
        require(digest(snap / "COMMIT.txt") == r["pin"], "prefix")
        if mode == "label":
            proposals = [v for v in donations if owner(v) == key]
            scans = []
            paths = [Path(v["donor"]) for v in proposals]
            charge = costs[key]
            require(len(paths) == int(props[key]["count"]), "missing label donor")
            target = min(int(r["price"]), int(props[key]["price"]))
        else:
            require(budget(opening(r)) >= SCAN, "quote budget")
            record = quote(pre, snap / "witness.pb", folder / "scan", 32, cpu, check)
            scans = [{"group": g, "case": c, "mode": "original", **record}]
            require(record["start"] == int(r["price"]), "wrong basis")
            paths = [Path(record["path"])] if record["best"] < record["start"] else []
            charge = record["work"]
            target = record["best"]
        prefix = opening(r) + charge
        require(budget(prefix, ADMISSION) == ADMISSION, "insufficient reserve")
        if paths:
            cmd = command(pre, folder, r["source"], snap, 0, ADMISSION, paths)
            data, steps = purchase(pre, folder, cmd, cpu, check, r)
            require(
                steps[0]["total"] == int(r["price"])
                and data["price"] <= target
                and len(steps) == len(paths) + 1,
                "admission",
            )
            for i, path in enumerate(paths):
                require(
                    digest(folder / f"run/donor-{i:06d}.pb") == digest(path),
                    "mutated donor",
                )
        else:
            data = {
                "work": 0,
                "price": int(r["price"]),
                "checkpoint": str(snap),
                "pin": r["pin"],
                "folder": "",
            }
        end = Path(data["checkpoint"])
        extra = {
            "basis": r["price"],
            "count": len(paths),
            "charge": charge,
            "quoted": target,
            "witness": str(end / "witness.pb"),
            "group": g,
            "case": c,
            "mode": mode,
        }
        if mode == "label":
            require(budget(prefix + data["work"]) >= SCAN, "serial budget")
            second = quote(pre, end / "witness.pb", folder / "scan", 32, cpu, check)
            require(second["start"] == data["price"], "serial price")
            scans.append({"group": g, "case": c, "mode": "serial", **second})
        print(g, c, mode, r["price"], target, data["price"], flush=True)
        return {**extra, **data}, scans

    items = [(r, k) for r in starts.values() for k in ("label", "tbr")]
    output = lanes(items, cpus, assess)
    for name, rows in [
        ("choices", [r for r, _ in output]),
        ("scans", [s for _, items in output for s in items]),
    ]:
        path = root / (name + ".tsv")
        save(path, rows, check)
        files.append(path)
    seal(root / "choices.json", [*files, root / "choice-plan.json"], check)


if __name__ == "__main__":
    args = configuration().parse_args()
    run(args.archive.resolve(), list(map(int, args.cpus.split(","))), args.check)
