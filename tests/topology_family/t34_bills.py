"""Pay indivisible transitions, reserve the follow-up and protect a paid incumbent."""
from collections import Counter,defaultdict

from a15_founder import check
from a15_founder_native import read
from t29_live_open import save
from t33_bills import COST,ZERO,add,bill,charge,fits,paths,reject
from t33_effects import merit,vote
from t34_rule import LIMITS,METHODS,RESERVE,choices,priority,comparison,fee,order,reserve
from u30_account import Account,key

FILES = ('t34-funding.tsv','budgets.tsv','transactions.tsv')
NO_CAP = (10**18,)*3


def delta(a,b):
    return tuple(int(b[k])-int(a[k]) for k in COST)


def closed(v,branch,m,cap=NO_CAP):
    """Independent literal bill from endpoint differences and completed prefixes."""
    def cut(stage,i=0):
        return branch[stage,i]
    x = cut('trigger')
    spent = ZERO
    n = best = alt = bought = promoted = 0
    phase = 'trigger'
    def answer():
        return x,spent,n,best,alt,bought,promoted,phase
    for stage in ('install','grant1','repair'):
        y = cut(stage)
        if not fits(bill(y),cap):
            return answer()
        x,spent,phase = y,bill(y),stage
    ranked = m in ('neutral','release','screen','optional','tolerance','wide')
    if ranked:
        if m=='release':
            extra = 4*int(v['test'])
        else:
            extra = int(v['scan'])
            if m!='neutral':
                extra += int(v['tie' if m=='screen' else m+'_fee'])
        plan_fee = 3+int(v['draws'])+extra
        after = add(spent,(0,0,plan_fee))
        if not fits(after,cap):
            return answer()
        spent,phase = after,'choice'
        sequence = [int(v[m])]
    else:
        sequence = list(range(1,1+dict(first=1,two=2,three=3).get(m,4)))
    candidates = []
    protect = m in ('reserve','duo','any','pair','swap')
    alternate = m in ('duo','any','pair','swap')
    grant = lambda i:cut('grant2',i)
    for k,i in enumerate(sequence,1):
        steps = [delta(x,grant(j)) for j in sequence[:k]]
        cost = tuple(sum(col) for col in zip(*steps,strict=True))
        adjust = (k-1)*(5 if alternate else 1)
        if ranked:
            adjust -= int(grant(i)['sample'])-int(x['sample'])
        due = add(add(cost,spent),(0,0,adjust))
        needed = due
        if protect and k>1:
            needed = add(needed,(1100000,580000,5000000))
            if m=='pair':
                needed = add(needed,(1100000,580000,5000000))
        if not fits(needed,cap):
            break
        candidates.append((i,due))
    if not candidates:
        return answer()
    n,spent = len(candidates),candidates[-1][1]
    paid = [i for i,_ in candidates]
    best = min(paid,key=lambda j:(int(grant(j)['price']),-int(grant(j)['count']),-int(grant(j)['room'])))
    x,phase = grant(best),'grant2'
    if alternate:
        permitted = [j for j in paid if int(grant(j)['price'])-int(x['price'])==1 and
                     (m=='any' or int(grant(j)['room'])>int(x['room']))]
        if permitted:
            alt = min(permitted,key=lambda j:(-int(grant(j)['room']),-int(grant(j)['count'])))
            y = cut('grant3',alt)
            extra = add(delta(grant(alt),y),(0,0,1))
            if m=='swap' and fits(add(spent,extra),cap):
                spent,promoted,phase = add(spent,extra),alt,'swap'
                x = max((x,y),key=merit)
                return answer()
    prefix = spent
    for stage in ('purchase','grant3'):
        u = cut(stage,best)
        due = add(prefix,delta(grant(best),u))
        if not fits(due,cap):
            return answer()
        x,spent,phase = u,due,stage
        if stage=='purchase':
            bought = best
    if alt and m!='swap' and fits(add(spent,extra),cap):
        spent,promoted,phase = add(spent,extra),alt,'duo'
        x = max((x,y),key=merit)
    return answer()


class Budget:
    def __init__(self,v,method,label,limit,counts,log):
        self.label,self.limit,self.stats,self.log = label,limit,counts,log
        self.method,self.trial = method,v['trial']
        self.spent,self.last = ZERO,None
        self.charges = []
        self.reserved = 0
        self.stats['plans'] += 1

    def pay(self,x,winner,action,amount,margin=ZERO):
        check(min(amount)>=0 and any(amount),'unbilled stage')
        pending = key(self.trial,self.method,self.label,self.limit,self.spent,x['version'],
                      winner['state'],winner['version'],action,amount,margin)
        account = Account(x['state'],x['grammar'],x['payment'],pending)
        receipt = account.address()
        if self.last is not None:
            reject(account,self.last,0,0)
            self.stats['stale'] += 1
        for attr in ('scope','grammar','paid','pending'):
            wrong = Account(**{**vars(account),attr:'other'})
            reject(wrong,receipt,0,0)
            self.stats['wrong_'+attr] += 1
        remaining = tuple(c-d for c,d in zip(self.limit,self.spent,strict=True))
        check(min(remaining)>=0,'already over cap')
        required = add(amount,margin)
        for d in required:
            if d:
                reject(account,receipt,d,d-1)
                self.stats['short'] += 1
        if not fits(required,remaining):
            self.stats['refused'] += 1
            if fits(amount,remaining):
                self.stats['reserved'] += 1
                self.reserved += 1
            return False
        for d,c in zip(required,remaining,strict=True):
            account.accept(receipt,d,c)
        self.last = receipt
        self.spent = add(self.spent,amount)
        self.charges.append(amount)
        self.stats['committed'] += 1
        if self.label=='primary':
            self.log.append(dict(trial=self.trial,method=self.method,step=len(self.charges),
                          parent=x['state'],version=x['version'],winner=winner['state'],receipt=receipt,
                          action=action,tbr=amount[0],profile=amount[1],grammar=amount[2],
                          keep_tbr=margin[0],keep_profile=margin[1],keep_grammar=margin[2],
                          paid_tbr=self.spent[0],paid_profile=self.spent[1],paid_grammar=self.spent[2]))
        return True

    def check(self):
        check(tuple(sum(q[i] for q in self.charges) for i in range(3))==self.spent,'charge drift')


