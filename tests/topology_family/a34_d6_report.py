"""Apply the A34 replacements to named classes, once per physical term."""
from collections import Counter
from a26_marked import check,key,read,table
from a34_d6 import MENUS,SMALL
from a28_d6 import weights
from a34_d6_anchor import PROGRAMS

ALL=MENUS+SMALL
EARLY=('previous','cached','transfer','shared','association')+tuple(t[0]for t in PROGRAMS)+('wider',)
LATE=('small','primary','across','joint')
FIELDS=EARLY+LATE


def baseline(p):
    old={}
    for t in read(p.a26,'d6-receipts.tsv'):
        if key(t)in SMALL:old[key(t),int(t['extra'])]=(int(t['k']),0,int(t['factors']))
    savings=Counter()
    for t in read(p.a33,'d6-retained.tsv'):
        savings[key(t),int(t['extra'])]+=int(t['previous'])-int(t['joint'])
    rest={}
    for t in read(p.a33,'d6-receipts.tsv'):
        r=key(t)
        if r not in MENUS:continue
        i=r,int(t['extra'])
        prior=int(t['joint'])
        frozen=prior-int(t['retained'])+savings[i]
        check(0<=frozen<=prior,'invalid reserve')
        old[i]=int(t['k']),frozen,prior
        rest[i]=frozen
    for t in read(p.a33,'d6-sweep.tsv'):
        if key(t)in MENUS:
            check(rest.pop((key(t),int(t['extra'])))*int(t['weight'])==int(t['priced']),
                  'changed widened contribution')
    check(not rest,'missing widened contributions')
    return old


def replacements(out):
    result={}
    for z in read(out,'d6-condition.tsv'):
        r=key(z)
        i=int(z['rank'])
        k=int(z['site'])
        item=tuple(int(z[s])for s in ('left','right','extra','measured_key','previous','joint'))
        check((r,i,k)not in result and 0<=item[-1]<=item[-2],'duplicate condition')
        result[r,i,k]=item
    return result


def detail(out):
    changes=replacements(out)
    with (out/'d6-rows.tsv').open()as stream,(out/'d6-widen.tsv').open()as wide:
        next(wide)
        line_=next(wide,None)
        current=tuple(map(int,line_.split()))
        next(stream)
        for line in stream:
            b,c,i,x,y,e,l,h,f,m,t,a,s,v,q,u,w=map(int,line.split())
            r=b,c
            check(0<=w<=u<=q<=v and t in (0,1,2) and (t or q==v),'invalid transfer')
            new=[v,q if t==1 else v,q,u,w]
            for label,site,limit,keys in PROGRAMS:
                if m in keys:
                    *data,price=changes.pop((r,i,site))
                    check(data==[x,y,e,m,w],'anchor identity changed')
                    new.append(min(price,new[-1]))
                else:new.append(new[-1])
            idx=-1
            price=new[-1]
            if current[:3]==(b,c,i):
                check(current[3:7]==(x,y,e,h) and current[-2]==w and 0<=current[-1]<=w,
                      'wider identity changed')
                idx=current[7]
                price=min(price,current[-1])
                current=tuple(map(int,next(wide,'').split()))
            new.append(price)
            yield r,i,x,y,e,l,h,f,m,t,a,s,idx,new
        check(not current,'unused wider prices')
    check(not changes,'unused conditions')


