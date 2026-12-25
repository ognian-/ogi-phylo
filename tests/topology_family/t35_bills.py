"""Pay all consumed branches, then check every incumbent and receipt by path sums."""
from collections import Counter,defaultdict

from a15_founder import check
from a15_founder_native import read
from t29_live_open import save
from t33_bills import ZERO,add,bill,charge,fits,paths
from t34_bills import Budget,NO_CAP,delta
from t35_founders import T34
from t35_rule import EXAMPLES,ENVELOPE,LIMITS,METHODS,ORDINARY,ordinary,ordered,priority

FILES = ('t35-funding.tsv','budgets.tsv','transactions.tsv','t35-controls.tsv')


def archive_order(rows,mode):
    chosen = ordered(rows,mode)
    looked = rows[:1] if mode=='blind' else rows
    fee = 3+sum(int(r['gate']) for r in looked)
    if mode in ('full','single'):
        fee += 6+sum(int(r[mode+'_fee']) for r in rows)
    return [int(r['ordinal']) for r in chosen],fee


def summed(costs):
    return tuple(map(sum,zip(*costs,strict=True))) if costs else ZERO



def closed(v,x,rows,m,cap=NO_CAP):
    """Literal resource ceilings, with direct cumulative sums instead of tickets."""
    parts = m.split('-')
    timing = parts[0]
    pick = parts[-1]
    result = x['trigger',0]
    spent = ZERO
    phase = 'trigger'
    a,b,purchased = [],[],None
    second,third = None,None
    def answer():
        return result,spent,phase,a,b,second,purchased,third
    for stage in ('install','grant1','repair'):
        y = x[stage,0]
        if not fits(bill(y),cap):
            return answer()
        result,spent,phase = y,bill(y),stage

    def choose(candidates,fee,stage):
        nonlocal spent,phase,result
        cost = add(spent,(0,0,fee))
        if not fits(cost,cap):
            return []
        base = result
        spent = cost
        if fee:
            phase = 'late-choice' if stage=='late' else 'choice'
        accepted = []
        attempts = 0
        for i in candidates:
            attempts += 1
            asked = [x[stage,k] for k in candidates[:attempts]]
            work = summed([delta(base,z) for z in asked])
            if stage=='grant2' and fee:
                credit = sum(int(z['sample'])-int(base['sample']) for z in asked)
            else:
                credit = 0
            next_cost = add(add(cost,work),(0,0,attempts-1-credit))
            required = next_cost
            if m=='protected' and attempts==2:
                required = add(required,(1100000,580000,5000000))
            if not fits(required,cap):
                break
            if stage!='grant2' and pick=='whole' and attempts<4:
                continue
            accepted,spent = candidates[:attempts],next_cost
        if accepted:
            phase = stage
            result = min((x[stage,i] for i in accepted),
                         key=lambda r:(int(r['price']),-int(r['count']),-int(r['room'])))
        return accepted

    if timing=='early':
        seq,cost = archive_order(rows['early'],pick)
        a = choose(seq,cost,'early')
        purchase,end = 'refill','return'
    else:
        seq,cost = ordinary(v,m if m in ORDINARY else 'tolerance')
        a = choose(seq,cost,'grant2')
        purchase,end = 'purchase','grant3'
    if not a:
        return answer()
    second = result
    i = int(second['ordinal'])
    y = x[purchase,i]
    if not fits(add(spent,delta(result,y)),cap):
        return answer()
    spent = add(spent,delta(result,y))
    purchased = result = y
    phase = purchase
    if timing=='late':
        seq,cost = archive_order(rows['late'],pick)
        b = choose(seq,cost,'late')
        if not b:
            return answer()
    else:
        y = x[end,i]
        if not fits(add(spent,delta(result,y)),cap):
            return answer()
        spent,result,phase = add(spent,delta(result,y)),y,end
    third = result
    return answer()


