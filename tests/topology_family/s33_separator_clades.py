"""Full point-query comparisons for star clades and unordered daughter rules."""
from argparse import ArgumentParser
from hashlib import sha256
from pathlib import Path

from optimal import check
from s31_census import save
from s32_separator_cases import data
from s32_separator_exact import native
from s32_separators import Compiler
from s33_separator_oracle import D,prepare
from s33_separator_run import execute


def questions(n):
    if n<=10:
        masks=range(1,1<<n)
    else:
        masks=[1,3,5,9,12,15,51,85,126,255,1<<(n-1),3<<(n-2),(1<<n)-1]
    for mask in masks:
        yield mask,0
        if n>10 and mask.bit_count()>6:
            continue
        a=(mask-1)&mask
        while a:
            b=mask^a
            if a<b:
                yield a,b
            a=(a-1)&mask


def points(tool,out,name,d):
    file=out/"inputs"/(name+".txt")
    n=2*d+2
    prepare(n)
    if d<4:
        clades,rules=Compiler(data([0]*d)).graph.supports()
    elif d==4:
        _,clades,rules=native(out/"native"/"crown-4-direct"/"grammar.tsv",n)
    query=list(questions(n))
    feature={}
    incidences={}
    digest=sha256()
    for i in range(0,len(query),1024):
        selected=query[i:i+1024]
        args=[]
        for a,b in selected:
            args.extend(["--rule",f"{a:x},{b:x}"] if b else ["--clade",f"{a:x}"])
        result=execute(tool,file,*args).decode().splitlines()
        total=int(result[0].split()[2])
        for (a,b),line in zip(selected,result[d+1:],strict=True):
            tag,masks,amount=line.split("\t")
            number=int(amount)
            check(tag==("rule" if b else "clade") and 0<=number<=total,"bad feature")
            check(masks==(f"{a:x},{b:x}" if b else f"{a:x}"),"wrong parts")
            if n<=10:
                expected=rules[a|b,a,b] if b else clades[a]
                check(number==expected,f"feature mismatch {name} {line} expected {expected}")
            if b:
                incidences[a|b]=incidences.get(a|b,0)+number
            feature[a,b]=number
            digest.update((line+"\n").encode())
    check(all(feature[m,0]==v for m,v in incidences.items()),"daughter marginal")
    check(feature[1,0]==feature[(1<<n)-1,0]==total and feature[3,0]==D[d+1] and
          feature[9,0]==0 and feature[12,0]==feature[4,8],"star identities")
    with (out/"records"/f"{name}-free.tsv").open() as f:
        next(f)
        for _ in range(d):
            _,mask,_,shown,_=next(f).split()
            x=int(mask,16)
            if (x,0) in feature:
                check(feature[x,0]==int(shown),"marker identity")
    count=lambda rule,positive:sum(bool(b)==rule and (not positive or v>0) for (a,b),v in feature.items())
    print(name,len(query),"features checked",flush=True)
    return (name,n,int(n<=10),count(False,False),count(True,False),count(False,True),count(True,True),
            len(incidences),feature[3,0],feature[5,0],feature.get((5,80),"-"),digest.hexdigest())


if __name__=="__main__":
    cli=ArgumentParser(description=__doc__)
    cli.add_argument("out",type=Path)
    cli.add_argument("tool",type=Path)
    args=cli.parse_args()
    short=["twin","three","star"]
    tests=[(short[d-1] if d<=3 else f"crown-{d}",d) for d in (1,2,3,4,8,32,128,1023)]
    save(args.out/"s33-separator-clades.tsv","case tips complete clade_queries rule_queries "
         "positive_clades positive_rules marginal_identities clade_3 clade_5 rule_5_50 sha256",
         (points(args.tool,args.out,name,d) for name,d in tests))
    execute(args.tool,args.out/"inputs"/"offset-4.txt","--clade","3",expect="require unrestricted paired star")
    for args_,message in ((["--rule","3,2"],"invalid query parts"),
                          (["--rule","1,0"],"empty daughter"),
                          (["--clade","10"],"invalid query parts"),
                          (["--hidden","--clade","3"],"cannot combine star queries and conditions")):
        execute(args.tool,args.out/"inputs"/"twin.txt",*args_,expect=message)
