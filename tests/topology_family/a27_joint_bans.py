"""Reinstate two forbidden clades and record a shared grant's presence."""
import json
from a20_d2_once import orient
from a23_joint_mixed import check

RADIX = 32
DISPLACED = {1057,1120}


def anchor(row,parent):
    cuts = [c for i,m,c in row['probes'] if i in DISPLACED]
    check(len(cuts)==2 and len(cuts[0])==1 and cuts[0]==cuts[1],'unshared grant')
    x = cuts[0][0]
    slots = dict(row['parts'])[parent]
    check(sum(v for v in slots if x&v)==x,'partial grant')
    return sum(1<<j for j,v in enumerate(slots)if x&v)


def augment(data,row,changed,parent,junction,grants):
    old = data/'larch3-A19-B19.eMcgLgLA/d2'
    names = json.loads((old/'names.json').read_text())['91']
    n,pivot,bits = junction
    top = set(dict(dict(changed['events'])[parent]))
    check(len(grants)==len(bits) and
          sum(bool(set(c)&top)for i,m,c in changed['probes'])<RADIX,
          'insufficient credit radix')
    slots = [sum(t for j,t in enumerate(names['units'])if x>>j&1)for x in dict(row['parts'])[parent]]
    costs = {c:(r,k)for c,r,k in grants}
    def record(y,fee):
        z = orient(y,n,pivot)
        if z>>n:
            z ^= (1<<(n+1))-1
        used,old = costs.get(z,(0,0))
        costs[z] = used,old+fee
    record(anchor(row,parent),RADIX)
    banned = []
    for x in names['banned']:
        if sum(v for v in slots if x&v)!=x:
            continue
        y = sum(1<<j for j,v in enumerate(slots)if x&v)
        if y.bit_count() in (23,24):
            record(y,2*RADIX)
            banned.append(y)
    check(len(set(banned))==len(banned)==2,'changed ban count')
    return [(x,*v)for x,v in sorted(costs.items(),key=lambda z:(z[0].bit_count(),z[0]))]


def conditional(row,parent,drops,swaps,reserved,marks,arm,ledger):
    """Bound the extra debit for each score-one mark when 1057 is absent."""
    from copy import deepcopy
    from a20_d2_once import forbids
    from a27_joint_edges import Oracle,events,compatible
    from a27_joint_zero import pack
    check(DISPLACED<=set(drops),'missing shared grant')
    slots = dict(row['parts'])[parent]
    shapes = [(i,x)for i,stage in enumerate(marks,1)
              for x in sorted(forbids(len(slots),*stage['mark'][1:]))]
    clades = sorted({sum(v for k,v in enumerate(slots)if x>>k&1)for i,x in shapes})
    synthetic = deepcopy(row)
    synthetic['probes'].append([-1,row['probes'][0][1],clades])
    dict(synthetic['events'])[parent].extend((z,1)for z in clades)
    offers = events(synthetic,parent,reserved|{-1},swaps)
    forms = {x:g for x,g,q in offers[-1]}
    order = set(drops)-DISPLACED|{i for i,j in swaps}
    for i,x in shapes:
        possible = {j:[v for v in offers[j]if compatible(x,v[0])]for j in order}
        amount = 1 if swaps and i==2 else 2
        for k in range(1,amount+1):
            possible[-k] = [(x,forms[x],set())]
        failure,count,_ = Oracle(possible).prove(sorted(possible))
        check(failure is None,'uncovered 91 bonus')
        ledger.append((arm,i,hex(x),pack(set.union(*map(set,forms[x]))),amount,count))
    return (2,1 if swaps else 2,2)
