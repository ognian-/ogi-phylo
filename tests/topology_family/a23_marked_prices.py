"""Price compressed pair thresholds and mandatory-junction Hamming packs."""
from argparse import ArgumentParser
from collections import defaultdict
from functools import cache
from hashlib import file_digest
from itertools import accumulate
from pathlib import Path
from a21_marked import ROOT, check, pinned, read, table
from a21_marked_prices import prefix
from a22_marked_prices import mixed, nums
from a23_marked_input import TARGET, PAIR, EXTRA, TRANSFER
from a23_marked_charts import prepared


def labels(s):
    return tuple(map(int,s.split(','))) if s!='-' else ()


def key(r):
    return int(r['box']),int(r['class'])


@cache
def geometry(cell,sides):
    """Expand to the cube. Components with disjoint outside neighborhoods."""
    words = {sum(((s>>j)&1)<<i for i,s in enumerate(sides))
             for j in range(cell.bit_length()) if cell>>j&1}
    remaining = set(words)
    pieces = []
    while remaining:
        start = min(remaining)
        tasks = [start]
        remaining.remove(start)
        nbr = set()
        for v in tasks:
            for j in range(len(sides)):
                u = v^(1<<j)
                if u in remaining:
                    tasks.append(u)
                    remaining.remove(u)
                elif u not in words:
                    nbr.add(u)
        pieces.append((start,nbr))
    selected = []
    if len(pieces)>1:
        while pieces:
            u,nb = min(pieces,key=lambda p:(sum(bool(p[1]&y) for v,y in pieces),p[0]))
            check(nb,'component lacks boundary')
            selected.append(u)
            pieces = [(v,y) for v,y in pieces if not nb&y]
    return len(words),tuple(selected)


def charge(tags,cells,columns,groups):
    paid = set()
    seen = set()
    rows = []
    gain = 0
    for cell,*ids in groups:
        check(cell in cells and len(ids)>=2,'wrong cell')
        for s in ids:
            check((cell,s) not in paid and 0<columns[s]&cell<cell,'overlap or constant')
            paid.add((cell,s))
            seen.add(s)
        n,components = geometry(cell,tuple(columns[s] for s in ids))
        rank = n-1+len(components)
        rows.append((*tags,cell,','.join(map(str,ids)),n,','.join(map(str,components)) or '-',rank))
        gain += rank
    # Include any site with more than two unavoidable changes,
    # even if it was never part of a group.
    for s,mask in columns.items():
        var = [cell for cell in cells if 0<mask&cell<cell]
        if len(var)>2:
            seen.add(s)
        if s in seen:
            gain += sum((cell,s) not in paid for cell in var)-2
    return gain,frozenset(seen),rows


def plans(col,original,extra):
    full = (1<<int(col['labels']))-1
    cells = tuple(t for t in labels(col['cells']) if t)
    check(sum(cells)==full and sum(m.bit_count() for m in cells)==full.bit_count(),'bad partition')
    columns = dict(tuple(map(int,t.split('/'))) for t in col['sites'].split(','))
    yield 0,'none',0,frozenset(),()
    for name in ('all','reserve'):
        groups = [tuple([full,*map(int,t.split('/'))]) for t in original[name].split(',') if t!='-']
        yield 0,name,*charge((*key(col),name),(full,),columns,groups)
    for r in extra:
        g = int(r['global'])
        name = f"{g}.{r['reserve']}.{r['variant']}"
        groups = [tuple(map(int,t.split('/'))) for t in r['groups'].split(',') if t!='-']
        yield 2-g,name,*charge((*key(col),name),(full,) if g else cells,columns,groups)


