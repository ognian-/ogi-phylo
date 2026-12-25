"""Restore every parent and credit register and reprice two disjoint boxes."""
from collections import Counter
from pathlib import Path
import sys
from a15_d2_report import table
from a24_d2_verify import packed
from a29_d2_report import tariff
from a35_d2 import check,records,PUB
from a35_d2_branches import flag_of
from a35_d2_report import trial,BOXES
from a35_d2_verify import basis,options,prices
from a36_d2_losses import A35,ARMS,setup
from a36_d2_wide import wide


def restore(data,dest):
    old=data/A35
    ledger,branches,wanted=setup(data,dest,ARMS)
    prior=list(records(old/'d2-upper.tsv'))
    before={int(r['box']):int(r['best'])for r in prior[:-1]}
    check(len(before)==97 and sum(before.values())==int(prior[-1]['best']),'missing parent')
    for r in records(old/'d2-quotes.tsv'):
        b=int(r['box'])
        k=tuple(int(r[q])for q in ('fee','group','primary','slack'))
        check(ledger.current[b][k]==int(r['incumbent'])and
              ledger.weight[b][k]==int(r['ways']),'wrong A35 quote chain')
        ledger.current[b][k]=int(r['selected'])
    for b in BOXES:check(ledger.total(b)==before[b],'wrong A35 cap')
    arms={r['step']:r['action'].split('-')[1]for r in records(old/'d2-actions.tsv')}
    for r in records(old/'d2-branches.tsv'):
        flag=flag_of(arms[r['step']])
        k=tuple(map(int,(r[j]for j in ('reading','primary','slack','side','trigger'))))
        book=branches.walk.current[r['leaf'],flag]
        if r['incumbent']=='-':
            check(k[2]==4 and k not in book,'duplicate grade')
        else:check(book[k]==int(r['incumbent']),'changed branch')
        book[k]=int(r['selected'])
    for k in ('branches','priority'):ledger.log[k].clear()
    branches.priorities('A35')
    old_charges=branches.proofs.charges.copy()
    for r in records(dest/'d2-loss.tsv'):
        z=int(r['id'])
        limit=wanted.pop(z)
        debit=int(r['debit'])
        check(old_charges[z]==int(r['old'])<=debit<=limit==int(r['limit']),'loss accounting')
        branches.proofs.charges[z]=debit
    check(not wanted,'unquoted loss')
    return before,ledger,branches,old_charges


def independent(data,old,b,prior):
    read=options(data,b)
    current,weights=basis(data,old,b,read)
    for r in records(old/'d2-quotes.tsv'):
        if int(r['box'])!=b:continue
        k=tuple(int(r[q])for q in ('fee','group','primary','slack'))
        check(weights[k]==int(r['ways'])and current[k]==int(r['incumbent']),'independent quote')
        current[k]=int(r['selected'])
    check(sum(v*weights[k]for k,v in current.items())==prior,'old whole box')
    return read,current,weights


def wide_price(data,dest,ledger,before):
    folder=data/A35
    receipts=list(records(dest/'d2-cost.tsv'))
    for r,(name,bonus,s)in zip(receipts,wide(data,dest),strict=True):
        check((r['query'],r['status'])==(name,'ok')and int(r['work'])>0 and
              0<int(r['bytes'])<=16<<30 and int(r['nanoseconds'])>0,'unpaid chart')
    hist=packed(dest/'charts/3-wide-2.json')
    free=packed(dest/'charts/3-wide-2-free.json')
    loose=Counter()
    for (u,*v),n in hist.items():loose[0,*v]+=n
    check(not loose-free,'free projection')
    extra=trial(data,'four',3,'wide',2,16,hist,free)
    table(dest/'d2-wide.tsv','query terms named filtered loose',[
        ('3-wide-2',len(hist),sum(hist.values()),sum(v for k,v in hist.items()
          if sum(max(0,x-2)for x in k[1:])==2),sum(free.values()))])
    read,current,ways=independent(data,folder,3,before)
    counts=Counter()
    for k,value in hist.items():
        charge=sum(max(0,t-2)for t in k[1:])
        counts[k[0],charge]+=value
    volume,bank=read(-1)
    audit=prices({**bank,'1236':(2,counts)})
    for cell,v in sorted(ledger.current[3].items()):
        f,g,u,s=cell
        check(v==current[cell]and ledger.weight[3][cell]==ways[cell],'wrong wide receipt')
        if g!=-1 or u<16:continue
        size,charts=ledger.bank(3,g)
        new,receipt=tariff(size,{**charts,'1236':extra},u,s)
        check(audit(u,s,volume[u])==new,'independent wide tariff')
        ledger.current[3][cell]=min(new,v)
        ledger.log['quotes'].append((0,3,*cell,ways[cell],v,new,min(new,v),receipt))
    return sum(ways[k]*v for k,v in ledger.current[3].items())


