#!/usr/bin/env python3
"""Check all d2 threshold transfers and schedules against the frozen A19 panel."""
import argparse
from collections import Counter
from itertools import permutations, product
import json
from pathlib import Path
from tempfile import TemporaryDirectory

from a15_d2_report import table
from grammar import PUBLICATION
from optimal import check
from projections import records


def ledger(source, key):
    rows = list(records(source))
    values = {tuple(int(r[k]) for k in key): r for r in rows}
    check(len(rows) == len(values), "duplicate evidence")
    return values


def geometry(inputs, stages):
    # Every current candidate cut must split the two colors of the
    # marked projection, even if it is credited by multiple sites.
    parts = dict(inputs["parts"])
    events = {x: dict(terms) for x, terms in inputs["events"]}
    sites = {s: cuts for s, mark, cuts in inputs["probes"]}
    hits = 0
    for stage in stages:
        owner, left, right = stage["mark"]
        if not owner:
            continue
        check(left and right and not left & right, "degenerate projected character")
        colors = (left, right)
        for site in stage["remove"]:
            for cut in sites[site]:
                slots = [j for j, c in enumerate(parts[owner]) if not c & ~cut]
                check(sum(parts[owner][j] for j in slots) == cut and cut in events[owner],
                      "foreign charged cut")
                m = sum(1 << j for j in slots)
                check(any(not x & ~m and not y & m for x, y in (colors, colors[::-1])),
                      "charged cut does not separate colors")
                hits += 1
    return hits


def schedules(stages, transfers):
    """Enumerate the complete product by visiting each order directly."""
    lengths = [len(item["remove"]) for item in stages[:-1]]
    base = stages[0]["row"][3]
    n = len(lengths)
    full = (1 << n)-1
    check(1 <= n <= 5 and not stages[-1]["remove"], "changed schedule size")
    expected = set()
    for mask in range(full+1):
        cap = base+2*sum(x for i, x in enumerate(lengths) if mask >> i & 1)
        available = [i+1 for i in range(n) if not mask >> i & 1] or [0]
        for j in available:
            for t in range(base, cap+1):
                expected.add((mask, j, t))
    check(set(transfers) == expected, "incomplete transfer table")
    for (mask, j, t), mass in transfers.items():
        check(min(mass) >= 0 and (not mass[0] if j else not any(mass[1:])), "bad transfer bins")
        # A higher target or removing more groups can only lower every bin.
        if t > base:
            prev = transfers[mask, j, t-1]
            check(all(x <= y for x, y in zip(mass, prev)), "nonmonotone credit")
        if j:
            for k in range(n):
                more = mask | 1 << k
                if k+1 != j and mask != more:
                    nxt = transfers[more, j, t]
                    check(all(x >= y for x, y in zip(mass, nxt)), "added credit after removal")
    for order in permutations(range(n)):
        name = "".join(str(j+1) for j in order)
        for policy in product((2, 3, 4), repeat=n):
            t, prefix, total = base, 0, 0
            for j, h in zip(order, policy):
                bins = transfers[prefix, j+1, t]
                total += sum(bins[1:h])
                prefix |= 1 << j
                t += lengths[j]*(h-2)
            total += transfers[full, 0, t][0]
            yield total, name, "".join(map(str, policy))


