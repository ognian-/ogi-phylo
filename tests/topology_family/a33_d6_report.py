"""Accounting for A33 d6 prices, with one action per block of newly priced rows."""
from collections import Counter
from a26_marked import check, key, read, table
from a28_d6 import weights
from a33_d6 import BOXES, MENUS, ROW_HEADER, prior_bills

MEASURES=('previous','right_only','bridge','base','best','margins','flow','joint')
STEPS=('zero126','box126','box134','box205','box204','box209','joint')
FIELDS=MEASURES[:-1]+STEPS
STATS='rows new_contexts reused compact aligned improved zero'
CENSUS='rows improved prior_weight remaining'


def phase(ref,e):
    return 0 if ref[0]==126 and not e else BOXES.index(ref[0])+1


def details(out):
    with (out/'d6-rows.tsv').open() as stream:
        check(tuple(stream.readline().split())==ROW_HEADER,'wrong d6 schema')
        n=0
        for line in stream:
            b,c,i,x,y,e,li,ri,small,exact,context,reuse,old,r,p,a,m,f,t=map(int,line.split())
            check(0<=t<=f<=m<=min(a,p)<=max(a,p)<=r<=old and old>0,
                  'nonmonotone A33 d6 prices')
            check(small in (0,1) and exact in (0,1) and reuse in (0,1) and (exact or t==f),
                  'invalid profile labels')
            if not reuse:n+=1
            check(0<context<=n and (reuse or context==n),'invalid context id')
            yield (b,c),i,x,y,e,li,ri,small,exact,context,reuse,(old,r,p,a,min(a,p),m,f,t)


