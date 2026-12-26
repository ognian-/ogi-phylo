"""Condition seven new left keys, including a large interior junction."""
from collections import Counter
from functools import reduce
from math import prod
from operator import and_
from pathlib import Path
from unittest.mock import patch
import sys
import a35_d6_star as star
import a36_d6 as prior
import a37_d6_report as parent
from a26_marked import check,key,read,table
from a35_d6 import premises,terms,PANEL
from a37_d6 import previous as previous37,compile_large
from c37_sources import verify
from c38_sources import A37

FOCUS={296:'2222222222222',25:'2222232222222',117:'2222232222121',
       13:'2222222221122',174:'2122222222221',3:'2212222222222',154:'2122232222221'}
FULL={296:1463,25:74,117:633,13:40,174:872,3:15,154:823}
ROOM={296:2,25:3,117:1,13:1,174:4,3:1,154:1}
BANKS={name:{k:(word,ROOM[k]-j)for k,word in FOCUS.items()}
       for name,j in [('narrow',1),('full',0)]}
TASKS=('k296','k25','k117','remaining','expanded')


def previous(data):
    verify(data,A37,37,{'d6'})
    bank,_,saved=previous37(data)
    earlier=data/A37/'d6'
    for z in read(earlier,'d6-rows.tsv'):
        tag=key(z),int(z['rank'])
        check(saved.get(tag,int(z['previous']))==int(z['previous']),'old row identity')
        saved[tag]=int(z['expanded'])
    leaders=[(int(z['measured_key']),int(z['full_key']))for z in read(earlier,'d6-next.tsv')
             if z['panel']=='left']
    check(leaders[:len(FULL)]==list(FULL.items()),'stale priority')
    return bank,earlier,saved


def requirements(five,q):
    # To complete without another change at site j, the inner root,
    # every remaining tip and the opposite must share a color. If the
    # exterior alone disagrees, lower the allowance by one and make
    # the fictitious opposite neutral. No prepaid shift to undo later.
    cap,opposite,room=q
    exterior=reduce(and_,five,star.pack(2,opposite))
    common=tuple((exterior>>(2*j))&3 for j in range(len(cap)))
    inner=tuple(a-int(not b)for a,b in zip(cap,common,strict=True))
    check(min(inner)>=0,'inner threshold')
    return inner,tuple(b or 3 for b in common),room


def nested(p,infos,reverse):
    pairs=sorted({(t.r,t.x)for t in terms(p,True)if t.measured==296 and t.previous})
    groups={}
    for r,x in pairs:
        info=infos[r]
        nodes,total=star.hierarchy(info[-1][0],x)
        degree,tips,children=nodes[-1]
        check((degree,len(tips),children,nodes[-2][0])==(6,5,(len(nodes)-2,),18),
              'unrecognized interior')
        scale=prod(range(1,2*degree-2,2))
        check(total%scale==0,'interior volume')
        with patch.object(star,'hierarchy',return_value=(nodes[:-1],total//scale)):
            volume,probe=star.exact_children(info,0,x,PANEL,reverse)
        columns=[info[4][info[2].index(s)]for s in PANEL]
        masks=[star.pack(2,row)for row in zip(*columns,strict=True)]
        five=tuple(sorted(masks[i]for i in tips))
        groups.setdefault((total,volume,tuple(probe),five),set()).add((r,x))
    check(groups,'missing nested key')
    return groups


def plans(groups,chosen,inner=None):
    cap,room=chosen[296]
    top=tuple(map(int,cap)),star.DEFAULT_OPPOSITE,room
    for i,((total,volume,probe,five),pairs)in enumerate(groups.items()):
        q=requirements(five,top)
        if inner is None:
            yield 296,i,volume,probe,pairs,q
        else:
            key=min(pairs)
            k,j,previous_q,hist=inner[key]
            check((k,j,previous_q)==(296,i,q)and all(inner[a]==inner[key]for a in pairs),
                  'wrong interior reply')
            outer=Counter()
            for (root,score),count in sorted(hist.items()):
                outer[tuple(sorted((*five,root))),score]+=count
            check(sum(outer.values())*945<=total,'outer volume')
            yield 296,i,total,tuple(sorted(outer.items())),pairs,top


def run(data,build,dest,reverse):
    previous(data)
    compile_large(build)
    p,infos=premises(data)
    groups=nested(p,infos,reverse)
    for name,q in BANKS.items():
        folder=dest/name
        child=folder/'child'
        with patch.dict(prior.QUERIES,q,clear=True):
            with patch.object(prior,'inventory',return_value=list(plans(groups,q))):
                prior.solve(data,build,child,q,reverse)
                inner=prior.collect(data,child,child,q,reverse)
            outer=list(plans(groups,q,inner))
            outer.extend(prior.inventory(p,infos,[k for k in q if k!=296],reverse))
            with patch.object(prior,'inventory',return_value=outer):
                prior.solve(data,build,folder,q,reverse)
    def collect(data,source,folder,q,replay):
        check(replay==reverse,'inconsistent traversal')
        with patch.object(prior,'inventory',return_value=list(plans(groups,q))):
            inner=prior.collect(data,source/'child',folder/'child',q,replay)
        outer=list(plans(groups,q,inner))
        outer.extend(prior.inventory(p,infos,[k for k in q if k!=296],replay))
        with patch.object(prior,'inventory',return_value=outer):
            return prior.collect(data,source,folder,q,replay)
    with patch.object(parent,'collect',collect):
        parent.process(data,build,dest,dest,reverse,previous,BANKS,TASKS)


def compare(src,replayed):
    from c37_debits import reverse
    reverse(src,replayed)
    reverse(src,replayed,('narrow/child','full/child'))
    for tag in ('input','cells'):
        files={f.relative_to(src)for f in src.rglob(tag)}
        check(files and files=={f.relative_to(replayed)for f in replayed.rglob(tag)},'lost junction')
        for f in files:
            check((src/f).read_bytes()==(replayed/f).read_bytes(),'changed cell histogram')


if __name__=='__main__':
    data,build,dest=map(Path,sys.argv[1:4])
    check(sys.argv[4]in ('fit','reverse'),'mode')
    run(data,build,dest,sys.argv[4]=='reverse')
    if sys.argv[4]=='reverse':compare(Path(sys.argv[5]),dest)
