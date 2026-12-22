"""Audit the two rootings and combine disjoint site charges on A21."""
from argparse import ArgumentParser
from collections import Counter
from hashlib import file_digest
from itertools import accumulate
from math import comb
from pathlib import Path
from a21_marked import ROOT, SITES, check, pinned, read, table
from a21_marked_prices import prefix
from a21_marked_audit import records


def geometry(cols,n,sites):
    """Every terminal component must touch at least one Steiner vertex."""
    strings = {sum(1<<j for j,i in enumerate(sites) if cols[i]>>port&1) for port in range(n)}
    neighbors = {x:{x^(1<<k) for k in range(len(sites))} for x in strings}
    left = set(strings)
    pieces = []
    while left:
        task = {min(left)}
        left -= task
        component,adjacent = set(),set()
        while task:
            v = task.pop()
            component.add(v)
            task.update(neighbors[v]&left)
            left -= neighbors[v]
            adjacent.update(neighbors[v]-strings)
        pieces.append((min(component),adjacent))
    separate = []
    if len(pieces)>1:
        while pieces:
            key,nb = min(pieces,key=lambda p:(sum(bool(p[1]&y) for v,y in pieces),p[0]))
            check(nb,'missing exterior neighbor')
            separate.append(key)
            pieces = [(v,y) for v,y in pieces if not nb&y]
    return len(strings),separate


def pack(panel,candidate,mode,ledger):
    b,c = int(panel['box']),int(panel['class'])
    columns = {int(s.split('/')[0]):int(s.split('/')[1]) for s in panel['sites'].split(',')}
    groups = [tuple(map(int,t.split('/'))) for t in candidate.split(',')] if candidate!='-' else []
    raw = extra = 0
    used = set()
    for sites in groups:
        check(not used.intersection(sites) and len(set(sites))==len(sites),'overlapping charges')
        used.update(sites)
        n = int(panel['labels'])
        r,isolated = geometry(columns,n,sites)
        gain = r-1-2*len(sites)
        check(gain>0,'nonpositive proposed group')
        raw += gain
        extra += len(isolated)
        ledger.append((b,c,mode,','.join(map(str,sites)),r,','.join(map(str,isolated)) or '-',gain,gain+len(isolated)))
    return raw,raw+extra,used


def nums(row,key):
    return tuple(map(int,row[key].split(',')))


def probabilities(data,sites,cap,w):
    return [sum(data[i][d,w] for d in range(t+1)) for i in sites for t in range(2,cap+1)]


def low_pair(mass,left,right,union):
    """Exact 4x4 contingency of capped failures when one terminal differs."""
    a,b,u = ([*accumulate(v),mass] for v in (left,right,union))
    prev = 0
    row = Counter()
    for t in range(4):
        inside = a[t]+b[t]-u[t]
        row[t,t] = inside-prev
        if t<3:
            row[t,t+1] = u[t]-b[t]
            row[t+1,t] = u[t]-a[t]
        prev = u[t]
    check(min(row.values())>=0 and sum(row.values())==mass,'invalid joint mass')
    for axis,col in enumerate((a,b)):
        check(all(sum(q for pair,q in row.items() if pair[axis]<=t)==col[t] for t in range(4)),
              'changed pair marginal')
    return row


def fraction(data,mask,w):
    return [sum(data[mask][d,w] for d in range(3)),data[mask][3,w],data[mask][4,w]]


def pair_prices(joint,keep,data,w):
    # Repeated site 1482 is a separate charge on the same projection as 1035.
    coeff = int(1665 in keep),int(1035 in keep)+int(1482 in keep)
    prices = probabilities(data,keep-{1665,1035,1482},4,w)
    for t in range(3*sum(coeff)):
        prices.append(sum(z for (x,y),z in joint.items() if coeff[0]*x+coeff[1]*y<=t))
    return prices


