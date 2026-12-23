"""Transfer the all-directions crossing price to A25's live flat menus."""
from a17_marked_pilot import curve
from a25_marked_prices import covers,crossing,matching,pay,resolve
from a25_marked_chain import budget
from a26_marked import check


def outgoing(values):
    red=blue=0
    for a,b in values:
        red|=a
        blue|=b
    return red&~blue,blue&~red


def reroot(parts,forces,twice):
    below={1<<i:v for i,v in enumerate(forces[:-1])}
    for t,children in parts.items():
        below[t]=outgoing(below[u] for u in children)
    above={max(parts):forces[-1]}
    obligations=set()
    for t in reversed(parts):
        branch=parts[t]
        ports=[below[u] for u in branch]+[above[t]]
        obligations.update(crossing(ports,twice))
        for j,u in enumerate(branch):
            if u in parts:above[u]=outgoing(ports[:j]+ports[j+1:])
    return sorted(obligations)


def flat(panel,r):
    n,k,forces,edges,offers,q,ids,bans=panel.menu(r)
    hist=covers(panel.archive,r)[1]
    last=max(panel.meta[a]-k+len(panel.copies[a])-1 for a in panel.aliases[r])
    mass=[[0]*(last+1) for i in range(3)]
    passed=kept=0
    selected=[ids.index(z) for z in (1035,813,504,177,1665,2205) if z in ids]
    for choice,slack in hist:
        parts,volume,G,two,over,clashes=resolve(n,forces,edges,choice)
        quotes=pay(G,k,over,offers)
        check(slack==min(a for a,u in quotes),'changed flat certificate')
        if any(a<matching(clashes,u) for a,u in quotes):continue
        passed+=1
        graph=reroot(parts,forces,two)
        check(set(clashes)<=set(graph),'lost flat crossing')
        remaining=min(budget(tuple(z for z in graph if not z&u),a) for a,u in quotes)
        if remaining<0:continue
        kept+=1
        arms=[volume]*(last+1)
        for d in range(min(last,remaining)+1):mass[0][d]+=volume
        for offset,i in enumerate(selected):
            bit=1<<i
            if not G&bit:
                left=min(budget(tuple(z for z in graph if not z&(u|bit)),a)
                         for a,u in quotes if not u&bit)
                check(left>=remaining,'invalid reserved support')
                cap=2+sum(bool(bit&z) for z in over)+left
                values=curve(parts,q[i])
                for d in range(min(last,remaining)+1):
                    arms[d]=min(arms[d],values[min(cap-d,len(values)-1)])
            if offset==0:
                for d in range(min(last,remaining)+1):mass[1][d]+=arms[d]
        for d in range(min(last,remaining)+1):mass[2][d]+=arms[d]
    active=[]
    for a in panel.aliases[r]:
        old=panel.previous[a]
        prices=[min(old,panel.ways[a]*sum(copies*volume[panel.meta[a]+j-k]
                       for j,copies in enumerate(panel.copies[a]))) for volume in mass]
        active.append((*a,old,*prices))
    return (*r,len(hist),passed,kept,','.join(str(ids[i]) for i in selected)),active,[
        (*r,k,j,*values) for j,values in enumerate(zip(*mass,strict=True))]
