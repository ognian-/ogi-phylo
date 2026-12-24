"""Pay the next action against a literal vector cap without borrowing between siblings."""
from collections import Counter,defaultdict

from a15_founder import check
from a15_founder_native import read
from t29_live_open import save
from t33_rule import LIMITS,METHODS,RETRIES,priority
from u30_account import Account,key

COST = ('tbr','profile','grammar_work')
ZERO = (0,0,0)
FILES = ('t33-funding.tsv','t33-veto.tsv','budgets.tsv','transactions.tsv')


def bill(r):
    return tuple(int(r[k]) for k in COST)


def add(a,b):
    return tuple(x+y for x,y in zip(a,b,strict=True))


def fits(what,cap):
    return all(0<=x<=n for x,n in zip(what,cap,strict=True))


def charge(old,r,extra=0):
    check(old['state']==r['parent'],'wrong receipt parent')
    return tuple(y-x+z for x,y,z in zip(bill(old),bill(r),(0,0,extra),strict=True))


def cost_of_vote(v,method):
    if method in RETRIES:
        return 0
    overhead = int(v['draws'])+3
    if method=='release':
        return overhead+4*int(v['test'])
    if method!='neutral':
        overhead += int(v['tie'])
    return overhead+int(v['full'] if method=='fullscan' else v['scan'])


def reject(account,receipt,due,remaining):
    try:
        account.accept(receipt,due,remaining)
    except AssertionError:
        return
    raise AssertionError('unsafe authorization')


def independent(v,x,method,limit=None,first_test=0,credit=0):
    """Sum cumulative branch bills in closed form. No transaction code."""
    def okay(total):
        return limit is None or all(d<=c for d,c in zip(total,limit,strict=True))
    start = x['trigger',0]
    spent = ZERO
    stage = 'trigger'
    delta = first_test-credit
    for stage_name in ('install','grant1','repair'):
        y = x[stage_name,0]
        proposed = add(bill(y),(0,0,first_test if stage_name=='install' else delta))
        if not okay(proposed):
            return start,spent,0,stage
        start,spent,stage = y,proposed,stage_name
    repair = start
    if method in RETRIES:
        seq = list(range(1,RETRIES[method]+1))
    else:
        seq = [int(v[method])]
        if method=='release':
            fee = int(v['test'])*4
        else:
            fee = int(v['full'] if method=='fullscan' else v['scan'])
            if method!='neutral':
                fee += int(v['tie'])
        proposed = add(spent,(0,0,3+int(v['draws'])+fee))
        if not okay(proposed):
            return repair,spent,0,stage
        spent,stage = proposed,'choice'
    checks = []
    for z in range(1,len(seq)+1):
        # Each candidate's physical bill contains the same prefix paid once.
        grants = [x['grant2',i] for i in seq[:z]]
        overhead = (z-1 if method!='earliest' else 0)
        if method not in RETRIES:
            overhead -= int(grants[0]['sample'])-int(repair['sample'])
        charges = tuple(sum(int(r[k])-int(repair[k]) for r in grants) for k in COST)
        checks.append(add(add(spent,charges),(0,0,overhead)))
    count = sum(okay(b) for b in checks)
    if not count:
        return repair,spent,0,stage
    chosen = min(seq[:count],key=lambda j:(int(x['grant2',j]['price']),-int(x['grant2',j]['count']),
                  0 if method=='earliest' else -int(x['grant2',j]['room']),j))
    best = x['grant2',chosen]
    spent = checks[count-1]
    result,stage,actual = best,'grant2',spent
    for s in ('purchase','grant3'):
        r = x[s,chosen]
        total = tuple(spent[j]+int(r[k])-int(best[k]) for j,k in enumerate(COST))
        if okay(total):
            result,stage,actual = r,s,total
    return result,actual,count,stage


