"""Reprice the most concentrated signed residuals once after all other exclusions."""
from argparse import ArgumentParser
from pathlib import Path
from a19_repack import ARCHIVES, check, table
from a22_search import Bounded, BUDGET, partition
from a22_signed import pack, product
from a23_overlay import FILTER, read_polynomials, term_rows
from a23_priority import load
from a23_signed import volume
from a24_search import rank, order, engine, finish, prune

LIMIT = 16


def run(root,data,fit):
    pool = load(root,'core')
    filters = read_polynomials(root/'core-filter.tsv')
    bank, solver = engine(data,fit)
    q = Bounded(bank,root,solver,'refresh')
    history, receipts = [], []
    for i,k in enumerate(rank(pool)[:LIMIT],1):
        v,_,_,label,before = pool[k]
        current = filters[label] if label else {v[:2]:1}
        seq, _ = order(q,v,current,before)
        tests,strict,pivots,active,tested = q.search(k,v,seq)[BUDGET]
        if not fit:
            cells = list(partition(v,active,tested))
            joint = prune(product(current,pack(cells)))
            after = volume(joint)
            check(0<=after<=before,'invalid final purchase')
            if after<before and after:
                receipts.extend(term_rows(k,joint))
            history.append((*k,tests,strict,pivots,len(cells),len(current),len(joint),before,after))
            print('price',i,after/before,len(joint),flush=True)
        else:
            print('fit',i,tests,q.pivots,flush=True)
    finish(q)
    if not fit:
        table(root/'refresh-filter.tsv',FILTER,receipts)
        table(root/'d10-refresh.tsv','box piece path queries strict pivots members terms combined before after',history)


if __name__ == '__main__':
    p = ArgumentParser(description=__doc__)
    p.add_argument('root',type=Path)
    p.add_argument('--data',type=Path,default=ARCHIVES)
    p.add_argument('--fit',action='store_true')
    args=p.parse_args()
    run(args.root,args.data,args.fit)
