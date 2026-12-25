"""Debit radar for branch-specific vetoes. Sum only disjoint branch and trigger cells."""
from collections import Counter
from pathlib import Path
import sys
from a15_d2_report import table
from a24_d2_verify import packed
from a35_d2 import check,records
from a35_d2_branches import flag_of,payment
from a35_d2_report import BOXES
from a36_d2 import restore
from a36_d2_losses import A35,ARMS
from a37_d2_native import issue,problem
from a37_d2_screen import LEVEL
from c36_debits import d2
from c37_sources import A36,verify


def previous(data):
    verify(data,A36,36,{'d2'})
    old=data/A36/'d2'
    before,ledger,branches,_=restore(data,old)
    load(old,before,ledger,branches)
    return old,before,ledger,branches


def load(old,before,ledger,branches):
    for r in records(old/'d2-quotes.tsv'):
        b=int(r['box'])
        k=tuple(int(r[q])for q in ('fee','group','primary','slack'))
        check(ledger.current[b][k]==int(r['incumbent'])and
              ledger.weight[b][k]==int(r['ways']),'wrong predecessor quote')
        ledger.current[b][k]=int(r['selected'])
    arms={r['step']:r['arm'][:3]for r in records(old/'d2-actions.tsv')}
    for r in records(old/'d2-branches.tsv'):
        flag=flag_of(arms[r['step']])
        k=tuple(map(int,(r[j]for j in ('reading','primary','slack','side','trigger'))))
        book=branches.walk.current[r['leaf'],flag]
        check(book[k]==int(r['incumbent']),'lost branch')
        book[k]=int(r['selected'])
    for b in BOXES:
        before[b]=ledger.total(b)
    prior=list(records(old/'d2-upper.tsv'))
    check(before=={int(r['box']):int(r['best'])for r in prior[:-1]} and
          sum(before.values())==int(prior[-1]['best']),'wrong previous parent')
    for k in ('quotes','branches','priority'):
        ledger.log[k].clear()


def histogram(data,branches,arm,hist):
    leaf=arm[1:]
    need,no,test,losses=branches.walk.plans[leaf][1]
    matches=branches.proofs.pairs_for(arm) if arm[0] in 'uv' else ()
    totals=Counter()
    for (c,i,j,m,r),n in hist.items():
        marks=i,j,m,r
        pay=payment(marks)
        if pay>LEVEL[leaf]:continue
        side,names=divmod((c&511)//32,len(need)+1)
        if names!=len(need) or side:continue
        trigger=c//16%2
        if arm[0]in'uv' and not trigger:continue
        mask=c>>9
        if any(branches.proofs.charges[q]for x,a,b,q in matches if x&mask==x):continue
        q=branches.proofs.request(arm,leaf,side,trigger,mask,marks)
        extra=0 if trigger else 2 if 1 in (i,r) else int(j==1)
        due=pay+max(extra,branches.proofs.charges[q])
        for reading,digits in enumerate(losses[side]):
            for h in range(due+sum(digits),LEVEL[leaf]+1):
                totals[reading,c%16,h,side,trigger]+=n
    return totals


def credit(data,dest,old,before,ledger,branches,arms,mode='cherry',label='A37'):
    after=before.copy()
    actions=[]
    counts=[]
    branches.priorities(label+'-in')
    for step,(arm,trigger,cuts) in enumerate(arms,1):
        name=f'{arm}-{trigger}'
        leaf,flag=arm[1:],flag_of(arm)
        hist=packed(dest/f'charts/{name}.json')
        initial=packed(data/A35/f'charts/91-{arm}-1.json')
        check(not hist-initial,'unlicensed incidence')
        prior=histogram(data,branches,arm,initial)
        quote=histogram(data,branches,arm,hist)
        check(not quote-prior,'more eligible bins')
        book=branches.walk.current[leaf,flag]
        hits=changes=0
        for k,inc in sorted(book.items()):
            g,u,s,side,t=k
            if u<11 or side or t!=trigger or s>LEVEL[leaf]:continue
            check(inc<=prior[k],'wrong earlier branch')
            selected=book[k]=min(inc,quote[k])
            ledger.log['branches'].append((step,leaf,*k,inc,prior[k],prior[k],quote[k],selected))
            hits+=1
            changes+=int(selected<inc)
        amounts=branches.walk.aggregate()
        for cell,inc in sorted(ledger.current[91].items()):
            f,g,u,s=cell
            if u<11 or (g>=3)!=flag or s>LEVEL[leaf]:continue
            direct=sum(v for (tag,bit),cells in branches.walk.current.items()if bit==flag
                       for (c,m,r,side,t),v in cells.items() if (c+3*bit,m,r)==(g,u,s))
            new=amounts[g,u,s]
            check(direct==new,'overlapping exchange')
            ledger.current[91][cell]=min(new,inc)
            ledger.log['quotes'].append((step,91,*cell,ledger.weight[91][cell],inc,new,min(new,inc),mode))
        was=after[91]
        after[91]=ledger.total(91)
        actions.append((step,91,name,was,after[91],was-after[91]))
        counts.append((name,len(cuts),len(initial),len(hist),sum(initial.values())-sum(hist.values()),hits,changes))
    branches.priorities(label)
    residual=Counter()
    for b in BOXES:
        check(ledger.total(b)==after[b]<=before[b],'unexpected debit')
        for k,v in ledger.current[b].items():
            f,g,u,s=k
            residual[b,f,s]+=v*ledger.weight[b][k]
    table(dest/'d2-upper.tsv','box previous best',
          [(b,before[b],after[b])for b in sorted(before)]+[('all',sum(before.values()),sum(after.values()))])
    table(dest/'d2-actions.tsv','step box arm before after saved',actions)
    table(dest/'d2-coverage.tsv','arm cuts old_bins bins removed hits improved',counts)
    table(dest/'d2-branches.tsv','step leaf reading primary slack side trigger incumbent ordinary paired '
          'proposed selected',ledger.log['branches'])
    table(dest/'d2-quotes.tsv','step box fee group primary slack ways incumbent proposed selected tariff',
          ledger.log['quotes'])
    table(dest/'d2-priority.tsv','stage leaf ambiguous slack weight',ledger.log['priority'])
    table(dest/'d2-residual.tsv','box fee slack weight',
          [(*k,v)for k,v in sorted(residual.items(),key=lambda z:-z[1])if v])
    d2(old,dest)
    print('d2 upper',sum(after.values()),flush=True)


def report(data,dest):
    old,before,ledger,branches=previous(data)
    arms=list(issue(dest))
    for (arm,trigger,cuts),r in zip(arms,records(dest/'d2-cost.tsv'),strict=True):
        check((r['query'],r['status'])==(f'{arm}-{trigger}','ok')and int(r['work'])>0 and
              0<int(r['bytes'])<=int(problem(data,arm,cuts).split()[1])and int(r['nanoseconds'])>0,
              'wrong veto price')
    credit(data,dest,old,before,ledger,branches,arms)


if __name__=='__main__':
    report(*map(Path,sys.argv[1:]))
