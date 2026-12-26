"""Reprice the next ten A37 parents with every enclosing signed cap."""
from collections import Counter
from functools import lru_cache
from pathlib import Path
import sys
from optimal import check
from a19_repack import records,parse
from a32_frontier import RANKS
from a36_proof import build,price,signed_setup
from a37_proof import inherited,incoming as prior,displays as previous
from c38_sources import A37

PANEL=(1326,896,441,1487,1534,127,2080,731,400,502)
BUDGET=511
SPLITS=192


@lru_cache(maxsize=1)
def incoming(data):
    limits,domains,total=inherited(data,37,A37,prior,PANEL)
    check((len(limits),len(domains),total)==(2092,1731,1411),'A37 population')
    check(not any(set(ranks)&set(PANEL)for ranks in RANKS.values()),'restore old priced starts')
    return limits,domains


def initialize(data):
    p,cells,effort=signed_setup(data,PANEL,incoming(data),{})
    check(Counter(int(q['rank']) for q in p.domains if int(q['rank'])in PANEL)==
          Counter({k:(2 if k in (127,400)else 1)for k in PANEL}),'lost signed sibling')
    return p,cells,effort


def displays(data):
    tests=previous(data)
    for r in records(data/A37/'proof/displays.tsv'):
        if r['source']=='display':
            tests.append((int(r['rank']),int(r['site']),parse(r['marks'])))
    return tests


def init(data,ranks):
    return {n:(['0'],None)for n in ranks}


def first(root,data,mode):
    states=build(root,data,mode,PANEL,incoming,new_displays=displays)
    live=price(root,data,states,mode,PANEL,initialize,SPLITS)
    return states,live


if __name__=='__main__':
    first(Path(sys.argv[1]),Path(sys.argv[2]),sys.argv[3])
