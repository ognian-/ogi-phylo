"""Reweight every A33 substitution and challenge the profile and pricing paths."""
from collections import Counter
from heapq import nlargest
from subprocess import run

from a26_marked import check,key,read
import a33_d6 as prices
from a33_d6_report import details, FIELDS, STEPS
from a33_d6_pressure import candidates
from a33_d6_tail import SAMPLE,TAIL


def verify(p,out):
    old=prices.prior_bills(p)
    factors=Counter()
    for (r,e),(k,keep,raw)in old.items():
        for a in p.aliases[r]:
            j=k+e-p.meta[a]
            if 0<=j<len(p.copies[a]):factors[r,e]+=p.ways[a]*p.copies[a][j]
    volumes={k:[0]*8 for k in old}
    census={k:[0]*7 for k in old}
    joint={r:[0]*6 for r in prices.MENUS}
    splits={(a,b):[0]*4 for a in (0,1) for b in (0,1)}
    ranking=[{},{}]
    number=0
    last=None
    order=[]
    for r,i,x,y,e,l,right,small,known,context,reused,v in details(out):
        if r!=last:
            if last is not None:check(sum(marks)==len(marks),'incomplete rank set')
            last=r
            order.append(r)
            marks=bytearray()
            prev_rank=[0,0]
        j=i-(160001 if r[0]==126 else 1)
        check(j>=0 and i>prev_rank[bool(e)] and (e or not prev_rank[1]),'rank priority')
        prev_rank[bool(e)]=i
        if j>=len(marks):marks.extend(b'\0'*(j+1-len(marks)))
        check(not marks[j],'duplicate rank')
        marks[j]=1
        number+=1
        prior,a,b,c,low,m,h,end=v
        for j,q in enumerate(v):volumes[r,e][j]+=q
        ls=census[r,e]
        for j,q in enumerate((1,1-reused,reused,small,known,end<prior,not end)):ls[j]+=q
        for j,q in enumerate((a<prior,b<a,c<a,m<low,h<m,end<h)):joint[r][j]+=q
        n=factors[r,e]
        totals=splits[small,known]
        totals[0]+=1
        totals[1]+=end<prior
        totals[2]+=prior*n
        totals[3]+=end*n
        for a,idx in enumerate((l,right)):
            bucket=ranking[a].setdefault(idx,[0,0])
            bucket[0]+=1
            bucket[1]+=end*n
    check(tuple(order)==prices.MENUS and sum(marks)==len(marks),'incorrect menu coverage')
    for r,t in zip(prices.MENUS,read(out,'d6-comparisons.tsv'),strict=True):
        check(key(t)==r and list(map(int,list(t.values())[2:]))==joint[r],'wrong comparison')
    for r,t in zip(sorted(splits),read(out,'d6-coverage.tsv'),strict=True):
        check(tuple(map(int,t.values()))==(*r,*splits[r]),'wrong coverage')
    best=iter(read(out,'d6-next.tsv'))
    for side,items in zip(('left','right'),ranking,strict=True):
        for j,i in enumerate(sorted(items,key=lambda i:(-items[i][1],i))[:20],1):
            t=next(best)
            check(t['side']==side and list(map(int,list(t.values())[1:]))==[j,i,*items[i]],
                  'different residual priorities')
    check(next(best,None) is None,'unexpected priority')
    expected=Counter()
    actions=[[0]*7 for name in STEPS]
    exposure=Counter()
    kept={}
    with (out/'d6-tail.tsv').open()as stream:
        check(stream.readline().split()==TAIL.split(),'wrong retained headings')
        targets=nlargest(SAMPLE,candidates(p))
        for (amount,r,i,x,y,e),line in zip(targets,stream,strict=True):
            fields=list(map(int,line.split()))
            check(fields[:6]==[*r,i,x,y,e] and min(fields[6:])>=0,'wrong retained identity')
            v=fields[9:]
            check(v==sorted(v,reverse=True) and len(v)==6 and v[0]*factors[r,e]==amount,
                  'wrong retained price')
            values=kept.setdefault((r,e),[0]*9)
            for j,c in enumerate([1,v[-1]<v[0],not v[-1],*v]):values[j]+=c
    for (r,e),t in zip(sorted(kept),read(out,'d6-retained.tsv'),strict=True):
        a,b,c,*values=kept[r,e]
        check(list(map(int,t.values()))==[*r,e,factors[r,e],a,b,c,*values],
              'different retained receipt')
        for j,q in enumerate([a,a,0,0,0,b,c]):actions[-1][j]+=q
    for ref,receipt,sweep in zip(sorted(old),read(out,'d6-receipts.tsv'),
                                 read(out,'d6-sweep.tsv'),strict=True):
        r,e=ref
        k,retained,raw=old[ref]
        n=factors[ref]
        v=volumes[ref]
        check(raw==v[0],'different ranked volume')
        check(tuple(map(int,sweep.values()))==(*r,e,*census[ref],n,n*v[0],n*v[-1]),'wrong sweep')
        adjusted=kept.get(ref,[0]*9)
        reduction=adjusted[3]-adjusted[-1]
        check(0<=reduction<=adjusted[3]<=retained,'retained amount out of range')
        exposure[r,'retained']+=n*(retained-reduction)
        exposure[r,'new']+=n*v[-1]
        stage=next(i for i,box in enumerate((126,126,134,205,204,209))
                   if box==r[0] and (i or not e))
        for j,c in enumerate(census[ref]):actions[stage][j]+=c
        fields=v[:-1]+[v[0]]*stage+[v[-1]]*(len(STEPS)-stage)
        fields[-1]-=reduction
        check(tuple(map(int,receipt.values()))==(*r,k,e,retained,*(a+retained for a in fields)),
              'changed regional price')
        for a in p.aliases[r]:
            j=k+e-p.meta[a]
            if 0<=j<len(p.copies[a]):
                for i,q in enumerate(fields):
                    expected[a,i]+=(q+retained)*p.ways[a]*p.copies[a][j]
    totals=Counter()
    gains=Counter()
    seen=set()
    for prior,t in zip(read(p.a32,'d6-ledgers.tsv'),read(out,'d6-ledgers.tsv'),strict=True):
        a=key(prior)
        check(key(t)==a and a not in seen,'changed class')
        seen.add(a)
        r=p.refs[a]
        v=int(prior['joint'])
        exposure[r,'previous']+=v
        current=v
        for i,name in enumerate(FIELDS):
            alt=min(v,expected[a,i]) if r in prices.MENUS else v
            check(alt==int(t[name]),'different alias price')
            totals[name]+=alt
            if name in STEPS:
                gains[name]+=alt<current
                current=alt
        exposure[r,'joint']+=current
        if r not in prices.MENUS:exposure[r,'outside']+=current
        totals['classes']+=1
        totals['improved']+=current<v
        totals['zero']+=not current
    final,=read(out,'d6-final.tsv')
    check(dict(totals)=={k:int(v)for k,v in final.items()},'different global totals')
    last=totals['previous']
    for name,row,batch in zip(STEPS,read(out,'d6-actions.tsv'),actions,strict=True):
        end=totals[name]
        check(row['action']==name and tuple(map(int,list(row.values())[1:]))==
              (*batch,gains[name],last,end,last-end),'wrong action cost or reward')
        last=end
    ranks=sorted((r for r,k in exposure if k=='joint'and exposure[r,k]),
                 key=lambda r:(-exposure[r,'joint'],r))
    for ref,t in zip(ranks,read(out,'d6-exposures.tsv'),strict=True):
        check(key(t)==ref and int(t['aliases'])==len(p.aliases[ref]),'changed exposure identity')
        for name in ('previous','retained','new','outside','joint'):
            check(int(t[name])==exposure[ref,name],'changed exposure')
    print('d6 independent row, menu, class and action reconstruction',number,flush=True)


