"""U38 Select with precommitted stopping times. Reprice by trimming a full 4Q trace."""
from hashlib import sha256
from heapq import heappop,heappush
from pathlib import Path
import sys
from unittest.mock import patch

from optimal import check
from u29_region import encode
from u30_oracle import decode
from u31_spr import regrafts
from u36_bills import run as bills
from u36_walk import policy as gate
import u37_walk
import u37_grade
import u37_old
from u37_steer import replay
from u38_frame import Frame,PREVIOUS

ARMS=('eight','filter','select','short1','short2','short4','first','second')
# 101 and 102 are instruction codes. Both allow up to four Q.
ROUTE=dict(select=18,short1=1,short2=2,short4=4,first=101,second=102)


def sequence(group,i):
    j=i%len(ARMS)
    return ARMS[j:]+ARMS[:j]


def policy(r,arm,entry):
    check(arm in ARMS,'unregistered policy')
    path,depth,route=gate(r,'select' if arm in ROUTE else arm,entry)
    return path,depth,0,ROUTE[arm] if route=='follow' else 0


follow=u37_walk.continuation


def continuation(label,r,code,paid,seed,scans,neighbors=regrafts):
    if code<=18:
        return follow(label,r,code,paid,seed,scans,neighbors)
    check(code in (101,102),'bad early stop')
    goal=max(r.lower,paid[seed]-(code-100))
    trace=[]
    heap=[]
    champion=seed
    initial=len(paid)
    cost=0

    def offer(t):
        draw=sha256(f'{label}/follow/{r.name}/{encode(t)}'.encode()).digest()
        heappush(heap,(paid[t],draw,t))

    for t in paid.keys()-{decode(z[4],r.all)for z in scans}:
        offer(t)
    while heap and paid[champion]>goal:
        score,_,v=heappop(heap)
        group=neighbors(v)
        fresh=group-paid.keys()
        refuse=cost+len(fresh)*r.size>4*r.quota
        if not refuse:
            for t in fresh:
                paid[t]=r.price(t)
                cost+=r.size
                if (paid[t],t)<(paid[champion],champion):
                    champion=t
                offer(t)
        trace.append((0,len(trace),encode(v),score,len(group),len(group)-len(fresh),len(fresh),
                      int(refuse),cost,encode(champion),paid[champion]))
        if refuse:
            break
    check(cost==(len(paid)-initial)*r.size<=4*r.quota and paid[champion]==min(paid.values()),
          'wrong paid stop')
    return champion,cost,trace


def truncate(label,r,code,paid,seed,scans,neighbors):
    if code<=18:
        return follow(label,r,code,paid,seed,scans,neighbors)
    start=paid[seed]
    all_paid=paid.copy()
    _,_,complete=follow(label,r,4,all_paid,seed,scans,neighbors)
    bought=0
    trace=[]
    champion=seed
    for line in complete:
        if start-paid[champion]>=code-100 or paid[champion]==r.lower:
            break
        if not line[7]:
            for v in neighbors(decode(line[2],r.all))-paid.keys():
                paid[v]=all_paid[v]
                bought+=r.size
        trace.append(line)
        champion=decode(line[9],r.all)
        check(line[8]==bought and paid[champion]==line[10],'changed fan price')
    return champion,bought,trace


def apply(*args):
    with patch.object(u37_walk,'continuation',continuation):
        u37_walk.transaction(*args,plan=policy)


def run(verb,build,data,root,*args):
    frame=Frame(data,PREVIOUS)
    if verb=='run':
        u37_walk.run(frame,build,root,args[0],*map(int,args[1:]),arrangement=sequence,apply=apply)
    elif verb=='grade':
        with patch.object(u37_grade,'continuation',truncate):
            u37_grade.process(frame,root,build,args[0],sequence,policy)
    elif verb=='old':
        u37_old.cross(build,data,root)
        with patch.object(u37_old,'continuation',truncate):
            u37_old.revisit(build,data,root,ARMS,policy)
    elif verb=='steer':
        replay(frame,root,root)
    elif verb=='bills':
        bills(root,Path(args[0]),'u38')
    else:
        raise ValueError(verb)


if __name__=='__main__':
    run(sys.argv[1],*map(Path,sys.argv[2:5]),*sys.argv[5:])
