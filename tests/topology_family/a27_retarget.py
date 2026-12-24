"""Pay for extra projected constraints and exact tails where the first price left mass."""
from argparse import ArgumentParser
from pathlib import Path
from a19_repack import check,table,records
from a19_repack_rows import terms,parse_terms
from a27_entropy import Price,price_at
from a27_modes_base import current
from a27_moment import SCALES,TRIAL,FIELD,ARMS
from a27_tail import limit,TooLarge

COUNT = 64
OUTPUT = 'position rank box piece path extra pivots incoming exponential original_tail licensed_moment licensed_tail best'
PAY = 'position rank box piece path bank scale level max_degree tail'


def intervals(p,cert,tag,address,levels):
    results = []
    for z in (8,16):
        try:
            t,d,n = limit(p.f,cert,z)
            levels.append((*address,tag,z,t,d,n))
            results.append(n)
        except TooLarge:
            levels.append((*address,tag,z,'-','-','-'))
    return min(results,default=None)


def run(root,data,fit):
    out = root/'residual'
    if fit:
        out.mkdir()
    # Read an exact recipient's signed history. Only the local menu is
    # enlarged. The initial weights and schedules remain frozen.
    from tempfile import TemporaryDirectory
    with TemporaryDirectory() as tmp:
        s = current(Path(tmp),data)
        if fit:
            for name in ('history.tsv','cohort.tsv'):
                (out/name).write_bytes((Path(tmp)/name).read_bytes())
        else:
            for name in ('history.tsv','cohort.tsv'):
                check((out/name).read_bytes()==(Path(tmp)/name).read_bytes(),'changed history')
    events = list(records(root/'events.tsv',(FIELD+' '+ARMS).split()))
    trials = list(records(root/'trial.tsv',TRIAL.split()))
    check(len(s.keys)==len(events)==len(trials),'incomplete initial sweep')
    columns = {i:j for j,i in enumerate(s.b.copies)}
    pilots = iter(()) if fit else iter(records(out/'trial.tsv',TRIAL.split()))
    def upper(r):
        return min(int(r['incoming']),int(r['upper']))
    selected = sorted(events,key=lambda r:-upper(r))[:COUNT]
    acquired,rows,levels = [],[],[]
    for z,r in enumerate(selected,1):
        n = int(r['rank'])
        k = s.keys[n-1]
        address = (z,n,*k)
        s.setup(n)
        p = Price(s.b,s.panel[k][0][:2])
        first = p.prove(parse_terms(trials[n-1]['weights']))
        original = intervals(p,first,'original',address,levels)
        for j in sorted(s.active):
            s.license(len(s.b.rows)+j)
            body,rhs = s.cuts[j]
            p.rows.append((tuple((columns[i],a) for i,a in body),rhs))
        if fit:
            prices,pivots = p.propose()
        else:
            t = next(pilots)
            check(tuple(t[f] for f in TRIAL.split()[:4])==tuple(map(str,(n,*k))),'wrong licence')
            prices,pivots = parse_terms(t['weights']),int(t['pivots'])
        acquired.append((n,*k,pivots,terms(prices)))
        cert = p.prove(prices)
        exponential = min(price_at(p.f,cert,scale)[-1] for scale in SCALES)
        extra = intervals(p,cert,'licensed',address,levels)
        best = min(v for v in (upper(r),original,exponential,extra) if v is not None)
        rows.append((*address,len(s.active),pivots,r['incoming'],r['upper'],
                     original if original is not None else '-',exponential,extra if extra is not None else '-',best))
        if z%8==0 or z<=4:
            print(z,'rank',n,'improvement',upper(r)/max(1,best),flush=True)
    check(next(pilots,None) is None,'unapplied licence')
    for path,fields,values in ((out/'trial.tsv',TRIAL,acquired),(root/'d10-targets.tsv',OUTPUT,rows),
                               (root/'d10-tails.tsv',PAY,levels)):
        if fit:
            table(path,fields,values)
        else:
            check([dict(zip(fields.split(),map(str,r),strict=True)) for r in values]==
                  list(records(path,fields.split())),'tail replay failed')
    print('replayed' if not fit else 'acquired',len(acquired),'targets',
          sum(upper(r) for r in selected)/max(1,sum(r[-1] for r in rows)))


if __name__=='__main__':
    p = ArgumentParser(description=__doc__)
    p.add_argument('root',type=Path)
    p.add_argument('data',type=Path)
    p.add_argument('--fit',action='store_true')
    a = p.parse_args()
    run(a.root,a.data,a.fit)
