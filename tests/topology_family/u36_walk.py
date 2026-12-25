"""Sealed search, chart and support transactions. No oracle access here."""
from argparse import ArgumentParser
from hashlib import sha256
from pathlib import Path
from heapq import heappush,heappop
import os
import resource
import subprocess
import sys
from time import perf_counter_ns

from campaign import table
from optimal import check
from u29_region import encode,pair
from u30_oracle import decode
from u30_run import rows
from u31_spr import regrafts
from u31_windows import Local,shuffle
from u32_center import orient
from u32_support import support,signature
from u34_walk import TRIPLES,CHARGES,CLOCKS,attempt,cpu_total,eligible
from u35_walk import KEY,WORK,NATIVE,EXTRA,BILL,RECEIPTS
from u35_filter import FILTER
from u36_inputs import Frame,GROUPS

ORDER = 'legal reads eligible samples compares changed peak'
AUX = ' '.join('idx_'+k for k in FILTER.split())+' '+' '.join('ord_'+k for k in ORDER.split())
HEAD = dict(RECEIPTS,costs=KEY+' '+NATIVE+' '+AUX)
ARMS = ('eight','filter','follow','restart','select','order')


def sequence(group,i):
    a = ARMS+(() if group=='random' else ('plain','ambiguous'))
    j = i%len(a)
    return a[j:]+a[:j]


def policy(r,arm,entry):
    if arm in ('plain','ambiguous'):
        return 'solver',int(arm=='ambiguous'),'-'
    selected = arm in ('select','order')
    path = 'solver' if arm=='eight' else 'order/solver' if arm=='order' else 'filter/solver'
    allowed = eligible(r)
    extra = arm if arm in ('follow','restart') else '-'
    if selected and allowed and r.size>=11 and r.width>=16 and entry>r.lower:
        extra = 'follow'
    mode = 8 if allowed else int(selected)
    if allowed and r.size==12 and r.width==20 and arm not in ('eight','filter'):
        mode = 9
    return path,mode,extra


def continuation(label,r,mode,paid,best,scans,neighbors=regrafts):
    """A complete fan is atomic. Charge a restart seed even on a failed fan."""
    logs = []
    limit = 18*r.quota
    initial = len(paid)
    cost = 0

    def buy(t):
        nonlocal cost,best
        if t not in paid:
            cost += r.size
            paid[t] = r.price(t)
        if (paid[t],t)<(paid[best],best):
            best = t

    def expand(t,j,k):
        group = neighbors(t)
        fresh = group-paid.keys()
        refuse = cost+len(fresh)*r.size>limit
        if not refuse:
            for x in fresh:
                buy(x)
        logs.append((j,k,encode(t),paid[t],len(group),len(group)-len(fresh),len(fresh),
                     int(refuse),cost,encode(best),paid[best]))
        return None if refuse else (group,fresh)

    if mode=='follow':
        expanded = {decode(z[4],r.all) for z in scans}
        heap = []
        def offer(t):
            draw = sha256(f'{label}/follow/{r.name}/{encode(t)}'.encode()).digest()
            heappush(heap,(paid[t],draw,t))
        for t in paid.keys()-expanded:
            offer(t)
        while heap:
            both = expand(heappop(heap)[-1],0,len(logs))
            if both is None:
                break
            for t in both[1]:
                offer(t)
    elif mode=='restart':
        j = 0
        stop = False
        while not stop and cost+r.size<=limit:
            t = shuffle(r.size,f'{label}/restart/{r.name}/{j}')
            buy(t)
            k = 0
            while True:
                both = expand(t,j,k)
                if both is None:
                    stop = True
                    break
                x = min(both[0],key=lambda v:(paid[v],v))
                if paid[x]>=paid[t]:
                    break
                k += 1
                t = x
            j += 1
    else:
        check(mode=='-','unknown mode')
    check(cost==(len(paid)-initial)*r.size<=limit and paid[best]==min(paid.values()),'paid continuation')
    return best,cost,logs