def ledger(source,b,c,detail):
    raw = {}
    refs = {(int(v[0]),int(v[1])):tuple(map(int,v[2:])) for v in
            (row.split('/') for row in detail['mixed_events'].split(','))}
    sites = []
    for row in detail['fourth_events'].split(','):
        t = tuple(map(int,row.split('/')))
        sites.append(t[0])
        refs[t[0],2] += (t[3],t[11])
    hist = nums(detail,'histogram')
    for legal in (0,1):
        a = read(source/'primary',f'rows-{b}-{c}-{legal}.tsv')
        check(a==read(source/'secondary',f'rows-{b}-{c}-{legal}.tsv'),'new root changed histogram')
        chart = {s:Counter() for s in [0,*sites]}
        check(len(a)==50,'incomplete score tables')
        for r in a:
            i,t = int(r['site']),int(r['score'])
            q = nums(r,'histogram')
            check(len(q)==len(hist) and min(q)>=0 and (t,0) not in chart[i] and 0<=t<=4,
                  'malformed histogram')
            chart[i].update({(t,w):z for w,z in enumerate(q)})
        raw[legal] = chart
    check(raw[0][0]==Counter({(0,w):z for w,z in enumerate(hist)}),'unconstrained histogram changed')
    control = {int(r['site']):nums(r,'histogram') for r in read(source/'loose',f'rows-{b}-{c}.tsv')}
    for i in sites:
        check(tuple(probabilities(raw[0],[i],2,w)[0] for w in range(len(hist)))==control[i],
              'wrong independent threshold-two count')
        for t in (2,3,4):
            for j,v in enumerate(refs[i,t]):
                charge = sum(m*comb(w,j) for (score,w),m in raw[0][i].items() if score<=t)
                check(charge==v,'wrong archived moment')
        for w in range(len(hist)):
            check(all(raw[0][i][d,w]>=raw[1][i][d,w] for d in range(5)), 'invalid exclusion')
            check(0<=raw[1][0][0,w]-sum(raw[1][i][d,w] for d in range(5))<=
                  hist[w]-sum(raw[0][i][d,w] for d in range(5)),'invalid residual mass')
    union = read(source/'primary','union.tsv')
    check(union==read(source/'secondary','union.tsv'),'changed union')
    raw[1][-1] = Counter({(int(r['score']),w):z for r in union
                           if (int(r['box']),int(r['class']))==(b,c)
                           for w,z in enumerate(nums(r,'histogram'))})
    check(raw[1][1035]==raw[1][1482], 'wrong duplicate marginal')
    return sites,raw


def exact_prices(charts,k,keep,joints=None):
    n = len(charts[0][0])//5
    totals = [0]*4
    for w in range(max(0,k),n):
        hist = [charts[j][0][0,w] for j in (0,1)]
        x = w-k
        values = [prefix(hist[j],x,probabilities(charts[j],keep,cap,w))[0]
                  for j,cap in ((0,2),(0,4),(1,4))]
        best = values[-1]
        if joints is not None:
            best = min(best,prefix(hist[1],x,pair_prices(joints[w],keep,charts[1],w))[0])
        for j,q in enumerate([*values,best]):
            totals[j] += q
    return totals


