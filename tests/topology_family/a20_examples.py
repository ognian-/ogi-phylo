"""Decode the positively priced triples and display one small shared-index obstruction."""
from argparse import ArgumentParser
from collections import defaultdict
from pathlib import Path
from a19_repack import ARCHIVES, check, records, table, tags
from a19_repack_branch import ledger
from a19_repack_rows import Bank, Conditions, parse_terms, terms
from a20_crossprice import Atlas
from a20_allpairs import key
from a20_coherence import coherent
from a20_separate import UNIT


def report(atlas, root):
    b = atlas.b
    probe = ledger(root.parent / "forecast", "probe")
    ids = defaultdict(list)
    for r in records(root / "triples.tsv"):
        ids[key(r)].append(tuple(int(r[x]) for x in "ijk"))
    prior = {key(r): int(r["generated"]) for r in records(root / "separation.tsv")
             if r["method"] == "triangles"}
    points = {key(r): parse_terms(r["witness"]) for r in records(root / "all-pairs.tsv")}
    distinguished = set()
    active = []
    features = []
    for r in records(root / "coherent-prices.tsv"):
        if r["mode"] != "shared" or not int(r["strict"]):
            continue
        address = key(r)
        cond = Conditions(b, *probe[address][:2])
        start = len(b.rows)+prior[address]+int(r["extra"])
        for j, v in parse_terms(r["packing"]).items():
            if j < start:
                continue
            triple = ids[address][j-start]
            body, rhs = coherent(atlas, triple)
            deficit = UNIT*rhs-sum(c*points[address].get(i, 0) for i, c in body)
            if deficit > 0:
                distinguished.add(address)
            live = [[x for x in atlas.groups[k] if not x & cond.drop] for k in triple]
            width = list(map(len, live))
            check(min(width) >= 1, "inactive projection")
            active.append((*address, *triple, v, deficit, *width,
                           *(terms(dict(atlas.event(k)[0])) for k in triple)))
            for h in range(3):
                hub = live[h]
                others = [(h+i)%3 for i in (1, 2)]
                shared = [{i for i, g in enumerate(hub)
                           if any(not (atlas.kills(g) & x) for x in live[t])} for t in others]
                check(all(shared), "missing binary option")
                if shared[0].isdisjoint(shared[1]):
                    order = [h, *others]
                    features.append((sum(width), *address, *(triple[k] for k in order),
                                     *(width[k] for k in order), *map(tags, shared),
                                     *(terms(dict(atlas.event(triple[k])[0])) for k in order)))
    check(features and distinguished == points.keys(), "missing separation of an all-pair point")
    table(root / "d10-paid-triples.tsv", "box piece path i j k price deficit_1e9 ni nj nk sites_i sites_j sites_k",
          active)
    table(root / "d10-example.tsv", "width box piece path hub a b n_hub n_a n_b support_a support_b "
          "sites_hub sites_a sites_b", [min(features)])


if __name__ == "__main__":
    parser = ArgumentParser(description=__doc__)
    parser.add_argument("work", type=Path)
    parser.add_argument("--data", type=Path, default=ARCHIVES)
    args = parser.parse_args()
    report(Atlas(Bank(args.data)), args.work)
