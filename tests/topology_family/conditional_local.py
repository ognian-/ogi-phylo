#!/usr/bin/env python3
"""Check A12 conditional local responses, ties, cache reuse and the exterior relaxation.

Run python3 -B tests/topology_family/conditional_local.py R21_ARCHIVE A11_RUN A12_RUN OUT_DIR.
A complete inside vector and its score determine the response to any
incoming sequence by charging one mismatch per disjoint column. The
relaxed outside vector gives a lower bound, with no global count claim.
"""

import argparse
import csv
from collections import Counter, defaultdict
from functools import lru_cache
from pathlib import Path

from continued import live, source
from independent import dataset, hierarchy
from joint import read
from local_chart import LOCAL, select, solve
from optimal import check
from profiles import CASES, masks
from projections import records
from target import number


CONDITIONAL = ("box mask source variable responses inside inside_trees reference reference_trees "
               "outside lower lower_trees joins work outside_states").split()
INSIDE = "source profile score trees states".split()
TIES = "candidate_trees inside_profiles reference_profiles lower_profiles shared_trees".split()
DNA = (1, 2, 4, 8)


def responses(columns, root, need, ban):
    """Enumerate named child subsets, packing the four state indicators in bit planes."""
    ranks = [i for i in range(root.bit_length()) if root >> i & 1]
    variable = [s for s, col in enumerate(columns) if len({col[i + 1] for i in ranks}) > 1]
    width = len(variable)
    block = (1 << width) - 1
    repeat = sum(1 << (width * j) for j in range(4))

    def local(mask):
        return sum(1 << j for j, t in enumerate(ranks) if mask >> t & 1)

    def leaf(i):
        return sum(1 << (width * j + k) for j, b in enumerate(DNA)
                   for k, s in enumerate(variable) if columns[s][i + 1] == b)

    def decode(planes):
        states = [col[ranks[0] + 1] for col in columns]
        for k, s in enumerate(variable):
            states[s] = sum(b for j, b in enumerate(DNA) if planes >> (j * width + k) & 1)
        return "".join(format(x, "x") for x in states)

    parts = hierarchy(len(ranks), sorted(local(m) for m in need | {root}))
    forbidden = {local(m) for m in ban}
    tables = {1 << j: {leaf(i): (0, 1)} for j, i in enumerate(ranks)}
    joins = 0
    for parent, kids in parts.items():
        cells = {1 << j: tables[m] for j, m in enumerate(kids)}
        for subset in range(1, 1 << len(kids)):
            if subset in cells:
                continue
            dest = cells[subset] = {}
            if sum(m for j, m in enumerate(kids) if subset >> j & 1) in forbidden:
                continue
            # Only split off parts excluding the lowest named child.
            rest = subset & (subset - 1)
            part = rest
            while part:
                xs, ys = cells[part], cells[subset ^ part]
                joins += len(xs) * len(ys)
                for x, (a, nx) in xs.items():
                    for y, (b, ny) in ys.items():
                        common = x & y
                        same = common | (common >> (2 * width))
                        changed = ~(same | (same >> width)) & block
                        state = common | ((x | y) & (changed * repeat))
                        cost = a + b + changed.bit_count()
                        old = dest.get(state)
                        if old is None or old[0] > cost:
                            dest[state] = cost, nx * ny
                        elif old[0] == cost:
                            dest[state] = cost, old[1] + nx * ny
                part = (part - 1) & rest
        tables[parent] = cells[(1 << len(kids)) - 1]
    entries = {decode(p): values for p, values in tables[local(root)].items()}
    check(entries, "empty local chart")
    return width, joins, entries


@lru_cache(maxsize=16384)
def palette(sets):
    """Smallest nucleotide palettes hitting every branch, and union of all their states."""
    choices = [p for p in range(1, 16) if all(p & x for x in sets)]
    k = min(map(int.bit_count, choices))
    return k - 1, sum(b for b in DNA if any(p & b and p.bit_count() == k for p in choices))


@lru_cache(maxsize=256)
def palette_vector(children):
    """Cache per-node increments only. Child subtree costs are charged separately."""
    increment = 0
    states = bytearray()
    for column in zip(*children, strict=True):
        extra, mask = palette(frozenset(column))
        increment += extra
        states.append(mask)
    return increment, bytes(states)


def exterior(columns, n, need, root):
    """Cut the stem, attach the UA as a named terminal and reroot at the exterior endpoint."""
    full = (1 << n) - 1
    edges = defaultdict(list)
    for vertex, kids in hierarchy(n, sorted(need | {full})).items():
        for child in kids + ([0] if vertex == full else []):
            edges[vertex].append(child)
            edges[child].append(vertex)
    cut = next(v for v in edges[root] if v & root == root)
    order = [(cut, root)]
    for v, prev in order:
        order.extend((u, v) for u in edges[v] if u != prev)
    total = 0
    tips = list(map(bytes, zip(*columns, strict=True)))
    message = {}
    for v, prev in reversed(order):
        if v.bit_count() <= 1:
            message[v] = tips[v.bit_length()]
        else:
            extra, message[v] = palette_vector(tuple(message[u] for u in edges[v] if u != prev))
            total += extra
    return total, "".join(format(x, "x") for x in message[cut])


def cost_at(response, cost, incoming, base):
    if incoming is not None:
        cost += sum(not (int(x, 16) & int(y, 16)) for x, y in zip(response, incoming, strict=True))
    return base + cost


