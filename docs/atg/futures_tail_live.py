"""Run a causal probe-and-commit policy and independent forced-path controls."""

import argparse
from pathlib import Path

from alternatives_rights import read_rows, verify_pins
from construct_panel_donors import lanes, seal
from frontier_actions import digest, ledger, require
from futures_rights import CAP, RESERVE
from futures_rights_run import argv, schedule
from futures_tail_fit import MODES, probe
from stitches_rights import collection, owner, purchase, save


def run(study, cpus, check):
    root = study / "tail"
    peer = study / "rights"
    pre = study / "release/final"
    schedule(study, True)
    verify_pins(root / "model.json")
    starts, tbr, label = [collection(peer, k) for k in ("opening", "tbr", "label")]
    cases = [r for r in read_rows(peer / "schedule.tsv") if r["mode"] == "race"]
    token = next(
        r["token"] for r in read_rows(root / "models.tsv") if r["name"] == "forecast"
    )
    files = [
        root / "model.json",
        peer / "dispatch.json",
        peer / "schedule.tsv",
        Path(__file__).resolve(),
        pre / "bin/larch3",
        pre / "share/larch3/larch3_joint_replay.py",
    ]
    require(len(cases) == len({owner(r) for r in cases}) == 80, "missing challengers")
    seal(root / "live.json", files, check or (root / "live.json").exists())

    def buy(task, cpu):
        row, policy = task
        g, c = key = owner(row)
        folder = root / "live" / g / c / policy
        cmd = argv(study, folder, row)
        cmd[0] = pre / "bin/larch3"
        at = cmd.index("--cursor-policy")
        cmd[at : at + 2] = (
            ["--cursor-model", token]
            if policy == "forecast"
            else ["--cursor-plan", policy]
        )
        data, steps = purchase(pre, folder, cmd, cpu, check, starts[key])
        actual = folder / "run"
        for i in range(2):
            require(
                digest(actual / f"cursor-{i:06d}.pb")
                == digest(Path(row[f"cursor{i}"])),
                "wrong probe",
            )
        if row["donor"]:
            require(
                digest(actual / "donor-000000.pb") == digest(Path(row["donor"])),
                "wrong donor",
            )
        events = ledger(actual)
        order = "".join(str(e["cursor"]) for e in events if e["event"] == "search")
        require(
            order.startswith("01")
            and len(order) <= 4
            and (policy == "forecast" or policy.startswith(order)),
            "forced decision",
        )
        total = int(row["spent"]) + RESERVE + data["work"]
        require(
            data["limit"] + int(row["spent"]) + RESERVE == CAP
            and total <= CAP
            and data["jobs"] <= 8,
            "overrun",
        )
        candidates = [
            (int(r["lower"]), r["folder"])
            for r in (starts[key], tbr[key], label[key], data)
            if r["lower"] is not None and r["lower"] != ""
        ]
        floor, issuer = max(candidates, default=(None, ""))
        require(floor is not None and floor <= data["price"], "unverified outcome")
        stamps = {
            f"job{n}": min(r["total"] for r in steps if r["jobs"] <= n)
            for n in (0, 2, 4, 6, 8)
        }
        require(stamps["job8"] == data["price"], "end price")
        print(g, c, policy, order, total, flush=True)
        return dict(
            group=g,
            case=c,
            policy=policy,
            order=order,
            cursors=row["cursor"],
            spent=row["spent"],
            total=total,
            floor=floor,
            issuer=issuer,
            **stamps,
            **data,
        )

    rows = lanes([(r, p) for r in cases for p in ("forecast", *MODES)], cpus, buy)
    for i in range(0, len(rows), 3):
        triple = rows[i : i + 3]
        require(
            all(probe(r["folder"]) == probe(triple[0]["folder"]) for r in triple),
            "different probes",
        )
    save(root / "live.tsv", rows, check)


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("study", type=Path)
    cli.add_argument("--cpus", default="0,15")
    cli.add_argument("--check", action="store_true")
    args = cli.parse_args()
    run(args.study.resolve(), list(map(int, args.cpus.split(","))), args.check)
