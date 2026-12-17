"""Measure decay of endpoint opportunities along unchanged ordinary continuations."""

from pathlib import Path

from alternatives_rights import read_rows, verify_pins
from repairs_rights import configuration, require, seal, table
from repairs_rights_grade import index, pairs


def ends(root, label, through):
    receipts = index(root, label + "/paid")
    for (g, c), rows in pairs(read_rows(root / label / "audit.tsv"), "group", "case"):
        setup = {(r["width"], r["context"]): r for r in rows}
        r = setup["2", "1"]
        receipt = receipts.get((g, c), {})
        yield {
            "group": g,
            "case": c,
            "through": through,
            "before": int(r["before"]),
            "price": int(r["candidate"]),
            "direct": int(setup["2", "0"]["candidate"]),
            "wide": int(setup["8", "1"]["candidate"]),
            "exact": int(r["exact"]),
            "realized": int(r["realized"]),
            "work": int(receipt.get("work", 0)),
            "count": int(receipt.get("count", 0)),
        }


def run(archive, check):
    root = archive / "rights"
    base = root / "cuts"
    files = [root / p / "audit.json" for p in ("entry", "terminal", "cuts")]
    for f in files:
        verify_pins(f)
    keys = ["through", "before", "price", "direct", "wide", "exact", "count"]
    cases = [*ends(root, "entry", 0), *ends(root, "terminal", 8)]
    for r in read_rows(base / "paid.tsv"):
        cases.append(
            {
                "group": r["group"],
                "case": r["case"],
                **{k: int(r[k]) for k in keys},
                "realized": int(r["score"]),
                "work": int(r["paid"]) - int(r["prefix"]),
            }
        )
    outcomes = []
    for (g, n), rs in pairs(cases, "group", "through"):
        require(len(rs) == (64 if g == "base" else 16), "missing states")
        require(
            all(r["exact"] <= r["realized"] <= r["price"] for r in rs), "unattained"
        )
        outcomes.append(
            {
                "group": g,
                "through": n,
                "n": len(rs),
                "eligible": sum(r["exact"] < r["before"] for r in rs),
                "trigger": sum(r["count"] > 0 for r in rs),
                **{k: sum(r[k] for r in rs) for k in [*keys[1:], "realized", "work"]},
            }
        )
    for name, rows in [("timeseries", cases), ("summary", outcomes)]:
        path = base / (name + ".tsv")
        table(path, rows, check=check or path.exists())
        files.append(path)
    seal(base / "windows.json", [Path(__file__).resolve(), *files], check)


if __name__ == "__main__":
    cli = configuration()
    args = cli.parse_args()
    run(args.archive.resolve(), args.check)
