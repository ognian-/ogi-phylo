"""Small hierarchy census, partial assignments and rejection regressions."""
from argparse import ArgumentParser
from itertools import product
from pathlib import Path
from tempfile import TemporaryDirectory

from optimal import check
from s31_census import save
from s32_separator_cases import Case,data
from s32_separator_mass import sum_mass
from s32_separators import Compiler,Unsupported
from s33_separator_oracle import anatomy,preprocess,signed
from s33_separator_panel import encode,shapes
from s33_separator_run import execute,parse


def flags(force,forbid):
    return [v for op,items in (("--present",force),("--absent",forbid))
            for m in sorted(items) for v in (op,f"{m:x}")]


def code(items):
    return ",".join(map(str,items)) or "-"


def census(tool,file):
    # All rooted unlabeled shapes, one deterministic labeled representative
    # per shape, then all labeled choices of strong/weak edges on it.
    for m in range(1,6):
        forms=list(shapes(m))
        check(len(forms)==(1,1,2,4,9)[m-1],"shape count")
        for parents in forms:
            for strength in product((1,2),repeat=m-1):
                z=Case("tiny",data(parents,strength))
                file.write_text(encode(z))
                shape=anatomy(z.rows,z.signal)
                edge,marks=shape[:2]
                dna=preprocess(z.rows)
                score,total,support,hist,_=sum_mass(z.rows,z.signal,track=True)
                check(score==shape[-1] and len(hist)==2**strength.count(1),"missing patterns")
                agreement,second=signed(shape)
                check(total==agreement and support==second,"signed/S32 mismatch")
                raw=execute(tool,file,"--tree","0")
                *_,pivot,remote,both=parse(raw,shape,total,support,[0],dna,"free")
                absent=free=visits=0
                for selected,weight in sorted(hist.items()):
                    shown=set(selected)
                    missing=set(marks)-shown
                    conditional=execute(tool,file,*flags(shown,missing),"--tree",str(weight-1))
                    expected={k:(weight if k in shown else 0) for k in marks}
                    parse(conditional,shape,weight,expected,[weight-1],dna,"free")
                    tree=conditional.splitlines()[-1].split()[2]
                    actual={int(mask,16) for mask in tree.split(b",")}
                    check(actual&set(marks)==shown,"wrong displayed set")
                    if all(marks[k]>1 for k in shown):
                        absent=weight
                    if not missing:
                        free=weight
                    visits+=weight
                check(visits==total and min(free,absent)>0,"incomplete partition")
                yield (m,code(parents),code(strength),score,total,len(hist),free,absent,pivot,remote,both)


def load(out,name):
    f=out/"inputs"/(name+".txt")
    col,*rows=f.read_text().split()
    return f,Case(name,tuple(rows),int(col))


def constraints(out,tool):
    for name in ("star","crown-4","offset-4","offset-16","crown-16","vary-8","changed",
                 "ports-8","binary-32","comb-16"):
        file,z=load(out,name)
        shape=anatomy(z.rows,z.signal)
        marks=shape[1]
        weak=sorted(m for m in marks if marks[m]==1)
        dna=preprocess(z.rows)
        tests=[("one-in",weak[:1],[]),("one-out",[],weak[:1]),
               ("joint",weak[:1],weak[1:2]),("fragment",weak[::4],weak[1::4])]
        if name=="ports-8":
            tests.append(("eight-ports",[m for m in weak if m.bit_count()==2],
                          [m for m in weak if m.bit_count()!=2]))
        baseline,_=signed(shape)
        split=0
        for label,force,forbid in tests:
            total,support=signed(shape,force,forbid)
            if label in ("one-in","one-out"):
                split+=total
            check(0<total<baseline,"condition ineffective")
            qs=sorted({0,total//2,total-1})
            ask=flags(force,forbid)
            raw=execute(tool,file,*ask,*[v for q in qs for v in ("--tree",str(q))])
            parse(raw,shape,total,support,qs,dna,"free")
            for line in raw.splitlines()[-len(qs):]:
                masks={int(v,16) for v in line.split()[-1].split(b",")}
                check(set(force)<=masks and not set(forbid)&masks,"wrong query answer")
            text=lambda a:code(f"{m:x}" for m in sorted(a))
            yield name,label,text(force),text(forbid),total,len(qs)
        check(split==baseline,"partition does not cover")
    file,z=load(out,"strong-2")
    shape=anatomy(z.rows,z.signal)
    raw=execute(tool,file,"--absent","70")
    parse(raw,shape,0,dict.fromkeys(shape[1],0),[],preprocess(z.rows),"free")
    yield z.name,"impossible","-","70",0,0


def invalid(tool,temp):
    for name,bad,error in (
        ("nonbinary",("A","C","G"),"nonbinary active column"),
        ("incomplete",("A","C","N"),"incomplete DNA"),
        ("ragged",("AC","CA","C"),"incomplete DNA"),
        ("crossing",("AAA","ACA","CCC","AAC"),"crossing markers"),
        ("one-color",("AA","CC","CC","AA"),"missing bag color"),
        ("too-many",("A",)+("C","A")*1025,"tip limit"),
        ("too-wide",tuple(x*4097 for x in "ACA"),"site limit or signal absent")):
        temp.write_text(encode(Case("bad",bad)))
        yield name,"native",execute(tool,temp,expect=error)
    temp.write_text(encode(Case("twin",data([0]))))
    for name,args,error in (
        ("rank-too-large",["--tree","6"],"index out of range"),
        ("rank-negative",["--tree","-1"],"bad integer"),
        ("invalid-tree",["--rank","3,6,f"],"nonbinary tree"),
        ("suboptimal",["--rank","3,7,f"],"no legal signal change"),
        ("duplicate",["--rank","c,c,f"],"duplicate clade"),
        ("nonmarker",["--present","7"],"unrecognized marker constraint"),
        ("contradiction",["--present","c","--absent","c"],"duplicate marker"),
        ("cell-limit",["--cap","9"],"cell limit"),
        ("expand-limit",["--all","5"],"enumeration limit")):
        yield name,"native",execute(tool,temp,*args,expect=error)
    # First degree-four junctions exceed the explicit S32 pivot limit.
    for name,parents in (("crown-4",[0]*4),("offset-4",[0,1,1,1])):
        try:
            Compiler(data(parents))
        except Unsupported as exc:
            check(str(exc)=="large pivot","unexpected S32 refusal")
            yield name,"S32",str(exc)
        else:
            raise RuntimeError("expected S32 refusal")


def run(tool,out):
    with TemporaryDirectory() as root:
        f=Path(root)/"case.txt"
        save(out/"s33-separator-min.tsv","bags parents copies score trees patterns separated "
             "all_weak_absent entry0_top entry0_remote entry_both",census(tool,f))
        save(out/"s33-separator-invalid.tsv","test solver reason",invalid(tool,f))
    save(out/"s33-separator-conditions.tsv","case test present absent trees ranks",constraints(out,tool))


if __name__=="__main__":
    cli=ArgumentParser(description=__doc__)
    cli.add_argument("out",type=Path)
    cli.add_argument("tool",type=Path)
    args=cli.parse_args()
    run(args.tool,args.out)
