"""Align two installations at the paid probes; compare horizon reversals on common founders."""

from collections import defaultdict
from pathlib import Path

from alternatives_rights import read_rows, verify_pins
from construct_panel_donors import seal
from frontier_actions import digest, ledger, require
from reversals_panel_grade import key
from reversals_panel_live import LONG, SHORT
from reversals_panel_start import parser
from stitches_rights import save


def rank(cost):
    return int(cost[1] < cost[0])


def reversal(old, new):
    a = old[0] - old[1]
    b = new[0] - new[1]
    return {
        "old_delta": a,
        "new_delta": b,
        "strict_reversal": int(a * b < 0),
        "lost": new[rank(old)] - min(new),
        "tied": int(not a or not b),
    }


def stream(root):
    marks = defaultdict(list)
    for r in read_rows(root / "marks.tsv"):
        marks[key(r)].append(r)
    return marks, {key(r): r for r in read_rows(root / "live.tsv")}


def compare(left, right):
    fields = (
        "jobs",
        "cursor",
        "start",
        "price",
        "left",
        "right",
        "binding",
        "witness",
        "source",
        "generation",
    )
    return all(a[k] == b[k] for a, b in zip(left, right, strict=True) for k in fields)


def run(h, check):
    paths = [h / "complete.json"]
    for d in (h, h / "long"):
        paths.extend(
            d / (k + ".json") for k in ("summary", "decomposition", "audit", "paid")
        )
    for p in paths:
        verify_pins(p)
    (short, x), (long, y) = stream(h), stream(h / "long")
    rows = []
    for group in ("base", "multi"):
        for i in range(16):
            c = f"test-{i:03d}"
            a, b = short[group, c, SHORT[0]], long[group, c, LONG[0]]
            info = {
                "group": group,
                "case": c,
                "probes": int(compare(a[:2], b[:2])),
                "spent_delta": int(b[1]["used"]) - int(a[1]["used"]),
            }
            for family, idx in [("commit", 0), ("return", 2)]:
                old = [int(x[group, c, SHORT[j]]["price"]) for j in (idx, idx + 1)]
                new = [int(y[group, c, LONG[j]]["price"]) for j in (idx, idx + 1)]
                attrs = reversal(old, new)
                rows.append(
                    {
                        **info,
                        "family": family,
                        "old0": old[0],
                        "old1": old[1],
                        "new0": new[0],
                        "new1": new[1],
                        **attrs,
                    }
                )
    counts = []
    for hzn, data in [("short", x), ("long", y)]:
        for (g, c, p), r in data.items():
            run = Path(r["folder"]) / "run"
            events = [
                e
                for s in ledger(run)
                if s["event"] == "search"
                for e in ledger(run / s["dir"])
                if e["event"] == "enrichment-job" and e["kind"] == "regional"
            ]
            require(
                not (hzn == "short" and p.isdigit() and events),
                "wide fallback in early controls",
            )
            counts.append(
                {
                    "horizon": hzn,
                    "group": g,
                    "case": c,
                    "policy": p,
                    "events": len(events),
                    "work": sum(int(e["work"]) for e in events),
                    "stop": ",".join(e["stop"] for e in events),
                }
            )
    for name, payload in [("horizons", rows), ("regional", counts)]:
        target = h / (name + ".tsv")
        save(target, payload, check)
        paths.append(target)
    seal(h / "horizons.json", [*paths, Path(__file__).resolve()], check)
    print(sum(r["probes"] for r in rows) // 2, len(counts), digest(h / "horizons.json"))


if __name__ == "__main__":
    a = parser().parse_args()
    run(a.archive.resolve(), a.check)
