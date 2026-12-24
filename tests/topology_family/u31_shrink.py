"""Minimize a U31 reversal in the order of paid physical searches.

Retain the fixed ancestor. Delete tips or columns, preserve names' relative
order and restrict the original starting tree. No oracle guides deletion.
"""
from argparse import ArgumentParser
from pathlib import Path

from campaign import table
from optimal import check
from u29_region import encode, pair
from u30_oracle import decode
from u30_run import rows
from u31_oracle import stream
from u31_spr import search
from u31_windows import Local


def local(row, tips, sites):
    start = decode(row["start"],(1 << int(row["n"]))-1)
    def visit(t):
        if len(t) == 1:
            j = t[0].bit_length()-1
            return (1 << tips.index(j),) if j in tips else None
        a,b = map(visit,t[1:])
        if not (a and b):
            return a or b
        return pair(a,b)
    def select(x):
        return "".join(x[i] for i in sites)
    old = row["tips"].split(",")
    return Local(dict(region="shrink",panel="reversal",n=len(tips),width=len(sites),
                      tips=",".join(select(old[j]) for j in tips),above=select(row["above"]),
                      offset=0,start=encode(visit(start))))


def probe(r):
    a,x = search(r,"P",3)
    b,y = search(r,"PBGP",3)
    check(r.price(x) == a[-1] and r.price(y) == b[-1],"stale incumbent")
    return (int(b[1]<a[1] and b[-1]>a[-1]),a[1],b[1],a[-1],b[-1],
            a[0]+a[5],b[0]+b[5],encode(x),encode(y))


def run(root, out):
    src = next(z for z in rows(root/"synth/inputs.tsv") if z["region"]=="random-9-12")
    tips, sites = tuple(range(int(src["n"]))),tuple(range(int(src["width"])))
    stages, edits = [], []
    def label(xs):
        return ",".join(str(k+1) for k in xs)

    while True:
        r = local(src,tips,sites)
        response = probe(r)
        check(response[0],"lost reversal")
        print(len(tips),len(sites),*response[:7],flush=True)
        stages.append((len(stages),label(tips),label(sites),r,*response))
        candidates = []
        for axis, values in (("tip",tips),("site",sites)):
            if len(values) <= (3 if axis=="tip" else 1):
                continue
            for j in values:
                kept = tuple(x for x in values if x!=j)
                a,b = (kept,sites) if axis=="tip" else (tips,kept)
                result = probe(local(src,a,b))
                edits.append((len(stages)-1,axis,j+1,*result))
                if result[0]:
                    candidates.append((a,b))
        if not candidates:
            break
        tips,sites = candidates[0]
    # Label only after finishing deletion. Both proposed witnesses are
    # valid caps, and every restriction remains a named rooted problem.
    lines = []
    for j,_,_,r,_,_,_,x,y,*_ in stages:
        words = " ".join(format(v,"x") for v in (r.above,*r.tips.values()))
        lines.append(f"{j} {r.size} {r.width} {min(x,y)} {words}\n")
    report = []
    for stage, answer in zip(stages,stream(root/"centroid",lines),strict=True):
        j,a,b,r,*measurements = stage
        dna = str.maketrans("1248","ACGT")
        def text(mask):
            return format(mask,"x").translate(dna)
        report.append((j,a,b,text(r.above),",".join(map(text,r.tips.values())),
                       encode(r.start),r.score,*answer[:2],*measurements))
    columns = " preserves P PBGP P_SPR PBGP_SPR P_work PBGP_work P_tree PBGP_tree"
    table(out/"u31-shrink.tsv","step tips sites ua words start initial optimum count"+columns,report)
    table(out/"u31-edits.tsv","step axis index"+columns,edits)


if __name__ == "__main__":
    p = ArgumentParser(description=__doc__)
    p.add_argument("root", type=Path)
    p.add_argument("dest", type=Path)
    a = p.parse_args()
    run(a.root,a.dest)
