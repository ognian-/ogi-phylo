"""Run reviewed models under the repaired regional planner. Preserve candidate receipts."""

from pathlib import Path

from alternatives_rights import read_rows, verify_pins
from construct_panel_donors import lanes, seal
from frontier_actions import ledger, require
from reversals_panel_live import argv
from reversals_panel_start import parser
from reversals_steer_open import PRIOR
from reversals_steer_review import code
from stitches_rights import collection, owner, purchase, save


def execute(study, cpus, long, check):
    pre = study / "release/final"
    home = study / "panel"
    starts, tbr, label = [
        collection(home / "rights", p) for p in ("opening", "tbr", "label")
    ]
    panel = home / "long" if long else home
    steer = study / "steer"
    lock = steer / "lock.json"
    verify_pins(lock)
    period = 3 if long else 1
    root = (steer / "long" if long else steer) / "released"
    root.mkdir(exist_ok=True, parents=True)
    file = study.parent / PRIOR / "tail/models.tsv"
    tokens = {r["name"]: r["token"] for r in read_rows(file)}
    verify_pins(panel / "launch.json")
    rows = [
        r
        for r in read_rows(panel / "schedule.tsv")
        if r["policy"] == code(period, 0, 0)
    ]
    require(len(rows) == (32 if long else 80), "cohort")
    launch = root / "dispatch.json"
    seal(
        launch,
        [
            Path(__file__).resolve(),
            file,
            panel / "launch.json",
            panel / "schedule.tsv",
            lock,
            pre / "bin/larch3",
            pre / "share/larch3/larch3_joint_replay.py",
        ],
        check or launch.exists(),
    )

    def buy(r, cpu):
        g, c = k = owner(r)
        method = r["method"]
        folder = root / method / g / c
        cmd = argv(pre, folder, r)
        at = cmd.index("--cursor-plan")
        cmd[at : at + 2] = ["--cursor-model", tokens[method], "--cursor-review", period]
        if method == "forecast":
            cmd.append("--compact-proofs")
        data, steps = purchase(pre, folder, cmd, cpu, check, starts[k])
        records = [e for e in ledger(folder / "run") if e["event"] == "search"]
        order = "".join(str(e["cursor"]) for e in records)
        require(
            order.startswith("01") and len(order) <= 2 + period * 2, "paid positions"
        )
        for i, event in enumerate(records):
            require(event["cursor_reassessed"] == (i == 2 + period), "review schedule")
        total = int(r["spent"]) + data["work"] + int(r["reserve"])
        require(total <= int(r["cap"]) and data["limit"] == int(r["remaining"]), "cap")
        receipts = [starts[k], tbr[k], label[k], data]
        floor, issuer = max(
            (
                (int(e["lower"]), e["folder"])
                for e in receipts
                if e.get("lower") not in ("", None)
            ),
            default=(0, ""),
        )
        require(
            floor
            <= data["price"]
            == steps[-1]["total"]
            == min(int(e["price"]) for e in receipts),
            "lost owner",
        )
        return {
            "group": g,
            "case": c,
            "order": order,
            "spent": r["spent"],
            "total": total,
            "floor": floor,
            "issuer": issuer,
            **data,
        }

    for method in ("local", "forecast"):
        paid = lanes([{**r, "method": method} for r in rows], cpus, buy)
        save(root / (method + ".tsv"), paid, check)
        print("bought", method, len(paid), flush=True)


if __name__ == "__main__":
    cli = parser()
    cli.add_argument("--long", action="store_true")
    a = cli.parse_args()
    execute(a.archive.resolve(), list(map(int, a.cpus.split(","))), a.long, a.check)
