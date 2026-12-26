"""Compatible requirements with unbounded minimal joint failure.

There are k pairs of tips. One binary signal distinguishes the two in
each pair. Marker j distinguishes the suffix of pairs starting at j.
See S38 for the optimum and uniqueness proofs, including the stem.
"""
from pathlib import Path
import sys
from optimal import check
from s38_fitch import data, explicit, Hierarchy, records, save


def requirements(k):
    # A rule is the ordered-by-mask pair of its unordered daughters.
    a,b,c,d=(1<<i for i in range(2*k-4,2*k))
    return [(1<<(2*i),2<<(2*i)) for i in range(k-2)]+[(b,d),(a,b+c+d)]


def witness(k,omit):
    """-2 is the free optimum, -1 imposes every rule, 0..k-1 delete one."""
    a,b,c,d=range(2*k-4,2*k)
    if omit==-2:
        tail=((a,b),(c,d))
    elif omit==k-1:
        tail=((a,c),(b,d))
    elif omit==k-2:
        tail=(a,(b,(c,d)))
    else:
        tail=(a,(c,(b,d)))
    for i in reversed(range(k-2)):
        x,y=2*i,2*i+1
        tail=(y,(x,tail)) if i==omit else ((x,y),tail)
    return tail


def evaluate(rows,tree):
    """A and C are separate bitsets of possible letters, site 0 first."""
    k=len(rows[0])
    full=(1<<k)-1
    leaves=set()
    rules=set()
    def f(t):
        if type(t)==int:
            check(t not in leaves,'repeated name')
            leaves.add(t)
            c=sum(1<<j for j,x in enumerate(rows[1+t]) if x=='C')
            return 1<<t,full^c,c,0,0
        (x,a,b,h,g),(y,d,e,i,j)=map(f,t)
        rules.add((min(x,y),max(x,y)))
        ac,cc=a&d,b&e
        diff=full^(ac|cc)
        return (x|y,ac|(diff&(a|d)),cc|(diff&(b|e)),
                h+i+(diff&1),g+j+(diff>>1).bit_count())
    m,a,_,signal,markers=f(tree)
    check(m==(1<<(len(rows)-1))-1 and rows[0]=='A'*k,'physical support')
    return rules,signal,markers,int(not(a&1)),((full^a)>>1).bit_count()


def run(root,tool):
    ledger=[]
    for k in [*range(2,17),32,64,128]:
        rows=data(tuple(range(k-1)))
        check(len(set(rows))==2*k and rows[0]==rows[2],'distinct endpoints')
        rules=requirements(k)
        label=','.join('%x/%x'%r for r in rules)
        check(len({t for x,y in rules for t in (x,y,x+y)})==3*k,'adjacent requirements')
        # Literal support and the signed oracle are separate controls.
        z=Hierarchy(rows) if k<=12 else None
        if z:
            check(z.score==2*k-1,'signed optimum')
        names=explicit(tool,2*k,[z])[0] if k<=5 else None
        total,bill='-',0
        for omit in range(-2,k):
            ask=[] if omit==-2 else [r for i,r in enumerate(rules) if i!=omit]
            found,h,g,stem,other=evaluate(rows,witness(k,omit))
            check(set(ask)<=found and (omit<0 or rules[omit] not in found),'wrong witness')
            check(h+g+stem+other==2*k-1+int(omit==-1),'wrong cost')
            if omit==-1:
                check((h,g,stem,other)==(k-1,k,1,0),'tail orientation')
            clades={t for x,y in ask for t in (x,y,x+y) if t.bit_count()>1}
            if z:
                count,cost=z.joint(clades)
                bill+=cost
                if omit==-2:
                    total=count
                else:
                    check(count==int(omit>=0),'signed deletion')
            if names:
                physical=[t for t in names if clades.issubset(t)]
                key=tuple(sorted(x+y for x,y in found))
                check(len(physical)==count and (key in physical)==(omit!=-1),'literal deletion')
        if k in (4,5):
            [control]=[r for r in records(root/f's38-literal-{k}.tsv')
                       if r['lock']=='?'*(k-1) and r['rules']==label]
            check(int(control['family'])==total and control['joint']=='0' and
                  control['omit']==','.join(['1']*k),'missing search witness')
        ledger.append(dict(k=k,tips=2*k,sites=k,free=2*k-1,forced=2*k,
                           deletions=k,physical=k+2,optimal_family=total,
                           signed_queries=k+2 if z else 0,signed_visits=bill,
                           literal=int(names is not None),rules=label if k<=12 else '-'))
    save(root/'s38-ladder.tsv',ledger)


if __name__=='__main__':
    run(Path(sys.argv[1]),sys.argv[2])
