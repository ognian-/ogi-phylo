#!/usr/bin/env python3
"""Independent A15 d2 interface audit on the verified A14 closure premises.

Run python3 -B tests/topology_family/a15_d2.py DATA OUT.
Rebuild all disjoint factors and signed partitions using Python integers.
"""
import argparse
from collections import Counter, defaultdict
from functools import cache
from itertools import product
from math import prod
from pathlib import Path

from a13_response_junction import Fitch
from implications import family
from independent import dataset, hierarchy
from joint import read
from optimal import check
from pair_residual import count
from profiles import cheapest, project
from projections import records
from resumed import terminals
from strassen_d2 import exterior, inside, possible


def parts(n, required):
    tree = hierarchy(n, sorted(set(required) | {(1 << n)-1}))
    return {x: sorted(tree[x], key=lambda y: y & -y) for x in sorted(tree)}


mandatory = {}


@cache
def chart(tips, need, ban):
    """Use one packed intersection for all original coordinates."""
    root = (1 << len(tips)) - 1
    cells = {1 << i: {(0, mask): 1} for i, mask in enumerate(tips)}
    forced = {k: {next(iter(v)): frozenset()} for k, v in cells.items()}
    for parent, kids in parts(len(tips), need).items():
        groups = [0]
        for c in kids:
            groups.extend([u | c for u in groups])
        for k, union in enumerate(groups):
            if not k or union in cells:
                continue
            rows = cells[union] = Counter()
            shared = forced[union] = {}
            if union in ban:
                continue
            x = (k-1) & k
            while x > (k ^ x):
                for (p, a), ca in cells[groups[x]].items():
                    for (q, b), cb in cells[groups[k ^ x]].items():
                        mask, step = fitch.join(a, b)
                        key = (p+q+step, mask)
                        rows[key] += ca*cb
                        clades = forced[groups[x]][p, a] | forced[groups[k ^ x]][q, b] | {union}
                        shared[key] = shared.get(key, clades) & clades
                x = (x-1) & k
    result = cells[root]
    mandatory[tips, need, ban] = forced[root]
    check(sum(result.values()) == count(len(tips), set(need), set(ban)), "local count")
    return result


@cache
def unpack(mask):
    return bytes.fromhex("".join("0"+t for t in f"{mask:x}"))


def projected(bits, masks):
    return frozenset(sum(1 << i for i, t in enumerate(bits) if t & key) for key in masks)


def bounds(rows, domains):
    """Exact minimum directional loss over a product superset."""
    s = sorted(domains)
    masks = [(cost, tuple(unpack(x)[j] for j in s)) for cost, x in rows]
    low = [[0]*len(rows) for _ in rows]
    for i, (p, a) in enumerate(masks):
        for j, (q, b) in enumerate(masks):
            low[i][j] = p - q + sum(min(int(not x & z)-int(not y & z)
                                         for z in domains[k])
                                    for x, y, k in zip(a, b, s) if x != y)
    return low


@cache
def solve_child(cut, need, ban, ext):
    names = [1 << i for i in range(n) if cut >> i & 1]
    obs = tuple(fitch.leaves[t] for t in names)
    rows = chart(obs, projected(names, need), projected(names, ban))
    low = bounds(rows, dict(ext))
    kept = {key: rows[key] for i, key in enumerate(rows) if max(low[i]) <= 0}
    common = mandatory[obs, projected(names, need), projected(names, ban)]
    must = {key: {sum(t for i, t in enumerate(names) if u >> i & 1) for u in common[key]}
            for key in kept}
    return rows, kept, must


@cache
def varying(cut):
    names = [j+1 for j in range(n) if cut >> j & 1]
    return [s for s, col in enumerate(cols) if len({col[j] for j in names}) > 1]


def child(cut, tree, need, ban):
    ext = tuple((s, tuple(exterior(cut, tree, cols[s]))) for s in varying(cut))
    return *solve_child(cut, inside(cut, need), inside(cut, ban), ext), dict(ext)


