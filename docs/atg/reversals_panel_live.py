"""Pay the five fixed continuations per horizon from the frozen common admission."""

from pathlib import Path
from unittest.mock import patch

import futures_rights_run as pricing
from alternatives_rights import verify_pins
from construct_panel_donors import lanes, seal
from frontier_actions import digest, ledger, require
from futures_rights import RESERVE
from response_schedule import save as declare
from reversals_panel_start import LONG as REGISTERED_LONG
from reversals_panel_start import SHORT, install, parser
from stitches_rights import MINIMUM, collection, command, owner, purchase, save

LONG = (*REGISTERED_LONG[:-1], "tbr32")


def schedule(h, long=False):
    inputs = h / "rights"
    starts, tbr, label, scans = [
        collection(inputs, s) for s in ("opening", "tbr", "label", "scans")
    ]
    cap = 88_000_000 if long else 56_000_000
    policies = LONG if long else SHORT
    records = []
    with patch.object(pricing, "CAP", cap):
        for policy in policies:
            for k, r in starts.items():
                if long and int(k[1][-3:]) >= 16:
                    continue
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
    require(len(records) == (160 if long else 400), "panel incomplete")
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


def run(h, cpus, long, check):
    amend = h / "amendment.json"
    declare(
        amend,
        {
            "long": list(LONG),
            "reason": "Prior installed native maximum 16 shared rounds. Replace proposed 20 rounds for the long TBR control by 16 before forced dispatch. All dual schedules unchanged.",
        },
        check,
    )
    root = h / "long" if long else h
    root.mkdir(exist_ok=True)
    files = [
        h / "registered.json",
        h / "race/lock.json",
        *(h / "rights" / (k + ".json") for k in ("opening", "tbr", "label", "menu")),
    ]
    for f in files:
        verify_pins(f)
    pre = install(h)
    policies = LONG if long else SHORT
    rows, inputs = schedule(h, long)
    path = root / "schedule.tsv"
    save(path, rows, check)
    seal(
        root / "launch.json",
        [
            *files,
            amend,
            Path(__file__).resolve(),
            Path(pricing.__file__).resolve(),
            path,
            pre / "bin/larch3",
            pre / "share/larch3/larch3_joint_replay.py",
        ],
        check,
    )
    print(root, "scheduled", len(rows), flush=True)
    paid = []
    pins = []
    for policy in policies:
        out = lanes(
            [x for x in rows if x["policy"] == policy],
            cpus,
            lambda x, cpu: buy(x, inputs, root, pre, cpu, check),
        )
        part = root / f"live-{policy}.tsv"
        save(part, out, check)
        pins.append(part)
        paid.extend(out)
    save(root / "live.tsv", paid, check)
    seal(root / "paid.json", [root / "launch.json", *pins, root / "live.tsv"], check)


if __name__ == "__main__":
    cli = parser()
    cli.add_argument("--long", action="store_true")
    a = cli.parse_args()
    run(a.archive.resolve(), list(map(int, a.cpus.split(","))), a.long, a.check)