def mixed(hist,suffix,k,events):
    # At w>=k, each of h memberships is charged binom(w,2).
    # In the interval k..k+h-1 the product with the required number
    # of memberships is log-concave. Its minimum is an endpoint.
    k = max(0,k)
    best = suffix[min(len(hist),k)]
    if not best or k<2:
        return best
    for h,v in enumerate(accumulate(events[:16]),1):
        bound = suffix[min(len(hist),k+h)]
        if bound>=best:
            continue
        prices = sorted(((k+h-w)*comb(w,2),hist[w])
                        for w in range(k,min(k+h,len(hist))) if hist[w])
        budget = v
        for price,mass in prices:
            take = min(mass,budget//price)
            bound += take
            budget -= take*price
            if take<mass:
                # Integer dual certificate at the first unsaturated price.
                value = v+sum((price-p)*z for p,z in prices if p<price)
                check(bound==suffix[min(len(hist),k+h)]+value//price,'dual mismatch')
                break
        unit = min(comb(k,2)*h,comb(k+h-1,2))
        check(bound<=suffix[min(len(hist),k+h)]+v//unit,'endpoint control')
        best = min(best,bound)
    return best


def panel(source,output,archive):
    base = pinned(archive)
    prior = archive/'larch3-A21-B21.zMYXFzug/d6'
    for line in (ROOT/'publication/A21-B21/d6-marked.sha256').read_text().splitlines():
        digest,name = line.split()
        with (prior/name).open('rb') as f:
            check(file_digest(f,'sha256').hexdigest()==digest,'changed A21 receipt')
    incumbents = {(int(r['box']),int(r['class'])):int(r['coupled']) for r in read(prior/'tables','d6-coupled.tsv')}
    menus = {(int(r['box']),int(r['class'])):(int(r['source_box']),int(r['source_class']))
             for r in read(source/'primary','menus.tsv')}
    oldmenus = {(int(r['box']),int(r['class'])):(int(r['source_box']),int(r['source_class']))
                for r in read(prior/'acquire','menus.tsv')}
    check(read(source/'primary','menus.tsv')==read(source/'secondary','menus.tsv')==
          read(source/'loose','menus.tsv') and len(menus)==6,'changed menus')
    columns = read(source/'packing','columns.tsv')
    plans = read(source/'packing','proposals.tsv')
    groups,records22,tables,pairs,details = [],[],[],[],[]
    cache = {}
    heading = 'a21 two four banned coupled rank steiner mixed joint'
    total = [0]*len(heading.split())
    for col,plan,m,r,bound in zip(columns,plans,read(base,'distinguish.tsv'),read(base,'exact-marks.tsv'),
                                  read(base,'exact-bounds.tsv'),strict=True):
        b,c = int(r['box']),int(r['class'])
        check(all((int(z['box']),int(z['class']))==(b,c) for z in (col,plan,m,bound)),'changed row order')
        choices = [pack(col,plan[key],key,groups) for key in ('all','reserve')]
        hist = nums(r,'histogram')
        suffix = list(reversed(list(accumulate(reversed(hist)))))+[0]
        events = [tuple(map(int,t.split('/'))) for t in r['mixed_events'].split(',') if t.count('/')==4]
        charges = [sorted(z[4] for z in events if z[0] not in used) for _,_,used in choices]
        weights = int(bound['ways'])
        old = incumbents.get((b,c),weights*int(bound['best']))
        k0 = int(m['base'])+int(m['questions'])-853
        expanded = (b,c) in menus
        extended = expanded or (b,c) in oldmenus
        if expanded:
            mapping = dict(tuple(map(int,t.split('/'))) for t in col['sites'].split(','))
            check(mapping[1035]==mapping[1482] and
                  (mapping[1665]^mapping[1035]).bit_count()==1,'wrong joint projections')
        if extended:
            ref = menus[b,c] if expanded else oldmenus[b,c]
            if ref not in cache:
                joints = None
                if expanded:
                    sites,charts = ledger(source,*ref,r)
                    joints = []
                    for w in range(len(hist)):
                        q = charts[1]
                        pair = low_pair(q[0][0,w],*(fraction(q,i,w) for i in (1665,1035,-1)))
                        joints.append(pair)
                        pairs.extend((*ref,w,x,y,v) for (x,y),v in sorted(pair.items()))
                else:
                    sites = SITES
                    temp = records(prior/'acquire',*ref,len(hist))
                    charts = {j:{i:temp[j,i] for i in (0,*SITES)} for j in (0,1)}
                    # records() stores a single score for its histogram
                    for j in (0,1):
                        for t in range(1,5):
                            charts[j][0].update({(t,w):0 for w in range(len(hist))})
                cache[ref] = sites,charts,joints
            sites,charts,joints = cache[ref]
        subtotal = [0]*8
        for d,copies in enumerate(nums(r,'excess')):
            k = k0+d
            preliminary = [suffix[min(len(hist),max(0,k))]]*4
            if expanded:
                preliminary = exact_prices(charts,k,set(sites),joints)
                details.append((b,c,d,k,copies,*preliminary))
            rank = min(suffix[min(len(hist),max(0,k+p))] for p,_,_ in choices)
            steiner = min(suffix[min(len(hist),max(0,k+p))] for _,p,_ in choices)
            second = min(mixed(hist,suffix,k+p,v) for (_,p,_),v in zip(choices,charges))
            best = second
            if extended:
                for _,p,used in choices:
                    price = exact_prices(charts,k+p,set(sites)-used,joints)[-1]
                    best = min(best,price)
            subtotal = [z+t*copies for z,t in zip(subtotal,[*preliminary,rank,steiner,second,best],strict=True)]
        values = [old]
        for j,t in enumerate(subtotal):
            values.append(min(values[-1],weights*t) if j>=4 or expanded else old)
        if expanded:
            records22.append((b,c,*values))
        tables.append((b,c,*values))
        total = [x+y for x,y in zip(total,values,strict=True)]
    check(total[0]==int(read(prior/'tables','d6-final.tsv')[0]['coupled']) and
          len(tables)==552 and len(records22)==6,'wrong domain')
    output.mkdir(parents=True,exist_ok=True)
    table(output/'d6-rows.tsv','box class '+heading,tables)
    table(output/'d6-core.tsv','box class '+heading,records22)
    table(output/'d6-final.tsv',heading,[total])
    table(output/'d6-pair.tsv','box class marks fail1665 fail1035 mass',pairs)
    table(output/'d6-groups.tsv','box class menu sites distinct isolated rank gain',groups)
    table(output/'d6-prices.tsv','box class excess required copies two four banned coupled',details)
    print(total,flush=True)


if __name__ == '__main__':
    p = ArgumentParser(description=__doc__)
    p.add_argument('source',type=Path)
    p.add_argument('output',type=Path)
    p.add_argument('--data',type=Path,default=ROOT.parent/'ogi-phylo-results')
    a = p.parse_args()
    panel(a.source,a.output,a.data)
