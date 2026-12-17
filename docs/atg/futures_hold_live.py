"""Independently pay for the long incumbent and both continuation choices."""

from pathlib import Path

import futures_rights as rights
from alternatives_rights import verify_pins
from construct_panel_donors import lanes, seal
from frontier_actions import digest, ledger, require
from futures_rights_run import proposal
from futures_tail_fit import MODES, probe
from stitches_rights import collection, command, owner, purchase, save


def run(study, cpus, check):
    root = study / "hold"
    pre = study / "release/final"
    inputs = root / "rights"
    for f in ("opening", "tbr", "label", "menu"):
        verify_pins(inputs / (f + ".json"))
    verify_pins(root / "race/lock.json")
    starts, tbr, label, scans = [
        collection(inputs, s) for s in ("opening", "tbr", "label", "scans")
    ]
    jobs = []
    for key, r in starts.items():
        for policy in (*MODES, "tbr24"):
            current = policy == "tbr24"
            plan = proposal(
                "tbr12" if current else "race", r, tbr[key], label[key], scans[key]
            )
            jobs.append({**plan, "rounds": 12 if current else 4, "policy": policy})
    require(len(jobs) == 240, "coverage")
    path = root / "schedule.tsv"
    save(path, jobs, check)
    seal(
        root / "launch.json",
        [
            Path(__file__).resolve(),
            path,
            root / "race/lock.json",
            inputs / "label.json",
            pre / "bin/larch3",
            pre / "share/larch3/larch3_joint_replay.py",
        ],
        check or (root / "launch.json").exists(),
    )

    def buy(r, cpu):
        g, c = key = owner(r)
        policy = r["policy"]
        folder = root / "live" / g / c / policy
        controls = [] if policy == "tbr24" else [r["cursor0"], r["cursor1"]]
        cmd = command(
            pre,
            folder,
            r["source"],
            r["snapshot"],
            r["rounds"],
            r["remaining"],
            [r["donor"]] if r["donor"] else [],
            controls,
        )
        if controls:
            at = cmd.index("--cursor-policy")
            cmd[at : at + 2] = ["--cursor-plan", policy]
        data, steps = purchase(pre, folder, cmd, cpu, check, starts[key])
        base = folder / "run"
        for i, k in enumerate(controls):
            require(
                digest(base / f"cursor-{i:06d}.pb") == digest(Path(k)), "wrong position"
            )
        if r["donor"]:
            require(
                digest(base / "donor-000000.pb") == digest(Path(r["donor"])),
                "wrong donor",
            )
        order = "".join(
            str(e["cursor"])
            for e in ledger(base)
            if e["event"] == "search" and controls
        )
        require(
            not controls or (order.startswith("01") and policy.startswith(order)),
            "wrong schedule",
        )
        spent = r["spent"]
        total = spent + data["work"] + rights.RESERVE
        require(
            data["limit"] + spent + rights.RESERVE == rights.CAP
            and total <= rights.CAP,
            "budget",
        )
        owners = [starts[key], tbr[key], data]
        if controls:
            owners.append(label[key])
        floor, issuer = max(
            (int(p["lower"]), p["folder"])
            for p in owners
            if p["lower"] is not None and p["lower"] != ""
        )
        require(
            floor <= data["price"] and steps[-1]["total"] == data["price"], "bounds"
        )
        print(g, c, policy, total, flush=True)
        return dict(
            group=g,
            case=c,
            policy=policy,
            order=order,
            cursors=r["cursor"],
            spent=spent,
            total=total,
            floor=floor,
            issuer=issuer,
            **data,
        )

    rows = lanes(jobs, cpus, buy)
    for a, b in zip(rows[::3], rows[1::3], strict=True):
        require(probe(a["folder"]) == probe(b["folder"]), "unmatched probes")
    save(root / "live.tsv", rows, check)


if __name__ == "__main__":
    cli = rights.configuration()
    opts = cli.parse_args()
    run(Path(opts.archive).resolve(), list(map(int, opts.cpus.split(","))), opts.check)
