"""Summarize every funded outcome and keep the reserve and fixed controls separate."""
from collections import Counter,defaultdict
from itertools import combinations

from a15_founder import check
from a15_founder_native import read
from t29_live_open import save
from t33_bills import COST,paths,reject,charge,bill,add,fits
from t33_effects import compare,vote,sign,wtl
from t35_founders import T34
from t35_rule import LIMITS,METHODS,STRATEGIES,priority,ordinary
from u30_account import Account

FILES = ('t35-summary.tsv','t35-contrasts.tsv','t35-primary.tsv','t35-orders.tsv',
         't35-rematches.tsv','t35-identities.tsv','t35-transfer.tsv','t35-library.tsv','t35-selections.tsv','t35-repeat-costs.tsv')
PANELS = ('new','fresh','reserve','variable','changed','strict')
PAIRS = tuple((m,'tolerance') for m in METHODS if m!='tolerance') + (
    ('tolerance','four'),('retry','four'),('retry','two'),('retry','always'),
    ('strict','retry'),('protected','retry'),('early-full','late-full'),
    ('early-blind','late-blind'),('early-single','late-single'),('early-whole','late-whole'),
    *((when+'-full',when+'-'+m) for when in ('early','late')
      for m in ('blind','single','whole')))


def member(v,k):
    if k=='new' or k==v['panel']:
        return True
    if k=='strict':
        return int(v['extra_release'])>=2
    return k in ('changed','variable') and v[k]=='1'


def total(rows,k):
    return sum(int(r[k]) for r in rows)


def paired(frame):
    joint = [(a,b) for a,b in frame if int(a['complete']) and int(b['complete'])]
    def stats(x):
        c = compare(x)
        same = [(a,b) for a,b in x if a['price']==b['price']]
        amount = sum(int(a['count'])-int(b['count']) for a,b in same)
        z = [(a,b) for a,b in same if a['count']==b['count']]
        return dict(**c,same_price=len(same),net_count=amount,
                    room_if_tied=wtl(sign(int(a['room']),int(b['room'])) for a,b in z))
    return dict(**stats(frame),**{'joint_'+k:v for k,v in stats(joint).items()})


def policies(dest,votes):
    budgets = read(dest/'budgets.tsv')
    outcomes = {(r['cap'],r['method'],r['trial']):r for r in budgets}
    summary,contrasts = [],[]
    for label in LIMITS:
        for panel in PANELS:
            trials = [t for t,v in votes.items() if member(v,panel)]
            if not trials:
                continue
            if label not in ('primary','unlimited') and panel!='new':
                continue
            def cases(m):
                return [outcomes[label,m,t] for t in trials]
            for m in METHODS:
                runs = cases(m)
                counts = Counter(int(r['price']) for r in runs)
                summary.append(dict(cap=label,panel=panel,method=m,n=len(runs),
                     scores=','.join(f'{k}={counts[k]}' for k in sorted(counts)),
                     mass629=sum(int(r['count']) for r in runs if int(r['price'])==629),
                     mass630=sum(int(r['count']) for r in runs if int(r['price'])==630),
                     **{k:total(runs,k) for k in
                        ('complete','attempts','late_attempts','reserved','room',*COST)}))
            for m,b in PAIRS:
                frame = list(zip(cases(m),cases(b),strict=True))
                contrasts.append(dict(cap=label,panel=panel,first=m,second=b,**paired(frame)))
    return summary,contrasts,[r for r in budgets if r['cap']=='primary']


def orders(votes,branch,results):
    rows = []
    for trial,v in votes.items():
        branch_t = branch[trial]
        a,b = int(v['tolerance']),int(v['wide'])
        d = list(map(int,v['relative'].split(',')))
        releases = list(map(int,v['overlap'].split(',')))
        x,y = branch_t['grant2',a],branch_t['grant2',b]
        r,s = branch_t['grant3',a],branch_t['grant3',b]
        chosen = results[trial,'retry']
        maxgap = max(d)-d[b-1]
        rows.append(dict(trial=trial,tolerance=a,wide=b,gap=maxgap,
           extra=v['extra_release'],changed=int(a!=b),predicted_x=releases[a-1],predicted_y=releases[b-1],
           released_x=int(x['released'],16).bit_count(),released_y=int(y['released'],16).bit_count(),
           old_x=x['old_released'],old_y=y['old_released'],prior=x['price'],prior_mass=x['count'],
           alternative=y['price'],alt_mass=y['count'],room=int(y['room'])-int(x['room']),
           after_x=r['price'],mass_x=r['count'],left_x=r['room'],after_y=s['price'],mass_y=s['count'],
           left_y=s['room'],paid=chosen['paid'],chose=chosen['second'],winner=chosen['winner'],
           immediate=vote(y,x),final=vote(s,r),retry=vote(chosen,r)))
    return rows