def fringe_rows(neighbors, outer, need, ban, wide):
    """Reverse complete exterior splits, including those through the new UA tip."""
    def project_side(keys):
        out = set()
        for key in keys:
            if key & wide and key & wide != wide:
                continue
            target = ((1 << (n+1))-1) ^ key if key & wide else key
            group = [i for i, v in enumerate(neighbors) if v & target == v]
            if len(group) > 1 and sum(neighbors[i] for i in group) == target:
                out.add(sum(1 << j for j in group))
        return frozenset(out)

    a, b = map(project_side, [need, ban])
    rows = []
    for assignment in product(*(outer[x].items() for x in reversed(neighbors))):
        tip_masks = tuple(m for (_, m), _ in reversed(assignment))
        off = sum(s for (s, _), _ in assignment)
        ways = prod(w for _, w in assignment)
        for (price, mask), freq in chart(tip_masks, a, b).items():
            must = mandatory[tip_masks, a, b][price, mask]
            def decode(u):
                v = sum(t for i, t in enumerate(neighbors) if u >> i & 1)
                return v ^ ((1 << (n+1))-1) if u & 1 else v
            rows.append((price+off, mask, ways*freq, {decode(m) for m in must}))
    return rows


def verify_prices(rows, ledger, wide, tree, units):
    check(len(rows) == len(ledger), "exterior profile count")
    for j, ((value, mask, ways), r) in enumerate(zip(rows, ledger, strict=True)):
        check((j, value, ways) == (int(r["vector"]), int(r["score"]), int(r["ways"])),
              f"exterior multiplicity {r['box']} {r['branch']} {j} {value} {ways} {r}")
    # Recompute the relaxed junction domains only at differing coordinates.
    sites = difference(tuple(mask for _, mask, _ in rows))

    @cache
    def allowed(x, s):
        if x in units:
            return tuple({unpack(m)[s] for _, m in units[x]})
        if x not in tree:
            return (cols[s][x.bit_length()],)
        # Match the relaxation's enlarged tie option for biallelic columns.
        child_domains = [allowed(y, s) for y in tree[x]]
        bases = 0
        for d in child_domains:
            for v in d:
                bases |= v
        if bases.bit_count() != 2:
            return possible(child_domains)
        return tuple(sorted(set(possible(child_domains)) | {bases}))

    contexts = tuple(allowed(wide, s) for s in sites)
    values = tuple((cost, bytes(unpack(m)[j] for j in sites)) for cost, m, _ in rows)
    won = certified(values, contexts)
    for i, r in enumerate(ledger):
        if r["rival"] == "-":
            check(int(r["gap"]) == 0 and i in won, "false winner")
            continue
        j = int(r["rival"])
        p, a = values[i]
        q, b = values[j]
        gap = p-q+direction(a, b, contexts)
        check(gap == int(r["gap"]) > 0 and i not in won, "non-strict substitution")
    return [row for i, row in enumerate(rows) if i in won]


@cache
def difference(masks):
    return tuple(i for i, v in enumerate(zip(*(unpack(x) for x in set(masks)), strict=True))
                 if len(set(v)) > 1)


@cache
def direction(a, b, contexts):
    return sum(min(int(not x & z)-int(not y & z) for z in d)
               for x, y, d in zip(a, b, contexts) if x != y)


@cache
def certified(values, contexts):
    # Retain exactly those with no strictly dominating single substitute.
    order = sorted(values, key=lambda x: x[0])
    return frozenset(i for i, (p, a) in enumerate(values)
                     if not any(p-q+direction(a, b, contexts) > 0 for q, b in order))


def verify_pairs(records_by_branch, unit_rows, answers, winners, bans):
    modes = []
    for slot, bucket in enumerate(unit_rows):
        joint = list(bucket)
        d = bounds(joint, answers[slot])
        mode = []
        for i, t in enumerate(joint):
            if all(d[i][j] or d[j][i] for j in range(i)):
                mode.append(t)
            for k in range(i):
                r = records_by_branch.pop((slot, k, i))
                check(d[k][i] == int(r["min"]) and -d[i][k] == int(r["max"]), "interval")
                if not d[k][i] and not d[i][k]:
                    check(r["status"] == "equal", "missing price equality")
                    continue
                if r["status"] == "unresolved":
                    continue
                check(r["status"] == "separate", "invented equality")
                x, y = int(r["x"]), int(r["y"])
                order = [slot, x, y] + [j for j in range(len(unit_rows)) if j not in {slot, x, y}]
                check(sorted(order) == list(range(len(unit_rows))), "bad witness order")

                def score(key):
                    cost, mask = key
                    prefix = 1 << slot
                    for j in order[1:]:
                        prefix |= 1 << j
                        check(prefix not in bans, "banned witness")
                        p, v = next(iter(unit_rows[j]))
                        mask, step = fitch.join(mask, v)
                        cost += p + step
                    p, v, _ = winners[int(r["exterior"])]
                    return cost + p + fitch.join(mask, v)[1]

                check(score(joint[k])-score(t) == int(r["delta"]) != 0, "bad separating score")
        modes.append([unpack(m) for _, m in mode])
    check(not records_by_branch, "foreign pair")
    return modes


