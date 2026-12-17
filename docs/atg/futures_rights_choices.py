"""Acquire fixed K32 predecessor evidence and matched alternate physical rights."""

from pathlib import Path

from alternatives_rights import read_rows, verify_pins
from construct_panel_donors import lanes, seal
from frontier_actions import digest, require
from futures_rights import CAP, RESERVE, configuration, cost, installed, predecessor
from stitches_rights import MINIMUM, collection, command, owner, purchase, save
from stitches_rights_choices import opening


def tbr_cost(start, primary):
    return opening(start) + int(primary["charge"]) + int(primary["work"])


def plan(archive, mode, check):
    root = archive / "rights"
    pre = installed(archive)
    files = [root / "opening.json"]
    if mode == "label":
        files.extend([root / "menu.json", root / "tbr.json"])
    for f in files:
        verify_pins(f)
    if mode == "label":
        files.extend([archive / "race/lock.json", archive / "race/decisions.tsv"])
    files.extend(
        [
            Path(__file__).resolve(),
            pre / "bin/larch3",
            pre / "share/larch3/larch3_joint_replay.py",
        ]
    )
    path = root / (mode + "-dispatch.json")
    seal(path, files, check)
    return path


def run(archive, mode, cpus, check):
    root = archive / "rights"
    launch = plan(archive, mode, check)
    pre = installed(archive)
    starts = collection(root, "opening")
    scans = collection(root, "scans")
    if mode == "label":
        tbr = collection(root, "tbr")
        fees = collection(root, "entry/timing")
        menu = collection(root, "entry/roster")
        donors = read_rows(root / "entry/donors.tsv")

    def submit(r, cpu):
        g, c = key = owner(r)
        where = root / "candidate" / g / c / mode
        base = Path(r["checkpoint"])
        require(digest(base / "COMMIT.txt") == r["pin"], "prefix")
        if mode == "tbr":
            scan = scans[key]
            require(scan["pin"] == digest(Path(scan["path"])), "proposal")
            target = int(scan["best"])
            paths = [Path(scan["path"])] if target < int(r["price"]) else []
            charge = int(scan["work"])
            prefix = opening(r) + charge
            cmd = predecessor(pre, where, r, paths)
        else:
            paths = [Path(row["donor"]) for row in donors if owner(row) == key]
            require(len(paths) == int(menu[key]["count"]), "label coverage")
            target = min(int(menu[key]["price"]), int(r["price"]))
            charge = cost(fees[key])
            prefix = tbr_cost(r, tbr[key]) + charge
            cmd = command(pre, where, r["source"], base, 0, MINIMUM, paths)
        require(prefix + RESERVE + MINIMUM <= CAP, "admission reserve")
        if paths or mode == "tbr":
            data, steps = purchase(pre, where, cmd, cpu, check, r)
            require(
                steps[0]["total"] == int(r["price"])
                and len(steps) == len(paths) + 1
                and data["price"] <= target,
                "admission",
            )
            for j, path in enumerate(paths):
                require(
                    digest(where / f"run/donor-{j:06d}.pb") == digest(path), "donor"
                )
        else:
            data = {
                "folder": "",
                "price": int(r["price"]),
                "work": 0,
                "checkpoint": str(base),
                "pin": r["pin"],
            }
        witness = Path(data["checkpoint"]) / "witness.pb"
        print(g, c, mode, target, data["price"], data.get("lower", "-"), flush=True)
        return {
            "group": g,
            "case": c,
            "mode": mode,
            "charge": charge,
            "count": len(paths),
            "quoted": target,
            "basis": r["price"],
            "witness": str(witness),
            "winner": digest(witness),
            **data,
        }

    rows = lanes(list(starts.values()), cpus, submit)
    dest = root / (mode + ".tsv")
    save(dest, rows, check)
    seal(root / (mode + ".json"), [launch, dest], check)


if __name__ == "__main__":
    cli = configuration()
    cli.add_argument("mode", choices=["tbr", "label"])
    args = cli.parse_args()
    run(
        args.archive.resolve(),
        args.mode,
        list(map(int, args.cpus.split(","))),
        args.check,
    )
