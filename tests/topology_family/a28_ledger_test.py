"""Independent parent grouping, last caps and mutations on the d10 continuation ledger."""
from collections import Counter,defaultdict
from pathlib import Path
import sys
from a25_records import rows
from optimal import check


def key(r):
    return int(r['box']),int(r['piece']),r['path']


def read(run,data):
    prior = data/'larch3-A27-B27.vrbzyRru'/'proof'
    origin = defaultdict(dict)
    for r in rows(prior,'origins-20'):
        k = *key(r)[:2],r['origin']
        origin[k][r['path']] = int(r['effective'])
    cuts = run/'cuts'
    limits = {key(r):int(r['effective']) for r in rows(prior,'limits') if int(r['effective'])}
    rank = {}
    for r in rows(run/'proof','d10-price-limits'):
        k = key(r)
        check(limits[k]==int(r['incoming']),'foreign baseline')
        rank[k] = r['rank']
        limits[k] = min(limits[k],int(r['cover']),int(r['joint']))
    check(len(set(rank.values()))==len(rank)==len(limits)==2092,'wrong ranks')
    # Read the trial summaries here. The principal accountant reads the raw price trees.
    for path in ('d10-cuts-trials','first/d10-cuts-first','later/d10-cuts-later',
                 'display/d10-cuts-display','bridge/d10-cuts-bridge'):
        for r in rows(cuts,path):
            k = key(r)
            check(rank[k]==r['rank'],'misplaced branch')
            if int(r['strict']):
                limits[k] = 0
    for path in ('round','sparse'):
        for r in rows(cuts,path):
            k = key(r)
            check(rank[k]==r['rank'],'misplaced reading')
            if r['tail']!='-':
                check(r['status']=='ok','uncertified price')
                limits[k] = min(limits[k],int(r['tail']))
    return origin,limits,rank


def run(root,data):
    origin,limits,rank = read(root,data)
    ordered = sorted((k for k in limits if limits[k]),key=lambda k:(-limits[k],k))
    positions = {k:str(i) for i,k in enumerate(ordered,1)}
    cs = root/'cuts'
    parents = rows(cs,'limits')
    signed = rows(cs,'domains')
    boxes = rows(cs,'d10-cuts-boxes')

    def validate():
        claims,expected,totals = {},{},Counter()
        for r in parents:
            k = key(r)
            check(k in limits and rank[k]==r['rank'] and k not in claims,'wrong parent')
            claims[k] = int(r['effective'])
            if claims[k]:
                expected[k] = origin[k]
        check(claims==limits,'wrong final cap')
        grouped = defaultdict(dict)
        for r in signed:
            k = *key(r)[:2],r['parent']
            check(k in expected and rank[k]==r['rank'] and r['position']==positions[k],'wrong owner')
            check(r['path'] not in grouped[k],'duplicate domain')
            grouped[k][r['path']] = int(r['arithmetic'])
        check(grouped==expected,'signed ledger changed')
        for k,sub in grouped.items():
            totals[k[0]] += min(claims[k],sum(sub.values()))
        check(totals=={int(r['box']):int(r['effective']) for r in boxes},'wrong aggregate')
    validate()

    def reject(item,field,value,reason):
        old = item[field]
        item[field] = value
        try:
            validate()
        except AssertionError as error:
            check(str(error)==reason,'unexpected rejection')
        else:
            raise AssertionError('accepted damaged '+field)
        finally:
            item[field] = old

    active = next(r for r in parents if int(r['effective']))
    reject(active,'effective','0','wrong final cap')
    reject(parents[0],'rank','0','wrong parent')
    reject(signed[0],'parent','-','wrong owner')
    reject(signed[0],'position','0','wrong owner')
    reject(signed[0],'arithmetic',str(int(signed[0]['arithmetic'])+1),'signed ledger changed')
    multi = next(k for k in ordered if len(origin[k])>1)
    left,right,*_ = [r for r in signed if r['rank']==rank[multi]]
    reject(right,'path',left['path'],'duplicate domain')
    # Detect charging a single parent cap separately to each descendant.
    def excess(k):
        return sum(min(v,limits[k]) for v in origin[k].values())-limits[k]
    k = max(ordered,key=excess)
    check(excess(k)>0,'vacuous sibling control')
    b = next(r for r in boxes if int(r['box'])==k[0])
    reject(b,'effective',str(int(b['effective'])+excess(k)),'wrong aggregate')
    print('Independent parent totals agree, seven damaged ledgers rejected')


if __name__=='__main__':
    run(*(Path(x) for x in sys.argv[1:]))
