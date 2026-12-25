"""Compare sealed forecasts with physical reissues and settle all branches.

The quote is a decision input. Authorization requires a new live receipt.
The two completed local paths have a common paid prefix only up to repair.
"""
from collections import Counter,defaultdict
from pathlib import Path
from tempfile import TemporaryDirectory
import sys
from a15_founder import check
from a15_founder_native import read
from t29_live_open import save
from t33_bills import ZERO,add,bill,charge,fits,paths
from t34_bills import Budget,NO_CAP,delta
from t35_bills import closed,summed
from t35_rule import LIMITS,ordinary
from t36_forecast import CONSTANT,METHODS,choose,forecast,receipt,score

T35 = 'larch3-A35-B35.uaa3dHT0/temporal'
LOCAL = ('first','tolerance','retry','always','extra','both','four')
FIXED = ('primary','previous','mid','half','tight','unlimited')


def merit(r):
    return int(r['price']),-int(r['count']),-int(r['room'])


def validation(root,folder,redo=False):
    vault = folder/'forecast'
    check((vault/'frozen.sha256').read_text()==receipt(vault,folder),'forecast lock')
    if redo:
        with TemporaryDirectory() as work:
            forecast(root,folder,Path(work))
            for f in ('quotes.tsv','decisions.tsv'):
                check((Path(work)/f).read_bytes()==(vault/f).read_bytes(),'changed forecasts')
    local,extra = paths(folder/'live'),paths(folder/'extension')
    prices = defaultdict(list)
    for r in read(vault/'quotes.tsv'):
        trial,i = r['trial'],int(r['ordinal'])
        prices[trial].append(r)
        a = extra[trial]['early',i]
        b = extra[trial]['refill',i]
        prev = local[trial]['repair',0]
        check(a['parent']==prev['state']==r['parent'] and prev['version']==r['version'] and
              b['parent']==a['state'] and r['buy']==b['buy'],'wrong issued buy')
        for field in ('price','count','grammar','payment','room'):
            check(a[field]==r[field] and b[field]==r['new_'+field],'changed '+field)
    decisions = {}
    for r in read(vault/'decisions.tsv'):
        k = r['trial'],r['access'],r['mode']
        choice = tuple(int(r[q]) for q in ('ordinal','bill','quoted'))
        check(k not in decisions and choice==choose(prices[k[0]],*k[1:]),'wrong locked order')
        decisions[k] = choice
    check(set(prices)==set(local)<=set(extra) and len(local)==80 and len(decisions)==80*2*len(METHODS),'missing visit')
    return local,extra,prices,decisions


def history(folder):
    """T35 calibration. Recover the eight strictly larger refill counts."""
    items = defaultdict(dict)
    for r in read(folder/'live/t35-early.tsv'):
        items[r['trial']][int(r['ordinal'])] = r['entry']
    rows = []
    for trial,x in paths(folder/'extension').items():
        if trial not in items:
            continue
        a = min(range(1,5),key=lambda j:merit(x['early',j]))
        b = min(range(1,5),key=lambda j:merit(x['refill',j]))
        u,v = (x['refill',j] for j in (a,b))
        if merit(v)[:2] < merit(u)[:2]:
            rows.append(dict(trial=trial,early=items[trial][a],refill=items[trial][b],
                             before=u['count'],after=v['count'],price=u['price']))
            check(u['price']==v['price'],'changed calibration score')
    check(len(rows)==8,'T35 reversal count')
    return rows


