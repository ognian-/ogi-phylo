"""Carry the A22 signed filters separately from the disjoint explicit search domains."""
from argparse import ArgumentParser
from collections import Counter, defaultdict
from pathlib import Path
from a19_repack import ARCHIVES, check, masks, parse, pin, records, table
from a20_allpairs import key
from a22_signed import product
from a23_inputs import A22, predecessor
from a23_signed import audit, volume

FILTER = "box piece path coefficient mass required forbidden"
OLD = "box piece path origin prior mass"


def term_rows(k, polynomial):
    for (a, b), coef in sorted(polynomial.items(), key=lambda p: tuple(masks(y) for y in p[0])):
        yield (*k, coef, audit(a,b), masks(a), masks(b))


def read_polynomials(path):
    result = defaultdict(dict)
    for r in records(path, FILTER.split()):
        k = key(r)
        a, b = parse(r["required"]), parse(r["forbidden"])
        check((a,b) not in result[k] and int(r["coefficient"]), "bad term")
        result[k][a,b] = int(r["coefficient"])
    return dict(result)


def old_filters(data):
    path = data/A22/"proof"
    pin(path/"conjunction.tsv","2243b83200a7074c36d1dd29964bd40bedbd10c39bcfd299ace06913e6b4fc6d")
    pin(path/"d10-joint-roots.tsv","475d610afbb979fd3d70d04780df729d76b34ab3b9f9a3e09e33a982c469c085")
    groups = {key(r): (int(r["explicit"]), int(r["mass"])) for r in records(path/"d10-joint-roots.tsv")}
    covers = read_polynomials(path/"conjunction.tsv")
    # A22's conjunction was a subset of its assembled cover. With equal
    # finite counts every tree of that cover passed the predicate.
    return groups, {k: covers.get(k,{}) for k,(a,b) in groups.items() if b < a}


def inherited(k):
    return (*k[:2], k[2].split("^")[0]) if "^" in k[2] else None


def restrict(v, polynomial):
    if polynomial is None:
        return v[2]
    m = volume(product({v[:2]: 1}, polynomial))
    check(0 <= m <= v[2], "invalid clipped count")
    return m


def audit_prior(root, data):
    panel = predecessor(data)
    groups, polynomials = old_filters(data)
    explicit, clipped = Counter(), Counter()
    cells = []
    for k,v in panel.items():
        name = inherited(k)
        if name is None:
            continue
        check(name in groups, "unknown parent")
        m = restrict(v, polynomials.get(name))
        explicit[name] += v[2]
        clipped[name] += m
        if name in polynomials:
            cells.append((*k,name[2],v[2],m))
    for k,(a,b) in groups.items():
        check(explicit[k] == a and clipped[k] == b, "lost old obligation")
        if k in polynomials:
            check(volume(polynomials[k]) == b, "unrecoverable signed cover")
    table(root/"prior-effective.tsv", OLD, cells)
    print("clipped",len(cells),"empty",sum(x[-1]==0 for x in cells),audit.cache_info(),flush=True)


if __name__ == "__main__":
    p = ArgumentParser(description=__doc__)
    p.add_argument("work", type=Path)
    p.add_argument("--data", type=Path, default=ARCHIVES)
    args = p.parse_args()
    audit_prior(args.work, args.data)
