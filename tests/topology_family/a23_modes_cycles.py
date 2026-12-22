"""Look for every remaining violated +1 triple after the disjoint-hub fixed point.

A candidate with a universally compatible edge and empty three-way join
already has disjoint projections at the opposite vertex. The remaining
counterexamples are triangles on the graph of non-universal edges.
"""
from bisect import bisect_left
from functools import lru_cache
from pathlib import Path
import sys

from a19_repack import check, records, table
from a19_repack_branch import ledger
from a19_repack_rows import Bank, parse_terms
from a20_crossprice import Atlas
from a20_separate import UNIT
from a21_forecast_oracle import Domain, FIELDS
from a21_modes import Supports
from a22_modes import location
from a22_modes_grade import save
from a23_modes_checks import validate
from a23_modes_fresh import load, seed
from a23_modes_grade import panels


class Triangles(Supports):
    @lru_cache(maxsize=131072)
    def joined(self,a,b,c):
        options = self.options
        for bad in self.kills(a)[0]:
            right = [z for z in options[c] if not bad&z]
            if not right:
                continue
            for y,mask in zip(options[b],self.kills(b)[0]):
                if not bad&y and any(not z&mask for z in right):
                    return True
        return False

    def missing(self,items):
        """Require that the input already satisfies every pair and disjoint-hub row."""
        items.sort()
        gap,events,states = zip(*items,strict=True) if items else ((),(),())
        choices = [self.options[u] for u in states]
        n = len(items)
        bad = [self.kills(u) for u in states]
        union = []
        for opts in choices:
            mask = 0
            for v in opts:
                mask |= v
            union.append(mask)
        masks,first = [0]*n,[0]*n
        edges = candidates = tested = scans = 0
        for i,s in enumerate(gap):
            for j in range(i+1,bisect_left(gap,UNIT-s)):
                scans += 1
                if bad[i][1]&union[j]:
                    masks[i] |= 1<<j
                    edges += 1
                    if bad[i][0][0]&choices[j][0]:
                        first[i] |= 1<<j
        failures = []
        for i,s in enumerate(gap):
            if 3*s>=UNIT:
                break
            todo = masks[i]
            while todo:
                bit = todo&-todo
                j = bit.bit_length()-1
                todo -= bit
                if s+2*gap[j]>=UNIT:
                    break
                bound = bisect_left(gap,UNIT-s-gap[j])
                third = masks[i]&masks[j]&((1<<bound)-1)
                candidates += third.bit_count()
                if not first[i]&bit:
                    third &= first[i]|first[j]
                tested += third.bit_count()
                while third:
                    flag = third&-third
                    k = flag.bit_length()-1
                    third -= flag
                    ids = sorted((states[i],states[j],states[k]),key=lambda u:(len(self.options[u]),u))
                    if not self.joined(*ids):
                        failures.append(tuple(sorted((events[i],events[j],events[k]))))
        return sorted(failures),(n,scans,edges,candidates,tested)


def audit(data,run,out):
    old,_,banks,menus = validate(data,run,out)
    wave = ledger(run/'proof',14)
    problem = Atlas(Bank(data))
    search = Triangles(problem)
    main,other = load(out,'aux'),load(out,'aux-siblings')
    scope,prices = main[0]|other[0],main[1]|other[1]
    endpoints = {location(r):r for r in records(out/'fresh-prices.tsv',FIELDS.split())}
    fixed = {location(r) for r in records(out/'d10-modes-fresh.tsv') if r['status']=='fixed'}
    report,proposals = [],[]
    for label,n,k,control,first in panels(run,out,old,banks,menus):
        if k not in fixed:
            continue
        model = Domain(problem,wave[k])
        if k in endpoints:
            point = parse_terms(endpoints[k]['witness'])
        else:
            point = seed(scope[k],dict(pairs=control,first=first,**prices.get(k,{})))
        items = []
        for i,c in model.gaps(point).items():
            if c<UNIT:
                options = tuple(model.live(i))
                check(c>=0 and options, 'unpaid unary')
                items.append((c,i,search.add(options)))
        missing,work = search.missing(items)
        for q in missing:
            check(model.classify(q)=='shared', 'bad remaining triangle')
            proposals.append((label,n,*k,*q))
        report.append((label,n,*k,*work,len(missing)))
        if len(report)%4==0:
            print(len(report),'addresses',len(proposals),'remaining triples',flush=True)
    check(len(report)==len(fixed),'incomplete fixed-point sweep')
    table(out/'d10-modes-cycles.tsv','cohort parent box piece path live pairs edges triangles tested missing',report)
    table(out/'cycles.tsv','cohort parent box piece path i j k',proposals)
    save(out,run,'cycles',['d10-modes-cycles.tsv','cycles.tsv','fresh.sha256'],[])
    print('tested',sum(r[-2] for r in report),'missing',len(proposals))


if __name__ == '__main__':
    audit(*map(Path,sys.argv[1:]))
