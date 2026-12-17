"""Generate and freeze an independent prospective panel before forced paired scheduling."""

import argparse
from hashlib import sha256
from pathlib import Path
from unittest.mock import patch

import futures_rights as old
import repairs_rights as founders
import repairs_rights_menu as menus
from alternatives_rights import read_rows
from construct_panel_donors import seal
from frontier_actions import read, require
from futures_rights_choices import run as admit
from response_schedule import save
from stitches_rights import save as rows

SEED = 7719466
PRIOR = "atg-futures.nXwQj86H"
SHORT = ("0100", "0111", "0101", "0110", "tbr24")
LONG = ("01000000", "01111111", "01000111", "01111000", "tbr40")
PLAN = {
    "seed": SEED,
    "population": "64 new founder templates. First 16 paired with four new independent balanced four-state columns. Two same scaffold layouts at mask 85 and 170. Check observations against earlier acquisitions.",
    "short": list(SHORT),
    "long": list(LONG),
    "timing": "Short at 56M native per subject per policy. Long at 88M first 16 base and every multi separately. Every route prepays 4M for planning, pays founder generation, native opening, K=32 TBR and its acquisition, plus paid alternative labels and menu CPU for dual schedules. The long comparator can use 20 native slices. Use the same frozen installed binary throughout. Retain the best paid tree and proof independently. No discarding censored trajectories. Report actual costs, including replay CPU separately.",
    "selector": "Shared grammar. Fixed 01 probes on two independently chosen price-ranked local witnesses. Measure all four continuation paths under identical remaining caps. Derive price after probes before outcome. Primary returns 0101 vs 0100 and 0110 vs 0111, compared with best commitment on the same pair. Include forced and oracle policy prices and opening-only TBR control. Long returns switch after the third additional slice, with no transfer of evidence across caps. Bootstrap paired founders 5000 times at seed 7719466.",
    "blind": "Forecast team seals its design before fresh input, fits on past outcomes only and locks choices from the two probe directories without accessing later jobs. Native forced paths can be purchased concurrently with model fitting. No predictions steer these purchases.",
}


def prior(root):
    return root.parent.parent / PRIOR


def install(root):
    return prior(root) / "release/final"


def inputs(case, multi=False):
    x = founders.ft.data(f"literal-{SEED}/{case}")
    if multi:
        x["reference"] += "ACGT"
        for j in range(4):

            def order(t, j=j):
                return sha256(f"{SEED}/{case}/{j}/{t}".encode()).digest()

            for i, k in enumerate(sorted(x["leaves"], key=order)):
                x["leaves"][k] += "ACGT"[(i + j) % 4]
    return x


def parser():
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("archive", type=Path)
    cli.add_argument("--cpus", default="2,3,4")
    cli.add_argument("--check", action="store_true")
    return cli


def register(root, check):
    h = root / "rights"
    v = root / "race"
    for folder in (h, v):
        folder.mkdir(parents=True, exist_ok=True)
    save(h / "plan.json", PLAN, check)
    save(v / "plan.json", PLAN, check)
    seal(
        root / "registered.json",
        [
            Path(__file__).resolve(),
            h / "plan.json",
            v / "plan.json",
            root.parent / "race/plan.json",
            install(root) / "bin/larch3",
            install(root) / "share/larch3/larch3_joint_replay.py",
        ],
        check,
    )


def run(root, cpus, check):
    register(root, check)
    h = root / "rights"
    v = root / "race"
    f = prior(root)
    with (
        patch.object(old, "SEED", SEED),
        patch.object(old, "PRIOR", str(root.parent.parent / old.PRIOR)),
        patch.object(old, "installed", install),
        patch.object(founders, "inputs", inputs),
        patch.object(menus, "inputs", inputs),
    ):
        old.run(root, cpus, check)
        history = [f / k / "founders.tsv" for k in ("rights", "hold/rights")]
        before = {r["key"] for path in history for r in read_rows(path)}
        for part in ("base", "four"):
            p = f / "panel" / part / "panel/fresh/actions/held/founders.json"
            history.append(p)
            before.update(read(p)["fresh"].values())
        starts = read_rows(h / "founders.tsv")
        require(not before.intersection(r["key"] for r in starts), "overlap")
        admit(root, "tbr", cpus, check)
        rows(
            v / "decisions.tsv",
            [{"group": r["group"], "case": r["case"], "forced": 1} for r in starts],
            check,
        )
        seal(
            v / "lock.json",
            [
                root / "registered.json",
                *history,
                h / "tbr.json",
                h / "menu.json",
                v / "decisions.tsv",
            ],
            check,
        )
        admit(root, "label", cpus, check)


if __name__ == "__main__":
    a = parser().parse_args()
    run(a.archive.resolve(), list(map(int, a.cpus.split(","))), a.check)
