"""Audit donor transitions and exact counterfactual prices against native replay."""
from argparse import ArgumentParser
from collections import Counter, defaultdict
from pathlib import Path

from a15_founder import check, table
from a15_founder_native import digest
from b26_block_native import WORK, observations, verify
from b26_block_run import incidence, subsets
from b27_block_delta import METERS, Stream
from b27_block_freeze import FILES, opening
from b27_block_stress import stress
from t19_replan import literal_tree
from t20_menu import encode
from t25_response_acquire import Physical, writepins
import t26_live

FROZEN = "8c715be43686787e624814cbe29cf61c055dc7e6ab9deaa3ca386c665a64a41f"
KEY = "group packet step"
HEADER = {
    "menus": KEY+" delay price count factors blockers queries "+METERS+" "+WORK,
    "labels": KEY+" ban width current gap n avoidance private boundary",
}


def seal(out):
    frozen = out/"frozen"
    check(digest(frozen/"freeze.sha256") == FROZEN and
          (frozen/"freeze.sha256").read_text() == writepins(frozen, FILES),
          "changed prospective lock")


def snapshot(tool, e, obs, menu, stream, old, key, h, detail):
    result = stream.advance(menu)
    p, n, factors, names = result
    current = set(names)
    all_bans = current | old
    queries = sorted({s for b in all_bans for s in subsets(b)})
    answers, work = verify(tool, e, menu, result, queries, obs)
    c = stream.stats
    detail["menus"].append([*key, h, p, n, len(factors), len(names), len(queries),
                            *(c[f] for f in METERS.split()), *(work[f] for f in WORK.split())])
    for b in sorted(all_bans):
        gap, alt = answers[b]
        private, boundary = "-", "-"
        if b in current:
            private = sum(answers[b[:i]+b[i+1:]][1] for i in range(len(b)))
            boundary = private+alt
        detail["labels"].append([*key, encode(b), len(b), int(b in current), gap, alt,
                                 ",".join(map(str, incidence(b, answers))), private, boundary])
    return p, n, current


def run(tool, root, source, out):
    seal(out)
    e = Physical(root, "d10")
    obs = observations(e)
    detail = defaultdict(list)
    for g in range(10):
        base, _, choices = opening(e, source, g)
        path = t26_live.timeline(e, source, g)
        check(len(path) > 3, "missing forecast horizon")
        for j, choice in enumerate(choices):
            stream = Stream(e)
            menu = base | choice
            initial = previous = set()
            for h, row in enumerate(path):
                if h:
                    menu |= literal_tree(row["donor"])
                check(menu == row["free"] | (path[0]["held"]-choices[0]) | choice,
                      "missing donor rights")
                step = "stop" if h == len(path)-1 else h
                if j and step not in (0, 1, 2, "stop"):
                    continue
                p, n, previous = snapshot(tool, e, obs, menu, stream, initial | previous,
                                          (g, j, step), h, detail)
                if not h:
                    initial = previous
                if not j:
                    check((p, n) == (row["price"], row["count"]), "T27 score or mass")
        print("B27 group", g, "audited", len(detail["menus"]), "menus", flush=True)
    stress(tool, root, e, obs, out)
    for name in HEADER:
        table(out/(name+".tsv"), HEADER[name], detail[name])


if __name__ == "__main__":
    cli = ArgumentParser(description=__doc__)
    for name in ("tool", "root", "temporal", "out"):
        cli.add_argument(name, type=Path)
    args = cli.parse_args()
    run(args.tool, args.root, args.temporal, args.out)