def direct(box,chart,used,k):
    mass,single,blocks,_ = chart
    sites = set(single)-used
    bound = [0]*3
    for w in range(max(0,k),len(mass)):
        if not mass[w]: continue
        d = w-k
        first = prefix(mass[w],d,[v for s in sites for v in single[s][w]])[0]
        low,high = first,first
        pair = set(PAIR.get(box,()))
        if pair and pair<=sites:
            prices = [v for i in sites-pair for v in single[i][w]]
            low = min(first,prefix(mass[w],d,prices+list(blocks[3][w]))[0])
            high = low
            if box not in (34,35):
                high = min(high,prefix(mass[w],d,prices+list(blocks[5][w]))[0])
        if box in (34,35):
            support = {1035,1482,2166,1665}
            a,b = len(sites&(support-{1665})),int(1665 in sites)
            prices = [v for i in sites-support for v in single[i][w]]
            for t in range(3*(a+b)):
                prices.append(sum(v for (x,y),v in blocks[5][w].items() if a*x+b*y<=t))
            high = min(high,prefix(mass[w],d,prices)[0])
        for j,v in enumerate([first,low,high]): bound[j]+=v
    return bound


def price(col,old,extra,chart,detail,meta,bound,prior,groups,winners):
    b,c = key(col)
    hist = nums(detail,'histogram')
    suffix = [*reversed(list(accumulate(reversed(hist)))),0]
    events = [tuple(map(int,t.split('/'))) for t in detail['mixed_events'].split(',') if t.count('/')==4]
    k0 = int(meta['base'])+int(meta['questions'])-853
    dists = nums(detail,'excess')
    weight = int(bound['ways'])
    options = []
    rowmap = {}
    seen = set()
    for index,name,gain,used,rows in plans(col,old,extra):
        if (gain,used) in seen: continue
        seen.add((gain,used))
        charges = sorted(z[4] for z in events if z[0] not in used)
        options.append((index,name,gain,used,charges))
        rowmap[name] = rows
    totals = [0]*8
    names = set()
    for d,copies in enumerate(dists):
        k = k0+d
        best = [(suffix[0],'none',0,frozenset(),'-')]*len(totals)
        for index,name,gain,used,charges in options:
            q = mixed(hist,suffix,k+gain,charges)
            joint = direct(b,chart,used,k+gain) if chart else [q]*3
            # Add proposals before activating pair pricing, keeping all
            # compared arms on the same candidate menu. The extension
            # boxes get their new charts after the leading six boxes.
            for j in range(index,len(totals)):
                active = chart and (b in TARGET or (b in EXTRA and j>=5) or j==7)
                if index==0 and not active: continue
                arm = (0,0,0,1,2,2,2,2)[j] if b in TARGET else int(b in EXTRA and j>=6)*2
                z = joint[arm] if active else q
                if min(q,z)<best[j][0]:
                    mode = 'M2' if q<=z else ('marginal','three','deeper')[arm]
                    best[j] = min(q,z),name,gain,used,mode
        for j,(v,name,gain,used,mode) in enumerate(best):
            totals[j] += v*copies
            if mode!='-':
                winners.append((b,c,d,j,name,k,gain,','.join(map(str,sorted(used))) or '-',mode,v,
                                copies,weight))
                names.add(name)
    for name in sorted(names):
        groups.extend(rowmap[name])
    result = [prior]
    for v in totals:
        result.append(min(result[-1],weight*v))
    return result