def reverse(build,out,d):
    sample=build/'reverse'
    sample.mkdir(exist_ok=True)
    for name in prices.NAMES:
        ids=None
        if name in ('base','bridge'):
            ids={i for i,nodes in d[name][1].items()if not i%19 and max(n for n,t,c in nodes)<=11}
            check(len(ids)>100,'too few reversed profiles')
        prices.native(d,name,build,sample,reverse=True,only=ids)
        with (sample/f'd6-{name}.txt').open('rb') as alt,(out/f'd6-{name}.txt').open('rb') as raw:
            for i,line in enumerate(raw):
                if ids is None or i in ids:check(line==alt.readline(),'different reversed profile')
            check(not alt.read(),'extra projection')
    # Resolve the shared pair independently of the two additional
    # coordinates. The A27 engine uses one byte per tip rather than two.
    with (build/'pair.in').open('w') as stream:
        print(2,7,7,file=stream)
        for nodes in d['bridge'][1].values():
            print(len(nodes),file=stream)
            for _,tips,ch in nodes:
                print(len(tips),len(ch),*(c&15 for c in tips),*ch,file=stream)
    with (build/'pair.in').open('rb')as a,(build/'pair.out').open('wb')as b:
        run([build/'a27'],stdin=a,stdout=b,check=True)
    with (build/'pair.out').open('rb')as known,(out/'d6-bridge.txt').open('rb')as raw:
        for line,source in zip(known,raw,strict=True):
            actual=Counter()
            for (m,s),n in prices.previous.cells(source).items():actual[m&15,s&255]+=n
            check(prices.previous.cells(line)==actual,'altered original pair')
    print('d6 pair projection and reversed profiles verified',flush=True)
