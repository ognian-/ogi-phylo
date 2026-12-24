"""Audit one-column skeletons, including supports, inverses and joint constraints."""
from argparse import ArgumentParser
from collections import Counter
from hashlib import sha256
from pathlib import Path
from random import Random

from campaign import table
from optimal import brute, check
from s31_guard import columns, fixtures
from s32_cores import OneSite, joint_index, skeletons
from s32_insert import masks
from u30_run import rows


def replay(ua,tips,tree,support=None):
    """Literal bottom-up Fitch. A tree consumes its children exactly once."""
    roots = {1<<i:{x} for i,x in enumerate(tips)}
    steps = 0
    if support is not None:
        support.update((x,) for x in roots)
    for m in tree:
        x,y = sorted(x for x in roots if x&m==x)
        check(x|y==m,"incomplete family")
        if support is not None:
            support.update([(m,),(x,y)])
        a,b = roots.pop(x),roots.pop(y)
        roots[m] = a&b or a|b
        steps += int(not a&b)
    check(list(roots)==[(1<<len(tips))-1],"incorrect root")
    return steps+int(ua not in roots[(1<<len(tips))-1])


def audit(f,ua,tips,ranks,truth=None):
    digest = sha256()
    observed = Counter()
    seen = set()
    for j in ranks:
        tree = f.unrank(j)
        check(f.rank(tree)==j and replay(ua,tips,tree,observed)==f.score,"bad tree")
        digest.update((str(tree)+"\n").encode())
        seen.add(tree)
    check(len(seen)==len(ranks),"duplicate")
    q = 0
    if truth is not None:
        check(seen==truth,"wrong physical winners")
        for xs in masks(len(tips)):
            got = f.support(*xs) if len(xs)==1 else f.rule(*xs)
            check(got==observed[xs],str((ua,tips,xs,got,observed[xs])))
            q += 1
        check(all(f.support(*k)==1 for k in truth),"nonunique witness")
    else:
        for j in (ranks[0],ranks[-1]):
            tree = f.unrank(j)
            check(f.support(*tree)==1 and f.support(tree[0])>=1,"missing rank")
            q += 2
    return q,digest.hexdigest()


def small(dest):
    rng = Random("S32/literal cores")
    data = []
    for n in range(2,7):
        shapes = sorted(set((s.count("A"),*sorted([s.count(x) for x in "CGT"],reverse=True))
                            for s in columns(n)))
        for shape in shapes:
            labels = rng.sample("ACGT",4)
            ua = labels[0]
            tips = list("".join(x*k for x,k in zip(labels,shape))[1:])
            rng.shuffle(tips)
            tips = "".join(tips)
            b,truth = brute(ua,tips)
            f = OneSite(ua,tips)
            check((b,len(truth))==(f.score,f.count),"small count")
            q,d = audit(f,ua,tips,range(f.count),truth)
            ranks = 0
            for mask in range(1,(1<<n)-1):
                if mask.bit_count()==1:
                    continue
                sub = f.section(mask)
                names = {t for t in truth if mask in t}
                check(sub.count==len(names),"section size")
                for j in range(sub.count):
                    t = sub.unrank(j)
                    check(t in names and sub.rank(t)==j,"bad conditioned rank")
                    check(sub.section(*t).unrank(0)==t,"chained condition")
                ranks += sub.count
            data.append((n,ua,tips,b,len(f.programs),f.count,q,ranks,d))
    table(dest/"s32-core-small.tsv","n ua tips score programs trees queries restricted digest",data)


def samples(f,rng):
    # Include the boundaries of every product, even tiny ones.
    indices = set()
    before = 0
    for _,_,size in f.programs:
        indices.update([before,before+size-1,before+rng.randrange(size)])
        before += size
    return sorted(indices)


