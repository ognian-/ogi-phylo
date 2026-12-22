"""Explain the held two-move contrast by exact site charges and sibling spans."""
from argparse import ArgumentParser
from pathlib import Path
from collections import Counter

from a15_founder import Experiment,check,nodes,parse,proper,table
from t18_founder_addresses import Shape,apply,trajectories
from t19_continue import motifs


def costs(e,node):
    by_site = Counter()
    for part in nodes(node):
        if part.left:
            sites=e.fitch.empty(part.left.profile & part.right.profile)
        elif part.mask==e.full:
            raise ValueError("unresolved")
        else:
            continue
        if part==node:
            extra=e.fitch.empty(part.profile & e.fitch.leaves[0])
            while extra:
                bit=extra & -extra
                by_site[len(e.columns)-(bit.bit_length()-1)//4]+=1
                extra-=bit
        while sites:
            bit=sites & -sites
            by_site[len(e.columns)-(bit.bit_length()-1)//4]+=1
            sites-=bit
    check(sum(by_site.values())==e.score(node),"site total")
    return by_site


def run(root,out,publish):
    e=Experiment(root)
    ranked,_=motifs(root)
    charges=[]
    detail=[]
    for name,seq in trajectories(out).items():
        t=e.read(parse(seq[-1]["clades"]))
        s=Shape(e,proper(t))
        for i,(a,b) in enumerate(ranked):
            if not (s.legal(a) and s.legal(b)):
                continue
            u,v=apply(e,t,a),apply(e,t,b)
            if not (Shape(e,proper(u)).legal(b) and Shape(e,proper(v)).legal(a)):
                continue
            w,r=apply(e,u,b),apply(e,v,a)
            x,l,h,y=[costs(e,node) for node in (t,u,v,w)]
            check(costs(e,r)==y,"reversed site mismatch")
            effects=Counter()
            for site in sorted(set(x)|set(l)|set(h)|set(y)):
                residual=y[site]-l[site]-h[site]+x[site]
                if residual or len({x[site],l[site],h[site],y[site]})>1:
                    effects[site]=residual
                    charges.append([name,i,site,x[site],l[site],h[site],y[site],residual])
            detail.append([name,i,e.score(t),e.score(u),e.score(v),e.score(w),int(w.key==r.key),
                           *(format(s.sister[m],"x") if m in s.sister else "-" for m in (a[0],a[1],b[0],b[1])),
                           ",".join(f"{pos}/{q}" for pos,q in sorted(effects.items()) if q) or "-"])
    table(out/"motif-context.tsv","lineage id source a b pair same a0 a1 b0 b1 interaction",detail)
    table(publish/"t19-motif-sites.tsv","lineage id site source a b pair interaction",charges)


if __name__=="__main__":
    cli=ArgumentParser(description=__doc__)
    for x in ("source","out","publish"):
        cli.add_argument(x,type=Path)
    opt=cli.parse_args()
    run(opt.source,opt.out,opt.publish)
