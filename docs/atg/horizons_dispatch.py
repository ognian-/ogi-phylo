"""Pay the native horizon policies using exactly the frozen paired inputs."""

from pathlib import Path

import horizons_panel_live as panel
import stitches_rights as purchases
from alternatives_rights import read_rows, verify_pins
from construct_panel_donors import lanes, seal
from frontier_actions import digest, ledger, read, require
from horizons_panel_start import parser
from stitches_rights import collection, owner, purchase, save

METHODS = ("native_stop", "native_review", "native_fixed", "native_fixed_stop")
PERIOD = {"short": 1, "long": 3}


def register(h, pre, check):
    target = h / "dispatch"
    target.mkdir(exist_ok=True)
    files = [
        Path(__file__).resolve(),
        Path(panel.__file__).resolve(),
        Path(purchases.__file__).resolve(),
        pre / "bin/larch3",
        pre / "share/larch3/larch3_joint_replay.py",
        h / "value/native.txt",
    ]
    for horizon in PERIOD:
        home = h / "panel" / ("long" if horizon == "long" else "")
        model = h / "value" / horizon
        for manifest in (
            home / "launch.json",
            model / "choices.json",
            h / "value/training.json",
        ):
            verify_pins(manifest)
            files.append(manifest)
        files.extend(
            [home / "schedule.tsv", model / "choices.tsv", model / "votes.tsv"]
        )
    launch = target / "native.json"
    seal(launch, sorted(set(files)), check or launch.exists())
    print("sealed", digest(launch), flush=True)


def execute(h, pre, cpus, horizon, method, check):
    root = h / "dispatch"
    home = h / "panel" / ("long" if horizon == "long" else "")
    target = root / horizon
    target.mkdir(exist_ok=True)
    starts, tbr, label = [
        collection(h / "panel/rights", s) for s in ("opening", "tbr", "label")
    ]
    period = PERIOD[horizon]
    reference = "01" + "0" * (period * 2)
    jobs = [r for r in read_rows(home / "schedule.tsv") if r["policy"] == reference]
    model = h / "value"
    token = (model / "native.txt").read_text().strip()
    policies = {
        (owner(r), r["method"]): r["policy"]
        for r in read_rows(model / horizon / "choices.tsv")
    }
    votes = {
        (owner(r), r["prefix"]): r for r in read_rows(model / horizon / "votes.tsv")
    }
    require(len(jobs) == 80 and len(votes) == 240, "wrong panel")
    review = method in ("native_stop", "native_review")
    stopping = method.endswith("_stop")

    def buy(r, cpu):
        g, c = k = owner(r)
        folder = root / "live" / horizon / method / g / c
        cmd = panel.argv(pre, folder, r)
        at = cmd.index("--cursor-plan")
        cmd[at : at + 2] = ["--cursor-horizon", token]
        if review:
            cmd.extend(["--cursor-review", period])
        if stopping:
            cmd.extend(["--cursor-stop", 1_000_000])
        data, steps = purchase(pre, folder, cmd, cpu, check, starts[k])
        base = folder / "run"
        header = read(base / "RESULT.json")
        for i in range(2):
            require(
                digest(base / f"cursor-{i:06d}.pb") == digest(Path(r[f"cursor{i}"])),
                "opening",
            )
        require(digest(base / "donor-000000.pb") == digest(Path(r["donor"])), "donor")
        order = ""
        n = 0
        for event in ledger(base):
            if event["event"] == "search":
                order += str(event["cursor"])
            if event["event"] == "cursor-decision":
                n += 1
                expected = votes[k, order]
                for field in expected:
                    if field in ("group", "case", "prefix"):
                        continue
                    want = int(expected[field])
                    if field == "stop" and not stopping:
                        want = 0
                    require(
                        event[field] == want, (folder, order, field, event[field], want)
                    )
        if method == "native_fixed_stop":
            planned = (
                "01"
                if policies[k, "native_stop"] == "01"
                else policies[k, "native_fixed"]
            )
        else:
            planned = policies[k, method]
        require(
            planned.startswith(order) and order.startswith("01"),
            (folder, planned, order),
        )
        require(header["cursor_decisions"] == n, "decision count")
        total = int(r["spent"]) + data["work"] + int(r["reserve"])
        require(
            total <= int(r["cap"]) and data["limit"] == int(r["remaining"]),
            "online cap",
        )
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
            "method": method,
            "policy": planned,
            "order": order,
            "cursors": r["cursor"],
            "decisions": n,
            "stopped": int(header["cursor_stopped"]),
            "spent": r["spent"],
            "total": total,
            "floor": floor,
            "issuer": issuer,
            **data,
        }

    rows = lanes(jobs, cpus, buy)
    path = target / (method + ".tsv")
    save(path, rows, check)
    print(
        "paid",
        horizon,
        method,
        len(rows),
        sum(int(r["stopped"]) for r in rows),
        digest(path),
        flush=True,
    )


def run(h, cpus, check):
    pre = h / "release/candidate"
    register(h, pre, check)
    for method in METHODS:
        for horizon in PERIOD:
            execute(h, pre, cpus, horizon, method, check)


if __name__ == "__main__":
    opts = parser().parse_args()
    run(opts.archive.resolve(), list(map(int, opts.cpus.split(","))), opts.check)