def estimate(modes, ext, bans):
    def varies(col):
        lo = cheapest(frozenset(col))[0]-1
        hi = min(sum(not v & x for x in col) for v in (1, 2, 4, 8))
        if hi == lo:
            return False
        if lo == 1 and hi == 2 and len(set(col)) == 2 and all(v.bit_count() == 1 for v in col):
            mask = sum(1 << i for i, v in enumerate(col[:-1]) if v != col[-1])
            if mask.bit_count() == 2 and mask in bans:
                return False
        return True

    active = []
    for s in range(len(cols)):
        choices = [{r[s] for r in layers} for layers in modes + [ext]]
        if any(varies(v) for v in product(*choices)):
            active.append(s)
    colors = [[(tuple(r[s] for s in active), tuple(b >> i & 1 for b in sorted(bans)))
               for r in layer] for i, layer in enumerate(modes)]
    demand = [layer if len(layer) > 1 and any(set(layer) & set(other)
                                              for i, other in enumerate(colors) if i != j)
              else layer[:1] for j, layer in enumerate(colors)]
    classes = [layer[0] if len(layer) == 1 else j for j, layer in enumerate(colors)]

    def size(z):
        return prod(a+1 for a in Counter(z).values())

    conditional = [size(z) for z in product(*demand)]
    return dict(functions=sum(map(len, modes)), active=len(active), types=len(set(classes)),
                quotient_cells=size(classes), tuples=prod(map(len, modes)), demand=len(conditional),
                min_cells=min(conditional), peak_cells=max(conditional), sum_cells=sum(conditional))


def solve(a, b, record, prices, pairs):
    tree = parts(n, a)
    wide = max(tree, key=lambda x: len(tree[x]))
    cuts, discovered = {}, set()
    unfiltered, after, data = {}, {}, {}
    for x in reversed(tree):
        if (x.bit_count() > 16 or x & wide == wide or any(k & x == x for k in cuts)
                or any(k & x == k and k != x for k in previous)
                or any(len(tree[w]) > 10 for w in tree if w & x == w)):
            continue
        all_rows, kept, must, data[x] = child(x, tree, a, b)
        before = {r for r in all_rows if x not in previous or r in previous[x]}
        unfiltered[x] = sum(all_rows.values())
        after[x] = sum(all_rows[r] for r in before)
        cuts[x] = {r: v for r, v in kept.items() if r in before}
        discovered |= set.intersection(*(must[r] for r in cuts[x]))
    check(previous.keys() <= cuts.keys(), "dropped prior cut")
    neighbors = [1 << n] + [x for c, kids in tree.items() if c & wide == wide and c != wide
                           for x in kids if not x & wide]
    all_units = {**{k or (1 << n): {(0, mask): 1} for k, mask in fitch.leaves.items()}, **cuts}
    detail = fringe_rows(neighbors, all_units, a, b, wide)
    outer = [r[:3] for r in detail]
    winners = verify_prices(outer, prices, wide, tree, cuts)
    discovered |= set.intersection(*(v[-1] for v, r in zip(detail, prices) if r["rival"] == "-"))
    required = {int(x, 16) for x in record["forced"].split(",") if x != "-"}
    check(discovered - set(tree) == required, "incorrect intersection over ties")
    base = int(record["candidates"])
    multiplier = prod(unfiltered.values())
    check(not base % multiplier, "nonintegral covered product")
    residual = base // multiplier
    prior = residual * prod(after.values())
    children = residual * prod(sum(v.values()) for v in cuts.values())
    total, optimal = [sum(w for p, m, w in seq) for seq in (outer, winners)]
    check(not children % total, "exterior denominator")
    expected = dict(arity=len(tree[wide]), prior=prior, children=children, upper=children//total*optimal,
                    fringe=len(neighbors), exterior=total, retained=optimal,
                    vectors=len(outer), winners=len(winners))
    if int(record["raw"]):
        units = tree[wide]
        local_bans = project(tree, b)[wide]
        responses = [all_units[x] for x in units]
        survivors = {int(r["vector"]): outer[int(r["vector"])] for r in prices if r["rival"] == "-"}
        modes = verify_pairs(pairs, responses, [data.get(x, {}) for x in units], survivors, local_bans)
        expected.update(estimate(modes, [unpack(m) for _, m, _ in winners], local_bans))
        expected.update(raw=sum(map(len, responses)))
        check(base == count(n, a, b), "signed candidate count")
    for k, v in expected.items():
        check(v == int(record[k]), f"{record['box']} {record['branch']} {k} expected {v}, got {record[k]}")
    return expected["upper"]