def replay(v,x,offers,decision,access,m,label,cap,counts,log):
    account = Budget(v,m+'-'+access,label,cap,counts,log)
    current = x['trigger',0]
    repair = x['repair',0]
    phase = 'trigger'
    plan = []
    n = bought = done = quoted = missing = refused = 0
    denied = ZERO

    def pay(source,targets,fee,stage):
        nonlocal phase,refused,denied
        amount = add(summed([charge(source,r) for r in targets]),(0,0,fee))
        action = stage+''.join('/'+r['state'] for r in targets)
        direct = add(summed([delta(source,r) for r in targets]),(0,0,fee))
        total = add(summed(plan),direct)
        funded = account.pay(source,current,action,amount)
        check(funded==fits(total,cap),'wrong budget decision')
        if not funded:
            refused = 1
            denied = direct
            return False
        plan.append(direct)
        check(total==account.spent,'branch drift')
        phase = stage
        return True

    def step(y):
        nonlocal current
        if not pay(current,[y],0,y['stage']):
            return False
        current = y
        return True

    def settle():
        nonlocal current,n,bought,done,quoted,missing
        for stage in ('install','grant1','repair'):
            if not step(x[stage,0]):
                return
        if access=='local':
            seq,screen = ordinary(v,'always' if m in ('extra','both') else m)
            if screen and not pay(repair,[],screen,'screen'):
                return
            if m=='extra':
                seq = seq[1:]
            if m=='both':
                for i in seq:
                    # An indivisible order per complete path. Rebate only the
                    # sample already paid in the shared screen. Never reset
                    # the incumbent when testing the alternative.
                    r = x['grant3',i]
                    y,z = x['grant2',i],x['purchase',i]
                    chain = summed([charge(repair,y),charge(y,z),charge(z,r)])
                    check(chain==delta(repair,r),'complete charge drift')
                    adjust = int(done>0)+int(repair['sample'])-int(y['sample'])
                    amount = add(chain,(0,0,adjust))
                    direct = add(delta(repair,r),(0,0,adjust))
                    accepted = account.pay(repair,current,r['state'],amount)
                    check(accepted==fits(add(summed(plan),direct),cap),'wrong complete decision')
                    if not accepted:
                        return 'denied',direct
                    plan.append(direct)
                    if not done or merit(r)<merit(current):
                        current = r
                    n += 1
                    bought += 1
                    done += 1
                return
            for i in seq:
                y = x['grant2',i]
                adjust = int(n>0)+(int(repair['sample'])-int(y['sample']) if screen else 0)
                if not pay(repair,[y],adjust,'grant2'):
                    break
                if not n or merit(y)<merit(current):
                    current = y
                n += 1
            if n:
                i = int(current['ordinal'])
                bought = int(step(x['purchase',i]))
                done = int(bought and step(x['grant3',i]))
            return

        pick,fee,k = decision
        frame = [int(r['ordinal']) for r in offers if access=='full' or r['entry']!=CONSTANT]
        if not pay(repair,[],fee,'quote'):
            return
        quoted = k
        if m=='constant' and not pick:
            missing = 1
            return
        seq = frame if m in ('whole','all-refills') else [pick]
        check(set(seq)<=set(frame),'excluded source')
        rows = [x['early',i] for i in seq]
        if not pay(repair,rows,len(rows)-1,'early'):
            return
        n = len(rows)
        current = min(rows,key=merit)
        if m=='no-buy':
            return
        if m=='all-refills':
            # Buy on all resulting states together or keep the best
            # second grant. Each refill has its own authorization.
            refills = [x['refill',i] for i in seq]
            amount = add(summed([charge(y,z) for y,z in zip(rows,refills,strict=True)]),(0,0,n-1))
            direct = add(summed([delta(y,z) for y,z in zip(rows,refills,strict=True)]),(0,0,n-1))
            action = '+'.join(y['version']+'/'+z['state'] for y,z in zip(rows,refills,strict=True))
            accepted = account.pay(repair,current,action,amount)
            check(accepted==fits(add(summed(plan),direct),cap),'wrong joint decision')
            if not accepted:
                return 'denied',direct
            plan.append(direct)
            bought = n
            current = min(refills,key=merit)
        else:
            if not step(x['refill',int(current['ordinal'])]):
                return
            bought = 1
        done = int(step(x['return',int(current['ordinal'])]))

    out = settle()
    if out:
        refused,denied = 1,out[1]
    account.check()
    check(account.spent==summed(plan) and fits(account.spent,cap),'overdraft')
    if access=='local' and m not in ('both','extra'):
        state,work,_,attempts,_,_,product,end = closed(v,x,{},m,cap)
        check(state==current and work==account.spent and len(attempts)==n and
              bought==int(bool(product)) and done==int(bool(end)),'T35 local mismatch')
    return dict(trial=v['trial'],panel=v['panel'],group=v['group'],access=access,mode=m,cap=label,
                attempts=n,quoted=quoted,refills=bought,complete=done,missing=missing,
                refused=refused,deferred=','.join(map(str,denied)),stage=current['stage'],
                ordinal=current['ordinal'],price=int(current['price']),count=int(current['count']),
                room=int(current['room']),winner=current['version'],tbr=account.spent[0],
                profile=account.spent[1],grammar=account.spent[2])