def deploy(v,x,rows,m,label,cap,counts,log):
    """Only accepted attempts can compete. A refused retry leaves the incumbent intact."""
    account = Budget(v,m,label,cap,counts,log)
    when,mode = m.split('-') if m not in ORDINARY else ('local',m)
    phase = 'trigger'
    winner = x['trigger',0]
    paid1,paid2 = [],[]
    second = bought = third = None

    def step(stage,i=0):
        nonlocal winner,phase
        r = x[stage,i]
        if not account.pay(winner,winner,r['state'],charge(winner,r)):
            return False
        winner,phase = r,stage
        return True

    def offer(when):
        nonlocal phase,winner
        entries,fee = archive_order(rows[when],mode)
        if not account.pay(winner,winner,'archive-'+when+'-'+mode,(0,0,fee)):
            return []
        phase = 'choice' if when=='early' else 'late-choice'
        options = [x[when,k] for k in entries]
        amount = summed([charge(winner,r,int(j>0)) for j,r in enumerate(options)])
        action = '+'.join(r['state'] for r in options)
        if not account.pay(winner,winner,action,amount):
            return []
        # The Whole control has one indivisible order for the four attempts.
        winner = max(options,key=lambda r:priority(r,'four'))
        phase = when
        return entries

    def attempts():
        nonlocal winner,phase
        seq,screen = ordinary(v,m if when=='local' else 'tolerance')
        repair = winner
        if screen:
            if not account.pay(repair,winner,'screen-'+m,(0,0,screen)):
                return []
            phase = 'choice'
        paid = []
        for j,k in enumerate(seq):
            r = x['grant2',k]
            adjust = int(j>0)
            if screen:
                adjust -= int(r['sample'])-int(repair['sample'])
            reserve = ENVELOPE if m=='protected' and j else ZERO
            if not account.pay(repair,winner,r['state'],charge(repair,r,adjust),reserve):
                break
            if not paid or priority(r,m)>priority(winner,m):
                winner = r
            phase = 'grant2'
            paid.append(k)
        return paid

    if all(step(k) for k in ('install','grant1','repair')):
        paid1 = offer('early') if when=='early' else attempts()
        if paid1:
            second = winner
            best = int(winner['ordinal'])
            if step('refill' if when=='early' else 'purchase',best):
                bought = winner
                if when=='late':
                    paid2 = offer('late')
                    if paid2:
                        third = winner
                elif step('return' if when=='early' else 'grant3',best):
                    third = winner
    account.check()
    observed = winner,account.spent,phase,paid1,paid2,second,bought,third
    check(observed==closed(v,x,rows,m,cap),f'bad settlement {v["trial"]} {m} {label}')
    complete = int(third is not None)
    counts['complete'] += complete
    def state(r):
        return r['state'] if r else '-'
    return dict(panel=v['panel'],group=v['group'],lane=v['lane'],trial=v['trial'],method=m,
                cap=label,max_tbr=cap[0],max_profile=cap[1],max_grammar=cap[2],
                phase=phase,complete=complete,attempts=len(paid1),late_attempts=len(paid2),
                reserved=account.reserved,paid=','.join(map(str,paid1)) or '-',
                second=state(second),purchase=state(bought),winner=winner['state'],stage=winner['stage'],
                version=winner['version'],price=int(winner['price']),count=int(winner['count']),
                payment=winner['payment'],room=int(winner['room']),tbr=account.spent[0],
                profile=account.spent[1],grammar_work=account.spent[2])


def controls(root):
    folder = root/T34/'live'
    states = paths(folder)
    result = []
    for v in read(folder/'t34-screens.tsv'):
        if v['trial'] not in EXAMPLES:
            continue
        x = states[v['trial']]
        k = int(v['tolerance_mask']).bit_count()
        hits = list(map(int,v['overlap'].split(',')))
        v['retry_fee'] = int(v['wide_fee'])+5+2*(k-1)
        v['extra_release'] = hits[int(v['wide'])-1]-hits[int(v['tolerance'])-1]
        for label in ('unlimited','primary','previous','mid','half','tight','retry','tolerance','first','four'):
            cap = LIMITS[label] or (NO_CAP if label=='unlimited' else closed(v,x,{},label)[1])
            for m in ORDINARY:
                result.append(deploy(v,x,{},m,label,cap,Counter(),[]))
    return result


def funding(root,out,dest):
    local = paths(out/'live')
    extra = paths(out/'extension')
    signals = defaultdict(lambda:defaultdict(list))
    for stage in ('early','late'):
        for r in read(out/f'live/t35-{stage}.tsv'):
            signals[r['trial']][stage].append(r)
    logs,rows,totals = [],[],defaultdict(Counter)
    for v in read(out/'live/t35-screens.tsv'):
        trial = v['trial']
        branch = local[trial]|extra[trial]
        decisions = signals[trial]
        rates = {m:closed(v,branch,decisions,m)[1] for m in METHODS}
        for label,limit in LIMITS.items():
            cap = limit if limit else (NO_CAP if label=='unlimited' else rates[label])
            for m in METHODS:
                r = deploy(v,branch,decisions,m,label,cap,totals[m,label],logs)
                if label in ('unlimited',m):
                    check(r['complete']==1 and bill(r)==rates[m],'standalone cap')
                rows.append(r)
    fields = ('plans','committed','refused','reserved','complete','short','stale',
              'wrong_scope','wrong_grammar','wrong_paid','wrong_pending')
    counts = [dict(method=m,cap=c,**{k:s[k] for k in fields}) for (m,c),s in totals.items()]
    check(len(rows)==80*len(METHODS)*len(LIMITS),'missing plans')
    for f,data in zip(FILES,(counts,rows,logs,controls(root)),strict=True):
        save(dest/f,data)
    print('T35 budgets',len(rows),'plans',len(logs),'primary charges',flush=True)
