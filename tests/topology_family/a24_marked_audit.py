"""Reprice chosen A24 d6 certificates without proposal or search loops."""
from argparse import ArgumentParser
from collections import Counter,defaultdict
from functools import cache
from pathlib import Path
from a21_marked import ROOT,check,read
from a23_marked_prices import labels,key,plans
from a23_marked_check import hamming
from a24_marked_prices import junctions,references,load_axes
from a24_marked_panel import sources
from a24_marked_input import EXTEND,TARGET


def upper(cap,d,terms):
    ordered = sorted(terms)
    return min([cap]+[sum(ordered[:h])//(h-d) for h in range(d+1,len(ordered)+1)])


def verify(root,data):
    base,old = sources(data)
    tables = root/'tables'
    previous = {key(r):int(r['transfer']) for r in read(old/'tables','d6-rows.tsv')}
    details = {key(r):r for r in read(base,'exact-marks.tsv')}
    meta = {key(r):int(r['base'])+int(r['questions'])-853 for r in read(base,'distinguish.tsv')}
    ways = {key(r):int(r['ways']) for r in read(base,'exact-bounds.tsv')}
    cols = {key(r):r for r in read(old/'packing','cells.tsv')}
    original = {key(r):r for r in read(data/'larch3-A22-B22.UlN4aieW/d6/packing','proposals.tsv')}
    offers = {}
    for r in read(old/'packing','proposals.tsv'):
        offers[key(r),'.'.join((r['global'],r['reserve'],r['variant']))] = r
    refs = references(root/'panel','panel.tsv')
    vertices,extra,local = junctions(root/'exact')
    axes = load_axes(root)
    source = {}
    for where in (root,root/'transfer',old,old/'next',old/'transfer'):
        for r,(b,c) in references(where/'source').items():
            source[r] = (where,b,c)
    @cache
    def single(info):
        where,b,c = info
        values = { (int(t['site']),int(t['score'])):labels(t['histogram']) for t in
                   read(where/'control',f'rows-{b}-{c}-1.tsv')}
        return values,{s for s,d in values if s}
    @cache
    def joint(ref):
        # Explicit indexed multiply in the opposite order.
        hist = {0:1}
        for j in reversed(vertices[ref].values()):
            out = Counter()
            for a,x in hist.items():
                for b,y in enumerate(local[j]):
                    out[a+b] += x*y
            hist = out
        return hist
    @cache
    def certificate(r,name):
        menu = [offers[r,name]] if (r,name) in offers else []
        found, = [(g,used,rows) for idx,n,g,used,rows in plans(cols[r],original[r],menu) if n==name]
        g,used,rows = found
        test = {'plan':name,'sites':','.join(map(str,used)) or '-','gain':g}
        groups = [dict(zip('box class plan cell sites rank isolated minimum'.split(),q)) for q in rows]
        hamming(groups,test,cols[r])
        return g,used

    checked = {}
    for item in read(tables,'d6-receipts.tsv'):
        r = key(item)
        ref = refs[r]
        stage,d = int(item['stage']),int(item['excess'])
        g,used = certificate(r,item['plan'])
        check(g==int(item['gain']) and used==set(labels(item['sites'])),'changed supports')
        k = meta[r]+d
        check(k==int(item['k']),'wrong deficit')
        raw = k+g
        need = raw+sum(v for i,v in extra[ref].items() if i not in used)
        hist = joint(ref)
        s = int(item['slack'])
        value = 0
        if stage in (0,3):
            values,sites = single(source[r])
            if stage==3:
                value = sum(m for w,m in hist.items() if w>need+s)
            for w,m in enumerate(values[0,0]):
                if w<raw or not m: continue
                tests = []
                later = []
                for i in sites-used:
                    z = 0
                    for t in range(5):
                        z += values[i,t][w]
                        if t>=2:tests.append(z)
                        if t>=2+extra[ref].get(i,0):later.append(z)
                fee = upper(m,w-raw,tests)
                value += min(fee,upper(m,s,later)) if stage==3 else fee
        elif stage in (1,2):
            check(stage==2 or not used,'wrong control')
            value = sum(m for w,m in hist.items() if w>=need)
        else:
            i,table = axes[ref]
            check(stage in (4,5) and i not in used and i not in extra[ref] and
                  s==(2 if stage==4 else max(table)),'invalid physical price')
            for w,m in hist.items():
                if w<need:continue
                if w-need+2<=s:
                    m = table[w-need+2][w]
                    check(0<=m<=hist[w],'bad joint mass')
                value += m
        check(int(item['price'])==value and (r,stage,d) not in checked,'wrong price')
        checked[r,stage,d] = value
    rows = read(tables,'d6-ledgers.tsv')
    check(len(rows)==552 and set(map(key,rows))==set(previous),'wrong domain')
    for row in rows:
        r = key(row)
        total = sum(labels(details[r]['histogram']))
        prices = [ways[r]*sum(n*checked.get((r,j,d),total) for d,n in enumerate(labels(details[r]['excess'])))
                  for j in range(6)]
        old = previous[r]
        shift = r[0] in EXTEND
        controls = [old,old if shift else prices[0],prices[1],prices[2],old if shift else prices[3],
                    min(prices[0],prices[3]),prices[4],prices[5]]
        check([min(controls[:j+1]) for j in range(8)]==list(map(int,list(row.values())[2:])),'wrong class')
    for t,which in zip(read(tables,'d6-final.tsv'),((),TARGET,EXTEND),strict=True):
        for label in list(t)[1:]:
            check(int(t[label])==sum(int(r[label]) for r in rows if not which or key(r)[0] in which),'wrong sum')
    print('supports',certificate.cache_info().currsize,'prices',len(checked),'classes',len(rows))


if __name__ == '__main__':
    p = ArgumentParser(description=__doc__)
    p.add_argument('source',type=Path)
    p.add_argument('--data',type=Path,default=ROOT.parent/'ogi-phylo-results')
    a = p.parse_args()
    verify(a.source,a.data)