def deploy(v,x,method,cap,limits,tests,log,first_test=0,credit=0):
    winner = x['trigger',0]
    spent,attempts,step,previous = ZERO,0,'trigger',None
    tests['plans'] += 1
    second,paid = None,None
    charges = []
    def pay(before,action,amount):
        nonlocal spent,step,previous
        key_parts = (v['trial'],method,cap,limits,spent,winner['state'],winner['version'],step,
                     before['version'],action,first_test,credit)
        account = Account(before['state'],before['grammar'],before['payment'],key(*key_parts))
        ticket = account.address()
        if previous is not None:
            reject(account,previous,0,0)
            tests['stale'] += 1
        check(min(amount)>=0 and any(amount),'unbilled stage')
        for due in amount:
            if due:
                reject(account,ticket,due,due-1)
                tests['short'] += 1
        wrong = Account(account.scope,account.grammar,'wrong',account.pending)
        reject(wrong,ticket,0,0)
        tests['wrong_payment'] += 1
        remaining = tuple(u-s for u,s in zip(limits,spent,strict=True))
        check(min(remaining)>=0,'cap already exceeded')
        if not fits(amount,remaining):
            tests['refused'] += 1
            return False
        for d,c in zip(amount,remaining,strict=True):
            account.accept(ticket,d,c)
        previous = ticket
        spent = add(spent,amount)
        charges.append(amount)
        tests['committed'] += 1
        if cap=='primary':
            log.append(dict(trial=v['trial'],method=method,step=len(charges),parent=before['state'],
                            incumbent=winner['state'],receipt=ticket,action=action,tbr=amount[0],
                            profile=amount[1],grammar=amount[2],paid_tbr=spent[0],
                            paid_profile=spent[1],paid_grammar=spent[2]))
        return True

    for stage in ('install','grant1','repair'):
        r = x[stage,0]
        extra = {'install':first_test,'grant1':-credit,'repair':0}[stage]
        if not pay(winner,r['state'],charge(winner,r,extra)):
            break
        winner,step = r,stage
    else:
        repair = winner
        fee = cost_of_vote(v,method)
        if not fee:
            order = range(1,RETRIES[method]+1)
        elif pay(repair,'screen-'+method,(0,0,fee)):
            order = [int(v[method])]
            step = 'choice'
        else:
            order = []
        for i in order:
            r = x['grant2',i]
            extra = int(attempts>0 and method!='earliest')
            if method not in RETRIES:
                extra -= int(r['sample'])-int(repair['sample'])
            if not pay(repair,r['state'],charge(repair,r,extra)):
                break
            if not attempts or priority(r,method)>priority(winner,method):
                winner = r
            attempts += 1
            step = 'grant2'
        if attempts:
            second = winner
            idx = int(second['ordinal'])
            for stage in ('purchase','grant3'):
                r = x[stage,idx]
                if not pay(winner,r['state'],charge(winner,r)):
                    break
                if stage=='purchase':
                    paid = r
                winner,step = r,stage
    check((winner,spent,attempts,step)==independent(v,x,method,limits,first_test,credit),
          f'budget disagreement {v["trial"]} {method} {cap}')
    check(tuple(sum(q[i] for q in charges) for i in range(3))==spent,'charge drift')
    tests['complete'] += step=='grant3'
    return dict(panel=v['panel'],group=v['group'],lane=v['lane'],trial=v['trial'],method=method,
                cap=cap,max_tbr=limits[0],max_profile=limits[1],max_grammar=limits[2],
                stage=step,complete=int(step=='grant3'),attempts=attempts,
                second=second['state'] if second else '-',purchase=paid['state'] if paid else '-',
                winner=winner['state'],version=winner['version'],price=int(winner['price']),
                count=int(winner['count']),payment=winner['payment'],room=int(winner['room']),
                tbr=spent[0],profile=spent[1],grammar_work=spent[2])


def paths(folder):
    ledger = defaultdict(dict)
    for r in read(folder/'states.tsv'):
        branch = ledger[r['trial']]
        k = r['stage'],int(r['ordinal'])
        check(k not in branch,'duplicate stage')
        branch[k] = r
    return ledger


def funding(out,dest):
    folder = out/'live'
    states = paths(folder)
    fees = {r['trial']:r for r in read(dest/'t33-verified.tsv')}
    votes = {r['trial']:dict(r,full=fees[r['trial']]['full']) for r in read(folder/'t33-screens.tsv')}
    records,log,matched = [],[],[]
    tests = defaultdict(Counter)
    for trial,v in votes.items():
        branch = states[trial]
        bills = {m:independent(v,branch,m)[1] for m in METHODS}
        for cap,h in LIMITS.items():
            for method in METHODS:
                limit = h or bills[method if cap=='unlimited' else cap]
                r = deploy(v,branch,method,cap,limit,tests[method,cap],log)
                if method==cap or cap=='unlimited':
                    check(r['complete']==1 and bill(r)==limit,'self-billing failure')
                records.append(r)
    # Secondary question about the earlier first-offer comparison.
    # This charges both first draws, then credits the chosen sample exactly once.
    for q in read(folder/'t33-votes.tsv'):
        if q['paired']=='0':
            continue
        results = []
        for key in ('release','decision'):
            trial = q[key]
            branch = states[trial]
            cost = int(q['screen'])+(int(q['extra']) if key=='decision' else 0)
            credit = int(branch['grant1',0]['sample'])
            r = deploy(votes[trial],branch,'screen','vote-'+key,LIMITS['primary'],
                       tests['screen','vote-'+key],log,cost,credit)
            results.append(r)
        a,b = results
        matched.append(dict(panel=q['panel'],group=q['group'],lane=q['lane'],a=q['a'],b=q['b'],
                            proposed=int(q['release']==q['b']),veto=q['veto'],
                            release=a['winner'],decision=b['winner'],release_price=a['price'],
                            veto_price=b['price'],release_count=a['count'],veto_count=b['count'],
                            release_done=a['complete'],veto_done=b['complete'],
                            **{k+'_'+tag:v[k] for tag,v in zip(('release','veto'),results,strict=True)
                               for k in COST}))
    fields = ('plans','committed','refused','complete','short','stale','wrong_payment')
    counts = [dict(method=m,cap=c,**{k:s[k] for k in fields}) for (m,c),s in tests.items()]
    check(len(records)==92*len(METHODS)*len(LIMITS) and matched,'missing controls')
    for f,rows in zip(FILES,(counts,matched,records,log),strict=True):
        save(dest/f,rows)
    print('T33 budgets',sum(x['plans'] for x in counts),'plans',len(log),'primary charges',flush=True)
