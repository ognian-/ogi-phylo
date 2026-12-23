"""Combine distinct credits with disjoint charges and original mark charts."""
from argparse import ArgumentParser
from collections import defaultdict, Counter
from pathlib import Path
from a21_marked import ROOT,check,read,table
from a21_marked_prices import prefix
from a22_marked_prices import nums
from a23_marked_charts import controls
from a23_marked_input import menus
from a23_marked_prices import plans,key,labels
from a24_marked_panel import sources
from a24_marked_engine import bundle
from a24_marked_union import convolve
from a24_marked_input import TARGET,EXTEND


def tail(row,k):
    return sum(row[max(0,k):])


def references(folder,name='menus.tsv'):
    return {key(r):(int(r['source_box']),int(r['source_class'])) for r in read(folder,name)}


def collect(root,old,details):
    summaries = {}
    count = 0
    for where in (root,old,old/'next',old/'transfer',root/'transfer'):
        bank = {}
        for b,c,parts,edges,bans,queries in menus(where/'source'):
            score,n = controls(where,b,c,details[b,c],queries)
            count += n
            hist = nums(details[b,c],'histogram')
            mass = tuple(score[0][0,w] for w in range(len(hist)))
            rates = {i:tuple(tuple(sum(score[i][d,w] for d in range(t+1)) for t in (2,3,4))
                             for w in range(len(hist))) for i in queries}
            bank[b,c] = mass,rates
        for row,ref in references(where/'source').items():
            check(row not in summaries,'overlapping controls')
            summaries[row] = bank[ref]
    print('scalar classes',len(summaries),'moments',count,flush=True)
    return summaries


def junctions(folder):
    columns = defaultdict(dict)
    extra = defaultdict(dict)
    for r in read(folder,'junctions.tsv'):
        columns[key(r)][int(r['mask'])] = int(r['id'])
    for r in read(folder,'grants.tsv'):
        extra[key(r)][int(r['site'])] = int(r['gain'])
    hist = {}
    for r in read(folder,'programs.tsv'):
        j = int(r['id'])
        if (folder/f'hist-{j}.tsv').is_file():
            row,=read(folder,f'hist-{j}.tsv')
            hist[j] = labels(row['histogram'])
    return columns,extra,hist


def choose(hist,credits,gain,options,k,chart,axis):
    # Candidate ledger. Maintain separate prices for pure marginals,
    # physical grant tail, and both ledgers on the same survivors.
    result = [(sum(hist),'-',0,(),-1)]*6
    def accept(j,mass,name,g,used,slack):
        if mass<result[j][0]:
            result[j] = mass,name,g,used,slack
    for name,g,used in options:
        raw = k+g
        unspent = sum(z for i,z in gain.items() if i not in used)
        shifted = raw+unspent
        if credits is not None:
            v = tail(credits,shifted)
            if not used:accept(1,v,name,g,used,-1)
            accept(2,v,name,g,used,-1)
            if axis and axis[0] not in used:
                i,income = axis
                check(i not in gain,'repeated liability')
                for j,end in ((4,2),(5,max(income))):
                    z = sum(income[u+2][w] if u+2<=end else mass
                            for w,mass in enumerate(credits) if (u:=w-shifted)>=0)
                    accept(j,z,name,g,used,end)
        if not chart: continue
        mass,rates = chart
        keep = set(rates)-used
        base = []
        prices = []
        for w in range(max(0,raw),len(mass)):
            if not mass[w]: continue
            bounds = [v for i in keep for v in rates[i][w]]
            single = prefix(mass[w],w-raw,bounds)[0]
            base.append(single)
            remaining = sorted(v for i in keep for v in rates[i][w][gain.get(i,0):])
            prices.append((single,remaining))
        accept(0,sum(base),name,g,used,-1)
        if credits is None:continue
        for s in range(min(9,max(0,len(credits)-shifted))):
            bound = tail(credits,shifted+s+1)
            if bound>=result[3][0]:continue
            for single,row in prices:
                bound += prefix(single,s,row)[0]
            accept(3,bound,name,g,used,s)
    return result


def load_axes(root):
    axes = {}
    for folder in (root/'probe',root/'follow'):
        for r in read(folder,'axes.tsv'):
            axes[key(r)] = int(r['site']),{2:labels(r['histogram'])}
        for r in read(folder,'deeper.tsv'):
            i,counts = axes[key(r)]
            check(i==int(r['site']),'wrong axis')
            d = int(r['score'])
            q = labels(r['histogram'])
            check(counts.setdefault(d,q)==q,'axis changed')
    check(len(axes)==24,'missing axes')
    return axes


