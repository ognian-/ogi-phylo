"""Joint W and score histograms for d6 at a selectable named stem.

An optional C++/GMP circuit evaluates the same signed polynomial as
a21_marked.exact. Edges are reoriented before constructing that circuit.
"""
from argparse import ArgumentParser
from collections import Counter
from pathlib import Path
from subprocess import Popen, PIPE
from a21_marked import ROOT, check, exact, f, pinned, table
from a22_marked_control import plans


def orient(side,terminal,n):
    if side>>terminal&1:
        side ^= (2<<n)-1
    return (side & ((1<<terminal)-1)) | ((side>>(terminal+1))<<terminal)


def samples(parts,edges,bans,queries,terminal,cap,engine):
    root, = parts
    n = root.bit_count()
    check(root==(1<<n)-1 and 0<=terminal<=n,'unsupported junction')
    sides = {orient(s,terminal,n):m for s,m in edges.items()}
    banned = {orient(s,terminal,n) for s in bans}
    check(len(sides)==len(edges) and len(banned)==len(bans) and
          not set(sides)&banned, 'alias at changed stem')
    qs = {}
    for site,q in queries.items():
        check(len(q)==n+1 and set(q)<={1,2,3}, 'invalid projection')
        x = tuple(c for j,c in enumerate(q) if j!=terminal)+(q[terminal],)
        qs.setdefault(x,[]).append(site)
    if engine is None:
        for x,names in qs.items():
            yield names,exact(parts,sides,x,banned,cap=cap)
        return
    with Popen([str(engine)],stdin=PIPE,stdout=PIPE,text=True) as proc:
        print(n,cap,len(sides)+len(banned),file=proc.stdin)
        for s in [*sides,*sorted(banned)]:
            print(s,sides.get(s,0),file=proc.stdin)
        proc.stdin.flush()
        width,nodes,branches = map(int,proc.stdout.readline().split())
        check(width==f(n).bit_length(),'wrong radix')
        print('circuit',terminal,len(sides),len(banned),nodes,branches,flush=True)
        for x,names in qs.items():
            red,blue = (sum(1<<j for j,y in enumerate(x[:-1]) if y==c) for c in (1,2))
            print(red,blue,x[-1],file=proc.stdin,flush=True)
            out = Counter()
            for s in range(cap+1):
                z = int(proc.stdout.readline())
                check(z>=0,'negative packed mass')
                w = 0
                while z:
                    out[s,w] = z&((1<<width)-1)
                    z >>= width
                    w += 1
            yield names,out
        proc.stdin.close()
        check(proc.wait()==0 and not proc.stdout.read(), 'unfinished circuit')


def produce(data,output,terminal,engine):
    base = pinned(data)
    output.mkdir(parents=True,exist_ok=True)
    names = []
    for b,c,name,parts,edges,bans,queries,row in plans(data,base):
        names.append((b,c,*name))
        if (b,c)!=name:
            continue
        n = int(row['degree'])+1
        check(max(parts).bit_length()==43,'unexpected skeleton')
        for legal in (1,0):
            found = {}
            for sites,scores in samples(parts,edges,bans if legal else (),
                                         {0:(1,)*44,**queries},terminal,4,engine):
                check(all(w<n or not v for (_,w),v in scores.items()), 'degree overflow')
                for i in sites:
                    found[i] = scores
                print('acquired',b,c,legal,*sites,flush=True)
            records = [(i,t,','.join(str(found[i][t,w]) for w in range(n)))
                       for i in [0,*queries] for t in range(5)]
            table(output/f'rows-{b}-{c}-{legal}.tsv','site score histogram',records)
    check(len(names)==6, 'missing inputs')
    table(output/'menus.tsv','box class source_box source_class',names)


if __name__ == '__main__':
    p = ArgumentParser(description=__doc__)
    p.add_argument('output', type=Path)
    p.add_argument('--terminal', type=int, default=36)
    p.add_argument('--engine',type=Path,help='optional compiled a22_marked_fast executable')
    p.add_argument('--data', type=Path, default=ROOT.parent/'ogi-phylo-results')
    a = p.parse_args()
    produce(a.data,a.output,a.terminal,a.engine)
