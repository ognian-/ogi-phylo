"""Re-license an old omission price on a new branch, without solving an LP."""
from argparse import ArgumentParser
from collections import Counter
from pathlib import Path
from a19_repack import ARCHIVES, check, masks, parse, records, table
from types import SimpleNamespace
from a19_repack_check import verify
from a19_repack_rows import CAP, Conditions, pack, parse_terms, terms
from a20_allpairs import key
from a23_overlay import FILTER, term_rows
from a23_signed import volume
from a24_search import prior, rank, PANEL, engine, clipped, order
from a24_portfolio import restrict_to


def outside(pool):
    remaining = rank(pool)[PANEL:]
    return remaining[:384] + sorted(remaining[384:],key=lambda k:(-pool[k][0][3],k))[:32]


def sources(root,pool):
    # Only the first outer slice is available for this transfer test.
    candidates = []
    for r in records(root/'trials-outer0.tsv'):
        if int(r['strict']) and r['packing']!='-':
            a,b = pool[key(r)][0][:2]
            candidates.append((a,b|parse(r['absent']),parse_terms(r['packing'])))
    return candidates


def apply(bank, candidate, need, ban):
    _, outcome, updated, _ = bank.screen.close(need,ban,True)
    if outcome in ('debit','cross'):
        return 'pressure', -1, 0, 0
    cond = Conditions(bank,updated,ban)
    def distance(i):
        a,b,_ = candidate[i]
        return 2*len(need ^ a) + len(ban ^ b), i
    for j in sorted(range(len(candidate)),key=distance)[:3]:
        weights = candidate[j][-1]
        cond.strengthen(weights)
        # Reuse multiplier proposals only. Drop now-trivial rows, recompute
        # capacities, and check the new integer packing on this exact domain.
        weights = {i:w for i,w in weights.items() if bank.rows[i][1] or i in cond.raised}
        num,den = pack(bank,cond,weights)
        if num > CAP*den:
            row = dict(numerator=num,denominator=den,strict=1,packing=terms(weights))
            check(verify(bank,cond,row,len(bank.rows)), "failed to transfer")
            return 'dual',j,num,den
    return 'open', -1, 0, 0


def main(root,data):
    pool, filters = prior(data)
    bank,_ = engine(data,False)
    targets = sorted({x for s in bank.copies for g in bank.proof.single[s] for x in g})
    catalog = sources(root,pool)
    known = set(outside(pool))
    tail = [k for k in rank(pool)[PANEL:] if k not in known][:512]
    reports, receipt, tally = [], [], Counter()
    for i,k in enumerate(tail,1):
        v,_,_,label,before = pool[k]
        current = clipped(v,filters,label)
        menu = SimpleNamespace(targets=targets)
        seq,w = order(menu,v,current,before)
        prefix = set()
        cost = 0
        for x in seq:
            if 100*(cost+w[x]) > before:
                break
            prefix.add(x)
            cost += w[x]
        status,j,num,den = apply(bank,catalog,v[0],v[1]|prefix)
        mass = before
        if status != 'open':
            restricted = restrict_to(v,current,frozenset(prefix))
            mass = volume(restricted)
            check(0<=mass<=cost,'failed to bound union')
            if mass:
                receipt.extend(term_rows(k,restricted))
        reports.append((*k,status,j,num,den,before,mass,masks(prefix)))
        tally[status]+=1
        if i%32==0:
            print(i,tally,flush=True)
    table(root/'transfer.tsv','box piece path status source numerator denominator before after absent',reports)
    table(root/'new-transfer.tsv',FILTER,receipt)


if __name__ == '__main__':
    p = ArgumentParser(description=__doc__)
    p.add_argument('root',type=Path)
    p.add_argument('--data',type=Path,default=ARCHIVES)
    args=p.parse_args()
    main(args.root,args.data)
