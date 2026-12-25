"""Small paid controls for an unaffordable retry and an indivisible order."""
from collections import Counter
from itertools import product

from a15_founder import check
from t33_bills import bill
from t35_bills import deploy,closed,NO_CAP
from t35_rule import METHODS


def examples():
    trace = {}
    def row(stage,i,parent,p,n,left,t,profile,work,draws):
        tag = stage+str(i)
        trace[stage,i] = dict(state=tag,parent=parent,stage=stage,ordinal=i,
                         version='v'+tag,payment='paid'+str(left),grammar='g'+str(p)+str(n),
                         price=p,count=n,room=left,tbr=t,profile=profile,grammar_work=work,sample=draws)
        return tag
    a = row('trigger',0,'-',9,1,5,0,0,0,0)
    b = row('install',0,a,8,2,1,0,0,3,0)
    c = row('grant1',0,b,8,2,2,10,4,7,2)
    d = row('repair',0,c,8,2,0,10,4,10,2)
    library = []
    for i,(p,n,left,t) in enumerate([(7,8,0,20),(7,8,2,24),(8,15,4,23),(8,20,1,29)],1):
        for second,purchase,third in [('grant2','purchase','grant3'),('early','refill','return')]:
            g = row(second,i,d,p,n,left,t,9,16,4)
            h = row(purchase,i,g,p,n+left,0,t,9,20,4)
            row(third,i,h,7,n+left,1,t+10,14,25,6)
        row('late',i,'purchase1',7,max(8,n),left,t+10,14,25,6)
        library.append(dict(ordinal=i,gate=2,single_fee=3,full_fee=5,
                       single_price=8,single_count=i,full_price=p,full_count=n))
    signals = dict(early=library,late=library)
    v = dict(trial='example',panel='tiny',group=0,lane=0,screen=2,release=3,
             tolerance=1,wide=2,tolerance_fee=11,wide_fee=15,extra_release=1,
             retry_fee=20,tie=7,draws=8,test=3,scan=3)
    counts = Counter()

    def trial(m,limit=NO_CAP):
        return deploy(v,trace,signals,m,'example',limit,counts,[])

    for method in METHODS:
        for limits in product((0,10,20,30,39,45,100,3000000),(9,14,31,2000000),(10,25,31,11000000)):
            trial(method,limits)
        _,full,*_ = closed(v,trace,signals,method)
        r = trial(method)
        check(bill(r)==full and r['complete']==1,'standalone cap')
    check(trial('screen',(50,40,31))['phase']=='choice','vote must stay charged')
    check(trial('retry',(30,14,100))['winner']=='grant31','wrong truncated purchase')
    check(trial('protected',(100,40,100))['winner']=='grant31','missing protection')
    check(trial('retry')['winner']=='grant32','lost room tiebreak')
    check(trial('strict')['winner']=='grant31','strict gate ignored')
    check(trial('early-whole')['winner']=='return2','wrong archive preference')
    check(trial('late-single')['winner']=='late4','wrong singleton prediction')
    check(trial('early-full')['winner']=='return1','wrong set prediction')
    check(trial('early-whole',(65,40,100))['phase']=='choice','partial archive purchase')
    check(trial('late-whole',(75,40,100))['phase']=='late-choice','partial archive after refill')
    print('T35 controls',counts['plans'],'tiny budgets',flush=True)
