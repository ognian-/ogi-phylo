"""Release two observations for a common 1179, 574, 163-group triple on 91."""
from collections import Counter
import json

from a21_joint_profiles import local
from a21_joint_run import marked_tips,check
from a22_d2 import encode
from a24_d2 import PALETTE,text
from a25_joint_profile import simplify,direction
from a27_joint_profile import domain,transferred


def request(data,drops,swaps=(),banned=False):
    row,parent,g,_,_ = domain(data,91)
    n = len(dict(row['parts'])[parent])
    selected = [g[i]for i in (3,0,2)]
    def code(j):
        obs = tuple(local(*m['mark'][1:][::(-1 if k==0 else 1)],j)
                    for k,m in enumerate(selected))
        return min((sum(a!=b for a,b in zip(obs,p)),p) for p in PALETTE
                   if all(a==b or b==3 for a,b in zip(obs,p)))
    codes = [code(j)for j in range(n+1)]
    check(sum(v for v,p in codes)==2,'changed releases')
    marks = []
    for k,m in enumerate(selected):
        a,b = [sum(1<<j for j,(_,p)in enumerate(codes)if p[k]==x)for x in (1,2)]
        marks.append(dict(remove=m['remove'],mark=[parent,a,b]))
    marked_tips(row,marks)
    weights = tuple(len(m['remove'])for m in marks)
    check(weights==(1,1,4),'triple charges')
    changed = transferred(row,g,parent,drops,swaps)
    junction,earned = simplify(changed,marks)
    labels = [PALETTE.index(p)for _,p in codes]
    pivot = junction[1]
    labels[pivot],labels[n] = labels[n],labels[pivot]
    _,grants = encode(junction,None)
    if banned:
        from a27_joint_bans import augment
        grants = augment(data,row,changed,parent,junction,grants)
    return labels,grants,weights,earned,marks


def solve(data,out,tool,drops,h,swaps=()):
    labels,grants,weights,earned,_ = request(data,drops,swaps)
    tagged = request(data,drops,swaps,True)[1]
    for name,cuts in [('413',grants),('free',[]),('ban413',tagged)]:
        raw = text(labels,cuts,weights,h,192,mib=4550)
        counts,work = direction(tool,raw)
        hist = Counter()
        for (c,i,j,t),v in counts.items():
            if name!='free':
                c += sum(m for w,m in zip((i,j,t),earned)if w==1)
            hist[c,i,j,t] += v
        path = out/f'91-{name}-{h}.json'
        path.write_text(json.dumps([[*q,v]for q,v in sorted(hist.items())])+'\n')
        print(path.stem,work,flush=True)
