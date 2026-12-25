"""Reassemble the regional and exterior d6 upper using the replacement prices."""
from collections import Counter
from heapq import heappush,heappushpop

from a26_marked import check,table,read,key
from a28_d6 import MENUS,weights
from a35_d6 import terms

STAGES=('previous','focus0','focus','cross','direction','hamming','reuse','stars',
        'complete','transfer','opening','signed','joint')


def next_terms(p,out,adopted):
    keys=Counter()
    example={}
    leading=[]
    for t in terms(p,True):
        v=adopted.pop((t.r,t.i),t.previous)
        x=v*t.weight
        for label,k in (('left',t.left),('right',t.rhs)):
            example.setdefault((label,k),(*t.r,t.i,t.measured,t.left,t.old,t.rhs))
            for j,a in enumerate((1,int(v<t.previous),t.previous*t.weight,x)):
                keys[label,k,j]+=a
        row=(x,*t.r,t.i,t.x,t.y,t.e,t.measured,t.left,t.old,t.rhs,t.room,t.previous,v)
        if len(leading)<48:heappush(leading,row)
        else:heappushpop(leading,row)
    check(not adopted,'unused A35 term')
    result=[]
    for label in ('left','right'):
        ordered=sorted((k for a,k in example if a==label),key=lambda k:(-keys[label,k,3],k))
        for rank,i in enumerate(ordered[:24],1):
            result.append((label,rank,i,*example[label,i],*(keys[label,i,j]for j in range(4))))
    table(out/'d6-next.tsv','panel rank key box class example measured_key full_key old_key '
          'rhs rows improved previous remaining',result)
    table(out/'d6-priorities.tsv','weight box class rank left right extra measured_key full_key '
          'old_key rhs room previous joint',sorted(leading,reverse=True))


def efforts(out):
    right=read(out,'d6-right.tsv')
    left=read(out,'d6-products.tsv')
    tail,=read(out,'d6-tail-work.tsv')
    work={'complete':(len(right),sum(int(t['products'])for t in right)),
          'transfer':(int(tail['keys']),int(tail['products']))}
    for panel in ('focus0','stars'):
        data=[z for z in left if (int(z['profile'])<2)==(panel=='focus0')]
        work[panel]=(len({z['profile']for z in data}),sum(int(z['tested']) for z in data))
    return work


