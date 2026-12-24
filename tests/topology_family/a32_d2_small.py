"""Small named controls for the refund bounds and separated exceptions."""
from collections import Counter
from pathlib import Path
import json
import subprocess
import sys

from a19_d2_small import all_trees, literal
from a24_d2 import PALETTE, text
from a25_joint_profile import direction
from a29_d2 import check, score
from a31_d2_small import subset


def panel(tool,labels,events,order,budgets):
    work = 0
    for h in budgets:
        data = text(labels,events,(1,1,1),h,32,mib=512)
        for floor in (0,1,3):
            for prefix in (0,1,2,3):
                raw = f'{128+32*prefix+floor} '+data
                if tool:
                    hist,stats = direction(tool,raw)
                    memo[raw] = [stats['work'],[[*k,v] for k,v in sorted(hist.items())]]
                w,rows = memo[raw]
                expected = [[*k,v] for k,v in sorted(order.items())
                            if k[0]<32 and score(k[1:])<=h and
                            k[0]+k[1:1+prefix].count(1)>=floor+prefix]
                check(rows==expected,'wrong named refund or score')
                work += w
    print(len(labels),'tips',sum(order.values()),'native work',work)


def eight(tool,labels,budgets):
    events = [(3,1,0),(6,0,2),(24,0,1),(96,0,2),(7,1,0),(15,0,32)]
    colors = PALETTE+((3,2,1),)
    marks = [tuple(sum(1<<j for j,k in enumerate(labels) if colors[k][a]==v)
                   for v in (1,2)) for a in range(3)]
    order = Counter()
    for inner in all_trees(127,set()):
        cuts = set()
        q = tuple(literal((inner,7),i,j,cuts)[0] for i,j in marks)
        c = int(bool(cuts & {3,7}))+sum(k for x,m,k in events if x in cuts)
        order[c,*q] += 1
    check(sum(order.values())==10395 and any(k[0]>=32 for k in order)
          and any(3<=k[0]<32 for k in order),'inactive eight-tip controls')
    panel(tool,labels,events,order,budgets)


def twelve(tool):
    # A sixth change on the second mark uses the full budget.
    colors = [0]*6+[2,3]+[1]*4
    events = [(65,0,1),(130,0,2),(260,0,1),(31,0,32)]
    order = subset(colors,events)
    check(sum(order.values())==654729075 and any(k[0]==3 and k[2]==6
                                                  for k in order),'missing sixth change')
    panel(tool,colors,events,order,(3,4))


def reject(tool):
    # Both exceptional tips would enter the same event interior.
    data = text([0,0,1,2,10,3,10,3],[(80,0,1)],(1,1,1),1,32,mib=512)
    raw = '128 '+data
    if tool:
        result = subprocess.run([tool,'--directional'],input=raw,text=True,capture_output=True)
        memo[raw] = result.returncode,result.stderr.splitlines()[-1]
    code,reason = memo[raw]
    check(code!=0 and 'unseparated exceptional cut' in reason,'missing rejection')


def four(tool):
    # Compare named literal trees with nested, overlapping and banned
    # cuts. Include every pure endpoint, two orientations and a control
    # where the last mark is constant.
    for labels in ([0,0,1,2,3,4,4,2],[4,3,0,0,1,2,2,4],[0,2,1,3,3,2,0,1],
                   [9,0,2,2,3,1,4,4],[0,2,0,4,4,1,3,9]):
        marks = [(sum(1<<j for j,k in enumerate(labels) if k!=9 and k>i),
                  sum(1<<j for j,k in enumerate(labels) if k<=i or (k==9 and i>=2))) for i in range(4)]
        events = [(3,1,0),(6,0,2),(24,0,1),(96,0,2),(7,1,0),(15,0,32)]
        hist = Counter()
        for inner in all_trees(127,set()):
            cuts = set()
            q = tuple(literal((inner,7),i,j,cuts)[0] for i,j in marks)
            c = int(bool(cuts & {3,7}))+sum(k for x,m,k in events if x in cuts)
            hist[c,*q] += 1
        check(sum(hist.values())==10395 and any(t[0]>=32 for t in hist) and
              any(max(t[1:])>2 for t in hist),'inactive four-mark controls')
        compare_four(tool,labels,events,hist)

    # A separate subset recurrence carries four masks, four scores
    # and the full event count. Two tips occur in every pure class.
    from functools import cache
    labels = [0,4,1,3,2,2,0,4,1,3]
    events = [(3,0,1),(12,0,2),(48,0,1),(192,0,32),(207,0,1)]
    price = {x:k for x,m,k in events}
    masks = [(1,)*k+(2,)*(4-k) for k in labels]
    @cache
    def rooted(subset):
        if subset.bit_count()==1:
            return Counter({(masks[subset.bit_length()-1],(0,0,0,0),0):1})
        values = Counter()
        i = (subset-1)&subset
        while i:
            j = i^subset
            if i<j:
                for (a,x,c),u in rooted(i).items():
                    for (b,y,d),v in rooted(j).items():
                        combined = tuple(r&s or r|s for r,s in zip(a,b))
                        costs = tuple(t+w+(not r&s) for r,s,t,w in zip(a,b,x,y))
                        values[combined,costs,c+d+price.get(subset,0)] += u*v
            i = (i-1)&subset
        return values
    hist = Counter()
    for (a,x,c),v in rooted(511).items():
        costs = tuple(t+(not r&s) for r,s,t in zip(a,masks[-1],x))
        hist[c,*costs] += v
    rooted.cache_clear()
    check(sum(hist.values())==2027025 and any(t[1:]==(2,2,2,2) and t[0]<32 for t in hist),
          'missing four-mark boundary')
    compare_four(tool,labels,events,hist)


def compare_four(tool,labels,events,hist):
    data = text(labels,events,(1,1,1),0,32,mib=512)
    if tool:
        proc = subprocess.run([tool,'--directional'],input=data,text=True,capture_output=True)
        check(proc.returncode==0,'native four-mark failure '+proc.stderr)
        work = int(proc.stderr.split()[0].split('=')[1])
        values = [list(map(int,row.split())) for row in proc.stdout.splitlines()[1:]]
        memo[data] = [work,sorted(values)]
    work,rows = memo[data]
    check(rows==[[*k,v] for k,v in sorted(hist.items()) if k[0]<32 and max(k[1:])<=2],
          'incorrect four-mark recurrence')
    print(len(labels),'tips (four marks)',sum(hist.values()),'native work',work)


if __name__=='__main__':
    path = Path(sys.argv[1])/'literal.json'
    tool = Path(sys.argv[2]) if len(sys.argv)>2 else None
    memo = {} if tool else json.loads(path.read_text())
    eight(tool,[0,0,1,2,10,3,10,3],range(3))
    eight(tool,[0,0,1,2,10,3,1,3],(2,3))
    eight(tool,[0,1,2,3,8,8,8,0],(3,4))
    twelve(tool)
    reject(tool)
    four(Path(sys.argv[3]) if tool else None)
    check(len(memo)==115,'incomplete panel')
    if tool:
        path.write_text(json.dumps(memo,sort_keys=True)+'\n')
