"""On the replication cohort purchase three routes with independent retained owners."""

from pathlib import Path

import horizons_panel_live as panel
from alternatives_rights import verify_pins
from construct_panel_donors import lanes, seal
from frontier_actions import digest, ledger, read, require
from horizons_guard_open import install
from horizons_panel_start import parser
from stitches_rights import owner, purchase, save


def execute(study, cpus, check):
    target = study / "guard"
    verify_pins(target / "lock.json")
    pre = install(target)
    schedule, (starts, tbr, labels) = panel.schedule(target)
    token = study / "value/native.txt"
    model = token.read_text().strip()
    seal(
        target / "trial.json",
        [
            target / "lock.json",
            Path(__file__).resolve(),
            Path(panel.__file__).resolve(),
            token,
            pre / "bin/larch3",
            pre / "share/larch3/larch3_joint_replay.py",
        ],
        check or (target / "trial.json").exists(),
    )
    take = [r for r in schedule if r["policy"] == "0100"]
    control = [r for r in schedule if r["policy"] == "tbr24"]
    require(len(take) == len(control) == 80, "paired roster")

    def buy(r, cpu):
        method = r["method"]
        g, c = k = owner(r)
        folder = target / "live" / method / g / c
        cmd = panel.argv(pre, folder, r)
        dual = method != "tbr24"
        if dual:
            offset = cmd.index("--cursor-plan")
            cmd[offset : offset + 2] = ["--cursor-horizon", model, "--cursor-review", 1]
            if method == "half":
                cmd.extend(["--cursor-stop", 500000])
        data, steps = purchase(pre, folder, cmd, cpu, check, starts[k])
        records = ledger(folder / "run")
        report = read(folder / "run/RESULT.json")
        decisions = [e for e in records if e["event"] == "cursor-decision"]
        order = "".join(
            str(e["cursor"]) for e in records if dual and e["event"] == "search"
        )
        paid = [data, starts[k], tbr[k]]
        if dual:
            paid.append(labels[k])
            require(order.startswith("01") and len(order) <= 4, "cursor schedule")
            for i in range(2):
                require(
                    digest(folder / f"run/cursor-{i:06d}.pb")
                    == digest(Path(r[f"cursor{i}"])),
                    "wrong initial positions",
                )
        stop = int(report.get("cursor_stopped", False))
        require(
            stop == sum(int(d["stop"]) for d in decisions)
            and all(
                d["stop"]
                == (
                    method == "half"
                    and d["complete"]
                    and max(d["return0"], d["return1"]) <= 500000
                )
                for d in decisions
            ),
            "voluntary stop",
        )
        total = r["spent"] + data["work"] + r["reserve"]
        floor = max(int(p["lower"] or 0) for p in paid)
        require(
            r["cap"] == r["spent"] + data["limit"] + r["reserve"] >= total
            and floor
            <= data["price"]
            == steps[-1]["total"]
            == min(int(p["price"]) for p in paid),
            "owner or bill",
        )
        return {
            "group": g,
            "case": c,
            "method": method,
            "order": order,
            "stopped": stop,
            "total": total,
            "floor": floor,
            **data,
        }

    files = [target / "trial.json"]
    for method, entries in (("half", take), ("review", take), ("tbr24", control)):
        tasks = [{**r, "method": method} for r in entries]
        files.append(target / (method + ".tsv"))
        done = lanes(tasks, cpus, buy)
        save(files[-1], done, check)
        print(method, len(done), sum(r["stopped"] for r in done), flush=True)
    seal(target / "bills.json", files, check)


if __name__ == "__main__":
    a = parser().parse_args()
    execute(a.archive.resolve(), list(map(int, a.cpus.split(","))), a.check)
