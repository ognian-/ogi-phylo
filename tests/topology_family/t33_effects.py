"""Follow each choice through acquisition, an actual new purchase and a third grant."""
from collections import Counter,defaultdict
from fractions import Fraction
from itertools import product

from a15_founder import check
from a15_founder_native import read
from t29_live_open import save
from t33_bills import COST,paths
from t33_rule import METHODS,LIMITS,priority

FILES = ('t33-summary.tsv','t33-paired.tsv','t33-anchors.tsv','t33-effects.tsv',
         't33-primary.tsv','t33-groups.tsv','t33-transitions.tsv')
COHORTS = ('new','fresh','reserve','fixed')


def sign(a,b):
    return int(a>b)-int(a<b)


def wtl(seq):
    seq = list(seq)
    return '/'.join(str(seq.count(k)) for k in (1,0,-1))


def merit(r):
    return -int(r['price']),int(r['count'])


def vote(r,s):
    return sign(merit(r),merit(s))


def mean(rows,k):
    return Fraction(sum(int(r[k]) for r in rows),len(rows))


def member(r,group):
    return r['panel']==group or group=='new' and r['panel'] in ('fresh','reserve')


def compare(pairs):
    return dict(n=len(pairs),wtl=wtl(vote(r,s) for r,s in pairs),
                price_wtl=wtl(sign(merit(r)[0],merit(s)[0]) for r,s in pairs),
                gain=sum(merit(r)[0]-merit(s)[0] for r,s in pairs),
                room_wtl=wtl(sign(int(r['room']),int(s['room'])) for r,s in pairs))


def summarize(rows,controls):
    costs = {k:sum(int(r[k]) for r in rows) for k in COST}
    summary = dict(n=len(rows),complete=sum(int(r['complete']) for r in rows),
                   attempts=sum(int(r['attempts']) for r in rows),
                   hit629=sum(r['price']=='629' for r in rows),
                   **{'mean_'+k:mean(rows,k) for k in ('price','count','room',*COST)},**costs)
    for k,target in controls.items():
        pairs = [(r,target[r['trial']]) for r in rows]
        same = [(r,s) for r,s in pairs if r['complete']==s['complete']=='1']
        for prefix,part in [(k,pairs),(k+'_complete',same)]:
            summary.update({prefix+'_'+field:val for field,val in compare(part).items()})
    return summary


def diagnostic(folder,dest,states):
    plans = read(folder/'t33-screens.tsv')
    measurements = {r['trial']:r for r in read(dest/'t33-verified.tsv')}
    anchors = []
    for v in plans:
        trial = v['trial']
        branch = states[trial]
        info = measurements[trial]
        a = dict(panel=v['panel'],group=v['group'],lane=v['lane'],trial=trial,
                 tied=int(int(v['lead'])>1),changed=int(v['neutral']!=v['screen']),
                 released=int(info['exact']),strict=int(info['strict']),full=int(info['full']),
                 ordered=int(info['ordered']),tested=int(v['priced']),terms=int(v['signatures']))
        picks = {k:int(v[k]) for k in ('first','release','neutral','screen')}
        picks['four'] = max(range(1,5),key=lambda j:priority(branch['grant2',j],'four'))
        for label,stage in [('second','grant2'),('buy','purchase'),('third','grant3')]:
            options = {j:branch[stage,j] for j in range(1,5)}
            best = max(map(merit,options.values()))
            x = options[picks['screen']]
            a[label+'_varies'] = int(len(set(map(merit,options.values())))>1)
            a[label+'_price_varies'] = int(len({r['price'] for r in options.values()})>1)
            for k,j in picks.items():
                a[label+'_'+k] = int(merit(options[j])==best)
                a[label+'_'+k+'_loss'] = best[0]-merit(options[j])[0]
                a[label+'_over_'+k] = vote(x,options[j])
            a[label+'_leaders'] = sum(merit(r)==best for r in options.values())
        a['retained'] = sum(int(branch['purchase',i]['buy'],16)>0 for i in range(1,5))
        a['price_buy'] = sum(int(branch['purchase',i]['price'])<int(branch['grant2',i]['price'])
                             for i in range(1,5))
        a['score3'] = sum(int(branch['grant3',i]['price'])<int(branch['purchase',i]['price'])
                          for i in range(1,5))
        a['volume3'] = sum(branch['grant3',i]['price']==branch['purchase',i]['price'] and
                           int(branch['grant3',i]['count'])>int(branch['purchase',i]['count'])
                           for i in range(1,5))
        anchors.append(a)
    totals = []
    for cohort in COHORTS:
        frame = [r for r in anchors if member(r,cohort)]
        result = dict(panel=cohort,n=len(frame))
        for k in list(anchors[0])[4:]:
            if '_over_' in k:
                result[k] = wtl(r[k] for r in frame)
            else:
                result[k] = sum(r[k] for r in frame)
        totals.append(result)
    return anchors,totals


