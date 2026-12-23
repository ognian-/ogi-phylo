"""Audit XLII tie recovery and price clade questions vs child responses."""
from collections import Counter,defaultdict
from fractions import Fraction
from functools import cache
from hashlib import sha256
from itertools import combinations
import json
from a25_marked_named import (PINS,inputs,interior,regional,regions,states)
from a26_marked import check,parser,table

PANEL='palette','reroot'
HASHES={
    '42-joint':'7410d1ff21f1f893bfe0f84fb475848263f658a89a71d917ff870781a5c5710c',
    '42-sites':'8168e29f16ab6f926662954d888433685941171af16cb5d23f2d088fbde4e9da',
    '43-pins':'2886f6fc3a7264897cd88e4fb193a13f1a18b4521d49585dd732637bda38453e',
}


def frozen(path,digest):
    raw=path.read_bytes()
    check(sha256(raw).hexdigest()==digest,'changed tariff panel')
    return json.loads(raw)


def packed(pack):
    H=pack['H']
    seen=[set(),set()]
    for left,right,w in pack['pairs']:
        for flip in range(2):
            cuts=set()
            def join(x,y):
                check(not x&y,'repeated port')
                cuts.add(x|y)
                return x|y
            def comb(t):
                z=H[t[0]]
                for i in t[1:]:z=join(z,H[i])
                return z
            join(H[3],join(H[4],comb(left)))
            if flip:join(H[w],join(H[29],comb(right)))
            else:join(H[29],join(H[w],comb(right)))
            check(len(cuts)==28 and not seen[flip]&cuts,'packing invalid')
            seen[flip].update(cuts)
            yield cuts|set(pack['base']),1-flip


def coefficients(p,design,strict,j):
    ids=[p['sites'].index(t) for t in design]
    values=[v[j if k==16 else 0] for k,v in enumerate(p['states'])]
    return tuple(sum(any(s[i]==b if strict else s[i]&b for i in ids) for s in values)
                 for b in (1,2,4,8))


def tariff(out,panels,tests,named):
    report=[]
    indexed=[]
    for mode,cases in tests.items():
        p=panels[mode]
        universe=range(len(p['states'][16]))
        check([i for i,v in enumerate(p['states']) if len(v)>1]==[16],'extra response')
        for pair,(g,h,strict,n,cells) in enumerate(cases):
            vectors=[(coefficients(p,g,strict,j),coefficients(p,h,strict,j)) for j in universe]
            check(len(set(vectors))==n,'pair count')
            keep=([7] if mode=='palette' else [3]) if strict else ([0,2] if mode=='palette' else [0,1])
            # Index all source assignments behind each joint coefficient.
            bank=defaultdict(list)
            for j,(u,v) in enumerate(vectors):
                bank[tuple(x+y for x,y in zip(u,v,strict=True))].append(j)
            seen=Counter()
            for group,(_,choices,_,vertices) in enumerate(cells):
                for b,c,expected in vertices:
                    b,c=Fraction(b),Fraction(c)
                    a=1-b-c
                    rates=(a,b,c,a)
                    def value(v):return sum(x*y for x,y in zip(rates,v,strict=True))
                    total=[value(u)+value(v) for u,v in vectors]
                    minimum=min(total)
                    separate=sum(min(value(v[k]) for v in vectors) for k in (0,1))
                    check(minimum-separate==Fraction(expected) and total[choices[2][16]]==minimum,
                          'tariff gap')
                    check(min(total[j] for j in keep)==minimum,'changed price')
                    tied=[j for j in universe if total[j]==minimum]
                    restored=sorted(j for key,refs in bank.items() if value(key)==minimum for j in refs)
                    check(restored==tied,'lost tie')
                    missed=set(tied)-set(keep)
                    missing=sum(named[mode][j] for j in missed)
                    size=sum(named[mode][j] for j in restored)
                    seen['vertices']+=1
                    seen['lost']+=bool(missed)
                    seen['named']+=bool(missing)
                    seen['missing']+=missing
                    seen['all']+=size
                    indexed.append((mode,pair,group,a,b,c,minimum,','.join(map(str,restored)),size,missing))
            report.append((mode,pair,int(strict),len(universe),len(bank),len(cells),
                           *(seen[s] for s in ('vertices','lost','named','missing','all'))))
    check((len(indexed),sum(r[7] for r in report))==(335,306),'changed historical controls')
    table(out/'d6-vertices.tsv','panel pair cell a b c price recovered named omitted_named',indexed)
    table(out/'d6-ties.tsv','panel pair strict profiles grouped cells vertices missed_profiles missed_named omitted_occurrences named_occurrences',report)


