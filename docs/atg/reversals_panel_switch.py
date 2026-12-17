"""Attribute pairwise switches to published cursor values versus shared-chart surplus."""

from collections import defaultdict
from pathlib import Path

from alternatives_rights import read_rows, verify_pins
from construct_panel_donors import seal
from frontier_actions import digest, ledger, require
from reversals_panel_grade import key
from reversals_panel_start import parser
from stitches_rights import save


def account(fork, local, score, offers):
    best = min(fork, *local)
    literal = min([fork, *[e["TOTAL"] for e in offers]])
    require(score <= literal and score <= best, "missing owner after offer")
    return {
        "local": best,
        "offer": literal,
        "chart": best - score,
        "beyond": literal - score,
    }


def summarize(trail, folder, score, index):
    end = trail[-1]
    fork = int(trail[index - 1]["price"])
    local = [int(end[k]) for k in ("left", "right")]
    offers = []
    chart = fork
    for i, step in enumerate(trail[index:], index):
        for e in ledger(folder / "run" / f"search-{i:06d}"):
            if e["event"] != "enrichment-offer" or not e.get("settled", False):
                continue
            require(
                e["start_TOTAL"] == chart
                and e["recombined_strict"]
                == (e["settled_TOTAL"] < min(chart, e["TOTAL"])),
                "wrong settlement",
            )
            chart = e["settled_TOTAL"]
            offers.append(e)
        require(chart == int(step["price"]), "untracked settlement")
    require(chart == score, "missed price")
    strict = [e for e in offers if e["recombined_strict"]]
    return {
        **account(fork, local, score, offers),
        "proposed": len(offers),
        "strict": len(strict),
        "strict_sum": sum(
            min(e["start_TOTAL"], e["TOTAL"]) - e["settled_TOTAL"] for e in strict
        ),
        "repair": sum(e["chart_repair_products"] for e in offers),
    }


def run(h, long, check):
    root = h / "long" if long else h
    files = [root / "audit.json", root / "paid.json"]
    for p in files:
        verify_pins(p)
    marks = defaultdict(list)
    for r in read_rows(root / "marks.tsv"):
        marks[key(r)].append(r)
    live = {key(r): r for r in read_rows(root / "live.tsv")}
    out = []
    for r in read_rows(root / "switches.tsv"):

        def variant(p, r=r):
            k = r["group"], r["case"], r[p]
            trail = marks[k]
            i = min(5 if long else 3, len(trail))
            if not int(r["eligible"]):
                i = min(
                    i,
                    len(marks[r["group"], r["case"], r["keep"]]),
                    len(marks[r["group"], r["case"], r["turn"]]),
                )
            return summarize(trail, Path(live[k]["folder"]), int(live[k]["price"]), i)

        a, b = variant("keep"), variant("turn")
        move = a["local"] - b["local"]
        literal = a["offer"] - b["offer"]
        chart = b["chart"] - a["chart"]
        beyond = b["beyond"] - a["beyond"]
        require(move + chart == int(r["saving"]) == literal + beyond, "not additive")
        out.append(
            {
                **r,
                "local": move,
                "chart": chart,
                "literal": literal,
                "beyond": beyond,
                **{"keep_" + k: v for k, v in a.items()},
                **{"turn_" + k: v for k, v in b.items()},
            }
        )
    path = root / "decomposition.tsv"
    save(path, out, check)
    seal(root / "decomposition.json", [*files, Path(__file__).resolve(), path], check)
    print(root, len(out), digest(root / "decomposition.json"))


if __name__ == "__main__":
    cli = parser()
    cli.add_argument("--long", action="store_true")
    a = cli.parse_args()
    run(a.archive.resolve(), a.long, a.check)
