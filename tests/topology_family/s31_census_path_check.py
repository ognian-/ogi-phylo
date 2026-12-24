"""Audit the q-rule obstruction and its weak- and strong-marker grammars."""
from argparse import ArgumentParser
from itertools import product
from pathlib import Path
from random import Random
from tempfile import TemporaryDirectory

from optimal import brute, check
from s31_census import save
from s31_census_core import price, trees
from s31_census_path import Family, fast_count, path, relations, sizes, templates, topology
from s31_census_verify import decode_set
from s31_census_walk import exhaustive
from u29_region import nn, productions, encode

ORDERS = (1, 2, 3, 4, 5, 6, 8, 12, 16, 24, 30, 62)
FIELDS = ("q tips copies distinct sites price count loser neighbors "
          "sampled first last")
HISTORY = ("q copies tips full_enumeration scored winners "
           "predicted matched")
DETAIL = "q copies distinct target score variant winner price removed_rules added_rules"


def validate_relation(s):
    """Independently vary the two port colors on a concrete named segment."""
    candidates = templates(s)
    check({key:len(group) for key,group in candidates.items()}==relations(s), "bad formula")
    words = path(s-1,1,False) if s>1 else ("A","C","A","C")
    seen = set()
    for r, group in candidates.items():
        for t in group:
            check(t not in seen, "overlapping orientations")
            seen.add(t)
            check(all(price([x[j] for x in words], t)==2 for j in range(1,s)),
                  "lost a marker")
            actual = 0
            for i,(l,u) in enumerate(product("AC", repeat=2)):
                c = price([l,*[x[0] for x in words[1:-1]],u], t)
                check(c >= 1, "bad pair cost")
                actual |= (c==1)<<i
            check(actual==r, "wrong feasible color relation")
    return len(seen)


def complete(dest):
    evidence = []
    for q in (1,2,3):
        data = path(q,1,False)
        if q <= 2:
            raw = {}
            best, found = brute(data[0],data[1:],raw)
            winners = {decode_set(len(data)-1, t) for t in found}
            total = len(raw)
            method = "Sankoff"
        else:
            hist, winners = exhaustive(data)
            best, total = min(hist), hist.total()
            method = "Fitch"
        check(best==2*q+1 and total==trees(len(data)-1), "wrong weak optimum")
        for copies in (1,2):
            new = path(q,copies,False)
            # Every extra marker costs at least one, so testing the weak
            # minimum set suffices for the strong minimum here.
            retained = {t for t in winners if price(new,t)==1+q*(copies+1)}
            family = Family(q,copies)
            decoded = {family.unrank(i) for i in range(family.count)}
            check(retained == decoded and len(decoded)==family.count, "missing or extra tree")
            print("literal",q,copies,method,total,len(retained),flush=True)
            evidence.append((q,copies,len(data)-1,method,total,len(winners),family.count,len(decoded)))
    save(dest/"s31-census-path-audit.tsv", HISTORY, evidence)


def checks(dest):
    claims, names, sample_ledger = [], [], []
    comparison = sizes(257,1)
    sequence = []
    terms = [0,1,10,70,439]
    for m in range(5,4098):
        terms.append(9*terms[m-1]-21*terms[m-2]+23*terms[m-3]-28*terms[m-4]+20*terms[m-5])
    for q in (*range(1,257),512,1000,4096):
        weak = fast_count(q,1)
        check(weak==terms[q+1] and (q>256 or weak==comparison[q+1][1]), "recurrence mismatch")
        if q in ORDERS or q in (100,256,512,1000,4096):
            sequence.append((q,2*q+3,weak,fast_count(q,2)))
    save(dest/"s31-census-recurrence.tsv","q n weak strong",sequence)
    for s in range(1,7):
        print("validated segment",s,validate_relation(s),flush=True)
    for q in ORDERS:
        m = q+1
        for copies in (1,2):
            family = Family(q,copies)
            if copies==2:
                check(family.count==3**m-2**m, "strong formula")
            for distinct in (False,True):
                words = path(q, copies, distinct)
                n = len(words)-1
                check(n==2*q+3 and len(set(words))==n+1-2*int(not distinct), "tip equalities")
                opt = m+q*copies+2*int(distinct)
                target = topology("L"*m)
                check(price(words,target)==opt+1, "not a loser")
                before = set(productions(target))
                neighbors = set(nn(target))
                rules, clades = set(),set()
                for j in range(m):
                    neighbor = topology("L"*j+"G"+"L"*(q-j))
                    after = set(productions(neighbor))
                    change = before ^ after
                    flip = {k[0] for k in before}^{k[0] for k in after}
                    check(neighbor in neighbors and price(words,neighbor)==opt and
                          len(change)==4 and len(flip)==2 and not change & rules and
                          not flip & clades, "bad simultaneous obstruction")
                    rules.update(change)
                    clades.update(flip)
                    if q in (1,2,3,6,12,30) and copies==1 and distinct:
                        text = lambda p: ",".join(f"{a}/{b}" for _,a,b in sorted(p))
                        names.append((q,copies,int(distinct),encode(target),opt+1,j+1,
                                      encode(neighbor),opt,text(before-after),text(after-before)))
                try:
                    family.rank(target)
                except ValueError:
                    pass
                else:
                    raise AssertionError("accepted losing order")
                rng = Random(f"S31/select/{q}/{copies}")
                chosen = (range(family.count) if q<=3 else
                          sorted({0,family.count-1,*(rng.randrange(family.count) for _ in range(12))}))
                for i in chosen:
                    t = family.unrank(i)
                    check(price(words,t)==opt and family.rank(t)==i, "failed random access")
                    if distinct and i in (0,family.count-1):
                        sample_ledger.append((q,copies,int(distinct),i,encode(t)))
                claims.append((q,n,copies,int(distinct),len(words[0]),opt,family.count,
                               opt+1,m,len(chosen),encode(family.unrank(0)), encode(family.unrank(family.count-1))))
    save(dest/"s31-census-paths.tsv", FIELDS, claims)
    save(dest/"s31-census-rule-tests.tsv",DETAIL,names)
    save(dest/"s31-census-ranks.tsv","q copies distinct rank winner",sample_ledger)


if __name__=="__main__":
    cli = ArgumentParser(description=__doc__)
    cli.add_argument("out",type=Path)
    cli.add_argument("--check",action="store_true")
    a = cli.parse_args()
    with TemporaryDirectory() as work:
        dest = Path(work) if a.check else a.out
        if not a.check:
            complete(dest)
        checks(dest)
        if a.check:
            for f in dest.iterdir():
                check(f.read_bytes()==(a.out/f.name).read_bytes(), "changed path proof")
