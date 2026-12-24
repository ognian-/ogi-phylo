"""Measure the effect of deleting each new row class from the recorded dual prices."""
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
from a32_join import A31
from a32_meter import BILL
from a33_data import A32, SOURCE as BEFORE
from a34_data import A33, SOURCE, incoming, display_seed
from a34_display import checked, translate
from a34_frontier import ALL, BANK, SEED

LABELS = ('inherited','six','five','singleton','transfer','grow','join','support','quartet',
          'injected','display','prior_quartet','all_growth','all_conditions','all_new')


def labels(cohort):
    if cohort=='reserve':
        return (*LABELS[:-4],'learned','colour',*LABELS[-4:])
    return LABELS


def replay(root,data,check_only,cohort):
    kinds = labels(cohort)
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
    for n in ALL[cohort]:
        if n==586:
            old[n] = display_seed(data)[1]
        if n in SOURCE:
            dirs = [data/A33/SOURCE[n]]
            if n in BEFORE:
                dirs = [data/A31/'extension',*(data/A32/name for name in BEFORE[n]),*dirs]
            for src in dirs:
                old[n].extend(r for r in records(src/'prices.tsv',SEED.split()) if int(r['rank'])==n)
    for r in records(folder/'prices.tsv',SEED.split()):
        live[int(r['rank'])].append(r)
    ix = {i:j for j,i in enumerate(s.b.copies)}
    layers = Layers(297,{i:s.b.proof.cols[i-1] for i in ix})
    for n in ALL[cohort]:
        s.setup(n)
        p,_ = verify_rows(s)
        strengthen(p,layers,s.b,s.c.need)
        cost = [*s.b.copies.values()] + [0]*(len(p.bounds)-len(ix))
        start = len(p.rows)
        positions = defaultdict(set)
        dates = {}
        for wave,label,terms,rhs in extra[n]:
            check(label in kinds[:-4],'unknown row family')
            positions[label].add(len(p.rows))
            dates[len(p.rows)] = wave
            if n==952 and label=='quartet' and wave==1:
                positions['prior_quartet'].add(len(p.rows))
            if label in ('injected','display'):
                p.rows.append(checked(p,ix,s.c.need,(terms,rhs),layers,s.b))
            else:
                check(all(i>0 for i,c in terms),'unlicensed display')
                p.rows.append(translate(p,ix,s.c.need,(terms,rhs)))
        positions['all_growth'] = (positions['six']|positions['five']|positions['grow']|
                                   positions['learned']|positions['colour'])
        positions['all_conditions'] = positions['injected']|positions['display']
        positions['all_new'] = set(dates)-positions['inherited']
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
                alternatives = {}
                for label in kinds:
                    keys = positions[label]&weights.keys()
                    if not keys:
                        continue
                    q = stats[label]
                    q['priced'] += 1
                    q['weighted'] += len(keys)
                    if value<=CAP*DEN:
                        continue
                    q['closed'] += 1
                    tag = frozenset(keys)
                    if tag not in alternatives:
                        reduced = {j:w for j,w in weights.items() if j not in keys}
                        alternatives[tag] = prove(s.b.base,cost,p.rows,box,reduced)
                    alt = alternatives[tag]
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
        p.frame = s
        models[n] = (p,stack,s.c.need,s.c.ban,s.b)
        for label in kinds:
            charges.add((n,*s.k,label,len(positions[label]),
                         *(stats[label][k] for k in ('priced','closed','weighted','weakened','dropped'))))
    charges.finish()
    return models


if __name__=='__main__':
    cli = ArgumentParser(description=__doc__)
    cli.add_argument('out',type=Path)
    cli.add_argument('data',type=Path)
    cli.add_argument('stage',choices=tuple(ALL))
    cli.add_argument('--check',action='store_true')
    a = cli.parse_args()
    replay(a.out,a.data,a.check,a.stage)