def solve(build,r,path,depth,cap,budget):
    check(budget>=0 and cap>=r.offset,'negative allowance')
    cols = ' '.join(format(v,f'0{r.width}x') for v in [*r.tips.values(),r.above])
    request = f'{r.size} {r.width} {depth} {cap-r.offset} {budget} 0 {cols}\n'
    env = {**os.environ,'U34_CATALOG':str(build/'prices.bin')}
    child = subprocess.run([build/path,TRIPLES],input=request,capture_output=True,encoding='ascii',env=env)
    check(child.returncode==0,child.stderr)
    head,*body = child.stdout.splitlines()
    info = dict(zip(('price count '+WORK+' rss '+CLOCKS).split(),map(int,head.split()),strict=True))
    other = []
    extras = dict.fromkeys(AUX.split(),0)
    marks = []
    for line in child.stderr.splitlines():
        name,*values = line.split()
        if name in ('filter','order'):
            marks.append(name)
            prefix,fields = ('idx_',FILTER) if name=='filter' else ('ord_',ORDER)
            extras.update(zip((prefix+k for k in fields.split()),map(int,values),strict=True))
        else:
            other.append(line)
    check(sorted(marks)=={'solver':[],'filter/solver':['filter'],'order/solver':['filter','order']}[path],
          'missing work counter')
    check(len(other)==int(depth==8) if depth!=9 else len(other)>=2,'wrong debug records')
    for fields,values in ((EXTRA,other[0] if other else None),(BILL,other[1] if depth==9 else None)):
        info.update(zip(fields.split(),map(int,values.split()) if values else [0]*len(fields.split()),strict=True))
    check(info['joins']==info['writes']==0 and len(other[2:])==info['sets'],'missing catalogue')
    info.update(extras)
    lines = []
    for row in body:
        j,m,n,edges = row.split()
        lines.append((int(j),int(m),int(n),edges))
    charge = sum(info[k] for k in CHARGES.split())
    check(not info['empty'] and not info['proof_fee'] and 0<=charge<=budget
          and bool(lines)==bool(info['count'])==(info['price']>=0),'cutoff error')
    return info,charge,lines


def transaction(label,build,root,group,r,arm):
    cpu,wall = cpu_total(),perf_counter_ns()
    def elapsed():
        return cpu_total()-cpu,perf_counter_ns()-wall
    key = group,r.name,arm
    paid,fee,champion,_,scans = attempt(r,'PR-cover',None)
    entry,initial = paid[champion],len(paid)
    prefix_clock = elapsed()
    path,depth,route = policy(r,arm,entry)
    seed,extra,logs = continuation(label,r,route,paid,champion,scans)
    cap = paid[seed]
    search_clock = elapsed()
    meta,debit,lines = solve(build,r,path,depth,cap,216*r.quota-fee-extra)
    total = fee+extra+debit
    score,count,witness = cap,0,seed
    stamp = '-'
    visits = nc = nr = 0
    if lines:
        def first(j):
            _,mask,_,edges = lines[j-1]
            return (mask,) if edges=='-' else pair(*map(first,map(int,edges.split(',')[0].split('/'))))
        witness = orient(first(len(lines)),r.all+1)
        score,count = meta['price']+r.offset,meta['count']
    solved_clock = elapsed()
    if lines:
        clade,rule = support(lines,str(len(lines)),r.all+1)
        stamp = signature(clade,rule)
        visits = len(lines)+sum(x[3].count('/') for x in lines)+r.size
        nc,nr = len(clade),len(rule)
    end_clock = elapsed()
    proven = int(bool(lines) or score==r.lower)
    check(r.lower<=score<=cap<=entry and r.price(witness)==score,'not physical')
    observation = (*key,r.size,r.width,int(eligible(r)),depth,r.quota,r.score,r.lower,entry,fee,initial,len(logs),
                   len(paid)-initial,extra,cap,encode(seed),total,score,proven,int(bool(lines)),count,
                   encode(witness),visits,nc,nr,stamp)
    receipts = {
        'runs':[observation],
        'costs':[(*key,*(meta[k] for k in (NATIVE+' '+AUX).split()))],
        'time':[(*key,*prefix_clock,*search_clock,*(meta[k] for k in CLOCKS.split()),meta['rss'],
                 *solved_clock,*end_clock,resource.getrusage(resource.RUSAGE_SELF).ru_maxrss)],
        'dag':[(*key,*z) for z in lines],
        'moves':[(*key,*z) for z in logs]
    }
    folder = root/group/r.name/arm
    folder.mkdir(parents=True)
    for book,fields in HEAD.items():
        table(folder/(book+'.tsv'),fields,receipts[book])
    print(*key,entry,cap,total,score,count,flush=True)


def run(frame,build,root,group,start,stop,selected=None):
    frame.verify(root)
    for j,z in enumerate(rows(root/group/'inputs.tsv')):
        if start<=j<stop:
            for arm in sequence(group,j):
                if selected is not None and arm not in selected:
                    continue
                sys.stdout.flush()
                pid = os.fork()
                if not pid:
                    try:
                        transaction(frame.label,build,root,group,Local(z),arm)
                    except BaseException:
                        import traceback
                        traceback.print_exc()
                        os._exit(1)
                    os._exit(0)
                check(os.waitpid(pid,0)==(pid,0),'transaction aborted')


if __name__=='__main__':
    p = ArgumentParser()
    p.add_argument('build',type=Path)
    p.add_argument('root',type=Path)
    p.add_argument('group',choices=GROUPS)
    p.add_argument('--start',type=int,default=0)
    p.add_argument('--stop',type=int,default=1000)
    a = p.parse_args()
    run(Frame(None),a.build,a.root,a.group,a.start,a.stop)
