"""Post hoc control. Test whether any single additional word can merge the components."""
from collections import Counter, defaultdict
from functools import lru_cache
from time import process_time_ns

from a19_repack import check, records
from a19_repack_rows import parse_terms
from a28_reprice import Results
from a30_read import aligned
from a31_frontier import model
from a34_frontier import RANKS
from a34_projection import components, ranks
from a35_data import A34

KEY = 'cohort rank wave'
WORK = KEY+' projections ordinary tight slack subsets eligible tested sharper original stronger'
CUT = KEY+' sites removed cells parts distinct slack paid alpha merges twice status'
TIME = KEY+' cpu_ns'


def merger(words,fixed,r):
    """The net component saving counts neighbours in distinct components minus one."""
    allowed = [i for i in range(len(words[0])) if i not in fixed]
    index = defaultdict(set)
    for x in words:
        for i in allowed:
            index[i,x[:i]+x[i+1:]].add(x)
    labels = {}
    count = 0
    for start in words:
        if start in labels:
            continue
        count += 1
        todo = [start]
        while todo:
            x = todo.pop()
            if x in labels:
                continue
            labels[x] = count
            for i in allowed:
                todo.extend(index[i,x[:i]+x[i+1:]]-labels.keys())
    check(count==r,'different component count')
    touched = defaultdict(set)
    # A new symbol at a single site gives only neighbours differing at
    # that site. These are a clique and cannot contribute a positive saving.
    for i in allowed:
        alphabet = {x[i] for x in words}
        for x in words:
            for v in alphabet:
                y = x[:i]+(v,)+x[i+1:]
                if y not in labels:
                    touched[y].add(labels[x])
    return max([0]+[len(z)-1 for z in touched.values()])


def trials(root,data):
    for phase in RANKS:
        for r in records(data/A34/phase/'offers.tsv'):
            yield ('prior',r['rank'],r['wave']),parse_terms(r['physical'])
    for r in records(root/'offers.tsv'):
        yield ('live',r['rank'],r['wave']),parse_terms(r['physical'])


def run(root,data,mode):
    ledger,read = mode=='ledger',mode in ('ledger','check')
    path = root/'center-times.tsv'
    times = iter(records(path,TIME.split())) if read else Results(path,TIME,False)
    results = root/'d10-center.tsv'
    rows = root/'d10-center-rows.tsv'
    if ledger:
        stats = iter(records(results,WORK.split()))
        found = iter(records(rows,CUT.split()))
    else:
        stats = Results(results,WORK,read)
        found = Results(rows,CUT,read)
        bank = model(data).b
        base = {tuple(map(int,r['sites'].split(','))) for r in records(root/'d10-colour-rows.tsv')
                if r['cohort']=='prior' and r['kind']=='disconnected'}
        for r in records(root/'d10-colour-rows.tsv'):
            if r['cohort']=='live' and r['kind']=='conditional' and len(r['sites'].split(','))==6:
                base.add(tuple(map(int,r['sites'].split(','))))
                break
        check(base and all(len(g)==6 for g in base),'no six-site template')
        sets = sorted(base|{tuple(sorted(set(g)-{j}|{k})) for g in base for j in g
                           for k in bank.copies if k not in g})
        @lru_cache(maxsize=16384)
        def observed(g):
            return sorted(set(bank.proof.values(g)))

    for addr,x in trials(root,data):
        if ledger:
            r = next(stats)
            aligned(r,KEY,addr)
            v = Counter({k:int(r[k]) for k in WORK.split()[3:]})
            check(63*(v['tight']+v['slack'])==v['subsets'] and
                  v['eligible']>=v['tested']>=v['stronger'],'bad local bill')
            for _ in range(v['original']+v['stronger']):
                t = next(found)
                aligned(t,KEY,addr)
                check(2*int(t['paid'])+int(t['twice'])*int(t['slack'])<2*(int(t['parts'])-1),
                      'bad local rejection')
        else:
            start = process_time_ns()
            v = Counter(projections=len(sets))
            for g in sets:
                words = observed(g)
                cost = tuple(bank.proof.floor[i]+x.get(i,0) for i in g)
                s = sum(cost)-len(words)+1
                if s<0:
                    v['ordinary'] += 1
                if s not in (0,1):
                    continue
                v['slack' if s else 'tight'] += 1
                v['subsets'] += 63
                for bits,r in ranks(words,cost):
                    ids = [j for j in range(len(g)) if bits>>j&1]
                    d = len({tuple(w[j] for j in ids) for w in words})
                    paid = sum(cost[j] for j in ids)
                    if paid<d-1:
                        continue
                    v['eligible'] += 1
                    alpha = min(r-d,len(g)-len(ids)-1)
                    saving = merger(words,ids,r)
                    v['tested'] += 1
                    twice = min(2*alpha,max(2*saving,r-d))
                    v['sharper'] += int(twice<2*alpha)
                    if 2*paid+twice*s>=2*(r-1):
                        continue
                    check(components(words,ids)==r,'wrong projected components')
                    label = 'original' if paid+alpha*s<r-1 else 'stronger'
                    v[label] += 1
                    found.add((*addr,','.join(map(str,g)),','.join(str(g[j]) for j in ids) or '-',
                               len(words),r,d,s,paid,alpha,saving,twice,label))
            elapsed = process_time_ns()-start
            stats.add((*addr,*(v[k] for k in WORK.split()[3:])))
            print('center',*addr,dict(v),round(elapsed/1e9,3),flush=True)
        if read:
            t = next(times)
            aligned(t,KEY,addr)
            check(int(t['cpu_ns'])>0,'unpaid follow-up')
        else:
            times.add((*addr,elapsed))
    if ledger:
        check(next(stats,None) is None and next(found,None) is None,'unread local tests')
    else:
        stats.finish()
        found.finish()
    if read:
        check(next(times,None) is None,'unread local bill')
    else:
        times.finish()


