"""Reprice both children of a leading tie. Check all local menu reuse against full quotes."""
import argparse
from collections import Counter, defaultdict
import csv
from itertools import groupby
from pathlib import Path
import subprocess as sp
import sys
import tempfile

from b29_reply_verify import emit, record, rows
from b32_reply_quote import raw
from b32_reply_shape import reservation
from b33_reply_physical import vectors


def inputs(source, log, tmp):
    pairs = set()
    with (source/'packets.tsv').open('rb') as f:
        next(f)
        for line in f:
            a, b = line.split()[2:4]
            if a != b'0' and b != b'0':
                pairs.add((int(a), int(b)))
    wanted = {k for a in pairs for k in a}
    splits = {}
    with (source/'claims.tsv').open() as f:
        next(f)
        for j, r in enumerate(f, 1):
            if j in wanted:
                splits[j] = r.split()
    assert splits.keys() == wanted
    all_pairs, uppers = defaultdict(set), defaultdict(set)
    for a,b in pairs:
        m = splits[a][0]
        assert m in splits[b][1:]
        all_pairs[m].add((a,b))
        uppers[b].add((m,a))
    live = {m: q for m,q in all_pairs.items() if len(q)>=2}
    mids = sorted(live, key=lambda x:int(x,16))
    menus = {}
    tests = []
    with (tmp/'menus.txt').open('w') as f:
        it = vectors(log)
        for i,m in enumerate(mids):
            r = next(it)
            assert r['stage'] == 'start' and r['middle'] == m and int(r['market']) == i
            z = menus[m] = raw(r,live[m])
            print(i, m, len(z.lower), len(z.upper), *sorted(z.lower), *sorted(z.upper), file=f)
            # At the other child of either upper, an intact offer may
            # consume that upper. Singleton sibling banks are eligible.
            if z.leads:
                for side, lead in enumerate(z.leads):
                    upper = z.leads[1-side][1]
                    for other,k in sorted(uppers[upper]):
                        if other != m and len({*lead,k,upper}) == 4:
                            assert set(splits[upper][1:]) == {m,other}
                            tests.append((i,m,side,*lead,other,k,upper))
        assert next(it)['stage'] == 'P1'
    controls = {(r['middle'], r['remote_middle'], int(r['lower']), int(r['upper'])):int(r['trial'])
                for r in rows(source/'remote.tsv')}
    assert set(controls) <= {(m,h,k,u) for _,m,side,a,b,h,k,u in tests}
    with (tmp/'sibling.txt').open('w') as f:
        for i,m,side,a,b,h,k,u in tests:
            print(a,b,k,u,file=f)
    draws = list(rows(source/'draws.tsv'))
    grants = defaultdict(set)
    first = []
    with (source/'buys.tsv').open() as f:
        next(f)
        for line in f:
            j, _, x = map(int,line.split())
            if j>=4:
                break
            grants['D'+draws[j]['arm']].add(x)
            if j == 0:
                first.append(x)
    for r in rows(log/'basket.tsv'):
        grants[r['stage']].update(int(r[k]) for k in ('l0','u0','l1','u1'))
    history = list(rows(log/'flow.tsv'))
    owners = {'start':set()}
    with (tmp/'changes.txt').open('w') as f:
        print(len(history)-1,file=f)
        for r in history[1:]:
            name = r['stage']
            old = owners[r['from']]
            new = grants[name] if not name.startswith('A') else set(first[:int(name[1:])])
            assert len(new)==int(r['added']) and not old & new
            owners[name] = new|old
            assert len(owners[name])==int(r['rights'])
            print(len(owners[name]),file=f)
            for x in sorted(owners[name]):
                print(x,int(x in new),file=f)
    return mids, live, menus, tests, controls, history, owners


def native(binary, mode, source, tmp):
    with tempfile.TemporaryDirectory(dir=tmp) as path:
        for name in ('claims.tsv','packets.tsv'):
            (Path(path)/name).symlink_to(source/name)
        batch = record(source/'full/batches.tsv')
        sp.run([binary, mode, source/'full/restricted.tsv', str(batch['optimum']),
                path+'/', str(tmp)+'/'], check=True)
        assert record(Path(path)/'scope.tsv') == record(source/'scope.tsv')


