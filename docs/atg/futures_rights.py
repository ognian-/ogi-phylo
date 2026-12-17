"""Generate prospective challenge pairs, acquire their shared starts and freeze features."""

from pathlib import Path
from unittest.mock import patch

import repairs_rights as old
import repairs_rights_menu as menus
import stitches_rights as protocol
from alternatives_rights import read_rows, verify_pins
from construct_panel_donors import lanes, seal
from frontier_actions import read, require
from stitches_rights import (
    FINAL,
    MINIMUM,
    SCAN,
    command,
    fee,
    owner,
    purchase,
    save,
)
from stitches_rights_choices import quote

SEED = 7719464
PRIOR = "atg-stitches.OhN7cZKH"
CAP = 56_000_000
RESERVE = 4_000_000
FORECAST = 1_250_000


def configuration():
    cli = old.configuration()
    cli.set_defaults(cpus="8,9,10")
    return cli


def installed(archive):
    return archive.parent / PRIOR / "release/final"


def start(root, check):
    pre = installed(root.parent)
    prior = root.parent.parent / PRIOR
    base = prior / "rights"
    older = prior.parent / protocol.PRIOR / "rights"
    panels = prior / "panel/fresh/actions/held/founders.json"
    previous = read(panels)
    keys = set(previous["fresh"].values())
    for batch in previous["previous"].values():
        keys.update(batch.values())
    files = [panels, base / "founders.tsv", older / "founders.tsv"]
    for path in files[1:]:
        keys.update(r["key"] for r in read_rows(path))
    rows, clock = [], []
    with patch.object(old, "SEED", SEED):
        for i in range(64):
            case = f"test-{i:03}"
            entries, cpu = old.prepare(root, case, check)
            rows.extend(entries)
            clock.append({"case": case, "cpu_ns": cpu})
    fresh = {r["key"] for r in rows}
    require(len(fresh) == 80 and fresh.isdisjoint(keys), "overlap")
    timing = root / "generation.tsv"
    if not timing.exists() and not check:
        save(timing, clock, False)
    charges = {r["case"]: fee(r["cpu_ns"]) for r in read_rows(timing)}
    starters = []
    for r in rows:
        starters.append({**r, "generator": charges[r["case"]], "pilot": 0})
        files.extend([Path(r["source"]), Path(r["partner"])])
    output = root / "founders.tsv"
    save(output, starters, check)
    seal(
        root / "start.json",
        [
            root / "plan.json",
            root.parent / "race/plan.json",
            Path(__file__).resolve(),
            Path(old.__file__).resolve(),
            Path(protocol.__file__).resolve(),
            Path(__file__).resolve().with_name("stitches_rights_choices.py"),
            timing,
            output,
            *files,
            pre / "bin/larch3",
            pre / "share/larch3/larch3_joint_replay.py",
        ],
        check,
    )
    print("disjoint", len(keys), len(fresh), flush=True)
    return starters


def cost(r):
    return fee(
        sum(int(r[k]) for k in ("parse_inside_outside_ns", "beam_ns", "assembly_ns"))
    )


def predecessor(pre, dest, r, paths):
    cmd = command(pre, dest, r["source"], r["checkpoint"], 0, MINIMUM, paths)
    return [*cmd[: cmd.index("--proof-work")], "--final-proofs", FINAL]


def run(archive, cpus, check):
    root = archive / "rights"
    pre = installed(archive)
    starts = start(root, check)

    def acquire(r, cpu):
        g, c = owner(r)
        p = root / "open" / g / c
        require(int(r["generator"]) + RESERVE + MINIMUM <= CAP, "start reserve")
        args = command(pre, p, r["source"], None, 0, MINIMUM, [r["partner"]])
        data, steps = purchase(pre, p, args, cpu, check)
        require(len(steps) == 2 and steps[1]["accepted"], "missing partner")
        require(
            data["work"] + int(r["generator"]) + RESERVE + SCAN <= CAP, "quote reserve"
        )
        scan = quote(
            pre,
            Path(data["checkpoint"]) / "witness.pb",
            root / "scan" / g / c,
            32,
            cpu,
            check,
        )
        require(scan["start"] == data["price"], "basis")
        print(g, c, data["price"], scan["best"], flush=True)
        return {**r, **data}, {"group": g, "case": c, "mode": "original", **scan}

    paid = lanes(starts, cpus, acquire)
    opening = root / "opening.tsv"
    scans = root / "scans.tsv"
    save(opening, [r for r, _ in paid], check)
    save(scans, [s for _, s in paid], check)
    seal(root / "opening.json", [root / "start.json", opening, scans], check)
    with patch.object(old, "SEED", SEED):
        menus.plan(archive, False, check)
    menu = root / "entry/menu.json"
    verify_pins(menu)
    costs = [cost(r) for r in read_rows(root / "entry/timing.tsv")]
    print("menu max", max(costs), flush=True)
    require(max(costs) + FORECAST <= RESERVE, "menu reserve")
    seal(root / "menu.json", [root / "opening.json", opening, scans, menu], check)


if __name__ == "__main__":
    args = configuration().parse_args()
    run(args.archive.resolve(), list(map(int, args.cpus.split(","))), args.check)
