"""Construct and literally score six full box 107 exchange witnesses."""
from random import Random
from a24_joint_witness import evaluate,build
from a20_d2_once import setup,forbids
from a26_joint_profile import assignments,check,remodel,ACTIVE,DROPS,SWAPS
from a26_joint_response import load
from a15_d2_report import table
from pathlib import Path
from a26_joint_blockers import compatible
import sys

def witness(data,out):
    row, parent, groups = assignments(data,107,'124')
    changed,x_trigger = remodel(row,parent,DROPS[107]+ACTIVE[107],SWAPS[107],7)
    n,_,grants = setup(changed)[parent]
    children = dict(row['parts'])[parent]
    x_cut = sum(1<<j for j,t in enumerate(children)if t&x_trigger)
    grants[x_cut] = grants.get(x_cut,0) | 1<<len(changed['probes'])
    index = {s:1<<j for j,(s,m,c) in enumerate(changed['probes'])}
    flags = (1<<len(index),index[427],index[-1],index[424])
    marks = [m['mark'][1:]for m in groups]
    rng = Random(107)
    options = [sorted(forbids(n,*mark)) for mark in marks]
    forbidden_edges = set(options[0]+options[1])
    for j in (0,1):
        options[j] = sorted({q^(1<<k) for q in options[j] for k in range(n)}-forbidden_edges)
    targets = {(1,1,0,0),(0,0,1,1),(1,0,0,1),(0,1,1,0),(1,0,1,0),(0,1,0,1)}
    seen = {}
    raw = load(out,107,"124",1,2,"a-")
    for trial in range(400):
        chosen = set()
        goal = sorted(targets)[trial%len(targets)]
        forbidden = sum(t for t,x in zip(flags,goal)if not x)
        def eligible(c):
            return c not in forbidden_edges and not grants.get(c,0)&forbidden and all(compatible(c,x)for x in chosen)
        for t,x in zip(flags,goal):
            if x:
                allowed = [c for c in sorted(grants)if grants[c]&t and eligible(c)]
                if allowed:
                    chosen.add(rng.choice(allowed))
        for j in [0,1,2]:
            permitted = [c for c in options[j]if eligible(c)]
            if permitted:
                chosen.add(rng.choice(permitted))
        paid = 0
        for c in chosen:
            paid |= grants.get(c,0)
        for c in sorted(grants,key=lambda c:(-grants[c].bit_count(),rng.random())):
            if (paid & ~sum(flags)).bit_count() >=11:
                break
            if eligible(c):
                chosen.add(c)
                paid |= grants[c]
        tree = build(n,chosen,rng)
        paid,scores = evaluate(n,tree,marks,grants)
        bits = tuple(int(bool(paid & t)) for t in flags)
        c = (paid & ~sum(flags)).bit_count()
        if c==11 and scores==(2,2,1) and bits in targets and bits not in seen:
            check(raw[c,*bits,*scores]>0,'witness outside recovered histogram')
            x,y,r,s = bits
            sites = ','.join(str(i) for i,v in index.items() if v&paid and v not in flags)
            seen[bits] = (c,*bits,*scores,c+x*y+r*s,sites,str(tree).replace(' ',''))
            if len(seen)==len(targets):
                break
    check(set(seen)==targets,'missing exchange witnesses')
    table(out/'d2-witness.tsv','base X Y R S first second fourth corrected sites tree',
          [seen[k]for k in sorted(seen)])


if __name__=='__main__':
    witness(*map(Path,sys.argv[1:]))
