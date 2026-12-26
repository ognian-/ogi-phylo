"""Separate versus simultaneous exclusions on one physical parent."""
from collections import Counter
from pathlib import Path
from unittest.mock import patch
import sys
import a37_d2 as prior
from a15_d2_report import table
from a24_d2_verify import packed
from a35_d2 import check,records
from a35_d2_branches import flag_of
from a37_d2_screen import LEVEL
from a38_d2_screen import panels,problem,ARMS
from c37_sources import verify
from c38_sources import A37


def previous(data):
    verify(data,A37,37,{'d2'})
    _,before,ledger,branches=prior.previous(data)
    old=data/A37/'d2'
    prior.load(old,before,ledger,branches)
    return old,before,ledger,branches


def report(data,dest):
    old,before,ledger,branches=previous(data)
    arms=[]
    work={}
    for (arm,t,tag,cuts),r in zip(panels(data,dest),records(dest/'d2-cost.tsv'),strict=True):
        check((r['query'],r['status'])==(f'{arm}-{t}-{tag}','ok')and int(r['work'])>0 and
              0<int(r['bytes'])<=int(problem(data,arm,cuts).split()[1])and int(r['nanoseconds'])>0,
              'wrong veto price')
        work[arm,tag]=int(r['work'])
        if tag=='both':arms.append((arm,t,cuts))
    check([(a,t)for a,t,c in arms]==list(ARMS),'lost veto arm')
    by=branches.walk.aggregate()
    overlap=[]
    quotes=[]
    savings=[]
    paths=('a','b','separate','both')
    for arm,t,_ in arms:
        name=f'{arm}-{t}'
        leaf,flag=arm[1:],flag_of(arm)
        start=packed(old/f'charts/{name}.json')
        a,b,joint=[packed(dest/f'charts/{name}-{tag}.json') for tag in ('a','b','both')]
        check(not a-start and not b-start and not joint-a and not joint-b,'invalid veto counts')
        # Histograms have the same physical incidence bits. Uncounted
        # vetoes are the only difference, so inclusion-exclusion applies.
        left=a-joint
        right=b-joint
        common=start.copy()
        common.subtract(a)
        common.subtract(b)
        common.update(joint)
        check(min(common.values())>=0 and common+left+right+joint==start,'negative overlap')
        overlap.append((arm,t,len(start),len(joint),*(sum(x.values())for x in
                        (start,right,left,common,joint))))
        book=branches.walk.current[leaf,flag]
        old_price,x,y,z=[prior.histogram(data,branches,arm,h) for h in (start,a,b,joint)]
        debits=[Counter()for _ in paths]
        for k,inc in sorted(book.items()):
            g,u,s,side,trigger=k
            if u<11 or side or t!=trigger or s>LEVEL[leaf]:continue
            check(inc<=old_price[k] and z[k]<=min(x[k],y[k]),'damaged old quote')
            choices=[min(inc,n)for n in (x[k],y[k],min(x[k],y[k]),z[k])]
            quotes.append((arm,*k,inc,old_price[k],*choices))
            for debit,v in zip(debits,choices,strict=True):
                debit[g+3*flag,u,s]+=inc-v
        # Compare on the same incoming parent. A37 can already have
        # stronger surgery on other branches or an independent cap.
        reductions=[]
        for debit in debits:
            value=0
            for cell,inc in ledger.current[91].items():
                f,g,u,s=cell
                if u<11 or (g>=3)!=flag or s>LEVEL[leaf]:continue
                k=g,u,s
                check(by[k]>=debit[k]>=0,'overdraw')
                value+=ledger.weight[91][cell]*max(0,inc-by[k]+debit[k])
            reductions.append(value)
        i,j,h,m=reductions
        check(max(i,j)<=h<=m,'independent alternatives')
        savings.append((arm,t,work[arm,'a'],work[arm,'b'],work[arm,'both'],i,j,h,m,m-h))
    table(dest/'d2-overlap.tsv','arm trigger old_bins joint_bins old only_a_removed only_b_removed '
          'both_removed retained',overlap)
    table(dest/'d2-separate.tsv','arm reading primary slack side trigger incumbent previous '
          'a b separate both',quotes)
    table(dest/'d2-contrast.tsv','arm trigger work_a work_b work_joint save_a save_b '
          'save_separate save_joint gain',savings)
    # Only the simultaneous chart enters the inherited ledger.
    def simultaneous(f):
        if f.parent==dest/'charts':f=f.with_name(f.stem+'-both.json')
        return packed(f)
    with patch.object(prior,'packed',simultaneous):
        prior.credit(data,dest,old,before,ledger,branches,arms,'simultaneous','A38')
    for q,r in zip(savings,records(dest/'d2-actions.tsv'),strict=True):
        check(r['arm']==f'{q[0]}-{q[1]}' and int(r['saved'])<=q[-2],'combined credit')


if __name__=='__main__':
    report(*map(Path,sys.argv[1:]))