def subsets(root,data,mode):
    """Check all subprojections on each projection yielding an installed colour row."""
    from itertools import combinations
    head = KEY+' sites subset cells components cost slack tests baseline width single'
    if mode=='ledger':
        return
    bank = model(data).b
    found = Results(root/'d10-subsets.tsv',head,mode=='check')
    sample = dict(trials(root,data))
    seen = set()
    rows = list(records(root/'d10-colour-rows.tsv'))
    rows.extend(r for r in records(root/'d10-center-rows.tsv') if r['status']=='stronger')
    for r in rows:
        addr = tuple(r[k] for k in KEY.split())
        tag = r['sites']
        if (addr,tag) in seen:
            continue
        seen.add((addr,tag))
        x = sample[addr]
        sites = tuple(map(int,tag.split(',')))
        for size in range(1,len(sites)+1):
            for g in combinations(sites,size):
                words = sorted(set(bank.proof.values(g)))
                cost = tuple(bank.proof.floor[i]+x.get(i,0) for i in g)
                s = sum(cost)-len(words)+1
                plain = width = exact = 0
                failed = []
                for mask in range((1<<size)-1):
                    ids = [j for j in range(size) if mask>>j&1]
                    parts = components(words,ids)
                    paid = sum(cost[j] for j in ids)
                    if paid>=parts-1:
                        continue
                    failed.append((mask,parts))
                    d = len({tuple(w[j] for j in ids) for w in words})
                    alpha = min(parts-d,size-len(ids)-1)
                    saving = merger(words,ids,parts)
                    twice = min(2*alpha,max(2*saving,parts-d))
                    plain += int(paid+(parts-d)*s<parts-1)
                    width += int(paid+alpha*s<parts-1)
                    exact += int(2*paid+twice*s<2*(parts-1))
                check(sorted(ranks(words,cost))==failed,'wrong literal components')
                if sites==g:
                    check((exact if 'status' in r else width) and s>=0,'lost listed obstruction')
                found.add((*addr,tag,','.join(map(str,g)),len(words),components(words,[]),
                           sum(cost),s,(1<<size)-1,plain,width,exact))
    found.finish()
