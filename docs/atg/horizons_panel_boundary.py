"""Exploratory one-factor proof-production sweep on two equally priced grammar owners."""

from pathlib import Path

from alternatives_rights import read_rows, verify_pins
from construct_panel_donors import lanes, seal
from frontier_actions import digest, ledger, require
from horizons_panel_audit import bind
from horizons_panel_start import command, install, parser
from stitches_rights import MINIMUM, purchase, save
from stitches_rights_grade import inspect


def run(h, cpus, check):
    root = h / "long"
    verify_pins(root / "review.json")
    out = h / "boundary"
    out.mkdir(exist_ok=True)
    by_policy = {
        x["policy"]: x
        for x in read_rows(root / "live-all.tsv")
        if x["group"] == "multi" and x["case"] == "test-003"
    }
    source = next(
        x["source"]
        for x in read_rows(root / "schedule.tsv")
        if x["group"] == "multi" and x["case"] == "test-003"
    )
    pre = install(h)
    jobs = []
    for policy in ("01000000", "01111111"):
        x = by_policy[policy]
        cp = Path(x["checkpoint"])
        for grant in (
            192000,
            224000,
            240000,
            248000,
            252000,
            256000,
            260000,
            264000,
            272000,
            288000,
        ):
            jobs.append(
                {
                    "policy": policy,
                    "grant": grant,
                    "checkpoint": str(cp),
                    "source": digest(cp / "source.pb"),
                    "witness": digest(cp / "witness.pb"),
                    "used": int(x["total"]),
                    "before": int(x["floor"]),
                }
            )
    require(
        len({x["witness"] for x in jobs}) == 1
        and len({x["source"] for x in jobs}) == 2,
        "unexpected controls",
    )
    save(out / "plan.tsv", jobs, check)
    seal(
        out / "lock.json",
        [
            out / "plan.tsv",
            root / "review.json",
            Path(__file__).resolve(),
            pre / "bin/larch3",
        ],
        check,
    )

    def launch(r, cpu):
        folder = out / r["policy"] / str(r["grant"])
        basis = by_policy[r["policy"]]
        cmd = command(pre, folder, source, r["checkpoint"], 0, MINIMUM)
        cmd = cmd[: cmd.index("--proof-work")] + [
            "--final-proofs",
            f"{r['grant']}/1000000",
        ]
        require(r["used"] + MINIMUM <= 88_000_000, "insufficient work")
        data, _ = purchase(pre, folder, cmd, cpu, check, basis)
        result = inspect(str(folder))
        payment = bind(folder, pre)
        (event,) = [e for e in ledger(folder / "run") if e["event"] == "proof"]
        require(
            result["total"] == int(basis["price"])
            and digest(Path(result["witness"])) == r["witness"]
            and result["work"] == data["work"] <= MINIMUM,
            "witness/charge changed",
        )
        header = (folder / "run" / event["dir"] / "proof.txt").open().readline()
        meta = dict(field.split("=", 1) for field in header.split() if "=" in field)
        return {
            **r,
            "phase": meta["phase"],
            "compact": event["compact_status"],
            "verified": int(event["verified"]),
            "published": result["lower"],
            "retained": max(r["before"], result["lower"]),
            "production": event["work"],
            "verify": event["verify_work"],
            "charge": data["work"],
            "total": r["used"] + data["work"],
            "receipt": result["receipt"],
            "native": payment["native"],
            "replay": payment["replay"],
        }

    rows = lanes(jobs, cpus, launch)
    save(out / "results.tsv", rows, check)
    seal(out / "summary.json", [out / "lock.json", out / "results.tsv"], check)
    print(digest(out / "summary.json"))


if __name__ == "__main__":
    a = parser().parse_args()
    run(a.archive.resolve(), list(map(int, a.cpus.split(","))), a.check)