def large(old,dest):
    rng = Random("S32/large cores")
    data = []
    sweep = rows(old/"s31-boundary.tsv")
    check(len(sweep)==237,"boundary loss")
    for z in [*sweep,dict(A=31,C=32,G=32,T=32),dict(A=0,C=63,G=63,T=1),
              dict(A=123,C=2,G=1,T=1)]:
        tips = "".join(x*int(z[x]) for x in "ACGT")
        f = OneSite("A",tips)
        if "trees" in z:
            check((f.score,f.count)==(int(z["score"]),int(z["trees"])),"independent DP")
        ranks = samples(f,rng)
        q,d = audit(f,"A",tips,ranks)
        data.append((len(tips),*(z[x] for x in "ACGT"),f.score,len(f.programs),
                     f.count,len(ranks),q,z.get("decompose","-"),d))
    table(dest/"s32-cores.tsv","n A C G T score programs trees ranks queries previous digest",data)


def sections(dest):
    rng = Random("S32/sections")
    extra = []
    for n in range(5,8):
        for j in range(30):
            # Two repeated non-ancestor states, copies with permuted
            # symbols and one or more binary constraints.
            col = list("ACCGGT"+"A"*(n-5))
            rng.shuffle(col)
            word = "".join(col)
            copy = word.translate(str.maketrans("ACGT","TAGC"))
            extra.append(("joint",n,[word,copy]+["".join(rng.choices("AC",k=n+1))
                                                 for _ in range(1+j%3)]))
    cases = []
    for j,(tag,n,cols) in enumerate([*fixtures(),*extra]):
        ua,*tips = map("".join,zip(*cols,strict=True))
        answer = joint_index(ua,tips)
        price = sum(len(set(x))-1 for x in cols)
        active = {tuple(sorted(tuple(i for i,s in enumerate(x) if s==c)
                              for c,nc in Counter(x).items() if nc>=2))
                  for x in cols if len(set(x))>2 and sum(nc>=2 for nc in Counter(x).values())>=2}
        check((answer is None)==(len(active)>1),"wrong joint scope")
        if answer is None:
            cases.append((j,tag,n,price,"-","outside","-"))
            continue
        best,winners = brute(ua,tips)
        expected = winners if price==best else set()
        check(price<=best and (answer.score,answer.count)==(price,len(expected)),"bad section")
        for i in range(answer.count):
            key = answer.unrank(i)
            check(key in expected and answer.rank(key)==i,"bad joint rank")
        cases.append((j,tag,n,price,best,"exact" if price==best else "empty",answer.count))
    table(dest/"sections.tsv","id group n floor optimum status trees",cases)
    summary = []
    for tag in sorted({z[1] for z in cases}):
        group = [z for z in cases if z[1]==tag]
        summary.append((tag,len(group),*(sum(z[5]==s for z in group) for s in
                       ("outside","empty","exact")),sum(int(z[6]) for z in group if z[5]=="exact")))
    table(dest/"s32-sections.tsv","group cases outside empty exact trees",summary)


def guards():
    check([len(skeletons(i)) for i in range(1,5)]==[1,1,4,31],"skeleton census")
    f = OneSite("A","ACCG")
    for cols,want in [(("AACC","ACAC"),(2,0)),(("ACCGGT","TGGAAC"),(6,35)),
                      (("AACCGG","ACACGG"),None)]:
        ua,*tips = map("".join,zip(*cols,strict=True))
        sub = joint_index(ua,tips)
        check((None if sub is None else (sub.score,sub.count))==want,"joint guard")
    for job in (lambda: f.support(3,0),lambda: f.rule(3,16),lambda: f.unrank(-1),lambda: f.unrank(f.count),lambda: f.rank((6,6,15)),
                lambda: f.rank((5,10,15)),lambda: f.rank((6,15)),lambda: f.rule(1,1),
                lambda: f.support(16),lambda: f.support(0),lambda: OneSite("T","NCG"),
                lambda: joint_index("AC",["AA","GG","A"])):
        try:
            job()
        except ValueError:
            continue
        raise AssertionError("invalid input accepted")


if __name__=="__main__":
    p = ArgumentParser(description=__doc__)
    p.add_argument("dest",type=Path)
    p.add_argument("old",type=Path)
    a = p.parse_args()
    guards()
    small(a.dest)
    large(a.old,a.dest)
    sections(a.dest)
