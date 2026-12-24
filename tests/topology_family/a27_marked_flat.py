"""Simultaneous score tests on the one-junction A26 survivors."""
from a17_marked_pilot import curve
from a25_marked_prices import covers,matching,pay,resolve
from a25_marked_chain import budget
from a26_marked import check
from a26_marked_flat import reroot
from a26_marked_prices import hierarchy
from a27_marked import profiles,reduce_profile

A26=(1035,813,504,177,1665,2205)
PANEL=(504,1491,807,657)


def witnesses(panel,r):
    n,k,forces,edges,offers,q,ids,bans=panel.menu(r)
    hist=covers(panel.archive,r)[1]
    for choice,slack in hist:
        parts,volume,G,two,over,clashes=resolve(n,forces,edges,choice)
        quotes=pay(G,k,over,offers)
        check(slack==min(a for a,u in quotes),'changed flat certificate')
        if any(a<matching(clashes,u) for a,u in quotes):continue
        graph=reroot(parts,forces,two)
        def allowed(bit):
            return min(budget(tuple(z for z in graph if not z&(u|bit)),a)
                       for a,u in quotes if not u&bit)
        remaining=allowed(0)
        if remaining<0:continue
        check(remaining==0,'changed zero-slack stratum')
        caps={}
        tests={}
        for i,s in enumerate(ids):
            bit=1<<i
            if G&bit:continue
            cap=2+sum(bool(bit&z) for z in over)+allowed(bit)
            values=curve(parts,q[i])
            caps[s]=cap
            tests[s]=values[min(cap,len(values)-1)]
        nodes,mass=hierarchy(((1<<n)-1,edges,()),choice)
        check(mass==volume,'flat multiplicity')
        yield choice,nodes,{s:q[ids.index(s)]for s in caps},caps,tests


def flat(panel,r,engine):
    last=max(panel.meta[a]+len(panel.copies[a])-1 for a in panel.aliases[r])
    k=min(panel.meta[a] for a in panel.aliases[r])
    raw=[0]*7
    m=0
    for choice,nodes,q,caps,tests in witnesses(panel,r):
        m+=1
        sites=tuple(s for s in PANEL if s in caps)
        limits=tuple(caps[s]for s in sites)
        response=profiles(engine,[q[s]for s in sites],limits,{choice:nodes})[choice]
        terms=tuple((caps[s],q[s][-1])for s in sites)
        joint=sum(w for _,_,w in reduce_profile(response,limits,terms))
        prior=min(tests[s]for s in A26 if s in tests)
        single=min(tests.values())
        after=min(single,joint)
        for j,v in enumerate((prior,single,single,after,after,after,after)):raw[j]+=v
        print(*r,sites,limits,*[f'{x:.5e}'for x in (prior,single,after)],flush=True)
    check(m==2,'missing flat survivors')
    return (*r,m,0,0,0,0,0,m,','.join(map(str,PANEL))),[
        (*r,k,j,*(raw if not j else [0]*7))for j in range(last-k+1)]