def report(p,out):
    old=prior_bills(p)
    amounts={ref_e:[keep]*len(MEASURES) for ref_e,(k,keep,raw)in old.items()}
    bills={r:weights(p,r)for r in MENUS}
    census=Counter()
    choices=Counter()
    methods=Counter()
    profiles=Counter()
    grouped=Counter()
    for ref,rank,x,y,e,l,r,small,known,context,reused,values in details(out):
        money=bills[ref][e]
        start,end=values[0],values[-1]
        q=amounts[ref,e]
        for j,value in enumerate(values):q[j]+=value
        action=phase(ref,e)
        for j,value in enumerate((1,1-reused,reused,small,known,end<start,not end)):
            census[ref,e,j]+=value
            choices[action,j]+=value
        for j,value in enumerate((1,end<start,start*money,end*money)):
            grouped[small,known,j]+=value
        for side,profile in enumerate((l,r)):
            profiles[side,profile,0]+=1
            profiles[side,profile,1]+=money*end
        for j,flag in enumerate((values[1]<start,values[2]<values[1],values[3]<values[1],
                                  values[5]<values[4],values[6]<values[5],end<values[6])):
            methods[ref,j]+=flag
    # The final action replaces only A32 prefix rows. Keep this
    # reduction separate from the newly priced port terms throughout.
    tail=Counter()
    saving=Counter()
    for t in read(out,'d6-tail.tsv'):
        r,e=key(t),int(t['extra'])
        prior,end=int(t['previous']),int(t['joint'])
        saving[r,e]+=prior-end
        for j,value in enumerate((1,1,0,0,0,end<prior,not end)):
            choices[len(STEPS)-1,j]+=value
        for j,value in enumerate((1,end<prior,not end,*(int(t[k]) for k in
                ('previous','three','five','six','across','joint')))):
            tail[r,e,j]+=value
    table(out/'d6-retained.tsv','box class extra weight rows improved zero previous three '
          'five six across joint',[(*r,e,bills[r][e],*(tail[r,e,j]for j in range(9)))
                                    for r,e in sorted(saving)])
    rows=[]
    for (r,e),(k,keep,raw)in sorted(old.items()):
        q=amounts[r,e]
        check(q[0]==keep+raw,'incomplete baseline')
        stage=phase(r,e)
        check(0<=saving[r,e]<=keep,'negative retained contribution')
        rows.append((*r,k,e,keep,*q[:-1],*(q[-1] if j>=stage else q[0]
                    for j in range(len(STEPS)-1)),q[-1]-saving[r,e]))
    table(out/'d6-receipts.tsv','box class k extra retained '+' '.join(FIELDS),rows)
    table(out/'d6-sweep.tsv','box class extra '+STATS+' weight prior priced',[
        (*r,e,*(census[r,e,j]for j in range(7)),bills[r][e],bills[r][e]*raw,
         bills[r][e]*(amounts[r,e][-1]-keep))
        for (r,e),(k,keep,raw)in sorted(old.items())])
    table(out/'d6-comparisons.tsv','box class right_only bridge_vs_right base_vs_right '
          'margins_vs_best flow_vs_margins joint_vs_flow',[
              (*r,*(methods[r,j]for j in range(6)))for r in MENUS])
    table(out/'d6-coverage.tsv','compact aligned '+CENSUS,[
        (small,known,*(grouped[small,known,j] for j in range(4)))
        for small in (0,1)for known in (0,1)])
    next_rows=[]
    for side in (0,1):
        ids={i for j,i,k in profiles if side==j}
        for rank,i in enumerate(sorted(ids,key=lambda i:(-profiles[side,i,1],i))[:20],1):
            next_rows.append((('left','right')[side],rank,i,profiles[side,i,0],profiles[side,i,1]))
    table(out/'d6-next.tsv','side rank key rows weight',next_rows)
    lookup={((r[0],r[1]),r[3]):r[5:]for r in rows}
    ledger=[]
    exposure=Counter()
    base={key(r):int(r['joint'])for r in read(p.a32,'d6-ledgers.tsv')}
    for a,v in sorted(base.items()):
        ref=p.refs[a]
        q=[v]*len(FIELDS)
        if ref in MENUS:
            k=min(p.meta[t] for t in p.aliases[ref])
            costs=[0]*len(FIELDS)
            for i,copies in enumerate(p.copies[a]):
                for j,amount in enumerate(lookup[ref,p.meta[a]+i-k]):
                    costs[j]+=amount*copies*p.ways[a]
            check(min(v,costs[0])==v,'wrong prior class cap')
            q=list(map(min,q,costs))
        ledger.append((*a,*q))
        exposure[ref,'prior']+=v
        exposure[ref,'final']+=q[-1]
    table(out/'d6-ledgers.tsv','box class '+' '.join(FIELDS),ledger)
    totals=[sum(t[i] for t in ledger)for i in range(2,len(ledger[0]))]
    table(out/'d6-final.tsv','classes improved zero '+' '.join(FIELDS),[
        (len(ledger),sum(r[-1]<r[2]for r in ledger),sum(not r[-1]for r in ledger),*totals)])
    actions=[]
    start=totals[0]
    for j,name in enumerate(STEPS):
        i=2+FIELDS.index(name)
        end=totals[i-2]
        changed=sum(r[i]<r[2 if not j else i-1]for r in ledger)
        actions.append((name,*(choices[j,k]for k in range(7)),changed,start,end,start-end))
        start=end
    table(out/'d6-actions.tsv','action '+STATS+' classes before after saved',actions)
    ordered=sorted((r for r,k in exposure if k=='final'and exposure[r,k]),
                   key=lambda r:(-exposure[r,'final'],r))
    table(out/'d6-exposures.tsv','box class aliases previous retained new outside joint',[
        (*r,len(p.aliases[r]),exposure[r,'prior'],
         sum((keep-saving[ref,e])*bills[ref][e] for (ref,e),(k,keep,raw) in old.items() if r==ref),
         sum((amounts[ref,e][-1]-keep)*bills[ref][e]for (ref,e),(k,keep,raw) in old.items()if r==ref),
         0 if r in MENUS else exposure[r,'final'],exposure[r,'final'])for r in ordered])
    print('d6 upper',totals[-1],flush=True)