def focus(p,out):
    """Shortlist original A33 sample rows using the current key rankings."""
    ranks=read(out,'d6-next.tsv')
    top={int(z['measured_key']):int(z['key'])for z in ranks
         if z['panel']=='left' and int(z['rank'])<=2}
    old={int(z['measured_key']):int(z['key'])for z in ranks
         if z['panel']=='old' and int(z['rank'])<=2}
    check(top.keys()==old.keys() and all(int(z['improved'])==0 for z in ranks
          if z['panel']=='left' and int(z['rank'])<=2),'changed leading left keys')
    right={int(z['key']):int(z['rank'])for z in ranks
           if z['panel']=='right' and int(z['rank'])<=6}
    money={r:weights(p,r)for r in MENUS}
    rows=[]
    for z in read(p.a33,'d6-tail.tsv'):
        i,x,y,e,k,h,s,v=map(int,(z[n]for n in
            ('rank','left','right','extra','key','rhs','room','joint')))
        if k not in top or h not in right:continue
        rows.append((*key(z),i,x,y,e,k,top[k],old[k],h,right[h],s,v,v*money[key(z)][e]))
    rows.sort(key=lambda t:(-t[-1],t[:3]))
    table(out/'d6-focus.tsv','box class rank left right extra measured_key full_key old_key '
          'rhs rhs_rank room price weight',rows)