def choose(tmp, out, chart, mids, live, menus, tests, controls, history, owners, check):
    work = defaultdict(dict)
    trials = []
    before = int(history[0]['new'])
    for j,(test,r) in enumerate(zip(tests, rows(tmp/'sibling-prices.tsv'),strict=True)):
        i,m,side,x,y,h,k,u = test
        z = menus[m]
        assert z.leads[side]==(x,y) and (k,u) not in live[m]
        serial,a,b,together,mixed,count = map(int,r.values())
        assert serial==j and a==z.prices[x,y] and b>0
        assert mixed>=0 and a+b+mixed==together==count-before
        assert (side,(k,u)) not in z.joint
        work[m][side,(k,u)] = together
        trial = controls.get((m,h,k,u),-1)
        if chart=='B35':
            assert trial==13236 and side==1 and not all(z.sides)
            archived = Path(__file__).resolve().parents[2]/'publication/A35-B35/b35-reply-remote.tsv'
            target, = [v for v in rows(archived) if v['path']=='remote']
            assert int(target['count'])==count
        trials.append([chart,trial,i,side,x,y,k,u,a,b,mixed,together,
                       max(z.joint.values(),default=0),int(all(z.sides)),0,0])
    _, baseline = reservation(menus,menus)
    assert len(baseline)*4 == len(owners['P1'])
    assert {x for _,*pair,_ in baseline for x in pair} == owners['P1']
    ranked = sorted((m for m,z in menus.items() if z.leads),
                    key=lambda m: (-menus[m].prices[menus[m].leads[0]],int(m,16)))
    taken, selected, kept = set(), [], set()
    conflicts = 0
    for m in ranked:
        z = menus[m]
        combined = z.joint | work.get(m,{})
        names = {*z.upper,*z.lower,*(x for _,q in combined for x in q)}
        if not taken.isdisjoint(names):
            conflicts += 1
            continue
        taken.update(names)
        kept.add(m)
        if {s for s,q in combined} == {0,1}:
            s,q = max(combined,key=combined.get)
            selected.append((m,*z.leads[s],*q,combined[s,q]))
    for row in trials:
        m = mids[row[2]]
        row[-2] = int(m in kept)
        row[-1] = int((m,*row[4:8],row[11]) in selected)
    emit(out/'paths.tsv', ('chart trial market side first_lower first_upper second_lower second_upper '
         'first_gain second_gain interaction joint best_local balanced_local reserved chosen').split(), trials, check)
    common = min(len(baseline),len(selected))
    summary, orders = [], {}
    with (tmp/'portfolios.txt').open('w') as f:
        for label, decision in (('local',baseline), ('sibling',selected)):
            for kind, sequence in (('equal',decision[:common]),('full',decision)):
                name = label+'_'+kind
                rights = {x for _,*pair,_ in sequence for x in pair}
                assert len(rights) == 4*len(sequence)
                orders[name] = (rights, sum(t[-1] for t in sequence))
                print(name,len(rights), *sorted(rights),file=f)
            summary.append([chart,label,len(ranked),len(decision), common,len(set(decision)-set(baseline)),
                            len(set(decision[:common])-set(baseline[:common])),
                            conflicts if label=='sibling' else len(ranked)-len(reservation(menus,menus)[0])])
    emit(out/'orders.tsv','chart rule tied purchases affordable different equal_different conflicts'.split(),summary,check)
    return orders


def budgets(tmp,out,orders,history,check):
    rows_ = []
    start = int(history[0]['new'])
    for r,(name,(paid,quoted)) in zip(rows(tmp/'budget-prices.tsv'),orders.items(),strict=True):
        assert r['portfolio']==name and int(r['rights'])==len(paid)
        gain = int(r['count'])-start
        assert gain >= quoted > 0
        if name=='local_full':
            assert int(r['count'])==int(history[1]['new'])
        rows_.append([name,len(paid),start,quoted,gain-quoted,gain,start+gain])
    emit(out/'budgets.tsv','name rights base quoted extra gain total'.split(),rows_,check)

def amount(z):
    inside,outside = z.paid
    assert len(inside)==len(outside)==1
    a = sum(v[0] for v in z.lower.values())
    b = sum(v[0] for v in z.upper.values())
    return a*outside[0]+b*inside[0]+a*b


