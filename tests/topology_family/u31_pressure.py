"""d6 first-appearance NNI proposals from the A30 pressure list.

Compare paid first proposals on full founder and solution trees, and inside
both new windows with each start. The verifier evaluates every whole tree.
"""
from argparse import ArgumentParser
from pathlib import Path

from a13_response_junction import Fitch
from campaign import table
from optimal import check
from u29_region import nodes, pair, replace, combine
from u31_windows import real

FRESH = (1815, 960, 1161, 1249, 279, 1707, 166, 1671, 1017)
PRIOR = (786, 1134)
TESTS = {"order": (), "prior": PRIOR, "960": (960,), "1815": (1815,),
         "pair": FRESH[:2], "fresh": FRESH, "union": FRESH+PRIOR}


def moves(tree, f, tips, above):
    down = {i: (v, 0) for i, v in tips.items()}
    up = {tree[0]: (above, 0)}
    order = list(nodes(tree))
    for k in reversed(order):
        if len(k) == 3:
            down[k[0]] = combine(f, down[k[1][0]], down[k[2][0]])
    for k in order:
        if len(k) == 3:
            for a, b in ((k[1], k[2]), (k[2], k[1])):
                up[a[0]] = combine(f, up[k[0]], down[b[0]])
                if len(a) == 3:
                    quartet = [down[z[0]][0] for z in (a[1], a[2], b)]+[up[k[0]][0]]
                    for x, y in (a[1:], a[2:]+a[1:2]):
                        t = replace(tree, pair(x, pair(y, b)))
                        yield t, quartet


def score(f, a, b, c, d):
    x, p = f.join(a, b)
    y, q = f.join(c, d)
    return p+q+f.join(x, y)[1]


def analyze(name, r, local, methods):
    b = r.base
    if local:
        root = r.start
        above = b.up[r.span][0]
        tips = {1 << j: b.down[v[0]][0] for j, v in enumerate(r.blocks)}
        price = r.full
        start = r.score
    else:
        root, above = b.tree, b.f.leaves[0]
        tips = {k: v for k, v in b.f.leaves.items() if k}
        start = b.score
        def price(t):
            def visit(k):
                if len(k) == 1:
                    return tips[k[0]], 0
                return combine(b.f, visit(k[1]), visit(k[2]))
            return combine(b.f, visit(t), (above, 0))[1]

    candidates = list(moves(root, b.f, tips, above))
    count = len(candidates)
    check(count == len(set(t for t, _ in candidates)) == 2*len(tips)-4, "bad NNI register")
    tests = {}
    for method, sites in methods.items():
        if not sites:
            tests[method] = [0]*count
            continue
        f = Fitch([[1]]*len(sites))
        def thin(profile):
            mask = 0
            for site in sites:
                mask = 16*mask+((profile >> (4*(b.width-site))) & 15)
            return mask
        delta = []
        for j, (_, quartet) in enumerate(candidates):
            x, y, z, v = map(thin, quartet)
            if j % 2:
                x, y = y, x
            delta.append(score(f, y, z, x, v)-score(f, x, y, z, v))
        tests[method] = delta

    # No true score is used by a steering rule.
    rankings = {k: sorted(range(count), key=lambda j: (d[j], j)) for k, d in tests.items()}
    costs = []
    for j, (tree, quartet) in enumerate(candidates):
        x, y, z, v = quartet
        if j % 2:
            x, y = y, x
        actual = price(tree)-start
        check(actual == score(b.f, y, z, x, v)-score(b.f, x, y, z, v), "stale proposal")
        costs.append(actual)
    for j in range(count):
        yield "move", (name, j, costs[j], *(d[j] for d in tests.values()))
    for method, queue in rankings.items():
        thin = tests[method]
        for cap in sorted({1, 4, 16, count}):
            if cap > count:
                continue
            seen = [costs[i] for i in queue[:cap]]
            yield "summary", (name, method, start, count, 6*count if method != "order" else 0,
                              len(methods[method]), len(set(thin)), sum(v < 0 for v in thin),
                              cap, min(seen), sum(k < 0 for k in seen), sum(k == 0 for k in seen),
                              min(costs), sum(k == min(costs) for k in seen),
                              next(i+1 for i, j in enumerate(queue) if costs[j] == min(costs)))


def run(data, folder):
    records = {"move": [], "summary": []}
    # Separate follow-up. Selected from A31 left/right weights and distinct
    # parent returns AFTER the registered d6 tests were frozen.
    d6 = {k:v for k,v in TESTS.items()}
    for i,j in [(786,1815),(786,960),(960,1134),(1161,1815),(1249,1815),(1707,1815)]:
        d6[f"{i}+{j}"] = (i,j)
    d10 = {"order":(), "front":(30,628,336,462), "returns":(30,628,336,462,448,489)}
    follow = []
    for r in real(data):
        if r.case not in ("d6","d10"):
            continue
        methods = d6 if r.case == "d6" else d10
        for local in ((False, True) if r.panel == "natural" else (True,)):
            for kind, row in analyze(r.name+("-window" if local else "-tree"), r, local, methods):
                if kind == "summary":
                    if r.case == "d6" and row[1] in TESTS:
                        records[kind].append(row)
                    if r.case == "d10" or row[1] not in TESTS or row[1] in ("order","pair"):
                        follow.append(row)
                elif r.case == "d6":
                    records[kind].append(row[:3+len(TESTS)])
    fields = "region method start moves thin_joins sites levels predicted cap best improved neutral global hits first"
    table(folder/"u31-pressure.tsv", fields, records["summary"])
    table(folder/"u31-feedback.tsv", fields, follow)
    table(folder/"u31-neighbors.tsv", "region index delta "+" ".join(TESTS), records["move"])


if __name__ == "__main__":
    p = ArgumentParser(description=__doc__)
    p.add_argument("data", type=Path)
    p.add_argument("dest", type=Path)
    a = p.parse_args()
    run(a.data, a.dest)