def exchange(data,dest,ledger,branches,old_charges,before):
    read,current,ways=independent(data,data/A35,91,before)
    logs=[]
    for step,arm in enumerate(ARMS,1):
        previous=ledger.total(91)
        flag=flag_of(arm)
        tag=arm[1:]
        high=0 if arm[0]in'uv'else 1
        # Independently enumerate the slack remaining for each of the
        # three attachments, counting each histogram entry at most once.
        checkbook=Counter()
        original=Counter()
        for leaf,side,t,u,pay,i,j,r,z,pairs,v in branches.rows[step]:
            for group,digits in enumerate(branches.walk.plans[leaf][1][3][side]):
                for s in range(high+1):
                    free=s-pay-sum(digits)
                    if free<0 or (not t and free<max(2*(i==1),2*(r==1),int(j==1))):continue
                    if any(old_charges[q]for q in pairs):continue
                    if free>=old_charges[z]:original[group,u,s,side,t]+=v
                    if free>=branches.proofs.charges[z]:checkbook[group,u,s,side,t]+=v
        old_book=branches.walk.current[tag,flag].copy()
        amounts=branches.apply(step,arm,1,11)[0]
        book=branches.walk.current[tag,flag]
        for k,v in old_book.items():
            g,u,s,side,t=k
            selected=u>=11 and s<=high and not (high==0 and (side or not t))
            if selected:
                check(v<=original[k]and book[k]==min(v,checkbook[k]),'wrong incidence debit')
            else:check(book[k]==v,'unpriced branch')
        for cell,inc in sorted(ledger.current[91].items()):
            f,g,u,s=cell
            check(inc==current[cell]and ways[cell]==ledger.weight[91][cell],'different register')
            if u<11 or (g>=3)!=flag or s>high:continue
            direct=sum(v for (name,t),chart in branches.walk.current.items()if t==flag
                       for (c,m,r,side,p),v in chart.items()if (c+3*t,m,r)==(g,u,s))
            new=amounts[g,u,s]
            check(direct==new,'non-disjoint exchange')
            ledger.current[91][cell]=current[cell]=min(inc,new)
            ledger.log['quotes'].append((step,91,*cell,ways[cell],inc,new,min(inc,new),'loss'))
        after=ledger.total(91)
        check(after==sum(current[k]*ways[k]for k in current),'lost branch')
        logs.append((step,91,arm,previous,after,previous-after))
    branches.priorities('A36')
    return logs


def report(data,dest):
    before,ledger,branches,prior=restore(data,dest)
    ledger.log['quotes'].clear()
    wide_cap=wide_price(data,dest,ledger,before[3])
    actions=[(0,3,'wide',before[3],wide_cap,before[3]-wide_cap)]
    actions.extend(exchange(data,dest,ledger,branches,prior,before[91]))
    after=before.copy()
    residual=Counter()
    for b in BOXES:
        after[b]=ledger.total(b)
        for k,v in ledger.current[b].items():
            f,g,u,s=k
            residual[b,f,s]+=v*ledger.weight[b][k]
    check(sum(a[-1]for a in actions)==sum(before.values())-sum(after.values())and
          all(0<=after[b]<=before[b]for b in after),'upper reconstruction')
    table(dest/'d2-upper.tsv','box previous best',
          [(b,before[b],after[b])for b in sorted(before)]+[('all',sum(before.values()),sum(after.values()))])
    table(dest/'d2-actions.tsv','step box arm before after saved',actions)
    table(dest/'d2-branches.tsv','step leaf reading primary slack side trigger incumbent ordinary paired '
          'proposed selected',ledger.log['branches'])
    table(dest/'d2-quotes.tsv','step box fee group primary slack ways incumbent proposed selected tariff',
          ledger.log['quotes'])
    table(dest/'d2-priority.tsv','stage leaf ambiguous slack weight',ledger.log['priority'])
    table(dest/'d2-residual.tsv','box fee slack weight',
          [(*k,v)for k,v in sorted(residual.items(),key=lambda z:-z[1])if v])
    print('d2 upper',sum(after.values()),flush=True)


if __name__=='__main__':report(*map(Path,sys.argv[1:]))
