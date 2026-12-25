"""Cross both second-round strategies with both settled first-round portfolios."""
from collections import defaultdict
from pathlib import Path
import csv
import sys
from optimal import check
from b36_siblings import native
from b29_reply_verify import emit,rows
from b32_reply_quote import quote
from b32_reply_shape import reservation


def inventory(source):
    pairs=set()
    with (source/'packets.tsv').open('rb') as f:
        next(f)
        for line in f:
            a,b=line.split()[2:4]
            if a!=b'0' and b!=b'0':
                pairs.add((int(a),int(b)))
    wanted={x for p in pairs for x in p}
    splits={}
    with (source/'claims.tsv').open()as f:
        next(f)
        for i,s in enumerate(f,1):
            if i in wanted:
                splits[i]=s.split()
    offers=defaultdict(set)
    upper=defaultdict(set)
    for a,b in pairs:
        m=splits[a][0]
        check(m in splits[b][1:],'incompatible upper')
        offers[m].add((a,b))
        upper[b].add((m,a))
    return {m:q for m,q in offers.items()if len(q)>=2},upper


def active(tmp,name,old,offers,upper):
    def values(field,keep):
        ret={}
        for q in field.split('|')[:-1]:
            i,v=map(int,q.split(':'))
            if i in keep:
                ret[i]=(v,)
        check(ret.keys()==keep,'unknown role')
        return ret
    tests=[]
    menus={}
    seen=set()
    for i,r in enumerate(rows(tmp/f'after-{name}.tsv')):
        m=r['middle']
        check(i==int(r['market'])and m not in seen,'duplicate vector')
        seen.add(m)
        live={(a,b)for a,b in offers[m] if a not in old and b not in old}
        if len(live)<2:
            continue
        lo=values(r['lower'],{a for a,_ in live})
        hi=values(r['upper'],{b for _,b in live})
        q=quote((int(r['inside']),),(int(r['outside']),),lo,hi,live)
        if not q.leads:
            continue
        menus[m]=q
        for side,first in enumerate(q.leads):
            u=q.leads[1-side][1]
            for other,k in sorted(upper[u]):
                if m!=other and k not in old and len({*first,k,u})==4:
                    tests.append((i,m,side,*first,other,k,u))
    check(seen==offers.keys(),'unpriced market')
    with (tmp/f'test-{name}.txt').open('w')as f:
        for i,m,s,a,b,h,k,u in tests:
            print(a,b,k,u,file=f)
    return menus,tests


def settle(tmp,name,start,rights,board,tests,table):
    added=defaultdict(dict)
    trials=[]
    for j,(r,t)in enumerate(zip(rows(tmp/f'paths-{name}.tsv'),tests,strict=True)):
        i,m,side,x,y,other,k,u=t
        q=board[m]
        serial,a,b,gain,mix,after=map(int,r.values())
        check(serial==j and a==q.prices[x,y] and b>0 and mix>=0 and a+b+mix==gain==after-start
              and not rights.intersection((x,y,k,u)) and (side,(k,u))not in q.joint,'wrong response')
        added[m][side,(k,u)]=gain
        trials.append((i,m,side,x,y,k,u,a,b,mix,gain,max(q.joint.values(),default=0),int(all(q.sides))))
    reserved,local=reservation(board,board)
    taken,kept,selected=set(),set(),[]
    for m in sorted(board,key=lambda m:(-board[m].prices[board[m].leads[0]],int(m,16))):
        q=board[m]
        z=q.joint|added[m]
        request={*q.lower,*q.upper,*(x for _,p in z for x in p)}
        check(not rights&request,'stale right')
        if taken&request:
            continue
        taken|=request
        kept.add(m)
        if {s for s,p in z}=={0,1}:
            s,p=max(z,key=z.get)
            selected.append((m,*q.leads[s],*p,z[s,p]))
    winners=set(selected)
    for i,m,side,x,y,k,u,a,b,mix,gain,best,balanced in trials:
        table.append([name,i,side,x,y,k,u,a,b,mix,gain,best,balanced,int(m in kept),
                      int((m,x,y,k,u,gain) in winners)])
    return dict(local=(len(reserved),local),sibling=(len(kept),selected))


def run(binary,source,log,out,tmp,verify):
    check(__debug__,'assertions required')
    csv.field_size_limit(2**25)
    snapshots={}
    for line in (tmp/'settled.txt').read_text().splitlines():
        name,total,n,*grants=line.split()
        ids=set(map(int,grants))
        check(int(n)==len(ids)==len(grants),'not paid')
        snapshots[name]=(int(total),ids)
    check(list(snapshots)==['local','sibling'] and
          len(snapshots['local'][1])==len(snapshots['sibling'][1]),'different first bill')
    native(binary,'vectors',source,tmp)
    offers,upper=inventory(source)
    books={k:active(tmp,k,ids,offers,upper)for k,(_,ids)in snapshots.items()}
    print('second',log.name,[(k,len(b),len(t))for k,(b,t)in books.items()],flush=True)
    del offers,upper
    native(binary,'paths',source,tmp)
    paths=[]
    arms={k:settle(tmp,k,*snapshots[k],*books[k],paths) for k in books}
    common=min(len(v)for orders in arms.values()for n,v in orders.values())
    check(common>0,'no second settlement')
    orders=[]
    with (tmp/'portfolios.txt').open('w')as f:
        for old,policies in arms.items():
            first,settled=snapshots[old]
            for rule,(retained,plan) in policies.items():
                for kind,sequence in [('equal',plan[:common]),('full',plan)]:
                    name='_'.join([old,rule,kind])
                    purchase={x for m,*r,v in sequence for x in r}
                    allpaid=settled|purchase
                    check(len(allpaid)==len(settled)+4*len(sequence),'conflicting duplicate')
                    print(name,len(allpaid),*sorted(allpaid),file=f)
                    reference=policies['local'][1]
                    difference=len(set(sequence)-set(reference[:len(sequence)]))
                    orders.append((old,rule,kind,len(books[old][0]),retained,len(plan),len(settled),
                                  len(allpaid),difference,first,sum(z[-1]for z in sequence),allpaid))
    del books
    native(binary,'buy',source,tmp)
    recorded=list(rows(log/'flow.tsv'))
    price=[]
    for entry,r in zip(orders,rows(tmp/'budget-prices.tsv'),strict=True):
        a,b,kind,tied,retained,available,paid,n,different,start,quoted,rights=entry
        count=int(r['count'])
        check('_'.join([a,b,kind])==r['portfolio']and int(r['rights'])==n
              and count-start>=quoted>0,'wrong settlement')
        if a==b=='local'and kind=='full'and paid==int(recorded[1]['rights']):
            expected={int(r[k])for r in rows(log/'basket.tsv')if r['stage'] in ('P1','P2')
                      for k in ('l0','u0','l1','u1')}
            check(expected==rights and int(recorded[2]['new'])==count,'dense two-round mismatch')
        price.append([*entry[:-1],count-start-quoted,count-start,count])
    emit(out/'second.tsv',('prior rule size tied reserved feasible first_rights total_rights different '
         'base quoted extra gain total').split(),price,verify)
    emit(out/'second-paths.tsv',('prior market side l0 u0 l1 u1 first second mixed gain best_local '
         'balanced reserved chosen').split(),paths,verify)


if __name__=='__main__':
    run(*map(Path,sys.argv[1:6]),'--check'in sys.argv)