def acquire(root,out,archive):
    base,old = sources(archive)
    prior = {key(r):int(r['transfer']) for r in read(old/'tables','d6-rows.tsv')}
    details = {key(r):r for r in read(base,'exact-marks.tsv')}
    meta = {key(r):r for r in read(base,'distinguish.tsv')}
    bound = {key(r):int(r['ways']) for r in read(base,'exact-bounds.tsv')}
    controls = collect(root,old,details)
    offers = defaultdict(list)
    for r in read(old/'packing','proposals.tsv'):
        offers[key(r)].append(r)
    first = {key(r):r for r in read(archive/'larch3-A22-B22.UlN4aieW/d6/packing','proposals.tsv')}
    refs = references(root/'panel','panel.tsv')
    vertices,extra,local = junctions(root/"exact")
    axes = load_axes(root)
    rows,proofs,requests = [],[],[]
    charts = {}
    for col in read(old/'packing','cells.tsv'):
        r = key(col)
        ref = refs[r]
        active = vertices[ref]
        sites = extra[ref]
        valid = all(j in local for j in active.values())
        check(valid,'missing physical branch')
        credits = None
        if valid:
            if ref not in charts:
                charts[ref] = convolve(local[j] for j in active.values())
            credits = charts[ref]
            if r in controls:
                check(sum(credits)==sum(controls[r][0]),('wrong local mass',r,ref))
        options = {}
        for _,name,g,used,_ in plans(col,first[r],offers[r]):
            keep = set(controls.get(r,(None,{}))[1])-used
            signature = (g,sum(sites.get(i,0) for i in used),frozenset(keep))
            if signature not in options:
                options[signature] = name,g,used
        hist = nums(details[r],'histogram')
        k0 = int(meta[r]['base'])+int(meta[r]['questions'])-853
        totals = [0]*6
        for d,copies in enumerate(nums(details[r],'excess')):
            k = k0+d
            values = choose(hist,credits,sites,options.values(),k,controls.get(r),axes.get(ref))
            for j,(count,name,g,used,slack) in enumerate(values):
                totals[j] += count*copies
                if name!='-':
                    proofs.append((*r,d,j,k,name,g,bundle(sorted(used)),slack,count))
        values = [prior[r]]
        for j in (0,1,2,3,(0,3),4,5):
            if isinstance(j,tuple):
                t = min(totals[0],totals[3])
            else:
                t = totals[j]
                if r[0] in EXTEND and j in (0,3):
                    t = totals[2] if j==3 else sum(hist)*sum(nums(details[r],'excess'))
            values.append(min(values[-1],t*bound[r]))
        rows.append((*r,*values))
    out.mkdir(parents=True,exist_ok=True)
    names = 'a23 scalar branches packed bridge transfer two deeper'
    table(out/'d6-ledgers.tsv','box class '+names,rows)
    final = [(label,*(sum(v) for v in list(zip(*(r for r in rows if not subset or r[0] in subset)))[2:]))
             for label,subset in [('all',()),('target',TARGET),('transfer',EXTEND)]]
    table(out/'d6-final.tsv','scope '+names,final)
    table(out/'d6-target.tsv','box class '+names,[r for r in rows if r[0] in TARGET])
    for filename in ('axes.tsv','deeper.tsv'):
        data = read(root/'probe',filename)+read(root/'follow',filename)
        table(out/('d6-'+filename),' '.join(data[0]),[tuple(r.values()) for r in data])
    table(out/'d6-receipts.tsv','box class excess stage k plan gain sites slack price',proofs)
    print('programs',len(local),'charts',len(charts),'receipts',len(proofs))
    print('cumulative',[f'{sum(v):.8e}' for v in list(zip(*rows))[2:]])
    q = Counter()
    for b,c,*vals in rows:q[b]+=vals[-1]
    print('next',[(b,f'{v:.2e}') for b,v in q.most_common(24)])


if __name__ == '__main__':
    p = ArgumentParser(description=__doc__)
    p.add_argument('source',type=Path)
    p.add_argument('out',type=Path)
    p.add_argument('--data',type=Path,default=ROOT.parent/'ogi-phylo-results')
    a = p.parse_args()
    acquire(a.source,a.out,a.data)
