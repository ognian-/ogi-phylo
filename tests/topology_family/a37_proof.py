"""Carry all A36 parent and signed child addresses and replay rank 368."""
from collections import Counter
from functools import lru_cache
from pathlib import Path
import sys

from a19_repack import check, parse, records
from a28_reprice import key
from a28_cut_support import Support
from a32_frontier import restore,BUDGET as OLD
from a32_join import A31
from a33_data import A32
from a33_frontier import resume
from a33_groups import saved
import a36_proof as previous
from c37_sources import A36,verify

PANEL=(987,830,148,854,368,485,1890,997,855,11)
CARRY={368:('next',)}
SPLITS=192
BUDGET=511


def inherited(data,number,source,base,panel):
    verify(data,source,number,{'proof'})
    old,children=base(data)
    limits=list(records(data/source/'proof/limits.tsv'))
    domains=list(records(data/source/'proof/domains.tsv'))
    for t,b in zip(limits,old,strict=True):
        check((t['rank'],key(t),t['incoming'])==(b['rank'],key(b),b['effective'])
              and 0<=int(t['effective'])<=int(b['effective']),'different upper population')
    ranking=sorted((r for r in limits if int(r['effective'])),key=lambda r:(-int(r['effective']),key(r)))
    pos={r['rank']:str(j) for j,r in enumerate(ranking,1)}
    for q,r in zip(domains,(r for r in children if r['rank'] in pos),strict=True):
        check(q==dict(r,position=pos[r['rank']]),'replaced signed child')
    check(set(pos)=={r['rank']for r in domains}and tuple(map(int,pos))[:len(panel)]==panel,
          'wrong targets')
    return limits,domains,len(pos)


@lru_cache(maxsize=1)
def incoming(data):
    limits,domains,total=inherited(data,36,A36,previous.incoming,PANEL)
    check((len(limits),len(domains),total)==(2092,1739,1415),'A36 coverage')
    return limits,domains


def initialize(data):
    p,cells,effort=previous.signed_setup(data,PANEL,incoming(data),CARRY)
    check([a[-1] for a,z in p.initial.items()if a[0]==368 and z]==[2],'lost A32 signed caps')
    check(Counter(int(q['rank']) for q in p.domains if int(q['rank'])in PANEL)==
          Counter({k:(2 if k in (368,485)else 4 if k==11 else 1)for k in PANEL}),'missing siblings')
    return p,cells,effort


def displays(data):
    tests=previous.displays(data)
    for r in records(data/A36/'proof/displays.tsv'):
        if r['source']=='display':
            tests.append((int(r['rank']),int(r['site']),parse(r['marks'])))
    return tests


def replay(data,n,s,p,prior,index,bank,cover,carry=CARRY):
    if n not in carry:
        return 0,0,0
    prev,left=restore(data/A31,s,Support(s),p,prior,n,index,bank,cover)
    right=0
    for name in carry[n]:
        prev,spent=resume(data/A32/name,s,p,prior,n,index,bank,cover,prev,OLD[name])
        right+=spent
    before=saved(data)[n]
    check(cover.terminal is None and [a for a,_ in cover.stack]==before.pending and
          bank==before.bank and prev==before.last,'different old stack')
    return left,right,len(cover.stack)


def init(data,ranks,carry=CARRY):
    old=saved(data)
    return {n:(old[n].pending.copy(),old[n].last) if n in carry else (['0'],None) for n in ranks}


def first(root,data,mode):
    states=previous.build(root,data,mode,PANEL,incoming,new_displays=displays,restore_old=replay)
    live=previous.price(root,data,states,mode,PANEL,initialize,SPLITS)
    return states,live


if __name__=='__main__':
    first(Path(sys.argv[1]),Path(sys.argv[2]),sys.argv[3])