def report(p,out):
    old={(key(z),int(z['extra'])):(int(z['k']),int(z['frozen']),int(z['joint']))
         for z in read(p.a34,'d6-receipts.tsv')if key(z)in MENUS}
    money={r:weights(p,r)for r in MENUS}
    stats=Counter()
    segments=Counter()
    changed={}
    amounts={k:[0]*len(STAGES)for k in old}
    assigned=Counter()
    groups=Counter()
    by_star=Counter()
    def spend(r,e,v,used,s):
        check(len(v)==len(STAGES)and len(used)==len(v)-1,'bad action sequence')
        w=money[r][e]
        for j,q in enumerate(v):
            amounts[r,e][j]+=q
            if j and used[j-1]:
                stats[j,0]+=1
                stats[j,1]+=q<v[j-1]
                stats[j,2]+=q==0
        assigned[r,e,int(s==2)]+=v[0]
        for j,q in enumerate((1,v[-1]<v[0],not v[-1],*(a*w for a in v))):
            segments[r,s,j]+=q
    credits={(key(z),int(z['rank'])):z for z in read(out,'d6-credit.tsv')}
    for z in read(out,'d6-rows.tsv'):
        r=key(z)
        i,e,s,g,k,full=map(int,(z[x]for x in ('rank','extra','segment','focus','star','all')))
        v,c,d,h,b,right,final=map(int,(z[x]for x in
            ('previous','cover','direction','hamming','joint','right_only','combined')))
        credit=credits.pop((r,i),None)
        signed=int(credit['transfer'])if credit else final
        best=int(credit['joint'])if credit else final
        start=b if g else v
        active=0<=k<2
        old_key=b if active else h
        values=(v,b if g==1 else v,start,min(start,c),min(start,d),min(start,h),old_key,
                b,final,final,final,signed,best)
        used=(g==1,g==2,True,True,True,active and not g,k>=2,full>=0,False,False,bool(credit),bool(credit))
        spend(r,e,values,used,s)
        changed[r,i]=best
        label=tuple(bool(int(z[x]))for x in ('left_edges','right_edges','plans'))
        w=money[r][e]
        for j,q in enumerate((1,c<v,d<c,h<d,right<h,*(w*t for t in (v,c,d,h,right,b,final,best)))):
            groups[label,j]+=q
        if k>=0:
            metrics=(1,not int(z['miss']),not int(z['wide_miss']),b<h,final<b,best<final,best==0,
                     *(a*w for a in (v,h,b,final,best)))
            for j,q in enumerate(metrics):by_star[k,j]+=q
    check(not credits,'unused signed row')
    for z in read(out,'d6-opening.tsv'):
        e,complete,v,l,f=map(int,(z[x]for x in ('extra','complete','previous','six','joint')))
        spend(key(z),e,(v,)*9+(l,f,f,f),(False,)*8+(True,complete,False,False),2)
    table(out/'d6-groups.tsv','left_edges right_edges plans rows cross direction hamming '
          'full_right previous covered directed reserved right_only left_joint combined joint',[
              (*map(int,label),*(groups[label,j]for j in range(13)))
              for label in sorted({k for k,j in groups})])
    table(out/'d6-stars.tsv','profile measured_key rows full full_wide improved right signed zero '
          'previous hamming measured combined joint',[
              (i,int(z['measured_key']),*(by_star[i,j]for j in range(12)))
              for i,z in enumerate(read(out,'d6-queries.tsv'))])
    table(out/'d6-coverage.tsv','segment rows improved zero '+' '.join(STAGES),[
        (s,*(sum(segments[r,s,j]for r in MENUS)for j in range(len(STAGES)+3)))
        for s in range(3)])
    rows=[]
    reserve=Counter()
    for (r,e),(k,widened,v)in sorted(old.items()):
        untouched=v-widened-assigned[r,e,0]
        extra=widened-assigned[r,e,1]
        check(min(untouched,extra)>=0,'reserve underflow')
        reserve[r,0]+=untouched*money[r][e]
        reserve[r,1]+=extra*money[r][e]
        rates=amounts[r,e]
        for j in range(len(rates)):rates[j]+=untouched+extra
        check(rates[0]==v,'wrong regional total')
        rows.append((*r,k,e,untouched,extra,*rates))
    table(out/'d6-receipts.tsv','box class k extra frozen_old frozen_wide '+' '.join(STAGES),rows)
    ledger=[]
    exposure=Counter()
    for z in read(p.a34,'d6-ledgers.tsv'):
        a=key(z)
        r=p.refs[a]
        prior=int(z['joint'])
        prices=[prior]*len(STAGES)
        if r in MENUS:
            k=min(p.meta[q]for q in p.aliases[r])
            values=[0]*len(STAGES)
            for i,n in enumerate(p.copies[a]):
                for j,q in enumerate(amounts[r,p.meta[a]+i-k]):
                    values[j]+=q*n*p.ways[a]
            check(values[0]==prior,'unexpected ceiling')
            prices=list(map(min,prices,values))
        ledger.append((*a,*prices))
        exposure[r,0]+=prior
        exposure[r,1]+=prices[-1]
    totals=tuple(map(sum,zip(*(t[2:]for t in ledger),strict=True)))
    table(out/'d6-ledgers.tsv','box class '+' '.join(STAGES),ledger)
    table(out/'d6-final.tsv','classes improved zero '+' '.join(STAGES),[
        (len(ledger),sum(r[-1]<r[2]for r in ledger),sum(not r[-1]for r in ledger),*totals)])
    work=efforts(out)
    table(out/'d6-actions.tsv','action keys products rows improved zero classes before after saved',[
        (step,*work.get(step,(0,0)),*(stats[j,k]for k in range(3)),
         sum(t[j+2]<t[j+1]for t in ledger),totals[j-1],totals[j],totals[j-1]-totals[j])
        for j,step in enumerate(STAGES[1:],1)])
    ordered=sorted((r for r,k in exposure if k and exposure[r,k]),key=lambda r:(-exposure[r,1],r))
    table(out/'d6-exposures.tsv','box class aliases previous sample extension frozen_old '
          'opening frozen_wide outside joint',[
              (*r,len(p.aliases[r]),exposure[r,0],*(segments[r,s,len(STAGES)+2]for s in (0,1)),
               reserve[r,0],segments[r,2,len(STAGES)+2],reserve[r,1],
               exposure[r,1]if r not in MENUS else 0,exposure[r,1])for r in ordered])
    next_terms(p,out,changed)
    print('d6 upper',totals[-1],flush=True)
