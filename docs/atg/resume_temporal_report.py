"""Reconcile path grades, paired physical prices and archived donor hashes."""

import argparse
from itertools import product
from pathlib import Path

from directed_geometry import check
from resume_temporal import MODES, sha, table
from resume_temporal_physical import ACTIVE
from shift_temporal_report import read, total


def all_masks():
    """Each winning quartet site changes all four outgoing Fitch masks."""

    def join(a, b):
        return a & b or a | b

    def score(a, b, c, d):
        return int(not a & b) + int(not c & d) + int(not (join(a, b) & join(c, d)))

    def outward(a, b, c, d):
        return (
            join(b, join(c, d)),
            join(a, join(c, d)),
            join(d, join(a, b)),
            join(c, join(a, b)),
        )

    cases = 0
    for a, b, c, d in product(range(1, 16), repeat=4):
        if score(a, b, c, d) <= score(a, d, b, c):
            continue
        cases += 1
        aa, dd, bb, cc = outward(a, d, b, c)
        check(
            all(
                x != y
                for x, y in zip(outward(a, b, c, d), (aa, bb, cc, dd), strict=True)
            ),
            "stable boundary",
        )
    check(cases == 1178, "quartet census")
    print("changed on each winning site", cases, "of", 15**4)


def historical(folder, verify):
    words = read(folder / "words.tsv")
    calls = read(folder / "calls.tsv")
    report = []
    for panel in ("historical", "hold"):

        def choose(rows, mode, panel=panel):
            return [
                r
                for r in rows
                if r["case"].startswith("fresh/") == (panel == "hold")
                and r["policy"] == mode
            ]

        exact = choose(words, "wide")
        for mode in MODES:
            w, c = choose(words, mode), choose(calls, mode)
            check(len(w) == total(c, "trees"), "call count")
            loss = [
                int(a["terminal"]) - int(b["terminal"])
                for a, b in zip(w, exact, strict=True)
            ]
            check(min(loss) >= 0, "exhaustive lost")
            report.append(
                {
                    "panel": panel,
                    "mode": mode,
                    "cases": len(w),
                    "batches": len(c),
                    **{
                        name: total(w, name)
                        for name in (
                            "start",
                            "terminal",
                            "scans",
                            "local_checks",
                            "far_checks",
                            "stable",
                        )
                    },
                    "misses": sum(x > 0 for x in loss),
                    "loss": sum(loss),
                    "batch_work": total(c, "work"),
                    "peak": max(int(x["peak"]) for x in c),
                }
            )
    table(folder / "history.tsv", report, verify)
    print((folder / "history.tsv").read_text())


def fresh(q, folder, verify, live):
    words = read(folder / "physical.tsv")
    data = {(r["case"], r["arm"], r["policy"]): r for r in words}
    locked = {(r["case"], r["method"]): r for r in read(q / "spectral/donors.tsv")}
    report = []
    for mode in MODES:
        timing = ACTIVE[mode]
        sources = [r for r in words if r["arm"] == "initial" and r["policy"] == mode]
        children = [r for r in words if r["arm"] == "neutral" and r["policy"] == mode]
        check(len(children) == 64 and len(sources) == 63, "wrong count")
        for c in children:
            key = c["case"]
            donor = locked[key, timing]
            check(
                donor["price"] == c["terminal"]
                and donor["sha"] == c["digest"]
                and locked[key, "neutral"]["sha"] == c["source"],
                "frozen offer",
            )
            if live:
                run = q / "active" / key / timing / "run"
                for i, field in enumerate(("source", "digest")):
                    check(
                        sha((run / f"construct-{i:06}.pb").read_bytes()) == c[field],
                        "live donor",
                    )
        subset = [data[r["case"], "neutral", mode] for r in sources]
        diff = [
            int(a["terminal"]) - int(b["terminal"])
            for a, b in zip(sources, subset, strict=True)
        ]
        for label, rows in (
            ("initial", sources),
            ("paired", subset),
            ("all", children),
        ):
            report.append(
                {
                    "mode": mode,
                    "panel": label,
                    "n": len(rows),
                    **{
                        name: total(rows, name)
                        for name in (
                            "initial",
                            "terminal",
                            "scans",
                            "far_checks",
                            "stable",
                            "work",
                            "neutral_work",
                        )
                    },
                    "fused": total(rows, "fused_work") if label != "initial" else "",
                    "different_from_wide": sum(
                        r["digest"] != data[r["case"], r["arm"], "wide"]["digest"]
                        for r in rows
                    ),
                }
            )
        print(
            mode,
            "active wins ties losses net",
            sum(x > 0 for x in diff),
            diff.count(0),
            sum(x < 0 for x in diff),
            sum(diff),
        )
    table(folder / "fresh.tsv", report, verify)
    print((folder / "fresh.tsv").read_text())


if __name__ == "__main__":
    cli = argparse.ArgumentParser()
    cli.add_argument("archive", type=Path)
    cli.add_argument("--check", action="store_true")
    cli.add_argument("--live", action="store_true")
    args = cli.parse_args()
    base = args.archive.resolve()
    all_masks()
    historical(base / "temporal", args.check)
    fresh(base, base / "temporal", args.check, args.live)