def repeat_costs(root,out,dest):
    """Price the comparison that revealed each pair and each own continuation."""
    folders = {'prior':root/T34/'live','new':out/'live'}
    branches = {k:paths(f) for k,f in folders.items()}
    old = {r['trial']:r for r in read(folders['prior']/'t34-screens.tsv')}
    rows = read(dest/'t35-repeats.tsv')
    costs = []
    for a,b in zip(rows[::2],rows[1::2],strict=True):
        trial = a['trial']
        x = branches[a['panel']][trial]
        repair = x['repair',0]
        if a['panel']=='prior':
            v = old[trial]
            indices = [int(v['tolerance']),int(v['wide'])]
            overhead = (0,0,int(v['draws'])+int(v['scan'])+
                        int(v['wide_fee'])+8+2*(int(v['tolerance_mask']).bit_count()-1))
            candidates = [(int(v[m]),ordinary(v,m)[1]) for m in ('tolerance','wide')]
        else:
            indices = list(range(1,5))
            overhead = (0,0,12)
            candidates = [(int(r['parent'][-1]),0) for r in (a,b)]
        both = add(bill(repair),overhead)
        for j,i in enumerate(indices):
            y = x['grant2',i]
            sample = int(y['sample'])-int(repair['sample']) if a['panel']=='prior' else 0
            both = add(both,charge(repair,y,int(j>0)-sample))
        ends = []
        selection = both
        for r,(i,fee) in zip((a,b),candidates,strict=True):
            y = x['grant2',i]
            check(x['purchase',i]['state']==r['parent'],'wrong pair purchase')
            endpoint = int(r['tbr']),int(r['profile']),int(r['work'])
            continuation = tuple(q-k for q,k in zip(endpoint,bill(y),strict=True))
            check(min(continuation)>=0,'partial continuation')
            if a['panel']=='prior':
                picked = add(endpoint,(0,0,fee-int(y['sample'])+int(repair['sample'])))
            else:
                picked = add(selection,continuation)
            ends.append(picked)
            both = add(both,continuation)
        both = add(both,(0,0,1))
        costs.append(dict(panel=a['panel'],trial=trial,j=a['j'],first=a['state'],second=b['state'],
             **{k+'_'+h:value[i] for k,value in zip(('first','second','both'),[*ends,both],strict=True)
                for i,h in enumerate(COST)},affordable=int(fits(both,LIMITS['primary']))))
    return costs


def rematches(dest):
    groups = defaultdict(list)
    for r in read(dest/'t35-repeats.tsv'):
        groups[r['panel'],r['trial']].append(r)
    result = []
    for (panel,trial),rows in groups.items():
        a,b = rows[::2],rows[1::2]
        check(all(x['side']=='0' and y['side']=='1' and x['j']==y['j']
                  for x,y in zip(a,b,strict=True)),'wrong repeat control')
        def as_pair(r):
            return dict(price=r['price_after'],count=r['count_after'],room=r['room_after'])
        pairs = [(as_pair(y),as_pair(x)) for x,y in zip(a,b,strict=True)]
        result.append(dict(panel=panel,trial=trial,anchor=a[0]['parent'],challenger=b[0]['parent'],
            base=a[0]['price'],alt=b[0]['price'],base_count=a[0]['count'],alt_count=b[0]['count'],
            **compare(pairs),mass_a=','.join(x['count_after'] for x in a),
            mass_b=','.join(x['count_after'] for x in b)))
    return result


def identities(branch,extra):
    rows = []
    for panel,entries in [('local',branch),('early',extra)]:
        second,buy,last = ('grant2','purchase','grant3') if panel=='local' else ('early','refill','return')
        for trial in branch:
            x = entries[trial]
            for i,j in combinations(range(1,5),2):
                a,b = x[second,i],x[second,j]
                if a['grammar']!=b['grammar']:
                    continue
                different = a['payment']!=b['payment']
                if different:
                    for m,n in ((a,b),(b,a)):
                        true = Account(m['state'],m['grammar'],m['payment'],'quote')
                        wrong = Account(m['state'],m['grammar'],n['payment'],'quote')
                        reject(wrong,true.address(),0,0)
                c,d = x[buy,i],x[buy,j]
                e,f = x[last,i],x[last,j]
                aligned = c['grammar']==d['grammar']
                check(not aligned or e['source']==f['source'],'wrong common draw')
                rows.append(dict(panel=panel,trial=trial,left=i,right=j,paid_diff=int(different),
                      room_diff=int(a['room']!=b['room']),buy_diff=int(c['buy']!=d['buy']),
                      aligned=int(aligned),purchased_diff=int(c['payment']!=d['payment']),
                      third_room_diff=int(e['room']!=f['room'])))
    return rows


