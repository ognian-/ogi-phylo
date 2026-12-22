"""Audit the A16 d6 retained stem probes and weighted moments.

python3 -B tests/topology_family/a16_stems.py RESULTS_ROOT MODE_DIR [--full] [--workers N]

The pinned A15 tables supply the previously justified survivor sets. Recheck
each named tree and its regional membership, the two equality coordinates,
and compare box 125 to independent Strassen XXXII moments. With --full
recompute all other means and one-variable squared differences as well.
"""
import argparse
import csv
import hashlib
import json
import multiprocessing
from collections import Counter, defaultdict
from functools import cache
from itertools import combinations, groupby
from math import gcd
from pathlib import Path

from a13_weighted import resolve_banned
from a14_regions import active, bits, grammar, inputs, select
from boxes import constraints
from independent import hierarchy
from optimal import check
from projections import records
from strassen_regions import inputs as panel

PIN = "7171d6acede12664181ef577db91f5154ea6f4022b8aa50528f087d31a2ba297"
BASE = Path(__file__).resolve().parents[2] / "publication/benchmark-a15-b15.sha256"


def digest(path):
    with path.open("rb") as stream:
        return hashlib.file_digest(stream, "sha256").hexdigest()


def audited(out, mode):
    hashes = {k: v for v, k in (line.split() for line in BASE.read_text().splitlines())}
    for name in ("pool", "refined", "distinguish", "overlaps", "stem-prices", "regional-rules",
                 "regional", "regional-inputs", "regions", "events", "replacements"):
        check(digest(out / (name + ".tsv")) == hashes[f"replay/{mode}/{name}.tsv"],
              f"foreign A15 {name}")


def regional(out, n, columns):
    calls = inputs(out, n)
    views = {}
    rules = groupby(records(out / "regional-rules.tsv"), key=lambda r: int(r["chart"]))
    charts = {}
    index = 1
    for entry, group in groupby(records(out / "regional.tsv"), key=lambda r: int(r["entry"])):
        data = list(group)
        chart = int(data[0]["chart"])
        w = int(data[0]["cut"], 16)
        if chart not in charts:
            chart_id, g = next(rules)
            check(chart == chart_id, "wrong local chart")
            varied = active(w, columns)
            roots, count, _ = grammar(g, index, w, varied, *calls[entry][0])
            locations = [i for i, col in enumerate(columns)
                         if len({col[t.bit_length()] for t in bits(w)}) > 1]
            check([columns[i] for i in locations] == varied, "wrong retained columns")
            charts[chart] = roots, locations
            index += count
        roots, locations = charts[chart]
        accepted = {}
        for row in data:
            if row["status"] != "keep":
                continue
            key, ways = roots[int(row["node"])]
            check(int(row["trees"]) == ways, "wrong local count")
            accepted[key] = ways
        check(accepted, "empty contracted region")
        for need, ban in calls[entry]:
            views[need, ban, w] = (accepted, locations)
    return views


def score(n, cols, cut, local, need, ban, clades, menu):
    """Literal site-by-site Fitch walk on the actual named 95-tip resolution."""
    nodes = set(clades)
    check(len(nodes) == len(clades) == cut.bit_count() - 1 and need <= nodes and not nodes & ban and
          all(v & cut == v for v in nodes), "missing required or forbidden clade")
    hierarchy_nodes = hierarchy(n, sorted(nodes | {(1 << n)-1}))
    tree = [(m, *kids) for m, kids in hierarchy_nodes.items() if m != (1 << n)-1]
    check(all(len(t) == 3 for t in tree), "multifurcation")
    costs = Counter()
    vectors = defaultdict(list)
    totals = Counter()
    tips = [(t, t.bit_length()) for t in bits(cut)]
    for site, col in enumerate(cols):
        state = {t: col[i] for t, i in tips}
        for v, x, y in tree:
            a, b = state[x], state[y]
            state[v] = (a & b) or (a | b)
            costs[v] += not a & b
        for v in local:
            vectors[v].append(state[v])
        for k, (base, labels) in menu.items():
            totals[k] += bool(labels[site]) and not labels[site] & state[cut]
    for v, (allowed, varied) in local.items():
        cost = sum(w for x, w in costs.items() if x & v == x)
        check((cost, tuple(vectors[v][s] for s in varied)) in allowed, "unretained region")
    return [base + totals[k] for k, (base, _) in menu.items()]


