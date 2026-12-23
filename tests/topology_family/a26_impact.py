"""Measure standalone and additional reductions on exactly the same named parents."""
from argparse import ArgumentParser
from collections import Counter
from pathlib import Path
from a19_repack import check, records, table
from a20_allpairs import key
from a26_assemble import PANEL


def run(root):
    parents = {key(r):r for r in records(root/'portfolio.tsv',PANEL.split())}
    original = {k:int(r['before']) for k,r in parents.items()}
    ranked = sorted(original,key=lambda k:(-original[k],k))
    panel = ranked[:96]
    cuts = {}
    for step in ('base','lift','chain','reserve'):
        group = [key(r) for r in records(root.parent/'modes'/(step+'-excluded.tsv'))]
        check(not set(group)&cuts.keys() and set(group)<=set(panel),'unmatched proof scope')
        cuts.update(dict.fromkeys(group,step))
    curves = {}
    for name in ['breadth','price','focus','held']:
        curves[name] = {key(r):int(r['after']) for r in records(root/f'trace-{name}.tsv')
                        if int(r.get('round',r.get('depth')))==1}
    check(curves['price'].keys()==set(panel)==curves['focus'].keys()|curves['held'].keys()
          and set(panel)<=curves['breadth'].keys(),'wrong paired panel')
    arms = {'trim':curves['breadth'],'price':curves['price'],'cheap':curves['focus']|curves['held']}
    for field in ('outer','focus','main','joint'):
        arms[field] = {k:int(parents[k][field]) for k in panel}
    rows = []
    for label,group in [('all',panel),('closed',list(cuts)),('other',[k for k in panel if k not in cuts])]:
        for name,counts in arms.items():
            ref = arms['trim']
            rows.append((label,name,len(group),sum(counts[k]<ref[k] for k in group),
                         sum(counts[k]==ref[k] for k in group),sum(counts[k]>ref[k] for k in group),
                         sum(not counts[k] for k in group),sum(original[k] for k in group),
                         sum(counts[k] for k in group)))
    table(root/'d10-paired.tsv','panel method roots better equal worse empty before after',rows)
    table(root/'d10-attribution.tsv','stage roots before after_trim after_price after_joint',
          ((stage,len(group),*(sum(costs[k] for k in group) for costs in
                              (original,arms['trim'],arms['price'],arms['joint'])))
           for stage in ('base','lift','chain','reserve','all')
           for group in [[k for k,v in cuts.items() if stage in (v,'all')]]))

    bills = {}
    for r in records(root/'trace-outer.tsv'):
        if r['small']=='1':
            b = bills.setdefault(key(r)[0],Counter())
            b.update({x:int(r[x]) for x in ('screens','prices','strict','pivots','before','after')})
            b['roots'] += 1
            b['open'] += bool(int(r['after']))
    for r in records(root/'trials-outer.tsv'):
        if r['question']=='whole':
            b = bills[key(r)[0]]
            b['whole'] += 1
            b['immediate'] += int(r['strict'])
    for b,v in bills.items():
        check(v['roots']==v['whole']==sum(k[0]==b for k in parents),'incomplete small box')
    fields = 'roots whole immediate screens prices strict pivots open before after'
    table(root/'d10-small.tsv','box '+fields,((b,*(bill[f] for f in fields.split()))
                                             for b,bill in sorted(bills.items())))


if __name__=='__main__':
    p = ArgumentParser(description=__doc__)
    p.add_argument('root',type=Path)
    run(p.parse_args().root)
