"""Independently price S31 on synthetic certificates and the full d2/d6/d10 sources."""
from argparse import ArgumentParser
from collections import Counter
from itertools import combinations
from pathlib import Path
import json

from campaign import table
from optimal import check
from s31_repair import cases
from u29_region import PUB, leaves
from u30_run import rows
from u30_window import Source


def columns(ua, tips):
    for j, letters in enumerate(zip(ua, *tips, strict=True), 1):
        order = list(dict.fromkeys(letters))
        masks = tuple(sum(1 << i for i, x in enumerate(letters[1:]) if x == y) for y in order)
        yield j, masks


def gain(a, b):
    # Connected components by transitive closure on observed cells, including UA.
    cells = {(i,j) for i,x in enumerate(a) for j,y in enumerate(b) if x & y} | {(0,0)}
    price = len(cells)-len(a)-len(b)
    while cells:
        seen = {cells.pop()}
        while True:
            adjacent = {(i,j) for i,j in cells if any(i == x or j == y for x,y in seen)}
            if not adjacent:
                break
            cells -= adjacent
            seen |= adjacent
        price += 1
    return price


def hierarchy(n, kept):
    children = {}
    open_ = set(leaves((1 << n)-1))
    for m in sorted([a[1] for a in kept]+[(1 << n)-1]):
        children[m] = [s for s in open_ if s & m == s]
        check(sum(children[m]) == m and len(children[m]) >= 2, "non-laminar marker set")
        open_.difference_update(children[m])
        open_.add(m)
    return children


def price(p, tree):
    # Enumerate sets of attachment colors directly. A parent outside
    # that set pays the incoming edge, independently for each node.
    costs = {v: tuple(int(not (m & v)) for m in p) for b in p for v in leaves(b)}
    for mask, children in tree.items():
        scores = []
        for n in range(1, len(p)+1):
            for labels in combinations(range(len(p)), n):
                base = n-1+sum(min(costs[x][i] for i in labels) for x in children)
                scores.append([base+int(i not in labels) for i in range(len(p))])
        costs[mask] = tuple(map(min, zip(*scores)))
    return costs[mask][0]


def bound(ref, tips, upper):
    base = 0
    group, ids = Counter(), {}
    for site, p in columns(ref, tips):
        base += len(p)-1
        if sum(x.bit_count()+(k == 0) >= 2 for k,x in enumerate(p)) >= 2:
            group[p] += 1
            ids.setdefault(p, site)
    free, paid, pairs = group.copy(), base, []
    for a,b in combinations([p for p in group if len(p) > 2], 2):
        take = min(free[a], free[b])
        if take and (extra := gain(a,b)):
            paid += take*extra
            free[a] -= take
            free[b] -= take
            pairs.append(dict(left=ids[a],right=ids[b],copies=take,extra=extra))

    kept = []
    binary = [p for p in group if len(p) == 2]
    for p in sorted(binary, key=lambda a: -group[a]):
        if all((q[1] & p[1]) in (0,q[1],p[1]) for q in kept):
            kept.append(p)
    tree = hierarchy(len(tips), kept)
    surplus = [(p,price(p,tree)-(len(p)-1)) for p,v in free.items() if v and p not in kept]
    spare = [sum(free[p]*max(0,s-d*(len(p)-1)) for p,s in surplus) for d in range(len(kept)+1)]
    weights = sorted(group[p] for p in kept)
    relaxed = paid+min(v+sum(weights[:d]) for d,v in enumerate(spare))
    omit = {p[1]:paid+group[p] for p in binary}
    for p in kept:
        other = weights.copy()
        other.remove(group[p])
        omit[p[1]] += min(v+sum(other[:j]) for j,v in enumerate(spare[1:]))
    check(base <= paid <= relaxed <= upper, "inadmissible packing")
    report = dict(site_floor=base, packed_floor=paid, relaxed_floor=relaxed, markers=len(kept), pairs=pairs)
    details = (len(group), len(binary), len(kept), base, paid, paid+spare[0], relaxed, upper,
               len(pairs), sum(base+group[p] > upper for p in binary),
               sum(paid+group[p] > upper for p in binary), sum(v > upper for v in omit.values()))
    return report, details, omit


def run(folder, data, census, dest):
    audit = []
    for case, panel, ref, obs, raw, score, *_ in cases(census, data):
        result = folder/(case+"-decompose")/"RESULT.json"
        if not result.exists():
            continue
        r = json.loads(result.read_text())
        d, details, omit = bound(ref, obs, r["insertion_upper"])
        check(all(r["decomposition"][k] == v for k,v in d.items()) and d["relaxed_floor"] <= score,
              "native price mismatch "+case)
        mask = lambda x: (x["mask_high"] << 64) | x["mask"]
        hit = {mask(x) for x in r["exclusions"]}
        check({k for k,v in omit.items() if v > r["insertion_upper"]} <= hit, "missed marker")
        added = r["decomposition"]["added_clades"]
        if added:
            for x in r["exclusions"][-added:]:
                v = x["omission_floor"]
                check(v in (d["packed_floor"]+x["weight"], omit[mask(x)]) and v > r["insertion_upper"],
                      "changed omission")
        audit.append((case,panel,len(obs),len(ref),*details))
    fixed = {z["case"]: int(z["tree"]) for z in rows(PUB/"R21-replay.tsv") if z["panel"] == "cold"}
    for z in rows(PUB/"benchmark-founders.tsv"):
        case = z["case"]
        if case in ("d2","d6","d10"):
            b = Source(data/z["source"], int(z["initial_TOTAL"]))
            check(b.pin == z["source_sha256"], "changed founder")
            ref, *obs = (format(k, f"0{b.width}x") for k in b.f.leaves.values())
            check(set(ref+"".join(obs)) <= set("1248"), "ambiguous observation")
            _, vals, _ = bound(ref, obs, fixed[case])
            audit.append((case,"full",len(obs),len(ref),*vals))
            print(case, *vals, flush=True)
    table(dest/"s31-bounds.tsv",
          "case panel n width patterns binary markers floor packed conditional relaxed upper pairs basic grid forced",
          audit)


if __name__ == "__main__":
    p = ArgumentParser(description=__doc__)
    for k in ("folder", "data", "census", "dest"):
        p.add_argument(k, type=Path)
    a = p.parse_args()
    run(a.folder, a.data, a.census, a.dest)
