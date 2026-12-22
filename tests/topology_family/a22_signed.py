"""Recount first-present unions as telescoping differences without expanding all products."""
from argparse import ArgumentParser
from collections import Counter
from functools import lru_cache
from itertools import combinations
from pathlib import Path
from a19_binary import independent
from a19_repack import ARCHIVES, check, pin, records, table
from a19_repack_branch import ledger
from a21_inputs import parents
from a22_inputs import predecessor
from a22_join import SIGNED, read
from a22_search import ARMS, BUDGET, first


def pack(parts):
    """Compress only literal consecutive runs, keeping strengthened pieces whole."""
    terms = Counter()
    i = 0
    while i < len(parts):
        a, b = parts[i]
        j = i
        if i+1 < len(parts):
            pivot = parts[i+1][1]-b
            if len(pivot) == 1 and pivot <= a:
                req, ban = a-pivot, b
                while j < len(parts):
                    pos, neg = parts[j]
                    x = pos-req
                    if neg != ban or not req <= pos or len(x) != 1 or x & ban:
                        break
                    ban = ban | x
                    j += 1
        if j-i >= 3:
            terms[req, b] += 1
            terms[req, ban] -= 1
            i = j
        else:
            terms[a, b] += 1
            i += 1
    return {k: v for k, v in terms.items() if v}


def product(left, right):
    terms = Counter()
    for (a, b), u in left.items():
        for (c, d), v in right.items():
            if not (a & d or b & c):
                terms[a | c, b | d] += u*v
    return {k: v for k, v in terms.items() if v}


def run(root, data):
    pin(root/"leaves-12.tsv", SIGNED)
    prev = predecessor(data)
    common = first(ledger(root, 12), prev)
    origins = {a: read(root, prev, a)[0] for a in ARMS}
    plans = [()] + [(a,) for a in ARMS] + list(combinations(ARMS, 2))
    counter = lru_cache(maxsize=16384)(independent)
    result = []
    for n, k in enumerate(parents(prev), 1):
        start = pack([v[:2] for v in common[k].values()])
        for names in plans:
            cap = BUDGET//len(names) if names else 0
            panel = start
            raw = len(common[k])
            visits = 0
            for arm in names:
                recipe = origins[arm][k, cap]
                raw *= len(recipe)
                right = pack(recipe)
                visits += len(panel)*len(right)
                panel = product(panel, right)
            mass = sum(v*counter(297, a, b) for (a, b), v in panel.items())
            check(0 <= mass <= prev[k][2], "invalid signed volume")
            result.append((*k, "+".join(names) or "initial", raw, visits, len(panel), mass))
        if n % 16 == 0:
            print(n, counter.cache_info(), flush=True)
    table(root/"telescoped.tsv", "box piece path arm naive_products visits terms mass", result)


def validate(root):
    stats = {}
    for x, y in zip(records(root/"telescoped.tsv"), records(root/"d10-by-root.tsv"), strict=True):
        check(all(x[f] == y[f] for f in ("box", "piece", "path", "arm", "mass")), "different intersection")
        s = stats.setdefault(x["arm"], Counter())
        s.update({k: int(x[k]) for k in ("naive_products", "visits", "terms")})
        s["explicit"] += int(y["products"])
        s["live"] += int(y["cells"])
        s["roots"] += 1
    columns = "roots naive_products explicit visits live terms".split()
    table(root/"d10-telescope.tsv", "arm "+" ".join(columns),
          ((arm, *(s[k] for k in columns)) for arm, s in stats.items()))


if __name__ == "__main__":
    p = ArgumentParser(description=__doc__)
    p.add_argument("work", type=Path)
    p.add_argument("--data", type=Path, default=ARCHIVES)
    p.add_argument("--verify", action="store_true")
    args = p.parse_args()
    if args.verify:
        validate(args.work)
    else:
        run(args.work, args.data)
