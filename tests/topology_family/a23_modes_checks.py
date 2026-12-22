"""Audit the A23 pre-wave lock independently from the post-wave prices."""
from collections import defaultdict
from pathlib import Path
import numpy as np
import sys

from a19_repack import check, pin, records
from a21_inputs import parents
from a21_modes_checks import check_parity, check_permutation, differential
from a22_modes import location
from a22_modes_grade import read_orders
from a23_inputs import A22, predecessor
from a23_modes import (BUDGET, CATALOG, EXTRA, METHODS, NULL_NAMES, WIDTH,
                       correction, load_matrix, pick, spectral)

SEAL = '09a079ce1dd4d24ea61f0ed2cd2d67d134cfaf563081ff0ba39a4652306faaf5'


def validate(data,run,out):
    pin(out/'seal.sha256',SEAL)
    paths = {'':out, 'code':Path(__file__).parent, 'proof':run/'proof', 'forecast':run/'forecast',
             'A22':data/A22/'proof', 'A19':(data/CATALOG).parent}
    for line in (out/'seal.sha256').read_text().splitlines():
        sha,name = line.split()
        group,_,short = name.rpartition('/')
        pin(paths[group]/short,sha)
    old = predecessor(data)
    ordered = parents(old)
    menus = read_orders(out/'lock.tsv') | read_orders(out/'extra.tsv')
    banks = defaultdict(set)
    for r in records(out/'features.tsv'):
        n = int(r['parent'])
        t = tuple(int(r[k]) for k in ('i','j','k'))
        check(t not in banks[n] and t==tuple(sorted(set(t))) and 1<=n<=96, 'bad candidate')
        check(float(r['capacity'])>0 and max(float(r[v]) for v in ('original_deficit','matched_deficit'))>0,
              'not a parent violation')
        banks[n].add(t)
    check(len(menus)==96*len((*METHODS,*EXTRA)), 'incomplete menu matrix')
    for n,r in enumerate(records(out/'work.tsv'),1):
        check(int(r['parent'])==n and location(r)==ordered[n-1] and len(banks[n])==int(r['remainder']),
              'wrong bank')
        first = menus[n,'matched'][:WIDTH]
        check(len(first)==int(r['first']) and not set(first)&banks[n], 'bad prefix')
        banks[n].update(first)
        for m in (*METHODS,*EXTRA):
            offered = menus[n,m]
            size = int(r['matched'] if m=='matched' else r['base']) if m in METHODS[:5] else len(banks[n])
            check(len(offered)==min(BUDGET,size) and set(offered)<=banks[n], 'wrong membership or slot budget')
            if m not in METHODS[:5]:
                check(offered[:len(first)]==first, 'changed first menu')
    return old,ordered,banks,menus


def unit_tests():
    check_parity()
    check_permutation()
    differential()
    check(len(NULL_NAMES)==15,'wrong null budget')
    # A repeated site in two rows plus its singleton has load three.
    q = load_matrix([(-5,0,1)],{0:{5:1},1:{5:1,7:1}})
    check(np.allclose(q,[[3/np.sqrt(10),1/np.sqrt(10)]]),'lost multiplicity')
    # Repeated fourth singular value must retain its entire eigenspace.
    energy,k = spectral(np.eye(7),np.array([6,5,4,3,3,3,0]))
    check(k==6 and np.allclose(energy,[1]*6+[0]), 'broken eigenspace')
    check(not np.any(correction([np.arange(6)],np.arange(6)*2)), 'linear trend remained')
    ids = [(j,j+100,j+200) for j in range(40)]
    rows = {j:{j:1} for t in ids for j in t}
    def view(ts):
        return dict(parent=1, witness='1=1', order={m:ts[:32] for m in METHODS[:5]},
                    detail=[(1,*t,t[0],1,1,.5) for t in ts], gaps={str(i):0 for i in rows})
    for left,right in ((0,0),(0,9),(20,0),(6,12),(37,23)):
        a,b = ids[:left],list(reversed(ids))[:right]
        arms,_,_ = pick(view(a),view(b),rows)
        for name in (*METHODS[5:],*EXTRA):
            seq = arms[name]
            check(seq[:min(len(b),16)]==b[:16] and len(seq)==len(set(seq))==min(32,len(set(a+b))),
                  'short head, duplicate or wrong cap')
    arms,_,_ = pick(view(ids),dict(witness='-'),rows)
    check(not any(arms.values()), 'forecast for closed parent')


if __name__ == '__main__':
    unit_tests()
    *_,banks,menus = validate(*map(Path,sys.argv[1:]))
    print('verified',len(menus),'menus across',len(banks),'parents,', sum(map(len,banks.values())), 'bank rows')
