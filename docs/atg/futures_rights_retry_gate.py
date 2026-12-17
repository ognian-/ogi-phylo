"""Post hoc test of requiring a successful smaller retry before a larger one."""

from pathlib import Path

from alternatives_rights import read_rows, verify_pins
from construct_panel_donors import seal
from frontier_actions import require
from futures_rights import CAP, RESERVE, configuration
from futures_rights_report import sumrows
from stitches_rights import owner, save


def keep(r, accepted):
    return r["phase"] == "small" or accepted


def run(archive, check):
    root = archive / "rights/retry"
    verify_pins(root / "retry.json")
    responses = read_rows(root / "responses.tsv")
    owners = read_rows(root / "owners.tsv")
    cases = []
    for r in owners:
        g, c = owner(r)
        m = r["mode"]
        available = [q for q in responses if owner(q) == (g, c) and q["mode"] == m]
        success = False
        floor = int(r["prior"])
        used = int(r["paid"]) + int(r["headers"])
        count = 0
        for q in available:
            if keep(q, success):
                used += int(q["work"])
                count += 1
                if int(q["verified"]):
                    floor = max(floor, int(q["floor"]))
                    success = True
        require(
            floor <= int(r["revised"]) and used <= int(r["gross"]) <= CAP - RESERVE,
            "counterfactual",
        )
        cases.append(
            {
                "group": g,
                "case": c,
                "mode": m,
                "original": int(r["prior"]),
                "revised": int(r["revised"]),
                "gated": floor,
                "forgone": int(r["revised"]) - floor,
                "extra": used - int(r["paid"]),
                "avoided": int(r["gross"]) - used,
                "attempts": count,
                "skipped": len(available) - count,
            }
        )
    summary = []
    for g, m in sorted({(r["group"], r["mode"]) for r in cases}):
        rows = [r for r in cases if r["group"] == g and r["mode"] == m]
        summary.append({"group": g, "mode": m, **sumrows(rows, list(rows[0])[3:])})
    path = root / "gate.tsv"
    save(path, summary, check)
    seal(
        root / "gate.json", [root / "retry.json", Path(__file__).resolve(), path], check
    )


if __name__ == "__main__":
    args = configuration().parse_args()
    run(args.archive.resolve(), args.check)
