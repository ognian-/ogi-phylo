"""Find a missing score/credit relation, then count that axis exactly."""
from argparse import ArgumentParser
from collections import Counter
from pathlib import Path
from a21_marked import ROOT,check,read,table
from a23_marked_input import menus
from a23_marked_prices import key,labels
from a24_marked_panel import load
from a24_marked_engine import bundle,raw,decode
from a24_marked_union import convolve
from a24_marked_prices import junctions,references

AXES=(205,126,204,172,179,23,65,209)


def extreme(hist,low,credit,gain,k,prefer):
    """Match two labelled populations under W >= C - gain."""
    check(len(hist)==len(low) and sum(hist)==sum(credit),'marginal mismatch')
    avail = [0,0]
    next_w = len(hist)-1
    selected = 0
    for c in reversed(range(len(credit))):
        while next_w>=max(0,c-gain):
            avail[1] += low[next_w]
            avail[0] += hist[next_w]-low[next_w]
            next_w -= 1
        demand = credit[c]
        for j in (prefer,1-prefer):
            q = min(demand,avail[j])
            if j and c>=k+gain:selected += q
            demand -= q
            avail[j] -= q
        check(not demand,'impossible ordered transport')
    check(avail==[0,0] and next_w==-1,'lost trees')
    return selected


def chart(engine,parts,query,programs,cap=2):
    # A single mandatory child at each step suffices on this panel.
    prior = None
    state = {(0,0,0):1}
    work=peak=0
    for v,slots in sorted(parts.items()):
        check([s for s in slots if s in parts]==([prior] if prior else []),'expected a chain')
        masks = sorted({m for m,t,w in state})
        queries = []
        for m in masks:
            tips = [m if x==prior else query[x.bit_length()-1] for x in slots]
            requests = [sum(1<<j for j,z in enumerate(tips) if z==u) for u in (1,2)]
            queries.append((*requests,query[-1] if v==max(parts) else 0))
        result = Counter()
        for m,(values,stats) in zip(masks,raw(engine,programs[v],queries,cap),strict=True):
            work += stats[2]
            peak = max(peak,stats[3])
            for (p,d,n),a in values.items():
                for (u,e,w),b in state.items():
                    if u==m and d+e<=cap:
                        result[p,d+e,w+n] += a*b
        state = result
        prior = v
    check(all(p==0 and 0<=d<=cap for p,d,n in state),'missing stem')
    return state,work,peak


def acquire(root,archive,out,engine,follow=False):
    base = archive/'larch3-A20-B20.Y4qyDlQF/d6/reroot'
    folder = root/'exact'
    old = archive/'larch3-A23-B23.7YViPMG3/d6/next'
    k0 = {key(r):int(r['base'])+int(r['questions'])-853 for r in read(base,'distinguish.tsv')}
    refs = references(root/'panel','panel.tsv')
    vertices,extra,local = junctions(folder)
    programs = {int(r['id']):(int(r['n']),decode(r['clades'])) for r in read(folder,'programs.tsv')}
    available = {(b,c):(where,queries) for where in ((old.parent,) if follow else (root,old))
                 for b,c,_,_,_,queries in menus(where/'source') if b in AXES}
    out.mkdir(parents=True,exist_ok=True)
    records = []
    for b,c in sorted(available,key=lambda r:(AXES.index(r[0]),r[1])):
        ref = refs[b,c]
        gain = sum(extra[ref].values())
        parts,_,_ = load(root/'panel',*ref)
        credit = convolve(local[j] for j in vertices[ref].values())
        where,queries = available[b,c]
        k = k0[b,c]
        control = read(where/'control',f'rows-{b}-{c}-1.tsv')
        low = Counter()
        for row in control:
            if int(row['score'])<=2:
                low.update({(int(row['site']),w):v for w,v in enumerate(labels(row['histogram']))})
        hist = labels(control[0]['histogram'])
        choices = []
        for i in sorted(set(queries)-set(extra[ref])):
            values = tuple(low[i,w] for w in range(len(hist)))
            a,big = [extreme(hist,values,credit,gain,k,p) for p in (0,1)]
            if a<big:
                choices.append((sum(values),i,a,big))
        if not choices:continue
        population,i,lo,hi = min(choices)
        result,work,peak = chart(engine,parts,queries[i],{v:programs[j] for v,j in vertices[ref].items()})
        incidence = tuple(sum(result[0,t,w] for t in range(3)) for w in range(len(credit)))
        actual = sum(incidence[max(0,k+gain):])
        check(sum(incidence)==population and lo<=actual<=hi and all(x<=y for x,y in zip(incidence,credit)),
              ('changed conditional response',b,c))
        row = (b,c,i,k,gain,population,lo,hi,actual,bundle(incidence),work,peak)
        records.append(row)
        print(b,c,i,'work',work,peak,'width',hi-lo,'actual',actual,flush=True)
        table(out/'axes.tsv','box class site k gain population minimum maximum actual histogram work peak',records)


def deepen(root,archive,out,engine,follow=False):
    folder = root/'exact'
    old = archive/'larch3-A23-B23.7YViPMG3/d6/next'
    refs = references(root/'panel','panel.tsv')
    vertices,extra,local = junctions(folder)
    programs = {int(r['id']):(int(r['n']),decode(r['clades'])) for r in read(folder,'programs.tsv')}
    available = {(b,c):(where,queries) for where in ((old.parent,) if follow else (root,old))
                 for b,c,_,_,_,queries in menus(where/'source') if b in AXES}
    records = []
    for r in read(out,'axes.tsv'):
        b,c = key(r)
        ref = refs[b,c]
        parts,_,_ = load(root/'panel',*ref)
        if len(parts)==1: continue
        i = int(r['site'])
        k = int(r['k'])+int(r['gain'])
        credit = convolve(local[j] for j in vertices[ref].values())
        if not sum(credit[max(0,k+1):max(0,k+3)]): continue
        where,queries = available[b,c]
        response,work,peak = chart(engine,parts,queries[i],{v:programs[j] for v,j in vertices[ref].items()},4)
        control = read(where/'control',f'rows-{b}-{c}-1.tsv')
        for d in (2,3,4):
            observed = tuple(sum(response[0,t,w] for t in range(d+1)) for w in range(len(credit)))
            reference = sum(sum(labels(row['histogram'])) for row in control
                            if int(row['site'])==i and int(row['score'])<=d)
            check(reference==sum(observed) and (d!=2 or observed==labels(r['histogram'])) and
                  all(x<=z for x,z in zip(observed,credit)),'changed deeper profile')
            records.append((b,c,i,d,bundle(observed),work,peak))
        print(b,c,i,'work',work,peak,flush=True)
        table(out/'deeper.tsv','box class site score histogram work peak',records)


if __name__ == '__main__':
    p = ArgumentParser(description=__doc__)
    p.add_argument('source',type=Path)
    p.add_argument('out',type=Path)
    p.add_argument('engine',type=Path)
    p.add_argument('--data',type=Path,default=ROOT.parent/'ogi-phylo-results')
    p.add_argument('--deepen',action='store_true')
    p.add_argument('--follow',action='store_true')
    a = p.parse_args()
    (deepen if a.deepen else acquire)(a.source,a.data,a.out,a.engine,a.follow)
