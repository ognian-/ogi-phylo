"""Small literal Sankoff, flat impossibility, and calibration of raw charges."""
from collections import Counter
from functools import cache
from itertools import product

from a15_marked_oracle import f,sides,trees
from a26_marked import check,key,read
from a26_marked_prices import bank,hierarchy
from a27_marked import STAGES,join,pack,price,profiles,reduce_profile,separate
from a27_marked_flat import PANEL,witnesses
from a27_marked_budget import charges


def flat_proof(nodes,q,caps):
    # Every child of the final polytomy has one response, checked by literal
    # enumeration. Deduplicate root signatures after paying child costs.
    def color(i):return tuple(q[s][i] for s in PANEL)
    zero=(0,)*len(PANEL)
    def merge(a,b):
        x,u=a
        y,v=b
        return (tuple(i&j or i|j for i,j in zip(x,y)),
                tuple(c+d+(not i&j) for c,d,i,j in zip(u,v,x,y)))
    def literal(t,leaves):
        if isinstance(t,int):return leaves[t.bit_length()-1]
        return merge(literal(t[0],leaves),literal(t[1],leaves))
    fixed=[]
    for degree,tips,children in nodes[:-1]:
        leaves=[(color(i),zero) for i in tips]+[fixed[i] for i in children]
        one,={literal(t,leaves)for t in trees((1<<degree)-1)}
        fixed.append(one)
    _,tips,children=nodes[-1]
    direct=[(color(i),zero) for i in tips]+[fixed[i]for i in children]
    limits=tuple(caps[s]-sum(v[j] for m,v in direct) for j,s in enumerate(PANEL))
    leaves=sorted({m for m,v in direct})
    @cache
    def resolve(mask):
        if mask.bit_count()==1:return {(leaves[mask.bit_length()-1],zero)}
        a=(mask-1)&mask
        out=set()
        while a*2>mask:
            for x in resolve(a):
                for y in resolve(mask^a):
                    m,c=merge(x,y)
                    if all(u<=h for u,h in zip(c,limits)):out.add((m,c))
            a=(a-1)&mask
        return out
    possible=resolve((1<<len(leaves))-1)
    check(not any(all(u<=h for u,h in zip(merge(v,(color(-1),zero))[1],limits))
                  for v in possible),'flat zero not reproduced')
    resolve.cache_clear()
    return len(leaves),limits


def sankoff(t,q):
    # Literal minimum conditional costs at each endpoint.
    if isinstance(t,int):
        return tuple(0 if q[t.bit_length()-1]&s else 99 for s in (1,2))
    a,b=(sankoff(child,q)for child in t)
    return tuple(min(a[i],a[1-i]+1)+min(b[i],b[1-i]+1)for i in (0,1))


