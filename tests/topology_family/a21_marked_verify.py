"""Reprice the saved dual witnesses and apply the two-site cut independently."""
from argparse import ArgumentParser
from collections import Counter
import json
from pathlib import Path
from a21_marked import ROOT, BOXES, SITES, check, pinned, read, table
from a21_marked_audit import records
from a21_marked_prices import certify


def joint_cap(eligible,raw,pairs):
    """Min cut for score pairs shared between otherwise disjoint W bins."""
    best = (sum(eligible),-1,0,0)
    # The first q+1 bins have no more than q failures to spend.
    # Split off all pairs of scores <=4 globally, counted only once.
    exempt = 0
    for q in range(min(6,len(eligible))):
        exempt += min(eligible[q],raw[q])
        shared = sum(v for (i,j),v in pairs.items() if i+j-4<=q)
        best = min(best,(exempt+shared+sum(eligible[q+1:]),q,shared,exempt))
    # Independent integral flow. Fill the unshared edges first then
    # consume the common bins from smallest available score sum up.
    value = pool = 0
    for d,cap in enumerate(eligible):
        pool += sum(v for (i,j),v in pairs.items() if i+j-4==d)
        paid = min(pool,max(0,cap-raw[d]))
        value += min(cap,raw[d])+paid
        pool -= paid
    check(value==best[0], 'min cut and flow disagree')
    return best


def indexed(rows,keys):
    out = {}
    for r in rows:
        key = tuple(int(r[k]) for k in keys.split())
        check(key not in out, 'duplicate witness')
        out[key] = r
    return out


def series(r,col):
    return tuple(map(int,r[col].split(',')))


def replay(source,path,archive):
    base = pinned(archive)
    menus = indexed(read(source,'menus.tsv'),'box class')
    joints = indexed(read(path,'d6-joint.tsv'),'box class ban site marks')
    duals = indexed(read(path,'d6-dual.tsv'),'box class required marks')
    buckets = indexed(read(path,'d6-buckets.tsv'),'box class required')
    details = indexed(read(path,'d6-classes.tsv'),'box class')
    pairrows = indexed(read(path,'d6-pair.tsv'),'box score2205 score807')
    joint = {b:{(i,j):int(pairrows.pop((b,i,j))['mass']) for i in (2,3,4) for j in (2,3,4)}
             for b in BOXES}
    check(not pairrows and min(v for row in joint.values() for v in row.values())>=0,'bad pairs')
    histograms,done = {},{}
    final,breakdown = [],[]
    totals = [0]*6
    policies = 'a20 threshold2 nested banned priced'.split()
    spread = Counter()
    for r,m,row in zip(read(base,'exact-marks.tsv'),read(base,'distinguish.tsv'),
                       read(base,'exact-bounds.tsv'),strict=True):
        b,c = int(r['box']),int(r['class'])
        ways = int(row['ways'])
        old = ways*int(row['best'])
        totals = [v+old for v in totals]
        if b not in BOXES:
            continue
        menu = menus.pop((b,c))
        ref = int(menu['source_box']),int(menu['source_class'])
        k = int(m['base'])+int(m['questions'])-853
        n = len(series(r,'histogram'))
        if ref not in histograms:
            histograms[ref] = raw = records(source,*ref,n)
            for u in (0,1):
                for i in SITES:
                    for w in range(n):
                        entry = joints.pop((*ref,u,i,w))
                        H = raw[u,0][0,w]
                        v = raw[u,i]
                        counts = [sum(v[t,w] for t in (0,1,2)),v[3,w],v[4,w]]
                        check([H,*counts,H-sum(counts)]==[int(entry[x]) for x in
                              ('mass','le2','eq3','eq4','gt4')], 'changed joint record')
        raw = histograms[ref]
        subtotal = [0]*6
        for d,(copies,limit) in enumerate(zip(series(r,'excess'),series(r,'combined_counts'),strict=True)):
            key = (*ref,k+d)
            if key not in done:
                prices,escape = [],[]
                naive = [0,0,0]
                for w in range(k+d,n):
                    free = w-k-d
                    strict = raw[1,0][0,w]
                    by_site = [[sum(raw[u,i][t,w] for t in range(score+1))
                                for i in SITES for score in (2,3,4)] for u in (0,1)]
                    loose = raw[0,0][0,w]
                    for j,menu_costs in enumerate((by_site[0][::3],*by_site)):
                        v = sorted(menu_costs)
                        cost,h = min([((loose if j<2 else strict),0),*(
                            (sum(v[:h])//(h-free),h) for h in range(free+1,len(v)+1))])
                        naive[j] += cost
                    q = strict
                    if free<15:
                        dual = duals.pop((*key,w))
                        pack = [] if dual['packing']=='-' else [
                               tuple(map(int,t.split('/'))) for t in dual['packing'].split(',')]
                        answer = certify((3,)*len(SITES),free,by_site[1],int(dual['scale']),
                                         series(dual,'prices'),pack)
                        q = min(strict,answer)
                        check(q==int(dual['priced']) and int(dual['bound'])==cost and h==int(dual['prefix']) and
                              strict==int(dual['mass']), 'changed paid limits')
                    prices.append(q)
                    # If the two sites are not both cheap, one fails all three
                    # thresholds. For free=3..5 the other must score <=free-1.
                    escape.append(0 if free<3 else strict if free>5 else
                                  by_site[1][free-3]+by_site[1][free])
                cut,h,p,e = joint_cap(prices,escape,joint[b])
                done[key] = (*naive,sum(prices),cut)
                spread[h] += 1
                breakdown.append((*key,h,p,e,sum(prices),cut))
            contributions = [limit]+[min(limit,v) for v in done[key]]
            record = buckets.pop((b,c,k+d))
            check(int(record['copies'])==copies and
                  [int(record[x]) for x in policies]==contributions[:5],'changed allocation')
            subtotal = [v+copies*z for v,z in zip(subtotal,contributions,strict=True)]
        values = [ways*min(v,int(row['intersection'])) for v in subtotal]
        record = details.pop((b,c))
        check(values[0]==old and [int(record[x]) for x in policies]==values[:5],'wrong class totals')
        totals = [t+v-old for t,v in zip(totals,values,strict=True)]
        final.append((b,c,*values))
    check(not any((menus,joints,duals,buckets,details)), 'unconsumed ledger')
    check(totals[0]==int(json.loads((base/'regions.json').read_text())['upper']) and
          totals[:5]==[int(read(path,'d6-total.tsv')[0][x]) for x in policies], 'wrong aggregate')
    table(path/'d6-cuts.tsv','box class required depth pair escape priced best',breakdown)
    header = ' '.join(policies+['coupled'])
    table(path/'d6-final.tsv',header,[totals])
    table(path/'d6-coupled.tsv','box class '+header,final)
    print('depths',spread,'aggregate',totals,flush=True)


if __name__ == '__main__':
    p = ArgumentParser(description=__doc__)
    p.add_argument('source', type=Path)
    p.add_argument('output', type=Path)
    p.add_argument('--data', type=Path, default=ROOT.parent/'ogi-phylo-results')
    a = p.parse_args()
    replay(a.source,a.output,a.data)
