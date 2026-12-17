"""Audit controls and the matched long ladder when two paths own the same literal.

Resident proof reuse is keyed by the paid commitment, arm and allowances. The
first physical directory can differ from another method's paid directory. Bind
the two through identical witnessed bytes and commitments before the path audit.
"""

import argparse
from pathlib import Path
from unittest.mock import patch

import repairs_panel_audit as original
import repairs_panel_ladder as ladder
from construct_panel_donors import seal
from frontier_actions import digest, read, require, table
from geo_actions import affinity


def bind(result, paid):
    short = paid[-1]
    if short["step"] != "terminal":
        return short
    best = min(paid[:-1], key=lambda x: int(x["score"]))
    folder = Path(short["folder"])
    receipt = read(folder / "check.stdout")
    request = read(folder / "request.json")
    source = Path(short["source"])
    winner = Path(best["witness"])
    require(
        str(winner) == result["witness"]
        and short["arm"] == best["arm"] == request["arm"]
        and receipt["source_file_sha256"]
        == digest(source)
        == digest(winner)
        == best["literal"]
        and request["owner"]
        == digest(source.parent / "COMMIT.txt")
        == digest(winner.parent / "COMMIT.txt")
        == best["commit"]
        and request["sequence"] == "128000/1000000,256000/1000000"
        and request["limit"] == int(short["limit"]),
        "unpaid terminal alias",
    )
    return {**short, "source": str(winner)}


def run(d, cpus, check):
    root = d / "panel/control"
    aliases = []
    audit = original.audit

    def owned(result, spec, orders, quotes, usage, lookup, *args):
        paid = [lookup[b["folder"]] for b in usage]
        final = bind(result, paid)
        short = paid[-1]
        if short["source"] != final["source"]:
            aliases.append(
                {
                    "case": result["case"],
                    "method": result["method"],
                    "directory": short["folder"],
                    "physical": short["source"],
                    "paid": final["source"],
                    "literal": digest(Path(final["source"])),
                    "commit": digest(Path(final["source"]).parent / "COMMIT.txt"),
                }
            )
        routed = {**lookup, short["folder"]: final}
        return audit(result, spec, orders, quotes, usage, routed, *args)

    with patch.object(original, "audit", owned):
        original.run(d, "control", check)
    manifest = root / "aliases.tsv"
    table(manifest, aliases, check=check or manifest.exists())
    grade = ladder.grade

    def matched(d, root, result, paid, spec, cpu, check):
        terminal = bind(result, paid)
        # Recheck completed native attempts on restart without reissuing them.
        existing = root / spec["case"] / "check.stdout"
        return grade(
            d,
            root,
            result,
            [*paid[:-1], terminal],
            spec,
            cpu,
            check or existing.is_file(),
        )

    with patch.object(ladder, "grade", matched):
        ladder.run(d, "control", cpus, check)
    seal(
        root / "matched.json",
        [
            Path(__file__),
            manifest,
            root / "audit.json",
            d / "panel/ladder/control/summary.json",
        ],
        check,
    )


if __name__ == "__main__":
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("q", type=Path)
    p.add_argument("--check", action="store_true")
    p.add_argument("--cpus", default="0,1")
    args = p.parse_args()
    run(args.q.resolve(), affinity(args.cpus), args.check)