def questions(trees,responses,known,fee):
    # The reader never sees the panel name. The decoder may get it at the end.
    allq=sorted(set.union(*trees)-set.intersection(*trees))
    channels=[(str(q),1,[int(q in t) for t in trees]) for q in allq]
    if responses:channels.append(('response',fee,responses))
    masks=[]
    for label,cost,values in channels:
        buckets=defaultdict(int)
        for i,v in enumerate(values):buckets[v]|=1<<i
        masks.append((label,cost,tuple(buckets.values())))
    need=[1<<i|1<<j for i,j in combinations(range(len(trees)),2) if not known or i//5==j//5]
    @cache
    def solve(s):
        if not any(s&e==e for e in need):return 0,0,'-'
        candidates=[]
        for q,cost,groups in masks:
            moves=[x&s for x in groups if s&x]
            if len(moves)<2:continue
            children=[solve(t) for t in moves]
            candidates.append((cost+max(v[0] for v in children),1+sum(v[1] for v in children),q))
        return min(candidates)
    full=(1<<len(trees))-1
    traces=[]
    def walk(s,spent):
        depth,size,q=solve(s)
        if q=='-':
            traces.append((s,spent))
            return
        _,cost,groups=next(row for row in masks if row[0]==q)
        for g in groups:
            if g&s:walk(g&s,spent+cost)
    walk(full,0)
    d,states,initial=solve(full)
    check(max(t for s,t in traces)==d and sum(s for s,t in traces)==full and
          all(not any(s&e==e for e in need) for s,t in traces),'adaptive certificate')
    return d,states,len(traces),initial


def run(data,out):
    old=data/'larch3-strassen-xxxviii-xli.uNjCte8P'
    fresh=data/'larch3-strassen-xlii-xliii.QQbBzDMh/replay'
    panels=frozen(old/'replay/39-sites.json',PINS['replay/39-sites.json'])
    pack=frozen(old/'pack.json',PINS['pack.json'])
    def latest(name):return frozen(fresh/(name+'.json'),HASHES[name])
    pins=latest('43-pins')
    children=latest('42-joint')['children']
    n,obs,boxes,_,cut=inputs(data/'larch3-r21.e5SIe8JE',data/'larch3-A13-B13.Qmik1IPg/run/all')
    need,ban=interior(boxes[125],n,cut)
    raw=[]
    held=[]
    child=children[16]
    allsites=sorted(set.union(*(set(p['sites']) for p in panels.values())))
    named={mode:Counter() for mode in PANEL}
    records=[]
    for mode in PANEL:
        menu,rules=regions(data/'larch3-A14-B14.nva7PCJK/replay'/mode,{125})
        valid={port:[regional(port,rules,*z) for z in live] for port,live in menu[125].items()}
        p=panels[mode]
        def observe(tree):
            check(all({x for x in tree if x&t==x} in kept for t,kept in valid.items()),
                  'unavailable regional choice')
            vals=states(tree,cut,obs,allsites,need,ban)
            indices=[p['states'][i].index([vals[t][allsites.index(s)] for s in p['sites']])
                     for i,t in enumerate(children)]
            named[mode][indices[16]]+=1
            pair=tuple(vals[child][allsites.index(s)] for s in (1626,1665))
            status=int(not any(v&2 for v in pair))
            if mode=='palette':
                rates=(1,16,2,1)
                cost=[sum(v*q for v,q in zip(coefficients(p,g,False,indices[16]),rates))
                      for g,*_ in p['charges']]
                check(cost[0]!=cost[1] and status==(cost[0]>cost[1]),'bad decision')
            return indices,status,pair,vals[child]
        for choice,clades,_ in pins[mode]['trees']:
            tree=set(clades)
            indices,flag,two,full=observe(tree)
            check(choice==indices,'wrong named assignment')
            raw.append((tree,flag,two,full))
            records.append((mode,choice[16],flag,*two,','.join(map(str,full))))
        if mode=='palette':
            for tree,sign in packed(pack):
                check(observe(tree)[1]==sign,'different packed bit')
                held.append((tree,sign))
    check(len(set(frozenset(r[0]) for r in raw+held))==358,'duplicate observations')
    table(out/'d6-masks.tsv','panel profile bit mask1626 mask1665 response',records)
    tariff(out,panels,latest('42-sites'),named)
    trees=[r[0] for r in raw]
    reports=[]
    for known in (True,False):
        for j,name in enumerate(('clades','bit','two_masks','all_masks')):
            stateset=[r[j] for r in raw] if j else []
            width=len(set(stateset))
            for fee in (range(6) if j else [0]):
                result=questions(trees,stateset,known,fee)
                if not j:check(result[0]==(3 if known else 4),'reader control')
                reports.append((int(known),name,width,fee,*result))
    table(out/'d6-reader.tsv','decoder_panel channel levels fee worst internal leaves first',reports)
    # Choose the lexicographically first single clade deciding membership.
    palette=raw[:5]
    opts=[q for q in sorted(set.union(*trees[:5]))
          if all(a[1]==b[1] or q in a[0]^b[0] for a,b in combinations(palette,2))]
    q=opts[0]
    lookup={int(q in t):v for t,v,*_ in palette}
    errors=sum(lookup[int(q in t)]!=v for t,v in held)
    grouped=Counter((q in t,v) for t,v in held)
    unresolved=sum(min(grouped[a,0],grouped[a,1]) for a in (False,True))
    check(errors==unresolved==174,'held decision')
    table(out/'d6-decision.tsv','clade fitted held errors minority response_errors',
          [(q,len(palette),len(held),errors,unresolved,0)])
    print('response profiles',named,'held',errors,len(held),flush=True)


if __name__=='__main__':
    a=parser().parse_args()
    run(a.data,a.out)
