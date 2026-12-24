"""Direct queries across the omitted component, partial locks and prior controls."""
from hashlib import sha256
from math import prod
from pathlib import Path
import sys

from optimal import check
from s33_separator_oracle import D
from s34_separator_lab import Lab,Panel,checked,source,table,tree_key,parse_tree


def prior(lab,name):
    key=f"s33-separator-{name}.tsv"
    return table(checked(source(lab.root)/key,key))


def unrestricted(lab,make):
    for old in prior(lab,"counts"):
        name=old["case"]
        if name.startswith(("crown-","offset-")) and int(name.split("-")[1])>64:
            continue
        z=make(name)
        key=f"records/{name}-free.tsv"
        with checked(source(lab.root)/key,key).open() as f:
            next(f)
            expected={}
            for _ in z.marks:
                tag,m,w,h,_=next(f).split()
                check(tag=="support" and z.marks[int(m,16)]==int(w),"different S33 graph")
                expected[int(m,16)]=int(h)
        r=lab.run(z,"free",archive=True)
        check(r.total==int(old["trees"]) and r.supports==expected,"old unrestricted")
        yield (name,z.n,len(z.marks)+1,r.attempts,r.ranges,r.loose,r.largest,
               r.cells,r.adds,len(r.trees),len(str(r.total)),r.digest)


def all_hidden(z,v):
    # Edge into v. The two sides of the physical signal edge have
    # respectively a+1 and b+1 local units at pivot and a,b off-pivot.
    check(len(z.weak)==len(z.edge)-1 and v and z.edge[v],"need a nonempty all-unit hierarchy")
    aa=[];bb=[]
    for i,group in enumerate(z.own):
        aa.append(len(group[0])+len(z.below[i]))
        bb.append(len(group[1])+len(z.below[i])-int(i==0))
    f=[(2*a-1)*(2*b-1) for a,b in zip(aa,bb,strict=True)]
    p=prod(D[a]*D[b] for a,b in zip(aa,bb,strict=True))
    u,=[i for i,kids in enumerate(z.below) if v in kids]
    outside=[i for i,x in enumerate(z.domains) if x & ~z.edge[v]]
    total=p*(1+sum(x-1 for x in f))
    clade=p*(sum(f[i]-1 for i in outside)+2*aa[v]-1)
    rule=p*(2*aa[u]+2*aa[v]-3)
    check(0<rule<=clade<=total,"bad closed form")
    return total,clade,rule


def center(z,eligible):
    return min(eligible,key=lambda i:(abs(z.edge[i].bit_count()*2-z.n),i))


def full(lab,make):
    old={r["case"]:int(r["all_weak_absent"]) for r in prior(lab,"counts")}
    examples=["twin","remote","repeat","chain","asymmetric","fork","branch-copy",
              "permuted","path-6","path-30","two-hubs","ports-8","balanced","radial-10",
              "limit-4"]
    examples.extend(f"{family}-{n}" for family,steps in
                    (("binary",(8,16,32,64,128,256,512,1024)),
                     ("crown",(4,16,64,256,1023)),("offset",(4,16,64,256,1023))) for n in steps)
    examples.append("long-1024")
    for name in examples:
        z=make(name)
        v=center(z,range(1,len(z.edge)))
        a=z.sigma&z.edge[v];b=z.sigma^a
        expected=all_hidden(z,v)
        check(name not in old or expected[0]==old[name],"all-missing S33 mass")
        calls=(("sigma",z.sigma,0,[]),("side",a,0,["--hidden"]),("split",a,b,[]))
        for (label,x,y,extra),number in zip(calls,expected,strict=True):
            # In the original optimum set, the physical signal clade forces
            # every marker absent. The native sigma and split calls have no locks.
            signed,visits=z.calculate(x,y,absent=z.weak)
            sample=label=="split" or z.n<=512 or name.startswith(("long","binary"))
            r=lab.run(z,label,x,y,options_=extra,sample=sample,archive=True)
            check(signed==number==r.total and not any(r.supports.values()),"one-component mass")
            yield (name,z.n,len(z.edge),label,f"{z.edge[v]:x}",f"{x:x}",f"{y:x}",r.total,
                   visits,r.attempts,r.ranges,r.loose,r.cells,len(r.trees),r.digest)
        print(name,"all missing verified",flush=True)