def effects(out,dest):
    folder = out/'live'
    states = paths(folder)
    by_id = {r['state']:r for path in states.values() for r in path.values()}
    controls = defaultdict(dict)
    for r in read(dest/'budgets.tsv'):
        controls[r['cap'],r['method']][r['trial']] = r
    summary,paired,primary,groups,transitions = [],[],[],[],[]
    for cohort,cap,method in product(COHORTS,LIMITS,METHODS):
        ref = controls[cap,'screen']
        subset = [r for r in controls[cap,method].values() if member(r,cohort)]
        baselines = {k:controls[cap,k] for k in ('screen','first','four')}
        summary.append(dict(panel=cohort,cap=cap,method=method,**summarize(subset,baselines)))
        if cap not in ('primary','unlimited','previous','half'):
            continue
        for stage,slot in [('grant2','second'),('purchase','purchase'),('grant3','winner')]:
            frame = []
            for r in subset:
                s = ref[r['trial']]
                if slot=='winner' and not r['complete']==s['complete']=='1':
                    continue
                if '-' in (r[slot],s[slot]):
                    continue
                x,y = by_id[r[slot]],by_id[s[slot]]
                check(x['stage']==y['stage']==stage,'misplaced checkpoint')
                frame.append((x,y))
            same = [(x,y) for x,y in frame if x['grammar']==y['grammar']]
            if stage=='grant3':
                for x,y in frame:
                    parent_a,parent_b = by_id[x['parent']],by_id[y['parent']]
                    if parent_a['grammar']==parent_b['grammar']:
                        check((x['rank'],x['source'],x['donor'],x['grammar'])==
                              (y['rank'],y['source'],y['donor'],y['grammar']),'different common grant')
            paired.append(dict(panel=cohort,cap=cap,method=method,stage=stage,
                               **compare(frame),same_grammar=len(same),
                               diff_payment=sum(x['payment']!=y['payment'] for x,y in same),
                               diff_room=sum(x['room']!=y['room'] for x,y in same),
                               same_version=sum(x['version']==y['version'] for x,y in frame),
                               same_donor=sum(x['donor']==y['donor']!='-' for x,y in frame)))
        if method=='four':
            cases = defaultdict(list)
            for r in subset:
                s = ref[r['trial']]
                if not r['complete']==s['complete']=='1':
                    continue
                vals = [(by_id[r[k]],by_id[s[k]]) for k in ('second','purchase','winner')]
                key = tuple(vote(x,y) for x,y in vals)
                cases[key].append(vals)
            for key,vals in sorted(cases.items()):
                transitions.append(dict(panel=cohort,cap=cap,second=key[0],purchase=key[1],third=key[2],
                    n=len(vals),same_menu=sum(a['grammar']==b['grammar'] for (a,b),_,_ in vals),
                    same_room=sum(a['room']==b['room'] for (a,b),_,_ in vals),
                    same_after_buy=sum(a['grammar']==b['grammar'] for _,(a,b),_ in vals),
                    same_final=sum(a['grammar']==b['grammar'] for _,_,(a,b) in vals),
                    gain=sum(int(b['price'])-int(a['price']) for _,_,(a,b) in vals)))
    for method in METHODS:
        frame = controls['primary',method]
        for trial,r in frame.items():
            row = dict(r)
            for tag in ('second','purchase'):
                state = by_id.get(r[tag],{})
                row.update({tag+'_'+k:state.get(k,'-') for k in ('price','count','room','buy')})
            primary.append(row)
        baselines = {k:controls['primary',k] for k in ('screen','first','four')}
        for k in sorted({(x['panel'],x['group']) for x in frame.values()}):
            group = [v for v in frame.values() if (v['panel'],v['group'])==k]
            groups.append(dict(panel=k[0],group=k[1],method=method,**summarize(group,baselines)))
    anchors,census = diagnostic(folder,dest,states)
    for f,rows in zip(FILES,(summary,paired,anchors,census,primary,groups,transitions),strict=True):
        save(dest/f,rows)