def evaluate(entries, incoming=None, base=0):
    """Use one stem when incoming states are supplied. Count only named inside topologies."""
    scores = Counter()
    for response, (cost, ways) in entries.items():
        scores[cost_at(response, cost, incoming, base)] += ways
    best = min(scores)
    return best, scores[best]


def audit(archive, prior, current, tag, *, a13=False):
    report = read(current / "disjoint.json")
    check(report["schema"] == "larch3.continuation.v2", "expected A12 continuation")
    ids = [number(x) for x in report["local_focus"].split(",")] if report["local_focus"] else []
    fixed = list(records(current / "local.tsv", LOCAL))
    rows = list(records(current / "conditional.tsv", CONDITIONAL))
    profiles = iter(records(current / "inside.tsv", INSIDE))
    check(ids == sorted(set(ids)) == [number(r["box"]) for r in rows] ==
          [number(r["box"]) for r in fixed], "wrong local focus")
    if not ids:
        check(next(profiles, None) is None, "unexpected profile")
        return
    pin, boxes = live(prior, a13=a13)
    check(report["premise_sha256"] == pin and set(ids) <= boxes.keys(), "foreign local box")
    check(report["source_sha256"] == read(prior / "RESULT.json")["source_sha256"], "foreign source")
    panel = "public" if tag == "d10" else "validation"
    witness = archive / "candidate/panels" / panel / "cold" / tag / "solution/witness.pb"
    names, columns, *_ = dataset(witness, prior)
    n = len(names)
    ua = "".join(format(col[0], "x") for col in columns)
    cache = {}
    for box, local, row in zip(ids, fixed, rows):
        need, ban = (masks(boxes[box][k], n) for k in ("required", "forbidden"))
        root = select(n, need, 12 if a13 and report.get("responses") else 11)
        check(number(row["work"]) >= number(local["work"]) > 0, "missing diagnostic work")
        if not root:
            check(all(local[k] == "-" for k in LOCAL[1:-1]) and
                  all(row[k] == "-" for k in CONDITIONAL[1:] if k != "work"), "unexpected result")
            continue
        a, b = (frozenset(m for m in group if m != root and m & root == m) for group in (need, ban))
        key = root, a, b
        joins = 0
        if key not in cache:
            width, joins, entries = responses(columns, root, a, b)
            seen = {}
            for j in range(1, len(entries) + 1):
                p = next(profiles, None)
                check(p and p["source"] == str(box) and p["profile"] == str(j), "wrong profile order")
                state = p["states"]
                check(state not in seen and entries.get(state) == (number(p["score"]), number(p["trees"])),
                      f"incorrect joint profile in {tag} box {box} row {j}")
                seen[state] = j
            opened = evaluate(entries)
            reference = evaluate(entries, ua)
            arity, active, score, trees, total = solve(columns, root, a, b)
            check(reference == (score, trees), "stem disagrees with separate A11 calculation")
            meta = [f"{root:x}", root.bit_count(), arity, len(a), len(b), active, score, trees, total]
            stats = [number(local[k]) for k in ("cells", "profiles", "joins")]
            cache[key] = box, width, entries, opened, reference, meta + stats, seen
        first, width, entries, opened, reference, meta, seen = cache[key]
        check(int(boxes[box]["mass"]) % meta[8] == 0, "local count does not divide box mass")
        check([local[k] for k in LOCAL[1:-1]] == list(map(str, meta)), "wrong fixed reference chart")
        outside, states = exterior(columns, n, need, root)
        lower = evaluate(entries, states, outside)
        observed = [f"{root:x}", first, width, len(entries), *opened, *reference, outside, *lower, joins]
        check([row[k] for k in CONDITIONAL[1:-2]] == list(map(str, observed)) and
              row["outside_states"] == states, f"conditional mismatch in {tag} box {box}")
        # A topology belongs to exactly one profile. Equal tie counts can
        # mask different optima under two incoming-state assumptions.
        winners = [{p for p, (cost, _) in entries.items() if cost_at(p, cost, x, base) == best}
                   for x, base, best in ((None, 0, opened[0]), (ua, 0, reference[0]),
                                         (states, outside, lower[0]))]
        labels = [",".join(map(str, sorted(seen[p] for p in group))) for group in winners]
        shared = sum(entries[p][1] for p in winners[1] & winners[2])
        yield [tag, box, *observed, row["work"], sum(t for _, t in entries.values()), *labels, shared]
    check(next(profiles, None) is None, "extra inside profile")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ("archive", "prior", "current", "out"):
        parser.add_argument(name, type=Path)
    args = parser.parse_args()
    reports = []
    for tag in CASES:
        folder = args.current / ("target-d10" if tag == "d10" else f"plan-{tag}")
        if (folder / "disjoint.json").is_file():
            reports.append(list(audit(args.archive, source(args.prior, tag), folder, tag)))
    check(reports, "no A12 runs")
    args.out.mkdir(parents=True, exist_ok=True)
    with (args.out / "conditional-audit.tsv").open("w") as stream:
        writer = csv.writer(stream, delimiter="\t", lineterminator="\n")
        writer.writerow(["case", *CONDITIONAL[:-1], *TIES])
        for rows in reports:
            writer.writerows(rows)
    print(f"Verified {sum(map(len, reports))} conditional local charts")


if __name__ == "__main__":
    main()
