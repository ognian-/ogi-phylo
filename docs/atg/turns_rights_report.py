"""Reconcile control prices, foresight losses and replayed repair outcomes."""

import argparse
from collections import defaultdict
from pathlib import Path

from turns_rights import previous, read_rows, require, seal, table, verify_pins


def sums(rows, *keys):
    return {f: sum(int(r[f] or 0) for r in rows) for f in keys}


def groups(rows, *keys):
    parts = defaultdict(list)
    for r in rows:
        parts[tuple(r[f] for f in keys)].append(r)
    yield from sorted(parts.items())


def independent(root, old):
    def index(path):
        return {
            (r["group"], r["checkpoint"], r["case"]): r
            for r in read_rows(path / "grade/trials.tsv")
            if r["method"] == "race"
        }

    current, past = index(root), index(old)
    for g, t in sorted({k[:2] for k in current}):
        rows = [(current[k], past[k]) for k in current if k[:2] == (g, t)]
        yield {
            "group": g,
            "point": t,
            "differences": sum(r["score"] != s["score"] for r, s in rows),
            **{
                f + "_" + h: value
                for i, h in enumerate(["shared", "separate"])
                for f, value in sums(
                    [z[i] for z in rows], "score", "jobs", "paid", "floor"
                ).items()
            },
        }


def schedule(root):
    for (g, m), rs in groups(
        read_rows(root / "schedules/regret.tsv"), "group", "method"
    ):
        yield {
            "group": g,
            "method": m,
            "miss": sum(int(r["regret"]) > 0 for r in rs),
            **sums(rs, "score", "optimum", "regret", "third", "fourth"),
        }


def beams(root):
    for dataset, f in [("historical", "screen"), ("dynamic", "exact")]:
        rows = read_rows(root / dataset / (f + ".tsv"))
        for (w, ctx), rs in groups(rows, "width", "context"):
            updates = [r for r in rs if int(r["jobs"])]
            yield {
                "panel": dataset,
                "width": w,
                "context": ctx,
                "n": len(rs),
                "strict": sum(int(r["room"]) > 0 for r in rs),
                "hit": sum(int(r["gain"]) > 0 for r in rs),
                **sums(rs, "gain", "room", "expanded"),
                "revisions": len(updates),
                **sums(updates, "inside", "outside", "updated", "nodes"),
            }


def repair(root):
    rows = read_rows(root / "bridge/receipts.tsv")
    for (k,), rs in groups(rows, "id"):
        base = next(r for r in rs if r["arm"] == "plain")
        quote = next(r for r in rs if r["arm"] == "repair")
        require(
            int(quote["delivery"]) < int(base["delivery"]), "non-improving admission"
        )
        for r in rs:
            require(
                r["arm"] != "original" or r["final"] == base["final"], "source control"
            )
            ref = (
                next(x for x in rs if x["arm"] == "pinned")
                if r["arm"] == "hold"
                else base
            )
            yield {
                **r,
                "delta": int(r["final"]) - int(base["final"]),
                "matched": int(r["final"]) - int(ref["final"]),
                "excess": int(r["work"]) - int(ref["work"]),
            }


def run(archive, check):
    root = archive / "rights"
    old = previous(archive) / "rights"
    paths = [
        old / "grade/audit.json",
        *(
            root / p
            for p in (
                "grade/audit.json",
                "schedules/audit.json",
                "historical/screen.json",
                "dynamic/exact.json",
                "bridge/finished.json",
            )
        ),
    ]
    for f in paths:
        verify_pins(f)
    base = root / "report"
    base.mkdir(exist_ok=True)
    records = list(repair(root))
    summary = []
    for (arm,), rs in groups(records, "arm"):
        summary.append(
            {
                "arm": arm,
                "n": len(rs),
                "verified": sum(bool(r["lower"]) for r in rs),
                "wins": sum(int(r["delta"]) < 0 for r in rs),
                "losses": sum(int(r["delta"]) > 0 for r in rs),
                **sums(
                    rs,
                    "before",
                    "delivery",
                    "final",
                    "delta",
                    "matched",
                    "lower",
                    "work",
                    "excess",
                    "producer",
                    "verify",
                    "accepted",
                ),
            }
        )
    outputs = {
        "independent": list(independent(root, old)),
        "schedule": list(schedule(root)),
        "beams": list(beams(root)),
        "repair": records,
        "summary": summary,
    }
    for key, rows in outputs.items():
        dest = base / (key + ".tsv")
        table(dest, rows, check=check or dest.exists())
        paths.append(dest)
    seal(base / "audit.json", [Path(__file__).resolve(), *paths], check)


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("archive", type=Path)
    cli.add_argument("--check", action="store_true")
    args = cli.parse_args()
    run(args.archive.resolve(), args.check)
