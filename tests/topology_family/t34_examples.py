"""Small funding controls with a second seed and a retained incumbent."""
from collections import Counter
from itertools import product

from a15_founder import check
from t33_bills import bill
from t34_bills import deploy,closed,NO_CAP
from t34_rule import METHODS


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
    for i,(p,n,left,t) in enumerate([(7,8,0,20),(7,8,2,24),(8,15,4,23),(8,20,1,29)],1):
        g = row('grant2',i,d,p,n,left,t,9,16,4)
        h = row('purchase',i,g,p,n+left,0,t,9,20,4)
        row('grant3',i,h,7,n+left,1,t+10,14,25,6)
    v = dict(trial='example',panel='tiny',group=0,lane=0,screen=2,release=3,neutral=1,
             optional=2,tolerance=2,wide=3,optional_fee=3,tolerance_fee=11,wide_fee=15,
             tie=7,draws=8,test=3,scan=3)
    counts = Counter()

    def trial(m,limit=NO_CAP):
        return deploy(v,trace,m,'example',limit,counts,[])

    for method in METHODS:
        for limits in product((0,10,20,30,39,45,100,3000000),(9,14,31,2000000),(10,25,31,11000000)):
            trial(method,limits)
        _,full,*_ = closed(v,trace,method)
        r = trial(method)
        check(bill(r)==full and r['complete']==1,'standalone cap')
    check(trial('screen',(50,40,31))['phase']=='choice','vote must stay charged')
    check(trial('four',(30,14,100))['winner']=='grant31','wrong truncated purchase')
    check(trial('reserve',(100,40,100))['winner']=='grant31','missing protection')
    check(trial('four')['winner']=='grant32','lost room tiebreak')
    check(trial('duo')['winner']=='grant33','wrong alternative')
    check(trial('swap')['winner']=='grant33','wrong swap')
    check(trial('any')['winner']=='grant33','wrong broad gate')
    check(trial('duo',(2200000,2000000,11000000))['attempts']==4 and
          trial('pair',(2200000,2000000,11000000))['attempts']==1,'second reservation lost')
    # A full bundle that fails by one unit cannot displace the retained
    # incumbent or leave any partial payment on the other sibling.
    trace['grant3',3]['tbr'] = 2000023
    cap = bill(trial('duo'))[0]-1,2000000,11000000
    r = trial('duo',cap)
    check(r['winner']=='grant32' and not r['extra_tbr'] and not r['promoted'],'partial bundle')
    trace['grant3',3].update(tbr=33,price=8)
    check(trial('duo')['winner']=='grant32' and trial('swap')['winner']=='grant22',
          'worse incumbent displaced')
    trace['grant2',3]['room'] = 1
    check(trial('any')['alt']==4 and not trial('duo')['alt'],'room threshold')
    print('T34 controls',counts['plans'],'tiny budgets',flush=True)