def main():
    global cols, n, fitch, previous
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("data", type=Path)
    parser.add_argument("out", type=Path)
    parser.add_argument("--focus-only", action="store_true")
    args = parser.parse_args()
    plan = args.data/"larch3-A13-B13.Qmik1IPg/run/plan-d2"
    source = args.data/"larch3-r21.e5SIe8JE/candidate/panels/validation/cold/d2/solution/witness.pb"
    names, cols, _, ceiling, _ = dataset(source, plan)
    n = len(names)
    fitch = Fitch(cols)
    questions = {r["site"]+"/"+r["states"]: int(r["mask"], 16) for r in records(plan/"common.tsv")}
    seeds = {j: family(n, r) for j, r in terminals(plan).items()}
    common = set.intersection(*(a for a, _, _ in seeds.values()))
    tree = parts(n, common)
    previous = {}
    for x in tree[max(tree)]:
        if x.bit_count() >= 4:
            all_rows, kept, _, _ = child(x, tree, common, set())
            if kept.keys() != all_rows.keys():
                previous[x] = kept
    added = {int(r["mask"], 16) for r in records(args.out/"block-required.tsv")}
    closure = {int(r["box"]): r for r in records(args.out/"block-closure.tsv") if int(r["upper"])}
    prices, pairs = defaultdict(list), defaultdict(dict)
    for r in records(args.out/"interfaces-prices.tsv"):
        prices[int(r["box"]), r["branch"]].append(r)
    for r in records(args.out/"interfaces-pairs.tsv"):
        pairs[int(r["box"]), r["branch"]][tuple(int(r[k]) for k in ("slot","first","second"))] = r
    rows = sorted(records(args.out/"interfaces.tsv"), key=lambda r: int(r["box"]) != 107)
    new, split = {}, 0
    for r in rows:
        box, sign = int(r["box"]), r["branch"]
        if args.focus_only and box != 107:
            continue
        a, b, _ = seeds[box]
        a = a | added | {questions[t] for t in closure[box]["added"].split(",") if t != "-"}
        if sign == "root":
            check(closure[box]["mass"] == r["candidates"] and closure[box]["upper"] == r["prior"],
                  "changed premise")
        else:
            check(box == 107 and len(sign) == 2, "wrong branch")
            for ans, tag in zip(sign, ["226/1", "307/10"], strict=True):
                if ans == "+":
                    a = a | {questions[tag]}
                else:
                    b = b | {questions[tag]}
        price = solve(a, b, r, prices.pop((box, sign)), pairs.pop((box, sign), {}))
        if sign == "root":
            new[box] = price
            if len(new) % 10 == 0:
                print("audited", len(new), "boxes", flush=True)
            if box == 107:
                must = {int(x, 16) for x in r["forced"].split(",") if x != "-"}
        elif not count(n, a | must, b):
            price = 0
        check(price == int(r["inherited"]), "incorrect inherited answer")
        if sign != "root":
            split += price
        if box == 107:
            print("replayed", box, sign, r["winners"], "exterior survivors", flush=True)
    if not args.focus_only:
        report = read(args.out/"interfaces.json")
        check(not prices and not pairs and new.keys() == closure.keys(), "incomplete panel")
        check(sum(new.values()) == int(report["upper"]), "wrong total")
        check(sum(new.values())-new[107]+min(split, new[107]) == int(report["split_upper"]), "split total")
    print("verified", len(new), "boxes at", ceiling)


if __name__ == "__main__":
    main()
