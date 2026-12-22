"""Read back saved physical derivations and all three charged placements."""
from pathlib import Path
from sys import argv
from collections import Counter, defaultdict

from b20_distance_report import check, emit, records


def verify(obs, grammar, out):
    line, *tips = obs.read_text().splitlines()
    n, width = map(int, line.split())
    weights = int('1'*width, 16)
    tips = [int(s[::-1],16) for s in tips]
    check(n==297 and len(tips)==n+1,'incorrect tip count')
    names = []
    with grammar.open('rb') as stream:
        next(stream)
        for line in stream:
            i, name, _ = line.split(b'\t',2)
            check(int(i)==len(names),'bad named chart')
            names.append(int(name,16))
    available = set(names)
    wanted = defaultdict(set)
    used = {}
    tally = Counter()

    def join(a,b):
        x,y = a[1],b[1]
        both = x & y
        change = ~(both | both>>1 | both>>2 | both>>3) & weights
        check(not a[0]&b[0], 'overlapping subtrees')
        return (a[0]|b[0], both | (change*15 & (x|y)), a[2]+b[2]+change.bit_count())

    def cost(row):
        return row[2]+(~(row[1]&tips[0] | (row[1]&tips[0])>>1 |
                        (row[1]&tips[0])>>2 | (row[1]&tips[0])>>3)&weights).bit_count()

    for panel in ('long','joint'):
        for row in records(out/(panel+'-paths.tsv')):
            index=int(row['trial'])
            start=row['start']
            if panel=='joint':
                check(start==used[index],'changed start for bridge')
            else:
                check(index==len(used),'start order')
                used[index]=start
            preorder=iter(map(int,start.split(',')))
            parent,children,body=[],[],[]

            def subtree():
                state=next(preorder)
                m=names[state]
                if m.bit_count()==1:
                    value=m,tips[m.bit_length()],0
                    edges=[]
                else:
                    a,x=subtree()
                    b,y=subtree()
                    wanted[state].add((a,b))
                    value=join(body[x],body[y])
                    check(m==value[0],'wrong named decomposition')
                    edges=[x,y]
                v=len(body)
                for t in edges:
                    parent[t]=v
                body.append(value)
                children.append(edges)
                parent.append(-1)
                return state,v

            _,root=subtree()
            check(next(preorder,None) is None and len(body)==593 and body[root][0].bit_count()==297 and
                  cost(body[root])==629,'wrong start')
            prices=[]
            for step in (1,2,3):
                x,side=divmod(int(row['step'+str(step)]),2)
                p=parent[x]
                check(p>=0 and children[x],'invalid pivot')
                other=int(children[p][0]==x)
                v=children[x][side]
                w=children[p][other]
                children[p][other],children[x][side]=v,w
                parent[v],parent[w]=p,x
                while x!=-1:
                    a,b=children[x]
                    body[x]=join(body[a],body[b])
                    x=parent[x]
                score=cost(body[root])
                prices.append(score)
                check(score==int(row['price'+str(step)]),'incorrect physical score')
                absent=sum(v[0] not in available for v in body)
                check(absent==int(row['missing'+str(step)])<=step,'invalid missing count')
            tally[(panel,*prices)] += 1
    # Second pass only materializes production lists that were used.
    with grammar.open('rb') as stream:
        next(stream)
        for i,line in enumerate(stream):
            if i not in wanted:
                continue
            arcs=line.rstrip().split(b'\t',3)[3]
            allowed={tuple(map(int,arc.split(b'/'))) for arc in arcs.split(b',')}
            check(wanted.pop(i)<=allowed,'start outside grammar')
    check(not wanted and len(used)==4096,'incomplete start verification')
    emit(out/'prices.tsv',[dict(panel=k[0], first=k[1], second=k[2], third=k[3], paths=v)
                           for k,v in sorted(tally.items())])


if __name__=='__main__':
    verify(*(Path(v) for v in argv[1:]))