def eligibility(log, tmp, out, prepared, check):
    mids, live, menus, tests, controls, history, owners = prepared
    flags = {}
    def changes(field):
        return {int(a):int(b) for a,b in (v.split(':') for v in field.split('|')[:-1])}
    for i,r in enumerate(rows(tmp/'dependency.tsv')):
        assert int(r['market'])==i
        m = mids[i]
        l, u = changes(r['lower']), changes(r['upper'])
        assert l.keys()==menus[m].lower.keys() and u.keys()==menus[m].upper.keys()
        flags[m] = int(r['inside']),int(r['outside']),l,u
    bill = record(tmp/'dependency-bill.tsv')
    assert bill['menus']==len(flags)==len(mids) and bill['jobs']==len(history)-1
    assert bill['visits']==2*bill['products'] and bill['flag_joins']==5*bill['products']+bill['role_visits']
    emit(out/'passes.tsv',list(bill),[bill.values()],check)
    choices = defaultdict(list)
    for r in rows(log/'choices.tsv'):
        choices[r['stage']].append((r['middle'], *(int(r[k]) for k in ('l0','u0','l1','u1','quote'))))
    gated = {}
    for r in rows(log/'kept.tsv'):
        gated[r['stage']] = set() if r['markets']=='-' else {mids[int(item.split(':')[0])] for item in r['markets'].split(',')}
    previous = {}
    prices = []
    skipped = 0
    for j,(step,(tag,stream)) in enumerate(zip(history,groupby(vectors(log),lambda r:r['stage']),strict=True)):
        assert tag==step['stage']
        keep = gated[tag]
        if not j:
            for _ in stream:
                pass
            current = {m:menus[m] for m in keep}
        else:
            bit = 1<<(j-1)
            prior = previous[step['from']]
            assert keep<=prior.keys()
            old_paid = owners[tag]
            current = {}
            totals = Counter()
            for r in stream:
                m = r['middle']
                if m not in keep:
                    continue
                old = prior[m]
                now = raw(r,{(x,y) for x,y in live[m] if x not in old_paid and y not in old_paid})
                pi,po,lo,hi = flags[m]
                observed = (bool(pi&bit),bool(po&bit))
                assert observed==tuple(v!=w for v,w in zip(now.paid,old.paid,strict=True))
                for new,prev,signal in ((now.lower,old.lower,lo),(now.upper,old.upper,hi)):
                    for k,v in new.items():
                        assert bool(signal[k]&bit)==(prev[k]!=v)
                current[m] = now
                cells = len(now.prices)
                totals['cells'] += cells
                totals['probes'] += 2+len(now.lower)+len(now.upper)
                if old.intact!=now.intact:
                    totals['eligibility']+=1
                    continue
                # Every role has positive contact. On a single middle state
                # this makes each changed role or paid entry relevant.
                marked = any(observed) or any(lo[k]&bit for k in now.lower) or any(hi[k]&bit for k in now.upper)
                mixed = amount(now)-amount(old)
                assert mixed>=0 and marked==bool(mixed)
                assert marked==(old.prices!=now.prices)
                if marked:
                    totals['positive']+=1
                else:
                    assert old==now
                    current[m] = old
                    totals['zero']+=1
                    totals['saved_cells']+=cells
            assert len(current)==len(keep)==sum(totals[k] for k in ('eligibility','positive','zero'))
            prices.append([tag,len(keep),*(totals[k] for k in
                           ('eligibility','positive','zero','cells','saved_cells','probes')),len(choices[tag])])
            skipped+=totals['saved_cells']
        # Re-run all conflicting reservations even if every preceding
        # cached quote was proved identical at this generation.
        assert reservation(current,keep)[1]==choices[tag]
        if tag=='start' or tag.startswith('P'):
            if step['from'].startswith('P'):
                del previous[step['from']]
            previous[tag]=current
    emit(out/'reuse.tsv','stage screened eligibility changed unchanged cells saved_cells probes purchases'.split(),
         prices,check)
    print(log.name,len(prices),'updates',skipped,'cells reusable,',bill['visits'],'boolean visits',flush=True)


def run(binary,source,log,out,check=False):
    if not __debug__:
        sys.exit('assertions required')
    csv.field_size_limit(2**25)
    out.mkdir(parents=True,exist_ok=True)
    with tempfile.TemporaryDirectory() as path:
        q = Path(path)
        p = inputs(source,log,q)
        native(binary,'test',source,q)
        orders = choose(q,out,log.name,*p,check)
        native(binary,'buy',source,q)
        budgets(q,out,orders,p[5],check)
        eligibility(log,q,out,p,check)


if __name__=='__main__':
    a=argparse.ArgumentParser()
    for k in ('binary','source','log','out'):
        a.add_argument(k,type=Path)
    a.add_argument('--check',action='store_true')
    r=a.parse_args()
    run(r.binary.resolve(),r.source.resolve(),r.log.resolve(),r.out,r.check)
