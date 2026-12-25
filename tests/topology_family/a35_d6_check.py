"""Small labelled trees, literal graph covers and independent debits."""
from collections import Counter
from itertools import combinations
from random import Random
from subprocess import check_output, DEVNULL

from a15_marked_oracle import trees
from a26_marked import check,table,read,key
from a27_marked_check import sankoff
from a28_d6 import MENUS
from a31_d6_literal import readings,covers
from a32_d6 import cells
from a35_d6 import PREFIX
from a35_d6_star import emit,pack
from a35_d6_right import measure


def junctions(build,stats):
    rng=Random(813735)
    queries=[]
    expected=[]
    for degree in (4,5,6,7):
        named=trees((1<<degree)-1)
        for trial in range(1 if degree==7 else 5):
            room=(degree+trial)%5
            width=13
            children=[tuple(rng.randint(1,3)for _ in range(width))for _ in range(degree)]
            children[-1]=children[-2]
            cols=list(zip(*children,strict=True))
            prepaid=[rng.randint(0,1)for _ in cols]
            opposite=[rng.randint(1,3)for _ in cols]
            cap=[min(7-room,q+rng.randint(1,2))for q in prepaid]
            packed=[pack(2,row)for row in children]
            queries.append((packed,pack(4,prepaid),cap,opposite,room))
            raw=[[sankoff(t,col)for col in cols]for t in named]
            answer=Counter()
            for m,s,n in readings(raw,range(width)):
                due=sum(max(0,(s>>(4*i)&15)+q+int(not (m>>(2*i))&o)-c)
                        for i,(q,c,o)in enumerate(zip(prepaid,cap,opposite,strict=True)))
                if due<=room:answer[m,s+pack(4,prepaid)]+=n
            expected.append(answer)
            stats['junctions']+=1
            stats['left_trees']+=len(named)
            stats['accept']+=sum(answer.values())
            stats['reject']+=len(named)-sum(answer.values())
    for method in ('0','1'):
        got=check_output([build/'star',method],input=emit(queries),stderr=DEVNULL)
        for response,truth in zip(got.splitlines(),expected,strict=True):
            check(cells(response)==truth,'wrong pruned star')
    check(stats['accept']and stats['reject'],'degenerate score fixture')

    for shape in ([(5,tuple(range(5)),())],[(2,(0,1),()),(4,(2,3,4),(0,))]):
        ids=PREFIX+tuple(range(5000,5064))
        cols=[tuple(rng.randint(1,3)for _ in range(5))for s in ids]
        info=(0,0,ids,None,cols)
        def nest(t):
            if isinstance(t,int):return (1,2)if t==1 else 2*t
            return tuple(map(nest,t))
        named=trees(31)if len(shape)==1 else [nest(t)for t in trees(15)]
        raw=[[sankoff(t,col)for col in cols]for t in named]
        expected={(m,s):n for m,s,n in readings(raw,range(len(cols)))}
        for replay in (False,True):
            check(measure(info,shape,replay)[0]==expected,'wrong right histogram')
        stats['right_trees']+=len(named)


def graph_controls(build,stats):
    rng=Random(1671)
    records=[]
    expected=[]
    for _ in range(512):
        n=8
        edges=rng.sample(list(combinations(range(n),2)),rng.randint(1,9))
        graph=[(1<<a)|(1<<b)for a,b in edges]
        panel=rng.randrange(1<<n)
        reserved=rng.randrange(1<<n)&rng.randrange(1<<n)
        blocked=panel&rng.randrange(1<<n)
        base=covers(graph,panel|reserved)
        forced=covers(graph,(panel&~blocked)|reserved,blocked)
        records.append((panel,reserved,blocked,len(edges),*(x for e in edges for x in e)))
        expected.append([forced,forced])
        stats['graphs']+=1
        stats['strict']+=base<forced<1000
        stats['impossible']+=forced>=1000
    data=''.join(' '.join(map(str,row))+'\n'for row in records)
    got=check_output([build/'price','--literal'],input=data.encode())
    for line,truth in zip(got.splitlines(),expected,strict=True):
        check(list(map(int,line.split()))==truth,'wrong residual cover')
    check(stats['strict']and stats['impossible'],'degenerate graph fixture')


def literal(build,out,fresh):
    stats=Counter()
    junctions(build,stats)
    graph_controls(build,stats)
    table(build/'literal.tsv',' '.join(stats),[tuple(stats.values())])
    if fresh:(out/'d6-literal.tsv').write_bytes((build/'literal.tsv').read_bytes())
    else:check((build/'literal.tsv').read_bytes()==(out/'d6-literal.tsv').read_bytes(),
               'different literal controls')
    print('d6 literal',dict(stats),flush=True)


