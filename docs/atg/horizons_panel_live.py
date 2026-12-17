"""Dispatch the preregistered paid probes, review stops and full continuations."""

from pathlib import Path
from unittest.mock import patch

import futures_rights_run as pricing
from alternatives_rights import verify_pins
from construct_panel_donors import lanes, seal
from frontier_actions import digest, ledger, require
from futures_rights import RESERVE
from horizons_panel_start import (
    LONG,
    LONG_REVIEW,
    PROBE,
    REVIEW,
    SHORT,
    command,
    install,
    parser,
)
from stitches_rights import MINIMUM, collection, owner, purchase, save


def orders(long):
    return (*PROBE, *(LONG_REVIEW if long else REVIEW), *(LONG if long else SHORT))


def schedule(h, long=False):
    inputs = h / "rights"
    starts, tbr, label, scans = [
        collection(inputs, s) for s in ("opening", "tbr", "label", "scans")
    ]
    cap = 88_000_000 if long else 56_000_000
    policies = orders(long)
    records = []
    with patch.object(pricing, "CAP", cap):
        for policy in policies:
            for k, r in starts.items():
                single = policy.startswith("tbr")
                plan = pricing.proposal(
                    "tbr12" if single else "race", r, tbr[k], label[k], scans[k]
                )
                require(plan["remaining"] >= MINIMUM, "insufficient work")
                records.append(
                    {
                        **plan,
                        "rounds": int(policy[3:]) // 2 if single else len(policy),
                        "policy": policy,
                    }
                )
    require(len(records) == 640, "panel incomplete")
    return records, (starts, tbr, label)


def argv(pre, folder, row):
    cursors = [row["cursor0"], row["cursor1"]] if row["cursor"] else []
    donors = [row["donor"]] if row["donor"] else []
    cmd = command(
        pre,
        folder,
        row["source"],
        row["snapshot"],
        int(row["rounds"]),
        int(row["remaining"]),
        donors,
        cursors,
    )
    if cursors:
        i = cmd.index("--cursor-policy")
        cmd[i : i + 2] = ["--cursor-plan", row["policy"]]
    return cmd


def buy(r, inputs, root, pre, cpu, check):
    starts, tbr, label = inputs
    g, c = k = owner(r)
    p = r["policy"]
    folder = root / "live" / g / c / p
    cmd = argv(pre, folder, r)
    data, steps = purchase(pre, folder, cmd, cpu, check, starts[k])
    base = folder / "run"
    dual = bool(r["cursor"])
    if dual:
        for i in range(2):
            require(
                digest(base / f"cursor-{i:06d}.pb") == digest(Path(r[f"cursor{i}"])),
                "wrong opening",
            )
    if r["donor"]:
        require(
            digest(base / "donor-000000.pb") == digest(Path(r["donor"])), "wrong donor"
        )
    order = "".join(
        str(e["cursor"]) for e in ledger(base) if e["event"] == "search" and dual
    )
    require(not dual or (order.startswith("01") and p.startswith(order)), "schedule")
    total = r["spent"] + data["work"] + RESERVE
    require(
        r["spent"] + data["limit"] + RESERVE == r["cap"] and total <= r["cap"], "cap"
    )
    receipts = [starts[k], tbr[k], data]
    if dual:
        receipts.append(label[k])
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
    print(g, c, p, total, flush=True)
    return {
        "group": g,
        "case": c,
        "policy": p,
        "order": order,
        "cursors": r["cursor"],
        "spent": r["spent"],
        "total": total,
        "floor": floor,
        "issuer": issuer,
        **data,
    }


def launch(h, long, pre, check):
    root = h / "long" if long else h
    root.mkdir(exist_ok=True)
    files = [
        h / "admitted.json",
        h / "registered.json",
        h / "race/lock.json",
        *(h / "rights" / (k + ".json") for k in ("opening", "tbr", "label", "menu")),
    ]
    for f in files:
        verify_pins(f)
    rows, inputs = schedule(h, long)
    path = root / "schedule.tsv"
    save(path, rows, check)
    seal(
        root / "launch.json",
        [
            *files,
            Path(__file__).resolve(),
            Path(pricing.__file__).resolve(),
            path,
            pre / "bin/larch3",
            pre / "share/larch3/larch3_joint_replay.py",
        ],
        check,
    )
    print(root, "scheduled", len(rows), flush=True)
    return rows, inputs


def run(h, cpus, check):
    pre = install(h)
    book = {v: launch(h, v, pre, check) for v in (False, True)}
    paid = {False: [], True: []}
    files = {False: [], True: []}
    for seq in range(8):
        for long in (False, True):
            root = h / "long" if long else h
            policy = orders(long)[seq]
            rows, inputs = book[long]
            out = lanes(
                [x for x in rows if x["policy"] == policy],
                cpus,
                lambda x, cpu, inputs=inputs, root=root: buy(
                    x, inputs, root, pre, cpu, check
                ),
            )
            path = root / f"live-{policy}.tsv"
            save(path, out, check)
            paid[long].extend(out)
            files[long].append(path)
            if seq in (0, 2, 7):
                path = root / (
                    "probes.tsv"
                    if seq == 0
                    else "stops.tsv"
                    if seq == 2
                    else "live.tsv"
                )
                save(path, paid[long] if seq < 7 else paid[long][240:], check)
                files[long].append(path)
                if seq == 7:
                    path = root / "live-all.tsv"
                    save(path, paid[long], check)
                    files[long].append(path)
                path = root / (
                    "probes.json"
                    if seq == 0
                    else "stops.json"
                    if seq == 2
                    else "paid.json"
                )
                seal(path, [root / "launch.json", *files[long]], check)
                print(path, digest(path), flush=True)


if __name__ == "__main__":
    a = parser().parse_args()
    run(a.archive.resolve(), list(map(int, a.cpus.split(","))), a.check)