def tiny(engine):
    queries=[tuple(map(int,s))for s in ('112212222','221231111','121221122',
                                         '111111212','222221223','111111221')]
    groups=((0,1,2),(3,4,5,2))
    counts=Counter()
    for nested in (False,True):
        answers=[]
        for mask,ii in zip((31,480),groups):
            arcs=({3:0,7:0}if mask==31 else {96:0}) if nested else {}
            factor=(mask,arcs,())
            nodes,mass=hierarchy(factor,0)
            menu=[t for t in trees(mask) if arcs.keys()<=set(sides(t)[1])]
            check(len(menu)==mass,'wrong toy hierarchy')
            expected=Counter()
            physical=[]
            rows=[queries[i]for i in ii]
            for t in menu:
                costs=tuple(sankoff(t,q)for q in queries)
                physical.append(costs)
                states=[1+(a>=b) if a!=b else 3 for a,b in (costs[i]for i in ii)]
                scores=[min(costs[i])for i in ii]
                expected[pack(states,2),pack(scores,4)]+=1
            for bound in (1,3):
                result=profiles(engine,rows,[bound]*len(ii),{0:nodes})[0]
                wanted=sorted((u,c,w)for (u,c),w in expected.items()
                              if all((c>>(4*j)&15)<=bound for j in range(len(ii))))
                check(sorted(result)==wanted,'Sankoff versus bounded response')
            answers.append((physical,result,bank(factor,queries)(0)[1]))
        (a,L,U),(b,R,V)=answers
        hist=Counter()
        for x,y in product(a,b):
            scores=tuple(min(l[i]+r[j]+(i!=j)for i,j in product((0,1),repeat=2))
                         for l,r in zip(x,y))
            hist[scores]+=1
        counts['pairs']+=sum(hist.values())
        for caps in product((1,2,3),repeat=len(queries)):
            views=[]
            for g,items,pos in zip(groups,(L,R),(-1,0)):
                terms=[]
                for i in g:
                    exterior=queries[i][pos]
                    terms.append((caps[i],exterior)if i!=2 else (3,3))
                views.append(reduce_profile(items,[3]*len(g),terms))
            direct=sum(w for costs,w in hist.items() if all(v<=t for v,t in zip(costs,caps)))
            check(join(*views,caps[2])==direct,'simultaneous port mismatch')
            local=[separate(l,r,t) for l,r,t in zip(U,V,caps)]
            check(direct<=min(z[1]for z in local)*min(z[2]for z in local),'unsafe factor cut')
            counts['caps']+=1
        # The last (shared) site is omitted to examine only disjoint fees.
        fees=Counter()
        for scores,w in hist.items():
            fees[sum(max(0,x-1)for i,x in enumerate(scores)if i!=2)]+=w
        for room in range(3):
            histograms=[]
            for g,items,pos in zip(groups,(L,R),(-1,0)):
                reduced=tuple((u&((1<<(2*len(g)-2))-1),s&((1<<(4*len(g)-4))-1),w)
                              for u,s,w in items)
                req=[(1,queries[i][pos])for i in g[:-1]]
                histograms.append(charges(reduced,req,room,3))
            l,r=histograms
            check(sum(m*sum(r[:room+1-i]) for i,m in enumerate(l))==
                  sum(w for j,w in fees.items() if j<=room),'wrong shared budget')
            counts['budgets']+=1
    # A full 29-way star exercises the high word of the exact multiplicity.
    top=[(29,tuple(range(29)),())]
    check(profiles(engine,[[3]*29]*4,[0]*4,{0:top})[0]==((255,0,f(29)),),'wide count')
    many=profiles(engine,[[1]*23+[2]*6],[6],{0:top})[0]
    check(sum(v for _,_,v in many)==f(29),'wide split or lost high score')
    check(reduce_profile((),(2,),((3,1),)) is None and charges((),[(3,1)],1,3) is None,
          'unsupported threshold treated as zero')
    return counts


def physical(panel,ref,row,engine):
    # Reorient as one undirected tree to check each site floor, including
    # crossing-edge mismatch. Then directly sum the two profile products.
    from a26_marked import divided
    from a26_marked_check import network,rebuild,tau
    from a26_marked_prices import curve
    from a27_marked_budget import DEPTH,FOCUS
    n,k,ids,h,q,forces,factors=divided(panel,ref)
    xx,yy,extra,port,room,solo,total=map(int,(row[t] for t in
        ('left','right','extra','port','room','local','joint')))
    links={}
    soft=[]
    floors=[]
    graph=[]
    nodes=[]
    for factor,chosen in zip(factors,(xx,yy)):
        tree,fees=rebuild(factor,chosen,q)
        costs,edges=network(tree,factor[0],q)
        under=sum(1<<j for j,(s,d) in enumerate(zip(costs,fees)) if s<d)
        graph.append([e for e in edges if not under&e])
        soft.append(costs)
        floors.append(list(map(max,costs,fees)))
        links.update(tree)
        nodes.append(hierarchy(factor,chosen)[0])
    a,b=[t[0]for t in factors]
    links[a].append(b)
    links[b].append(a)
    merged=network(links,a,q)[0]
    base=list(map(sum,zip(*floors)))
    high=list(map(max,base,merged))
    remove=sum(1<<i for i in range(len(ids))if high[i]>base[i])
    for group in FOCUS:
        for site in group:remove|=1<<ids.index(site)
    need=sum(tau(tuple(sorted(e for e in g if not remove&e)))for g in graph)
    check(sum(high)+need+room+extra==2*len(ids)-k,'different physical budget')
    weights=[]
    for j,g in enumerate(FOCUS):
        ii=[ids.index(z)for z in g]
        check(all(high[i]+room-soft[1-j][i]<=DEPTH for i in ii),'sample not priced')
        profile=profiles(engine,[q[i]for i in ii],[DEPTH]*len(g),{0:nodes[j]})[0]
        other=[curve(nodes[1-j],q[i])for i in ii]
        mass=Counter()
        for mask,score,w in profile:
            excess=0
            for z,i in enumerate(ii):
                u=(mask>>(2*z))&3
                s=(score>>(4*z))&15
                lower=min(s+t+int(not u&v)for v,t,_ in other[z])
                excess+=max(0,lower-high[i])
            if excess<=room:mass[excess]+=w
        weights.append(mass)
    x,y=weights
    check(solo==min(port,sum(x.values())*sum(y.values())) and
          total==min(port,sum(u*v for i,u in x.items()for j,v in y.items()if i+j<=room)),
          'different joint payment')