@cache
def junction(ids, values, forbidden):
    return resolve_banned(ids, {k: dict(v) for k, v in zip(ids, values, strict=True)}, forbidden)


def histogram(n, cols, cut, local, need, ban):
    parts = hierarchy(n, sorted(need | {(1 << n)-1}))
    scaffold = []
    for m, kids in parts.items():
        if m & cut != m or any(m & w == m for w in local):
            continue
        ignored = frozenset(x for x in ban if x & m == x and all(x & v in (0, v) for v in kids))
        scaffold.append((m, tuple(kids), ignored))

    @cache
    def single(site):
        col = cols[site]
        states = {t: {col[t.bit_length()]: 1} for t in bits(cut)}
        for m, (allowed, positions) in local.items():
            dist = Counter()
            if site in positions:
                i = positions.index(site)
                for (_, vector), w in allowed.items():
                    dist[vector[i]] += w
            else:
                dist[col[(m & -m).bit_length()]] = sum(allowed.values())
            states[m] = dist
        for v, ids, excluded in scaffold:
            signatures = []
            scale = 1
            for k in ids:
                common = gcd(*states[k].values())
                scale *= common
                signatures.append(tuple(sorted((m, w // common) for m, w in states[k].items())))
            values = junction(ids, tuple(signatures), excluded)
            states[v] = {m: w * scale for m, w in values.items()}
        return states[cut]

    return single


def compare(x, y, single, mass, short=False):
    """Scalar original columns leave constant offsets and signed terms."""
    c, a = x
    d, b = y
    base = c - d
    varying = []
    for i, (u, v) in enumerate(zip(a, b, strict=True)):
        if u == v:
            continue
        if short and i + 1 not in (166, 636):
            return False, None, None
        dist = single(i)
        check(sum(dist.values()) == mass, "missing weighted root")
        diff = {m: int(not m & u) - int(not m & v) for m in dist}
        if len(set(diff.values())) == 1:
            base += next(iter(diff.values()))
        else:
            varying.append([(dlt, dist[m]) for m, dlt in diff.items()])
    first = mass * base + sum(sign * w for column in varying for sign, w in column)
    second = None
    if not varying:
        second = mass * base**2
    elif len(varying) == 1:
        second = sum((base + sign)**2 * w for sign, w in varying[0])
    return not varying and not base, first, second


def partition(rows, n, cols, boxes, cut, keys, population, views, live, decisions, ground, full):
    totals = Counter()
    counts = Counter()
    for r in rows:
        box = int(r["box"])
        ids = sorted(live[box])
        check(list(map(int, r["ids"].split(","))) == ids, "wrong active IDs")
        mass = population[box]
        a, b = map(frozenset, constraints(boxes[box], n))
        need, ban = (frozenset(x for x in group if x & cut == x) for group in (a, b))
        local = {w: views[a, b, w] for w in select(cut, need)}
        single = histogram(n, cols, cut, local, need, ban)
        for site in (636, 166):
            freq = single(site-1)
            check(sum(freq.values()) == mass and int(r[f"support{site}"]) == sum(1 << m for m in freq),
                  "wrong root support")
        classes = int(r["functions"])
        required = int(r["minimum"])
        check(required in (0, 1) and required == (classes > 1), "wrong identification cost")
        if required:
            trial = int(r["trials"])
            check(0 <= int(r["rejected"]) < trial <= 4096, "unpaid sample")
            prices = score(n, cols, cut, local, need, ban, [int(x, 16) for x in r["clades"].split(",")],
                           {i: keys[i] for i in ids})
            check(prices == list(map(int, r["prices"].split(","))), "wrong named prices")
        else:
            check(r["prices"] == r["clades"] == "-" and r["trials"] == r["rejected"] == "0",
                  "unexpected witness")
            prices = [0] * len(ids)
        check(len(set(prices)) == classes, "duplicate or missing class")
        by_id = dict(zip(ids, prices, strict=True))
        asked = sorted(keys) if box == 125 else ids
        check(decisions[box].keys() == set(combinations(asked, 2)), "missing pair")
        for pair, row in decisions[box].items():
            i, j = pair
            retained = i in by_id and j in by_id
            check(int(row["retained"]) == retained, "pooled/retained mismatch")
            equal, first, square = compare(keys[i], keys[j], single, mass, not full)
            signed = int(row["positive"]) - int(row["negative"])
            squared = int(row["square"]) if row["square"] != "-" else None
            if box == 125:
                check((signed, squared) == ground[pair], "independent second moment mismatch")
                equal = not squared
            if first is not None:
                check(first == signed and (square is None or square == squared), "wrong scalar moment")
            if squared is not None:
                check(mass * squared >= signed**2, "wrong weighted variance")
                totals["squares"] += 1
            if retained:
                check(equal == (by_id[i] == by_id[j]), "incomplete separator")
                totals["equal" if equal else "separated"] += 1
            else:
                totals["extra_pairs"] += 1
            check(int(row["equal"]) == equal, "false identification")
        totals.update(boxes=1, ids=len(ids), questions=required, functions=classes,
                      attempts=int(r["trials"]), illegal=int(r["rejected"]))
        counts[classes] += 1
        single.cache_clear()
    return totals, counts


def validate(source, out, full, workers=1):
    check(1 <= workers <= 64, "invalid audit workers")
    csv.field_size_limit(1 << 28)
    report = json.loads((out / "regions.json").read_bytes())
    mode = "reroot" if report["reroot"] else "palette"
    audited(out, mode)
    ref = source / "larch3-strassen-xxxii.VBfCioi4/replay/stems.json"
    check(digest(ref) == PIN, "changed independent moments")
    prior = next(r for r in json.loads(ref.read_bytes())[mode] if r["box"] == 125)
    ground = {(i, j): (first, second) for i, j, _, _, first, second in prior["rows"]}
    n, cols, boxes, _, cut = panel(source / "larch3-r21.e5SIe8JE",
                                   source / "larch3-A13-B13.Qmik1IPg/run/all")
    keys = {int(r["class"]): (int(r["price"]), tuple(int(x, 16) for x in r["joint_masks"]))
            for r in records(out / "pool.tsv") if int(r["class"])}
    population = {int(r["box"]): int(r["cut_kept"]) for r in records(out / "regions.tsv")}
    views = regional(out, n, cols)
    live = defaultdict(set)
    for r in records(out / "refined.tsv"):
        live[int(r["box"])].add(int(r["class"]))
    decisions = defaultdict(dict)
    for r in records(out / "stem-moments.tsv"):
        box = int(r["box"])
        key = int(r["left"]), int(r["right"])
        check(key not in decisions[box], "duplicate pair")
        decisions[box][key] = r
    rows = list(records(out / "stem-probes.tsv"))
    check(len(rows) == len(live) and {int(r["box"]) for r in rows} == live.keys() and
          decisions.keys() == {b for b, ids in live.items() if len(ids) > 1 or b == 125},
          "wrong surviving boxes")
    args = (n, cols, boxes, cut, keys, population, views, live, decisions, ground, full)
    if workers == 1:
        totals, counts = partition(rows, *args)
    else:
        with multiprocessing.Pool(workers) as pool:
            chunks = pool.starmap(partition, [(rows[i::workers], *args) for i in range(workers)])
        totals = sum((t for t, _ in chunks), Counter())
        counts = sum((c for _, c in chunks), Counter())
    check(counts == {1: 3, 2: 4, 3: 134, 4: 16} and report["stem_unresolved"] == 0
          and report["stem_joint"] == 45,
          "unexpected identification panel")
    for field, value in totals.items():
        check(report["stem_" + field] == value, f"wrong counter {field}")
    print(mode, dict(totals), "classes", dict(counts), "all_means", full)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("source", type=Path)
    parser.add_argument("out", type=Path)
    parser.add_argument("--full", action="store_true")
    parser.add_argument("--workers", type=int, default=1)
    args = parser.parse_args()
    validate(args.source, args.out, args.full, args.workers)