def focus(infos,quotes,contexts,out,target):
    """Directly count the complete additive test for each of the 54 terms."""
    from functools import lru_cache
    from a26_marked_prices import curve,hierarchy
    from a35_d6 import LI,columns
    from a35_d6_wide import cost,complete
    from a34_d6_right import SITES
    needed={(t.r,t.y)for t in quotes if t.focus}
    rights={k:v for k,v in complete(out)if k in needed}
    records={int(z['profile']):z for z in read(out,'d6-queries.tsv')}
    lefts={0:Counter(),1:Counter()}
    products=[z for z in read(out,'d6-products.tsv')if int(z['profile'])in lefts]
    with (out/'d6-focus.txt').open()as stream:
        for record,line in zip(products,stream,strict=True):
            for k,v in cells(line).items():
                lefts[int(record['profile'])][k]+=int(record['copies'])*v

    @lru_cache(maxsize=None)
    def histogram(i,req):
        h=Counter()
        for (m,s),v in lefts[i].items():
            due=0
            for j,(mask,allowance)in enumerate(req):
                join=min(int(not mask&b)+int(not (m>>(2*j))&b)for b in (1,2))
                due+=max(0,(s>>(4*j)&15)+join-allowance)
            h[due]+=v
        return h

    @lru_cache(maxsize=None)
    def readings(r,j,w):
        info=infos[r]
        h,v=hierarchy(info[-1][j],w)
        dist=[]
        for s in columns(info):
            entries=curve(h,info[4][info[2].index(s)])
            check(sum(n for a,b,n in entries)==v,'wrong single-site volume')
            dist.append(tuple(4*score+root for root,score,n in entries))
        return dist

    result=[]
    actual=[row for row in read(out,'d6-rows.tsv')if int(row['focus'])]
    selected=[(t,c)for t,c in zip(quotes,contexts,strict=True)if t.focus]
    check(len(actual)==len(selected)==54,'wrong focus')
    for row,(t,c)in zip(actual,selected,strict=True):
        check((key(row),int(row['rank']))==(t.r,t.i),'focus reorder')
        i=int(row['star'])
        record=records[i]
        caps=tuple(map(int,record['allowances']))
        opp=tuple(map(int,record['opposite']))
        room=int(record['room'])
        check(t.extended>=0 and not (c.E or c.F or c.plans),'wrong focus panel')
        left=readings(t.r,0,t.x)
        right=readings(t.r,1,t.y)
        checks=omitted=0
        for j,s in enumerate(columns(infos[t.r])):
            for a in left[j]:
                for b in right[j]:
                    value=cost(a,b,c.fees[j],True)
                    l=a if j in LI else c.L[6][j]
                    r=b if s in SITES+(1842,634,2040)else c.R[6][j]
                    check(value==cost(l,b,c.fees[j],True),'insufficient left scope')
                    omitted+=int(value!=cost(l,r,c.fees[j],True))
                    checks+=1
        indices,groups=rights[t.r,t.y]
        total=seen=used=0
        for colors,n in groups:
            readings_=list(c.R[6])
            seen+=n
            for j,color in zip(indices,colors,strict=True):readings_[j]=color
            available=t.room-sum(cost(c.L[6][j],z,c.fees[j],True)
                                 for j,z in enumerate(readings_)if j not in LI)
            if available<0:continue
            req=tuple((readings_[j]&3,c.fees[j]-readings_[j]//4)for j in LI)
            deficit=sum(max(0,cap+int(bool(a&~b))-d)
                        for (a,cap),b,d in zip(req,opp,caps,strict=True))
            check(available+deficit<=room,'insufficient joint query')
            total+=n*sum(v for d,v in histogram(i,req).items()if d<=available)
            used+=1
        check(seen==c.R[-1]and min(t.previous,total)==int(row['combined']),'wrong focus price')
        result.append((*t.r,t.i,t.x,t.y,t.e,t.measured,t.rhs,t.room,len(c.fees),checks,omitted,
                       len(groups),used,t.previous,total,int(row['combined']),t.weight))
    table(target/'d6-focus.tsv','box class rank left right extra measured_key rhs room '
          'sites comparisons omitted cells eligible previous additive joint multiplier',result)


def verify(p,out,quotes,chosen):
    """Subtract term rebates directly from the old alias ledgers."""
    from a35_d6_report import STAGES
    old={key(z):int(z['joint'])for z in read(p.a34,'d6-ledgers.tsv')}
    regional={(key(z),int(z['extra'])):(int(z['joint']),int(z['frozen']))
              for z in read(p.a34,'d6-receipts.tsv')if key(z)in MENUS}
    expected={a:[v]*len(STAGES)for a,v in old.items()}
    rebates=Counter()
    outgoing=Counter()
    submitted=set()
    def spend(r,i,e,v,opening):
        check((r,i)not in submitted and (i>160000)==opening and (r,e)in regional,
              'duplicate or invalid term')
        submitted.add((r,i))
        incoming=v[0]
        outgoing[r,e,opening]+=incoming
        for j,k in enumerate(v):
            check(0<=k<=incoming,'increased d6 term')
            rebates[r,e,j]+=v[0]-k
            incoming=k
        check(len(v)==len(STAGES),'wrong action count')
    profiles={int(z['profile']):int(z['measured_key'])for z in read(out,'d6-queries.tsv')}
    rights={int(z['profile']):(key(z),int(z['right']))for z in read(out,'d6-right.tsv')}
    anchored={(key(z),int(z['rank'])):z for z in read(out,'d6-focus.tsv')}
    credit={(key(z),int(z['rank'])):z for z in read(out,'d6-credit.tsv')}
    for z,t in zip(read(out,'d6-rows.tsv'),quotes,strict=True):
        (box,cls,i,x,y,e,m,h,s,room,flag,star,complete,a,b,g,_,miss,_,wide_miss,v,
         cover,direction,reserved,mixed,all_,joint)=map(int,z.values())
        r=box,cls
        check((r,i,x,y,e,m,h,s,room,flag,v)==(t.r,t.i,t.x,t.y,t.e,t.measured,t.rhs,
              t.segment,t.room,t.focus,t.previous),'inconsistent A34 identity')
        check(0<=joint<=min(all_,mixed)<=max(all_,mixed)<=reserved<=direction<=cover<=v,
              'nonmonotone A35 prices')
        check((a or b or cover==direction==v)and (g or reserved==direction),
              'unearned residual rebate')
        if star<0:check(mixed==reserved,'missing left evidence')
        else:check(profiles[star]==m,'wrong left key')
        if complete<0:check(joint==mixed and all_==reserved,'missing right evidence')
        else:check(rights[complete]==(r,y),'wrong right key')
        if flag:
            term=anchored.pop((r,i))
            check(int(term['joint'])==joint and int(term['previous'])==v and
                  int(term['multiplier'])==t.weight and not (a or b or g or miss or wide_miss)
                  and star in (0,1)and complete>=0,'uncovered focus')
        sequence=[v]*len(STAGES)
        # Each new certificate may lower all subsequent prices.
        offers={3:cover,4:direction,5:reserved,8:joint}
        step=flag or (6 if star in (0,1)else 7)
        offers[step]=mixed
        if star>=0 and joint and wide_miss:
            item=credit.pop((r,i))
            check(tuple(map(int,item.values()))[:10]==(*r,i,x,y,e,star,m,h,complete),
                  'wrong signed case')
            check(0<=int(item['exact'])<=int(item['signed'])<=int(item['unsigned'])
                  <=int(item['cells'])and int(item['multiplier'])==t.weight,
                  'wrong allowance counts')
            signed,best=int(item['transfer']),int(item['joint'])
            check(int(item['previous'])==joint>=signed>=best>=0 and
                  (not int(item['signed'])or signed==joint)and
                  (not int(item['exact'])or best==joint),'unsafe signed payment')
            offers[11]=signed
            offers[12]=best
        for j,val in offers.items():
            for k in range(j,len(sequence)):sequence[k]=min(sequence[k],val)
        spend(r,i,e,sequence,False)
    check(not anchored and not credit and len(quotes)==30968,'incomplete old terms')
    for z,t in zip(read(out,'d6-opening.tsv'),chosen,strict=True):
        box,cls,i,x,y,e,k,room,active,v,left,joint=map(int,z.values())
        r=box,cls
        check((r,i,x,y,e,v)==t[1:]and (active or left==joint),'incorrect A33 opening')
        spend(r,i,e,[v]*9+[left,joint,joint,joint],True)
    for z in read(out,'d6-receipts.tsv'):
        r=key(z)
        e=int(z['extra'])
        prior,wide=regional.pop((r,e))
        k=min(p.meta[a]for a in p.aliases[r])
        check(int(z['k'])==k and int(z['frozen_old'])==prior-wide-outgoing[r,e,False]>=0
              and int(z['frozen_wide'])==wide-outgoing[r,e,True]>=0,'reserve mismatch')
        for j,name in enumerate(STAGES):
            save=rebates[r,e,j]
            check(int(z[name])==prior-save,'wrong regional price')
            for a in p.aliases[r]:
                index=e+k-p.meta[a]
                if 0<=index<len(p.copies[a]):
                    expected[a][j]-=p.ways[a]*p.copies[a][index]*save
    check(not regional,'unaccounted region')
    ledger={key(z):[int(z[f])for f in STAGES]for z in read(out,'d6-ledgers.tsv')}
    check(len(ledger)==552 and ledger==expected,'incorrect named ledger')
    totals=tuple(map(sum,zip(*expected.values(),strict=True)))
    z,=read(out,'d6-final.tsv')
    check(tuple(int(z[f])for f in STAGES)==totals and int(z['classes'])==len(ledger)
          and int(z['improved'])==sum(a[-1]<a[0]for a in expected.values())
          and int(z['zero'])==sum(not a[-1]for a in expected.values()),'wrong global upper')
    for j,(step,t)in enumerate(zip(STAGES[1:],read(out,'d6-actions.tsv'),strict=True),1):
        check(t['action']==step and int(t['before'])==totals[j-1]and int(t['after'])==totals[j]
              and int(t['saved'])==totals[j-1]-totals[j],'wrong action rebate')
    print('d6 verified',totals[-1],flush=True)
