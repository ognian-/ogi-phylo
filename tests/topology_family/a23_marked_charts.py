"""Audit the weighted response against uncompressed axes and moments."""
from collections import Counter
from itertools import accumulate
from math import comb
from a21_marked import check, read
from a22_marked_prices import nums
from a23_marked_input import menus, PAIR, EXTRA, TRANSFER


def controls(root,b,c,detail,queries):
    reference = {}
    for item in detail['mixed_events'].split(','):
        i,t,*v = map(int,item.split('/'))
        reference[i,t] = v
    for item in detail['fourth_events'].split(','):
        if item=='-': continue
        i,*v = map(int,item.split('/'))
        reference[i,2] += [v[2],v[10]]
    hist = nums(detail,'histogram')
    charts = []
    for legal in (0,1):
        chart = {s:Counter() for s in [0,*queries]}
        rows = read(root/'control',f'rows-{b}-{c}-{legal}.tsv')
        check(len(rows)==len(chart)*5,'incomplete score tables')
        for r in rows:
            i,t = int(r['site']),int(r['score'])
            q = nums(r,'histogram')
            check(len(q)==len(hist) and min(q)>=0 and (t,0) not in chart[i] and 0<=t<=4,
                  'malformed histogram')
            chart[i].update({(t,w):z for w,z in enumerate(q)})
        charts.append(chart)
    raw,legal = charts
    check(raw[0]==Counter({(0,w):z for w,z in enumerate(hist)}) and
          all(t==0 or not v for (t,w),v in legal[0].items()),'changed total')
    attempts = 0
    for i in queries:
        for t in (2,3,4):
            for j,expect in enumerate(reference[i,t]):
                value = sum(m*comb(w,j) for (score,w),m in raw[i].items() if score<=t)
                check(value==expect, ('moment mismatch',b,c,i,t,j))
                attempts += 1
        for w in range(len(hist)):
            check(all(raw[i][d,w]>=legal[i][d,w] for d in range(5)), 'invalid exclusion')
            check(0<=legal[0][0,w]-sum(legal[i][d,w] for d in range(5))<=
                  hist[w]-sum(raw[i][d,w] for d in range(5)),'invalid residual mass')
    return legal,attempts


def project(full,cap,wx=1,wy=1):
    out = Counter()
    for (w,x,y,e),mass in full.items():
        check(e==0,'expected a raw count')
        charge = wx*max(0,x-2)+wy*max(0,y-2)
        if charge<=cap:
            out[w,min(x,2),min(y,2),charge] += mass
    return out


def chart(root,name,b,c,n):
    out = Counter()
    for row in read(root/name,f'rows-{b}-{c}.tsv'):
        w,x,y,e,v = map(int,row.values())
        check(0<=w<n and min(x,y,e)>=0 and v>0 and (w,x,y,e) not in out,'bad joint count')
        out[w,x,y,e] = v
    work, = (r for r in read(root/name,'work.tsv') if (int(r['box']),int(r['class']))==(b,c))
    check(int(work['cells'])==len(out),'missing joint count')
    return out


def monotone(legal,w):
    # Score X of 1035 is between Y of 1665 and Y+1. Cap both excesses at 3.
    a,b = [[sum(legal[i][d,w] for d in range(t+1)) for t in (2,3,4)]+[legal[0][0,w]]
           for i in (1035,1665)]
    out = Counter()
    for t in range(4):
        out[t,t] = a[t]-(b[t-1] if t else 0)
        if t<3:
            out[t+1,t] = b[t]-a[t]
    check(min(out.values())>=0 and sum(out.values())==a[3],'bad diagonal identity')
    return out


def checked(root,b,c,detail,queries):
    n = len(nums(detail,'histogram'))
    legal,attempts = controls(root,b,c,detail,queries)
    if b in TRANSFER:
        return legal,{},attempts
    diagonal = b==34
    suffix = '34' if diagonal else ''
    if b in EXTRA:
        high = chart(root,'full5',b,c,n)
        full = Counter({k:v for k,v in high.items() if max(k[1]-2,0)+max(k[2]-2,0)<=3})
        low = Counter({k:v for k,v in chart(root,'clip5',b,c,n).items() if k[3]<=3})
    else:
        full = chart(root,'full'+suffix,b,c,n)
        low = chart(root,'clip'+suffix,b,c,n)
    check(project(full,3)==low,'clipping changed budget-three table')
    keep = {3:low}
    if diagonal:
        check(queries[1035]==queries[1482]==queries[2166],'unequal replicated sites')
        diff = [(x,y) for x,y in zip(*(queries[i] for i in PAIR[b]),strict=True) if x!=y]
        check(diff in ([(1,3)],[(2,3)]),'expected one ambiguity')
        check(project(full,5,3,1)==chart(root,'wt34',b,c,n),'changed 3:1 weighted chart')
        for w in range(n):
            dist = Counter()
            for (j,a,d,e),v in full.items():
                if j==w:
                    check(d<=a<=d+1,'invalid diagonal support')
                    dist[max(a-2,0),max(d-2,0)] += v
            check(dist==Counter({k:v for k,v in monotone(legal,w).items() if sum(k)<=3}),
                  'joint table violates marginals')
    else:
        high = chart(root,'full5',b,c,n)
        keep[5] = chart(root,'clip5',b,c,n)
        check(project(high,5)==keep[5] and
              full==Counter({k:v for k,v in high.items() if max(k[1]-2,0)+max(k[2]-2,0)<=3}),
              'changed budget-five support')
        full = high
    for axis,i in enumerate(PAIR[b],1):
        sums = Counter()
        for key,v in full.items():
            w,t = key[0],min(5,key[axis])
            sums[t,w] += v
        for w in range(n):
            check(all(sums[t,w]<=legal[i][t,w] for t in range(5)) and
                  sums[5,w]<=legal[0][0,w]-sum(legal[i][t,w] for t in range(5)),
                  'joint table exceeds marginal')
    return legal,keep,attempts


def prepared(root,details):
    out = {}
    for b,c,parts,edges,bans,queries in menus(root/'source'):
        legal,keep,count = checked(root,b,c,details[b,c],queries)
        n = len(nums(details[b,c],'histogram'))
        masses = [legal[0][0,w] for w in range(n)]
        single = {i:tuple(tuple(sum(legal[i][d,w] for d in range(t+1)) for t in (2,3,4))
                          for w in range(n)) for i in queries}
        blocks = {}
        for cap,row in keep.items():
            blocks[cap] = [tuple(accumulate(sum(row[w,x,y,t] for x in range(3) for y in range(3))
                                            for t in range(cap+1))) for w in range(n)]
        if b==34:
            blocks[5] = [monotone(legal,w) for w in range(n)]
        out[b,c] = masses,single,blocks,count
    return out
