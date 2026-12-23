"""First locked conditional search and expansion of effective A23 leaves."""
from argparse import ArgumentParser
from pathlib import Path
from a19_repack import ARCHIVES, check, crosses, pin, table
from a19_repack_rows import Bank
from a22_search import Bounded, BUDGET, partition
from a22_signed import product
from a23_overlay import read_polynomials
from a23_priority import load, save
from a23_signed import audit, volume
from a24_volume import margins

PREV = 'larch3-A23-B23.7YViPMG3'
PANEL = 96


def prior(data):
    src = data/PREV/'proof'
    pin(src/'leaves-15.tsv','08f5d44a8768f9e995afeb05add175470beb90a59f05681789d206e844989352')
    pin(src/'origins-15.tsv','28c9e48219082e8b0865ce03316c8689dd18431717a651810be436754a09f531')
    pin(src/'filters.tsv','3ce7397a1556f0d756f6321e1867c926ffbd6fd53d3f11d75901999d50fdf754')
    return load(src,15), read_polynomials(src/'filters.tsv')


def rank(pool):
    return sorted(pool, key=lambda x:(-pool[x][-1],x))


def prune(terms):
    return {pair:c for pair,c in terms.items() if audit(*pair)}


def clipped(v, filters, label):
    raw = {v[:2]: 1}
    return raw if label is None else prune(product(raw,filters[label]))


def order(queue, v, terms, mass, held=()):
    a,b = v[:2]
    targets = [x for x in queue.targets if x not in a and x not in b and x not in held
               and not any(crosses(x,t) for t in a)]
    weights = margins(terms, targets, mass)
    return sorted(targets, key=lambda x:(weights[x],x)), weights


def engine(data, fit):
    bank = Bank(data)
    if fit:
        from a19_repack_fit import Fit
        return bank, Fit(bank, 'trees')
    return bank, None


def finish(q):
    if q.fit:
        q.out.close()
    else:
        check(next(q.log,None) is None,'unexpected proof trial')


def divide(bank, v, active, tested, terms, before):
    result = []
    for pos,neg in partition(v, active, tested):
        total = audit(pos, neg)
        if not total:
            continue
        value = volume(product({(pos,neg):1},terms))
        check(0 <= value <= total, "invalid signed restriction")
        if value:
            cells = bank.proof.panel.profile(pos,neg).max_cells
            result.append(((pos,neg,total,cells),value))
    check(sum(m for _,m in result) <= before, "larger cover")
    return result


def first(root,data,fit):
    pool, filters = prior(data)
    bank, solver = engine(data,fit)
    q = Bounded(bank,root,solver,'initial')
    rows, children, schedule = [], {}, []
    for i,k in enumerate(rank(pool)[:PANEL],1):
        v,_,_,label,before = pool[k]
        terms = clipped(v, filters, label)
        seq, _ = order(q,v,terms,before)
        tests,strict,pivots,active,tested = q.search(k,v,seq)[BUDGET]
        parts = divide(bank,v,active,tested,terms,before)
        for j,(sub,m) in enumerate(parts):
            children[*k[:2],f'{k[2]}~{j}'] = sub,k,None,label if m<sub[2] else None,m
        rows.append((*k,len(seq),len(terms),tests,strict,pivots,len(parts),before,sum(m for _,m in parts)))
        schedule.append((*k,','.join(format(x,'x') for x in seq) or '-',
                         ','.join(format(x,'x') for x in active or []) or '-'))
        if i%12==0:
            print('initial',i,q.calls,len(children),flush=True)
    finish(q)
    if not fit:
        table(root/'initial-order.tsv','box piece path order active',schedule)
        table(root/'initial.tsv','box piece path candidates terms tests strict pivots children before after',rows)
        save(root,'initial',children)


if __name__ == '__main__':
    p = ArgumentParser(description=__doc__)
    p.add_argument('root',type=Path)
    p.add_argument('--data',type=Path,default=ARCHIVES)
    p.add_argument('--fit',action='store_true')
    args=p.parse_args()
    first(args.root,args.data,args.fit)