def deploy(v,x,m,label,cap,counts,log):
    account = Budget(v,m,label,cap,counts,log)
    pay = account.pay
    phase = 'trigger'
    winner = x['trigger',0]
    paid = []
    best = alt = bought = promoted = 0
    additional = ZERO
    normal = None

    def try_bundle():
        # No loser data guide selection. The account receives one sealed
        # fee covering its own purchase, native grant and final comparison.
        nonlocal winner,additional,promoted,phase
        seed,purchase,last = (x[k,alt] for k in ('grant2','purchase','grant3'))
        cost = add(charge(seed,purchase),charge(purchase,last,1))
        if not pay(seed,winner,purchase['state']+'+'+last['state'],cost):
            return False
        additional,promoted = cost,alt
        if vote(last,winner)>0:
            winner = last
        phase = 'swap' if m=='swap' else 'duo'
        return True

    for stage in ('install','grant1','repair'):
        r = x[stage,0]
        if not pay(winner,winner,r['state'],charge(winner,r)):
            break
        winner,phase = r,stage
    else:
        repair = winner
        screen = fee(v,m)
        attempts = order(v,m)
        if screen:
            if pay(repair,winner,'screen-'+m,(0,0,screen)):
                phase = 'choice'
            else:
                attempts = []
        for j,i in enumerate(attempts,1):
            o = x['grant2',i]
            extra = comparison(m,j)
            if screen:
                extra -= int(o['sample'])-int(repair['sample'])
            if not pay(repair,winner,o['state'],charge(repair,o,extra),reserve(m,j)):
                break
            paid.append(i)
            if len(paid)==1 or priority(o,m)>priority(winner,m):
                winner = o
            phase = 'grant2'
        if paid:
            best,alt = choices(x,paid,m)
            check(x['grant2',best]==winner,'wrong incumbent')
        if best and not (alt and m=='swap' and try_bundle()):
            for stage in ('purchase','grant3'):
                r = x[stage,best]
                if not pay(winner,winner,r['state'],charge(winner,r)):
                    break
                winner,phase = r,stage
                if stage=='purchase':
                    bought = best
            else:
                normal = winner
                if alt and m!='swap':
                    try_bundle()
    account.check()
    observed = winner,account.spent,len(paid),best,alt,bought,promoted,phase
    check(observed==closed(v,x,m,cap),f'budget disagreement {v["trial"]} {m} {label}')
    complete = int(normal is not None or bool(promoted))
    counts['complete'] += complete
    def state(k,i):
        return x[k,i]['state'] if i else '-'
    return dict(panel=v['panel'],group=v['group'],lane=v['lane'],trial=v['trial'],method=m,
                cap=label,max_tbr=cap[0],max_profile=cap[1],max_grammar=cap[2],
                phase=phase,complete=complete,attempts=len(paid),reserved=account.reserved,
                best=best,alt=alt,promoted=promoted,second=state('grant2',best),
                candidate=state('grant2',alt),purchase=state('purchase',bought),
                ordinary=normal['state'] if normal else '-',extra=state('grant3',promoted),
                winner=winner['state'],stage=winner['stage'],version=winner['version'],
                price=int(winner['price']),count=int(winner['count']),payment=winner['payment'],
                room=int(winner['room']),tbr=account.spent[0],profile=account.spent[1],
                grammar_work=account.spent[2],extra_tbr=additional[0],extra_profile=additional[1],
                extra_grammar=additional[2])


def funding(out,dest):
    folder = out/'live'
    states = paths(folder)
    votes = read(folder/'t34-screens.tsv')
    logs,rows,totals = [],[],defaultdict(Counter)
    for v in votes:
        branch = states[v['trial']]
        rates = {m:closed(v,branch,m)[1] for m in METHODS}
        for label,limit in LIMITS.items():
            cap = limit if limit else (NO_CAP if label=='unlimited' else rates[label])
            for m in METHODS:
                r = deploy(v,branch,m,label,cap,totals[m,label],logs)
                if label=='unlimited' or (m==label and m not in RESERVE):
                    check(r['complete']==1 and bill(r)==rates[m],'standalone cap')
                rows.append(r)
    fields = ('plans','committed','refused','reserved','complete','short','stale',
              'wrong_scope','wrong_grammar','wrong_paid','wrong_pending')
    counts = [dict(method=m,cap=c,**{k:s[k] for k in fields}) for (m,c),s in totals.items()]
    check(len(rows)==104*len(METHODS)*len(LIMITS),'missing plans')
    for f,data in zip(FILES,(counts,rows,logs),strict=True):
        save(dest/f,data)
    print('T34 budgets',len(rows),'plans',len(logs),'primary charges',flush=True)