def campaign(root,folder,dest,redo=False):
    dest.mkdir(exist_ok=True,parents=True)
    local,extra,prices,decisions = validation(root,folder,redo)
    save(dest/'t36-old.tsv',history(root/T35))
    totals = defaultdict(Counter)
    logs,results,reversals = [],[],[]
    for v in read(folder/'live/t35-screens.tsv'):
        t = v['trial']
        x = local[t]|extra[t]
        for access in ('local','full','remove'):
            policies = LOCAL if access=='local' else METHODS
            allcost = {}
            limits = {k:LIMITS[k] or NO_CAP for k in FIXED}
            for m in policies:
                for label in ('unlimited',):
                    r = replay(v,x,prices[t],decisions.get((t,access,m)),access,m,label,
                               NO_CAP,totals[access,m,label],logs)
                    check(not r['refused'],'refused with infinite resources')
                    allcost[m] = tuple(r[k] for k in ('tbr','profile','grammar'))
                    results.append(r)
            if access!='local':
                a,b = (decisions[t,access,k][0] for k in ('immediate','refill'))
                for k in ('early','refill','return'):
                    u,z = x[k,a],x[k,b]
                    reversals.append(dict(trial=t,panel=v['panel'],group=v['group'],access=access,
                        stage=k,immediate=prices[t][a-1]['entry'][:6],after=prices[t][b-1]['entry'][:6],
                        price_a=u['price'],count_a=u['count'],price_b=z['price'],count_b=z['count'],
                        changed=int(a!=b),better=int(merit(z)[:2]<merit(u)[:2]),
                        worse=int(merit(z)[:2]>merit(u)[:2])))
            limits.update({k:allcost[k] for k in (('tolerance','four','always','both') if
                          access=='local' else ('immediate','refill','whole','all-refills'))})
            for label,cap in limits.items():
                if label=='unlimited':
                    continue
                for m in policies:
                    r = replay(v,x,prices[t],decisions.get((t,access,m)),access,m,label,
                               cap,totals[access,m,label],logs)
                    if m==label:
                        check(not r['refused'],'matched budget')
                    results.append(r)
    check(len(results)==80*10*(len(LOCAL)+2*len(METHODS)),'missing results')
    save(dest/'paths.tsv',results)
    save(dest/'t36-reversals.tsv',reversals)
    save(dest/'t36-tickets.tsv',[dict(access=a,mode=m,cap=c,**{k:z[k] for k in
            ('plans','committed','refused','short','stale','wrong_scope','wrong_grammar','wrong_paid','wrong_pending')})
            for (a,m,c),z in totals.items()])
    save(dest/'transactions.tsv',logs)
    groups = defaultdict(Counter)
    table = {(r['trial'],r['access'],r['mode'],r['cap']):r for r in results}
    for r in results:
        a,c,m,t = (r[k] for k in ('access','cap','mode','trial'))
        ref = 'tolerance' if a=='local' else 'refill'
        q = table[t,a,ref,c]
        u = table[t,a,ref,'unlimited']
        for panel in ('all',r['panel']):
            z = groups[panel,a,c,m]
            z['trials'] += 1
            z['done'] += int(bool(r['complete']))
            z['twice'] += int(r['complete']==2)
            for k in ('tbr','profile','grammar','quoted','refused','attempts','missing','refills'):
                z[k] += r[k]
            z['equal'] += int(merit(r)[:2]==merit(q)[:2])
            z['better'] += int(merit(r)[:2]<merit(q)[:2])
            z['worse'] += int(merit(r)[:2]>merit(q)[:2])
            z['equal_full'] += int(merit(r)[:2]==merit(u)[:2])
            z['paired'] += int(bool(r['complete'] and q['complete']))
            z['equal_done'] += int(bool(r['complete'] and q['complete']) and merit(r)[:2]==merit(q)[:2])
    save(dest/'t36-plans.tsv',[dict(panel=p,access=a,cap=l,mode=m,**z) for (p,a,l,m),z in groups.items()])
    for t in local:
        for a in ('full','remove'):
            for first,second in [('immediate','whole'),('refill','all-refills'),('refill','conditional')]:
                check(table[t,a,first,'unlimited']['winner']==table[t,a,second,'unlimited']['winner'],
                      'live decision changed')


if __name__=='__main__':
    campaign(*map(Path,sys.argv[1:4]),redo='--redo' in sys.argv)
