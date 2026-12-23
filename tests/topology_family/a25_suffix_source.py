"""Optional extraction from the frozen Strassen A17 reader. Ordinary replay uses the archived menus."""
import argparse
import json
import os
from pathlib import Path
from random import Random
import sys
from a19_repack import check, pin


def run(root, data, reader):
    check(__debug__,'enable Python assertions for the historical reader')
    path = reader/'artifacts/campaign41/meta.json'
    pin(path,'1c0e056155976d0005082db37256c802a74657f5aea3624927b95af4b054f970')
    pin(reader/'composition/metasearch_pilot.py','6d0c4903e9be9f50df19b94f63861a208f7eb06ed250e7cc2ebcd82b3f5d92ba')
    sys.path.insert(0,str(reader))
    os.environ['PHYLO_RESULTS'] = str(data)
    os.environ['OGI_PHYLO'] = str(Path(__file__).resolve().parents[2])
    from composition import metasearch_pilot as m
    old = {(a,b):(j,d,n) for a,b,j,d,n in json.loads(path.read_text())['samples']}
    seen = set()
    pool = []
    def visit(tag,mode,box,digits,start,states,ban,labels,n,index,truth):
        seen.add(tuple(sorted(digits)))
        forbidden = [u for u in range(64) if start | sum(v for i,v in enumerate(digits) if not u>>i&1) in ban]
        pool.append([tag,mode,box,forbidden,states[start],[states[v] for v in digits],labels,n,index,
                     (truth & -truth).bit_length()])
    sources = []
    m.project(visit,lambda *a: sources.append(a))
    for tag in ('held','extra'):
        for mode,box,kids,states,ban,labels,n in sources:
            if tag=='held' and (mode,box) not in old:
                continue
            rng = Random((41000 if tag=='held' else 2501000)+box)
            for j in range(512):
                order = sorted(kids)
                rng.shuffle(order)
                if tag=='held' and j!=old[mode,box][0]:
                    continue
                digits = order[:6]
                if tuple(sorted(digits)) in seen:
                    continue
                start = order[-1]
                v = states[start]
                for h in order[-2:5:-1]:
                    start |= h
                    if start in ban:
                        break
                    v = m.join(v,states[h])
                else:
                    actual = {**states,start:v}
                    truth,legal = m.enumerate_bank(start,digits,actual,ban,labels,n)
                    if tag=='held':
                        check(old.pop((mode,box))==(j,digits,legal),'changed held choice')
                    visit(tag,mode,box,digits,start,actual,ban,labels,n,0,truth)
                    break
    check(not old,'unvisited held menu')
    (root/'suffix.json').write_text(json.dumps(pool,separators=(',',':'))+'\n')
    print(len(pool),'physical menus')


if __name__=='__main__':
    p = argparse.ArgumentParser(description=__doc__)
    for name in ('root','data','reader'):
        p.add_argument(name,type=Path)
    args = p.parse_args()
    run(args.root,args.data,args.reader)
