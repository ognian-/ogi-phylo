"""Exploratory strict 48M reruns, including low-capped opening and donor admissions."""

from pathlib import Path

from alternatives_rights import read_rows, verify_pins
from construct_panel_donors import lanes, seal
from frontier_actions import digest, require
from stitches_rights import (
    MINIMUM,
    SCAN,
    collection,
    command,
    configuration,
    installed,
    owner,
    purchase,
    save,
)
from stitches_rights_choices import generator, opening, quote
from stitches_rights_run import MAIN, dispatch, package

TIGHT = 48_000_000


def run(archive, cpus, check):
    parent = archive / "rights"
    study = parent / "tight"
    root = study / "rights"
    root.mkdir(exist_ok=True, parents=True)
    verify_pins(parent / "choices.json")
    pre = installed(archive)
    program = Path(__file__).resolve()
    seal(
        root / "plan.json",
        [program, parent / "choices.json", program.with_name("stitches_rights_run.py")],
        check,
    )
    initial = collection(parent, "opening")
    old = {(*owner(r), r["mode"]): r for r in read_rows(parent / "choices.tsv")}
    scans = {(*owner(r), r["mode"]): r for r in read_rows(parent / "scans.tsv")}
    files = read_rows(parent / "entry/donors.tsv")

    def buy(r, cpu):
        g, c = key = owner(r)
        where = root / g / c
        f = where / "opening"
        require(generator(r) + MINIMUM <= TIGHT, "opening")
        first, steps = purchase(
            pre,
            f,
            command(pre, f, r["source"], None, 0, MINIMUM, [r["partner"]]),
            cpu,
            check,
            r,
        )
        require(
            len(steps) == 2 and first["price"] == int(r["price"]), "changed initial"
        )
        base = {**r, **first}
        snap = Path(base["checkpoint"])
        require(
            digest(snap / "witness.pb") == digest(Path(r["checkpoint"]) / "witness.pb"),
            "changed witness",
        )
        prefix = opening(base)
        choices = []
        prices = []
        current = snap
        for arm, mode in [("tbr", "original"), ("label", "serial")]:
            item = old[g, c, arm]
            if arm == "tbr":
                require(prefix + SCAN <= TIGHT, "scan reserve")
                result = quote(
                    pre, current / "witness.pb", where / mode, 32, cpu, check
                )
                require(
                    result["pin"] == scans[g, c, mode]["pin"]
                    and result["work"] == int(item["charge"]),
                    "scan drift",
                )
                prices.append({"group": g, "case": c, "mode": mode, **result})
                paths = [result["path"]] if result["best"] < result["start"] else []
            else:
                paths = [f["donor"] for f in files if owner(f) == key]
            require(
                prefix + int(item["charge"]) + MINIMUM <= TIGHT, "admission reserve"
            )
            target = where / arm
            if paths:
                cmd = command(pre, target, r["source"], snap, 0, MINIMUM, paths)
                data, stages = purchase(pre, target, cmd, cpu, check, r)
                require(
                    len(stages) == len(paths) + 1
                    and data["price"] == int(item["price"]),
                    "admission",
                )
                current = Path(data["checkpoint"])
            else:
                current = snap
                data = {
                    "work": 0,
                    "price": base["price"],
                    "checkpoint": str(current),
                    "pin": base["pin"],
                    "folder": "",
                }
            witness = current / "witness.pb"
            require(
                digest(witness) == digest(Path(item["witness"])), "different winner"
            )
            replay = {**item, **data, "witness": str(witness)}
            choices.append(replay)
            prefix += package(replay)
            if arm == "label":
                require(
                    opening(base) + package(replay) + SCAN <= TIGHT, "serial reserve"
                )
                result = quote(pre, witness, where / mode, 32, cpu, check)
                require(result["pin"] == scans[g, c, mode]["pin"], "serial drift")
                prices.append({"group": g, "case": c, "mode": mode, **result})
        print(c, prefix, flush=True)
        return base, choices, prices

    rows = lanes([initial["base", f"test-{n:03}"] for n in range(16)], cpus, buy)
    pins = [root / "plan.json"]
    for name, data in [
        ("opening", [a for a, _, _ in rows]),
        ("choices", [r for _, items, _ in rows for r in items]),
        ("scans", [r for _, _, items in rows for r in items]),
    ]:
        path = root / (name + ".tsv")
        save(path, data, check)
        pins.append(path)
    seal(root / "choices.json", pins, check)
    dispatch(study, pre, "primary", MAIN, TIGHT, cpus, check)


if __name__ == "__main__":
    args = configuration().parse_args()
    run(args.archive.resolve(), list(map(int, args.cpus.split(","))), args.check)
