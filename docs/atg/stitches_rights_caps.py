"""Diagnostic smaller-side caps on the original witness, never used to steer."""

from pathlib import Path

from alternatives_rights import read_rows, verify_pins
from construct_panel_donors import lanes, seal
from frontier_actions import require
from stitches_rights import configuration, installed, owner, save
from stitches_rights_choices import quote


def run(archive, cpus, check):
    root = archive / "rights"
    base = root / "limits"
    base.mkdir(exist_ok=True)
    pre = installed(archive)
    files = [
        root / p
        for p in ["choices.json", "primary/dispatch.json", "integrated/dispatch.json"]
    ]
    for f in files:
        verify_pins(f)
    files.append(Path(__file__).resolve())
    original = [r for r in read_rows(root / "scans.tsv") if r["mode"] == "original"]

    def screen(r, cpu):
        g, c = owner(r)
        p = base / g / c
        results = []
        optimum = None
        previous = None
        for k in (0, 1, 4, 8, 16, 32):
            data = (
                quote(pre, Path(r["input"]), p / str(k), k, cpu, check)
                if k != 32
                else r
            )
            best = int(data["best"])
            if k == 0:
                require(not int(data["skipped"]), "incomplete full search")
                optimum = best
                previous = int(data["start"])
            else:
                require(optimum <= best <= previous, "non-monotone shortlist")
                previous = best
            results.append(
                {
                    "group": g,
                    "case": c,
                    "k": k,
                    "optimum": optimum,
                    "regret": best - optimum,
                    **{
                        f: int(data[f])
                        for f in (
                            "start",
                            "best",
                            "pairs",
                            "evaluated",
                            "pruned",
                            "skipped",
                            "work",
                        )
                    },
                    "pin": data["pin"],
                }
            )
        return results

    result = [r for records in lanes(original, cpus, screen) for r in records]
    dest = base / "cap.tsv"
    save(dest, result, check)
    seal(base / "audit.json", [*files, dest], check)


if __name__ == "__main__":
    args = configuration().parse_args()
    run(args.archive.resolve(), list(map(int, args.cpus.split(","))), args.check)
