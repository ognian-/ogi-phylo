"""Exploratory 3M/1M retry on the earlier published witness after a full price commitment."""

from pathlib import Path
from unittest.mock import patch

import horizons_panel_proof as boost
from alternatives_rights import read_rows, verify_pins
from construct_panel_donors import lanes, seal
from frontier_actions import digest, require
from horizons_panel_start import command, install, parser
from stitches_rights import MINIMUM, save


def retry(pre, folder, source, room):
    require(room >= 8_000_000, "retry cannot fit")
    cmd = command(pre, folder, source, None, 0, max(MINIMUM, room))
    cmd[cmd.index("--online-work") + 1] = room
    cmd[cmd.index("--final-proofs") + 1] = "3000000/1000000"
    return cmd


def run(h, cpus, check):
    root = h / "boost"
    verify_pins(root / "lock.json")
    data = boost.design(h)
    jobs = [
        {
            **x,
            "production": 3_000_000 if x["room"] >= 8_000_000 else 0,
            "policy": "retry",
        }
        for x in data
        if x["policy"] == "first"
    ]
    require(len(jobs) == 160, "coverage")
    save(root / "retries.tsv", jobs, check)
    seal(
        root / "retry-lock.json",
        [
            root / "retries.tsv",
            root / "lock.json",
            Path(__file__).resolve(),
            install(h) / "bin/larch3",
        ],
        check,
    )
    with patch.object(boost, "proof_command", retry):
        rows = lanes(jobs, cpus, lambda x, cpu: boost.issue(h, x, cpu, check))
    require(
        all(r["verify_used"] <= 1_000_000 for r in rows), "retry verification overspent"
    )
    save(root / "retry.tsv", rows, check)
    # The unbought earlier receipt is used only now, as a diagnostic target.
    cases = []
    for long in (False, True):
        folder = h / "long" if long else h
        horizon = "long" if long else "short"
        earlier = {
            (x["group"], x["case"]): int(x["floor"])
            for x in read_rows(folder / "probes.tsv")
        }
        for x in rows:
            if x["horizon"] != horizon:
                continue
            before = earlier[x["group"], x["case"]]
            lost = max(0, before - x["floor"])
            cases.append({**x, "lost": lost, "recovered": min(lost, x["improved"])})
    save(root / "recovery.tsv", cases, check)
    seal(
        root / "retry.json",
        [root / f for f in ("retry-lock.json", "retry.tsv", "recovery.tsv")],
        check,
    )
    print(digest(root / "retry.json"), sum(r["attempts"] for r in rows))


if __name__ == "__main__":
    a = parser().parse_args()
    run(a.archive.resolve(), list(map(int, a.cpus.split(","))), a.check)