def report(p,out):
    old=baseline(p)
    amounts={i:[reserve]*len(FIELDS)for i,(k,reserve,prior)in old.items()}
    bills={r:weights(p,r)for r in ALL}
    sample=Counter()
    counts=Counter()
    by_key=Counter()
    example={}
    segment=Counter()
    related=Counter()
    effort={r['profile']:(int(r['keys']),int(r['products']))for r in read(out,'d6-profiles.tsv')}
    def action(j,v,q):
        counts[j,0]+=1
        counts[j,1]+=q<v
        counts[j,2]+=not q
    def charge(r,e,values):
        total=amounts[r,e]
        for j,n in enumerate(values):total[j]+=n

    wider=Counter()
    for r,i,x,y,e,l,h,f,m,t,a,s,idx,v in detail(out):
        w=bills[r][e]
        charge(r,e,v+[v[-1]]*len(LATE))
        if t:action(t,v[0],v[2])
        for j in (3,4):action(j,v[j-1],v[j])
        for j,prog in enumerate(PROGRAMS,5):
            if m in prog[-1]:
                action(j,v[j-1],v[j])
                for z,amount in enumerate((1,v[j]<v[j-1],v[j-1]*w,v[j]*w)):
                    related[prog[1],m,z]+=amount
        if idx>=0:
            action(len(EARLY)-1,v[-2],v[-1])
            for z,amount in enumerate((1,v[-1]<v[-2],v[-2]*w,v[-1]*w)):
                wider[idx,z]+=amount
        for z,amount in enumerate((1,v[-1]<v[0],not v[-1],*(q*w for q in v))):
            sample[t,a,z]+=amount
        for z,amount in enumerate((1,v[-1]<v[0],v[0]*w,v[-1]*w)):
            segment[r,t,z]+=amount
        for category,idx in (('left',f),('right',h),('old',l)):
            example.setdefault((category,idx),(*r,i,m))
            for z,amount in enumerate((1,v[-1]<v[0],v[0]*w,v[-1]*w)):
                by_key[category,idx,z]+=amount
    table(out/'d6-coverage.tsv','segment aligned rows improved zero '+' '.join(EARLY),[
        (t,a,*(sample[t,a,z]for z in range(len(EARLY)+3)))
        for t in range(3)for a in (0,1)])
    table(out/'d6-associations.tsv','site measured_key rows improved previous remaining',[
        (site,m,*(related[site,m,z]for z in range(4)))
        for label,site,cap,keys in PROGRAMS for m in keys])
    table(out/'d6-right-gains.tsv','rank key rhs rows improved previous remaining',[
        (row['rank'],row['key'],row['rhs'],*(wider[int(row['key']),z]for z in range(4)))
        for row in read(out,'d6-right-keys.tsv')])
    ranking=[]
    for category in ('left','right','old'):
        order=sorted((idx for group,idx in example if group==category),
                     key=lambda idx:(-by_key[category,idx,3],idx))
        for rank,idx in enumerate(order[:24],1):
            ranking.append((category,rank,idx,*example[category,idx],
                            *(by_key[category,idx,z]for z in range(4))))
    table(out/'d6-next.tsv','panel rank key box class example measured_key rows improved '
          'previous remaining',ranking)
    focus(p,out)

    terms=Counter()
    with (out/'d6-one.tsv').open()as stream:
        next(stream)
        for line in stream:
            b,c,i,x,y,e,l,h,f,s,prior,A,B,C,U,V=map(int,line.split())
            r=b,c
            check(0<=V<=min(C,U)<=U<=min(A,B)<=max(A,B,C)<=prior,'invalid box 1 prices')
            v=[prior]*len(EARLY)+[A,min(A,B),U,V]
            charge(r,e,v)
            for j in range(len(EARLY),len(FIELDS)):action(j,v[j-1],v[j])
            for z,amount in enumerate((1,V<prior,not V,prior,A,B,C,U,V)):
                terms[r,e,z]+=amount
    table(out/'d6-box1.tsv','box class extra weight rows improved zero previous small '
          'large second across joint',[
              (*r,e,bills[r][e],*(terms[r,e,z]for z in range(9)))
              for r,e in sorted(old) if r in SMALL])

    rows=[]
    for i,(k,reserve,prior)in sorted(old.items()):
        r,e=i
        check(amounts[i][0]==prior,'different regional premise')
        rows.append((*r,k,e,reserve,*amounts[i]))
    table(out/'d6-receipts.tsv','box class k extra frozen '+' '.join(FIELDS),rows)
    ledger=[]
    exposure=Counter()
    for t in read(p.a33,'d6-ledgers.tsv'):
        a=key(t)
        ref=p.refs[a]
        v=int(t['joint'])
        prices=[v]*len(FIELDS)
        if ref in ALL:
            k=min(p.meta[q]for q in p.aliases[ref])
            raw=[0]*len(FIELDS)
            for index,copies in enumerate(p.copies[a]):
                for j,q in enumerate(amounts[ref,p.meta[a]+index-k]):
                    raw[j]+=copies*p.ways[a]*q
            check(raw[0]==v,'class ceiling already below witness total')
            prices=list(map(min,prices,raw))
        ledger.append((*a,*prices))
        exposure[ref,'prior']+=v
        exposure[ref,'final']+=prices[-1]
    totals=[sum(t[i]for t in ledger)for i in range(2,len(ledger[0]))]
    table(out/'d6-ledgers.tsv','box class '+' '.join(FIELDS),ledger)
    table(out/'d6-final.tsv','classes improved zero '+' '.join(FIELDS),[
        (len(ledger),sum(r[-1]<r[2]for r in ledger),sum(not r[-1]for r in ledger),*totals)])
    steps=[]
    panel={'transfer':'extension','small':'small','primary':'large','joint':'second'}
    for j,name in enumerate(FIELDS[1:],1):
        changed=sum(t[2+j]<t[1+j] for t in ledger)
        cost=effort.get(panel.get(name,name),(0,0))
        v,q=totals[j-1:j+1]
        steps.append((name,*cost,*(counts[j,z]for z in range(3)),changed,v,q,v-q))
    table(out/'d6-actions.tsv','action keys products rows improved zero classes before after saved',steps)
    ordered=sorted((r for r,k in exposure if k=='final'and exposure[r,k]),
                   key=lambda r:(-exposure[r,'final'],r))
    table(out/'d6-exposures.tsv','box class aliases previous sample cached extension '
          'frozen box1 outside joint',[
              (*r,len(p.aliases[r]),exposure[r,'prior'],*(segment[r,t,3]for t in range(3)),
               sum(v*bills[r][e]for (q,e),(k,v,w)in old.items()if r==q),
               exposure[r,'final']if r in SMALL else 0,
               exposure[r,'final']if r not in ALL else 0,exposure[r,'final'])for r in ordered])
    print('d6 upper',totals[-1],flush=True)
