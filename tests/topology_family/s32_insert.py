"""Audit S32 insertion programs with literal scores and independent clade cylinders."""
from argparse import ArgumentParser
from collections import Counter
from hashlib import sha256
from itertools import combinations
from pathlib import Path
from random import Random
import subprocess

from campaign import table
from grammar import resolutions
from optimal import brute, check
from s31_guard import fixtures
from s31_insert import Insert
from s31_repair import double
from u30_run import rows


def call(tool,commands):
    p = subprocess.run([tool],input="".join(k+"\n" for k in commands),text=True,
                       stdout=subprocess.PIPE,check=True)
    data = p.stdout.splitlines()
    check(len(commands)==len(data),"lost input")
    return data


def family(ua,tips,leaf="auto"):
    return " ".join(("family",str(leaf),ua,*tips))


def members(tool,command,score,expected,extra=()):
    n = len(expected)
    suffix = "".join(f" {x:x}" for x in extra)
    commands = [command,*[f"unrank {i}"+suffix for i in range(n+1)]]
    first,*values = call(tool,commands)
    check(values.pop()=="none","rank overflow")
    names = {parse(x,score) for x in values}
    check(names==expected and len(names)==n,"named set mismatch "+command+suffix)
    inverse = ["rank "+x.split()[0]+suffix for x in values]
    result = call(tool,[command,*inverse])
    check(result[0]==first and result[1:]==list(map(str,range(n))),"bad inverse")
    return sha256("\n".join(values).encode()).hexdigest()


def parse(x,score):
    key,price = x.split()
    check(int(price)==score,"incorrect literal score")
    return tuple(int(k,16) for k in key.split(","))


def masks(n):
    for x in range(1,1<<n):
        yield (x,)
        y = (x-1)&x
        while y:
            if y<x^y:
                yield (y,x^y)
            y = (y-1)&x


def terms(xs):
    return set(xs) | {sum(xs)}


def query(xs):
    return ("support" if len(xs)==1 else "rule")+"".join(f" {x:x}" for x in xs)


def literal(tool,dest):
    records = []
    rng = Random("S32/literal")
    more = []
    for n in (5,6,7):
        for j in range(10):
            # One removable leaf. Reorder observations and colors.
            tips = list("A"*(n-4)+"CCCG")
            rng.shuffle(tips)
            mask = [i for i,x in enumerate(tips) if x=="C"]
            col = "A"+"".join(tips)
            marks = [col]
            for k in range(1,1+j%3):
                selected = set(mask[:k+1])
                if j%2:
                    selected.add(tips.index("G"))
                marks.append("A"+"".join("C" if i in selected else "A" for i in range(n)))
            more.append(("orders",n,marks))
    for j,(tag,n,cols) in enumerate([*fixtures(),*more]):
        ua,*tips = ["".join(w) for w in zip(*cols,strict=True)]
        score,exact = brute(ua,tips)
        floor = sum(len(set(z))-1 for z in cols)
        active = [z for z in cols if sum(k>1 for k in Counter(z).values())>=2]
        ok = [k for k in range(n) if score==floor and
              all(len(set(z[:1+k]+z[k+2:]))<=2 for z in active)]
        command = family(ua,tips)
        info,*directed = call(tool,[command,*[family(ua,tips,k) for k in range(n)]])
        for k,r in enumerate(directed):
            check((r!="unsupported")== (k in ok),"lost pivot "+command+str(k))
            if k in ok:
                check(r.split()[:4]==["family",str(k),str(score),str(len(exact))],str(("wrong pivot",j,n,cols,k,r,score,len(exact))))
        check(info==(directed[ok[0]] if ok else "unsupported"),"auto scan")
        if not ok:
            records.append((j,tag,n,score,len(exact),0,0,0,"-"))
            continue
        dig = members(tool,command,score,exact)
        xs = list(masks(n))
        # Include every nonempty cluster, the root and every possible
        # complete daughter rule, even ones with zero support.
        required = [(terms(x)-{1<<b for b in range(n)}) for x in xs]
        supports = Counter()
        for key in exact:
            current = set(key)
            for i,clades in enumerate(required):
                supports[i] += clades<=current
        data = call(tool,[command,*map(query,xs)])
        check(list(map(int,data[1:]))==[supports[i] for i in range(len(xs))],"support "+command)
        restricted = 0
        if n>2 and (tag=="orders" or j%113==0):
            focus = next((x for x in sorted(exact)[0] if x.bit_count()<n),0)
            sub = {k for k in exact if focus in k}
            members(tool,command,score,sub,(focus,))
            restricted = len(sub)
        records.append((j,tag,n,score,len(exact),len(ok),len(xs),restricted,dig))
    table(dest/"literal.tsv","id group n score trees pivots queries conditioned digest",records)
    summary = []
    for tag in sorted({z[1] for z in records}):
        group = [z for z in records if z[1]==tag]
        good = [z for z in group if z[5]]
        summary.append((tag,len(group),len(good),*(sum(z[i] for z in good) for i in (4,5,6,7))))
    table(dest/"s32-insert-small.tsv","group cases certified expanded pivots supports restricted",summary)
    print("verified insertion controls",len(records),flush=True)


