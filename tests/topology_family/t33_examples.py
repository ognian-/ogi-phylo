"""Small fixed T33 counterexamples for limits, paid forecasts and tied retries."""
from collections import Counter
from itertools import product

from a15_founder import check
from t33_bills import deploy,bill,independent
from t33_rule import METHODS


def examples():
    # Grants one, two and four tie at the second step. Their future
    # purchase capacity differs. Grant three is a tempting volume loss.
    path = {}
    def event(stage,i,parent,p,n,left,t,profile,work,draws):
        tag = stage+str(i)
        path[stage,i] = dict(state=tag,parent=parent,stage=stage,ordinal=i,
                            version='v'+tag,payment='paid'+str(left),grammar='g'+str(p)+str(n),
                            price=p,count=n,room=left,tbr=t,profile=profile,grammar_work=work,sample=draws)
        return tag
    a = event('trigger',0,'-',9,1,5,0,0,0,0)
    b = event('install',0,a,8,2,1,0,0,3,0)
    c = event('grant1',0,b,8,2,2,10,4,7,2)
    d = event('repair',0,c,8,2,0,10,4,10,2)
    for i,(left,t) in enumerate([(0,20),(2,24),(5,23),(4,29)],1):
        m = 7 if i==3 else 8
        g = event('grant2',i,d,7,m,left,t,9,16,4)
        h = event('purchase',i,g,7,m+left,0,t,9,20,4)
        event('grant3',i,h,7,m+left,1,t+10,14,25,6)
    v = dict(trial='example',panel='tiny',group=0,lane=0,screen=2,release=3,neutral=1,
             fullscan=2,lead=2,tie=7,draws=8,test=3,full=9,scan=3)
    counts = Counter()
    def trial(m,limit):
        return deploy(v,path,m,'example',limit,counts,[])
    for method in METHODS:
        for limits in product((0,10,20,30,39,45,100),(9,14,31),(10,25,31,100)):
            trial(method,limits)
        _,full,_,_ = independent(v,path,method)
        r = trial(method,full)
        check(bill(r)==full and r['complete']==1,'standalone cap')
    check(trial('screen',(50,40,31))['stage']=='choice','vote must stay charged')
    check(trial('screen',(23,40,100))['grammar_work']==31,'unfunded grant refunded its screen')
    check(trial('four',(30,14,100))['winner']=='grant31','wrong truncated purchase')
    check(trial('two',(100,40,100))['winner']=='grant32','lost room tiebreak')
    check(trial('four',(100,40,100))['winner']=='grant34','wrong room priority')
    check(trial('earliest',(100,40,100))['winner']=='grant31','wrong earliest priority')
    check(trial('four',(100,40,100))['tbr']==76,'unpaid sibling')
    print('T33 controls',counts['plans'],'tiny budgets',flush=True)