def checks(lab,z,label,a,b,show,hide):
    mass,visits=z.calculate(a,b,present=show,absent=hide)
    r=lab.run(z,label,a,b,show=show,hide=hide,archive=True)
    check(mass==r.total,"signed conditional "+z.name+" "+label)
    # Differentiate selected coordinates by rerunning the signed sum,
    # including nontrivial supports where available.
    free=sorted(z.weak-show-hide,key=lambda m:(not (0<r.supports[m]<mass),m))
    targets=free if len(free)<=16 else free[:2]+free[-1:]
    nontrivial=0
    for m in targets:
        inside,_=z.calculate(a,b,present=show|{m},absent=hide)
        check(r.supports[m]==inside,"marker discrepancy")
        nontrivial+=0<inside<mass
    print(z.name,label,"joint support verified",flush=True)
    return (z.name,label,f"{a:x}",f"{b:x}",tree_key(sorted(show)) or "-",tree_key(sorted(hide)) or "-",
            mass,visits,r.attempts,r.ranges,r.cells,len(targets),nontrivial,len(r.trees),r.digest)


def conditions(lab,make):
    for name in ("path-3","path-12","path-30","balanced","ports-8","two-hubs",
                 "binary-32","binary-128","binary-1024","long-1024"):
        z=make(name)
        v=center(z,[i for i in range(1,len(z.edge)) if z.below[i]])
        w=z.below[v][0]
        a=z.sigma&z.edge[v]
        b=a&z.edge[w]
        # Hold a single proper exterior marker, preferring the smallest one.
        compatible=sorted(x for x in z.weak if x!=z.edge[v] and x&z.edge[v] in (0,z.edge[v]))
        show=set(compatible[:1])
        hide={z.edge[v]}
        yield checks(lab,z,"inside",a,0,set(),set())
        yield checks(lab,z,"branch",b,a^b,show,hide)
    for name in ("vary-4","vary-8","changed","mixed","internal","comb-64","wide-bag"):
        z=make(name)
        # Extract a valid physical feature far from the marker-only vocabulary.
        base=lab.run(z,"choose")
        tree=base.trees[base.total//2]
        children={}
        owner=[1<<i for i in range(z.n)]
        for m in tree:
            i=(m&-m).bit_length()-1
            children[m]=(owner[i],m^owner[i])
            owner[i]=m
        chosen=min((m for m in tree[:-1] if m not in z.marks),
                   key=lambda m:(abs(2*m.bit_count()-z.n),m))
        show=set(sorted(z.weak.intersection(tree))[:2])
        hide=set(sorted(z.weak-set(tree))[:2])
        for label,a,b in (("chosen",chosen,0),("pair",*children[chosen])):
            yield checks(lab,z,label,a,b,show,hide)
    z=make("ports-8")
    row,=[r for r in prior(lab,"conditions") if r["test"]=="eight-ports"]
    show=set(parse_tree(row["present"]))
    hide=set(parse_tree(row["absent"]))
    limit=lab.run(z,"eight",show=show,hide=hide)
    check(limit.total==int(row["trees"]),"ports reference")
    # Apply the same locks and ask a joint question that retains only some winners.
    yield checks(lab,z,"eight-ports",5,0,show,hide)
    z=make("strong-2")
    yield checks(lab,z,"zero",z.sigma,0,set(),set())
    yield checks(lab,z,"double",0,0,set(),{min(z.marks)})


def invalid(lab,make):
    for name,flags,reason in (
            ("twin","--clade 0","empty clade"),
            ("twin","--clade 10","bad query partition"),
            ("twin","--rule 3,2","bad query partition"),
            ("twin","--rule 1,0","empty daughter"),
            ("twin","--rule 1,2,4","bad hexadecimal mask"),
            ("twin","--clade 3 --rule 1,2","one query per index"),
            ("twin","--present 5","unrecognized marker constraint"),
            ("twin","--absent c --present c","duplicate marker"),
            ("twin","--hidden --present c","unrecognized marker constraint"),
            ("twin","--tree 6","index out of range"),
            ("twin","--clade 5 --rank 3,c,f","condition absent"),
            ("twin","--clade 9 --tree 0","index out of range"),
            ("twin","--rank 3,3,f","duplicate clade"),
            ("twin","--rank 3,5,f","nonbinary tree"),
            ("twin","--all 5","enumeration limit"),
            ("chain","--cap 1","range limit"),
            ("vary-16","--prefix --cap 1000","prefix limit"),
            ("limit-8","--ungrouped --cap 1000","range limit")):
        z=make(name)
        lab.execute(z,"invalid "+flags,flags.split(),expect=reason)
        yield name,flags,reason


if __name__=="__main__":
    out,root,tool=map(Path,sys.argv[1:])
    lab=Lab(tool,out,root,"large")
    def make(name):
        return Panel(out,root,name)
    lab.publish("invalid","case flags reason",invalid(lab,make))
    lab.publish("conditions","case test a b present absent trees signed attempts ranges prefixes "
                "checked nontrivial probes sha256",conditions(lab,make))
    lab.publish("junctions","case tips bags attempts ranges loose group prefixes additions probes "
                "digits sha256",unrestricted(lab,make))
    lab.publish("large","case tips bags query edge a b trees signed attempts ranges loose prefixes probes "
                "sha256",full(lab,make))
    lab.done()