def cylinder(n,a,required):
    # Independent inclusion/exclusion, counting every free refinement.
    c = ((1<<(n-1))-1)^((1<<(a-1))-1)
    g = 1<<(n-1)
    def ways(*extra):
        s = {m for m in set(extra)|required if 1<m.bit_count()<n}
        return resolutions(n,s)
    return ways(c)+ways(c|g)-ways(c,c|g)


def queries(n,a,rng):
    c = ((1<<(n-1))-1)^((1<<(a-1))-1)
    g = 1<<(n-1)
    full = 2*g-1
    if n<=7:
        yield from masks(n)
    else:
        yield from [(c,),(c|g,),(c,g),(c,full^c),(full^c^g,c|g),(g,),(full,)]
        for region in (c,full^c^g,full):
            for _ in range(8):
                x = rng.getrandbits(n)&region
                if x and x!=region:
                    yield (x,)
                    yield (x,region^x)


def large(tool,dest,old):
    rng = Random("S32/scale")
    records,clocks = [],[]
    for z in rows(old/"s31-insert.tsv"):
        n,a,c = map(int,(z["n"],z["A_with_UA"],z["C"]))
        index = Insert(a,c)
        count = index.count
        command = family("A","A"*(a-1)+"C"*c+"G",n-1)
        check(count==int(z["trees"])==cylinder(n,a,set()),"formula")
        xs = list(queries(n,a,rng))
        ranks = list(range(count)) if n<=7 else sorted({0,count-1,*(
            rng.randrange(count) for _ in range(22))})
        answer = call(tool,[command,*map(query,xs),*[f"unrank {k}" for k in ranks],"time 64"])
        info = answer[0].split()
        check(info[:5]==["family",str(n-1),"2",str(count),str(2*n-3)],"insert price")
        expected = [cylinder(n,a,terms(x)) for x in xs]
        check(list(map(int,answer[1:1+len(xs)]))==expected,"wrong cylinder")
        values = answer[1+len(xs):-1]
        for k,row in zip(ranks,values,strict=True):
            check(index.unrank(k)==parse(row,2),"S31 order")
        values_sha = sha256("\n".join(values).encode()).hexdigest()
        records.append((n,a,c,count,z["required_masks"],info[5],info[4],len(ranks),len(xs),values_sha))
        clocks.append((n,a,c,*answer[-1].split()[1:]))
    table(dest/"s32-insert-scale.tsv","n a c trees required_masks hierarchy edges ranks queries digest",records)
    table(dest/"s32-insert-time.tsv","n a c trials compile_ns draw_ns score_ns inverse_ns checksum",clocks)


def sweep(tool,dest,old):
    output = []
    for z in rows(old/"s31-boundary.tsv"):
        tips = "".join(s*int(z[s]) for s in "ACGT")
        op = family("A",tips)
        info = call(tool,[op])[0]
        if info!="unsupported":
            check(info.split()[2:4]==[z["score"],z["trees"]],"shape "+tips)
            tip,edges = info.split()[1],info.split()[4]
        else:
            tip=edges="-"
        output.append((tips,z["score"],z["trees"],z["direct"],z["decompose"],tip,edges))
    table(dest/"s32-insert-boundary.tsv","tips score trees direct decompose leaf edges",output)


def malformed(tool):
    command = "family 3 A A C C G"
    tests = [command,"rank 6,9,f","rank 6,6,f","rank 5,a,f","support 0","rule 1 1",
             "support fffffffffff","unrank -1","unrank 5","unrank 0 5 6",
             "family auto AA CC CA AC","support","family 4 A A C C G","rank 6,9,f",
             "family auto A A G N","family auto A A A AA",command,"rule 6 8","support e 6",
             "unrank z 5 6","rank Z 5 6"]
    info = "family 3 2 5 5 5"
    check(call(tool,tests)==[info,"0","invalid","none","invalid","invalid","invalid",
          "invalid","none","none","unsupported","invalid","invalid","invalid","invalid",
          "invalid",info,"1","1","invalid","invalid"],"bad rejection path")


if __name__=="__main__":
    p = ArgumentParser(description=__doc__)
    for name in ("tool","dest","old"):
        p.add_argument(name,type=Path)
    a = p.parse_args()
    malformed(a.tool)
    sweep(a.tool,a.dest,a.old)
    large(a.tool,a.dest,a.old)
    literal(a.tool,a.dest)