def acquire(root,output,archive,expand=True):
    base = pinned(archive)
    prior = archive/'larch3-A22-B22.UlN4aieW/d6'
    for line in (ROOT/'publication/A22-B22/d6-marked.sha256').read_text().splitlines():
        digest,name = line.split()
        with (prior/name).open('rb') as f:
            check(file_digest(f,'sha256').hexdigest()==digest,'changed A22 receipt')
    details = read(base,'exact-marks.tsv')
    prepared_charts = prepared(root,{key(r):r for r in details})
    reference = {key(r):(int(r['source_box']),int(r['source_class']))
                 for r in read(root/'source','menus.tsv')}
    extra = defaultdict(list)
    for r in read(root/'packing','proposals.tsv'):
        extra[key(r)].append(r)
    check(len(extra)==552 and len(reference)==24 and len(prepared_charts)==12,'missing plans')
    if expand:
        extension = {key(r):(int(r['source_box']),int(r['source_class']))
                     for r in read(root/'next/source','menus.tsv')}
        more = prepared(root/'next',{key(r):r for r in details})
        check(len(extension)==48 and len(more)==24 and not set(extension)&set(reference),
              'bad follow up menus')
        reference.update(extension)
        prepared_charts.update(more)
        transfer = {key(r):(int(r['source_box']),int(r['source_class']))
                    for r in read(root/'transfer/source','menus.tsv')}
        single = prepared(root/'transfer',{key(r):r for r in details})
        check(len(transfer)==38 and len(single)==19 and not set(transfer)&set(reference),
              'bad transfer menus')
        reference.update(transfer)
        prepared_charts.update(single)
    summaries,target,extended,final_wave,groups,winners = [],[],[],[],[],[]
    for col,old,previous,meta,detail,bound,checkcol in zip(
            read(root/'packing','cells.tsv'),read(prior/'packing','proposals.tsv'),
            read(prior/'tables','d6-rows.tsv'),read(base,'distinguish.tsv'),details,
            read(base,'exact-bounds.tsv'),read(prior/'packing','columns.tsv'),strict=True):
        b,c = key(col)
        check(all(key(r)==(b,c) for r in (old,previous,meta,detail,bound)) and
              all(col[t]==v for t,v in checkcol.items()) and extra[b,c],'changed inputs')
        chart = prepared_charts[reference[b,c]] if (b,c) in reference else None
        values = price(col,old,extra[b,c],chart,detail,meta,bound,int(previous['joint']),groups,winners)
        summaries.append((b,c,*values))
        if b in TARGET: target.append(summaries[-1])
        if b in EXTRA: extended.append(summaries[-1])
        if b in TRANSFER: final_wave.append(summaries[-1])
    output.mkdir(parents=True,exist_ok=True)
    names = 'a22 controls global junction pair3 deeper extra_control extra_pair transfer'
    final = [(k,*(sum(v) for v in list(zip(*rows))[2:])) for k,rows in (('all',summaries),('target',target),('extension',extended),('transfer',final_wave))]
    check(final[0][1]==int(read(prior/'tables','d6-final.tsv')[0]['joint']),'wrong A22 baseline')
    table(output/'d6-rows.tsv','box class '+names,summaries)
    table(output/'d6-target.tsv','box class '+names,target)
    table(output/'d6-final.tsv','scope '+names,final)
    receipts = defaultdict(list)
    for b,c,d,j,*data in winners:
        receipts[b,c,d,*data].append(j)
    prices = [(b,c,d,','.join(map(str,stages)),*data)
              for (b,c,d,*data),stages in receipts.items()]
    table(output/'d6-prices.tsv','box class excess stages plan k gain sites mode price copies ways',prices)
    table(output/'d6-groups.tsv','box class plan cell sites rank isolated minimum',groups)
    work = []
    for arm in ('clip','full','clip34','full34','clip5','full5','wt34'):
        for r in read(root/arm,'work.tsv'):
            work.append((arm,*r.values()))
    if expand:
        for arm in ('clip5','full5'):
            for r in read(root/'next'/arm,'work.tsv'):
                work.append(('next-'+arm,*r.values()))
    if expand:
        for folder,arm in ((root,'swap'),(root/'next','next-swap')):
            for r in read(folder/'swap','work.tsv'):
                work.append((arm,*r.values()))
    table(output/'d6-work.tsv','arm '+' '.join(read(root/'clip','work.tsv')[0]),work)
    print('matched moments',sum(v[-1] for v in prepared_charts.values()))
    print('groups',len(groups),'prices',len(winners))
    print([[k,*[f'{v:.9e}' for v in vals]] for k,*vals in final])


if __name__ == '__main__':
    p = ArgumentParser(description=__doc__)
    p.add_argument('source',type=Path)
    p.add_argument('output',type=Path)
    p.add_argument('--data',type=Path,default=ROOT.parent/'ogi-phylo-results')
    p.add_argument('--initial',action='store_true')
    a = p.parse_args()
    acquire(a.source,a.output,a.data,not a.initial)
