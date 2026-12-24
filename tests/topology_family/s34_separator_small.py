"""Audit all binary physical questions on controls allowing full enumeration."""
from collections import Counter
from hashlib import sha256
from pathlib import Path
import sys
from tempfile import TemporaryDirectory

from optimal import check
from s32_separator_exact import packed,native
from s32_separators import Compiler
from s33_separator_clades import questions
from s34_separator_lab import Lab,Panel,checked,source,tree_key,parse_tree,marked,options


def reference(lab,z):
    if z.n==10:
        methods=[]
        for method in ("direct","decompose"):
            key=f"native/{z.name}-{method}/grammar.tsv"
            methods.append(native(checked(source(lab.root)/key,key),z.n)[0])
        check(methods[0]==methods[1],"native reference agreement")
        packed_names=methods[0]
    else:
        packed_names=packed(Compiler(z.rows,z.signal).graph)
    names={tuple(sorted((p>>(i*z.n))&((1<<z.n)-1) for i in range(z.n-1))) for p in packed_names}
    check(len(names)==len(packed_names),"duplicate reference tree")
    return names


def census(z,names):
    count=Counter({(1<<j,0):len(names) for j in range(z.n)})
    for tree in names:
        root=[1<<i for i in range(z.n)]
        for m in tree:
            i=(m&-m).bit_length()-1
            a=root[i]
            b=m^a
            root[i]=m
            count[m,0]+=1
            count[min(a,b),max(a,b)]+=1
    return count


def batch(lab,z,label,names,expected,show,hide):
    tests=list(questions(z.n))
    flags=options(show=show,hide=hide)
    with TemporaryDirectory() as work:
        path=Path(work)/"questions"
        path.write_text("".join(f"{a:x} {b:x}\n" for a,b in tests))
        raw=lab.execute(z,label,["--batch",path,"--sample",*flags])
    aggregates=Counter()
    positives=Counter()
    totals=Counter()
    gaps=[]
    for (a,b),line in zip(tests,raw.decode().splitlines(),strict=True):
        x,y,c,n,t,h,g,w=line.split("\t")
        val=int(n)
        check((int(x,16),int(y,16),int(c),val)==(a,b,z.score,expected[a,b]),
              f"{z.name} {label} {line} wanted {expected[a,b]}")
        totals[bool(b)]+=1
        if b:
            aggregates[a|b]+=val
            if not val and min(expected[a,0],expected[b,0],expected[a|b,0])>0:
                gaps.append((a,b))
        if val:
            positives[bool(b)]+=1
            tree=parse_tree(w)
            check(tree in names,"sample not a reference winner")
            z.verify(tree,a,b,show,hide)
        else:
            check(w=="-","witness for empty intersection")
    check(all(expected[k,0]==n for k,n in aggregates.items()),"daughter marginal")
    check(totals[True]==(3**z.n-2*2**z.n+1)//2 and totals[False]==(1<<z.n)-1,
          "incomplete query coverage")
    return (z.name,label,z.n,z.score,len(names),totals[0],totals[1],positives[0],positives[1],
            len(gaps),sha256(raw).hexdigest()),gaps


def subfamily(lab,z,label,names,count,show,hide):
    for typ in ("clade","rule"):
        # Maximize retained mass among proper nonmarker clades or two internal daughters.
        choices=[(a,b) for a,b in count if (typ=="rule")==bool(b) and a.bit_count()>1 and
                 (b.bit_count()>1 if b else a not in z.marks and a.bit_count()<z.n)]
        if not choices:
            continue
        a,b=min(choices,key=lambda p:(-count[p],*p))
        wanted=sorted(t for t in names if marked(a,b)<=set(t))
        check(len(wanted)==count[a,b],"subfamily rule")
        # Give native rank independent names in lexicographic order, then ask for
        # all named decodes. Their actual order belongs to the compiled query.
        samples=wanted if len(wanted)<=1024 else wanted[::max(1,len(wanted)//128)]
        flags=["--rank",tree_key(samples[0])]
        for t in samples[1:]:
            flags.extend(("--rank",tree_key(t)))
        flags.extend(("--all",str(len(wanted))))
        rec=lab.run(z,label+"-"+typ,a,b,show=show,hide=hide,options_=flags,archive=True)
        check(rec.total==len(wanted) and sorted(rec.trees.values())==wanted and
              rec.supports=={m:sum(m in t for t in wanted) for m in z.marks},"wrong names or supports")
        # Rank requests precede the sample and the complete ordered decode.
        path=lab.out/lab.kind/f"{z.name}-{label}-{typ}.tsv"
        lines=path.read_text().splitlines()[len(z.edge):]
        check(len(lines)==len(samples)+min(3,rec.total)+rec.total and
              [parse_tree(line.split()[-1]) for line in lines[:len(samples)]]==samples and
              all(int(line.split()[1])==i for i,line in enumerate(lines[-rec.total:])),
              "incomplete external rank or decode")
        yield (z.name,label,typ,f"{a:x}",f"{b:x}",rec.total,len(samples),rec.ranges,rec.digest)


def run(lab):
    qs=[]
    sub=[]
    witness=[]
    for name in ("twin","remote","chain","three","singleton","asymmetric","repeat",
                 "fork","paired","mixed","internal","permuted","branch-copy","path-3","offset-4","crown-4"):
        z=Panel(lab.out,lab.root,name)
        base=reference(lab,z)
        choices=[("free",set(),set())]
        weak=sorted(z.weak)
        if name in ("chain","branch-copy","offset-4","mixed","crown-4"):
            choices.append(("hidden",set(),z.weak))
            choices.append(("partial",{weak[0]},{weak[-1]}))
        for label,show,hide in choices:
            names={t for t in base if show<=set(t) and not hide.intersection(t)}
            check(names,"empty reference control")
            count=census(z,names)
            row,gaps=batch(lab,z,label,names,count,show,hide)
            qs.append(row)
            if gaps:
                a,b=min(gaps,key=lambda p:((p[0]|p[1]).bit_count(),*p))
                proof=[]
                for x in (a,b,a|b):
                    w=min(t for t in names if x in t or x.bit_count()==1)
                    z.verify(w,show=show,hide=hide)
                    proof.extend((count[x,0],tree_key(w)))
                witness.append((name,label,f"{a:x}",f"{b:x}",f"{a|b:x}",*proof))
            sub.extend(subfamily(lab,z,label,names,count,show,hide))
            print(name,label,"queries",sum(row[5:7]),"verified",flush=True)
    lab.publish("queries","case lock tips score trees clades rules pos_clades pos_rules false_joins sha256",qs)
    lab.publish("names","case lock type a b names ranked ranges sha256",sub)
    lab.publish("witnesses","case lock a b union count_a tree_a count_b tree_b count_union tree_union",witness)


if __name__=="__main__":
    out,root,tool=map(Path,sys.argv[1:])
    lab=Lab(tool,out,root,"small")
    run(lab)
    lab.done()