def audit(panel,out,engine,collector):
    stats=tiny(engine)
    for r in panel.flat_targets:
        for w,nodes,q,caps,tests in witnesses(panel,r):
            check(flat_proof(nodes,q,caps)==(7,(2,2,1,2)),'different flat proof')
            stats['flat']+=1
    stages=STAGES.split()
    ledger={key(r):r for r in read(out,'d6-ledgers.tsv')}
    menus={key(r):r for r in read(out,'d6-menus.tsv')}
    active=set(panel.test+panel.flat_targets)
    check(ledger.keys()==panel.baseline.keys() and menus.keys()==active,'missing categories')
    replay,rows=price(panel,(209,9),engine,collector,[])
    check(list(map(str,replay))==list(menus[209,9].values()),'different extended chart')
    check([list(map(str,row))for row in rows]==[list(r.values())for r in read(out,'d6-receipts.tsv')
                                               if key(r)==(209,9)],'different replayed prices')
    premise={}
    for name,field in (('d6-receipts.tsv','factors'),('d6-flat-receipts.tsv','joint')):
        for r in read(panel.a26,name):
            if key(r)in active:premise[key(r),int(r['extra'])]=(int(r['k']),int(r[field]))
    savings=Counter()
    samples={}
    seen=set()
    for r in read(out,'d6-budget.tsv'):
        ref=key(r)
        item=(ref,int(r['left']),int(r['right']),int(r['extra']))
        check(ref in active and ref[0]==126 and item not in seen,'repeated repricing')
        seen.add(item)
        port,solo,total=(int(r[k])for k in ('port','local','joint'))
        check(port>=solo>=total>=0,'inverted tail')
        for field in ('local','joint'):
            savings[ref,item[-1],field]+=port-int(r[field])
        if ref not in samples or samples[ref][0]<solo-total:samples[ref]=(solo-total,r)
    check(len(seen)==30000 and len(samples)==3,'target list')
    for ref,(_,row) in samples.items():
        physical(panel,ref,row,engine)
        stats['physical']+=1
    totals=Counter()
    for r in read(out,'d6-receipts.tsv'):
        ref=key(r)
        k,j=int(r['k']),int(r['extra'])
        check(premise.pop((ref,j))==(k,int(r['previous'])),'different A26 projection')
        values=[int(r[z])for z in stages]
        check(values==sorted(values,reverse=True) and values[-1]>=0,'invalid volume')
        for field in ('local','joint'):
            check(int(r['port'])-savings[ref,j,field]==int(r[field]),'different repricing')
        for alias in panel.aliases[ref]:
            ix=k+j-panel.meta[alias]
            if 0<=ix<len(panel.copies[alias]):
                weight=panel.ways[alias]*panel.copies[alias][ix]
                for field in stages:totals[alias,field]+=weight*int(r[field])
    check(not premise,'incomplete projection')
    for alias,r in ledger.items():
        prev=panel.baseline[alias]
        for field in stages:
            expected=prev
            if panel.refs[alias] in active:expected=min(prev,totals[alias,field])
            check(expected==int(r[field]),'incorrect weighted ledger')
    final,=read(out,'d6-final.tsv')
    check(int(final['classes'])==len(ledger)==552 and
          int(final['zero'])==sum(int(r['joint'])==0 for r in ledger.values()) and
          int(final['improved'])==sum(int(r['joint'])<panel.baseline[a] for a,r in ledger.items()),
          'different census')
    for field in stages:
        check(sum(int(r[field]) for r in ledger.values())==int(final[field]),'different final cap')
    print('d6 independent checks',dict(stats),flush=True)
