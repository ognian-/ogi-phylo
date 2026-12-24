"""Price dependence of completed branch proofs on the transferred and live joined rows."""
from argparse import ArgumentParser
from collections import Counter, defaultdict
from pathlib import Path

from a19_repack import check, records
from a19_repack_rows import CAP,DEN,parse_terms
from a27_soft import strengthen, Layers
from a28_cut_display import prove
from a28_reprice import Results, key
from a28_tight import verify_rows
from a31_frontier import model
from a32_join import A31, incoming
from a32_frontier import PREVIOUS, RANKS, OLD, BANK, SEED

BILL = ('rank box piece path source installed priced closed weighted weakened dropped')
ALL = ('inherited','transfer','join','support','quartet','projected')


def replay(root,data,check_only,cohort):
    incoming(data)
    folder = root/cohort
    s = model(data)
    models = {}
    charges = Results(folder/'credit.tsv',BILL,check_only)
    extra = defaultdict(list)
    for r in records(folder/'bank.tsv',BANK.split()):
        n = int(r['rank'])
        extra[n].append((int(r['wave']),r['source'],tuple(parse_terms(r['body']).items()),int(r['rhs'])))
    old,live = defaultdict(list),defaultdict(list)
    for r in records(data/A31/'extension/prices.tsv',SEED.split()):
        if int(r['rank']) in OLD:
            old[int(r['rank'])].append(r)
    if cohort=='carry':
        for n in RANKS[cohort]:
            old[n].extend(r for r in records(root/PREVIOUS[n]/'prices.tsv',SEED.split())
                          if int(r['rank'])==n)
    for r in records(folder/'prices.tsv',SEED.split()):
        live[int(r['rank'])].append(r)
    ix = {i:j for j,i in enumerate(s.b.copies)}
    layers = Layers(297,{i:s.b.proof.cols[i-1] for i in ix})
    for n in RANKS[cohort]:
        s.setup(n)
        p,_ = verify_rows(s)
        strengthen(p,layers,s.b,s.c.need)
        cost = [*s.b.copies.values()] + [0]*(len(p.bounds)-len(ix))
        start = len(p.rows)
        positions = defaultdict(set)
        dates = {}
        for wave,label,terms,rhs in extra[n]:
            positions[label].add(len(p.rows))
            dates[len(p.rows)] = wave
            p.rows.append((tuple((ix[i],a) for i,a in terms),rhs))
        positions['projected'] = positions['transfer']|positions['join']
        if cohort=='carry':
            previous = [r for r in records(root/PREVIOUS[n]/'bank.tsv',BANK.split()) if int(r['rank'])==n]
            positions['projected'].update(start+j for j,r in enumerate(previous)
                                          if r['source'] in ('transfer','join'))
        stats = defaultdict(Counter)
        stack = [('0',p.bounds)]
        for i,r in enumerate(old[n]+live[n]):
            branch,box = stack.pop()
            check(branch==r['branch'] and s.k==key(r),'wrong replayed branch')
            value = int(r['price'])
            if i>=len(old[n]):
                weights = parse_terms(r['dual'])
                check(all(z<start or dates[z]<=int(r['wave']) for z in weights),'credit on future cuts')
                check(prove(s.b.base,cost,p.rows,box,weights)==value,'broken reference cost')
                for label in ALL:
                    keys = positions[label]&weights.keys()
                    if not keys:
                        continue
                    q = stats[label]
                    q['priced'] += 1
                    q['weighted'] += len(keys)
                    if value<=CAP*DEN:
                        continue
                    q['closed'] += 1
                    reduced = {j:w for j,w in weights.items() if j not in keys}
                    alt = prove(s.b.base,cost,p.rows,box,reduced)
                    q['weakened'] += alt<value
                    q['dropped'] += alt<=CAP*DEN
            j,k = int(r['variable']),int(r['cut'])
            if j<0:
                if value<=CAP*DEN:
                    stack.append((branch,box))
            else:
                lo,hi = box[j]
                check(lo<=k<hi,'wrong price split')
                left,right = box.copy(),box.copy()
                left[j],right[j] = (lo,k),(k+1,hi)
                stack.extend([(branch+'R',right),(branch+'L',left)])
        models[n] = (p,stack,s.c.need,s.c.ban,s.b)
        for label in ALL:
            charges.add((n,*s.k,label,len(positions[label]),
                         *(stats[label][k] for k in ('priced','closed','weighted','weakened','dropped'))))
    charges.finish()
    return models


if __name__=='__main__':
    cli = ArgumentParser(description=__doc__)
    cli.add_argument('out',type=Path)
    cli.add_argument('data',type=Path)
    cli.add_argument('stage',choices=tuple(RANKS))
    cli.add_argument('--check',action='store_true')
    a = cli.parse_args()
    replay(a.out,a.data,a.check,a.stage)