def transfer(out,dest):
    rows = []
    access = {r['state']:r for r in read(dest/'t35-access.tsv')}
    for when in ('early','late'):
        group = defaultdict(list)
        for r in read(out/f'live/t35-{when}.tsv'):
            group[r['entry']].append(r)
        for k,offers in [('all',sum(group.values(),[])),*sorted(group.items())]:
            events = [access["T35/{}/{}/{}".format(r['trial'],when,r['ordinal'])] for r in offers]
            batch = list(zip(offers,events,strict=True))
            def wins(mode):
                return sum(int(r[mode+'_price'])<int(r['price']) for r in offers)
            def mass(mode):
                return sum(int(r[mode+'_price'])==int(r['price']) and
                           int(r[mode+'_count'])>int(r['count']) for r in offers)
            rows.append(dict(stage=when,entry=k,n=len(offers),**{h:total(offers,h) for h in
                ('missing','outside','available','legal','present','winner','gate','single_fee','full_fee')},
                incomplete=sum(int(r['missing'])>0 for r in offers),
                available_sets=sum(int(r['missing'])>0 and int(r['legal']) for r in offers),
                full_wins=wins('full'),single_wins=wins('single'),
                full_mass=mass('full'),single_mass=mass('single'),
                actual_wins=sum(int(e['price'])<int(r['price']) for r,e in batch),
                actual_mass=sum(e['price']==r['price'] and int(e['count'])>int(r['count']) for r,e in batch),
                with_other=sum(int(e['other'])!=0 for e in events),
                **{h:total(events,h) for h in ('other','new','released','inherited','exact_score','exact_mass')}))
    return rows


def inventory(dest):
    groups = defaultdict(list)
    for r in read(dest/'t35-deltas.tsv'):
        groups[r['stage']].append(r)
        if r['stage'].startswith('grant'):
            groups['ordinary'].append(r)
    rows = []
    for stage,events in groups.items():
        new = [r for r in events if int(r['new'])]
        templates = Counter(r['template'] for r in new)
        rows.append(dict(stage=stage,n=len(events),productive=len(new),
          classes=len({r['physical_set'] for r in new}),novel=templates['-'],
          library=','.join(f'{k[:6]}={n}' for k,n in sorted(templates.items())) or '-',
          completed=sum(r['completed']!='-' for r in events),bank=total(new,'bank'),
          improved=sum(int(r['price'])<int(r['before']) for r in events),
          more=sum(r['price']==r['before'] and int(r['count'])>int(r['mass_before']) for r in events),
          necessary=sum(r['new']==r['required'] for r in new),mass_needed=sum(r['new']==r['changed'] for r in new),
          **{k:total(events,k) for k in ('new','required','changed','deletion_work')}))
    return rows


def selections(out,extra):
    """Match by receiving state before comparing any physical returns."""
    summaries = []
    for when in ('early','late'):
        votes = defaultdict(list)
        for r in read(out/f'live/t35-{when}.tsv'):
            votes[r['trial']].append(r)
        peeks = defaultdict(list)
        for trial,rows in votes.items():
            branches = extra[trial]
            pick = {m:next(int(r['ordinal']) for r in rows if r[m]=='1')
                    for m in STRATEGIES if m!='whole'}
            pick['whole'] = max(range(1,5),key=lambda j:priority(branches[when,j],'four'))
            for a,b in [('full','blind'),('full','single'),('single','blind'),
                        ('full','whole'),('single','whole'),('blind','whole')]:
                i,j = pick[a],pick[b]
                x,y = branches[when,i],branches[when,j]
                check(x['parent']==y['parent'],'mismatched forecast parents')
                peeks['grant',a,b].append((x,y))
                if when=='early':
                    for stage in ('refill','return'):
                        peeks[stage,a,b].append((branches[stage,i],branches[stage,j]))
        for (stage,a,b),pairs in peeks.items():
            different = [(x,y) for x,y in pairs if x['ordinal']!=y['ordinal']]
            check(len(pairs)==80,'incomplete decisions')
            changed = compare(different)
            summaries.append(dict(timing=when,stage=stage,first=a,second=b,**compare(pairs),
                        **{'different_'+k:v for k,v in changed.items()}))
    return summaries


def effects(root,out,dest):
    v = {r['trial']:r for r in read(out/'live/t35-screens.tsv')}
    x,extended = paths(out/'live'),paths(out/'extension')
    summary,contrasts,primary = policies(dest,v)
    results = {(r['trial'],r['method']):r for r in primary}
    data = (summary,contrasts,primary,orders(v,x,results),rematches(dest),
            identities(x,extended),transfer(out,dest),inventory(dest),selections(out,extended),
            repeat_costs(root,out,dest))
    for f,rows in zip(FILES,data,strict=True):
        save(dest/f,rows)
    print('T35 outcomes',len(primary),'primary decisions,',len(contrasts),'comparisons',flush=True)