def verify(run, prior, *, write=False):
    source = run/"all"
    for src in sorted((prior/"all").glob("*.tsv")):
        check(src.read_bytes() == (source/src.name).read_bytes(), "changed A19 premise "+src.name)
    # A19 wrote the probe order 3, 107, 4. Native traverses 3, 4, 107.
    keys = ("box", "stage", "score")
    check(ledger(prior/"d2-low.tsv", keys) == ledger(source/"thresholds-low.tsv", keys),
          "incorrect paid partition")
    prior_cover = ledger(PUBLICATION/"A19-B19/d2-cover.tsv", ["box"])
    cover = ledger(source/"thresholds-cover.tsv", ["box"])
    check(len(cover) == 97 and cover.keys() == prior_cover.keys(), "wrong boxes")
    inputs = json.loads((prior/"anchors.json").read_text())
    oracles = {b: json.loads((prior/"oracle"/(str(b)+".json")).read_text())["stages"]
               for b in (3, 4, 5, 107)}
    hits = sum(geometry(inputs[str(b)], oracle) for b, oracle in oracles.items())
    check(hits, "no charged cuts")
    paths = ledger(source/"thresholds-paths.tsv", ["box", "prefix", "stage", "target"])
    winners = ledger(source/"thresholds-schedules.tsv", ["box", "reorder"])
    frozen = ledger(prior/"d2-adaptive.tsv", ["box", "high_thresholds"])
    check({key[0] for key in paths} == {3, 5} and len(winners) == 4 and len(frozen) == 486,
          "unexpected schedule boxes")
    selected = {}
    detail = []
    for b in (3, 5):
        transfers = {k[1:]: tuple(int(r[q]) for q in ("tail", "one", "two", "three"))
                     for k, r in paths.items() if k[0] == b}
        values = list(schedules(oracles[b], transfers))
        check(len(values) == 29160, "missing schedules")
        fixed = [(v, order, h) for v, order, h in values if order == "12345"]
        check(len(fixed) == 243 and all(v == int(frozen[b, int(h)]["upper"]) for v, o, h in fixed),
              "changed fixed-order transfer")
        for code, options in enumerate((fixed, values)):
            total, order, thresholds = min(options)
            row = winners[b, code]
            check((int(row["upper"]), row["order"], row["high_thresholds"]) ==
                  (total, order, thresholds), "incorrect best schedule")
            selected[b, code] = total
        best_order = {}
        for v, o, h in values:
            if o not in best_order or (v, h) < best_order[o]:
                best_order[o] = v, h
        detail.extend((b, o, h, v) for v, o, h in sorted((v, o, h) for o, (v, h) in best_order.items()))
    total = Counter()
    for (b,), old in prior_cover.items():
        row = cover[b,]
        native, low, fixed = (int(old[k]) for k in ("upper", "low", "adaptive"))
        check(fixed == min(low, selected.get((b, 0), low)), "wrong fixed assembly")
        upper = min(fixed, selected.get((b, 1), fixed))
        check([int(row[k]) for k in ("A19", "low", "fixed", "upper")] == [native, low, fixed, upper],
              "wrong bound")
        check(int(row["work"]) > 0 and bool(int(row["joins"])) == (b in oracles), "bad work ledger")
        total.update(dict(native=native, low=low, fixed=fixed, upper=upper))
    pinned = {r["arm"]: int(r["all97"]) for r in records(PUBLICATION/"A19-B19/d2-upper.tsv")}
    check((total["native"], total["low"], total["fixed"]) ==
          (pinned["upper"], pinned["low"], pinned["adaptive"]), "changed assembly comparison")
    if write:
        table(run/"d2-orders.tsv", "box order high_thresholds upper", detail)
        print("verified all A19 tables, 42 paid bins,", hits, "credit incidences,", len(paths),
              "transfer rows, 486 fixed schedules, 58320 total policies, 97 boxes")
        for field in ("native", "low", "fixed", "upper"):
            print(field, total[field])


def tamper(run, prior):
    for suffix, key, reason in (("low", "debit", "incorrect paid partition"),
                                ("paths", "one", "bad transfer bins"),
                                ("schedules", "order", "incorrect best schedule"),
                                ("cover", "upper", "wrong bound")):
        with TemporaryDirectory() as name:
            path = Path(name)
            (path/"all").mkdir()
            for f in (run.resolve()/"all").glob("*.tsv"):
                dst = path/"all"/f.name
                if f.name != "thresholds-"+suffix+".tsv":
                    dst.symlink_to(f)
                    continue
                lines = f.read_text().splitlines()
                row = lines[1].split("\t")
                i = lines[0].split("\t").index(key)
                row[i] = str(int(row[i])+1)
                lines[1] = "\t".join(row)
                dst.write_text("\n".join(lines)+"\n")
            try:
                verify(path, prior)
            except AssertionError as e:
                check(str(e) == reason, "unexpected rejection")
                print("rejected altered", suffix, key)
            else:
                raise AssertionError("accepted changed "+suffix)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("data", type=Path)
    parser.add_argument("run", type=Path)
    parser.add_argument("--tamper", action="store_true")
    args = parser.parse_args()
    prior = args.data/"larch3-A19-B19.eMcgLgLA/d2"
    if args.tamper:
        tamper(args.run, prior)
    else:
        verify(args.run, prior, write=True)
