"""Share support and deduplicate the five paid proposal streams at a common allowance."""
from collections import Counter,defaultdict
from hashlib import sha256
from pathlib import Path
from random import Random
import sys
from time import process_time_ns,perf_counter_ns

from campaign import table
from optimal import check
from u29_region import encode,productions
from u30_run import rows
from u30_suffix import trace
from u30_walk import Engine
from u31_check import ints
from u31_spr import regrafts
from u31_windows import Local
from u32_blocks import Screened
from u32_check import move_set
from u32_support import support,signature
from u36_steer import mixed,projection,features,triple_list,LIMITS
from u38_frame import GROUPS

ARMS=('refund','pool','majority','conflict')
ORDERS=('blind','clade','rule','triple','mixed')


def interleave(queues):
    streams=[iter(queues[k])for k in ORDERS]
    seen=set()
    offered=0
    for j in range(len(queues['blind'])):
        for t in streams[j%5]:
            offered+=1
            if t not in seen:
                seen.add(t)
                yield t,offered
                break
        else:
            raise ValueError('incomplete proposal order')


def queue(r,token,seed,fan,arm,ref):
    p,restrict,mask=projection(r,seed,token)
    engine=Screened(p,p.score,216*p.quota)
    root,=engine.solve_center()
    lines,heads=trace([root])
    fee=engine.meter.total()+p.size
    clades,rules=support(lines,heads,64)
    check(ints(ref,'initial optimum count focus')==(p.score,root.cost,root.count,mask) and
         fee==sum(ints(ref,'solve setup')) and signature(clades,rules)==ref['signature'],'different projection')
    triple=Counter()
    for (a,b),v in rules.items():
        for k in triple_list(a,b):triple[k]+=v
    def identifiers(t):
        return (tuple(m for m,a,b in productions(t) if m!=63),
                tuple((a,b)for m,a,b in productions(t)),features(t))
    old=[set(keys)for keys in identifiers(p.start)]
    def scores(t):
        out=[]
        for i,(values,counts) in enumerate(zip(identifiers(t),(clades,rules,triple),strict=True)):
            price=0
            for key in values:
                value=counts[key]
                if arm!='pool' and value*(3 if i==2 else 2)<=root.count*(2 if i==2 else 1):
                    continue
                if arm=='conflict' and key in old[i]:
                    continue
                price+=value
            out.append(price)
        return tuple(out)
    projected={t:restrict(t)for t in fan}
    unique={p for p in projected.values()}
    ranks={k:scores(k)for k in unique}
    check(len(unique)==int(ref['unique_restrictions']),'physical projection mask')
    queues={'blind':fan}
    for i,k in enumerate(ORDERS[1:4]):
        queues[k]=sorted(fan,key=lambda t:ranks[projected[t]][i],reverse=True)
    queues['mixed']=list(mixed(queues['rule'],queues['triple']))
    return queues,len(unique)*29,len({v for v in ranks.values()})


def experiment(root):
    path=Path(__file__).with_name('u38_pool_protocol.txt')
    (root/'u38-pool.sha256').write_text(sha256(path.read_bytes()).hexdigest()+'  '+path.name+'\n')
    projections={(r['group'],r['region']):r for r in rows(root/'u38-projections.tsv')}
    priced=defaultdict(list)
    for row in rows(root/'u38-prices.tsv'):
        priced[row['group'],row['region'],row['arm']].append((row['topology'],int(row['price'])))
    records,steps,clocks=[],[],[]
    for g in GROUPS:
        examples=rows(root/g/'inputs.tsv')
        for i,z in enumerate(examples):
            r=Local(z)
            token='U38/'+r.name
            key=g,r.name
            ref=projections[key]
            e=Engine(r,False)
            _,state=e.execute('P')
            seed=e.boards['P'].best
            fan=sorted(regrafts(seed)-e.seen)
            check(set(fan)==move_set(seed)-e.seen and encode(seed)==ref['seed'] and
                  ints(ref,'P candidates fee')==(state.score,len(fan),e.meter.total()),'unpaid prefix')
            Random(token+'/queue').shuffle(fan)
            fee=sum(ints(ref,'setup solve'))
            panel=[]
            j=i%len(ARMS)
            for arm in ARMS[j:]+ARMS[:j]:
                start=process_time_ns(),perf_counter_ns()
                if arm=='refund':
                    pay=reads=blocks=0
                    order=iter((t,k+1)for k,t in enumerate(fan))
                else:
                    pay=fee
                    queues,reads,blocks=queue(r,token,seed,fan,arm,ref)
                    order=interleave(queues)
                billed={}
                score=state.score
                witness=seed
                offered=0
                for h in LIMITS:
                    allowed=fee+5*h*r.size
                    take=min(len(fan),(allowed-pay)//r.size)
                    while len(billed)<take:
                        t,offered=next(order)
                        check(t not in billed and t not in e.seen,'repeated move')
                        value=billed[t]=r.price(t)
                        if value<score:
                            score=value
                            witness=t
                    address=(*key,arm,h)
                    clocks.append((*address,process_time_ns()-start[0],perf_counter_ns()-start[1]))
                    check(pay+len(billed)*r.size<=allowed and r.price(witness)==score,'unaffordable incumbent')
                    panel.append((*address,len(fan),allowed,pay,take,pay+take*r.size,offered,reads,blocks,
                                  score,state.score-score,encode(witness)))
                steps.extend((*key,arm,k+1,encode(t),c)for k,(t,c) in enumerate(billed.items()))
                if arm=='pool':
                    for policy in ORDERS:
                        old=priced[*key,policy]
                        check([(encode(t),r.price(t))for t in queues[policy][:len(old)]]==old,'unpooled priority drift')
                if arm=='refund':
                    old=priced[*key,arm]
                    check([(encode(t),billed[t])for t in fan[:len(old)]]==old,'refund order')
            records.extend(panel)
    truth={(g,x['region']):int(x['optimum'])for g in GROUPS for x in rows(root/g/'oracle.tsv')}
    live={x[:4]:x[-3]for x in records}
    report=[(*x,int(x[-3]==truth[x[:2]]),live[x[0],x[1],'refund',x[3]]-x[-3])for x in records]
    header='group region arm limit candidates allowed fee take paid offered reads distinct score gain witness correct delta'
    table(root/'u38-pool.tsv',header,report)
    table(root/'u38-pool-prices.tsv','group region arm number name score',steps)
    table(root/'u38-pool-time.tsv','group region arm limit cpu wall',clocks)
    summary=[]
    for arm in ARMS:
        for h in LIMITS:
            cases=[z for z in report if z[2:4]==(arm,h)]
            check(len(cases)==84 and min(z[-3]!='-'for z in cases),'lost offer')
            summary.append((arm,h,len(cases),*(sum(z[j]for z in cases)for j in (5,6,7,8,9,10,11,13,15)),
                            sum(z[-1]>0 for z in cases),sum(z[-1]<0 for z in cases)))
    table(root/'u38-pool-summary.tsv','arm limit runs allowed fee take paid offered reads distinct gain '
          'correct better worse',summary)


if __name__=='__main__':
    experiment(Path(sys.argv[1]))
